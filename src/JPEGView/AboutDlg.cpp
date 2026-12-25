#include "StdAfx.h"
#include "AboutDlg.h"
#include "LicensesDlg.h"
#include "NLS.h"
#include "SettingsProvider.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "UITheme.h"

//////////////////////////////////////////////////////////////////////////////////////////////
// Helpers
//////////////////////////////////////////////////////////////////////////////////////////////

static LPCTSTR GetSIMDModeString() {
	Helpers::CPUType cpuType = CSettingsProvider::This().AlgorithmImplementation();
	if (cpuType == Helpers::CPU_MMX) {
		return _T("64-bit MMX");
	} else if (cpuType == Helpers::CPU_SSE) {
		return _T("128-bit SSE2");
	} else if (cpuType == Helpers::CPU_AVX2) {
		return _T("256-bit AVX2");
	}
	else {
		return _T("Generic CPU");
	}
}

//////////////////////////////////////////////////////////////////////////////////////////////
// CAboutDlg
//////////////////////////////////////////////////////////////////////////////////////////////

CAboutDlg::CAboutDlg(void) {
}

CAboutDlg::~CAboutDlg(void) {
}

LRESULT CAboutDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CenterWindow(GetParent());

	HICON hIconSmall = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), 
		IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED);
	SetIcon(hIconSmall, FALSE);

#ifdef _DEBUG
	// the debug version does not require localized title strings
#ifdef _WIN64
	LPCTSTR sTitle = _T("About SwiftPic (Debug version, 64-bit)...");
#else
	LPCTSTR sTitle = _T("About SwiftPic (Debug version, 32-bit)...");
#endif
#else
#ifdef _WIN64
	LPCTSTR sTitle = CNLS::GetString(_T("About SwiftPic (64-bit version)..."));
#else
	LPCTSTR sTitle = CNLS::GetString(_T("About SwiftPic (32-bit version)..."));
#endif
#endif
	this->SetWindowText(sTitle);

	m_lblVersion.Attach(GetDlgItem(IDC_JPEGVIEW));
	m_lblSIMD.Attach(GetDlgItem(IDC_SIMDMODE));
	m_lblNumCores.Attach(GetDlgItem(IDC_NUMCORES));
	m_richEdit.Attach(GetDlgItem(IDC_LICENSE));
	m_btnClose.Attach(GetDlgItem(IDC_CLOSE));
	m_btnLicenses.Attach(GetDlgItem(IDC_LICENSES));
	m_lblIcon.Attach(GetDlgItem(IDC_ICONJPEGVIEW));

	m_lblVersion.SetWindowText(_T("SwiftPic ") _T(SWIFTPIC_VERSION));

	m_lblSIMD.SetWindowText(CString(CNLS::GetString(_T("SIMD mode used"))) + _T(": ") + GetSIMDModeString());
	TCHAR sNumCores[16];
	_sntprintf_s(sNumCores, 16, 16, _T("%d"), CSettingsProvider::This().NumberOfCoresToUse());
	m_lblNumCores.SetWindowText(CString(CNLS::GetString(_T("Number of CPU cores used"))) + _T(": ") + sNumCores);
	m_btnClose.SetWindowText(CNLS::GetString(_T("Close")));
	m_btnLicenses.SetWindowText(CNLS::GetString(_T("Licenses")));

	m_richEdit.SetBackgroundColor(::GetSysColor(COLOR_3DFACE));
	// keep the font of the dialog for Chinese and Japanese texts instead of an old bitmap font
	m_richEdit.SendMessage(EM_SETLANGOPTIONS, 0, m_richEdit.SendMessage(EM_GETLANGOPTIONS) & ~(IMF_AUTOFONT | IMF_DUALFONT));
	m_richEdit.SetAutoURLDetect(TRUE);
	m_richEdit.SetWindowText(CString(CNLS::GetString(_T("Licensed under the GNU general public license (GPL)"))) + 
		_T("\n") + 
		CNLS::GetString(_T("Website and new versions")) + _T(":\nhttps://github.com/piztol/SwiftPic\n") +
		CNLS::GetString(_T("Based on JPEGView")) + 
		_T(":\nhttps://github.com/sylikc/jpegview/\n"));
	m_richEdit.SetEventMask(ENM_LINK);

	HICON hIconLarge = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME),
		IMAGE_ICON, 64, 64, LR_DEFAULTCOLOR | LR_SHARED);
	m_lblIcon.SetIcon(hIconLarge);

	ApplyModernStyle();

	return TRUE;
}

