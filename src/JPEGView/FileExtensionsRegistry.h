#pragma once

// Registers the program and the file types it supports in Windows, for the current user or for all users (installer only).
// Windows only lets the user select the default program, this is done in the Windows settings.
class CFileExtensionsRegistration
{
public:
	CFileExtensionsRegistration() : m_root(HKEY_CURRENT_USER) {}

	// Publishes the program and its file types. Types that are not supported anymore are removed.
	// For all users administrator rights are needed.
	bool Register(bool allUsers = false);

	// Sets the icon of the image files if they are opened with this copy of the program.
	// Needed for registrations made by versions without this icon.
	void UpdateFileIcon();

	// Gets the name of the program that opens files with this extension (".jpg") in Windows, empty if there is none
	static CString GetProgram(LPCTSTR extension, bool& isSwiftPic);

	// Uses SwiftPic, or the previous program, for files with this extension. Returns false if the user has already chosen a program
	// for this type, then it can only be changed in the Windows settings.
	static bool SetProgram(LPCTSTR extension, bool swiftPic);

	// Opens the page for the default programs in the Windows settings
	void LaunchApplicationAssociationDialog();

	// Gets the key name of the last failed key to write
	CString GetLastFailedRegistryKey() { return m_lastFailedRegistryKey; }

private:
	HKEY m_root;
	CString m_lastFailedRegistryKey;

	// If this copy is registered for all users and the current user has no other registration
	bool IsRegisteredForAllUsers();

	CString GetStartupCommand();
	bool WriteFileIcon();
	bool WriteStringValue(LPCTSTR path, LPCTSTR keyName, LPCTSTR value);
};
