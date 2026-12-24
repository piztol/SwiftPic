#include "StdAfx.h"
#include "DefaultViewerDlg.h"
#include "FileExtensionsRegistry.h"
#include "MessageDlg.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

static const struct { LPCTSTR Name; LPCTSTR Extension; } FORMATS[] = {
	{ _T("JPG"), _T(".jpg") }, { _T("PNG"), _T(".png") }, { _T("GIF"), _T(".gif") }, { _T("BMP"), _T(".bmp") },
	{ _T("TIFF"), _T(".tif") }, { _T("WebP"), _T(".webp") }, { _T("HEIC"), _T(".heic") }, { _T("AVIF"), _T(".avif") }
};

static int Scale(int nPixels) {
	return HelpersGUI::ScaleToScreen(nPixels);
}

CString CDefaultViewerDlg::GetSteps() {
	return CString(_T("1.  ")) + CNLS::GetString(_T("Click \"Open Windows settings\" below. The page of SwiftPic opens.")) +
		_T("\n2.  ") + CNLS::GetString(_T("Click the program shown below a format, for example .jpg.")) +
		_T("\n3.  ") + CNLS::GetString(_T("Choose SwiftPic and click \"Set default\". Repeat this for other formats."));
}

void CDefaultViewerDlg::ReadPrograms() {
	for (int i = 0; i < NUM_FORMATS; i++) {
		TCHAR sText[MAX_PATH] = { 0 };
		DWORD nSize = MAX_PATH;
		m_bIsSwiftPic[i] = SUCCEEDED(::AssocQueryString(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_EXECUTABLE, FORMATS[i].Extension, NULL, sText, &nSize)) &&
			_tcsicmp(::PathFindFileName(sText), _T("SwiftPic.exe")) == 0;
		nSize = MAX_PATH;
		sText[0] = 0;
		if (m_bIsSwiftPic[i]) {
			m_programs[i] = _T("SwiftPic");
		} else if (SUCCEEDED(::AssocQueryString(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_FRIENDLYAPPNAME, FORMATS[i].Extension, NULL, sText, &nSize)) && sText[0] != 0) {
			m_programs[i] = sText;
		} else {
			m_programs[i] = CNLS::GetString(_T("No program"));
		}
	}
}

LRESULT CDefaultViewerDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	SetWindowText(CNLS::GetString(_T("Default image viewer")));
	UITheme::ApplyToTitleBar(m_hWnd);
	m_backBrush.CreateSolidBrush(UITheme::Colors().Panel);

	NONCLIENTMETRICS metrics{ 0 };
	LOGFONT logFont{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		logFont = metrics.lfMessageFont;
	} else {
		::GetObject((HFONT)::GetStockObject(DEFAULT_GUI_FONT), sizeof(logFont), &logFont);
	}
	m_font.CreateFontIndirect(&logFont);
	logFont.lfWeight = FW_SEMIBOLD;
	m_boldFont.CreateFontIndirect(&logFont);

	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(m_font);
	TEXTMETRIC textMetric;
	dc.GetTextMetrics(&textMetric);
	m_nTextHeight = textMetric.tmHeight;

	const int nWidth = Scale(500), nMargin = Scale(24), nButtonHeight = Scale(32);
	int nY = Scale(18);
	m_introRect = CRect(nMargin, nY, nWidth - nMargin, nY + m_nTextHeight);
	nY = m_introRect.bottom + Scale(10);
	m_listRect = CRect(nMargin, nY, nWidth - nMargin, nY + (NUM_FORMATS / 2) * (m_nTextHeight + Scale(12)) + Scale(12));
	nY = m_listRect.bottom + Scale(16);
	m_stepsRect = CRect(nMargin, nY, nWidth - nMargin, nY);
	dc.DrawText(GetSteps(), -1, &m_stepsRect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	m_stepsRect.right = nWidth - nMargin;
	nY = m_stepsRect.bottom + Scale(20);

	CString sOpen(CNLS::GetString(_T("Open Windows settings")));
	CSize size;
	dc.GetTextExtent(sOpen, sOpen.GetLength(), &size);
	dc.SelectFont(hOldFont);
	int nOpenWidth = size.cx + Scale(32), nCloseWidth = Scale(96);
	CWindow btnOpen(GetDlgItem(IDOK)), btnClose(GetDlgItem(IDCANCEL));
	btnOpen.SetWindowText(sOpen);
	btnClose.SetWindowText(CNLS::GetString(_T("Close")));
	btnOpen.ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
	btnClose.ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
	btnClose.SetWindowPos(NULL, nWidth - nMargin - nCloseWidth, nY, nCloseWidth, nButtonHeight, SWP_NOZORDER);
	btnOpen.SetWindowPos(NULL, nWidth - nMargin - nCloseWidth - Scale(10) - nOpenWidth, nY, nOpenWidth, nButtonHeight, SWP_NOZORDER);
	btnOpen.SetFont(m_font);
	btnClose.SetFont(m_font);
	nY += nButtonHeight + Scale(20);

	CRect rect(0, 0, nWidth, nY);
	::AdjustWindowRectEx(&rect, GetStyle(), FALSE, GetExStyle());
	SetWindowPos(NULL, 0, 0, rect.Width(), rect.Height(), SWP_NOMOVE | SWP_NOZORDER);
	CenterWindow(GetParent());
	ReadPrograms();
	return TRUE;
}

