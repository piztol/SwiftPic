#pragma once

// Registers the program and the file types it supports in Windows, all entries are under HKEY_CURRENT_USER.
// Windows only lets the user select the default program, this is done in the Windows settings.
class CFileExtensionsRegistration
{
public:
	// Publishes the program and its file types. Types that are not supported anymore are removed.
	bool Register();

	// Opens the page for the default programs in the Windows settings
	void LaunchApplicationAssociationDialog();

	// Gets the key name of the last failed key to write
	CString GetLastFailedRegistryKey() { return m_lastFailedRegistryKey; }

private:
	CString m_lastFailedRegistryKey;

	bool WriteStringValue(LPCTSTR path, LPCTSTR keyName, LPCTSTR value);
};
