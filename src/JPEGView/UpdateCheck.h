#pragma once

// Asks GitHub for the newest released version, and installs it when the user clicks to do so.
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
	CString ReleaseUrl(int nVersion);

	// How this copy of the program can be replaced
	enum EKind {
		Kind_Portable, // the EXE is replaced
		Kind_CurrentUser, Kind_AllUsers, // the installer is started
		Kind_Scoop, // must be updated with Scoop, else Scoop does not know the version
		Kind_Unknown // e.g. a write-protected folder
	};
	EKind GetKind();

	// Downloads the version in the background and compares it with the SHA-256 value published by GitHub.
	// WPARAM of the message is the progress in percent, or DOWNLOAD_END. Then LPARAM is 1 if the file is complete and correct, else 0.
	const WPARAM DOWNLOAD_END = 1000;
	void Download(HWND hWnd, UINT nMessage, int nVersion);

	// The installer needs all windows of the program to be closed
	bool AreOtherWindowsOpen();
	// Puts the downloaded files in place. Everything that can fail is done here, while the window still exists.
	bool Prepare();
	// The new version is started with the image file when the program ends
	void SetRestart(LPCTSTR sImageFile);
	void StartNewVersion();
	// Removes the files that were left by the last update
	void RemoveOldFiles();
}
