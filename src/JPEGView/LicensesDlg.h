#pragma once

#include "resource.h"
#include "DialogStyle.h"

// Shows the licenses of the program and of the libraries in it, the text is a resource (res\Licenses.txt)
class CLicensesDlg : public CDialogImpl<CLicensesDlg>
{
public:
	enum { IDD = IDD_LICENSES };

	BEGIN_MSG_MAP(CLicensesDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnClose)
		COMMAND_ID_HANDLER(IDCANCEL, OnClose)
	END_MSG_MAP()

	CLicensesDlg() { ::LoadLibraryEx(_T("riched20.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); } // class of the text control

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnClose(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);

private:
	static CString ReadLicenses();

	CDialogStyle m_style;
	CFont m_textFont;
};
