#include "StdAfx.h"
#include "MagnifierLens.h"
#include "JPEGImage.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "MaxImageDef.h"
#include <vector>

int CMagnifierLens::Radius(const CRect& clipRect) {
	return max(20, min(HelpersGUI::ScaleToScreen(120), min(clipRect.Width(), clipRect.Height()) / 3));
}

int CMagnifierLens::LabelHeight() {
	return HelpersGUI::ScaleToScreen(22);
}

CRect CMagnifierLens::BoundingRect(const CRect& clipRect) const {
	int nExtent = Radius(clipRect) + HelpersGUI::ScaleToScreen(4);
	CRect rect(m_center.x - nExtent, m_center.y - nExtent, m_center.x + nExtent, m_center.y + nExtent);
	rect.InflateRect(0, LabelHeight()); // the label is at the top or at the bottom
	rect.IntersectRect(rect, clipRect);
	return rect;
}

void CMagnifierLens::Paint(CDC& dc, CJPEGImage& image, const CRect& clipRect, const CRect& imageRect,
	const CImageProcessingParams& params, EProcessingFlags eFlags, COLORREF backColor) {
	if (imageRect.IsRectEmpty()) {
		return;
	}
	// Original size, but always at least twice as large as the image on the screen
	double dImageZoom = (double)imageRect.Width() / image.OrigWidth();
	double dZoom = max(1.0, 2 * dImageZoom);
	dZoom = min(dZoom, (double)MAX_IMAGE_DIMENSION / max(image.OrigWidth(), image.OrigHeight()));
	CSize fullSize(max(1, (int)(image.OrigWidth() * dZoom + 0.5)), max(1, (int)(image.OrigHeight() * dZoom + 0.5)));

	int nRadius = Radius(clipRect);
	CRect lensRect(m_center.x - nRadius, m_center.y - nRadius, m_center.x + nRadius, m_center.y + nRadius);

	// The point below the mouse stays below the mouse
	CPoint origin((int)floor((m_center.x + 0.5 - imageRect.left) / imageRect.Width() * fullSize.cx) - nRadius,
		(int)floor((m_center.y + 0.5 - imageRect.top) / imageRect.Height() * fullSize.cy) - nRadius);
	CRect section(origin, lensRect.Size());
	section.IntersectRect(CRect(section), CRect(CPoint(0, 0), fullSize));

	int nSavedDC = dc.SaveDC();
	dc.IntersectClipRect(&clipRect);

	int nSavedLens = dc.SaveDC();
	CRgn region;
	region.CreateEllipticRgn(lensRect.left, lensRect.top, lensRect.right + 1, lensRect.bottom + 1);
	::ExtSelectClipRgn(dc, region, RGN_AND);
	dc.FillSolidRect(&lensRect, backColor);
	if (!section.IsRectEmpty()) {
		std::vector<uint32> pixels;
		if (image.GetSectionDIB(fullSize, section.Size(), section.TopLeft(), params, eFlags, pixels)) {
			BITMAPINFO bmInfo{ 0 };
			bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmInfo.bmiHeader.biWidth = section.Width();
			bmInfo.bmiHeader.biHeight = -section.Height();
			bmInfo.bmiHeader.biPlanes = 1;
			bmInfo.bmiHeader.biBitCount = 32;
			bmInfo.bmiHeader.biCompression = BI_RGB;
			dc.SetDIBitsToDevice(lensRect.left + section.left - origin.x, lensRect.top + section.top - origin.y,
				section.Width(), section.Height(), 0, 0, 0, section.Height(), pixels.data(), &bmInfo, DIB_RGB_COLORS);
		}
	}
	dc.RestoreDC(nSavedLens);

	// A white and a dark ring, visible on all images
	int nRing = HelpersGUI::ScaleToScreen(3), nEdge = max(1, HelpersGUI::ScaleToScreen(1));
	CRect ringRect(lensRect);
	ringRect.InflateRect(nEdge, nEdge);
	UITheme::FrameRoundRect(dc, ringRect, ringRect.Width() * 0.5f, RGB(31, 43, 42), (float)(nEdge + 1));
	UITheme::FrameRoundRect(dc, lensRect, lensRect.Width() * 0.5f, RGB(255, 255, 255), (float)nRing);

	// Label with the zoom
	CString sZoom;
	sZoom.Format(_T("%d %%"), (int)(dZoom * 100 + 0.5));
	HelpersGUI::SelectDefaultGUIFont(dc);
	CRect textRect(0, 0, 0, 0);
	dc.DrawText(sZoom, -1, &textRect, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
	int nHeight = max(LabelHeight(), textRect.Height() + 2), nWidth = textRect.Width() + nHeight;
	int nTop = lensRect.bottom - nHeight / 2;
	if (nTop + nHeight > clipRect.bottom) nTop = lensRect.top - nHeight / 2;
	CRect labelRect(CPoint(m_center.x - nWidth / 2, nTop), CSize(nWidth, nHeight));
	UITheme::FillRoundRect(dc, labelRect, nHeight * 0.5f, RGB(31, 43, 42), RGB(31, 43, 42));
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(RGB(255, 255, 255));
	dc.DrawText(sZoom, -1, &labelRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	dc.RestoreDC(nSavedDC);
	m_paintedRect = BoundingRect(clipRect);
}
