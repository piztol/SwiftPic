#include "StdAfx.h"
#include "MenuPainter.h"
#include "HelpersGUI.h"
#include "resource.h"

using namespace UITheme;

/////////////////////////////////////////////////////////////////////////////////////////////
// Helpers
/////////////////////////////////////////////////////////////////////////////////////////////

// Layout for a screen with 96 DPI
static const int ITEM_HEIGHT = 28;
static const int SEPARATOR_HEIGHT = 9;
static const int ICON_COLUMN_WIDTH = 38;
static const int SHORTCUT_GAP = 28;
static const int RIGHT_MARGIN = 14;
static const int CHEVRON_SIZE = 14;

struct CommandIcon {
	UINT Command;
	EIcon Icon;
};

// Only commands that are easier to find with an icon have one
static const CommandIcon COMMAND_ICONS[] = {
	{ IDM_STOP_MOVIE, Icon_Stop }, { IDM_OPEN, Icon_Image }, { IDM_EXPLORE, Icon_Folder },
	{ IDM_SAVE, Icon_Save }, { IDM_RELOAD, Icon_Reload }, { IDM_PRINT, Icon_Print },
	{ IDM_COPY, Icon_Copy }, { IDM_COPY_SEL, Icon_Copy }, { IDM_PASTE, Icon_Paste },
	{ IDM_RENAME, Icon_Rename },
	{ IDM_MOVE_TO_RECYCLE_BIN, Icon_Delete }, { IDM_MOVE_TO_RECYCLE_BIN_CONFIRM, Icon_Delete },
	{ IDM_MOVE_TO_RECYCLE_BIN_CONFIRM_PERMANENT_DELETE, Icon_Delete },
	{ IDM_SHOW_FILEINFO, Icon_Info }, { IDM_NEXT, Icon_Next }, { IDM_PREV, Icon_Previous },
	{ IDM_SLIDESHOW_START, Icon_Play },
	{ IDM_ROTATE_90, Icon_RotateCW }, { IDM_ROTATE_270, Icon_RotateCCW },
	{ IDM_PERSPECTIVE, Icon_Perspective }, { IDM_CHANGESIZE, Icon_Resize },
	{ IDM_MIRROR_H, Icon_MirrorH }, { IDM_MIRROR_V, Icon_MirrorV },
	{ IDM_ANNOTATE, Icon_Annotate }, { IDM_ADJUST_PANEL, Icon_Adjust },
	{ IDM_CROP_MODE, Icon_Crop }, { IDM_ZOOM_SEL, Icon_ZoomMode },
	{ IDM_FIT_TO_SCREEN, Icon_Fit }, { IDM_ZOOM_100, Icon_ActualSize }, { IDM_FULL_SCREEN_MODE, Icon_FullScreen },
	{ IDM_LANDSCAPE_MODE, Icon_Landscape },
	{ IDM_SETTINGS, Icon_Settings }, { IDM_HELP, Icon_Keyboard }, { IDM_ABOUT, Icon_Info },
	{ IDM_MINIMIZE, Icon_Minimize }, { IDM_EXIT, Icon_Close }
};

static EIcon GetCommandIcon(UINT nCommand) {
	for (const CommandIcon& entry : COMMAND_ICONS) {
		if (entry.Command == nCommand) return entry.Icon;
	}
	return Icon_None;
}

// Draws a bitmap with premultiplied alpha
static void DrawBitmap(HDC hDC, HBITMAP hBitmap, const CRect& rect) {
	BITMAP info{ 0 };
	HDC hMemDC = ::CreateCompatibleDC(hDC);
	if (hMemDC == NULL) return;
	if (::GetObject(hBitmap, sizeof(info), &info) != 0) {
		HGDIOBJ hOldBitmap = ::SelectObject(hMemDC, hBitmap);
		BLENDFUNCTION blendFunction = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
		::AlphaBlend(hDC, rect.left, rect.top, rect.Width(), rect.Height(), hMemDC, 0, 0, info.bmWidth, abs(info.bmHeight), blendFunction);
		::SelectObject(hMemDC, hOldBitmap);
	}
	::DeleteDC(hMemDC);
}

static TCHAR ToLower(TCHAR c) {
	return (TCHAR)(UINT_PTR)::CharLower((LPTSTR)(UINT_PTR)(WORD)c);
}

static TCHAR GetAccessKey(const CString& sText) {
	for (int i = 0; i < sText.GetLength() - 1; i++) {
		if (sText[i] == _T('&')) {
			if (sText[i + 1] != _T('&')) return ToLower(sText[i + 1]);
			i++; // '&&' is the character '&'
		}
	}
	return 0;
}

