#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "TransformPanelCtl.h"
#include "TransformPanel.h"
#include "NavigationPanelCtl.h"
#include "ZoomNavigatorCtl.h"
#include "WndButtonPanelCtl.h"
#include "InfoButtonPanelCtl.h"
#include "KeyMap.h"
#include "ModeBarCtl.h"
#include "SettingsProvider.h"

CTransformPanelCtl::CTransformPanelCtl(CMainDlg* pMainDlg, CTransformPanel* pTransformPanel) : CPanelController(pMainDlg, true) {
	m_bVisible = false;
	m_bShowGrid = CSettingsProvider::This().RTShowGridLines();
	m_bAutoCrop = CSettingsProvider::This().RTAutoCrop();
	m_bKeepAspectRatio = CSettingsProvider::This().RTPreserveAspectRatio();
	m_bTransforming = false;
	m_bOldShowNavPanel = false;
	m_nMouseX = m_nMouseY = 0;

	m_pPanel = m_pTransformPanel = pTransformPanel;
	bool* flags[] = { &m_bShowGrid, &m_bAutoCrop, &m_bKeepAspectRatio };
	for (int i = 0; i < 3; i++) {
		CAdjustRowCtrl* pRow = m_pTransformPanel->GetRow(CTransformPanel::ID_swShowGrid + i);
		pRow->SetClickHandler(&OnSwitch, this, CTransformPanel::ID_swShowGrid + i);
		pRow->SetOn(*flags[i]);
	}
	m_pTransformPanel->GetControl(CTransformPanel::ID_swKeepAR)->SetShow(m_bAutoCrop, false);
	m_pTransformPanel->GetButton(CTransformPanel::ID_btnCancel)->SetButtonPressedHandler(&OnCancel, this);
	m_pTransformPanel->GetButton(CTransformPanel::ID_btnReset)->SetButtonPressedHandler(&OnReset, this);
	m_pTransformPanel->GetButton(CTransformPanel::ID_btnApply)->SetButtonPressedHandler(&OnApply, this);
}

CTransformPanelCtl::~CTransformPanelCtl() { 
	delete m_pTransformPanel;
	m_pTransformPanel = NULL;
}

bool CTransformPanelCtl::IsVisible() {
	return m_bVisible;
}

bool CTransformPanelCtl::IsActive() {
	return m_bVisible;
}

void CTransformPanelCtl::SetVisible(bool bVisible) {
	if (bVisible != m_bVisible) {
		if (bVisible) {
			StartPanel();
		} else {
			TerminatePanel();
		}
	}
}

void CTransformPanelCtl::SetActive(bool bActive) {
	SetVisible(bActive);
}

bool CTransformPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnUp && m_bTransforming) {
		EndTransforming();
		return true;
	}
	if (CPanelController::OnMouseLButton(eMouseEvent, nX, nY)) {
		return true;
	}
	if (m_pMainDlg->GetModeBarCtl()->IsPointInPanel(CPoint(nX, nY))) {
		return false;
	}
	if (eMouseEvent == MouseEvent_BtnDown && 
		!m_pMainDlg->GetZoomNavigatorCtl()->IsPointInZoomNavigatorThumbnail(CPoint(nX, nY)) &&
		!m_pMainDlg->GetWndButtonPanelCtl()->IsPointInWndButtonPanel(CPoint(nX, nY)) &&
		!m_pMainDlg->GetInfoButtonPanelCtl()->IsPointInInfoButtonPanel(CPoint(nX, nY))) {
		StartTransforming(nX, nY);
		return true;
	}
	return false;
}

bool CTransformPanelCtl::OnMouseMove(int nX, int nY) {
	m_nMouseX = nX;
	m_nMouseY = nY;
	if (m_bTransforming) {
		DoTransforming();
		return true;
	}
	return CPanelController::OnMouseMove(nX, nY);
}

bool CTransformPanelCtl::OnKeyDown(unsigned int nVirtualKey, bool bShift, bool bAlt, bool bCtrl) {
	if (nVirtualKey == VK_ESCAPE) {
		TerminatePanel();
	} else if (nVirtualKey == VK_RETURN) {
		OnApply(this, 0, *m_pTransformPanel->GetButton(CTransformPanel::ID_btnApply));
	}
	return true; // all other keys are eaten up in this panel without doing anything
}

void CTransformPanelCtl::StartPanel() {
	if (CurrentImage() == NULL) {
		return;
	}
	m_bVisible = true;
	m_bOldShowNavPanel = m_pMainDlg->PrepareForModalPanel();
	InvalidateMainDlg();
}

void CTransformPanelCtl::TerminatePanel() {
	m_bVisible = false;
	m_pMainDlg->GetNavPanelCtl()->SetActive(m_bOldShowNavPanel);
	InvalidateMainDlg();
}

void CTransformPanelCtl::Apply() {
	if (CurrentImage() == NULL) {
		return;
	}
	ApplyTransformation();
	if (!m_bAutoCrop || m_pMainDlg->IsFullScreenMode()) {
		m_pMainDlg->ExecuteCommand(IDM_FIT_TO_SCREEN_NO_ENLARGE);
	}
	m_pMainDlg->AdjustWindowToImage(false);
	InvalidateMainDlg();
}


void CTransformPanelCtl::OnSwitch(void* pContext, int nParameter) {
	CTransformPanelCtl* pThis = (CTransformPanelCtl*)pContext;
	bool& bFlag = (nParameter == CTransformPanel::ID_swShowGrid) ? pThis->m_bShowGrid :
		(nParameter == CTransformPanel::ID_swAutoCrop) ? pThis->m_bAutoCrop : pThis->m_bKeepAspectRatio;
	bFlag = !bFlag;
	pThis->m_pTransformPanel->GetRow(nParameter)->SetOn(bFlag);
	pThis->m_pTransformPanel->GetControl(CTransformPanel::ID_swKeepAR)->SetShow(pThis->m_bAutoCrop, false);
	pThis->InvalidateMainDlg();
}

void CTransformPanelCtl::OnCancel(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CTransformPanelCtl*)pContext)->TerminatePanel();
}

void CTransformPanelCtl::OnReset(void* pContext, int nParameter, CButtonCtrl & sender) {
	if (!sender.IsGrayed()) ((CTransformPanelCtl*)pContext)->Reset();
}

void CTransformPanelCtl::OnApply(void* pContext, int nParameter, CButtonCtrl & sender) {
	CTransformPanelCtl* pThis = (CTransformPanelCtl*)pContext;
	if (!pThis->m_pTransformPanel->GetButton(CTransformPanel::ID_btnReset)->IsGrayed()) { // else nothing was changed
		HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
		pThis->Apply();
		::SetCursor(hOldCursor);
	}
	pThis->TerminatePanel();
}