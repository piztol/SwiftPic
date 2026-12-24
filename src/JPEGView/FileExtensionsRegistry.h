#pragma once

// Registers the program and the file types it supports in Windows, all entries are under HKEY_CURRENT_USER.
// Windows only lets the user select the default program, this is done in the Windows settings.
class CFileExtensionsRegistration
{
public:
	// Publishes the program and its file types. Types that are not supported anymore are removed.
	bool Register();

	// Sets the icon of the image files if they are opened with this copy of the program.
	// Needed for registrations made by versions without this icon.
	void UpdateFileIcon();

	// Opens the page for the default programs in the Windows settings
	void LaunchApplicationAssociationDialog();

	// Gets the key name of the last failed key to write
	CString GetLastFailedRegistryKey() { return m_lastFailedRegistryKey; }

private:
	CString m_lastFailedRegistryKey;

	CString GetStartupCommand();
	bool WriteFileIcon();
	bool WriteStringValue(LPCTSTR path, LPCTSTR keyName, LPCTSTR value);
};
