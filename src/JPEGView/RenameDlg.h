#pragma once

#include "resource.h"
#include "DialogStyle.h"

// Dialog to enter a new name for a file
class CRenameDlg : public CDialogImpl<CRenameDlg>
{
public:
	enum { IDD = IDD_RENAME };

	BEGIN_MSG_MAP(CRenameDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	END_MSG_MAP()

	// The file title is the name of the file without the path
	CRenameDlg(LPCTSTR sFileTitle) : m_sFileTitle(sFileTitle) {}

	const CString& GetNewFileTitle() { return m_sFileTitle; }

private:
	CString m_sFileTitle;
	CDialogStyle m_style;

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnOK(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnCancel(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
};
