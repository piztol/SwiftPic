#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "AdjustPanelCtl.h"
#include "UITheme.h"
#include "JPEGImage.h"
#include "NavigationPanelCtl.h"
#include "NavigationPanel.h"
#include "SettingsProvider.h"
#include "TimerEventIDs.h"
#include "EXIFDisplayCtl.h"
#include "PanelMgr.h"
#include "ModeBarCtl.h"
#include "PaintMemDCMgr.h"
#include "FileList.h"

// Blending factor when the navigation panel is completely visible
static float FullBlendingFactor() {
	return 1.0f;
}

// The button is NULL if it does not exist in the used style
static void SetHandler(CButtonCtrl* pButton, ButtonPressedHandler* pHandler, void* pContext, int nParameter = 0, bool bActive = false) {
	if (pButton != NULL) {
		pButton->SetButtonPressedHandler(pHandler, pContext, nParameter, bActive);
	}
}

// Gets the command ID of the file deletion command according to the INI file setting
int CNavigationPanelCtl::GetDeleteCommandId() {
	Helpers::EDeleteConfirmation confirmation = CSettingsProvider::This().DeleteConfirmation();
	switch (confirmation)
	{
	case Helpers::DC_Never:
		return IDM_MOVE_TO_RECYCLE_BIN;
	case Helpers::DC_OnlyWhenNoRecycleBin:
		return IDM_MOVE_TO_RECYCLE_BIN_CONFIRM_PERMANENT_DELETE;
	default:
		return IDM_MOVE_TO_RECYCLE_BIN_CONFIRM;
	}
}

