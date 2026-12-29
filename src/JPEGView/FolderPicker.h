#pragma once

#include <string>

// File dialogs of Windows

// Lets the user select an existing file. The filter has the form "name|*.a;*.b|name 2|*.c|".
// The dialog starts with sInitialFile, this can be NULL.
bool OpenFileDialog(HWND hWnd, LPCTSTR sInitialFile, LPCTSTR sFilter, TCHAR* sFileName, size_t nSize);

// Additional options in the dialog to save a file. The methods are called regularly while the dialog is open.
class ISaveDialogOptions {
public:
	virtual ~ISaveDialogOptions() {}
	std::wstring QualityLabel, SizeLabel, DefaultText;
	int Quality; // selected quality, zero for the default quality

	// The types are counted from one
	virtual bool HasQuality(UINT nType) = 0;
	virtual int DefaultQuality(UINT nType) = 0;
	virtual std::wstring GetSizeText(UINT nType, int nQuality) = 0;
};

// Lets the user enter the name of a file to save, asks before a file is overwritten.
// nFilterIndex is the selected file type, starting with one. The title and the options can be NULL.
bool SaveFileDialog(HWND hWnd, LPCTSTR sTitle, LPCTSTR sInitialFile, LPCTSTR sDefaultExtension, LPCTSTR sFilter, UINT& nFilterIndex, TCHAR* sFileName, size_t nSize,
	ISaveDialogOptions* pOptions = NULL);

// Opens the photo printing window of Windows like the command "Print" of the explorer. The file is needed until the window is closed.
bool OpenPhotoPrintWindow(LPCTSTR sFile);
