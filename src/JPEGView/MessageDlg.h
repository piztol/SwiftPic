#pragma once

#include "resource.h"
#include "DialogStyle.h"
#include <vector>

// Messages and questions in the look of the rest of the program
class CMessageDlg : public CDialogImpl<CMessageDlg>
{
public:
	enum { IDD = IDD_MESSAGE };

	struct Button {
		int nID;
		CString sText;
	};

	// Same parameters and return value as ::MessageBox(). Escape answers a question without 'Cancel' with 'No'.
	static int Show(HWND hWnd, LPCTSTR sText, LPCTSTR sTitle, UINT nFlags);

	// The heading is shown larger than the text. Returns nCancelId if the window is closed.
	static int ShowButtons(HWND hWnd, LPCTSTR sHeading, LPCTSTR sText, LPCTSTR sTitle, UINT nIcon, const std::vector<Button>& buttons, int nDefaultId, int nCancelId);

	BEGIN_MSG_MAP(CMessageDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_COMMAND, OnCommand)
	END_MSG_MAP()

private:
	CMessageDlg() : m_nIcon(0), m_nDefaultId(0), m_nCancelId(0) {}

	CString m_sHeading, m_sText, m_sTitle;
	UINT m_nIcon;
	std::vector<Button> m_buttons;
	int m_nDefaultId, m_nCancelId;
	CDialogStyle m_style;
	CFont m_headingFont;
	CRect m_iconRect, m_headingRect, m_textRect;

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnCommand(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/);
};