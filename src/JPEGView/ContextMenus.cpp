#include "StdAfx.h"
#include "ContextMenus.h"
#include "MenuPainter.h"
#include "resource.h"
#include "KeyMap.h"
#include "NLS.h"
#include "NavigationPanelCtl.h"
#include "SettingsProvider.h"

/////////////////////////////////////////////////////////////////////////////////////////////
// Public
/////////////////////////////////////////////////////////////////////////////////////////////

CContextMenus::CContextMenus(HMENU hFullMenu, CKeyMap* pKeyMap) {
	m_hFullMenu = hFullMenu;
	m_hNewMenu = NULL;
	m_pKeyMap = pKeyMap;
	DisplayOrder = FindSubMenu(hFullMenu, IDM_SORT_NAME);
	TransitionEffect = FindSubMenu(hFullMenu, IDM_EFFECT_NONE);
	AutoZoomMode = FindSubMenu(hFullMenu, IDM_AUTO_ZOOM_FIT);
}

HMENU CContextMenus::FindSubMenu(HMENU hMenu, UINT nCommand) {
	int nCount = ::GetMenuItemCount(hMenu);
	for (int i = 0; i < nCount; i++) {
		HMENU hSubMenu = ::GetSubMenu(hMenu, i);
		if (hSubMenu == NULL) continue;
		int nSubCount = ::GetMenuItemCount(hSubMenu);
		for (int j = 0; j < nSubCount; j++) {
			if (::GetMenuItemID(hSubMenu, j) == nCommand) return hSubMenu;
		}
		HMENU hFound = FindSubMenu(hSubMenu, nCommand);
		if (hFound != NULL) return hFound;
	}
	return NULL;
}

CContextMenus::~CContextMenus() {
	if (m_hNewMenu != NULL) {
		::DestroyMenu(m_hNewMenu); // also destroys the submenus moved to this menu
	}
}

HMENU CContextMenus::CreateMainMenu(HMENU hOpenWith, bool bOpenWithEnabled) {
	m_hNewMenu = ::CreatePopupMenu();
	int nDeleteCommand = CSettingsProvider::This().AllowFileDeletion() ? CNavigationPanelCtl::GetDeleteCommandId() : 0;
	FillMainMenu(m_hNewMenu, nDeleteCommand, hOpenWith, bOpenWithEnabled);
	return m_hNewMenu;
}

HMENU CContextMenus::CreateZoomMenu() {
	m_hNewMenu = ::CreatePopupMenu();
	FillZoomMenu(m_hNewMenu);
	return m_hNewMenu;
}

HMENU CContextMenus::CreateBrowseMenu(bool bShowEffects) {
	m_hNewMenu = ::CreatePopupMenu();
	MoveSubMenu(m_hNewMenu, DisplayOrder);
	if (bShowEffects) MoveSubMenu(m_hNewMenu, TransitionEffect);
	CopyItem(m_hNewMenu, IDM_SLIDESHOW_START); // the seconds per image are set while it is running
	return m_hNewMenu;
}
/////////////////////////////////////////////////////////////////////////////////////////////
// Private
/////////////////////////////////////////////////////////////////////////////////////////////

void CContextMenus::FillZoomMenu(HMENU hMenu) {
	CopyItem(hMenu, IDM_FIT_TO_SCREEN);
	AddSeparator(hMenu);
	CopyItem(hMenu, IDM_ZOOM_400);
	CopyItem(hMenu, IDM_ZOOM_200);
	CopyItem(hMenu, IDM_ZOOM_100);
	CopyItem(hMenu, IDM_ZOOM_50);
	CopyItem(hMenu, IDM_ZOOM_25);
	AddSeparator(hMenu);
	MoveSubMenu(hMenu, AutoZoomMode, _T("Zoom of new images"));
}

void CContextMenus::AddDeleteItem(HMENU hMenu, int nDeleteCommand) {
	if (nDeleteCommand != 0) {
		// The delete commands only differ in the confirmation, use the shortcut of another delete command if there is none
		CString sText(CNLS::GetString(_T("Delete")));
		const int DELETE_COMMANDS[] = { nDeleteCommand, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM_PERMANENT_DELETE, IDM_MOVE_TO_RECYCLE_BIN };
		for (int nCommand : DELETE_COMMANDS) {
			CString sTextAndShortcut = ShortcutText(sText, nCommand);
			if (sTextAndShortcut != sText) {
				sText = sTextAndShortcut;
				break;
			}
		}
		::AppendMenu(hMenu, MF_STRING | (IsEnabled(IDM_COPY) && IsEnabled(IDM_EXPLORE) ? 0 : MF_GRAYED), nDeleteCommand, sText);
	}
}

