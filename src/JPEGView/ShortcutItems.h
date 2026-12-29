#pragma once

// Describes the rows of the help page of the settings window
namespace ShortcutItems {

	struct Item {
		LPCTSTR Group; // title of the group starting with this item, NULL if the item belongs to the same group as the last item
		int Command;   // IDM_xx command to get the keys from, 0 if Keys is used
		int Command2;  // second command of the same row, 0 if there is none
		LPCTSTR Keys;
		LPCTSTR Label;
	};

	extern const int NUM_ITEMS;

	const Item& GetItem(int nIndex);
}
