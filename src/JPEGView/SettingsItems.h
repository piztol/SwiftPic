#pragma once

// Describes the settings and commands shown in the settings window
namespace SettingsItems {

	enum EPage {
		Page_General, Page_FileTypes, Page_Shortcuts, Page_About
	};

	enum EType {
		Type_Bool,   // switch, values 'true' and 'false'
		Type_Choice, // list of values
		Type_Int,    // integer number in the range Min to Max
		Type_Color,  // list of colors plus user defined color
		Type_Command // button, Key is NULL
	};

	// Commands of the settings window itself
	enum ECommand {
		Command_ResetAll = 1,
		Command_ShowShortcuts,
		Command_ShowFileTypes,
		Command_CheckUpdates,
		Command_OpenWebsite,
		Command_OpenIssues,
		Command_ShowLicenses,
		Command_Portable // a switch, not a button
	};

	struct Option {
		LPCTSTR Value; // as stored, NULL for the end of the list
		LPCTSTR Label;
	};

	struct Item {
		int Page;
		LPCTSTR Group;   // title of the group starting with this item, NULL if the item belongs to the same group as the last item
		EType Type;
		LPCTSTR Key;     // name of the stored setting
		LPCTSTR Default; // value when the user has not changed the setting
		LPCTSTR Label;
		LPCTSTR Help;    // can be NULL
		const Option* Options; // NULL for lists that are created when the window is opened
		int Min, Max;
		bool Restart;    // the setting is used after restarting the application
		int Command;
		LPCTSTR ButtonText;
	};

	extern const int NUM_PAGES;
	extern const int NUM_ITEMS;

	LPCTSTR GetPageName(int nPage);
	const Item& GetItem(int nIndex);

	// Settings that are only changed in the menus
	const int NUM_MENU_KEYS = 3;
	extern const LPCTSTR MENU_KEYS[NUM_MENU_KEYS];
}