void CAboutDlg::ApplyModernStyle() {
	const UITheme::Palette& colors = UITheme::Colors();
	m_backBrush.CreateSolidBrush(colors.Panel);
	UITheme::ApplyToTitleBar(m_hWnd);

	NONCLIENTMETRICS metrics{ 0 };
	LOGFONT logFont{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		logFont = metrics.lfMessageFont;
	} else {
		::GetObject((HFONT)::GetStockObject(DEFAULT_GUI_FONT), sizeof(logFont), &logFont);
	}
	m_font.CreateFontIndirect(&logFont);
	LOGFONT titleFont = logFont;
	titleFont.lfHeight = logFont.lfHeight * 2;
	titleFont.lfWeight = FW_SEMIBOLD;
	m_titleFont.CreateFontIndirect(&titleFont);

	// title without the trailing dots of the menu item
	CString sTitle;
	GetWindowText(sTitle.GetBuffer(256), 256);
	sTitle.ReleaseBuffer();
	sTitle.TrimRight(_T('.'));
	SetWindowText(sTitle);

	const int nWidth = HelpersGUI::ScaleToScreen(380), nMargin = HelpersGUI::ScaleToScreen(24);
	const int nGap = HelpersGUI::ScaleToScreen(12), nIcon = HelpersGUI::ScaleToScreen(64);
	const int nLine = abs(logFont.lfHeight) * 3 / 2;
	const int nInner = nWidth - 2 * nMargin;
	int nY = nMargin;

	HICON hIcon = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), IMAGE_ICON, nIcon, nIcon, LR_DEFAULTCOLOR);
	m_lblIcon.SetIcon(hIcon);
	m_lblIcon.SetWindowPos(NULL, (nWidth - nIcon) / 2, nY, nIcon, nIcon, SWP_NOZORDER);
	nY += nIcon + nGap;

	const int ids[] = { IDC_JPEGVIEW, IDC_COPYRIGHT, IDC_SIMDMODE, IDC_NUMCORES };
	const int heights[] = { abs(titleFont.lfHeight) * 3 / 2, 3 * nLine, nLine, nLine };
	const int gaps[] = { nGap / 2, nGap, 0, nGap };
	for (int i = 0; i < 4; i++) {
		CWindow label(GetDlgItem(ids[i]));
		label.ModifyStyle(SS_TYPEMASK, SS_CENTER);
		label.SetFont((ids[i] == IDC_JPEGVIEW) ? m_titleFont : m_font);
		label.SetWindowPos(NULL, nMargin, nY, nInner, heights[i], SWP_NOZORDER);
		nY += heights[i] + gaps[i];
	}

	m_richEdit.SetFont(m_font);
	m_richEdit.SetBackgroundColor(colors.Panel);
	CHARFORMAT format{ 0 };
	format.cbSize = sizeof(format);
	format.dwMask = CFM_COLOR;
	format.crTextColor = colors.Text;
	m_richEdit.SetDefaultCharFormat(format);
	// setting the text again applies the color and keeps the links marked as links
	CString sLicense;
	int nLength = m_richEdit.GetWindowTextLength();
	m_richEdit.GetWindowText(sLicense.GetBuffer(nLength + 1), nLength + 1);
	sLicense.ReleaseBuffer();
	m_richEdit.SetWindowText(sLicense);
	PARAFORMAT paragraph{ 0 };
	paragraph.cbSize = sizeof(paragraph);
	paragraph.dwMask = PFM_ALIGNMENT;
	paragraph.wAlignment = PFA_CENTER;
	m_richEdit.SetSel(0, -1); // all paragraphs
	m_richEdit.SetParaFormat(paragraph);
	m_richEdit.SetSel(0, 0);
	m_richEdit.HideSelection(TRUE);
	const int nLinkLines = 7; // the license sentence may need two lines
	m_richEdit.SetWindowPos(NULL, nMargin, nY, nInner, nLinkLines * nLine, SWP_NOZORDER);
	nY += nLinkLines * nLine + nGap;

	const int nButtonWidth = HelpersGUI::ScaleToScreen(120), nButtonHeight = HelpersGUI::ScaleToScreen(32);
	const int nButtonsLeft = (nWidth - 2 * nButtonWidth - nGap) / 2;
	CButton* buttons[] = { &m_btnLicenses, &m_btnClose };
	for (int i = 0; i < 2; i++) {
		buttons[i]->ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
		buttons[i]->SetFont(m_font);
		buttons[i]->SetWindowPos(NULL, nButtonsLeft + i * (nButtonWidth + nGap), nY, nButtonWidth, nButtonHeight, SWP_NOZORDER);
	}
	nY += nButtonHeight + nMargin;

	CRect rect(0, 0, nWidth, nY);
	::AdjustWindowRectEx(&rect, GetStyle(), FALSE, GetExStyle());
	SetWindowPos(NULL, 0, 0, rect.Width(), rect.Height(), SWP_NOMOVE | SWP_NOZORDER);
	CenterWindow(GetParent());
}

