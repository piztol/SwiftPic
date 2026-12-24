#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "JPEGImage.h"
#include "ZoomNavigatorCtl.h"
#include "NavigationPanelCtl.h"
#include "CropPanelCtl.h"
#include "AnnotationPanelCtl.h"
#include "TiltCorrectionPanelCtl.h"
#include "SettingsProvider.h"
#include "Panel.h"

CZoomNavigatorCtl::CZoomNavigatorCtl(CMainDlg* pMainDlg, CPanel* pImageProcPanel, CPanel* pNavigationPanel) {
	m_pMainDlg = pMainDlg;
	m_pImageProcPanel = pImageProcPanel;
	m_pNavigationPanel = pNavigationPanel;
	m_bDragging = false;
	m_capturedPosZoomNavSection = CPoint(0, 0);
}

// The thumbnail is not shown if nearly the whole image is visible anyway
static const double MAX_VISIBLE_PART = 0.9;

bool CZoomNavigatorCtl::IsVisible() {
	if (!IsActive()) {
		return false;
	}
	if (m_bDragging) {
		return true;
	}
	if (m_pMainDlg->IsInMovieMode() || m_pMainDlg->IsCropping() || m_pMainDlg->GetCropPanelCtl()->IsVisible() || m_pMainDlg->GetAnnotationPanelCtl()->IsVisible() ||
		m_pMainDlg->GetTiltCorrectionPanelCtl()->IsVisible()) {
		return false;
	}
	const CSize& virtualImageSize = m_pMainDlg->VirtualImageSize();
	const CRect& clientRect = m_pMainDlg->ClientRect();
	if (virtualImageSize.cx <= 0 || virtualImageSize.cy <= 0) {
		return false;
	}
	double dVisiblePart = min(1.0, (double)clientRect.Width() / virtualImageSize.cx) * min(1.0, (double)clientRect.Height() / virtualImageSize.cy);
	CRect rect = PanelRect();
	return dVisiblePart < MAX_VISIBLE_PART && rect.Width() * 2 < clientRect.Width() && rect.top > clientRect.top + rect.Height();
}

bool CZoomNavigatorCtl::IsInUse() {
	return m_bDragging || m_pMainDlg->IsDoDragging() || m_pMainDlg->IsInZooming() || m_pMainDlg->IsShowZoomFactor() || PanelRect().PtInRect(m_pMainDlg->GetMousePos());
}

bool CZoomNavigatorCtl::IsActive() {
	return m_pMainDlg->GetCurrentImage() != NULL;
}

CRect CZoomNavigatorCtl::PanelRect() {
	if (IsActive()) {
		CRect rect = CZoomNavigator::GetNavigatorRect(m_pMainDlg->GetCurrentImage(), m_pImageProcPanel->PanelRect(), m_pNavigationPanel->PanelRect());
		rect.InflateRect(1, 1);
		return rect;
	}
	return CRect(0, 0, 0, 0);
}

void CZoomNavigatorCtl::StartDragging(int nX, int nY) {
	m_bDragging = true;
	m_capturedPosZoomNavSection = m_zoomNavigator.LastVisibleRect().TopLeft();
}

void CZoomNavigatorCtl::DoDragging(int nDeltaX, int nDeltaY) {
	if (m_bDragging) {
		const CSize& virtualImageSize = m_pMainDlg->VirtualImageSize();
		int nNewX = m_capturedPosZoomNavSection.x + nDeltaX;
		int nNewY = m_capturedPosZoomNavSection.y + nDeltaY;
		CRect fullRect = CZoomNavigator::GetNavigatorRect(m_pMainDlg->GetCurrentImage(), m_pImageProcPanel->PanelRect(), m_pNavigationPanel->PanelRect());
		CPoint newOffsets = CJPEGImage::ConvertOffset(fullRect.Size(), m_zoomNavigator.LastVisibleRect().Size(), CPoint(nNewX - fullRect.left, nNewY - fullRect.top));
		m_pMainDlg->PerformPan((int)(newOffsets.x * (float)virtualImageSize.cx/fullRect.Width()), 
			(int)(newOffsets.y * (float)virtualImageSize.cy/fullRect.Height()), true);
	}
}

void CZoomNavigatorCtl::EndDragging() {
	m_bDragging = false;
	m_zoomNavigator.ClearLastPanRectPoint();
	InvalidateZoomNavigatorRect();
}

