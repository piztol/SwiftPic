#include "StdAfx.h"
#include "WndButtonPanel.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"

#define WNDBUTTON_PANEL_HEIGHT 24
#define WNDBUTTON_PANEL_HEIGHT_MODERN 34
#define WNDBUTTON_BORDER 1

/////////////////////////////////////////////////////////////////////////////////////////////
// CWndButtonPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CWndButtonPanel::CWndButtonPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pImageProcPanel) : CPanel(hWnd, pNotifyMouseCapture) {
	m_pImageProcPanel = pImageProcPanel;
	m_clientRect = CRect(0, 0, 0, 0);
	SetPanelScale((float)CSettingsProvider::This().ScaleFactorNavPanel());
	OnDPIScaleChanged();

	CButtonCtrl* pMinimizeBtn = AddUserPaintButton(ID_btnMinimize, (LPCTSTR)NULL, &PaintMinimizeBtn);
	pMinimizeBtn->SetExtendedActiveArea(CRect(0, -2, 0, 0));
	CButtonCtrl* pRestoreBtn = AddUserPaintButton(ID_btnRestore, (LPCTSTR)NULL, &PaintRestoreBtn);
	pRestoreBtn->SetExtendedActiveArea(CRect(0, -2, 0, 0));
	CButtonCtrl* pCloseBtn = AddUserPaintButton(ID_btnClose, (LPCTSTR)NULL, &PaintCloseBtn);
	pCloseBtn->SetExtendedActiveArea(CRect(0, -2, 2, 0)); // extend to make sure that moving mouse to top, right screen corner closes the application
}

void CWndButtonPanel::OnDPIScaleChanged() {
	m_nWidth = 0;
	m_nHeight = (int)(WNDBUTTON_PANEL_HEIGHT_MODERN*m_fDPIScale);
}

CRect CWndButtonPanel::PanelRect() {
	if (m_nWidth == 0) {
		int nButtonSize = m_nHeight - 4 * WNDBUTTON_BORDER;
		m_nWidth = 4 * WNDBUTTON_BORDER + ((int)m_controls.size() - 1) * WNDBUTTON_BORDER * 3 + (int)m_controls.size() * nButtonSize;
	}

	CRect sliderRect = m_pImageProcPanel->PanelRect();
	m_clientRect = CRect(CPoint(sliderRect.right - m_nWidth, HelpersGUI::GetImageAreaRect(m_hWnd).top), CSize(m_nWidth, m_nHeight));
	return m_clientRect;
}

void CWndButtonPanel::RequestRepositioning() {
	RepositionAll();
}

void CWndButtonPanel::RepositionAll() {
	m_clientRect = PanelRect();
	int nButtonSize = m_nHeight - 4 * WNDBUTTON_BORDER;
	int nStartX = m_clientRect.right - m_nWidth + WNDBUTTON_BORDER * 2;
	int nStartY = m_clientRect.top + WNDBUTTON_BORDER * 2;
	ControlsIterator iter;
	for (iter = m_controls.begin( ); iter != m_controls.end( ); iter++ ) {
		CButtonCtrl* pButton = dynamic_cast<CButtonCtrl*>(iter->second);
		if (pButton != NULL) {
			pButton->SetPosition(CRect(CPoint(nStartX, nStartY), CSize(nButtonSize, nButtonSize)));
			nStartX += nButtonSize + WNDBUTTON_BORDER * 3;
		}
	}
}

void CWndButtonPanel::PaintMinimizeBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Minimize, rect, dc.GetTextColor());
	return;
}

void CWndButtonPanel::PaintRestoreBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Restore, rect, dc.GetTextColor());
	return;
}

void CWndButtonPanel::PaintCloseBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Close, rect, dc.GetTextColor());
	return;
}