LRESULT CAboutDlg::OnCtlColor(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	if (m_backBrush.IsNull()) {
		bHandled = FALSE;
		return 0;
	}
	HDC hDC = (HDC)wParam;
	int nID = ::GetDlgCtrlID((HWND)lParam);
	::SetTextColor(hDC, (nID == IDC_JPEGVIEW) ? UITheme::Colors().Text : UITheme::Colors().TextDim);
	::SetBkColor(hDC, UITheme::Colors().Panel);
	return (LRESULT)(HBRUSH)m_backBrush;
}

LRESULT CAboutDlg::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlID != IDC_CLOSE && pDraw->CtlID != IDC_LICENSES) {
		bHandled = FALSE;
		return 0;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	CRect rect(pDraw->rcItem);
	::FillRect(pDraw->hDC, &rect, m_backBrush);
	bool bPressed = (pDraw->itemState & ODS_SELECTED) != 0;
	bool bPrimary = pDraw->CtlID == IDC_CLOSE;
	UITheme::FillRoundRect(pDraw->hDC, rect, (float)HelpersGUI::ScaleToScreen(6), bPrimary ? colors.Accent : bPressed ? colors.Pressed : colors.Field,
		bPressed ? colors.Text : bPrimary ? colors.Accent : colors.Control);
	CString sText;
	CWindow(pDraw->hwndItem).GetWindowText(sText.GetBuffer(64), 64);
	sText.ReleaseBuffer();
	::SetBkMode(pDraw->hDC, TRANSPARENT);
	::SetTextColor(pDraw->hDC, bPrimary ? colors.TextOnAccent : colors.Text);
	::DrawText(pDraw->hDC, sText, sText.GetLength(), &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	return TRUE;
}

LRESULT CAboutDlg::OnLicenses(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	CLicensesDlg dlgLicenses;
	dlgLicenses.DoModal(m_hWnd);
	return 0;
}

LRESULT CAboutDlg::OnCloseDialog(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(IDCANCEL);
	return 0;
}

LRESULT CAboutDlg::OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	EndDialog(IDCANCEL);
	return 0;
}

LRESULT CAboutDlg::OnLinkClicked(WPARAM wParam, LPNMHDR lpnmhdr, BOOL& bHandled) {
	ENLINK* pLink = (ENLINK*) lpnmhdr;
	if (pLink->msg == WM_LBUTTONUP) {
		int nLen = pLink->chrg.cpMax - pLink->chrg.cpMin;
		TCHAR* pTextLink = new TCHAR[nLen + 1];
		m_richEdit.GetTextRange(pLink->chrg.cpMin, pLink->chrg.cpMax, pTextLink);
		::ShellExecute(m_hWnd, _T("open"), pTextLink, NULL, NULL, SW_SHOW);
		delete[] pTextLink;
	}
	return 0;
}