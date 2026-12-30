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
	if (IsFreehand() || type == TYPE_Number) {
		return !points.empty(); // a single click creates a dot
	}
	switch (type) {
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
		} else {
			rect.Inflate(width * TEXT_OUTLINE);
		}
		break;
	case TYPE_Mosaic:
		break;
	case TYPE_Arrow:
		if (points.size() == 2) {
			std::vector<Point> outline = GetArrowOutline(points[0], points[1], width);
			for (size_t i = 0; i < outline.size(); i++) {
				rect.Union(outline[i]);
			}
			if (arrowKind != ARROW_OneHead) {
				ArrowLayout layout(*this);
				double dHalf = (arrowKind == ARROW_Dimension) ? layout.BarHeight() / 2 : 2.4 * layout.unit;
				for (int i = 0; i < 4; i++) {
					rect.Union(layout.At(*this, (i & 1) ? layout.length : 0, (i & 2) ? dHalf : -dHalf));
				}
			}
			if (!text.empty()) {
				ArrowLayout layout(*this);
				for (int i = 0; i < 4; i++) {
					double dHalfWidth = textWidth / 2 + labelSize * TEXT_OUTLINE, dHalfHeight = textHeight / 2 + labelSize * TEXT_OUTLINE;
					double dAlong = (i & 1) ? dHalfWidth : -dHalfWidth, dAcross = (i & 2) ? dHalfHeight : -dHalfHeight;
					rect.Union(Point(layout.labelCenter.x + dAlong * layout.directionX - dAcross * layout.directionY,
						layout.labelCenter.y + dAlong * layout.directionY + dAcross * layout.directionX));
				}
			}
		}
		rect.Inflate(width / 2);
		break;
	default:
		if (!IsHighlighterBox()) rect.Inflate(width / 2);
	}
	return rect;
}

