#include "StdAfx.h"
#include "MessageDlg.h"
#include "resource.h"
#include "MainDlg.h"
#include "AdjustPanelCtl.h"
#include "AdjustPanel.h"
#include "ModeBarCtl.h"
#include "NavigationPanel.h"
#include "NavigationPanelCtl.h"
#include "ProcessParams.h"
#include "PanelMgr.h"
#include "JPEGImage.h"
#include "KeyMap.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"
#include "NLS.h"


static const int WHEEL_SCROLL_DISTANCE = 60;

CAdjustPanelCtl::CAdjustPanelCtl(CMainDlg* pMainDlg, CImageProcessingParams* pParams, bool* pEnableLDC, bool* pEnableContrastCorr)
: CPanelController(pMainDlg, false) {
	m_bOpen = false;
	m_pParams = pParams;
	m_pPanel = m_pAdjustPanel = new CAdjustPanel(pMainDlg->GetHWND(), this, pParams, pEnableLDC, pEnableContrastCorr);
	m_pAdjustPanel->GetRow(CAdjustPanel::ID_swAutoCorrection)->SetClickHandler(&OnCommand, this, IDM_AUTO_CORRECTION);
	m_pAdjustPanel->GetRow(CAdjustPanel::ID_lnkZoom100)->SetClickHandler(&OnCommand, this, IDM_ZOOM_100);
}

CAdjustPanelCtl::~CAdjustPanelCtl() {
	delete m_pAdjustPanel;
	m_pAdjustPanel = NULL;
}

int CAdjustPanelCtl::Width() {
	return m_pAdjustPanel->Width();
}

bool CAdjustPanelCtl::IsRequested() {
	return m_bOpen && !m_pMainDlg->IsInMovieMode() && !m_pMainDlg->GetPanelMgr()->IsModalPanelShown();
}

bool CAdjustPanelCtl::IsVisible() {
	// shown over the image if the window is too narrow, the window size is not changed
	return IsRequested();
}
void CAdjustPanelCtl::SetOpen(bool bOpen) {
	if (m_bOpen == bOpen) {
		return;
	}
	m_bOpen = bOpen;
	m_pAdjustPanel->CancelMouseCapture();
	m_pAdjustPanel->GetTooltipMgr().RemoveActiveTooltip();
	m_pMainDlg->AfterDockedPanelToggled();
	// Paint now, a running fade animation of the toolbar must not draw over the old layout
	m_pMainDlg->GetModeBarCtl()->UpdateMainWindow();
}

void CAdjustPanelCtl::AfterNewImageLoaded() {
	if (IsVisible()) {
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
	}
}

void CAdjustPanelCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	UpdateControls();
	m_pAdjustPanel->SetHistogram((CurrentImage() != NULL) ? CurrentImage()->GetProcessedHistogram() : NULL);
}

void CAdjustPanelCtl::UpdateControls() {
	m_pAdjustPanel->GetRow(CAdjustPanel::ID_swAutoCorrection)->SetOn(m_pMainDlg->IsAutoContrast());
	m_pAdjustPanel->SetShowZoomHint(m_pParams->UnsharpAmount > 0 && m_pMainDlg->GetRealizedZoom() < 0.995);
}

bool CAdjustPanelCtl::IsPointInPanel(CPoint pt) {
	return IsVisible() && PanelRect().PtInRect(pt);
}

void CAdjustPanelCtl::OnMouseWheel(int nDelta) {
	m_pAdjustPanel->SetScrollPos(m_pAdjustPanel->GetScrollPos() - ::MulDiv(HelpersGUI::ScaleToScreen(WHEEL_SCROLL_DISTANCE), nDelta, WHEEL_DELTA));
}

void CAdjustPanelCtl::OnCommand(void* pContext, int nParameter) {
	CAdjustPanelCtl* pThis = (CAdjustPanelCtl*)pContext;
	pThis->m_pMainDlg->ExecuteCommand(nParameter);
	pThis->InvalidateMainDlg();
}
