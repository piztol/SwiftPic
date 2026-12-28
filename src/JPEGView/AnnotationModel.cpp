// This file does not use the precompiled header by intention, see AnnotationModel.h
#include "AnnotationModel.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace Annotations {

static const size_t MAX_UNDO_STEPS = 200;
static const double PI = 3.14159265358979323846;

///////////////////////////////////////////////////////////////////////////////////
// Helpers
///////////////////////////////////////////////////////////////////////////////////

static double Distance(const Point& p1, const Point& p2) {
	return std::sqrt((p1.x - p2.x) * (p1.x - p2.x) + (p1.y - p2.y) * (p1.y - p2.y));
}

static double DistanceToSegment(const Point& p, const Point& a, const Point& b) {
	double dX = b.x - a.x, dY = b.y - a.y;
	double dLenSquare = dX * dX + dY * dY;
	if (dLenSquare <= 0) {
		return Distance(p, a);
	}
	double t = ((p.x - a.x) * dX + (p.y - a.y) * dY) / dLenSquare;
	t = (std::max)(0.0, (std::min)(1.0, t));
	return Distance(p, Point(a.x + t * dX, a.y + t * dY));
}

///////////////////////////////////////////////////////////////////////////////////
// Rect
///////////////////////////////////////////////////////////////////////////////////

Rect Rect::FromPoints(const Point& p1, const Point& p2) {
	return Rect((std::min)(p1.x, p2.x), (std::min)(p1.y, p2.y), (std::max)(p1.x, p2.x), (std::max)(p1.y, p2.y));
}

bool Rect::Contains(const Point& p, double dTolerance) const {
	return p.x >= left - dTolerance && p.x <= right + dTolerance && p.y >= top - dTolerance && p.y <= bottom + dTolerance;
}

void Rect::Union(const Point& p) {
	left = (std::min)(left, p.x);
	top = (std::min)(top, p.y);
	right = (std::max)(right, p.x);
	bottom = (std::max)(bottom, p.y);
}

void Rect::Union(const Rect& r) {
	Union(Point(r.left, r.top));
	Union(Point(r.right, r.bottom));
}

///////////////////////////////////////////////////////////////////////////////////
// Annotation
///////////////////////////////////////////////////////////////////////////////////

bool Annotation::IsValid(double dMinSize) const {
	switch (type) {
	case TYPE_Pen:
	case TYPE_Highlighter:
	case TYPE_Number:
		return !points.empty(); // a single click creates a dot
	case TYPE_Text:
		return !points.empty() && !text.empty();
	case TYPE_Line:
	case TYPE_Arrow:
		return points.size() == 2 && Distance(points[0], points[1]) >= dMinSize;
	default:
		return points.size() == 2 && std::fabs(points[0].x - points[1].x) >= dMinSize && std::fabs(points[0].y - points[1].y) >= dMinSize;
	}
}

Rect Annotation::GetBounds() const {
	if (points.empty()) {
		return Rect();
	}
	Rect rect(points[0].x, points[0].y, points[0].x, points[0].y);
	for (size_t i = 1; i < points.size(); i++) {
		rect.Union(points[i]);
	}
	switch (type) {
	case TYPE_Text:
		rect.right += textWidth;
		rect.bottom += textHeight;
		if (filled) {
			// space between the text and the border of the background
			rect.left -= width * 0.35;
			rect.right += width * 0.35;
			rect.top -= width * 0.12;
			rect.bottom += width * 0.12;
		}
		break;
	case TYPE_Mosaic:
		break;
	case TYPE_Arrow:
		if (points.size() == 2) {
			ArrowGeometry arrow = GetArrowGeometry(points[0], points[1], width);
			for (int i = 0; i < 3; i++) {
				rect.Union(arrow.head[i]);
			}
		}
		rect.Inflate(width / 2);
		break;
	default:
		rect.Inflate(width / 2);
	}
	return rect;
}

