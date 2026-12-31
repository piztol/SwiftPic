#pragma once

// Colors, icons and drawing primitives of the modern user interface style.
namespace UITheme {

	// Colors used by the modern style. The colors depend on the light or dark theme.
	struct Palette {
		COLORREF Panel;        // background of panels
		COLORREF Border;       // border of panels and separator lines
		COLORREF Control;      // border of buttons, edit fields and check boxes
		COLORREF Field;        // background of text buttons and edit fields
		COLORREF Hover;        // background of the control below the mouse
		COLORREF Pressed;      // background of a pressed button
		COLORREF Selected;     // background of a selected button
		COLORREF Track;        // slider track
		COLORREF Text;         // text and icons
		COLORREF TextDim;      // secondary text
		COLORREF TextDisabled; // disabled text and icons
		COLORREF TextSelected; // text and icons of selected buttons
		COLORREF Accent;       // accent color
		COLORREF TextOnAccent; // text on a background in the accent color
	};

	enum EIcon {
		Icon_None,
		Icon_First, Icon_Previous, Icon_Next, Icon_Last,
		Icon_ZoomOut, Icon_ZoomIn, Icon_ZoomMode, Icon_Fit, Icon_ActualSize,
		Icon_RotateCW, Icon_RotateCCW, Icon_Perspective,
		Icon_Adjust, Icon_Crop, Icon_Annotate, Icon_Landscape,
		Icon_Info, Icon_Delete, Icon_FullScreen, Icon_ExitFullScreen, Icon_More,
		Icon_Close, Icon_Restore, Icon_Minimize,
		Icon_Select, Icon_Line, Icon_Arrow, Icon_Rectangle, Icon_Ellipse, Icon_Pen, Icon_Highlighter,
		Icon_Text, Icon_Mosaic, Icon_Undo, Icon_Redo, Icon_Dock,
		Icon_Grid, Icon_AutoCrop, Icon_KeepAspect, Icon_Horizon,
		Icon_ChevronDown, Icon_ChevronUp, Icon_Check, Icon_Histogram,
		Icon_Settings, Icon_Eye, Icon_Mouse, Icon_Save, Icon_Help, Icon_OpenExternal, Icon_Commands, Icon_Reset,
		Icon_Back, Icon_MirrorH, Icon_MirrorV, Icon_Resize, Icon_Copy,
		Icon_Paste, Icon_Folder, Icon_Print, Icon_Play, Icon_Stop, Icon_Pause, Icon_Sort, Icon_Image,
		Icon_Reload, Icon_Rename, Icon_Calendar, Icon_Camera, Icon_Place, Icon_Thumbnails, Icon_Number, Icon_Minus, Icon_Plus,
		Icon_Count
	};

	enum EPanelShape {
		Shape_None,         // no background
		Shape_Floating,     // rounded corners and border on all sides
		Shape_DockedTop,    // border on the bottom side only
		Shape_DockedBottom, // border on the top side only
		Shape_DockedRight,  // border on the left side only
		Shape_DockedLeft    // border on the right side only
	};

	// Returns if the dark theme is used, only relevant for the modern style
	bool IsDark();
	// Returns if Windows uses a high contrast mode
	bool IsHighContrast();
	// Gets the colors of the current theme
	const Palette& Colors();
	// Must be called when the Windows settings have changed. Returns true if the theme has changed.
	bool Refresh();
	// Uses a dark or light title bar for the given window, depending on the theme. Needs Windows 10, does nothing on older versions.
	void ApplyToTitleBar(HWND hWnd);
	// Rounds the corners of a popup window and removes the old shadow from its window class. Needs Windows 11, does nothing on older versions.
	bool RoundCorners(HWND hWnd); // false before Windows 11
	// A cloaked window is painted as usual but not visible on the screen
	void Cloak(HWND hWnd, bool bCloak);
	// Uses dark or light colors for the standard controls and scroll bars in the given window. The text colors must be set by the window.
	void ApplyToControls(HWND hWnd);

	// Fills a rectangle with rounded corners. The border is only drawn if it has a different color.
	void FillRoundRect(HDC hDC, const CRect& rect, float fRadius, COLORREF fillColor, COLORREF borderColor, double dOpacity = 1);
	// Draws the border of a rectangle with rounded corners
	void FrameRoundRect(HDC hDC, const CRect& rect, float fRadius, COLORREF borderColor, float fWidth);
	void FillCircle(HDC hDC, float fCenterX, float fCenterY, float fRadius, COLORREF color);
	// Slider with a thick track and a gap around the round thumb. The positions are those of the center of the thumb,
	// the track between fOrigin and fPos is in the accent color. Only the track is drawn if the slider is disabled.
	void DrawSlider(HDC hDC, float fLeft, float fRight, float fCenterY, float fPos, float fOrigin, bool bEnabled, bool bHighlight);
	// Mixes two colors, dSecond in [0, 1] is the part of the second color
	COLORREF MixColors(COLORREF first, COLORREF second, double dSecond);
	// Circle with a thin border, dOpacity is in [0, 1]
	void FillFramedCircle(HDC hDC, const CRect& rect, COLORREF fillColor, COLORREF borderColor, double dOpacity);
	// Ring with all colors of the rainbow
	void DrawColorRing(HDC hDC, float fCenterX, float fCenterY, float fOuterRadius, float fInnerRadius);
	void DrawPanelBackground(HDC hDC, const CRect& rect, EPanelShape shape);
	// Check box at the left of the rectangle, followed by the text
	void DrawCheckBoxWithText(CDC& dc, const CRect& rect, LPCTSTR sText, bool bChecked, bool bEnabled, bool bHighlight);
	void DrawCheckBox(HDC hDC, const CRect& rect, bool bChecked, bool bHighlight);
	// Draws an icon centered into the given rectangle. The icon size is a fixed part of the rectangle size.
	void DrawIcon(HDC hDC, EIcon icon, const CRect& rect, COLORREF color);
	// Draws an icon into exactly the given square
	void DrawIconInSquare(HDC hDC, EIcon icon, const CRect& rect, COLORREF color);
}
