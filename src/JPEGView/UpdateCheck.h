#pragma once

// Asks GitHub for the newest released version. Only used when the user clicks the button in the settings.
namespace UpdateCheck {

	extern const LPCTSTR WEBSITE_URL;
	extern const LPCTSTR DOWNLOAD_URL;
	extern const LPCTSTR ISSUES_URL;

	// Reads the newest version in the background, then posts the message to the window.
	// LPARAM of the message is the version as a number, 0 if it could not be read.
	void Start(HWND hWnd, UINT nMessage);

	// Versions as numbers can be compared
	int CurrentVersion();
	CString VersionText(int nVersion);
}
