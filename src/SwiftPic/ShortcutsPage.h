#pragma once

#include <vector>

struct CSettingsStyle;

// Page of the settings window with a list of all shortcuts and the functions of the mouse
class CShortcutsPage : public CWindowImpl<CShortcutsPage>
{
public:
	DECLARE_WND_CLASS_EX(_T("SwiftPicShortcutsPage"), CS_HREDRAW | CS_VREDRAW, COLOR_WINDOW)

	CShortcutsPage(CSettingsStyle* pStyle);

	BEGIN_MSG_MAP(CShortcutsPage)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, OnCtlColorListBox)
	END_MSG_MAP()

private:
	enum { ID_LIST = 2001 };

	struct Row {
		int ItemIndex; // index of item, for a title the index of the first item in the group
		bool IsGroup;
	};

	CSettingsStyle* m_pStyle;
	CStatic m_lblTitle;
	CListBox m_list;
	std::vector<Row> m_rows; // rows of the list
	bool m_bInWheelMessage;

	void FillList();

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEraseBackground(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) { return 1; }
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorStatic(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorListBox(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
};