bool Annotation::HitTest(const Point& p, double dTolerance) const {
	if (points.empty() || !GetBounds().Contains(p, dTolerance)) {
		return false;
	}
	if (IsHighlighterBox()) {
		return true;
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
		if (DistanceToSegment(p, points[0], points[1]) <= dMaxDistance) {
			return true;
		}
		if (!text.empty()) {
			ArrowLayout layout(*this);
			double dX = p.x - layout.labelCenter.x, dY = p.y - layout.labelCenter.y;
			if (std::fabs(dX * layout.directionX + dY * layout.directionY) <= textWidth / 2 + dTolerance &&
				std::fabs(dY * layout.directionX - dX * layout.directionY) <= textHeight / 2 + dTolerance) {
				return true;
			}
		}
		if (arrowKind != ARROW_OneHead) {
			ArrowLayout layout(*this);
			double dX = p.x - points[0].x, dY = p.y - points[0].y;
			double dAlong = dX * layout.directionX + dY * layout.directionY, dAcross = std::fabs(dY * layout.directionX - dX * layout.directionY);
			double dFromEnd = (std::min)(dAlong, layout.length - dAlong); // of the nearer end, negative beside the arrow
			if (dFromEnd >= -dTolerance && dFromEnd <= 6.55 * layout.unit + dTolerance && dAcross <= 2.32 * layout.unit + dTolerance) {
				return true;
			}
			return arrowKind == ARROW_Dimension && std::fabs(dFromEnd) <= layout.unit + dTolerance && dAcross <= layout.BarHeight() / 2 + dTolerance;
		}
		std::vector<Point> outline = GetArrowOutline(points[0], points[1], width);
		bool bInside = false;
		for (size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
			if (DistanceToSegment(p, outline[j], outline[i]) <= dTolerance) {
				return true;
			}
			if ((outline[i].y > p.y) != (outline[j].y > p.y) &&
				p.x < (outline[j].x - outline[i].x) * (p.y - outline[i].y) / (outline[j].y - outline[i].y) + outline[i].x) {
				bInside = !bInside;
			}
		}
		return bInside;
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
	if ((type == TYPE_Text || type == TYPE_Number) && !points.empty()) {
		// the corners, opposite ones have a distance of two
		Rect rect = GetBounds();
		handles.push_back(Point(rect.left, rect.top));
		handles.push_back(Point(rect.right, rect.top));
		handles.push_back(Point(rect.right, rect.bottom));
		handles.push_back(Point(rect.left, rect.bottom));
		return handles;
	}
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

// Changes the font size or the diameter, the opposite corner is fixed
void Annotation::Scale(int nCorner, const Point& p) {
	std::vector<Point> corners = GetHandles();
	const Point fixed = corners[(nCorner + 2) % 4], corner = corners[nCorner];
	double dX = corner.x - fixed.x, dY = corner.y - fixed.y;
	double dSquare = dX * dX + dY * dY;
	if (dSquare <= 0) {
		return;
	}
	// position on the diagonal
	double dFactor = ((p.x - fixed.x) * dX + (p.y - fixed.y) * dY) / dSquare;
	const double MIN_SIZE = (type == TYPE_Text) ? 6 : 10, MAX_SIZE = 5000;
	double dNewWidth = (std::max)(MIN_SIZE, (std::min)(MAX_SIZE, std::floor(width * dFactor + 0.5)));
	dFactor = dNewWidth / width;
	width = dNewWidth;
	textWidth *= dFactor;
	textHeight *= dFactor;
	points[0] = Point(fixed.x + (points[0].x - fixed.x) * dFactor, fixed.y + (points[0].y - fixed.y) * dFactor);
}

Point Annotation::GetTopRightPoint() const {
	if (type == TYPE_Line || type == TYPE_Arrow || IsFreehand()) {
		Point best;
		for (size_t i = 0; i < points.size(); i++) {
			if (i == 0 || points[i].x - points[i].y > best.x - best.y) best = points[i];
		}
		return best;
	}
	Rect rect = GetBounds();
	return Point(rect.right, rect.top);
}

void Annotation::MoveHandle(int nHandle, const Point& p, bool bConstrain) {
	if ((type == TYPE_Text || type == TYPE_Number) && !points.empty() && nHandle >= 0 && nHandle < 4) {
		Scale(nHandle, p);
		return;
	}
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

// One side of the head, from the tip to the shaft. x: distance from the tip, y: distance from the center line
static std::vector<Point> GetHalfArrowHead(double dUnit) {
	// All lengths in multiples of the line width
	const double TIP[2] = { 0, 0 }, SIDE[2] = { 3.8, 1.6 }, BARB[2] = { 6.55, 2.32 }, NOTCH[2] = { 5.2, 1.9 }, SHAFT[2] = { 4.65, 0.5 };
	const int STEPS = 8;
	std::vector<Point> half;
	for (int nCurve = 0; nCurve < 2; nCurve++) {
		const double* pFrom = (nCurve == 0) ? TIP : BARB;
		const double* pControl = (nCurve == 0) ? SIDE : NOTCH;
		const double* pTo = (nCurve == 0) ? BARB : SHAFT;
		for (int i = 0; i < STEPS; i++) {
			double t = (double)i / STEPS, s = 1 - t;
			half.push_back(Point((s * s * pFrom[0] + 2 * s * t * pControl[0] + t * t * pTo[0]) * dUnit,
				(s * s * pFrom[1] + 2 * s * t * pControl[1] + t * t * pTo[1]) * dUnit));
		}
	}
	half.push_back(Point(SHAFT[0] * dUnit, SHAFT[1] * dUnit));
	return half;
}

static std::vector<Point> MirrorOutline(const std::vector<Point>& half, const Point& tip, double dUnitX, double dUnitY) {
	std::vector<Point> outline;
	for (size_t i = 0; i < half.size(); i++) {
		outline.push_back(Point(tip.x - dUnitX * half[i].x - dUnitY * half[i].y, tip.y - dUnitY * half[i].x + dUnitX * half[i].y));
	}
	for (size_t i = half.size() - 1; i > 0; i--) { // the other side, the tip exists only once
		outline.push_back(Point(tip.x - dUnitX * half[i].x + dUnitY * half[i].y, tip.y - dUnitY * half[i].x - dUnitX * half[i].y));
	}
	return outline;
}

std::vector<Point> GetArrowOutline(const Point& start, const Point& end, double dLineWidth) {
	double dLength = Distance(start, end);
	if (dLength <= 0) {
		return std::vector<Point>(1, end);
	}
	double dUnit = (std::min)(dLineWidth, dLength / 9);
	std::vector<Point> half = GetHalfArrowHead(dUnit);
	half.push_back(Point(dLength, half.back().y));
	return MirrorOutline(half, end, (end.x - start.x) / dLength, (end.y - start.y) / dLength);
}

std::vector<Point> GetArrowHead(const Point& tip, double dDirectionX, double dDirectionY, double dUnit) {
	return MirrorOutline(GetHalfArrowHead(dUnit), tip, dDirectionX, dDirectionY);
}

ArrowLayout::ArrowLayout(const Annotation& annotation) {
	const Point& start = annotation.points[0], & end = annotation.points[1];
	length = Distance(start, end);
	directionX = (length > 0) ? (end.x - start.x) / length : 1;
	directionY = (length > 0) ? (end.y - start.y) / length : 0;
	unit = (std::min)(annotation.width, length / ((annotation.arrowKind == ARROW_OneHead) ? 9 : 16));
	tipDistance = (annotation.arrowKind == ARROW_Dimension) ? 0.6 * unit : 0; // the bars are at the end points
	labelInGap = false;
	gapStart = gapEnd = 0;
	labelAngle = std::atan2(directionY, directionX) * 180 / PI;
	bool bTurned = labelAngle > 89.9 || labelAngle < -90.1;
	if (bTurned) labelAngle += 180;
	double dAcross = 0;
	if (!annotation.text.empty()) {
		double dGap = annotation.textWidth + 0.7 * annotation.labelSize;
		labelInGap = dGap <= length - 2 * (tipDistance + 6.55 * unit) - 0.7 * annotation.labelSize;
		if (labelInGap) {
			gapStart = (length - dGap) / 2;
			gapEnd = (length + dGap) / 2;
		} else {
			// above the line
			dAcross = -(BarHeight() / 2 + annotation.textHeight * 0.55);
			if (bTurned) dAcross = -dAcross;
		}
	}
	labelCenter = At(annotation, length / 2, dAcross);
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

void Model::RemoveAll() {
	if (!IsEmpty()) {
		BeginChange();
		m_current.list.clear();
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

int Model::HitTest(const Point& p, double dTolerance, bool bSkipFreehand) const {
	for (int i = Count() - 1; i >= 0; i--) {
		if (!(bSkipFreehand && m_current.list[i]->IsFreehand()) && m_current.list[i]->HitTest(p, dTolerance)) {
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
