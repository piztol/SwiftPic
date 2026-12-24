#include "StdAfx.h"
#include "MessageDlg.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include "UITheme.h"

static const UINT TEXT_FORMAT = DT_LEFT | DT_NOPREFIX | DT_WORDBREAK | DT_EDITCONTROL | DT_EXPANDTABS;

int CMessageDlg::Show(HWND hWnd, LPCTSTR sText, LPCTSTR sTitle, UINT nFlags) {
	if (HelpersGUI::ScreenScaling <= 0) {
		return ::MessageBox(hWnd, sText, sTitle, nFlags); // the main window does not exist yet
	}
	// The translations of 'yes' and 'no' are in lower case
	CString sYes(CNLS::GetString(_T("yes"))), sNo(CNLS::GetString(_T("no")));
	if (!sYes.IsEmpty()) sYes = CString(sYes.Left(1)).MakeUpper() + sYes.Mid(1);
	if (!sNo.IsEmpty()) sNo = CString(sNo.Left(1)).MakeUpper() + sNo.Mid(1);

	std::vector<Button> buttons;
	UINT nType = nFlags & MB_TYPEMASK;
	if (nType == MB_YESNO || nType == MB_YESNOCANCEL) {
		buttons.push_back({ IDYES, sYes });
		buttons.push_back({ IDNO, sNo });
	} else {
		buttons.push_back({ IDOK, CNLS::GetString(_T("OK")) });
	}
	if (nType == MB_YESNOCANCEL || nType == MB_OKCANCEL) {
		buttons.push_back({ IDCANCEL, CNLS::GetString(_T("Cancel")) });
	}
	size_t nDefault = min((size_t)((nFlags & MB_DEFMASK) >> 8), buttons.size() - 1);
	return ShowButtons(hWnd, NULL, sText, sTitle, nFlags & MB_ICONMASK, buttons, buttons[nDefault].nID, buttons.back().nID);
}

int CMessageDlg::ShowButtons(HWND hWnd, LPCTSTR sHeading, LPCTSTR sText, LPCTSTR sTitle, UINT nIcon, const std::vector<Button>& buttons, int nDefaultId, int nCancelId) {
	CMessageDlg dialog;
	dialog.m_sHeading = sHeading;
	dialog.m_sText = sText;
	dialog.m_sText.Trim();
	dialog.m_sTitle = sTitle;
	dialog.m_nIcon = nIcon;
	dialog.m_buttons = buttons;
	dialog.m_nDefaultId = nDefaultId;
	dialog.m_nCancelId = nCancelId;
	if (nIcon != 0) {
		::MessageBeep(nIcon);
	}
	INT_PTR nResult = dialog.DoModal(hWnd);
	return (nResult <= 0) ? nCancelId : (int)nResult;
}