CNavigationPanelCtl::CNavigationPanelCtl(CMainDlg* pMainDlg, CPanel* pImageProcPanel, bool* pFullScreenMode) : CPanelController(pMainDlg, false) {
	m_bEnabled = CSettingsProvider::This().ShowNavPanel();
	m_nMouseX = m_nMouseY = 0;
	m_bMouseInNavPanel = false;
	m_bInNavPanelAnimation = false;
	m_bFadeOut = false;
	m_fCurrentBlendingFactorNavPanel = FullBlendingFactor();
	m_nBlendInNavPanelCountdown = 0;
	m_pMemDCAnimation = NULL;
	m_hOffScreenBitmapAnimation = NULL;
	m_pPanel = m_pNavPanel = new CNavigationPanel(pMainDlg->m_hWnd, this, pImageProcPanel, pMainDlg->GetKeyMap(), pFullScreenMode, &(CMainDlg::IsCurrentImageFitToScreen), pMainDlg);
	SetHandler(m_pNavPanel->GetBtnThumbnails(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_THUMBNAILS, CSettingsProvider::This().ShowThumbnails());
	SetHandler(m_pNavPanel->GetBtnPrev(), &OnGotoImage, this, CMainDlg::POS_Previous);
	SetHandler(m_pNavPanel->GetBtnNext(), &OnGotoImage, this, CMainDlg::POS_Next);
	if (CSettingsProvider::This().AllowFileDeletion()) {
		SetHandler(m_pNavPanel->GetBtnDelete(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM);
	}
	SetHandler(m_pNavPanel->GetBtnFitToScreen(), &OnToggleZoomFit, this);
	SetHandler(m_pNavPanel->GetBtnWindowMode(), &OnToggleWindowMode, this);
	SetHandler(m_pNavPanel->GetBtnShowInfo(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_SHOW_FILEINFO, pMainDlg->GetEXIFDisplayCtl()->IsActive());
	SetHandler(m_pNavPanel->GetBtnZoomOut(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_ZOOM_DEC);
	SetHandler(m_pNavPanel->GetBtnZoomValue(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_ZOOM_MENU);
	SetHandler(m_pNavPanel->GetBtnZoomIn(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_ZOOM_INC);
	SetHandler(m_pNavPanel->GetBtnAnimation(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_TOGGLE_ANIMATION);
	m_pNavPanel->GetBtnAnimation()->SetHoldHandler(&OnHoldAnimation);
	SetHandler(m_pNavPanel->GetBtnUpdate(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_UPDATE);
	SetHandler(m_pNavPanel->GetBtnMore(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_MORE_MENU);
	if (m_pNavPanel->GetBtnEdit() != NULL) {
		m_pNavPanel->GetBtnEdit()->SetButtonPressedHandler(&OnEdit, this);
	}
	SetHandler(m_pNavPanel->GetBtnCounter(), &CMainDlg::OnExecuteCommand, pMainDlg, IDM_BROWSE_MENU);
	m_pNavPanel->SetToolbarTextProvider(&GetToolbarText, this);
}

void CNavigationPanelCtl::OnHoldAnimation(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CMainDlg*)pContext)->HoldAnimation(sender.IsPressed());
}

CString CNavigationPanelCtl::GetToolbarText(void* pContext, CNavigationPanel::EToolbarText eText) {
	CMainDlg* pMainDlg = ((CNavigationPanelCtl*)pContext)->m_pMainDlg;
	CString sText;
	if (eText == CNavigationPanel::Text_Zoom) {
		if (pMainDlg->GetCurrentImage() != NULL) {
			sText.Format(_T("%d %%"), (int)(pMainDlg->GetRealizedZoom() * 100 + 0.5));
		}
	} else if (eText == CNavigationPanel::Text_Animation) {
		if (pMainDlg->IsPlayingAnimation()) {
			sText = _T("playing");
		} else if (pMainDlg->CanPlayAnimation()) {
			sText = _T("paused");
		}
	} else if (eText == CNavigationPanel::Text_NotEditable) {
		sText = pMainDlg->GetModeBarCtl()->GetNotEditableText();
	} else if (eText == CNavigationPanel::Text_Update) {
		sText = pMainDlg->GetUpdateText();
	} else if (eText == CNavigationPanel::Text_Thumbnails) {
		if (!pMainDlg->IsFullScreenMode() && !pMainDlg->IsEditLayout()) {
			sText = _T("available");
		}
	} else if (pMainDlg->GetFileList() != NULL && pMainDlg->GetFileList()->Current() != NULL) {
		CFileList* pFileList = pMainDlg->GetFileList();
		if (pFileList->IsLoading()) {
			sText = _T("\x2026"); // the number of images is not yet known
		} else {
			sText.Format(_T("%d / %d"), pFileList->CurrentIndex() + 1, pFileList->Size());
		}
	}
	return sText;
}

void CNavigationPanelCtl::SetButtonActive(int nButtonID, bool bActive) {
	CButtonCtrl* pButton = m_pNavPanel->GetControl<CButtonCtrl*>(nButtonID);
	if (pButton != NULL) {
		pButton->SetActive(bActive);
	}
}

CNavigationPanelCtl::~CNavigationPanelCtl() {
	delete m_pNavPanel;
	m_pNavPanel = NULL;
	if (m_pMemDCAnimation != NULL) {
		delete m_pMemDCAnimation;
	}
	if (m_hOffScreenBitmapAnimation != NULL) {
		::DeleteObject(m_hOffScreenBitmapAnimation);
	}
	m_bInNavPanelAnimation = false;
}

void CNavigationPanelCtl::AdjustMaximalWidth(int nMaxWidth) {
	if (m_pNavPanel->AdjustMaximalWidth(nMaxWidth)) {
		EndNavPanelAnimation();
	}
}

void CNavigationPanelCtl::SetDocked(bool bDocked) {
	if (!m_pNavPanel->SetDocked(bDocked)) {
		return;
	}
	m_pNavPanel->GetTooltipMgr().RemoveActiveTooltip();
	SetMouseInNavPanel(false);
	EndNavPanelAnimation(); // starts the timer to fade out again
	m_fCurrentBlendingFactorNavPanel = FullBlendingFactor();
	if (bDocked) {
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
	}
	InvalidateMainDlg();
}

void CNavigationPanelCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	if (m_pNavPanel->GetBtnEdit() != NULL) {
		m_pNavPanel->GetBtnEdit()->SetGrayed(!m_pMainDlg->GetModeBarCtl()->IsEditingAllowed());
	}
}

bool CNavigationPanelCtl::IsVisible() {
	bool bMouseInNavPanel = m_bMouseInNavPanel;
	// not while adjusting, like in crop and annotate mode
	if (m_pMainDlg->GetAdjustPanelCtl()->IsVisible() || m_pMainDlg->IsStartPage()) {
		return false;
	}
	if (m_pNavPanel->IsDocked()) {
		return m_bEnabled;
	}
	return m_bEnabled && !(m_fCurrentBlendingFactorNavPanel <= 0.0f && !bMouseInNavPanel) &&
		!m_pMainDlg->IsInMovieMode() && !m_pMainDlg->IsDoCropping() && (m_pMainDlg->IsMouseOn() || bMouseInNavPanel);
}

void CNavigationPanelCtl::SetActive(bool bActive) {
	if (m_bEnabled != bActive) {
		m_bEnabled = bActive;
		if (m_bEnabled) {
			EndNavPanelAnimation();
			::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
			m_pMainDlg->MouseOn();
		} else {
			m_pNavPanel->GetTooltipMgr().RemoveActiveTooltip();
		}
		InvalidateMainDlg();
	}
}

bool CNavigationPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bHandled = CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
	if (eMouseEvent == MouseEvent_BtnDown) {
		return CheckMouseInNavPanel(nX, nY) || bHandled;
	}
	return bHandled;
}

bool CNavigationPanelCtl::OnMouseMove(int nX, int nY) {
	if (!m_bEnabled) {
		return false;
	}
	bool bDocked = m_pNavPanel->IsDocked();
	if (bDocked && !IsVisible()) {
		SetMouseInNavPanel(false); // the bar is empty
		return false;
	}

	// Start timer to fade out nav panel if no mouse movement
	bool bModalPanelShown = m_pMainDlg->GetPanelMgr()->IsModalPanelShown();
	if (!bDocked && (m_nMouseX != nX || m_nMouseY != nY) && !m_pMainDlg->IsPanMouseCursorSet()) {
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
		if (!bModalPanelShown) {
			if (!m_bInNavPanelAnimation) {
				::SetTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID, 2000, NULL);
			} else {
				// Mouse moved - fade in navigation panel
				if (m_pMainDlg->IsMouseOn()) {
					if (m_nBlendInNavPanelCountdown >= 5) {
						StartNavPanelAnimation(false, true);
						m_nBlendInNavPanelCountdown = 0;
					} else {
						m_nBlendInNavPanelCountdown++;
					}
				}
			}
		}
	}

	m_nMouseX = nX;
	m_nMouseY = nY;

	if (bModalPanelShown) {
		SetMouseInNavPanel(false);
	} else {
		bool bMouseInNavPanel = PanelRect().PtInRect(CPoint(nX, nY));
		if (!bMouseInNavPanel && m_bMouseInNavPanel) {
			SetMouseInNavPanel(false);
			m_pNavPanel->GetTooltipMgr().EnableTooltips(false);
			m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
		} else if (bMouseInNavPanel && !m_bMouseInNavPanel) {
			StartNavPanelTimer(50);
		}
		return CPanelController::OnMouseMove(nX, nY);
	}

	return false;
}

bool CNavigationPanelCtl::OnTimer(int nTimerId) {
	if (nTimerId == NAVPANEL_TIMER_EVENT_ID) {
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_TIMER_EVENT_ID);
		if (m_bEnabled) {
			bool bMouseInNavPanel = PanelRect().PtInRect(CPoint(m_nMouseX, m_nMouseY));
			if (bMouseInNavPanel && !m_bMouseInNavPanel) {
				SetMouseInNavPanel(true);
				m_pNavPanel->GetTooltipMgr().EnableTooltips(true);
				m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
				EndNavPanelAnimation();
				m_pMainDlg->MouseOn();
			}
		}
		return true;
	} else if (nTimerId == NAVPANEL_START_ANI_TIMER_EVENT_ID) {
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
		if (m_bEnabled && !m_bMouseInNavPanel) {
			StartNavPanelAnimation(true, false);
		}
		return true;
	} else if (nTimerId == NAVPANEL_ANI_TIMER_EVENT_ID) {
		DoNavPanelAnimation();
		return true;
	}
	return false;
}

bool CNavigationPanelCtl::CheckMouseInNavPanel(int nX, int nY) {
	bool bMouseInNavPanel = !m_pMainDlg->GetPanelMgr()->IsModalPanelShown() && PanelRect().PtInRect(CPoint(nX, nY));
	if (bMouseInNavPanel && !m_bMouseInNavPanel) {
		SetMouseInNavPanel(true);
		m_pNavPanel->GetTooltipMgr().EnableTooltips(true);
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
	}
	return bMouseInNavPanel;
}

void CNavigationPanelCtl::StartNavPanelTimer(int nTimeout) {
	::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_TIMER_EVENT_ID);
	::SetTimer(m_pMainDlg->GetHWND(), NAVPANEL_TIMER_EVENT_ID, nTimeout, NULL);
}

void CNavigationPanelCtl::StartNavPanelAnimation(bool bFadeOut, bool bFast) {
	if (m_pNavPanel->IsDocked() || m_pMainDlg->GetPanelMgr()->IsModalPanelShown()) return;
	if (!m_bInNavPanelAnimation) {
		m_bFadeOut = bFadeOut;
		if (!bFadeOut) {
			return; // already visible, do nothing
		}
		m_bInNavPanelAnimation = true;
		m_fCurrentBlendingFactorNavPanel = FullBlendingFactor();
		::SetTimer(m_pMainDlg->GetHWND(), NAVPANEL_ANI_TIMER_EVENT_ID, bFast ? 20 : 100, NULL);
	} else if (m_bFadeOut != bFadeOut) {
		m_bFadeOut = bFadeOut;
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_ANI_TIMER_EVENT_ID);
		::SetTimer(m_pMainDlg->GetHWND(), NAVPANEL_ANI_TIMER_EVENT_ID, bFast ? 20 : 100, NULL);
	}
}

void CNavigationPanelCtl::DoNavPanelAnimation() {
	CJPEGImage* pCurrentImage = CurrentImage();
	bool bDoAnimation = true;
	if (!m_bInNavPanelAnimation || pCurrentImage == NULL) {
		bDoAnimation = false;
	} else {
		if (!IsVisible()) {
			bDoAnimation = false;
		} else if ((m_bFadeOut && m_fCurrentBlendingFactorNavPanel <= 0) || (!m_bFadeOut && m_fCurrentBlendingFactorNavPanel >= FullBlendingFactor())) {
			bDoAnimation = false;
		}
	}

	bool bTerminate = false;
	if (m_bFadeOut) {
		m_fCurrentBlendingFactorNavPanel = max(0.0f, m_fCurrentBlendingFactorNavPanel - 0.02f);
	} else {
		m_fCurrentBlendingFactorNavPanel = min(FullBlendingFactor(), m_fCurrentBlendingFactorNavPanel + 0.06f);
		bTerminate = m_fCurrentBlendingFactorNavPanel >= FullBlendingFactor();
	}

	if (bDoAnimation) {
		// Never blend over an outdated window content, WM_PAINT has a lower priority than the drawing done here
		if (::GetUpdateRect(m_pMainDlg->GetHWND(), NULL, FALSE)) {
			m_pMainDlg->UpdateWindow();
		}
		CRect rectNavPanel = PanelRect();
		if (m_pMemDCAnimation != NULL && m_sizeAnimation != rectNavPanel.Size()) {
			// the panel has another size since the animation was started
			delete m_pMemDCAnimation;
			m_pMemDCAnimation = NULL;
			::DeleteObject(m_hOffScreenBitmapAnimation);
			m_hOffScreenBitmapAnimation = NULL;
		}
		CClientDC screenDC(m_pMainDlg->GetHWND());
		void* pDIBData = pCurrentImage->DIBPixelsLastProcessed(false);
		if (pDIBData != NULL) {
			if (m_pMemDCAnimation == NULL) {
				m_pMemDCAnimation = new CDC();
				m_hOffScreenBitmapAnimation = CPaintMemDCMgr::PrepareRectForMemDCPainting(*m_pMemDCAnimation, screenDC, rectNavPanel);
				m_sizeAnimation = rectNavPanel.Size();
			}

			CBrush backBrush;
			backBrush.CreateSolidBrush(CSettingsProvider::This().ColorBackground());
			m_pMemDCAnimation->FillRect(CRect(0, 0, rectNavPanel.Width(), rectNavPanel.Height()), backBrush);

			BITMAPINFO bmInfo{ 0 };
			bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmInfo.bmiHeader.biWidth = pCurrentImage->DIBWidth();
			bmInfo.bmiHeader.biHeight = -pCurrentImage->DIBHeight();
			bmInfo.bmiHeader.biPlanes = 1;
			bmInfo.bmiHeader.biBitCount = 32;
			bmInfo.bmiHeader.biCompression = BI_RGB;
			int xDest = m_pMainDlg->ClientRect().left + (m_pMainDlg->ClientRect().Width() - pCurrentImage->DIBWidth()) / 2 + m_pMainDlg->GetDIBOffset().x;
			int yDest = m_pMainDlg->ClientRect().top + (m_pMainDlg->ClientRect().Height() - pCurrentImage->DIBHeight()) / 2 + m_pMainDlg->GetDIBOffset().y;
			CPaintMemDCMgr::BitBltBlended(*m_pMemDCAnimation, screenDC, CSize(rectNavPanel.Width(), rectNavPanel.Height()), pDIBData, &bmInfo, 
								  CPoint(xDest - rectNavPanel.left, yDest - rectNavPanel.top), CSize(pCurrentImage->DIBWidth(), pCurrentImage->DIBHeight()), 
								  *m_pNavPanel, CPoint(-rectNavPanel.left, -rectNavPanel.top), m_fCurrentBlendingFactorNavPanel);
			screenDC.BitBlt(rectNavPanel.left, rectNavPanel.top, rectNavPanel.Width(), rectNavPanel.Height(), *m_pMemDCAnimation, 0, 0, SRCCOPY);
		}
	}
	if (bTerminate) {
		EndNavPanelAnimation();
	}
}

void CNavigationPanelCtl::EndNavPanelAnimation() {
	if (m_bInNavPanelAnimation) {
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_ANI_TIMER_EVENT_ID);
		m_bInNavPanelAnimation = false;
		m_fCurrentBlendingFactorNavPanel = FullBlendingFactor();
		if (m_pMemDCAnimation != NULL) {
			delete m_pMemDCAnimation;
			m_pMemDCAnimation = NULL;
			::DeleteObject(m_hOffScreenBitmapAnimation);
			m_hOffScreenBitmapAnimation = NULL;
		}
		
	}
	::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
	if (!m_pNavPanel->IsDocked()) {
		::SetTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID, 2000, NULL);
	}
}

