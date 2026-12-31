// Settings window
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include "resource.h"
#include "SettingsItems.h"
#include "ShortcutsPage.h"
#include "FileTypesPage.h"
#include <vector>

class CMainDlg;
class CSettingsDlg;

// Fonts, brushes and sizes shared by the settings window and its page
struct CSettingsStyle {
	CFont Font, TitleFont, GroupFont, SmallFont;
	CBrush PageBrush, CardBrush, TagBrush, NavBrush;
	COLORREF Page, Card, CardBorder, Nav, NavSelected, Text, TextDim, Accent, TextOnAccent, Tag, TagText, Control;
	int TextHeight;
	HWND PrimaryButton; // drawn in the accent color, NULL if there is none

	CSettingsStyle() : TextHeight(0), PrimaryButton(NULL) {}

	void Create(HWND hWnd);
	// Reads the colors of the current theme
	void UpdateColors();
	// Draws the push buttons of a window in the colors of the theme, to be called for WM_NOTIFY
	LRESULT OnNotify(LPARAM lParam, COLORREF backColor, BOOL& bHandled);
};

// Switch, a check box with a different look
class CSettingsSwitch : public CWindowImpl<CSettingsSwitch, CButton> {
public:
	CSettingsSwitch() : m_pStyle(NULL) {}
	void SetStyle(CSettingsStyle* pStyle) { m_pStyle = pStyle; }

	BEGIN_MSG_MAP(CSettingsSwitch)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(BM_SETCHECK, OnStateChanged)
		MESSAGE_HANDLER(BM_SETSTATE, OnStateChanged)
		MESSAGE_HANDLER(WM_SETFOCUS, OnStateChanged)
		MESSAGE_HANDLER(WM_KILLFOCUS, OnStateChanged)
		MESSAGE_HANDLER(WM_ENABLE, OnStateChanged)
		MESSAGE_HANDLER(WM_UPDATEUISTATE, OnStateChanged)
	END_MSG_MAP()

private:
	CSettingsStyle* m_pStyle;

	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return 1; }
	LRESULT OnStateChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
};

// List of values. Does not change the value with the mouse wheel but scrolls the page.
class CSettingsCombo : public CWindowImpl<CSettingsCombo, CComboBox> {
public:
	static const UINT WM_UNCLOAK_LIST = WM_APP + 1;

	CSettingsCombo() : m_pStyle(NULL), m_bHot(false) {}
	void SetStyle(CSettingsStyle* pStyle) { m_pStyle = pStyle; }
	// Heights and rounded corners of the list, to be called after creating the window
	void InitLook();
	// To be called for CBN_DROPDOWN
	void SkipAnimation();
	// Paints an entry of the opened list
	void DrawItem(const DRAWITEMSTRUCT& draw);

	BEGIN_MSG_MAP(CSettingsCombo)
		MESSAGE_HANDLER(WM_UNCLOAK_LIST, OnUncloakList)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_PRINTCLIENT, OnPrintClient)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDown)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
		MESSAGE_HANDLER(WM_SETFOCUS, OnStateChanged)
		MESSAGE_HANDLER(WM_KILLFOCUS, OnStateChanged)
		MESSAGE_HANDLER(WM_ENABLE, OnStateChanged)
		MESSAGE_HANDLER(WM_KEYDOWN, OnStateChanged)
		MESSAGE_HANDLER(WM_SYSKEYDOWN, OnStateChanged)
		MESSAGE_HANDLER(WM_CHAR, OnStateChanged)
		MESSAGE_HANDLER(WM_COMMAND, OnStateChanged)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnStateChanged)
		MESSAGE_HANDLER(WM_CAPTURECHANGED, OnStateChanged)
		MESSAGE_HANDLER(WM_UPDATEUISTATE, OnStateChanged)
		MESSAGE_HANDLER(CB_SETCURSEL, OnStateChanged)
		MESSAGE_HANDLER(CB_SHOWDROPDOWN, OnStateChanged)
	END_MSG_MAP()

private:
	CSettingsStyle* m_pStyle;
	bool m_bHot;

	void Paint(HDC hDC);
	LRESULT OnUncloakList(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPrintClient(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return 1; }
	LRESULT OnLButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseLeave(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnStateChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
};

// Scrollable area showing the settings of one page
class CSettingsPage : public CWindowImpl<CSettingsPage> {
public:
	DECLARE_WND_CLASS_EX(_T("SwiftPicSettingsPage"), CS_DBLCLKS, COLOR_WINDOW)

	CSettingsPage(CSettingsDlg* pParent, CSettingsStyle* pStyle);
	~CSettingsPage();

	// Shows the settings of the given page
	void ShowItems(int nPage);
	// Updates the controls to the current value of the settings
	void UpdateValues();
	// Saves the number that is currently being edited
	void CommitEdit();
	// Shows the state of the search for a new version
	void UpdateCheckState();

	BEGIN_MSG_MAP(CSettingsPage)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_VSCROLL, OnVScroll)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
		MESSAGE_HANDLER(WM_TIMER, OnTimer)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnCtlColorButton)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnCtlColorField)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnCtlColorField)
		MESSAGE_HANDLER(WM_NOTIFY, OnNotify)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_COMMAND, OnCommand)
		MESSAGE_HANDLER(WM_UPDATE_VALUES, OnUpdateValues)
		MESSAGE_HANDLER(WM_CHOOSE_COLOR, OnChooseColor)
	END_MSG_MAP()

