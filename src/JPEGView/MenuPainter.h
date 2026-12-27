#pragma once

#include "UITheme.h"

// Draws popup menus in the colors of the modern style, with icons in front of the commands.
// The menu keeps all its texts, so that screen readers can still read it. Must live until the menu is closed.
class CMenuPainter {
public:
	static const int ICON_SIZE = 18; // for a screen with 96 DPI

	// Prepares the menu and all its submenus. Does nothing if menus are drawn by Windows, see IsUsed().
	CMenuPainter(HMENU hMenu);
	~CMenuPainter();

	// Menus are drawn by Windows in the classic style and in the high contrast mode of Windows
	static bool IsUsed();

	// Must be called for the messages with the same name. Return false if the message is not for a menu of this class.
	bool OnMeasureItem(HWND hWnd, MEASUREITEMSTRUCT* pMeasureItem);
	bool OnDrawItem(DRAWITEMSTRUCT* pDrawItem);
	// Selects the item with the given access key, returns the result for the WM_MENUCHAR message
	LRESULT OnMenuChar(HMENU hMenu, TCHAR key);

	// Sets the icon for a submenu, commands get their icon automatically. Must be called before creating the painter.
	static void SetSubMenuIcon(HMENU hMenu, int nPos, UITheme::EIcon icon);

private:
	struct Item {
		CString Text;     // with the '&' of the access key
		CString Shortcut;
		UITheme::EIcon Icon;
		HBITMAP Bitmap;   // used instead of the icon if not NULL, belongs to the creator of the menu
		TCHAR AccessKey;  // lower case, 0 if none
		bool IsSeparator;
		bool IsSubMenu;
		bool IsRadio;
	};

	HMENU m_hMenu;
	HBRUSH m_hBackground;
	HFONT m_hFont;
	int m_nTextHeight;
	std::vector<std::unique_ptr<Item>> m_items;

	void Prepare(HMENU hMenu);
	const Item* FindItem(ULONG_PTR nItemData) const;

	CMenuPainter(const CMenuPainter&) = delete;
	CMenuPainter& operator=(const CMenuPainter&) = delete;
};
