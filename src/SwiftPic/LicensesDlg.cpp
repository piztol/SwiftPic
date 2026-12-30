#include "StdAfx.h"
#include "LicensesDlg.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"

CString CLicensesDlg::ReadLicenses() {
	CString sText;
	HMODULE hModule = ::GetModuleHandle(NULL);
	HRSRC hResource = ::FindResource(hModule, _T("LICENSES"), _T("LICENSETEXT"));
	HGLOBAL hData = (hResource == NULL) ? NULL : ::LoadResource(hModule, hResource);
	const char* pData = (hData == NULL) ? NULL : (const char*)::LockResource(hData);
	if (pData != NULL) {
		int nBytes = (int)::SizeofResource(hModule, hResource);
		int nLength = ::MultiByteToWideChar(CP_UTF8, 0, pData, nBytes, NULL, 0);
		::MultiByteToWideChar(CP_UTF8, 0, pData, nBytes, sText.GetBuffer(nLength), nLength);
		sText.ReleaseBuffer(nLength);
	}
	return sText;
}

LRESULT CLicensesDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	const UITheme::Palette& colors = UITheme::Colors();
	SetWindowText(CNLS::GetString(_T("Licenses")));
	SetIcon((HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), IMAGE_ICON,
		::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED), FALSE);
	SetDlgItemText(IDOK, CNLS::GetString(_T("Close")));
	m_style.Apply(m_hWnd, IDOK);

	// fixed width because of the tables and indented headings in the texts
	m_textFont.CreateFont(-HelpersGUI::ScaleToScreen(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, _T("Consolas"));
	CRichEditCtrl text(GetDlgItem(IDC_LICENSETEXT));
	::SetWindowTheme(text, UITheme::IsDark() ? L"DarkMode_Explorer" : L"Explorer", NULL);
	text.LimitText(-1);
	text.SetFont(m_textFont);
	text.SetBackgroundColor(colors.Panel);
	CHARFORMAT format{ 0 };
	format.cbSize = sizeof(format);
	format.dwMask = CFM_COLOR;
	format.crTextColor = colors.Text;
	text.SetDefaultCharFormat(format);
	text.SetWindowText(ReadLicenses());
	text.SetSel(0, 0);

	CenterWindow(GetParent());
	text.SetFocus();
	return FALSE;
}

LRESULT CLicensesDlg::OnClose(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(IDOK);
	return 0;
}