bool Annotation::HitTest(const Point& p, double dTolerance) const {
	if (points.empty() || !GetBounds().Contains(p, dTolerance)) {
		return false;
	}
	double dMaxDistance = width / 2 + dTolerance;
	switch (type) {
	case TYPE_Text:
	case TYPE_Mosaic:
		return true;
	case TYPE_Pen:
	case TYPE_Highlighter:
	case TYPE_Number:
		for (size_t i = 1; i < points.size(); i++) {
			if (DistanceToSegment(p, points[i - 1], points[i]) <= dMaxDistance) {
				return true;
			}
		}
		return points.size() == 1 && Distance(p, points[0]) <= dMaxDistance;
	default:
		break;
	}

	if (points.size() != 2) {
		return false;
	}
	if (type == TYPE_Line) {
		return DistanceToSegment(p, points[0], points[1]) <= dMaxDistance;
	}
	if (type == TYPE_Arrow) {
		ArrowGeometry arrow = GetArrowGeometry(points[0], points[1], width);
		double dHeadLength = Distance(points[1], arrow.shaftEnd);
		return DistanceToSegment(p, points[0], points[1]) <= dMaxDistance ||
			DistanceToSegment(p, points[1], arrow.shaftEnd) <= dHeadLength / 3 + dTolerance;
	}

	Rect rect = Rect::FromPoints(points[0], points[1]);
	if (type == TYPE_Rectangle) {
		if (filled) {
			return true;
		}
		// on border but not within the inner part
		return p.x <= rect.left + dMaxDistance || p.x >= rect.right - dMaxDistance ||
			p.y <= rect.top + dMaxDistance || p.y >= rect.bottom - dMaxDistance;
	}

	// ellipse
	double dRadiusX = rect.Width() / 2, dRadiusY = rect.Height() / 2;
	double dX = p.x - (rect.left + dRadiusX), dY = p.y - (rect.top + dRadiusY);
	double dOuterX = dRadiusX + dMaxDistance, dOuterY = dRadiusY + dMaxDistance;
	if (dOuterX <= 0 || dOuterY <= 0 || (dX * dX) / (dOuterX * dOuterX) + (dY * dY) / (dOuterY * dOuterY) > 1) {
		return false;
	}
	double dInnerX = dRadiusX - dMaxDistance, dInnerY = dRadiusY - dMaxDistance;
	if (filled || dInnerX <= 0 || dInnerY <= 0) {
		return true;
	}
	return (dX * dX) / (dInnerX * dInnerX) + (dY * dY) / (dInnerY * dInnerY) >= 1;
}

void Annotation::Move(double dX, double dY) {
	for (size_t i = 0; i < points.size(); i++) {
		points[i].x += dX;
		points[i].y += dY;
	}
}

std::vector<Point> Annotation::GetHandles() const {
	std::vector<Point> handles;
	if (!IsTwoPointShape() || points.size() != 2) {
		return handles;
	}
	handles.push_back(points[0]);
	handles.push_back(points[1]);
	if (type != TYPE_Line && type != TYPE_Arrow) {
		// other two corners
		handles.push_back(Point(points[0].x, points[1].y));
		handles.push_back(Point(points[1].x, points[0].y));
	}
	return handles;
}

int Annotation::HitTestHandle(const Point& p, double dTolerance) const {
	std::vector<Point> handles = GetHandles();
	for (size_t i = 0; i < handles.size(); i++) {
		if (std::fabs(p.x - handles[i].x) <= dTolerance && std::fabs(p.y - handles[i].y) <= dTolerance) {
			return (int)i;
		}
	}
	return -1;
}

