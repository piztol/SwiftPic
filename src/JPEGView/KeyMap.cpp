#include "StdAfx.h"
#include "KeyMap.h"
#include "resource.h"

namespace {

enum EModifier { Mod_None = 0, Mod_Shift = 1, Mod_Ctrl = 2, Mod_Alt = 4 };

struct Shortcut {
	int Key;
	int Modifiers;
	int Command;
	LPCTSTR KeyName; // NULL for keys that are not shown to the user
};

// The first key of a command is shown in menus and tooltips.
// The keys 1 to 9 (slideshow) and F1 (list of the shortcuts) are handled by the main window.
const Shortcut SHORTCUTS[] = {
	{ VK_RIGHT, Mod_None, IDM_NEXT, _T("Right") },
	{ VK_PAGE_DOWN, Mod_None, IDM_NEXT, _T("PgDn") },
	{ VK_LEFT, Mod_None, IDM_PREV, _T("Left") },
	{ VK_PAGE_UP, Mod_None, IDM_PREV, _T("PgUp") },
	{ VK_HOME, Mod_None, IDM_FIRST, _T("Home") },
	{ VK_END, Mod_None, IDM_LAST, _T("End") },
	{ VK_PLUS, Mod_None, IDM_ZOOM_INC, _T("+") }, // numeric keypad
	{ VK_OEM_PLUS, Mod_None, IDM_ZOOM_INC, NULL },
	{ VK_OEM_PLUS, Mod_Shift, IDM_ZOOM_INC, NULL },
	{ VK_MINUS, Mod_None, IDM_ZOOM_DEC, _T("-") }, // numeric keypad
	{ VK_OEM_MINUS, Mod_None, IDM_ZOOM_DEC, NULL },
	{ VK_SPACE, Mod_None, IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS, _T("Space") },
	{ VK_RETURN, Mod_None, IDM_FIT_TO_SCREEN, _T("Enter") },
	{ VK_F11, Mod_None, IDM_FULL_SCREEN_MODE, _T("F11") },
	{ 'O', Mod_Ctrl, IDM_OPEN, _T("O") },
	{ 'S', Mod_Ctrl, IDM_OVERWRITE, _T("S") },
	{ 'S', Mod_Ctrl | Mod_Alt, IDM_SAVE, _T("S") },
	{ 'C', Mod_Ctrl, IDM_COPY, _T("C") },
	{ 'V', Mod_Ctrl, IDM_PASTE, _T("V") },
	{ 'Z', Mod_Ctrl, IDM_UNDO, _T("Z") },
	{ 'Y', Mod_Ctrl, IDM_REDO, _T("Y") },
	{ 'Z', Mod_Ctrl | Mod_Shift, IDM_REDO, NULL },
	{ 'P', Mod_Ctrl, IDM_PRINT, _T("P") },
	{ VK_F5, Mod_None, IDM_RELOAD, _T("F5") },
	{ 'R', Mod_Ctrl, IDM_RELOAD, NULL },
	{ VK_DELETE, Mod_None, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM, _T("Del") },
	{ VK_DELETE, Mod_Shift, IDM_DELETE_PERMANENTLY, _T("Del") },
	{ 'A', Mod_None, IDM_ADJUST_PANEL, _T("A") },
	{ 'X', Mod_None, IDM_CROP_MODE, _T("X") },
	{ 'A', Mod_Ctrl | Mod_Shift, IDM_ANNOTATE, _T("A") },
	{ 'I', Mod_None, IDM_SHOW_FILEINFO, _T("I") },
	{ VK_F2, Mod_None, IDM_RENAME, _T("F2") },
	{ 'E', Mod_None, IDM_OPEN_WITH, _T("E") },
	{ 'P', Mod_None, IDM_TOGGLE_ANIMATION, _T("P") },
	{ 'R', Mod_None, IDM_ROTATE_90, _T("R") },
	{ 'T', Mod_None, IDM_ROTATE_270, _T("T") },
	{ VK_OEM_COMMA, Mod_Ctrl, IDM_SETTINGS, _T(",") },
	{ VK_ESCAPE, Mod_None, IDM_DEFAULT_ESC, _T("Esc") },
};

}

int CKeyMap::GetCommandIdForKey(int nVirtualKeyCode, bool bAlt, bool bCtrl, bool bShift) const {
	int nModifiers = (bAlt ? Mod_Alt : 0) | (bCtrl ? Mod_Ctrl : 0) | (bShift ? Mod_Shift : 0);
	for (const Shortcut& shortcut : SHORTCUTS) {
		if (shortcut.Key == nVirtualKeyCode && shortcut.Modifiers == nModifiers) return shortcut.Command;
	}
	return -1;
}

void CKeyMap::GetKeysForCommand(int nCommandId, std::vector<CString>& keys) const {
	for (const Shortcut& shortcut : SHORTCUTS) {
		if (shortcut.Command == nCommandId && shortcut.KeyName != NULL) {
			CString sName;
			if (shortcut.Modifiers & Mod_Ctrl) sName += _T("Ctrl+");
			if (shortcut.Modifiers & Mod_Alt) sName += _T("Alt+");
			if (shortcut.Modifiers & Mod_Shift) sName += _T("Shift+");
			keys.push_back(sName + shortcut.KeyName);
		}
	}
}

CString CKeyMap::GetKeyStringForCommand(int nCommandId) const {
	std::vector<CString> keys;
	GetKeysForCommand(nCommandId, keys);
	return keys.empty() ? CString() : keys[0];
}
