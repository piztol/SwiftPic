#include "StdAfx.h"
#include "ShortcutsPage.h"
#include "SettingsDlg.h"
#include "ShortcutItems.h"
#include "KeyMap.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"

using namespace ShortcutItems;

static int Scale(int nPixels) {
	return HelpersGUI::ScaleToScreen(nPixels);
}

static void GetKeys(const Item& item, std::vector<CString>& keys) {
	if (item.Command == 0) {
		keys.push_back(CNLS::GetString(item.Keys));
	} else {
		CKeyMap().GetKeysForCommand(item.Command, keys);
		if (item.Command2 != 0) CKeyMap().GetKeysForCommand(item.Command2, keys);
	}
}

CShortcutsPage::CShortcutsPage(CSettingsStyle* pStyle) {
	m_pStyle = pStyle;
	m_bInWheelMessage = false;
}

LRESULT CShortcutsPage::OnCreate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	m_lblTitle.Create(m_hWnd, rcDefault, CNLS::GetString(_T("Help")), WS_CHILD | WS_VISIBLE | SS_NOPREFIX);
	m_lblTitle.SetFont(m_pStyle->TitleFont);
	m_list.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOSEL | LBS_NOINTEGRALHEIGHT, 0, ID_LIST);
	m_list.SetFont(m_pStyle->Font);
	m_list.SetItemHeight(0, m_pStyle->TextHeight + Scale(12));
	FillList();
	return 0;
}

void CShortcutsPage::FillList() {
	for (int i = 0; i < NUM_ITEMS; i++) {
		const Item& item = GetItem(i);
		if (item.Group != NULL) {
			Row row = { i, true };
			m_rows.push_back(row);
			m_list.AddString(CNLS::GetString(item.Group));
		}
		Row row = { i, false };
		m_rows.push_back(row);
		// the text is only read by screen readers, the list is drawn by this window
		CString sText(CNLS::GetString(item.Label));
		std::vector<CString> keys;
		GetKeys(item, keys);
		for (const CString& sKey : keys) sText += _T(", ") + sKey;
		m_list.AddString(sText);
	}
}

LRESULT CShortcutsPage::OnSize(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CRect rect;
	GetClientRect(&rect);
	if (rect.IsRectEmpty() || !m_list.IsWindow()) return 0;
	int nMargin = Scale(24), nTop = Scale(18), nTitleHeight = (m_pStyle->TextHeight * 8) / 5 + Scale(4);
	m_lblTitle.MoveWindow(nMargin, nTop, rect.Width() - 2 * nMargin, nTitleHeight);
	int nListTop = nTop + nTitleHeight + Scale(6);
	m_list.MoveWindow(nMargin, nListTop, rect.Width() - nMargin - Scale(8), max(0, rect.bottom - nListTop));
	return 0;
}

LRESULT CShortcutsPage::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC dc(m_hWnd);
	CRect rect;
	GetClientRect(&rect);
	dc.FillRect(&rect, m_pStyle->PageBrush);
	return 0;
}

LRESULT CShortcutsPage::OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	// The list sends the message back to this window when it cannot scroll
	if (!m_bInWheelMessage) {
		m_bInWheelMessage = true;
		m_list.SendMessage(uMsg, wParam, lParam);
		m_bInWheelMessage = false;
	}
	return 0;
}

LRESULT CShortcutsPage::OnMeasureItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	((MEASUREITEMSTRUCT*)lParam)->itemHeight = m_pStyle->TextHeight + Scale(12);
	return TRUE;
}

LRESULT CShortcutsPage::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlType != ODT_LISTBOX) {
		bHandled = FALSE;
		return FALSE;
	}
	CDCHandle dc(pDraw->hDC);
	CRect rect(pDraw->rcItem);
	dc.FillRect(&rect, m_pStyle->PageBrush);
	if ((int)pDraw->itemID < 0 || pDraw->itemID >= m_rows.size()) {
		return TRUE;
	}
	const Row& row = m_rows[pDraw->itemID];
	const Item& item = GetItem(row.ItemIndex);
	rect.right -= Scale(16);
	HFONT hOldFont = dc.SelectFont(row.IsGroup ? m_pStyle->GroupFont : m_pStyle->Font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(m_pStyle->Text);
	if (row.IsGroup) {
		rect.bottom -= Scale(3);
		dc.DrawText(CNLS::GetString(item.Group), -1, &rect, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	} else {
		CRect rectLine(rect.left, rect.bottom - 1, rect.right, rect.bottom);
		dc.FillSolidRect(&rectLine, m_pStyle->CardBorder);
		dc.SetBkMode(TRANSPARENT);
		// keys at the right side
		std::vector<CString> keys;
		GetKeys(item, keys);
		int nRight = rect.right;
		for (int i = (int)keys.size() - 1; i >= 0; i--) {
			CSize size;
			dc.GetTextExtent(keys[i], keys[i].GetLength(), &size);
			CRect rectKey(max(rect.left, nRight - max((int)size.cx + Scale(14), Scale(28))), rect.top + Scale(3), nRight, rect.bottom - Scale(4));
			UITheme::FillRoundRect(dc, rectKey, (float)Scale(4), m_pStyle->Card, m_pStyle->CardBorder);
			dc.DrawText(keys[i], -1, &rectKey, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			nRight = rectKey.left - Scale(6);
		}
		CRect rectText(rect.left, rect.top, max(rect.left, nRight - Scale(6)), rect.bottom - 1);
		dc.DrawText(CNLS::GetString(item.Label), -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	}
	dc.SelectFont(hOldFont);
	return TRUE;
}

LRESULT CShortcutsPage::OnCtlColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetTextColor((HDC)wParam, m_pStyle->Text);
	::SetBkColor((HDC)wParam, m_pStyle->Page);
	return (LRESULT)(HBRUSH)m_pStyle->PageBrush;
}

LRESULT CShortcutsPage::OnCtlColorListBox(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetBkColor((HDC)wParam, m_pStyle->Page);
	return (LRESULT)(HBRUSH)m_pStyle->PageBrush;
}