LRESULT CDefaultViewerDlg::OnActivate(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (LOWORD(wParam) != WA_INACTIVE) {
		// the user comes back from the Windows settings
		ReadPrograms();
		Invalidate();
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CDefaultViewerDlg::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC dc(m_hWnd);
	const UITheme::Palette& colors = UITheme::Colors();
	HFONT hOldFont = dc.SelectFont(m_font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.Text);
	dc.DrawText(CNLS::GetString(_T("These programs open your images now:")), -1, &m_introRect, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

	UITheme::FillRoundRect(dc, m_listRect, (float)Scale(6), colors.Field, colors.Border);
	int nRowHeight = m_nTextHeight + Scale(12), nRows = NUM_FORMATS / 2, nColumnWidth = m_listRect.Width() / 2;
	for (int i = 0; i < NUM_FORMATS; i++) {
		CRect rect(CPoint(m_listRect.left + (i / nRows) * nColumnWidth + Scale(14), m_listRect.top + Scale(6) + (i % nRows) * nRowHeight), 
			CSize(nColumnWidth - Scale(20), nRowHeight));
		dc.SetTextColor(colors.TextDim);
		dc.DrawText(FORMATS[i].Name, -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		rect.left += Scale(54);
		if (m_bIsSwiftPic[i]) dc.SelectFont(m_boldFont);
		dc.SetTextColor(m_bIsSwiftPic[i] ? colors.Accent : colors.Text);
		dc.DrawText(m_programs[i], -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		dc.SelectFont(m_font);
	}
	dc.SetTextColor(colors.Text);
	dc.DrawText(GetSteps(), -1, &m_stepsRect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	return 0;
}

LRESULT CDefaultViewerDlg::OnCtlColor(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	if (m_backBrush.IsNull()) {
		bHandled = FALSE;
		return 0;
	}
	return (LRESULT)(HBRUSH)m_backBrush;
}

LRESULT CDefaultViewerDlg::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlType != ODT_BUTTON) {
		bHandled = FALSE;
		return 0;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	bool bOk = pDraw->CtlID == IDOK;
	bool bPressed = (pDraw->itemState & ODS_SELECTED) != 0;
	CRect rect(pDraw->rcItem);
	::FillRect(pDraw->hDC, &rect, m_backBrush);
	UITheme::FillRoundRect(pDraw->hDC, rect, (float)HelpersGUI::ScaleToScreen(6), bOk ? colors.Accent : bPressed ? colors.Pressed : colors.Field,
		(bOk && !bPressed) ? colors.Accent : bPressed ? colors.Text : colors.Control);
	if ((pDraw->itemState & ODS_FOCUS) && !(pDraw->itemState & ODS_NOFOCUSRECT)) {
		CRect focusRect(rect);
		focusRect.DeflateRect(HelpersGUI::ScaleToScreen(3), HelpersGUI::ScaleToScreen(3));
		::DrawFocusRect(pDraw->hDC, &focusRect);
	}
	CString sText;
	::GetWindowText(pDraw->hwndItem, sText.GetBuffer(64), 64);
	sText.ReleaseBuffer();
	::SetBkMode(pDraw->hDC, TRANSPARENT);
	::SetTextColor(pDraw->hDC, bOk ? colors.TextOnAccent : colors.Text);
	::DrawText(pDraw->hDC, sText, sText.GetLength(), &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	return TRUE;
}

LRESULT CDefaultViewerDlg::OnOpenSettings(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	CFileExtensionsRegistration registry;
	if (registry.Register()) {
		registry.LaunchApplicationAssociationDialog();
	} else {
		CString sError = CNLS::GetString(_T("Error while writing the following registry key"));
		sError += _T(":\n");
		sError += registry.GetLastFailedRegistryKey();
		CMessageDlg::Show(m_hWnd, sError, CNLS::GetString(_T("Error")), MB_OK | MB_ICONERROR);
	}
	return 0;
}

LRESULT CDefaultViewerDlg::OnClose(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(IDCANCEL);
	return 0;
}
