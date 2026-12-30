#include "StdAfx.h"
#include "PanelController.h"
#include "resource.h"
#include "MainDlg.h"
#include "PanelMgr.h"

CPanelController::CPanelController(CMainDlg* pMainDlg, bool bIsModal) { 
	m_pMainDlg = pMainDlg;
	m_bIsModal = bIsModal;
	m_pPanel = NULL;
}

void CPanelController::MouseCapturedOrReleased(bool bCaptured, CUICtrl* pCtrl) {
	m_pMainDlg->GetPanelMgr()->SetCapturedPanelController(bCaptured ? this : NULL);
}

bool CPanelController::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) { 
	return m_pPanel->OnMouseLButton(eMouseEvent, nX, nY); 
}

bool CPanelController::OnMouseMove(int nX, int nY) {
	return m_pPanel->OnMouseMove(nX, nY);
}

bool CPanelController::MouseCursorCaptured() {
	return m_pPanel->MouseCursorCaptured();
}

void CPanelController::OnPaintPanel(CDC & dc, const CPoint& offset)  { 
	m_pPanel->OnPaint(dc, offset); 
}

void CPanelController::OnScreenScalingChanged() {
	m_pPanel->UpdateScreenScaling();
}

void CPanelController::InvalidateMainDlg() { 
	m_pMainDlg->Invalidate(); 
}

CJPEGImage* CPanelController::CurrentImage() { 
	return m_pMainDlg->GetCurrentImage(); 
}

bool CPanelController::IsViewCommand(int nCommand) {
	switch (nCommand) {
	case IDM_MINIMIZE:
	case IDM_FULL_SCREEN_MODE:
	case IDM_FIT_TO_SCREEN:
	case IDM_FIT_TO_SCREEN_NO_ENLARGE:
	case IDM_ZOOM_400:
	case IDM_ZOOM_200:
	case IDM_ZOOM_100:
	case IDM_ZOOM_50:
	case IDM_ZOOM_25:
	case IDM_ZOOM_INC:
	case IDM_ZOOM_DEC:
	case IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS:
	case IDM_PAN_UP:
	case IDM_PAN_DOWN:
	case IDM_PAN_RIGHT:
	case IDM_PAN_LEFT:
	case IDM_SETTINGS:
		return true;
	default:
		return false;
	}
}
