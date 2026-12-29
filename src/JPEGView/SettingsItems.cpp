#include "StdAfx.h"
#include "SettingsItems.h"
#include "resource.h"

// All texts are translated with CNLS::GetString() when they are displayed.
// The default values must be the same as in CSettingsProvider.

namespace SettingsItems {

static const LPCTSTR PAGES[] = {
	_T("General"),
	_T("File types"),
	_T("Shortcuts"),
	_T("About"),
};

static const Option OPT_WINDOWRECT[] = {
	{ _T("image"), _T("Fit to image") },
	{ _T("auto"), _T("Two thirds of the screen") },
	{ _T("max"), _T("Maximized") },
	{ _T("sticky"), _T("Same as last time") },
	{ _T("full"), _T("Full screen") },
	{ NULL, NULL }
};

static const Option OPT_THEME[] = {
	{ _T("auto"), _T("Same as Windows") },
	{ _T("light"), _T("Light") },
	{ _T("dark"), _T("Dark") },
	{ NULL, NULL }
};

static const Option OPT_BACKGROUND[] = {
	{ _T("auto"), _T("Same as theme") },
	{ _T("0 0 0"), _T("Black") },
	{ _T("64 64 64"), _T("Dark gray") },
	{ _T("128 128 128"), _T("Gray") },
	{ _T("255 255 255"), _T("White") },
	{ NULL, NULL }
};

static const Item ITEMS[] = {
	{ 0, _T("Look"), Type_Choice, _T("Language"), _T("auto"),
		_T("Language"),
		NULL,
		NULL, 0, 0, true, 0, NULL },
	{ 0, NULL, Type_Choice, _T("UITheme"), _T("auto"),
		_T("Color theme"),
		NULL,
		OPT_THEME, 0, 0, false, 0, NULL },
	{ 0, NULL, Type_Color, _T("BackgroundColor"), _T("auto"),
		_T("Background around the image"),
		NULL,
		OPT_BACKGROUND, 0, 0, false, 0, NULL },
	{ 0, _T("Window"), Type_Choice, _T("DefaultWindowRect"), _T("image"),
		_T("Window at startup"),
		NULL,
		OPT_WINDOWRECT, 0, 0, false, 0, NULL },
	{ 0, NULL, Type_Bool, _T("SingleInstance"), _T("false"),
		_T("Use only one window"),
		_T("Other images are opened in the window that is already open"),
		NULL, 0, 0, false, 0, NULL },
	{ 0, _T("Viewing"), Type_Bool, _T("NavigateWithMouseWheel"), _T("false"),
		_T("Change the image with the mouse wheel"),
		_T("Zoom with Ctrl and the mouse wheel"),
		NULL, 0, 0, false, 0, NULL },
	{ 0, _T("Storage"), Type_Bool, NULL, _T("false"),
		_T("Keep settings next to the program"),
		_T("Stored in Windows for the current user"), // replaced if the switch is on
		NULL, 0, 0, false, Command_Portable, NULL },
	{ 1, _T("File types"), Type_Command, NULL, NULL,
		_T("Default image viewer"),
		_T("See which programs open your images and change it"),
		NULL, 0, 0, false, Command_ShowFileTypes, _T("Show") },
	{ 2, _T("Keyboard and mouse"), Type_Command, NULL, NULL,
		_T("All shortcuts"),
		NULL,
		NULL, 0, 0, false, Command_ShowShortcuts, _T("Show") },
	{ 3, _T(""), Type_Command, NULL, NULL, // no title
		_T("Updates"),
		_T("Checks GitHub for a new version"), // replaced by the result
		NULL, 0, 0, false, Command_CheckUpdates, _T("Check now") },
	{ 3, NULL, Type_Bool, _T("CheckUpdates"), _T("true"),
		_T("Check automatically"),
		_T("Once a day. Nothing is installed without your click."),
		NULL, 0, 0, false, 0, NULL },
	{ 3, NULL, Type_Command, NULL, NULL,
		_T("Website"),
		_T("github.com/piztol/SwiftPic"),
		NULL, 0, 0, false, Command_OpenWebsite, _T("Open") },
	{ 3, NULL, Type_Command, NULL, NULL,
		_T("Feedback"),
		_T("Report a problem or suggest something"),
		NULL, 0, 0, false, Command_OpenIssues, _T("GitHub issues") },
	{ 3, NULL, Type_Command, NULL, NULL,
		_T("Restore all defaults"),
		_T("File types are not changed"),
		NULL, 0, 0, false, Command_ResetAll, _T("Restore...") },
	{ 3, NULL, Type_Command, NULL, NULL,
		_T("Licenses"),
		_T("SwiftPic and the libraries it contains"),
		NULL, 0, 0, false, Command_ShowLicenses, _T("Show") },
};

const LPCTSTR MENU_KEYS[NUM_MENU_KEYS] = { _T("FileDisplayOrder"), _T("FileSortAscending"), _T("AutoZoomMode") };

const int NUM_PAGES = sizeof(PAGES) / sizeof(PAGES[0]);
const int NUM_ITEMS = sizeof(ITEMS) / sizeof(ITEMS[0]);

LPCTSTR GetPageName(int nPage) {
	return PAGES[nPage];
}

const Item& GetItem(int nIndex) {
	return ITEMS[nIndex];
}

}
