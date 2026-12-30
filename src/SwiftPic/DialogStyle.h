#pragma once

#include <vector>

// Gives a dialog created from a resource template the look of the rest of the program:
// theme colors, font and scaling of the current screen, rounded edit fields and buttons.
// Combo boxes need the styles CBS_OWNERDRAWFIXED and CBS_HASSTRINGS in the template.
class CDialogStyle
{
public:
	CDialogStyle() : m_hDlg(NULL), m_nPrimaryId(0) {}
	~CDialogStyle();

	// Call at the end of WM_INITDIALOG. The button with the given ID is filled with the accent color.
	void Apply(HWND hDlg, int nPrimaryId);

	HFONT GetFont() const { return m_font; }

	// Client rectangle of a control in the coordinates of the dialog
	static CRect GetControlRect(HWND hDlg, int nControlId);

private:
	struct Field {
		HWND hEdit;
		CRect frame;
	};

	HWND m_hDlg;
	int m_nPrimaryId;
	CFont m_font;
	CBrush m_backBrush;
	CBrush m_fieldBrush;
	std::vector<Field> m_fields;
	std::vector<HWND> m_listViews;

	void ScaleToFont();
	void StyleControl(HWND hControl);
	void DrawButton(const DRAWITEMSTRUCT& draw);
	void DrawComboItem(const DRAWITEMSTRUCT& draw);
	void DrawOption(const NMCUSTOMDRAW& draw);
	bool HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

	static LRESULT CALLBACK DialogProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uId, DWORD_PTR dwData);
	static LRESULT CALLBACK ListViewProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uId, DWORD_PTR dwData);

	CDialogStyle(const CDialogStyle&) = delete;
	CDialogStyle& operator=(const CDialogStyle&) = delete;
};