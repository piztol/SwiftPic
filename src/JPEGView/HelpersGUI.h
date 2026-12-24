#pragma once

#include "Helpers.h"
#include "JPEGLosslessTransform.h"

enum EProcessingFlags;
class CImageProcessingParams;
class CKeyMap;

namespace HelpersGUI {

	// Errors that occur during loading a file or pasting from clipboard
	enum EFileLoadError {
		FileLoad_Ok = 0,
		FileLoad_PasteFromClipboardFailed = 1,
		FileLoad_LoadError = 2,
		FileLoad_SlideShowListInvalid = 3,
		FileLoad_NoFilesInDirectory = 4,

		// these can be combined with other error codes, so make sure they work with bit arithmetic
		FileLoad_OutOfMemory = 65536,
		FileLoad_ExceptionError = 32768
	};

	// Scaling factor to scale from 96 dpi to actual screen DPI, 96 dpi -> 1.0, 120 dpi -> 1.2
	extern float ScreenScaling;

	// Gets the scaling (1.0 for 96 DPI) of the screen the window is on. Each screen can have its own scaling since Windows 10.
	float GetScalingOfWindow(HWND hWnd);

	// Sets the screen scaling of the application. Fonts of the old scaling are deleted, do not call this when painting.
	void SetScreenScaling(float fScaling);

	// Fonts created by point size have the size for the main screen. Multiply the point size with this factor to get the size for the current screen.
	float GetPointSizeScaling(HDC dc);

	// As ::GetSystemMetrics() but for the current screen
	int GetSystemMetricsForScreen(int nIndex);

	// Windows normally changes the size of a dialog and its controls when the dialog is moved to a screen with another scaling. Turns this off.
	void DisableDialogScaling(HWND hDialog);

	// Scales a pixel value given in 96 DPI to screen pixels, taking the screen DPI into account
	int ScaleToScreen(int value);

	// Panels docked at the right side of the main window reduce the area available for the image and for all other panels.
	// The current width is zero if the docked panel is hidden. The requested width is also set if the panel is only hidden
	// because the window is too narrow, use this to find out the window size needed for an image.
	void SetDockedInsets(const CRect& currentInsets, CSize requestedSize);
	CSize GetRequestedDockedSize();

	// Gets the client rectangle of the main window without the area occupied by docked panels
	CRect GetImageAreaRect(HWND hMainWnd);

	// Creates a bold version of the font that is currently selected in the given DC.
	// The caller is responsible for deleting the returned font when no longer used.
	HFONT CreateBoldFontOfSelectedFont(CDC & dc);

	// Selects the default GUI font into the given DC.
	// Gets the fonts and sizes used by Windows, in pixels for the current screen scaling
	bool GetNonClientMetricsForScreen(NONCLIENTMETRICS& metrics);

	void SelectDefaultGUIFont(HDC dc);

	// Gets the default GUI font of Windows in the size for the current screen scaling. Do not delete the font.
	HFONT GetStockGUIFont(HDC dc);

	// Selects the default system font into the given DC.
	void SelectDefaultSystemFont(HDC dc);

	// Selects the default file name font into the given DC.
	void SelectDefaultFileNameFont(HDC dc);

	// Translates all menu strings of the given menu, including the sub-menus
	void TranslateMenuStrings(HMENU hMenu, CKeyMap* pKeyMap = NULL);

	// Draws a text with a black outline to improve readability. nFormat is according to format in GDI DrawText method.
	void DrawTextBordered(CDC& dc, LPCTSTR sText, const CRect& rect, UINT nFormat);

	// Draws a rectangle with line width 1 pixel, respectively 2 pixels for high resolution DPI (> 196 dpi)
	void DrawRectangle(CDC & dc, const CRect& rect);

	// Draws a 32 bit DIB centered in the given target area, filling the remaining area with the given brush
	// The bmInfo struct will be initialized by this method and does not need to be preinitialized.
	// Return value is the top, left coordinate of the painted DIB in the target area
	CPoint DrawDIB32bppWithBlackBorders(CDC& dc, BITMAPINFO& bmInfo, void* pDIBData, HBRUSH backBrush, const CRect& targetArea, CSize dibSize, CPoint offset);

	// Turns the input method (IME) off for the given window, else it processes the keys and the window does not see them
	void DisableInputMethod(HWND hWnd);

	// Draws an error text for the given file loading error, and detailed load error code (bit combination of EFileLoadError codes)
	void DrawImageLoadErrorText(CDC& dc, const CRect& clientRect, LPCTSTR sFailedFileName, int nFileLoadError, int nLoadErrorDetail);


	// Changes a menu's text, if success returns true, else false
	bool SetMenuTextById(HMENU hMenu, int nMenuId, CString sText);

}