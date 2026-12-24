#pragma once

#include "resource.h"

// Shows which program opens the common image formats and how to change it. Windows only lets the user change it in its own settings.
class CDefaultViewerDlg : public CDialogImpl<CDefaultViewerDlg>
{
public:
	enum { IDD = IDD_DEFAULT_VIEWER };

	BEGIN_MSG_MAP(CDefaultViewerDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnCtlColor)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnCtlColor)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		COMMAND_ID_HANDLER(IDOK, OnOpenSettings)
		COMMAND_ID_HANDLER(IDCANCEL, OnClose)
	END_MSG_MAP()

private:
	enum { NUM_FORMATS = 8 };

	CFont m_font, m_boldFont;
	CBrush m_backBrush;
	CString m_programs[NUM_FORMATS];
	bool m_bIsSwiftPic[NUM_FORMATS];
	int m_nTextHeight;
	CRect m_introRect, m_listRect, m_stepsRect;

	void ReadPrograms();
	static CString GetSteps();

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnActivate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColor(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnOpenSettings(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
	LRESULT OnClose(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
};