bool CZoomNavigatorCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnDown) {
		// Check if clicking in thumbnail image
		bool bClickInZoomNavigatorThumbnail = IsPointInZoomNavigatorThumbnail(CPoint(nX, nY));
		if (bClickInZoomNavigatorThumbnail) {
			CPoint centerOfVisibleRect = m_zoomNavigator.LastVisibleRect().CenterPoint();
			m_pMainDlg->StartDragging(nX + (centerOfVisibleRect.x - nX), nY + (centerOfVisibleRect.y - nY), true);
			m_pMainDlg->DoDragging();
			m_pMainDlg->EndDragging();
			m_zoomNavigator.ClearLastPanRectPoint();
			m_pMainDlg->UpdateWindow(); // force repainting to update zoom navigator
			m_pMainDlg->StartDragging(nX, nY, true);
			return true;
		}
	}
	return false;
}

bool CZoomNavigatorCtl::OnMouseMove(int nOldX, int nOldY) {
	CPoint mousePos = m_pMainDlg->GetMousePos();
	bool bVisible = IsVisible();
	CRect hotArea = PanelRect();
	BOOL bMouseInHotArea = bVisible && hotArea.PtInRect(mousePos);
	if (bMouseInHotArea) {
		m_pMainDlg->MouseOn();
		m_pMainDlg->SetCursorForMoveSection();
	}
	if (bVisible && bMouseInHotArea != hotArea.PtInRect(CPoint(nOldX, nOldY))) {
		if (!bMouseInHotArea) m_pMainDlg->SetCursorForMoveSection();
		m_zoomNavigator.ClearLastPanRectPoint();
		InvalidateZoomNavigatorRect();
		m_pMainDlg->UpdateWindow(); // the rectangle at the mouse position is painted onto it
	}
	if (mousePos.x != nOldX || mousePos.y != nOldY) {
		if (IsPointInZoomNavigatorThumbnail(mousePos)) {
			CDC dc(m_pMainDlg->GetDC());
			m_zoomNavigator.PaintPanRectangle(dc, CPoint(-1, -1));
			m_zoomNavigator.PaintPanRectangle(dc, mousePos);
			m_pMainDlg->GetNavPanelCtl()->StartNavPanelAnimation(true, true);
			return true;
		} else if (m_zoomNavigator.LastPanRectPoint() != CPoint(-1, -1)) {
			m_zoomNavigator.PaintPanRectangle(CDC(m_pMainDlg->GetDC()), CPoint(-1, -1));
		}
	}
	return false;
}

void CZoomNavigatorCtl::OnPaint(CPaintDC& paintDC, CRectF visRectZoomNavigator, const CImageProcessingParams* pImageProcParams, 
								EProcessingFlags eProcessingFlags, double dRotationAngle, const CTrapezoid* pTrapezoid, const CBackgroundImage& background, HBRUSH hBackgroundBrush) {
	if (IsVisible()) {
		m_zoomNavigator.PaintZoomNavigator(m_pMainDlg->GetCurrentImage(), visRectZoomNavigator,
			CZoomNavigator::GetNavigatorRect(m_pMainDlg->GetCurrentImage(), m_pImageProcPanel->PanelRect(), m_pNavigationPanel->PanelRect()),
			m_pMainDlg->GetMousePos(), *pImageProcParams, eProcessingFlags, 
			dRotationAngle, pTrapezoid, IsInUse(), background, hBackgroundBrush, paintDC);
	} else {
		m_zoomNavigator.ClearLastPanRectPoint();
	}
}

void CZoomNavigatorCtl::InvalidateZoomNavigatorRect() {
	if (IsActive()) {
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
	}
}

bool CZoomNavigatorCtl::IsPointInZoomNavigatorThumbnail(const CPoint& pt) {
	if (IsVisible()) {
		CRect rect = CZoomNavigator::GetNavigatorRect(m_pMainDlg->GetCurrentImage(), m_pImageProcPanel->PanelRect(), m_pNavigationPanel->PanelRect());
		return rect.PtInRect(pt);
	}
	return false;
}

CRectF CZoomNavigatorCtl::GetVisibleRect(CSize sizeFull, CSize sizeClipped, CPoint offset) {
	return CZoomNavigator::GetVisibleRect(sizeFull, sizeClipped, offset);
}