void CNavigationPanelCtl::HideNavPanelTemporary(bool bForce) {
	if (!m_pNavPanel->IsDocked() && (bForce || !m_bMouseInNavPanel || m_pMainDlg->IsCropping())) {
		m_bInNavPanelAnimation = true;
		m_fCurrentBlendingFactorNavPanel = 0.0;
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
		m_bFadeOut = true;
	}
	if (bForce) SetMouseInNavPanel(false);
}

void CNavigationPanelCtl::ShowNavPanelTemporary() {
			m_bInNavPanelAnimation = false;
		m_fCurrentBlendingFactorNavPanel = FullBlendingFactor();
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
		m_bFadeOut = true;
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_ANI_TIMER_EVENT_ID);
		::KillTimer(m_pMainDlg->GetHWND(), NAVPANEL_START_ANI_TIMER_EVENT_ID);
}

void CNavigationPanelCtl::SetMouseInNavPanel(bool value) {
	if (m_bMouseInNavPanel != value) {
		m_bMouseInNavPanel = value;
		ControlsConstIterator iter;
		const std::map<int, CUICtrl*> & controls = m_pNavPanel->GetControls();
		for (iter = controls.begin(); iter != controls.end( ); iter++ ) {
			CButtonCtrl* pButton = dynamic_cast<CButtonCtrl*>(iter->second);
			if (pButton != NULL) {
				pButton->SetDimmingFactor(m_bMouseInNavPanel ? 0.5f : 0.0f);
			}
		}
	}
}

