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

static const int EDGE_HIT_WIDTH = 3; // to both sides

CThumbnailPanelCtl::CThumbnailPanelCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_bOpen = CSettingsProvider::This().ShowThumbnails();
	m_bDraggingEdge = m_bOnEdge = false;
	m_nDragOffset = 0;
	m_pPanel = m_pThumbnailPanel = new CThumbnailPanel(pMainDlg->GetHWND(), this, &OnFileSelected, this);
	m_pThumbnailPanel->SetWantedColumns(CSettingsProvider::This().ThumbnailColumns());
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
	return clientRect.Width() >= m_pThumbnailPanel->Width(1) + HelpersGUI::ScaleToScreen(CThumbnailPanel::MIN_IMAGE_WIDTH);
}

void CThumbnailPanelCtl::SetOpen(bool bOpen) {
	if (bOpen != m_bOpen) {
		bool bWasVisible = IsVisible();
		int nOldWidth = Width();
		m_bOpen = bOpen;
		CSettingsProvider::This().SaveShowThumbnails(bOpen);
		m_pMainDlg->GetNavPanelCtl()->SetButtonActive(CNavigationPanel::ID_btnThumbnails, bOpen);
		m_pMainDlg->AfterThumbnailsToggled(bOpen, bWasVisible, bOpen ? m_pThumbnailPanel->Width(m_pThumbnailPanel->GetWantedColumns()) : nOldWidth);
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
	if (m_bDraggingEdge) {
		if (eMouseEvent == MouseEvent_BtnUp) {
			m_bDraggingEdge = false;
			MouseCapturedOrReleased(false, NULL);
			CSettingsProvider::This().SaveThumbnailColumns(m_pThumbnailPanel->GetWantedColumns());
		}
		return true;
	}
	if (eMouseEvent != MouseEvent_BtnUp && IsOnEdge(nX, nY)) {
		if (eMouseEvent == MouseEvent_BtnDblClk) {
			SetColumns(1);
			m_pThumbnailPanel->SetWantedColumns(1); // also if there is no space for more at the moment
			CSettingsProvider::This().SaveThumbnailColumns(1);
		} else {
			m_bDraggingEdge = true;
			m_nDragOffset = nX - Width();
			MouseCapturedOrReleased(true, NULL);
		}
		return true;
	}
	return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
}

bool CThumbnailPanelCtl::IsOnEdge(int nX, int nY) {
	return nY >= 0 && nY < PanelRect().bottom && abs(nX - Width()) <= HelpersGUI::ScaleToScreen(EDGE_HIT_WIDTH);
}

void CThumbnailPanelCtl::SetColumns(int nColumns) {
	if (nColumns != m_pThumbnailPanel->Columns()) {
		m_pThumbnailPanel->SetWantedColumns(nColumns);
		m_pMainDlg->UpdateLayout();
		m_pMainDlg->UpdateWindow();
	}
}

bool CThumbnailPanelCtl::OnMouseMove(int nX, int nY) {
	m_bOnEdge = IsVisible() && (m_bDraggingEdge || (IsOnEdge(nX, nY) && !m_pMainDlg->IsPanMouseCursorSet()));
	if (!m_bOnEdge) {
		return CPanelController::OnMouseMove(nX, nY);
	}
	::SetCursor(::LoadCursor(NULL, IDC_SIZEWE));
	if (m_bDraggingEdge) {
		SetColumns(m_pThumbnailPanel->ColumnsForWidth(nX - m_nDragOffset));
	}
	return true;
}

bool CThumbnailPanelCtl::GotoRow(bool bDown) {
	int nColumns = m_pThumbnailPanel->Columns();
	if (!IsVisible() || nColumns < 2) {
		return false;
	}
	CFileList* pFileList = m_pMainDlg->GetFileList();
	int nIndex = pFileList->CurrentIndex(), nLast = pFileList->Size() - 1;
	if (nIndex < 0) {
		return false;
	}
	if (bDown ? nIndex / nColumns < nLast / nColumns : nIndex >= nColumns) {
		// the last row can be shorter
		nIndex = bDown ? min(nIndex + nColumns, nLast) : nIndex - nColumns;
		m_pMainDlg->GotoFile(std::next(pFileList->GetFileList().begin(), nIndex)->GetName());
	}
	return true;
}

void CThumbnailPanelCtl::OnFileSelected(void* pContext, LPCTSTR sFileName) {
	((CThumbnailPanelCtl*)pContext)->m_pMainDlg->GotoFile(sFileName);
}
