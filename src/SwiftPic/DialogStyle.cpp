#include "StdAfx.h"
#include "DialogStyle.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "comctl32.lib")

static bool IsClass(HWND hWnd, LPCTSTR sClass) {
	TCHAR sName[64] = { 0 };
	::GetClassName(hWnd, sName, _countof(sName));
	return _tcsicmp(sName, sClass) == 0;
}

static CString GetText(HWND hWnd) {
	CString sText;
	int nLength = ::GetWindowTextLength(hWnd);
	::GetWindowText(hWnd, sText.GetBuffer(nLength + 1), nLength + 1);
	sText.ReleaseBuffer();
	return sText;
}

// Dialog units depend on the average size of the characters
static CSize GetBaseUnits(HWND hWnd, HFONT hFont) {
	CClientDC dc(hWnd);
	HFONT hOldFont = dc.SelectFont(hFont);
	CSize size;
	dc.GetTextExtent(_T("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"), 52, &size);
	TEXTMETRIC metric;
	dc.GetTextMetrics(&metric);
	dc.SelectFont(hOldFont);
	return CSize((size.cx / 26 + 1) / 2, metric.tmHeight);
}

static bool IsPushButton(HWND hWnd) {
	return IsClass(hWnd, WC_BUTTON) && (::GetWindowLong(hWnd, GWL_STYLE) & BS_TYPEMASK) == BS_OWNERDRAW;
}

CDialogStyle::~CDialogStyle() {
	if (m_hDlg != NULL && ::IsWindow(m_hDlg)) {
		::RemoveWindowSubclass(m_hDlg, DialogProc, 1);
	}
}

CRect CDialogStyle::GetControlRect(HWND hDlg, int nControlId) {
	CRect rect;
	::GetWindowRect(::GetDlgItem(hDlg, nControlId), &rect);
	::MapWindowPoints(HWND_DESKTOP, hDlg, (LPPOINT)&rect, 2);
	return rect;
}

void CDialogStyle::Apply(HWND hDlg, int nPrimaryId) {
	m_hDlg = hDlg;
	m_nPrimaryId = nPrimaryId;
	m_backBrush.CreateSolidBrush(UITheme::Colors().Panel);
	m_fieldBrush.CreateSolidBrush(UITheme::Colors().Field);
	UITheme::ApplyToTitleBar(hDlg);
	HelpersGUI::DisableDialogScaling(hDlg);
	::SetWindowLongPtr(hDlg, GWL_STYLE, ::GetWindowLongPtr(hDlg, GWL_STYLE) | WS_CLIPCHILDREN);

	NONCLIENTMETRICS metrics{ 0 };
	LOGFONT logFont{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		logFont = metrics.lfMessageFont;
	} else {
		::GetObject((HFONT)::GetStockObject(DEFAULT_GUI_FONT), sizeof(logFont), &logFont);
	}
	m_font.CreateFontIndirect(&logFont);

	ScaleToFont();
	for (HWND hChild = ::GetWindow(hDlg, GW_CHILD); hChild != NULL; hChild = ::GetWindow(hChild, GW_HWNDNEXT)) {
		StyleControl(hChild);
	}
	::SetWindowSubclass(hDlg, DialogProc, 1, (DWORD_PTR)this);
	::InvalidateRect(hDlg, NULL, TRUE);
}

