#pragma once

#include <memory>
#include <vector>

struct CSettingsStyle;

// Page of the settings window with all supported file types, the program that opens them in Windows and a button to use SwiftPic.
// The page always shows what Windows really does.
class CFileTypesPage : public CWindowImpl<CFileTypesPage>
{
public:
	DECLARE_WND_CLASS_EX(_T("SwiftPicFileTypesPage"), 0, COLOR_WINDOW)

	CFileTypesPage(CSettingsStyle* pStyle);
	~CFileTypesPage();

	// Reads the programs again, the user may have changed them in the Windows settings
	void Refresh();

	BEGIN_MSG_MAP(CFileTypesPage)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_SHOWWINDOW, OnShowWindow)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_VSCROLL, OnVScroll)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_NOTIFY, OnNotify)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_COMMAND, OnCommand)
	END_MSG_MAP()

private:
	enum { ID_OPEN_SETTINGS = 2001, ID_RAW = 2002, ID_FIRST_TYPE = 2100 };

	struct Type {
		CString Extension; // with point
		CString Program;
		bool IsSwiftPic;
		int Group;
		CRect Rect; // relative to the start of the page, empty if hidden
		std::unique_ptr<CButton> Button; // hidden if SwiftPic is already used
	};

	CSettingsStyle* m_pStyle;
	std::vector<Type> m_types;
	std::vector<CRect> m_cards; // for each group
	CStatic m_lblTitle;
	CButton m_btnSettings, m_btnRaw;
	bool m_bRawOpen;
	CString m_sHint; // what to do in the Windows settings, empty if they were not opened for a file type
	CRect m_summaryRect, m_noteRect;
	int m_nSetWidth; // width of the buttons of the types
	int m_nHeight; // total height of page
	int m_nScrollPos;

	void Layout();
	void ScrollTo(int nPos);
	void MakeVisible(const CRect& rect);
	CString GetSummary(bool bRawOnly);
	void SetType(Type& type);
	bool Register();
	void OpenWindowsSettings();

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnShowWindow(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return 1; }
	LRESULT OnVScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnNotify(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
};
