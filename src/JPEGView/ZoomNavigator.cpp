#include "StdAfx.h"
#include "ZoomNavigator.h"
#include "JPEGImage.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include <math.h>

// in 96 DPI, size of the square that the thumbnail fits into
static const int THUMB_SIZE_MAX = 132;
static const int THUMB_SIZE_MIN = 88;
static const int THUMB_WINDOW_WIDTH = 1400; // width of the image area where the maximal size is reached
static const int THUMB_MARGIN = 16; // distance to the borders of the image area and to the toolbar

// Opacity of the thumbnail while it is not used
static const BYTE THUMB_ALPHA_IDLE = 150;

CZoomNavigator::CZoomNavigator() {
	m_lastSectionRect = CRect(0, 0, 0, 0);
	m_lastNavigatorRect = CRect(0, 0, 0, 0);
	m_lastPanRectPoint = CPoint(-1, -1);
}

CRectF CZoomNavigator::GetVisibleRect(CSize sizeFull, CSize sizeClipped, CPoint offset) {
	float fLeft = (float)offset.x/sizeFull.cx;
	float fTop = (float)offset.y/sizeFull.cy;
	return CRectF(fLeft, fTop, fLeft + (float)sizeClipped.cx/sizeFull.cx, fTop + (float)sizeClipped.cy/sizeFull.cy);
}

CRect CZoomNavigator::GetNavigatorRect(CJPEGImage* pImage, const CRect& panelRect, const CRect& navigatorRect) {
	int nThumbSize = HelpersGUI::ScaleToScreen(THUMB_SIZE_MAX) * panelRect.Width() / max(1, HelpersGUI::ScaleToScreen(THUMB_WINDOW_WIDTH));
	nThumbSize = min(HelpersGUI::ScaleToScreen(THUMB_SIZE_MAX), max(HelpersGUI::ScaleToScreen(THUMB_SIZE_MIN), nThumbSize));
	double dZoom;
	CSize size = Helpers::GetImageRect(pImage->OrigWidth(), pImage->OrigHeight(), nThumbSize, nThumbSize, Helpers::ZM_FitToScreenNoZoom, dZoom);
	size.cx = max(1, size.cx);
	size.cy = max(1, size.cy);
	const int nMargin = HelpersGUI::ScaleToScreen(THUMB_MARGIN);
	int nRight = panelRect.right - nMargin, nBottom = panelRect.bottom - nMargin;
	if (nRight - size.cx - nMargin < navigatorRect.right && nBottom > navigatorRect.top) {
		nBottom = navigatorRect.top - nMargin / 2; // above the toolbar
	}
	return CRect(nRight - size.cx, nBottom - size.cy, nRight, nBottom);
}