void Annotation::MoveHandle(int nHandle, const Point& p, bool bConstrain) {
	if (!IsTwoPointShape() || points.size() != 2 || nHandle < 0 || nHandle > 3) {
		return;
	}
	// The corner opposite to the dragged handle is fixed. The points are swapped to always drag the second point for the corner handles 2 and 3.
	if (nHandle == 2) {
		Point fixed(points[1].x, points[0].y), moved(points[0].x, points[1].y);
		points[0] = fixed;
		points[1] = moved;
	} else if (nHandle == 3) {
		Point fixed(points[0].x, points[1].y), moved(points[1].x, points[0].y);
		points[0] = fixed;
		points[1] = moved;
	}
	int nMoved = (nHandle == 0) ? 0 : 1;
	points[nMoved] = bConstrain ? ConstrainPoint(type, points[1 - nMoved], p) : p;
}

///////////////////////////////////////////////////////////////////////////////////
// Geometry
///////////////////////////////////////////////////////////////////////////////////

Point ConstrainPoint(EType type, const Point& start, const Point& end) {
	double dX = end.x - start.x, dY = end.y - start.y;
	if (type == TYPE_Line || type == TYPE_Arrow) {
		double dAngle = std::floor(std::atan2(dY, dX) / (PI / 4) + 0.5) * (PI / 4);
		double dLength = dX * std::cos(dAngle) + dY * std::sin(dAngle);
		return Point(start.x + dLength * std::cos(dAngle), start.y + dLength * std::sin(dAngle));
	}
	double dSize = (std::max)(std::fabs(dX), std::fabs(dY));
	return Point(start.x + (dX < 0 ? -dSize : dSize), start.y + (dY < 0 ? -dSize : dSize));
}

ArrowGeometry GetArrowGeometry(const Point& start, const Point& end, double dLineWidth) {
	ArrowGeometry arrow;
	double dLength = Distance(start, end);
	if (dLength <= 0) {
		arrow.shaftEnd = arrow.head[0] = arrow.head[1] = arrow.head[2] = end;
		return arrow;
	}
	double dUnitX = (end.x - start.x) / dLength, dUnitY = (end.y - start.y) / dLength;
	double dHeadLength = (std::min)(dLineWidth * 7, dLength); // short arrows only have a head
	double dHalfWidth = dHeadLength * 0.45;
	Point base(end.x - dUnitX * dHeadLength, end.y - dUnitY * dHeadLength);
	// the shaft ends within the head to avoid a gap between shaft and head
	arrow.shaftEnd = Point(end.x - dUnitX * dHeadLength * 0.8, end.y - dUnitY * dHeadLength * 0.8);
	arrow.head[0] = end;
	arrow.head[1] = Point(base.x - dUnitY * dHalfWidth, base.y + dUnitX * dHalfWidth);
	arrow.head[2] = Point(base.x + dUnitY * dHalfWidth, base.y - dUnitX * dHalfWidth);
	return arrow;
}

///////////////////////////////////////////////////////////////////////////////////
// Model
///////////////////////////////////////////////////////////////////////////////////

Model::Model() {
	Reset();
}

void Model::Reset() {
	m_undo.clear();
	m_redo.clear();
	m_current.list.clear();
	m_current.id = 0;
	m_nSavedId = 0;
	m_nNextId = 1;
}

void Model::BeginChange() {
	m_undo.push_back(m_current);
	if (m_undo.size() > MAX_UNDO_STEPS) {
		m_undo.erase(m_undo.begin());
	}
	m_redo.clear();
	m_current.id = m_nNextId++;
}

int Model::Add(const Annotation& annotation) {
	BeginChange();
	m_current.list.push_back(std::make_shared<const Annotation>(annotation));
	return Count() - 1;
}

void Model::Replace(int nIndex, const Annotation& annotation, bool bSameStep) {
	if (nIndex >= 0 && nIndex < Count()) {
		if (bSameStep) {
			m_current.id = m_nNextId++;
		} else {
			BeginChange();
		}
		m_current.list[nIndex] = std::make_shared<const Annotation>(annotation);
	}
}

void Model::Remove(int nIndex) {
	if (nIndex >= 0 && nIndex < Count()) {
		BeginChange();
		m_current.list.erase(m_current.list.begin() + nIndex);
	}
}