void CContextMenus::FillMainMenu(HMENU hMenu, int nDeleteCommand, HMENU hOpenWith, bool bOpenWithEnabled) {
	bool bHasImage = IsEnabled(IDM_COPY);
	bool bHasFile = bHasImage && IsEnabled(IDM_EXPLORE); // not for the clipboard image
	if (IsEnabled(IDM_STOP_MOVIE)) {
		CopyItem(hMenu, IDM_STOP_MOVIE);
		AddSeparator(hMenu);
	}
	CopyItem(hMenu, IDM_OPEN);
	CopyItem(hMenu, IDM_RELOAD);
	::AppendMenu(hMenu, MF_POPUP | MF_STRING | (bOpenWithEnabled ? 0 : MF_GRAYED), (UINT_PTR)hOpenWith, CNLS::GetString(_T("Open with")));
	CMenuPainter::SetSubMenuIcon(hMenu, ::GetMenuItemCount(hMenu) - 1, UITheme::Icon_OpenExternal);
	CopyItem(hMenu, IDM_EXPLORE, _T("Show in folder"));
	CopyItem(hMenu, IDM_PASTE);
	AddSeparator(hMenu);
	CopyItem(hMenu, IDM_COPY, _T("Copy image"));
	AddItem(hMenu, IDM_RENAME, _T("Rename..."), bHasFile);
	AddDeleteItem(hMenu, nDeleteCommand);
	CopyItem(hMenu, IDM_SAVE, _T("Save as..."));
	CopyItem(hMenu, IDM_PRINT);
	AddSeparator(hMenu);

	CopyItem(hMenu, IDM_ALWAYS_ON_TOP);
	CopyItem(hMenu, IDM_SETTINGS);
	CopyItem(hMenu, IDM_ABOUT);
	AddSeparator(hMenu);
	CopyItem(hMenu, IDM_EXIT);
}

CString CContextMenus::ShortcutText(LPCTSTR sText, UINT nCommand) {
	CString sShortcut = (m_pKeyMap == NULL) ? CString() : m_pKeyMap->GetKeyStringForCommand(nCommand);
	return sShortcut.IsEmpty() ? CString(sText) : CString(sText) + _T('\t') + sShortcut;
}

bool CContextMenus::IsEnabled(UINT nCommand) {
	UINT nState = ::GetMenuState(m_hFullMenu, nCommand, MF_BYCOMMAND);
	return nState != (UINT)-1 && (nState & (MF_GRAYED | MF_DISABLED)) == 0;
}

void CContextMenus::CopyItem(HMENU hTarget, UINT nCommand, LPCTSTR sText) {
	const int TEXT_BUFF_LEN = 256;
	TCHAR menuText[TEXT_BUFF_LEN];
	UINT nState = ::GetMenuState(m_hFullMenu, nCommand, MF_BYCOMMAND);
	if (nState == (UINT)-1 || ::GetMenuString(m_hFullMenu, nCommand, menuText, TEXT_BUFF_LEN, MF_BYCOMMAND) == 0) {
		return;
	}
	CString sNewText(menuText);
	if (sText != NULL) {
		int nTab = sNewText.Find(_T('\t'));
		sNewText = CString(CNLS::GetString(sText)) + ((nTab < 0) ? CString() : sNewText.Mid(nTab));
	}
	::AppendMenu(hTarget, MF_STRING | (nState & (MF_GRAYED | MF_DISABLED | MF_CHECKED)), nCommand, sNewText);
}

void CContextMenus::AddItem(HMENU hTarget, UINT nCommand, LPCTSTR sText, bool bEnabled, bool bChecked) {
	::AppendMenu(hTarget, MF_STRING | (bEnabled ? 0 : MF_GRAYED) | (bChecked ? MF_CHECKED : 0), nCommand, ShortcutText(CNLS::GetString(sText), nCommand));
}

void CContextMenus::MoveSubMenu(HMENU hTarget, HMENU& hSubMenu, LPCTSTR sText, UITheme::EIcon icon) {
	if (hSubMenu == NULL) {
		return;
	}
	int nCount = ::GetMenuItemCount(m_hFullMenu);
	for (int i = 0; i < nCount; i++) {
		if (::GetSubMenu(m_hFullMenu, i) == hSubMenu) {
			const int TEXT_BUFF_LEN = 256;
			TCHAR menuText[TEXT_BUFF_LEN];
			menuText[0] = 0;
			::GetMenuString(m_hFullMenu, i, menuText, TEXT_BUFF_LEN, MF_BYPOSITION);
			UINT nState = ::GetMenuState(m_hFullMenu, i, MF_BYPOSITION) & (MF_GRAYED | MF_DISABLED);
			::RemoveMenu(m_hFullMenu, i, MF_BYPOSITION); // does not destroy the submenu
			::AppendMenu(hTarget, MF_POPUP | MF_STRING | nState, (UINT_PTR)hSubMenu, (sText == NULL) ? menuText : CNLS::GetString(sText));
			CMenuPainter::SetSubMenuIcon(hTarget, ::GetMenuItemCount(hTarget) - 1, icon);
			break;
		}
	}
	hSubMenu = NULL;
}

void CContextMenus::AddSeparator(HMENU hTarget) {
	int nCount = ::GetMenuItemCount(hTarget);
	if (nCount > 0 && (::GetMenuState(hTarget, nCount - 1, MF_BYPOSITION) & (MF_SEPARATOR | MF_POPUP)) != MF_SEPARATOR) {
		::AppendMenu(hTarget, MF_SEPARATOR, 0, NULL);
	}
}
