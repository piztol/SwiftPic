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

static bool IsLightColor(unsigned int nColor, double dThreshold = 150) {
	return 0.299 * ((nColor >> 16) & 0xFF) + 0.587 * ((nColor >> 8) & 0xFF) + 0.114 * (nColor & 0xFF) > dThreshold;
}

static Gdiplus::PointF ToGdiplusPoint(const Point& p) {
	return Gdiplus::PointF((Gdiplus::REAL)p.x, (Gdiplus::REAL)p.y);
}

// The font family in the resources, NULL if the annotation uses another one or on errors.
// GDI+ drops a memory font when any family object of it is deleted: keep this one, and never call Font::GetFamily() for it.
static const Gdiplus::FontFamily* GetEmbeddedFamily(const Annotation& annotation) {
	if (annotation.fontName != CAnnotationRenderer::EMBEDDED_FONT) return NULL;
	static const Gdiplus::FontFamily* s_pFamily = []() {
		Gdiplus::PrivateFontCollection* pFonts = new Gdiplus::PrivateFontCollection();
		HMODULE hModule = ::GetModuleHandle(NULL);
		HRSRC hResource = ::FindResource(hModule, _T("ANNOTATION_FONT"), RT_RCDATA);
		HGLOBAL hData = (hResource == NULL) ? NULL : ::LoadResource(hModule, hResource);
		if (hData != NULL) pFonts->AddMemoryFont(::LockResource(hData), (INT)::SizeofResource(hModule, hResource));
		return new Gdiplus::FontFamily(CAnnotationRenderer::EMBEDDED_FONT, pFonts);
	}();
	return s_pFamily->IsAvailable() ? s_pFamily : NULL;
}

