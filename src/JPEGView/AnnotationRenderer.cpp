#include "StdAfx.h"
#include "AnnotationRenderer.h"
#include "Helpers.h"
#include <gdiplus.h>
#include <memory>
#include <math.h>

using namespace Annotations;

static const BYTE HIGHLIGHTER_ALPHA = 100;
static const LPCWSTR TEXT_FONT = L"Segoe UI";

static Gdiplus::Color ToGdiplusColor(unsigned int nColor, BYTE nAlpha) {
	return Gdiplus::Color(nAlpha, (nColor >> 16) & 0xFF, (nColor >> 8) & 0xFF, nColor & 0xFF);
}

static bool IsLightColor(unsigned int nColor) {
	return 0.299 * ((nColor >> 16) & 0xFF) + 0.587 * ((nColor >> 8) & 0xFF) + 0.114 * (nColor & 0xFF) > 150;
}

static Gdiplus::PointF ToGdiplusPoint(const Point& p) {
	return Gdiplus::PointF((Gdiplus::REAL)p.x, (Gdiplus::REAL)p.y);
}

// The font size of text annotations is in pixels of the original image
static Gdiplus::Font* CreateTextFont(const Annotation& annotation) {
	Gdiplus::REAL fSize = (Gdiplus::REAL)max(1.0, annotation.width);
	Gdiplus::Font* pFont = new Gdiplus::Font(annotation.fontName.empty() ? TEXT_FONT : annotation.fontName.c_str(), fSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
	if (!pFont->IsAvailable()) {
		delete pFont;
		pFont = new Gdiplus::Font(Gdiplus::FontFamily::GenericSansSerif(), fSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
	}
	return pFont;
}

// Gets the pixels of the target covered by the given rectangle (in original image coordinates), clipped to the target
static CRect GetTargetRect(const CAnnotationRenderer::CTarget& target, const Rect& bounds, int nMargin) {
	// limit to target size before converting to integer to avoid overflows
	double dLeft = max(0.0, floor(target.OriginX + bounds.left * target.ScaleX) - nMargin);
	double dTop = max(0.0, floor(target.OriginY + bounds.top * target.ScaleY) - nMargin);
	double dRight = min((double)target.Size.cx, ceil(target.OriginX + bounds.right * target.ScaleX) + nMargin);
	double dBottom = min((double)target.Size.cy, ceil(target.OriginY + bounds.bottom * target.ScaleY) + nMargin);
	if (dLeft >= dRight || dTop >= dBottom) {
		return CRect(0, 0, 0, 0);
	}
	return CRect((int)dLeft, (int)dTop, (int)dRight, (int)dBottom);
}

// Bitmap and graphics object for a section of the target.
// Working on a section is faster and also allows to draw on images that are too large for GDI+.
class CSectionGraphics {
public:
	CSectionGraphics(const CAnnotationRenderer::CTarget& target, const CRect& rect) :
		m_bitmap(rect.Width(), rect.Height(), target.Stride, target.HasAlpha ? PixelFormat32bppPARGB : (target.Channels == 4) ? PixelFormat32bppRGB : PixelFormat24bppRGB,
			(BYTE*)target.Pixels + (size_t)rect.top * target.Stride + (size_t)rect.left * target.Channels),
		m_graphics(&m_bitmap) {
		m_graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
		m_graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
		m_graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
	}

	// After calling this method, all coordinates are in the coordinate system of the original image
	void SetImageTransform(const CAnnotationRenderer::CTarget& target, const CRect& rect) {
		Gdiplus::Matrix matrix((Gdiplus::REAL)target.ScaleX, 0, 0, (Gdiplus::REAL)target.ScaleY,
			(Gdiplus::REAL)(target.OriginX - rect.left), (Gdiplus::REAL)(target.OriginY - rect.top));
		m_graphics.SetTransform(&matrix);
	}

	Gdiplus::Graphics& Graphics() { return m_graphics; }

private:
	Gdiplus::Bitmap m_bitmap;
	Gdiplus::Graphics m_graphics;
};

static void DrawFreehand(Gdiplus::Graphics& graphics, const Annotation& annotation, const Gdiplus::Color& color) {
	// Two identical points are not drawn by GDI+
	std::vector<Gdiplus::PointF> points;
	for (size_t i = 0; i < annotation.points.size(); i++) {
		Gdiplus::PointF p = ToGdiplusPoint(annotation.points[i]);
		if (points.empty() || !p.Equals(points.back())) {
			points.push_back(p);
		}
	}
	if (points.size() == 1) {
		Gdiplus::SolidBrush brush(color);
		Gdiplus::REAL fSize = (Gdiplus::REAL)annotation.width;
		graphics.FillEllipse(&brush, points[0].X - fSize / 2, points[0].Y - fSize / 2, fSize, fSize);
	} else if (points.size() > 1) {
		// All lines must be drawn with one single call, else the transparent color gets darker where the lines are connected
		Gdiplus::Pen pen(color, (Gdiplus::REAL)annotation.width);
		pen.SetStartCap(Gdiplus::LineCapRound);
		pen.SetEndCap(Gdiplus::LineCapRound);
		pen.SetLineJoin(Gdiplus::LineJoinRound);
		graphics.DrawLines(&pen, &(points[0]), (INT)points.size());
	}
}

static void DrawTwoPointShape(Gdiplus::Graphics& graphics, const Annotation& annotation) {
	if (annotation.points.size() != 2) {
		return;
	}
	Gdiplus::Color color = ToGdiplusColor(annotation.color, 255);
	Gdiplus::SolidBrush brush(color);
	Gdiplus::Pen pen(color, (Gdiplus::REAL)annotation.width);
	Rect rect = Rect::FromPoints(annotation.points[0], annotation.points[1]);
	Gdiplus::RectF rectF((Gdiplus::REAL)rect.left, (Gdiplus::REAL)rect.top, (Gdiplus::REAL)rect.Width(), (Gdiplus::REAL)rect.Height());

	switch (annotation.type) {
	case TYPE_Line:
		pen.SetStartCap(Gdiplus::LineCapRound);
		pen.SetEndCap(Gdiplus::LineCapRound);
		graphics.DrawLine(&pen, ToGdiplusPoint(annotation.points[0]), ToGdiplusPoint(annotation.points[1]));
		break;
	case TYPE_Arrow:
		{
			ArrowGeometry arrow = GetArrowGeometry(annotation.points[0], annotation.points[1], annotation.width);
			pen.SetStartCap(Gdiplus::LineCapRound);
			graphics.DrawLine(&pen, ToGdiplusPoint(annotation.points[0]), ToGdiplusPoint(arrow.shaftEnd));
			Gdiplus::PointF head[3] = { ToGdiplusPoint(arrow.head[0]), ToGdiplusPoint(arrow.head[1]), ToGdiplusPoint(arrow.head[2]) };
			graphics.FillPolygon(&brush, head, 3);
		}
		break;
	case TYPE_Rectangle:
		pen.SetLineJoin(Gdiplus::LineJoinMiter);
		if (annotation.filled) {
			graphics.FillRectangle(&brush, rectF);
		}
		graphics.DrawRectangle(&pen, rectF);
		break;
	case TYPE_Ellipse:
		if (annotation.filled) {
			graphics.FillEllipse(&brush, rectF);
		}
		graphics.DrawEllipse(&pen, rectF);
		break;
	}
}

CAnnotationRenderer::CTarget::CTarget(void* pPixels, CSize size, int nChannels) : Pixels(pPixels), Size(size) {
	Channels = nChannels;
	HasAlpha = false;
	Stride = Helpers::DoPadding(size.cx * nChannels, 4);
	OriginX = OriginY = 0;
	ScaleX = ScaleY = 1;
}

void CAnnotationRenderer::Render(const CTarget& target, const AnnotationList& annotations, int nIndexToSkip) {
	for (int i = 0; i < (int)annotations.size(); i++) {
		if (i != nIndexToSkip) {
			Render(target, *annotations[i]);
		}
	}
}

void CAnnotationRenderer::Render(const CTarget& target, const Annotation& annotation) {
	if (annotation.type == TYPE_Mosaic) {
		CRect rect = GetTargetRect(target, annotation.GetBounds(), 0);
		if (!rect.IsRectEmpty()) {
			Pixelate((unsigned char*)target.Pixels, target.Size.cx, target.Size.cy, target.Stride, target.Channels,
				rect.left, rect.top, rect.right, rect.bottom,
				annotation.width * target.ScaleX, annotation.width * target.ScaleY, target.OriginX, target.OriginY);
		}
		return;
	}

	CRect rect = GetTargetRect(target, annotation.GetBounds(), 2);
	if (rect.IsRectEmpty()) {
		return;
	}
	CSectionGraphics section(target, rect);
	section.SetImageTransform(target, rect);
	Gdiplus::Graphics& graphics = section.Graphics();
	switch (annotation.type) {
	case TYPE_Pen:
		DrawFreehand(graphics, annotation, ToGdiplusColor(annotation.color, 255));
		break;
	case TYPE_Highlighter:
		DrawFreehand(graphics, annotation, ToGdiplusColor(annotation.color, HIGHLIGHTER_ALPHA));
		break;
	case TYPE_Text:
		{
			std::unique_ptr<Gdiplus::Font> pFont(CreateTextFont(annotation));
			unsigned int nTextColor = annotation.color;
			if (annotation.filled) {
				Rect box = annotation.GetBounds();
				Gdiplus::REAL fX = (Gdiplus::REAL)box.left, fY = (Gdiplus::REAL)box.top, fWidth = (Gdiplus::REAL)box.Width(), fHeight = (Gdiplus::REAL)box.Height();
				Gdiplus::REAL fDiameter = (Gdiplus::REAL)(annotation.width * 0.4);
				Gdiplus::GraphicsPath path;
				path.AddArc(fX, fY, fDiameter, fDiameter, 180, 90);
				path.AddArc(fX + fWidth - fDiameter, fY, fDiameter, fDiameter, 270, 90);
				path.AddArc(fX + fWidth - fDiameter, fY + fHeight - fDiameter, fDiameter, fDiameter, 0, 90);
				path.AddArc(fX, fY + fHeight - fDiameter, fDiameter, fDiameter, 90, 90);
				path.CloseFigure();
				Gdiplus::SolidBrush backBrush(ToGdiplusColor(annotation.color, 255));
				graphics.FillPath(&backBrush, &path);
				nTextColor = IsLightColor(annotation.color) ? 0x000000 : 0xFFFFFF;
			}
			Gdiplus::SolidBrush brush(ToGdiplusColor(nTextColor, 255));
			graphics.DrawString(annotation.text.c_str(), -1, pFont.get(), ToGdiplusPoint(annotation.points[0]),
				Gdiplus::StringFormat::GenericTypographic(), &brush);
		}
		break;
	default:
		DrawTwoPointShape(graphics, annotation);
	}
}

void CAnnotationRenderer::RenderSelection(const CTarget& target, const Annotation& annotation, int nHandleSize) {
	Rect bounds = annotation.GetBounds();
	CRect rect = GetTargetRect(target, bounds, nHandleSize + 2);
	if (rect.IsRectEmpty()) {
		return;
	}
	CSectionGraphics section(target, rect); // no image transformation here - line width and handle size do not depend on the zoom
	Gdiplus::Graphics& graphics = section.Graphics();
	graphics.SetSmoothingMode(Gdiplus::SmoothingModeNone);

	// Black and white dashes are visible on any background
	Gdiplus::RectF frame((Gdiplus::REAL)(target.OriginX + bounds.left * target.ScaleX - rect.left), (Gdiplus::REAL)(target.OriginY + bounds.top * target.ScaleY - rect.top),
		(Gdiplus::REAL)(bounds.Width() * target.ScaleX), (Gdiplus::REAL)(bounds.Height() * target.ScaleY));
	Gdiplus::Pen blackPen(Gdiplus::Color(255, 0, 0, 0), 1);
	Gdiplus::Pen whitePen(Gdiplus::Color(255, 255, 255, 255), 1);
	whitePen.SetDashStyle(Gdiplus::DashStyleDash);
	graphics.DrawRectangle(&blackPen, frame);
	graphics.DrawRectangle(&whitePen, frame);

	Gdiplus::SolidBrush whiteBrush(Gdiplus::Color(255, 255, 255, 255));
	std::vector<Point> handles = annotation.GetHandles();
	for (size_t i = 0; i < handles.size(); i++) {
		Gdiplus::REAL fX = (Gdiplus::REAL)(target.OriginX + handles[i].x * target.ScaleX - rect.left - nHandleSize / 2);
		Gdiplus::REAL fY = (Gdiplus::REAL)(target.OriginY + handles[i].y * target.ScaleY - rect.top - nHandleSize / 2);
		graphics.FillRectangle(&whiteBrush, fX, fY, (Gdiplus::REAL)nHandleSize, (Gdiplus::REAL)nHandleSize);
		graphics.DrawRectangle(&blackPen, fX, fY, (Gdiplus::REAL)nHandleSize, (Gdiplus::REAL)nHandleSize);
	}
}

void CAnnotationRenderer::MeasureText(Annotation& annotation) {
	Gdiplus::Bitmap bitmap(1, 1, PixelFormat32bppRGB);
	Gdiplus::Graphics graphics(&bitmap);
	graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
	std::unique_ptr<Gdiplus::Font> pFont(CreateTextFont(annotation));
	Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
	format.SetFormatFlags(format.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
	Gdiplus::RectF rect;
	graphics.MeasureString(annotation.text.c_str(), -1, pFont.get(), Gdiplus::PointF(0, 0), &format, &rect);
	// Some additional space - with fractional scaling factors, the text may be slightly larger
	annotation.textWidth = rect.Width + annotation.width * 0.1;
	annotation.textHeight = rect.Height;
}