// The template was laid out with another font, maybe for another screen
void CDialogStyle::ScaleToFont() {
	CRect oldUnits(0, 0, 400, 800);
	::MapDialogRect(m_hDlg, &oldUnits);
	CSize newBase = GetBaseUnits(m_hDlg, m_font);
	double dScaleX = newBase.cx * 100.0 / oldUnits.right, dScaleY = newBase.cy * 100.0 / oldUnits.bottom;

	for (HWND hChild = ::GetWindow(m_hDlg, GW_CHILD); hChild != NULL; hChild = ::GetWindow(hChild, GW_HWNDNEXT)) {
		CRect rect;
		if (IsClass(hChild, WC_COMBOBOX)) {
			// size with the opened list
			::SendMessage(hChild, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&rect);
		} else {
			::GetWindowRect(hChild, &rect);
		}
		::MapWindowPoints(HWND_DESKTOP, m_hDlg, (LPPOINT)&rect, 2);
		::SendMessage(hChild, WM_SETFONT, (WPARAM)(HFONT)m_font, FALSE);
		::SetWindowPos(hChild, NULL, Helpers::RoundToInt(rect.left * dScaleX), Helpers::RoundToInt(rect.top * dScaleY),
			Helpers::RoundToInt(rect.Width() * dScaleX), Helpers::RoundToInt(rect.Height() * dScaleY), SWP_NOZORDER | SWP_NOACTIVATE);
	}

	CRect client;
	::GetClientRect(m_hDlg, &client);
	CRect window(0, 0, Helpers::RoundToInt(client.Width() * dScaleX), Helpers::RoundToInt(client.Height() * dScaleY));
	CRect oldWindow;
	::GetWindowRect(m_hDlg, &oldWindow);
	::SetWindowPos(m_hDlg, NULL, 0, 0, window.Width() + oldWindow.Width() - client.Width(), window.Height() + oldWindow.Height() - client.Height(),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void CDialogStyle::StyleControl(HWND hControl) {
	CRect rect;
	::GetWindowRect(hControl, &rect);
	::MapWindowPoints(HWND_DESKTOP, m_hDlg, (LPPOINT)&rect, 2);
	CWindow control(hControl);

	if (IsClass(hControl, WC_EDIT)) {
		// The frame is painted by the dialog around the smaller edit control
		control.ModifyStyle(WS_BORDER, 0);
		control.ModifyStyleEx(WS_EX_CLIENTEDGE, 0);
		int nHeight = GetBaseUnits(m_hDlg, m_font).cy, nPadding = HelpersGUI::ScaleToScreen(8);
		Field field = { hControl, rect };
		m_fields.push_back(field);
		control.SetWindowPos(NULL, rect.left + nPadding, rect.top + (rect.Height() - nHeight) / 2, rect.Width() - 2 * nPadding, nHeight,
			SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	} else if (IsClass(hControl, WC_COMBOBOX)) {
		if (UITheme::IsDark()) {
			::SetWindowTheme(hControl, L"DarkMode_CFD", NULL);
		}
		// as high as an edit field
		CComboBox combo(hControl);
		int nLine = GetBaseUnits(m_hDlg, m_font).cy;
		combo.SetItemHeight(-1, combo.GetItemHeight(-1) + nLine * 2 - rect.Height());
		combo.SetItemHeight(0, nLine + HelpersGUI::ScaleToScreen(8));
	} else if (IsClass(hControl, WC_BUTTON)) {
		DWORD nType = control.GetStyle() & BS_TYPEMASK;
		if (nType == BS_PUSHBUTTON || nType == BS_DEFPUSHBUTTON) {
			control.ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
		}
	} else if (IsClass(hControl, WC_LISTVIEW)) {
		const UITheme::Palette& colors = UITheme::Colors();
		CListViewCtrl list(hControl);
		list.ModifyStyleEx(WS_EX_CLIENTEDGE, 0);
		list.ModifyStyle(0, WS_BORDER, SWP_FRAMECHANGED);
		list.SetBkColor(colors.Field);
		list.SetTextBkColor(colors.Field);
		list.SetTextColor(colors.Text);
		::SetWindowTheme(hControl, UITheme::IsDark() ? L"DarkMode_Explorer" : L"Explorer", NULL);
		if (UITheme::IsDark()) {
			::SetWindowTheme(list.GetHeader(), L"DarkMode_ItemsView", NULL);
		}
		::SetWindowSubclass(hControl, ListViewProc, 1, 0);
	}
}

void CDialogStyle::DrawButton(const DRAWITEMSTRUCT& draw) {
	const UITheme::Palette& colors = UITheme::Colors();
	bool bPrimary = (int)draw.CtlID == m_nPrimaryId;
	bool bPressed = (draw.itemState & ODS_SELECTED) != 0;
	bool bDisabled = (draw.itemState & ODS_DISABLED) != 0;
	bool bAccent = bPrimary && !bDisabled;
	CRect rect(draw.rcItem);
	::FillRect(draw.hDC, &rect, m_backBrush);
	UITheme::FillRoundRect(draw.hDC, rect, (float)HelpersGUI::ScaleToScreen(6), bAccent ? colors.Accent : bPressed ? colors.Pressed : colors.Field,
		bDisabled ? colors.Border : (bAccent && !bPressed) ? colors.Accent : bPressed ? colors.Text : colors.Control);
	if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT)) {
		CRect focusRect(rect);
		focusRect.DeflateRect(HelpersGUI::ScaleToScreen(3), HelpersGUI::ScaleToScreen(3));
		::DrawFocusRect(draw.hDC, &focusRect);
	}
	::SetBkMode(draw.hDC, TRANSPARENT);
	::SetTextColor(draw.hDC, bDisabled ? colors.TextDisabled : bAccent ? colors.TextOnAccent : colors.Text);
	::DrawText(draw.hDC, GetText(draw.hwndItem), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void CDialogStyle::DrawComboItem(const DRAWITEMSTRUCT& draw) {
	const UITheme::Palette& colors = UITheme::Colors();
	CRect rect(draw.rcItem);
	if ((draw.itemState & ODS_COMBOBOXEDIT) == 0) {
		CBrush brush;
		brush.CreateSolidBrush((draw.itemState & ODS_SELECTED) ? colors.Selected : colors.Field);
		::FillRect(draw.hDC, &rect, brush);
	}
	if ((int)draw.itemID >= 0) {
		int nLength = (int)::SendMessage(draw.hwndItem, CB_GETLBTEXTLEN, draw.itemID, 0);
		if (nLength <= 0) return;
		CString sItem;
		::SendMessage(draw.hwndItem, CB_GETLBTEXT, draw.itemID, (LPARAM)sItem.GetBuffer(nLength + 1));
		sItem.ReleaseBuffer();
		rect.left += HelpersGUI::ScaleToScreen(6);
		::SetBkMode(draw.hDC, TRANSPARENT);
		::SetTextColor(draw.hDC, (draw.itemState & ODS_DISABLED) ? colors.TextDisabled : colors.Text);
		::DrawText(draw.hDC, sItem, -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}
}

// Radio buttons, normal ones and those that look like a push button
void CDialogStyle::DrawOption(const NMCUSTOMDRAW& draw) {
	const UITheme::Palette& colors = UITheme::Colors();
	HWND hButton = draw.hdr.hwndFrom;
	bool bChecked = ::SendMessage(hButton, BM_GETCHECK, 0, 0) == BST_CHECKED;
	bool bHot = (draw.uItemState & CDIS_HOT) != 0;
	bool bFocus = (draw.uItemState & CDIS_FOCUS) != 0 && (::SendMessage(hButton, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0;
	CRect rect;
	::GetClientRect(hButton, &rect);
	::FillRect(draw.hdc, &rect, m_backBrush);
	CString sText = GetText(hButton);
	HGDIOBJ hOldFont = ::SelectObject(draw.hdc, m_font);
	::SetBkMode(draw.hdc, TRANSPARENT);
	::SetTextColor(draw.hdc, ::IsWindowEnabled(hButton) ? colors.Text : colors.TextDisabled);

	if (::GetWindowLong(hButton, GWL_STYLE) & BS_PUSHLIKE) {
		rect.DeflateRect(1, 1);
		UITheme::FillRoundRect(draw.hdc, rect, (float)HelpersGUI::ScaleToScreen(4), bChecked ? colors.Accent : bHot ? colors.Hover : colors.Field,
			bChecked ? colors.Accent : colors.Control);
		if (bChecked) ::SetTextColor(draw.hdc, colors.TextOnAccent);
		::DrawText(draw.hdc, sText, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		if (bFocus) {
			rect.DeflateRect(HelpersGUI::ScaleToScreen(2), HelpersGUI::ScaleToScreen(2));
			::DrawFocusRect(draw.hdc, &rect);
		}
	} else {
		float fRadius = min(HelpersGUI::ScaleToScreen(16), min(rect.Width(), rect.Height())) * 0.5f;
		float fY = rect.Height() * 0.5f;
		UITheme::FillCircle(draw.hdc, fRadius, fY, fRadius, bChecked ? colors.Accent : bHot ? colors.Text : colors.Control);
		if (bChecked) {
			UITheme::FillCircle(draw.hdc, fRadius, fY, fRadius * 0.45f, colors.TextOnAccent);
		} else {
			UITheme::FillCircle(draw.hdc, fRadius, fY, fRadius - max(1, HelpersGUI::ScaleToScreen(1)), colors.Field);
		}
		if (!sText.IsEmpty()) {
			rect.left += (int)(2 * fRadius) + HelpersGUI::ScaleToScreen(8);
			CRect textRect(rect);
			::DrawText(draw.hdc, sText, -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
			if (bFocus) {
				CSize size;
				::GetTextExtentPoint32(draw.hdc, sText, sText.GetLength(), &size);
				textRect.left -= 2;
				textRect.right = min(textRect.right, textRect.left + size.cx + 4);
				::DrawFocusRect(draw.hdc, &textRect);
			}
		}
	}
	::SelectObject(draw.hdc, hOldFont);
}

bool CDialogStyle::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& lResult) {
	const UITheme::Palette& colors = UITheme::Colors();
	switch (uMsg) {
	case WM_CTLCOLORDLG:
	case WM_CTLCOLORSTATIC:
	case WM_CTLCOLORBTN:
		::SetTextColor((HDC)wParam, colors.Text);
		::SetBkColor((HDC)wParam, colors.Panel);
		lResult = (LRESULT)(HBRUSH)m_backBrush;
		return true;
	case WM_CTLCOLOREDIT:
	case WM_CTLCOLORLISTBOX:
		::SetTextColor((HDC)wParam, colors.Text);
		::SetBkColor((HDC)wParam, colors.Field);
		lResult = (LRESULT)(HBRUSH)m_fieldBrush;
		return true;
	case WM_ERASEBKGND: {
		CRect client;
		::GetClientRect(m_hDlg, &client);
		::FillRect((HDC)wParam, &client, m_backBrush);
		for (const Field& field : m_fields) {
			if (::IsWindowVisible(field.hEdit)) {
				UITheme::FillRoundRect((HDC)wParam, field.frame, (float)HelpersGUI::ScaleToScreen(4), colors.Field,
					(::GetFocus() == field.hEdit) ? colors.Accent : colors.Control);
			}
		}
		lResult = TRUE;
		return true;
	}
	case WM_DRAWITEM: {
		const DRAWITEMSTRUCT& draw = *(const DRAWITEMSTRUCT*)lParam;
		if (draw.CtlType == ODT_BUTTON) {
			DrawButton(draw);
		} else if (draw.CtlType == ODT_COMBOBOX) {
			DrawComboItem(draw);
		} else {
			return false;
		}
		lResult = TRUE;
		return true;
	}
	case WM_NOTIFY: {
		const NMHDR& header = *(const NMHDR*)lParam;
		if (header.code == NM_CUSTOMDRAW && IsClass(header.hwndFrom, WC_BUTTON)) {
			const NMCUSTOMDRAW& draw = *(const NMCUSTOMDRAW*)lParam;
			if (draw.dwDrawStage == CDDS_PREERASE) {
				DrawOption(draw);
				lResult = CDRF_SKIPDEFAULT;
			} else {
				lResult = CDRF_DODEFAULT;
			}
			return true;
		}
		return false;
	}
	case WM_COMMAND:
		if (lParam != 0 && (HIWORD(wParam) == EN_SETFOCUS || HIWORD(wParam) == EN_KILLFOCUS)) {
			for (const Field& field : m_fields) {
				if (field.hEdit == (HWND)lParam) ::InvalidateRect(m_hDlg, &field.frame, TRUE);
			}
		}
		return false;
	case DM_GETDEFID:
		// Enter presses the button with the focus, Windows does not do this for owner drawn buttons
		if (IsPushButton(::GetFocus()) && ::GetParent(::GetFocus()) == m_hDlg) {
			lResult = MAKELRESULT(::GetDlgCtrlID(::GetFocus()), DC_HASDEFID);
			return true;
		}
		return false;
	}
	return false;
}

LRESULT CALLBACK CDialogStyle::DialogProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uId, DWORD_PTR dwData) {
	CDialogStyle* pStyle = (CDialogStyle*)dwData;
	if (uMsg == WM_NCDESTROY) {
		::RemoveWindowSubclass(hWnd, DialogProc, uId);
		pStyle->m_hDlg = NULL;
	} else {
		LRESULT lResult = 0;
		if (pStyle->HandleMessage(uMsg, wParam, lParam, lResult)) {
			return lResult;
		}
	}
	return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// The header sends its notifications to the list view
LRESULT CALLBACK CDialogStyle::ListViewProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uId, DWORD_PTR /*dwData*/) {
	if (uMsg == WM_NOTIFY && ((NMHDR*)lParam)->code == NM_CUSTOMDRAW) {
		NMCUSTOMDRAW* pDraw = (NMCUSTOMDRAW*)lParam;
		if (pDraw->dwDrawStage == CDDS_PREPAINT) {
			return CDRF_NOTIFYITEMDRAW;
		} else if (pDraw->dwDrawStage == CDDS_ITEMPREPAINT) {
			::SetTextColor(pDraw->hdc, UITheme::Colors().Text);
			return CDRF_DODEFAULT;
		}
	} else if (uMsg == WM_NCDESTROY) {
		::RemoveWindowSubclass(hWnd, ListViewProc, uId);
	}
	return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}