// The font size of text annotations is in pixels of the original image
static Gdiplus::Font* CreateTextFont(const Annotation& annotation) {
	Gdiplus::REAL fSize = (Gdiplus::REAL)max(1.0, annotation.FontSize());
	const Gdiplus::FontFamily* pEmbedded = GetEmbeddedFamily(annotation);
	if (pEmbedded != NULL) return new Gdiplus::Font(pEmbedded, fSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
	Gdiplus::Font* pFont = new Gdiplus::Font(annotation.fontName.empty() ? TEXT_FONT : annotation.fontName.c_str(), fSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
	if (!pFont->IsAvailable()) {
		delete pFont;
		pFont = new Gdiplus::Font(Gdiplus::FontFamily::GenericSansSerif(), fSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
	}
	return pFont;
}

// Text with a thin outline that makes it readable on every image
static void DrawOutlinedText(Gdiplus::Graphics& graphics, const Annotation& annotation, const Gdiplus::PointF& pos, const Gdiplus::StringFormat& format) {
	std::unique_ptr<Gdiplus::Font> pFont(CreateTextFont(annotation));
	Gdiplus::FontFamily family;
	const Gdiplus::FontFamily* pFamily = GetEmbeddedFamily(annotation);
	if (pFamily == NULL) {
		pFont->GetFamily(&family);
		pFamily = &family;
	}
	Gdiplus::GraphicsPath path;
	path.AddString(annotation.text.c_str(), -1, pFamily, pFont->GetStyle(), pFont->GetSize(), pos, &format);
	// black or white, whatever has the higher contrast to the text
	Gdiplus::Pen pen(ToGdiplusColor(IsLightColor(annotation.color, 120) ? 0x1C1C1C : 0xFFFFFF, 255), (Gdiplus::REAL)(2 * TEXT_OUTLINE * annotation.FontSize()));
	pen.SetLineJoin(Gdiplus::LineJoinRound);
	graphics.DrawPath(&pen, &path);
	Gdiplus::SolidBrush brush(ToGdiplusColor(annotation.color, 255));
	graphics.FillPath(&brush, &path); // DrawString() moves the letters by a part of a pixel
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

static void SetLineStyle(Gdiplus::Pen& pen, ELineStyle eStyle) {
	// lengths are multiples of the line width
	static const Gdiplus::REAL DASHED[] = { 3.2f, 2.2f }, DOTTED[] = { 1.0f, 1.2f };
	if (eStyle != LINE_Solid) {
		pen.SetDashCap((eStyle == LINE_Dotted) ? Gdiplus::DashCapRound : Gdiplus::DashCapFlat);
		pen.SetDashPattern((eStyle == LINE_Dotted) ? DOTTED : DASHED, 2);
	}
}

static void DrawFreehand(Gdiplus::Graphics& graphics, const Annotation& annotation, const Gdiplus::Color& color, bool bFlatEnds) {
	// Two identical points are not drawn by GDI+
	std::vector<Gdiplus::PointF> points;
	for (size_t i = 0; i < annotation.points.size(); i++) {
		Gdiplus::PointF p = ToGdiplusPoint(annotation.points[i]);
		if (points.empty() || !p.Equals(points.back())) {
			points.push_back(p);
		}
	}
	if (bFlatEnds) {
		// The ends are at a right angle to the last segment, small movements when pressing or releasing the button must not turn them
		double dMinLength = annotation.width / 2;
		while (points.size() > 2 && hypot(points[1].X - points[0].X, points[1].Y - points[0].Y) < dMinLength) {
			points.erase(points.begin() + 1);
		}
		while (points.size() > 2 && hypot(points[points.size() - 2].X - points.back().X, points[points.size() - 2].Y - points.back().Y) < dMinLength) {
			points.erase(points.end() - 2);
		}
	}
	if (points.size() == 1) {
		Gdiplus::SolidBrush brush(color);
		Gdiplus::REAL fSize = (Gdiplus::REAL)annotation.width;
		if (!bFlatEnds) graphics.FillEllipse(&brush, points[0].X - fSize / 2, points[0].Y - fSize / 2, fSize, fSize);
	} else if (points.size() > 1) {
		// All lines must be drawn with one single call, else the transparent color gets darker where the lines are connected
		Gdiplus::Pen pen(color, (Gdiplus::REAL)annotation.width);
		pen.SetStartCap(bFlatEnds ? Gdiplus::LineCapFlat : Gdiplus::LineCapRound);
		pen.SetEndCap(bFlatEnds ? Gdiplus::LineCapFlat : Gdiplus::LineCapRound);
		pen.SetLineJoin(Gdiplus::LineJoinRound);
		if (annotation.HasLineStyle()) SetLineStyle(pen, annotation.lineStyle);
		graphics.DrawLines(&pen, &(points[0]), (INT)points.size());
	}
}

static void AddRoundRect(Gdiplus::GraphicsPath& path, const Rect& rect, double dRadius) {
	Gdiplus::REAL fX = (Gdiplus::REAL)rect.left, fY = (Gdiplus::REAL)rect.top, fWidth = (Gdiplus::REAL)rect.Width(), fHeight = (Gdiplus::REAL)rect.Height();
	Gdiplus::REAL fDiameter = (Gdiplus::REAL)(2 * dRadius);
	path.AddArc(fX, fY, fDiameter, fDiameter, 180, 90);
	path.AddArc(fX + fWidth - fDiameter, fY, fDiameter, fDiameter, 270, 90);
	path.AddArc(fX + fWidth - fDiameter, fY + fHeight - fDiameter, fDiameter, fDiameter, 0, 90);
	path.AddArc(fX, fY + fHeight - fDiameter, fDiameter, fDiameter, 90, 90);
	path.CloseFigure();
}

static void FillOutline(Gdiplus::Graphics& graphics, const Gdiplus::Brush& brush, const std::vector<Point>& outline) {
	std::vector<Gdiplus::PointF> points;
	for (size_t i = 0; i < outline.size(); i++) {
		points.push_back(ToGdiplusPoint(outline[i]));
	}
	graphics.FillPolygon(&brush, points.data(), (INT)points.size());
}

// Straight line with whole dashes or dots at both ends
static void DrawStyledLine(Gdiplus::Graphics& graphics, const Gdiplus::Color& color, const Point& start, const Point& end, double dWidth, ELineStyle eStyle) {
	double dX = end.x - start.x, dY = end.y - start.y, dLength = sqrt(dX * dX + dY * dY);
	if (dLength <= 0) {
		return;
	}
	// lengths of a mark and of the gap behind it, adapted to the length of the line
	double dMark = ((eStyle == LINE_Dotted) ? 1.0 : 3.2) * dWidth, dGap = ((eStyle == LINE_Dotted) ? 1.2 : 2.2) * dWidth;
	int nCount = (eStyle == LINE_Solid) ? 1 : max(1, (int)((dLength + dGap) / (dMark + dGap) + 0.5));
	if (eStyle == LINE_Solid || (nCount == 1 && eStyle == LINE_Dashed)) {
		Gdiplus::Pen pen(color, (Gdiplus::REAL)dWidth);
		graphics.DrawLine(&pen, ToGdiplusPoint(start), ToGdiplusPoint(end));
		return;
	}
	double dStep = (nCount == 1) ? 0 : (dLength - dMark) / (nCount - 1);
	dX /= dLength;
	dY /= dLength;
	Gdiplus::Pen pen(color, (Gdiplus::REAL)dWidth);
	Gdiplus::SolidBrush brush(color);
	for (int i = 0; i < nCount; i++) {
		double dPos = i * dStep;
		if (eStyle == LINE_Dotted) {
			dPos += dWidth / 2;
			graphics.FillEllipse(&brush, (Gdiplus::REAL)(start.x + dPos * dX - dWidth / 2), (Gdiplus::REAL)(start.y + dPos * dY - dWidth / 2), (Gdiplus::REAL)dWidth, (Gdiplus::REAL)dWidth);
		} else {
			graphics.DrawLine(&pen, ToGdiplusPoint(Point(start.x + dPos * dX, start.y + dPos * dY)), ToGdiplusPoint(Point(start.x + (dPos + dMark) * dX, start.y + (dPos + dMark) * dY)));
		}
	}
}

static void DrawArrow(Gdiplus::Graphics& graphics, const Annotation& annotation, const Gdiplus::Color& color) {
	Gdiplus::SolidBrush brush(color);
	if (annotation.arrowKind == ARROW_OneHead && annotation.lineStyle == LINE_Solid && annotation.text.empty()) {
		FillOutline(graphics, brush, GetArrowOutline(annotation.points[0], annotation.points[1], annotation.width));
		return;
	}
	ArrowLayout layout(annotation);
	if (layout.length <= 0) {
		return;
	}
	// the shaft ends within the heads, dots end before them
	const double HEAD_LENGTH = (annotation.lineStyle == LINE_Dotted) ? 5.6 : 4.5;
	bool bTwoHeads = annotation.arrowKind != ARROW_OneHead;
	double dStart = bTwoHeads ? layout.tipDistance + HEAD_LENGTH * layout.unit : 0, dEnd = layout.length - layout.tipDistance - HEAD_LENGTH * layout.unit;
	auto DrawPart = [&](double dFrom, double dTo) {
		if (dTo > dFrom) DrawStyledLine(graphics, color, layout.At(annotation, dFrom, 0), layout.At(annotation, dTo, 0), layout.unit, annotation.lineStyle);
	};
	if (layout.labelInGap) {
		DrawPart(dStart, layout.gapStart);
		DrawPart(layout.gapEnd, dEnd);
	} else {
		DrawPart(dStart, dEnd);
	}
	FillOutline(graphics, brush, GetArrowHead(layout.At(annotation, layout.length - layout.tipDistance, 0), layout.directionX, layout.directionY, layout.unit));
	if (bTwoHeads) {
		FillOutline(graphics, brush, GetArrowHead(layout.At(annotation, layout.tipDistance, 0), -layout.directionX, -layout.directionY, layout.unit));
	}
	if (annotation.arrowKind == ARROW_Dimension) {
		Gdiplus::Pen barPen(color, (Gdiplus::REAL)(1.2 * layout.unit));
		double dHalf = layout.BarHeight() / 2;
		for (double dPos : { 0.0, layout.length }) {
			graphics.DrawLine(&barPen, ToGdiplusPoint(layout.At(annotation, dPos, -dHalf)), ToGdiplusPoint(layout.At(annotation, dPos, dHalf)));
		}
	}
	if (!annotation.text.empty()) {
		Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
		format.SetAlignment(Gdiplus::StringAlignmentCenter);
		format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
		Gdiplus::GraphicsState state = graphics.Save();
		graphics.TranslateTransform((Gdiplus::REAL)layout.labelCenter.x, (Gdiplus::REAL)layout.labelCenter.y);
		graphics.RotateTransform((Gdiplus::REAL)layout.labelAngle);
		DrawOutlinedText(graphics, annotation, Gdiplus::PointF(0, 0), format);
		graphics.Restore(state);
	}
}

static void DrawTwoPointShape(Gdiplus::Graphics& graphics, const Annotation& annotation) {
	if (annotation.points.size() != 2) {
		return;
	}
	Gdiplus::Color color = ToGdiplusColor(annotation.color, 255);
	Gdiplus::SolidBrush brush(color);
	Gdiplus::Pen pen(color, (Gdiplus::REAL)annotation.width);
	SetLineStyle(pen, annotation.lineStyle);
	Rect rect = Rect::FromPoints(annotation.points[0], annotation.points[1]);
	Gdiplus::RectF rectF((Gdiplus::REAL)rect.left, (Gdiplus::REAL)rect.top, (Gdiplus::REAL)rect.Width(), (Gdiplus::REAL)rect.Height());

	switch (annotation.type) {
	case TYPE_Line:
		if (annotation.lineStyle != LINE_Solid) {
			DrawStyledLine(graphics, color, annotation.points[0], annotation.points[1], annotation.width, annotation.lineStyle);
			break;
		}
		pen.SetStartCap(Gdiplus::LineCapRound);
		pen.SetEndCap(Gdiplus::LineCapRound);
		graphics.DrawLine(&pen, ToGdiplusPoint(annotation.points[0]), ToGdiplusPoint(annotation.points[1]));
		break;
	case TYPE_Arrow:
		DrawArrow(graphics, annotation, color);
		break;
	case TYPE_Rectangle:
		{
			double dRadius = min(annotation.cornerRadius, 0.25 * min(rect.Width(), rect.Height()));
			Gdiplus::GraphicsPath path;
			if (dRadius > 0) {
				AddRoundRect(path, rect, dRadius);
			} else {
				path.AddRectangle(rectF); // while starting to draw
			}
			if (annotation.filled) {
				graphics.FillPath(&brush, &path);
			}
			graphics.DrawPath(&pen, &path);
		}
		break;
	case TYPE_Ellipse:
		if (annotation.filled) {
			graphics.FillEllipse(&brush, rectF);
		}
		graphics.DrawEllipse(&pen, rectF);
		break;
	}
}

// White or black number in a filled circle
static void DrawNumber(Gdiplus::Graphics& graphics, const Annotation& annotation) {
	Gdiplus::REAL fSize = (Gdiplus::REAL)annotation.width, fX = (Gdiplus::REAL)annotation.points[0].x, fY = (Gdiplus::REAL)annotation.points[0].y;
	Gdiplus::SolidBrush brush(ToGdiplusColor(annotation.color, 255));
	graphics.FillEllipse(&brush, fX - fSize / 2, fY - fSize / 2, fSize, fSize);

	// drawn as a path, this allows to center the visible part of the digits
	static const double FONT_SIZES[] = { 0.62, 0.52, 0.40, 0.31 };
	Gdiplus::FontFamily family(TEXT_FONT);
	Gdiplus::GraphicsPath path;
	path.AddString(annotation.text.c_str(), -1, family.IsAvailable() ? &family : Gdiplus::FontFamily::GenericSansSerif(), Gdiplus::FontStyleRegular,
		fSize * (Gdiplus::REAL)FONT_SIZES[min((size_t)3, max((size_t)1, annotation.text.size()) - 1)], Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic());
	Gdiplus::RectF bounds;
	path.GetBounds(&bounds);
	Gdiplus::Matrix matrix;
	matrix.Translate(fX - bounds.X - bounds.Width / 2, fY - bounds.Y - bounds.Height / 2);
	path.Transform(&matrix);
	Gdiplus::SolidBrush textBrush(ToGdiplusColor(IsLightColor(annotation.color) ? 0x000000 : 0xFFFFFF, 255));
	graphics.FillPath(&textBrush, &path);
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
		DrawFreehand(graphics, annotation, ToGdiplusColor(annotation.color, 255), false);
		break;
	case TYPE_Highlighter:
		if (annotation.IsHighlighterBox()) {
			Rect box = annotation.GetBounds();
			Gdiplus::SolidBrush brush(ToGdiplusColor(annotation.color, HIGHLIGHTER_ALPHA));
			graphics.FillRectangle(&brush, (Gdiplus::REAL)box.left, (Gdiplus::REAL)box.top, (Gdiplus::REAL)box.Width(), (Gdiplus::REAL)box.Height());
		} else {
			DrawFreehand(graphics, annotation, ToGdiplusColor(annotation.color, HIGHLIGHTER_ALPHA), true);
		}
		break;
	case TYPE_Text:
		{
			if (annotation.filled) {
				std::unique_ptr<Gdiplus::Font> pFont(CreateTextFont(annotation));
				Rect box = annotation.GetBounds();
				Gdiplus::GraphicsPath path;
				AddRoundRect(path, box, annotation.width * 0.2);
				Gdiplus::SolidBrush backBrush(ToGdiplusColor(annotation.color, 255));
				graphics.FillPath(&backBrush, &path);
				Gdiplus::SolidBrush brush(ToGdiplusColor(IsLightColor(annotation.color) ? 0x000000 : 0xFFFFFF, 255));
				graphics.DrawString(annotation.text.c_str(), -1, pFont.get(), ToGdiplusPoint(annotation.points[0]),
					Gdiplus::StringFormat::GenericTypographic(), &brush);
			} else {
				DrawOutlinedText(graphics, annotation, ToGdiplusPoint(annotation.points[0]), *Gdiplus::StringFormat::GenericTypographic());
			}
		}
		break;
	case TYPE_Number:
		DrawNumber(graphics, annotation);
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
	for (size_t i = 0; i < handles.size() && nHandleSize > 0; i++) {
		Gdiplus::REAL fX = (Gdiplus::REAL)(target.OriginX + handles[i].x * target.ScaleX - rect.left - nHandleSize / 2);
		Gdiplus::REAL fY = (Gdiplus::REAL)(target.OriginY + handles[i].y * target.ScaleY - rect.top - nHandleSize / 2);
		graphics.FillRectangle(&whiteBrush, fX, fY, (Gdiplus::REAL)nHandleSize, (Gdiplus::REAL)nHandleSize);
		graphics.DrawRectangle(&blackPen, fX, fY, (Gdiplus::REAL)nHandleSize, (Gdiplus::REAL)nHandleSize);
	}
}

void CAnnotationRenderer::RenderDeleteButton(const CTarget& target, CPoint center, int nRadius, bool bHighlight) {
	CRect rect(center.x - nRadius - 2, center.y - nRadius - 2, center.x + nRadius + 2, center.y + nRadius + 2);
	if (!rect.IntersectRect(rect, CRect(CPoint(0, 0), target.Size))) {
		return;
	}
	CSectionGraphics section(target, rect);
	Gdiplus::Graphics& graphics = section.Graphics();
	Gdiplus::REAL fX = (Gdiplus::REAL)(center.x - rect.left), fY = (Gdiplus::REAL)(center.y - rect.top), fRadius = (Gdiplus::REAL)nRadius;
	Gdiplus::SolidBrush brush(bHighlight ? Gdiplus::Color(255, 0xC4, 0x2B, 0x1C) : Gdiplus::Color(255, 0x31, 0x38, 0x36));
	Gdiplus::Pen pen(Gdiplus::Color(255, 255, 255, 255), fRadius * 0.17f);
	graphics.FillEllipse(&brush, fX - fRadius, fY - fRadius, 2 * fRadius, 2 * fRadius);
	graphics.DrawEllipse(&pen, fX - fRadius, fY - fRadius, 2 * fRadius, 2 * fRadius);
	Gdiplus::REAL fCross = fRadius * 0.38f;
	pen.SetStartCap(Gdiplus::LineCapRound);
	pen.SetEndCap(Gdiplus::LineCapRound);
	graphics.DrawLine(&pen, fX - fCross, fY - fCross, fX + fCross, fY + fCross);
	graphics.DrawLine(&pen, fX - fCross, fY + fCross, fX + fCross, fY - fCross);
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
	annotation.textWidth = rect.Width + ((annotation.type == TYPE_Text) ? annotation.width * 0.1 : 0);
	annotation.textHeight = rect.Height;
}

// Measures parts of the lines of a text annotation, with the same settings as used for drawing
class CTextMeasurer {
public:
	CTextMeasurer(const Annotation& annotation) : m_annotation(annotation), m_bitmap(1, 1, PixelFormat32bppRGB), m_graphics(&m_bitmap),
		m_pFont(CreateTextFont(annotation)), m_format(Gdiplus::StringFormat::GenericTypographic()) {
		m_graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
		m_format.SetFormatFlags(m_format.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
	}

	double LineHeight() { return m_pFont->GetHeight(&m_graphics); }

	double Width(size_t nStart, size_t nEnd) {
		if (nEnd <= nStart) {
			return 0;
		}
		Gdiplus::RectF rect;
		m_graphics.MeasureString(m_annotation.text.c_str() + nStart, (INT)(nEnd - nStart), m_pFont.get(), Gdiplus::PointF(0, 0), &m_format, &rect);
		return rect.Width;
	}

	size_t LineEnd(size_t nStart) {
		size_t nEnd = m_annotation.text.find(L'\n', nStart);
		return (nEnd == std::wstring::npos) ? m_annotation.text.size() : nEnd;
	}

private:
	const Annotation& m_annotation;
	Gdiplus::Bitmap m_bitmap;
	Gdiplus::Graphics m_graphics;
	std::unique_ptr<Gdiplus::Font> m_pFont;
	Gdiplus::StringFormat m_format;
};

Rect CAnnotationRenderer::GetTextCaret(const Annotation& annotation, int nIndex) {
	CTextMeasurer measurer(annotation);
	size_t nStart = 0, nPos = min((size_t)max(0, nIndex), annotation.text.size());
	double dY = annotation.points[0].y, dHeight = measurer.LineHeight();
	for (size_t nEnd = measurer.LineEnd(0); nEnd < nPos; nEnd = measurer.LineEnd(nStart)) {
		nStart = nEnd + 1;
		dY += dHeight;
	}
	double dX = annotation.points[0].x + measurer.Width(nStart, nPos);
	return Rect(dX, dY, dX, dY + dHeight);
}

int CAnnotationRenderer::GetTextIndex(const Annotation& annotation, const Point& p) {
	CTextMeasurer measurer(annotation);
	size_t nStart = 0, nEnd = measurer.LineEnd(0);
	for (double dY = p.y - annotation.points[0].y - measurer.LineHeight(); dY > 0 && nEnd < annotation.text.size(); dY -= measurer.LineHeight()) {
		nStart = nEnd + 1;
		nEnd = measurer.LineEnd(nStart);
	}
	// the widths are increasing
	double dX = p.x - annotation.points[0].x;
	size_t nLow = nStart, nHigh = nEnd;
	while (nLow < nHigh) {
		size_t nMiddle = (nLow + nHigh) / 2;
		if ((measurer.Width(nStart, nMiddle) + measurer.Width(nStart, nMiddle + 1)) / 2 < dX) {
			nLow = nMiddle + 1;
		} else {
			nHigh = nMiddle;
		}
	}
	return (int)nLow;
}

void CAnnotationRenderer::RenderTextRange(const CTarget& target, const Annotation& annotation, int nStart, int nEnd, bool bUnderline) {
	CRect rect = GetTargetRect(target, annotation.GetBounds(), 2);
	if (rect.IsRectEmpty() || nStart >= nEnd) {
		return;
	}
	CTextMeasurer measurer(annotation);
	CSectionGraphics section(target, rect);
	section.SetImageTransform(target, rect);
	Gdiplus::SolidBrush brush(bUnderline ? Gdiplus::Color(255, 128, 128, 128) : Gdiplus::Color(110, 0, 120, 215));
	double dHeight = measurer.LineHeight(), dY = annotation.points[0].y;
	for (size_t nLine = 0; nLine < (size_t)nEnd; dY += dHeight) {
		size_t nLineEnd = measurer.LineEnd(nLine);
		size_t nFrom = max(nLine, (size_t)nStart), nTo = min(nLineEnd, (size_t)nEnd);
		if (nFrom < nTo) {
			double dThickness = bUnderline ? max(1 / target.ScaleY, dHeight * 0.04) : dHeight;
			section.Graphics().FillRectangle(&brush, (Gdiplus::REAL)(annotation.points[0].x + measurer.Width(nLine, nFrom)), (Gdiplus::REAL)(dY + dHeight - dThickness),
				(Gdiplus::REAL)measurer.Width(nFrom, nTo), (Gdiplus::REAL)dThickness);
		}
		nLine = nLineEnd + 1;
	}
}