// Popup menus have a thin frame that is drawn by Windows. It only gets dark if the application asks for dark menus.
// The functions are not documented but used by many applications, since Windows 10 version 1903 they are unchanged.
static void SetDarkMenuFrame(bool bDark) {
	static bool s_bCurrentDark = false;
	if (bDark == s_bCurrentDark) return;
	s_bCurrentDark = bDark;

	typedef LONG(WINAPI* RtlGetVersionProc)(OSVERSIONINFOW*);
	HMODULE hNtDll = ::GetModuleHandle(_T("ntdll.dll"));
	RtlGetVersionProc pGetVersion = (hNtDll == NULL) ? NULL : (RtlGetVersionProc)(void*)::GetProcAddress(hNtDll, "RtlGetVersion");
	OSVERSIONINFOW version{ 0 };
	version.dwOSVersionInfoSize = sizeof(version);
	if (pGetVersion == NULL || pGetVersion(&version) != 0 || version.dwMajorVersion != 10 || version.dwBuildNumber < 18362) return;

	enum { MODE_FORCE_DARK = 2, MODE_FORCE_LIGHT = 3 };
	typedef int(WINAPI* SetPreferredAppModeProc)(int);
	typedef void(WINAPI* FlushMenuThemesProc)();
	static HMODULE hUxTheme = ::LoadLibraryEx(_T("uxtheme.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (hUxTheme == NULL) return;
	SetPreferredAppModeProc pSetMode = (SetPreferredAppModeProc)(void*)::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(135));
	FlushMenuThemesProc pFlush = (FlushMenuThemesProc)(void*)::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(136));
	if (pSetMode == NULL || pFlush == NULL) return;
	pSetMode(bDark ? MODE_FORCE_DARK : MODE_FORCE_LIGHT);
	pFlush();
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Public
/////////////////////////////////////////////////////////////////////////////////////////////

bool CMenuPainter::IsUsed() {
	return !IsHighContrast();
}

void CMenuPainter::SetSubMenuIcon(HMENU hMenu, int nPos, EIcon icon) {
	MENUITEMINFO info{ 0 };
	info.cbSize = sizeof(info);
	info.fMask = MIIM_DATA;
	info.dwItemData = (ULONG_PTR)icon;
	::SetMenuItemInfo(hMenu, nPos, TRUE, &info);
}

CMenuPainter::CMenuPainter(HMENU hMenu) : m_hMenu(NULL), m_hBackground(NULL), m_hFont(NULL), m_nTextHeight(0) {
	if (!IsUsed()) return;
	SetDarkMenuFrame(IsDark());

	NONCLIENTMETRICS metrics{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		m_hFont = ::CreateFontIndirect(&metrics.lfMenuFont);
	}
	HDC hDC = ::GetDC(NULL);
	HGDIOBJ hOldFont = ::SelectObject(hDC, (m_hFont != NULL) ? m_hFont : ::GetStockObject(DEFAULT_GUI_FONT));
	TEXTMETRIC textMetrics{ 0 };
	::GetTextMetrics(hDC, &textMetrics);
	m_nTextHeight = textMetrics.tmHeight;
	::SelectObject(hDC, hOldFont);
	::ReleaseDC(NULL, hDC);

	m_hMenu = hMenu;
	m_hBackground = ::CreateSolidBrush(Colors().Panel);
	Prepare(hMenu);
	MENUINFO info{ 0 };
	info.cbSize = sizeof(info);
	info.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
	info.hbrBack = m_hBackground;
	::SetMenuInfo(hMenu, &info);
}

CMenuPainter::~CMenuPainter() {
	if (m_hMenu != NULL) {
		MENUINFO info{ 0 };
		info.cbSize = sizeof(info);
		info.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
		::SetMenuInfo(m_hMenu, &info);
	}
	if (m_hBackground != NULL) ::DeleteObject(m_hBackground);
	if (m_hFont != NULL) ::DeleteObject(m_hFont);
}

bool CMenuPainter::OnMeasureItem(HWND hWnd, MEASUREITEMSTRUCT* pMeasureItem) {
	const Item* pItem = (pMeasureItem->CtlType == ODT_MENU) ? FindItem(pMeasureItem->itemData) : NULL;
	if (pItem == NULL) return false;
	if (pItem->IsSeparator) {
		pMeasureItem->itemWidth = 0;
		pMeasureItem->itemHeight = HelpersGUI::ScaleToScreen(SEPARATOR_HEIGHT);
		return true;
	}
	HDC hDC = ::GetDC(hWnd);
	HGDIOBJ hOldFont = ::SelectObject(hDC, (m_hFont != NULL) ? m_hFont : ::GetStockObject(DEFAULT_GUI_FONT));
	CRect textRect(0, 0, 0, 0), shortcutRect(0, 0, 0, 0);
	::DrawText(hDC, pItem->Text, -1, &textRect, DT_SINGLELINE | DT_CALCRECT);
	if (!pItem->Shortcut.IsEmpty()) {
		::DrawText(hDC, pItem->Shortcut, -1, &shortcutRect, DT_SINGLELINE | DT_CALCRECT | DT_NOPREFIX);
	}
	::SelectObject(hDC, hOldFont);
	::ReleaseDC(hWnd, hDC);

	int nWidth = HelpersGUI::ScaleToScreen(ICON_COLUMN_WIDTH) + textRect.Width() + HelpersGUI::ScaleToScreen(RIGHT_MARGIN);
	if (pItem->IsSubMenu) {
		nWidth += HelpersGUI::ScaleToScreen(SHORTCUT_GAP);
	} else if (!pItem->Shortcut.IsEmpty()) {
		nWidth += HelpersGUI::ScaleToScreen(SHORTCUT_GAP) + shortcutRect.Width();
	}
	pMeasureItem->itemWidth = nWidth;
	pMeasureItem->itemHeight = max(m_nTextHeight + HelpersGUI::ScaleToScreen(8), HelpersGUI::ScaleToScreen(ITEM_HEIGHT));
	return true;
}

bool CMenuPainter::OnDrawItem(DRAWITEMSTRUCT* pDrawItem) {
	const Item* pItem = (pDrawItem->CtlType == ODT_MENU) ? FindItem(pDrawItem->itemData) : NULL;
	if (pItem == NULL) return false;
	HDC hDC = pDrawItem->hDC;
	const CRect rect(pDrawItem->rcItem);
	const Palette& colors = Colors();
	int nSavedDC = ::SaveDC(hDC);
	::FillRect(hDC, &rect, m_hBackground);

	if (pItem->IsSeparator) {
		int nLineWidth = max(1, (int)HelpersGUI::ScreenScaling);
		int nMargin = HelpersGUI::ScaleToScreen(8);
		int nTop = (rect.top + rect.bottom - nLineWidth) / 2;
		HBRUSH hBrush = ::CreateSolidBrush(colors.Border);
		CRect line(rect.left + nMargin, nTop, rect.right - nMargin, nTop + nLineWidth);
		::FillRect(hDC, &line, hBrush);
		::DeleteObject(hBrush);
		::RestoreDC(hDC, nSavedDC);
		return true;
	}

	bool bDisabled = (pDrawItem->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
	bool bSelected = (pDrawItem->itemState & ODS_SELECTED) != 0;
	bool bChecked = (pDrawItem->itemState & ODS_CHECKED) != 0;
	COLORREF textColor = bDisabled ? colors.TextDisabled : colors.Text;

	if (bSelected) {
		CRect highlight(rect);
		highlight.DeflateRect(HelpersGUI::ScaleToScreen(3), max(1, HelpersGUI::ScaleToScreen(1)));
		COLORREF fillColor = bDisabled ? colors.Panel : colors.Hover;
		FillRoundRect(hDC, highlight, (float)HelpersGUI::ScaleToScreen(5), fillColor, bDisabled ? colors.Border : fillColor);
	}

	// A check mark replaces the icon
	int nColumnWidth = HelpersGUI::ScaleToScreen(ICON_COLUMN_WIDTH);
	int nIconSize = HelpersGUI::ScaleToScreen(ICON_SIZE);
	CPoint iconPos(rect.left + (nColumnWidth - nIconSize) / 2, (rect.top + rect.bottom - nIconSize) / 2);
	CRect iconRect(iconPos, CSize(nIconSize, nIconSize));
	if (bChecked && pItem->IsRadio) {
		FillCircle(hDC, iconRect.left + nIconSize / 2.0f, iconRect.top + nIconSize / 2.0f, nIconSize / 5.0f, bDisabled ? textColor : colors.Accent);
	} else if (bChecked) {
		DrawIconInSquare(hDC, Icon_Check, iconRect, bDisabled ? textColor : colors.Accent);
	} else if (pItem->Bitmap != NULL) {
		DrawBitmap(hDC, pItem->Bitmap, iconRect);
	} else {
		DrawIconInSquare(hDC, pItem->Icon, iconRect, textColor);
	}

	::SelectObject(hDC, (m_hFont != NULL) ? m_hFont : ::GetStockObject(DEFAULT_GUI_FONT));
	::SetBkMode(hDC, TRANSPARENT);
	::SetTextColor(hDC, textColor);
	CRect textRect(rect.left + nColumnWidth, rect.top, rect.right - HelpersGUI::ScaleToScreen(RIGHT_MARGIN), rect.bottom);
	UINT nHidePrefix = (pDrawItem->itemState & ODS_NOACCEL) ? DT_HIDEPREFIX : 0;
	::DrawText(hDC, pItem->Text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | nHidePrefix);
	if (pItem->IsSubMenu) {
		int nSize = HelpersGUI::ScaleToScreen(CHEVRON_SIZE);
		CPoint chevronPos(textRect.right - nSize + HelpersGUI::ScaleToScreen(4), (rect.top + rect.bottom - nSize) / 2);
		DrawIconInSquare(hDC, Icon_Next, CRect(chevronPos, CSize(nSize, nSize)), bDisabled ? textColor : colors.TextDim);
	} else if (!pItem->Shortcut.IsEmpty()) {
		::SetTextColor(hDC, bDisabled ? textColor : colors.TextDim);
		::DrawText(hDC, pItem->Shortcut, -1, &textRect, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}
	::RestoreDC(hDC, nSavedDC);
	// Windows would draw its own black arrow over the item after this message
	if (pItem->IsSubMenu) ::ExcludeClipRect(hDC, rect.left, rect.top, rect.right, rect.bottom);
	return true;
}

LRESULT CMenuPainter::OnMenuChar(HMENU hMenu, TCHAR key) {
	key = ToLower(key);
	int nCount = ::GetMenuItemCount(hMenu);
	int nSelected = -1;
	for (int i = 0; i < nCount; i++) {
		if (::GetMenuState(hMenu, i, MF_BYPOSITION) & MF_HILITE) nSelected = i;
	}
	// First search for the access keys, then for the first character of the items without access key. Start after the selected item.
	for (int nPass = 0; nPass < 2; nPass++) {
		int nFound = -1, nMatches = 0;
		for (int i = 1; i <= nCount; i++) {
			int nPos = (nSelected + i) % nCount;
			MENUITEMINFO info{ 0 };
			info.cbSize = sizeof(info);
			info.fMask = MIIM_DATA;
			const Item* pItem = ::GetMenuItemInfo(hMenu, nPos, TRUE, &info) ? FindItem(info.dwItemData) : NULL;
			if (pItem == NULL || pItem->IsSeparator || pItem->Text.IsEmpty()) continue;
			TCHAR itemKey = (nPass == 0) ? pItem->AccessKey : (pItem->AccessKey == 0) ? ToLower(pItem->Text[0]) : 0;
			if (itemKey == 0 || itemKey != key) continue;
			nMatches++;
			if (nFound < 0) nFound = nPos;
		}
		if (nMatches > 0) return MAKELRESULT(nFound, (nMatches == 1) ? MNC_EXECUTE : MNC_SELECT);
	}
	return MAKELRESULT(0, MNC_IGNORE);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Private
/////////////////////////////////////////////////////////////////////////////////////////////

void CMenuPainter::Prepare(HMENU hMenu) {
	int nCount = ::GetMenuItemCount(hMenu);
	for (int i = 0; i < nCount; i++) {
		const int TEXT_BUFF_LEN = 512;
		TCHAR text[TEXT_BUFF_LEN];
		text[0] = 0;
		MENUITEMINFO info{ 0 };
		info.cbSize = sizeof(info);
		info.fMask = MIIM_FTYPE | MIIM_ID | MIIM_SUBMENU | MIIM_DATA | MIIM_STRING | MIIM_BITMAP;
		info.dwTypeData = text;
		info.cch = TEXT_BUFF_LEN;
		if (!::GetMenuItemInfo(hMenu, i, TRUE, &info)) continue;

		std::unique_ptr<Item> pItem(new Item());
		pItem->Text = text;
		int nTab = pItem->Text.Find(_T('\t'));
		if (nTab >= 0) {
			pItem->Shortcut = pItem->Text.Mid(nTab + 1);
			pItem->Text = pItem->Text.Left(nTab);
		}
		pItem->AccessKey = GetAccessKey(pItem->Text);
		pItem->IsSeparator = (info.fType & MFT_SEPARATOR) != 0;
		pItem->IsRadio = (info.fType & MFT_RADIOCHECK) != 0;
		pItem->IsSubMenu = info.hSubMenu != NULL;
		pItem->Icon = !pItem->IsSubMenu ? GetCommandIcon(info.wID) : (info.dwItemData < Icon_Count) ? (EIcon)info.dwItemData : Icon_None;

		MENUITEMINFO newInfo{ 0 };
		newInfo.cbSize = sizeof(newInfo);
		pItem->Bitmap = info.hbmpItem;
		newInfo.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_BITMAP; // removes the bitmap, it is painted by this class
		newInfo.fType = info.fType | MFT_OWNERDRAW;
		newInfo.dwItemData = (ULONG_PTR)pItem.get();
		m_items.push_back(std::move(pItem));
		::SetMenuItemInfo(hMenu, i, TRUE, &newInfo);
		if (info.hSubMenu != NULL) Prepare(info.hSubMenu);
	}
}

const CMenuPainter::Item* CMenuPainter::FindItem(ULONG_PTR nItemData) const {
	for (const std::unique_ptr<Item>& pItem : m_items) {
		if ((ULONG_PTR)pItem.get() == nItemData) return pItem.get();
	}
	return NULL;
}
