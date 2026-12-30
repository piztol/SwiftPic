#include "StdAfx.h"
#include "TransformPanel.h"
#include "HelpersGUI.h"
#include "NLS.h"

// All sizes are for a screen scaling of 100 %, the buttons are at the same place as on the panel below
static const int PADDING_X = 20;
static const int ROW_HEIGHT = 38;
static const int BUTTON_HEIGHT = 32;
static const int BUTTON_MIN_WIDTH = 68;
static const int BUTTON_PADDING = 8;

CTransformPanel::CTransformPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, LPCTSTR sTitleText) : CPanel(hWnd, pNotifyMouseCapture, true) {
	AddText(ID_txtTitle, sTitleText, false)->SetBold(true);
	AddText(ID_txtHint, _T(""), false)->SetAllowMultiline(true);
	m_controls[ID_swShowGrid] = new CAdjustRowCtrl(this, CAdjustRowCtrl::Row_Switch, CNLS::GetString(_T("Show grid lines")));
	m_controls[ID_swAutoCrop] = new CAdjustRowCtrl(this, CAdjustRowCtrl::Row_Switch, CNLS::GetString(_T("Crop black edges")));
	m_controls[ID_swKeepAR] = new CAdjustRowCtrl(this, CAdjustRowCtrl::Row_Switch, CNLS::GetString(_T("Keep aspect ratio")));
	AddButton(ID_btnReset, CNLS::GetString(_T("Reset")));
	AddButton(ID_btnCancel, CNLS::GetString(_T("Cancel")));
	AddButton(ID_btnApply, CNLS::GetString(_T("Apply")));
	GetButton(ID_btnReset)->SetFlat(true);
	GetButton(ID_btnApply)->SetPrimary(true);
}

CRect CTransformPanel::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nTop = Scale(SIDE_HEADER_HEIGHT);
	return CRect(clientRect.right - Scale(SIDE_PANEL_WIDTH), nTop, clientRect.right, max(nTop, (int)clientRect.bottom));
}

void CTransformPanel::RepositionAll() {
	CRect rect = PanelRect();
	int nLeft = rect.left + Scale(PADDING_X), nRight = rect.right - Scale(PADDING_X);
	int nY = rect.top + Scale(12);
	CUICtrl* pTitle = GetControl(ID_txtTitle);
	int nHeight = pTitle->GetMinSize().cy;
	pTitle->SetPosition(CRect(nLeft, nY, nRight, nY + nHeight));
	nY += nHeight + Scale(8);
	nHeight = GetTextHint()->GetTextRectangleHeight(m_hWnd, nRight - nLeft);
	GetTextHint()->SetPosition(CRect(nLeft, nY, nRight, nY + nHeight));
	nY += nHeight + Scale(16);
	for (int nID = ID_swShowGrid; nID <= ID_swKeepAR; nID++) {
		GetControl(nID)->SetPosition(CRect(nLeft, nY, nRight, nY + Scale(ROW_HEIGHT)));
		nY += Scale(ROW_HEIGHT);
	}
	int nButtonTop = rect.bottom - Scale((SIDE_BUTTONS_HEIGHT + BUTTON_HEIGHT) / 2), nButtonBottom = nButtonTop + Scale(BUTTON_HEIGHT);
	auto Width = [&](int nID) { return max(Scale(BUTTON_MIN_WIDTH), GetButton(nID)->GetTextLabelWidth() + Scale(24)); };
	int nX = rect.right - Scale(BUTTON_PADDING);
	GetControl(ID_btnApply)->SetPosition(CRect(nX - Width(ID_btnApply), nButtonTop, nX, nButtonBottom));
	nX -= Width(ID_btnApply) + Scale(4);
	GetControl(ID_btnCancel)->SetPosition(CRect(nX - Width(ID_btnCancel), nButtonTop, nX, nButtonBottom));
	nX = rect.left + Scale(BUTTON_PADDING);
	GetControl(ID_btnReset)->SetPosition(CRect(nX, nButtonTop, nX + Width(ID_btnReset), nButtonBottom));
}

bool CTransformPanel::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bHandled = CPanel::OnMouseLButton(eMouseEvent, nX, nY);
	return bHandled || PanelRect().PtInRect(CPoint(nX, nY)); // clicks on the side panel must not reach the image
}

void CTransformPanel::OnPaint(CDC & dc, const CPoint& offset) {
	RepositionAll();
	CPanel::OnPaint(dc, offset);
}