int Model::GetNextNumber() const {
	int nHighest = 0;
	for (int i = 0; i < Count(); i++) {
		if (m_current.list[i]->type == TYPE_Number) {
			nHighest = (std::max)(nHighest, (int)std::wcstol(m_current.list[i]->text.c_str(), NULL, 10));
		}
	}
	return nHighest + 1;
}

int Model::HitTest(const Point& p, double dTolerance) const {
	for (int i = Count() - 1; i >= 0; i--) {
		if (m_current.list[i]->HitTest(p, dTolerance)) {
			return i;
		}
	}
	return -1;
}

bool Model::Undo() {
	if (m_undo.empty()) {
		return false;
	}
	m_redo.push_back(m_current);
	m_current = m_undo.back();
	m_undo.pop_back();
	return true;
}

bool Model::Redo() {
	if (m_redo.empty()) {
		return false;
	}
	m_undo.push_back(m_current);
	m_current = m_redo.back();
	m_redo.pop_back();
	return true;
}

///////////////////////////////////////////////////////////////////////////////////
// Mosaic
///////////////////////////////////////////////////////////////////////////////////

// Gets the start of all blocks between nStart and nEnd, including nStart and nEnd itself
static std::vector<int> GetBlockBorders(int nStart, int nEnd, double dBlockSize, double dOrigin) {
	std::vector<int> borders;
	borders.push_back(nStart);
	double dIndex = std::floor((nStart - dOrigin) / dBlockSize) + 1;
	while (true) {
		int nBorder = (int)std::floor(dOrigin + dIndex * dBlockSize + 0.5);
		if (nBorder >= nEnd) {
			break;
		}
		if (nBorder > borders.back()) {
			borders.push_back(nBorder);
		}
		dIndex += 1;
	}
	borders.push_back(nEnd);
	return borders;
}

void Pixelate(unsigned char* pPixels, int nWidth, int nHeight, int nStride, int nChannels,
	int nLeft, int nTop, int nRight, int nBottom, double dBlockSizeX, double dBlockSizeY, double dOriginX, double dOriginY) {
	nLeft = (std::max)(0, nLeft);
	nTop = (std::max)(0, nTop);
	nRight = (std::min)(nWidth, nRight);
	nBottom = (std::min)(nHeight, nBottom);
	if (pPixels == NULL || nLeft >= nRight || nTop >= nBottom) {
		return;
	}
	std::vector<int> columns = GetBlockBorders(nLeft, nRight, (std::max)(1.0, dBlockSizeX), dOriginX);
	std::vector<int> rows = GetBlockBorders(nTop, nBottom, (std::max)(1.0, dBlockSizeY), dOriginY);
	for (size_t r = 1; r < rows.size(); r++) {
		for (size_t c = 1; c < columns.size(); c++) {
			unsigned long long nSum[4] = { 0, 0, 0, 0 };
			for (int y = rows[r - 1]; y < rows[r]; y++) {
				const unsigned char* p = pPixels + (size_t)y * nStride + (size_t)columns[c - 1] * nChannels;
				for (int x = columns[c - 1]; x < columns[c]; x++, p += nChannels) {
					nSum[0] += p[0];
					nSum[1] += p[1];
					nSum[2] += p[2];
					if (nChannels == 4) nSum[3] += p[3];
				}
			}
			unsigned long long nCount = (unsigned long long)(rows[r] - rows[r - 1]) * (columns[c] - columns[c - 1]);
			unsigned char average[4];
			for (int i = 0; i < 4; i++) {
				average[i] = (unsigned char)((nSum[i] + nCount / 2) / nCount);
			}
			for (int y = rows[r - 1]; y < rows[r]; y++) {
				unsigned char* p = pPixels + (size_t)y * nStride + (size_t)columns[c - 1] * nChannels;
				for (int x = columns[c - 1]; x < columns[c]; x++, p += nChannels) {
					p[0] = average[0];
					p[1] = average[1];
					p[2] = average[2];
					if (nChannels == 4) p[3] = average[3];
				}
			}
		}
	}
}

}
