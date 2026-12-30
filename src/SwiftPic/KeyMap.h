#pragma once

#include <vector>

// The keyboard shortcuts of the application. They are fixed.
class CKeyMap
{
public:
	// Gets the command for a key and the modifier keys. Returns -1 if there is no command for this key.
	int GetCommandIdForKey(int nVirtualKeyCode, bool bAlt, bool bCtrl, bool bShift) const;

	// Gets the names of all keys of the command, e.g. 'Ctrl+P'
	void GetKeysForCommand(int nCommandId, std::vector<CString>& keys) const;

	// Gets the name of the most important key of the command, empty string if there is none
	CString GetKeyStringForCommand(int nCommandId) const;
};