LRESULT CMessageDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	SetWindowText(m_sTitle);
	for (size_t i = 0; i < m_buttons.size(); i++) {
		CButton button;
		button.Create(m_hWnd, CRect(0, 0, 10, 10), m_buttons[i].sText, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, m_buttons[i].nID);
	}
	m_style.Apply(m_hWnd, m_nDefaultId);

	LOGFONT logFont{ 0 };
	::GetObject(m_style.GetFont(), sizeof(logFont), &logFont);
	logFont.lfHeight = logFont.lfHeight * 4 / 3;
	logFont.lfWeight = FW_SEMIBOLD;
	m_headingFont.CreateFontIndirect(&logFont);

	const int nMargin = HelpersGUI::ScaleToScreen(24), nGap = HelpersGUI::ScaleToScreen(10), nIconSize = HelpersGUI::ScaleToScreen(32);
	const int nMaxText = HelpersGUI::ScaleToScreen(440);
	const int nButtonHeight = HelpersGUI::ScaleToScreen(32);
	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(m_headingFont);
	CRect heading(0, 0, nMaxText, 0), text(0, 0, nMaxText, 0);
	if (!m_sHeading.IsEmpty()) dc.DrawText(m_sHeading, -1, &heading, TEXT_FORMAT | DT_CALCRECT); else heading.right = 0;
	dc.SelectFont(m_style.GetFont());
	if (!m_sText.IsEmpty()) dc.DrawText(m_sText, -1, &text, TEXT_FORMAT | DT_CALCRECT); else text.right = 0;

	std::vector<int> widths;
	int nButtons = 0;
	for (size_t i = 0; i < m_buttons.size(); i++) {
		CSize size;
		dc.GetTextExtent(m_buttons[i].sText, m_buttons[i].sText.GetLength(), &size);
		widths.push_back(max(HelpersGUI::ScaleToScreen(96), (int)size.cx + HelpersGUI::ScaleToScreen(32)));
		nButtons += widths[i] + ((i > 0) ? nGap : 0);
	}
	dc.SelectFont(hOldFont);

	int nTextLeft = nMargin + ((m_nIcon != 0) ? nIconSize + HelpersGUI::ScaleToScreen(16) : 0);
	int nWidth = max(nTextLeft + max(heading.Width(), text.Width()) + nMargin, max(nButtons + 2 * nMargin, HelpersGUI::ScaleToScreen(320)));
	int nHeadingGap = (m_sHeading.IsEmpty() || m_sText.IsEmpty()) ? 0 : nGap;
	int nTextHeight = heading.Height() + nHeadingGap + text.Height();
	int nContent = max(nTextHeight, (m_nIcon != 0) ? nIconSize : 0);
	int nY = nMargin + (nContent - nTextHeight) / 2;
	m_iconRect = CRect(CPoint(nMargin, nMargin), CSize(nIconSize, nIconSize));
	m_headingRect = CRect(nTextLeft, nY, nWidth - nMargin, nY + heading.Height());
	m_textRect = CRect(nTextLeft, m_headingRect.bottom + nHeadingGap, nWidth - nMargin, m_headingRect.bottom + nHeadingGap + text.Height());

	nY = nMargin + nContent + nMargin;
	int nX = nWidth - nMargin - nButtons;
	for (size_t i = 0; i < m_buttons.size(); i++) {
		::SetWindowPos(GetDlgItem(m_buttons[i].nID), HWND_BOTTOM, nX, nY, widths[i], nButtonHeight, SWP_NOACTIVATE); // keeps the tab order
		nX += widths[i] + nGap;
	}
	nY += nButtonHeight + HelpersGUI::ScaleToScreen(20);

	CRect rect(0, 0, nWidth, nY), window, client;
	GetWindowRect(&window);
	GetClientRect(&client);
	SetWindowPos(NULL, 0, 0, nWidth + window.Width() - client.Width(), nY + window.Height() - client.Height(), SWP_NOMOVE | SWP_NOZORDER);
	CenterWindow(GetParent());
	::SetFocus(GetDlgItem(m_nDefaultId));
	return FALSE; // focus has been set
}

LRESULT CMessageDlg::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC dc(m_hWnd);
	const UITheme::Palette& colors = UITheme::Colors();
	dc.SetBkMode(TRANSPARENT);
	HFONT hOldFont = dc.SelectFont(m_headingFont);
	if (m_nIcon != 0) {
		bool bDark = UITheme::IsDark();
		COLORREF iconColor = (m_nIcon == MB_ICONERROR) ? (bDark ? RGB(0xff, 0x8a, 0x80) : RGB(0xc4, 0x2b, 0x1c)) :
			(m_nIcon == MB_ICONWARNING) ? (bDark ? RGB(0xff, 0xc8, 0x4a) : RGB(0xc2, 0x6a, 0x00)) : colors.Accent;
		LPCTSTR sSign = (m_nIcon == MB_ICONERROR) ? _T("\x00D7") : (m_nIcon == MB_ICONWARNING) ? _T("!") : (m_nIcon == MB_ICONQUESTION) ? _T("?") : _T("i");
		float fRadius = m_iconRect.Width() * 0.5f;
		UITheme::FillCircle(dc, m_iconRect.left + fRadius, m_iconRect.top + fRadius, fRadius, iconColor);
		dc.SetTextColor(colors.TextOnAccent);
		dc.DrawText(sSign, -1, &m_iconRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}
	dc.SetTextColor(colors.Text);
	dc.DrawText(m_sHeading, -1, &m_headingRect, TEXT_FORMAT);
	dc.SelectFont(m_style.GetFont());
	dc.DrawText(m_sText, -1, &m_textRect, TEXT_FORMAT);
	dc.SelectFont(hOldFont);
	return 0;
}

LRESULT CMessageDlg::OnCommand(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	int nID = LOWORD(wParam);
	for (size_t i = 0; i < m_buttons.size(); i++) {
		if (m_buttons[i].nID == nID) {
			EndDialog(nID);
			return 0;
		}
	}
	if (nID == IDCANCEL) {
		EndDialog(m_nCancelId); // Escape or the button in the title bar
	}
	return 0;
}