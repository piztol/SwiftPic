#pragma once

#include "UITheme.h"

class CKeyMap;

// Creates the short context menu and the menus of the toolbar.
// The menus are assembled from the items of the full context menu (resource POPUPMENU). In this way the check marks, disabled items,
// shortcuts and translations have to be determined only once and it is ensured that no command gets lost.
class CContextMenus {
public:
	// hFullMenu: popup menu as created by loading the resource POPUPMENU, the submenus are found by one of their commands.
	// Must be called before any items are removed from the menu.
	CContextMenus(HMENU hFullMenu, CKeyMap* pKeyMap);
	~CContextMenus();

	// Finds the submenu that directly contains the given command
	static HMENU FindSubMenu(HMENU hMenu, UINT nCommand);

	// Submenus of the full menu. Set to NULL when the submenu has been removed from the full menu and destroyed.
	HMENU DisplayOrder;
	HMENU TransitionEffect;
	HMENU AutoZoomMode;

	// Only one of the methods below can be called for one instance of this class. The returned menu is owned by this class.

	// Context menu of the image, also shown by the last button of the toolbar
	// hOpenWith: submenu with other programs, gets part of the returned menu
	HMENU CreateMainMenu(HMENU hOpenWith, bool bOpenWithEnabled);
	HMENU CreateZoomMenu();
	// Sort order and start of the slideshow, shown at the image counter of the toolbar
	HMENU CreateBrowseMenu(bool bShowEffects);

private:
	HMENU m_hFullMenu;
	HMENU m_hNewMenu;
	CKeyMap* m_pKeyMap;

	void FillZoomMenu(HMENU hMenu);
	// Does not contain any command that edits the image
	void FillMainMenu(HMENU hMenu, int nDeleteCommand, HMENU hOpenWith, bool bOpenWithEnabled);
	void AddDeleteItem(HMENU hMenu, int nDeleteCommand);

	// Copies the menu item with the given command to the end of a menu. Optionally replaces the text, must be the English text.
	void CopyItem(HMENU hTarget, UINT nCommand, LPCTSTR sText = NULL);
	// Adds a new item that is not part of the full menu
	void AddItem(HMENU hTarget, UINT nCommand, LPCTSTR sText, bool bEnabled, bool bChecked = false);
	// Moves a submenu to the end of the given menu. Does nothing if the submenu is NULL or has already been moved.
	void MoveSubMenu(HMENU hTarget, HMENU& hSubMenu, LPCTSTR sText = NULL, UITheme::EIcon icon = UITheme::Icon_None);
	void AddSeparator(HMENU hTarget);
	bool IsEnabled(UINT nCommand);
	CString ShortcutText(LPCTSTR sText, UINT nCommand);
};
