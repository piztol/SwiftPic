#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "ThumbnailPanelCtl.h"
#include "ThumbnailPanel.h"
#include "NavigationPanel.h"
#include "NavigationPanelCtl.h"
#include "FileList.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"

static const int MIN_IMAGE_WIDTH = 240; // the panel is hidden if the window is too narrow

CThumbnailPanelCtl::CThumbnailPanelCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_bOpen = CSettingsProvider::This().ShowThumbnails();
	m_pPanel = m_pThumbnailPanel = new CThumbnailPanel(pMainDlg->GetHWND(), this, &OnFileSelected, this);
}

CThumbnailPanelCtl::~CThumbnailPanelCtl() {
	delete m_pThumbnailPanel;
	m_pThumbnailPanel = NULL;
}

int CThumbnailPanelCtl::Width() {
	return m_pThumbnailPanel->Width();
}

bool CThumbnailPanelCtl::IsVisible() {
	if (!m_bOpen || m_pMainDlg->IsFullScreenMode() || m_pMainDlg->IsInMovieMode() || m_pMainDlg->IsEditLayout() ||
		m_pMainDlg->GetFileList() == NULL || m_pMainDlg->GetFileList()->Size() == 0) {
		return false;
	}
	CRect clientRect;
	::GetClientRect(m_pMainDlg->GetHWND(), &clientRect);
	return clientRect.Width() >= Width() + HelpersGUI::ScaleToScreen(MIN_IMAGE_WIDTH);
}

void CThumbnailPanelCtl::SetOpen(bool bOpen) {
	if (bOpen != m_bOpen) {
		bool bWasVisible = IsVisible();
		m_bOpen = bOpen;
		CSettingsProvider::This().SaveShowThumbnails(bOpen);
		m_pMainDlg->GetNavPanelCtl()->SetButtonActive(CNavigationPanel::ID_btnThumbnails, bOpen);
		m_pMainDlg->AfterThumbnailsToggled(bOpen, bWasVisible, Width());
	}
}

void CThumbnailPanelCtl::OnMouseWheel(int nDelta) {
	m_pThumbnailPanel->OnMouseWheel(nDelta);
}

void CThumbnailPanelCtl::OnThumbnailLoaded() {
	if (IsVisible()) {
		m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
	}
}

void CThumbnailPanelCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	m_pThumbnailPanel->SetFileList(m_pMainDlg->GetFileList());
}

bool CThumbnailPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	m_pThumbnailPanel->SetFileList(m_pMainDlg->GetFileList()); // the list may have been replaced since the last painting
	return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
}

void CThumbnailPanelCtl::OnFileSelected(void* pContext, LPCTSTR sFileName) {
	((CThumbnailPanelCtl*)pContext)->m_pMainDlg->GotoFile(sFileName);
}