void CNavigationPanelCtl::MoveMouseCursorToButton(CButtonCtrl & sender, const CRect & oldRect) {
	GetPanel()->RequestRepositioning();
	CRect rect = sender.GetPosition();
	if (oldRect != rect && sender.IsShown()) {
		CPoint ptWnd = rect.CenterPoint();
		::ClientToScreen(m_pMainDlg->GetHWND(), &ptWnd);
		::SetCursorPos(ptWnd.x, ptWnd.y);
	}
}

void CNavigationPanelCtl::OnEdit(void* pContext, int nParameter, CButtonCtrl & sender) {
	CNavigationPanelCtl* pThis = (CNavigationPanelCtl*)pContext;
	pThis->GetPanel()->GetTooltipMgr().RemoveActiveTooltip();
	pThis->m_pMainDlg->GetModeBarCtl()->EnterLastMode();
}

void CNavigationPanelCtl::OnGotoImage(void* pContext, int nParameter, CButtonCtrl & sender) {
	CNavigationPanelCtl* pThis = (CNavigationPanelCtl*)pContext;
	CRect oldRect = sender.GetPosition();
	pThis->m_pMainDlg->GotoImage((CMainDlg::EImagePosition)nParameter);
	pThis->MoveMouseCursorToButton(sender, oldRect);
}

void CNavigationPanelCtl::OnToggleZoomFit(void* pContext, int nParameter, CButtonCtrl & sender) {
	CNavigationPanelCtl* pThis = (CNavigationPanelCtl*)pContext;
	if (CMainDlg::IsCurrentImageFitToScreen(pThis->m_pMainDlg)) {
		pThis->m_pMainDlg->ResetZoomTo100Percents(pThis->m_pMainDlg->IsMouseOn());
	} else {
		pThis->m_pMainDlg->ResetZoomToFitScreen(true, true);
	}
}

void CNavigationPanelCtl::OnToggleWindowMode(void* pContext, int nParameter, CButtonCtrl & sender) {
	CNavigationPanelCtl* pThis = (CNavigationPanelCtl*)pContext;
	CRect oldRect = sender.GetPosition();
	pThis->m_pMainDlg->ExecuteCommand(IDM_FULL_SCREEN_MODE);
	pThis->MoveMouseCursorToButton(sender, oldRect);
}