private:
	enum { WM_UPDATE_VALUES = WM_USER + 1, WM_CHOOSE_COLOR };

	struct Row {
		const SettingsItems::Item* pItem;
		int nIndex; // index of item
		CString sHelp; // translated, can be empty
		std::vector<CString> values; // values of the entries in the list
		CStatic lblText, lblHelp, lblTag;
		CSettingsSwitch btnSwitch;
		CSettingsCombo cbValues;
		CEdit edtNumber;
		CUpDownCtrl updNumber;
		CButton btnCommand;
		CButton btnReset;
		CRect rectCard; // relative to the start of the page
		CRect rectColor;
		COLORREF color;

		HWND GetMainControl();
	};

	CSettingsDlg* m_pParent;
	CSettingsStyle* m_pStyle;
	std::vector<Row*> m_rows;
	CStatic m_lblTitle;
	CStatic m_lblAbout; // below the title of the about page, not created on other pages
	CIcon m_icon; // left of the title of the about page
	CToolTipCtrl m_tooltip;
	int m_nHeight; // total height of page
	int m_nScrollPos;
	bool m_bUpdating;
	Row* m_pEditedRow; // row with a number not yet saved

	void Clear();
	void CreateRow(int nIndex);
	void FillValues(Row* pRow);
	void UpdateRow(Row* pRow);
	void UpdateResetButton(Row* pRow);
	// Gets the row whose color square is at the given position, NULL if there is none
	Row* FindColorSquare(CPoint pt);
	void Layout();
	void ScrollTo(int nPos);
	void MakeVisible(Row* pRow);
	int MeasureText(LPCTSTR sText, HFONT hFont, int nWidth, int* pTextWidth = NULL);

	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return 1; }
	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnVScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnLButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnSetCursor(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorButton(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorField(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnNotify(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return m_pStyle->OnNotify(lParam, m_pStyle->Card, bHandled); }
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnUpdateValues(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnChooseColor(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
};

// Settings window. All changes are saved and used by the main window immediately.
class CSettingsDlg : public CDialogImpl<CSettingsDlg>
{
public:
	enum { IDD = IDD_SETTINGS };

	CSettingsDlg(CMainDlg* pMainDlg, int nPage = -1); // -1 for the last used page
	~CSettingsDlg();

	BEGIN_MSG_MAP(CSettingsDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_GETMINMAXINFO, OnGetMinMaxInfo)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnCtlColorButton)
		MESSAGE_HANDLER(WM_NOTIFY, OnNotify)
		MESSAGE_HANDLER(WM_SETTINGCHANGE, OnSettingChange)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_UPDATE_THEME, OnUpdateTheme)
		MESSAGE_HANDLER(WM_VERSION_READ, OnVersionRead)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnCtlColorListBox)
		MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		COMMAND_HANDLER(IDC_SETTINGS_PAGES, LBN_SELCHANGE, OnPageChanged)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	END_MSG_MAP()

	// Called by the page
	CMainDlg* GetMainDlg() { return m_pMainDlg; }
	// Gets the value of the setting used by the application
	static CString GetValue(const SettingsItems::Item& item);
	static bool AreValuesEqual(const SettingsItems::Item& item, LPCTSTR sValue1, LPCTSTR sValue2);
	// Changes the stored setting and the running application. NULL to restore the default.
	void SetValue(const SettingsItems::Item& item, LPCTSTR sValue);
	void ExecuteCommand(int nCommand);
	// Stores the settings beside the program or in the registry
	void SetPortable(bool bPortable);
	// Texts for the search for a new version
	void GetUpdateTexts(CString& sHelp, CString& sButton);

private:
	enum { WM_UPDATE_THEME = WM_USER + 10, WM_VERSION_READ = WM_APP + 40 };
	enum EUpdateState { Update_NotChecked, Update_Checking, Update_Checked, Update_Failed };

	CMainDlg* m_pMainDlg;
	CSettingsStyle m_style;
	CSettingsPage m_page;
	CShortcutsPage m_shortcutsPage; // shown instead of m_page
	CFileTypesPage m_fileTypesPage; // shown instead of m_page
	CListBox m_lbPages;
	CStatic m_lblInfo;
	CStatic m_lblVersion; // below the list of the pages
	CButton m_btnClose;
	std::vector<CString> m_values; // values of all settings, used to find the changed ones
	bool m_bInitialized;
	bool m_bInWheelMessage;
	EUpdateState m_eUpdateState;
	int m_nLatestVersion; // see UpdateCheck
	int m_nPage; // shown page


	void Layout();
	// Gets the window of the page that is currently shown
	HWND VisiblePage();
	// Shows the selected page
	void ShowPage();
	void ReadValues(std::vector<CString>& values);
	void ShowSaveError();
	// Uses the colors of the theme if it has changed
	void UpdateTheme();
	// Reads the stored settings and applies the changed ones
	void ApplyChanges();
	void ResetAll();

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnGetMinMaxInfo(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorButton(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnNotify(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return m_style.OnNotify(lParam, m_style.Page, bHandled); }
	LRESULT OnSettingChange(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnActivate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnVersionRead(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnUpdateTheme(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorListBox(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPageChanged(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
	LRESULT OnOK(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);
};