void CZoomNavigator::PaintZoomNavigator(CJPEGImage* pImage, const CRectF& visRect, const CRect& navigatorRect,
										const CPoint& mousePt,
										const CImageProcessingParams& processingParams,
										EProcessingFlags eFlags, double dRotation, const CTrapezoid* pTrapezoid, 
										bool bInUse, const CBackgroundImage& background, HBRUSH hBackgroundBrush, CPaintDC& paintDC) {
	
	void* pDIBData = (fabs(dRotation) > 1e-3) ?
		pImage->GetThumbnailDIBRotated(navigatorRect.Size(), processingParams, eFlags, dRotation) :
		(pTrapezoid != NULL) ?
		pImage->GetThumbnailDIBTrapezoid(navigatorRect.Size(), processingParams, eFlags, *pTrapezoid) :
		pImage->GetThumbnailDIB(navigatorRect.Size(), processingParams, eFlags);

	// Paint the DIB
	if (pDIBData != NULL) {
		// Everything is painted into a bitmap first, to be able to blend it with the image below without flickering
		CRect frameRect(navigatorRect);
		frameRect.InflateRect(1, 1);
		CDC dc, dcThumb;
		CBitmap bitmap, bitmapThumb;
		dc.CreateCompatibleDC(paintDC);
		dcThumb.CreateCompatibleDC(paintDC);
		bitmap.CreateCompatibleBitmap(paintDC, frameRect.Width(), frameRect.Height());
		bitmapThumb.CreateCompatibleBitmap(paintDC, frameRect.Width(), frameRect.Height());
		if (dc.IsNull() || dcThumb.IsNull() || bitmap.IsNull() || bitmapThumb.IsNull()) {
			return;
		}
		HBITMAP hOldBitmap = dc.SelectBitmap(bitmap), hOldBitmapThumb = dcThumb.SelectBitmap(bitmapThumb);
		dc.SetWindowOrg(frameRect.TopLeft());
		dcThumb.SetWindowOrg(frameRect.TopLeft());
		int xDest = navigatorRect.left;
		int yDest = navigatorRect.top;
		int xSize = navigatorRect.Width();
		int ySize = navigatorRect.Height();
		BITMAPINFO bmInfo{ 0 };
		bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmInfo.bmiHeader.biWidth = xSize;
		bmInfo.bmiHeader.biHeight = -ySize;
		bmInfo.bmiHeader.biPlanes = 1;
		bmInfo.bmiHeader.biBitCount = 32;
		bmInfo.bmiHeader.biCompression = BI_RGB;
		dcThumb.SetDIBitsToDevice(xDest, yDest, xSize, ySize, 0, 0, 0, ySize, pDIBData, 
			&bmInfo, DIB_RGB_COLORS);
		HGDIOBJ hOldBrushThumb = dcThumb.SelectStockBrush(HOLLOW_BRUSH), hOldPenThumb = dcThumb.SelectStockPen(WHITE_PEN);
		HelpersGUI::DrawRectangle(dcThumb, frameRect);

		dc.FillRect(&frameRect, hBackgroundBrush);
		if (background.pDIB != NULL) {
			dc.SetDIBitsToDevice(background.Start.x, background.Start.y, background.Size.cx, background.Size.cy, 0, 0, 0, background.Size.cy,
				background.pDIB, &background.Info, DIB_RGB_COLORS);
		}
		BLENDFUNCTION blend = { AC_SRC_OVER, 0, (BYTE)(bInUse ? 255 : THUMB_ALPHA_IDLE), 0 };
		dc.AlphaBlend(frameRect.left, frameRect.top, frameRect.Width(), frameRect.Height(), dcThumb, frameRect.left, frameRect.top, frameRect.Width(), frameRect.Height(), blend);
		dcThumb.SelectBrush((HBRUSH)hOldBrushThumb);
		dcThumb.SelectPen((HPEN)hOldPenThumb);
		dcThumb.SelectBitmap(hOldBitmapThumb);
		HGDIOBJ hOldBrush = dc.SelectStockBrush(HOLLOW_BRUSH), hOldPen = dc.SelectStockPen(WHITE_PEN);

		CRect rectVisible(xDest + (int)(xSize*visRect.Left + 0.5f), yDest + (int)(ySize*visRect.Top + 0.5f),
			xDest + (int)(xSize*visRect.Right + 0.5f), yDest + (int)(ySize*visRect.Bottom + 0.5f));

		m_lastSectionRect = rectVisible;

		rectVisible.InflateRect(1, 1);
		dc.SelectStockPen(BLACK_PEN);
		dc.Rectangle(&rectVisible);
		rectVisible.InflateRect(-2, -2);
		dc.Rectangle(&rectVisible);
		rectVisible.InflateRect(1, 1);
		dc.SelectStockPen(WHITE_PEN);
		dc.Rectangle(&rectVisible);

		m_lastNavigatorRect = CRect(xDest, yDest, xDest + xSize, yDest + ySize);
		if (m_lastNavigatorRect.PtInRect(mousePt)) {
			PaintPanRectangle(dc, m_lastPanRectPoint);
		} else {
			m_lastPanRectPoint = CPoint(-1, -1);
		}
		paintDC.BitBlt(frameRect.left, frameRect.top, frameRect.Width(), frameRect.Height(), dc, frameRect.left, frameRect.top, SRCCOPY);
		dc.SelectBrush((HBRUSH)hOldBrush);
		dc.SelectPen((HPEN)hOldPen);
		dc.SelectBitmap(hOldBitmap);
	}
}

void CZoomNavigator::PaintPanRectangle(CDC& dc, const CPoint& centerPt) {
	HBRUSH hOldBrush = dc.SelectStockBrush(HOLLOW_BRUSH);
	LOGBRUSH brush;
	brush.lbColor = RGB(255, 255, 255);
	brush.lbStyle = BS_SOLID;
	HPEN hPen = ::ExtCreatePen(PS_COSMETIC | PS_ALTERNATE, 1, &brush, 0, 0);
	HPEN hOldPen = dc.SelectPen(hPen);
	int nOldMode = dc.SetROP2(R2_XORPEN);
	dc.SetBkMode(OPAQUE);
	dc.SetBkColor(0);
	CPoint center = centerPt;
	if (centerPt.x == -1 && centerPt.y == -1) {
		center = m_lastPanRectPoint;
	}
	if (!(center.x == -1 && center.y == -1)) {
		int x1 = center.x - m_lastSectionRect.Width() / 2;
		int y1 = center.y - m_lastSectionRect.Height() / 2;
		if (x1 < m_lastNavigatorRect.left) {
			x1 = m_lastNavigatorRect.left;
		}
		if (x1 + m_lastSectionRect.Width() > m_lastNavigatorRect.right) {
			x1 = m_lastNavigatorRect.right - m_lastSectionRect.Width();
		}
		if (y1 < m_lastNavigatorRect.top) {
			y1 = m_lastNavigatorRect.top;
		}
		if (y1 + m_lastSectionRect.Height() > m_lastNavigatorRect.bottom) {
			y1 = m_lastNavigatorRect.bottom - m_lastSectionRect.Height();
		}
		dc.Rectangle(x1, y1, x1 + m_lastSectionRect.Width(), y1 + m_lastSectionRect.Height());
	}
	dc.SetROP2(nOldMode);
	dc.SelectBrush(hOldBrush);
	dc.SelectPen(hOldPen);
	::DeleteObject(hPen);
	m_lastPanRectPoint = centerPt;
}

