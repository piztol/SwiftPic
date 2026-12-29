#pragma once

#include "UITheme.h"

// CUICtrl.OnMouseLButton uses this enum
enum EMouseEvent {
	MouseEvent_BtnDown,
	MouseEvent_BtnUp,
	MouseEvent_BtnDblClk
};

class CTextCtrl;
class CButtonCtrl;
class CPanel;
class CUICtrl;

// Defines a handler procedure called by CTextCtrl when the text has changed
// If true is returned, the text shall be set to the new text, if false, the text remains (or is set
// by the handler procedure)
typedef bool TextChangedHandler(void* pContext, CTextCtrl & sender, LPCTSTR sChangedText);

// Defines a handler procedure called by CButtonCtrl when the button is pressed
typedef void ButtonPressedHandler(void* pContext, int nParameter, CButtonCtrl & sender);

// Defines a handler procedure for painting a user painted button
typedef void PaintHandler(void* pContext, const CRect& rect, CDC& dc);

// Defines a handler procedure for returning a tooltip for a button
typedef LPCTSTR TooltipHandler(void* pContext);

// Defines a method to decide something (returns a boolean)
typedef bool DecisionMethod(void* pContext);

//-------------------------------------------------------------------------------------------------
// Tooltip support

// Tooltip class, draws the tooltip centered below the anchor rectangle (given by bounding box of pBoundCtrl)
class CTooltip {
public:
	CTooltip(HWND hWnd, const CUICtrl* pBoundCtrl, LPCTSTR sTooltip); // static tooltip
	CTooltip(HWND hWnd, const CUICtrl* pBoundCtrl, TooltipHandler ttHandler, void* pContext = NULL); // dynamic tooltip

	const CUICtrl* GetBoundCtrl() const { return m_pBoundCtrl; }
	const CString& GetTooltip() const;

	void Paint(CDC & dc) const;
	CRect GetTooltipRect() const;
private:
	HWND m_hWnd;
	const CUICtrl* m_pBoundCtrl;
	TooltipHandler* m_ttHandler;
	void* m_pContext;
	CString m_sTooltip;
	CRect m_TooltipRect;
	CRect m_oldRectBoundCtrl;

	CRect CalculateTooltipRect() const;
};
//-------------------------------------------------------------------------------------------------

// Tooltip manager for the tooltips of a CPanel
class CTooltipMgr {
public:
	CTooltipMgr(HWND hWnd);

public:
	void OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	void OnMouseMove(int nX, int nY);
	void OnPaint(CDC & dc);

	void AddTooltip(CUICtrl* pBoundCtrl, CTooltip* tooltip); // takes ownership of the tooltip
	void AddTooltip(CUICtrl* pBoundCtrl, LPCTSTR sTooltip);
	void AddTooltipHandler(CUICtrl* pBoundCtrl, TooltipHandler ttHandler, void* pContext = NULL);
	void RemoveActiveTooltip();
	void EnableTooltips(bool bEnable); // default is true
private:

	HWND m_hWnd;
	CTooltip* m_pActiveTooltip;
	CTooltip* m_pMouseOnTooltip;
	CTooltip* m_pBlockedTooltip;
	std::list<CTooltip*> m_TooltipList;
	bool m_bEnableTooltips;
};

//-------------------------------------------------------------------------------------------------

// Base class for UI controls
class CUICtrl {
public:
	// pPanel: parent panel
	CUICtrl(CPanel* pPanel);
	
	// Layout rectangle in main window client coordinates
	CRect GetPosition() const { return m_position; }
	// The control cannot be resized smaller than this size
	virtual CSize GetMinSize() = 0;
	// The scaling of the screen has changed by the given factor, all cached sizes must be calculated again
	virtual void OnScreenScalingChanged(float fFactor) {}
	bool IsShown() const { return m_bShow; }
	void SetShow(bool bShow) { SetShow(bShow, true); }
	void SetShow(bool bShow, bool bInvalidate);
	void SetTooltip(LPCTSTR sTooltipText);
	void SetTooltipHandler(TooltipHandler ttHandler, void* pContext = NULL);

public:
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) = 0;
	virtual bool OnMouseMove(int nX, int nY) = 0;
	virtual void OnPaint(CDC & dc, const CPoint& offset);
	virtual bool MouseCursorCaptured() { return false; }

	// Layout rectangle in main window client coordinates
	void SetPosition(CRect position) { m_position = position; }

	// True if the mouse is over the control
	bool IsHighlighted() const { return m_bHighlight; }

protected:
	// Top-left position will be different to GetPosition() when drawn to offscreen bitmap
	virtual void PreDraw(CDC & dc, CRect position);
	// Called to paint the control. The control is painted totally 5 times, 4 times with bBlack=true
	// and offsets (+/-1, +/-1) to draw the control 'shadow' (or outline) and once with bBlack=false
	// to actually draw the control
	virtual void Draw(CDC & dc, CRect position, bool bBlack) = 0;
	
	CPanel* m_pPanel;
	bool m_bShow;
	bool m_bHighlight;
	CRect m_position;
	CPoint m_pos2Screen; // the offset from the paint position to the screen position (used when painting to memory DC)
};

//-------------------------------------------------------------------------------------------------

// Represents some extra gap between UI elements. This GUI control neither consumes mouse events nor draws anything.
class CGapCtrl : public CUICtrl {
public:
	CGapCtrl(CPanel* pPanel, int nGap) : CUICtrl(pPanel) { m_nGap = nGap; m_bShow = false; }

	virtual CSize GetMinSize() { return CSize(m_nGap, 0); }
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) { return false; }
	virtual bool OnMouseMove(int nX, int nY) { return false; }

	int GapWidth() { return m_nGap; }

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack) {}
private:
	int m_nGap;
};

//-------------------------------------------------------------------------------------------------

// Control for showing static or editable text
class CTextCtrl : public CUICtrl {
public:
	// The handler is called when the text has changed, passing pContext to the handler
	CTextCtrl(CPanel* pPanel, LPCTSTR sTextInit, bool bEditable, TextChangedHandler* textChangedHandler = NULL, void* pContext = NULL);
	~CTextCtrl();

	// Replaces the TextChangedHandler
	void SetTextChangedHandler(TextChangedHandler* textChangedHandler, void* pContext) { m_textChangedHandler = textChangedHandler; m_pContext = pContext; }

	// sets the text of the text control
	void SetText(LPCTSTR sText);
	// gets the text of the text control
	LPCTSTR GetText() { return m_sText; }
	// gets the width of the text in pixels. In case of multiline, the returned size is the singleline size.
	int GetTextLabelWidth() const { return m_textSize.cx; }
	// gets the height of the text in pixels.
	int GetTextLabelHeight() const { return m_textSize.cy; }
	// gets the text rectangle height when using a given width in pixels (also works for multiline)
	int GetTextRectangleHeight(HWND hWnd, int nWidth);
	// gets if the text is editable
	bool IsEditable() const { return m_bEditable; }
	// gets if the text is right aligned in the layout rectangle. If false the text is left aligned.
	bool IsRightAligned() const { return m_bRightAligned; }
	// gets if the text is bold
	bool IsBold() const { return m_bBold; }
	// sets if the text is editable
	void SetEditable(bool bEditable);
	// sets if the text can be multiline
	void SetAllowMultiline(bool bMultiline) { m_bAllowMultiline = bMultiline; }
	// sets the maximal text width in pixels in the edit mode. Ignored when m_bEditable == false
	void SetMaxTextWidth(int nMaxWidth) { m_nMaxTextWidth = nMaxWidth; }
	// Sets this text as right aligned on the right border of the screen (true) or left aligned (default, false)
	void SetRightAligned(bool bValue) { m_bRightAligned = bValue; }
	// Sets if the text is bold or not
	void SetBold(bool bValue);
	// enters the edit mode if the text is editable and visible, returns if entered in edit mode
	bool EnterEditMode();
	// terminates the edit mode and accept the text change if the flag is true. If false, the text change is undone.
	void TerminateEditMode(bool bAcceptNewText);

public:
	virtual CSize GetMinSize() { return m_textSize; }
	virtual void OnScreenScalingChanged(float fFactor);
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

	bool m_highlightOnMouseOver;
private:
	void CreateBoldFont(CDC & dc);
	CSize GetTextRectangle(HWND hWnd, LPCTSTR sText);

	// Subclass procedure for EDIT control
	static LRESULT APIENTRY EditSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	WNDPROC m_OrigEditProc; // saves original window procedure

	CString m_sText;
	CSize m_textSize;
	int m_nMaxTextWidth;
	bool m_bEditable;
	bool m_bRightAligned;
	bool m_bBold;
	bool m_bAllowMultiline;
	CEdit* m_pEdit;
	TextChangedHandler* m_textChangedHandler;
	void* m_pContext;
	HFONT m_hBoldFont;
};

//-------------------------------------------------------------------------------------------------

// Control for showing static text representing a clickable link to an URL
class CURLCtrl : public CTextCtrl {
public:
	CURLCtrl(CPanel* pPanel, LPCTSTR sText, LPCTSTR sURL, bool outlineText, void* pContext = NULL);
	void SetURL(LPCTSTR sURL);
public:
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool MouseCursorCaptured();
	virtual void Draw(CDC & dc, CRect position, bool bBlack);
private:
	CString m_sURL;
	bool m_handCursorSet;
	bool m_outlineText;

	void NavigateToURL();
};

//-------------------------------------------------------------------------------------------------

// Control for showing a button
class CButtonCtrl : public CUICtrl {
public:
	// Text button: The handler is called when the button has been pressed, passing pContext and nParameter to the handler
	CButtonCtrl(CPanel* pPanel, LPCTSTR sButtonText, ButtonPressedHandler* buttonPressedHandler = NULL, void* pContext = NULL, int nParameter = 0);
	// User painted button: The buttonPressedHandler is called when the button has been pressed, passing pContext and nParameter to the handler.
	// Painting is done with the paintHandler, passing pPaintContext to the handler.
	CButtonCtrl(CPanel* pPanel, PaintHandler* paintHandler, ButtonPressedHandler* buttonPressedHandler = NULL, void* pPaintContext = NULL, void* pContext = NULL, int nParameter = 0);

	// Replaces the ButtonPressedHandler
	void SetButtonPressedHandler(ButtonPressedHandler* buttonPressedHandler, void* pContext, int nParameter = 0, bool bActive = false) { 
		m_buttonPressedHandler = buttonPressedHandler; 
		m_pContext = pContext; 
		m_nParameter = nParameter;
		SetActive(bActive); }

	// gets the width of the button text in pixels
	int GetTextLabelWidth() const { return m_textSize.cx; }

	// Sets if the button is active (in 'pressed' state)
	void SetActive(bool bActive);

	bool IsActive() const { return m_bActive; }
	// extends the active area of the button over the normal position
	void SetExtendedActiveArea(CRect rect) { m_extendedArea = rect; }

	bool IsUserPaintButton() { return m_paintHandler != NULL; }
	// Changes the text of a text button
	void SetText(LPCTSTR sText);
	// Text button having a text like 16:9: The numbers move to the place of the other one, 0 is the start and 1 the end of the movement.
	// The text must already be the new one.
	void SetSwapProgress(double dProgress);
	// Modern style only: Sets a text label shown on the right side of the icon of a user painted button
	void SetLabel(LPCTSTR sLabel);
	// Modern style only: Shows the label below the icon
	void SetLabelBelow(bool bLabelBelow) { m_bLabelBelow = bLabelBelow; }
	// Modern style only: Paints the button as one of the choices of a segmented control, the panel must paint the background of the segmented control
	void SetSegment(bool bSegment) { m_bSegment = bSegment; }
	// Paints a text button without border and in a less prominent color
	void SetFlat(bool bFlat) { m_bFlat = bFlat; }
	// Fills the button with a soft color, to make it more visible than its neighbors
	void SetSoft(bool bSoft) { m_bSoft = bSoft; }
	// Icon on a gray circle
	void SetRound(bool bRound) { m_bRound = bRound; }
	// Shows a border also for a button with an icon
	void SetOutlined(bool bOutlined) { m_bOutlined = bOutlined; }
	// The handler is called when the mouse button is pressed on this button and when it is released, IsPressed() is then the new state
	void SetHoldHandler(ButtonPressedHandler* holdHandler) { m_holdHandler = holdHandler; }
	bool IsPressed() const { return m_bDragging; }
	bool IsGrayed() const { return m_bGrayed; }
	// Modern style only: Paints the button in the accent color to mark the main action of the panel
	void SetPrimary(bool bPrimary) { m_bPrimary = bPrimary; }
	// Modern style only: Paints the button grayed. The button handler is still called when the button is clicked.
	void SetGrayed(bool bGrayed);
	// For a text button that is not on a panel but directly on the background around the image
	void SetBackground(COLORREF backColor, COLORREF textColor) { m_backColor = backColor; m_backTextColor = textColor; }

	// Sets the dimming factor for the button background, 0 for no dimming 1.0 for blackness
	void SetDimmingFactor(float factor) { m_dimmingFactor = factor; }

public:
	virtual CSize GetMinSize();
	virtual void OnScreenScalingChanged(float fFactor);
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);

protected:
	virtual void PreDraw(CDC & dc, CRect position);
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

private:
	CString m_sText;
	CSize m_textSize;
	CString m_sLabel;
	bool m_bPrimary;
	COLORREF m_backColor, m_backTextColor;
	bool m_bGrayed;
	bool m_bLabelBelow;
	bool m_bSegment;
	bool m_bFlat;
	bool m_bSoft;
	bool m_bRound;
	bool m_bOutlined;
	ButtonPressedHandler* m_holdHandler;
	float m_dimmingFactor;
	double m_dSwapProgress;

	void DrawModern(CDC & dc, CRect position);
	void DrawSwappedText(CDC & dc, const CRect& position);
	bool m_bDragging;
	bool m_bActive;
	CRect m_extendedArea;
	ButtonPressedHandler* m_buttonPressedHandler;
	void* m_pContext;
	int m_nParameter;
	PaintHandler* m_paintHandler;
	void* m_pPaintContext;
};

//-------------------------------------------------------------------------------------------------

// Slider control allowing to select a value in a numeric range [a, b]
class CSliderDouble : public CUICtrl {
public:
	// Format to display the value, must contain one placeholder for a double. The default is %.2f.
	void SetValueFormat(LPCTSTR sFormat);

	// The value is shown as -100 to +100 (or 0 to 100 if the default is the smallest value), 0 is the default value
	void SetPercent() { m_bPercent = true; }
	// Another value that is always set to the value of the slider multiplied by the given factor
	void SetLinkedValue(double* pdValue, double dFactor) { m_pLinkedValue = pdValue; m_dLinkFactor = dFactor; }
	// The flag enables two values. It is set as soon as one of them is not zero, while it is not set the slider shows zero.
	void SetAutoEnable(bool* pbEnable, double* pdOtherValue) { m_pAutoEnable = pbEnable; m_pOtherValue = pdOtherValue; }

	// The selected/changed value is pdValue, pdEnable represents a check box allowing to enable the slider
	// pdEnable can be NULL, making this check-box invisible (the slider is then always enabled)
	CSliderDouble(CPanel* pPanel, LPCTSTR sName, int nSliderLen, double* pdValue, bool* pbEnable,
		double dMin, double dMax, double dDefaultValue, bool bAllowPreviewAndReset, bool bLogarithmic, bool bInvert);

	// Gets pointer to controlled double value
	double* GetValuePtr() { return m_pValue; }
	int GetNameLabelWidth() const { return m_nNameWidth; }

	// A stacked slider has the name and the value on a line of its own, above a slider using the full width of the control.
	// It has no check box, the slider is only disabled if pdEnable is false. This is only supported by the modern style.
	void SetStacked(bool bStacked) { m_bStacked = bStacked; }

	// Name, slider and value are on one line, in columns of the given widths. The slider uses the remaining width.
	// Some space can be kept free at the right side for another control on the same line.
	void SetInline(int nNameWidth, int nValueWidth, int nFreeWidth = 0) { m_nInlineNameWidth = nNameWidth; m_nInlineValueWidth = nValueWidth; m_nInlineFreeWidth = nFreeWidth; }

	// If the value is not the default value
	bool IsChanged() const;
	void SetToDefault();

public:
	virtual CSize GetMinSize();
	virtual void OnScreenScalingChanged(float fFactor);
	void SetSliderLen(int nSliderLen) { m_nSliderLen = nSliderLen; }
	// Changes a slider with percents by the given number of percents if the point is on the slider, its name or its value.
	// Returns if the point is on this slider.
	bool OnMouseWheel(CPoint mousePos, int nPercents);
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual void OnPaint(CDC & dc, const CPoint& offset);

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

private:
	CString m_sName;
	int m_nSliderStart, m_nSliderLen, m_nSliderHeight;
	CString m_sValueFormat;
	double* m_pValue;
	bool* m_pEnable;
	double m_dMin, m_dMax;
	double m_dDefaultValue;
	double m_dSavedValue;
	CRect m_sliderRect;
	CRect m_checkRect;
	CRect m_checkRectFull;
	int m_nNumberWidth;
	int m_nCheckHeight;
	void CalculateTextSizes();
	int m_nNameWidth;
	CSize m_textSize;
	bool m_bLogarithmic;
	int m_nSign;
	bool m_bDragging;
	bool m_bNumberClicked;
	bool m_bHighlight;
	bool m_bHighlightCheck;
	bool m_bHighlightNumber;
	bool m_bHighlightRow;
	bool m_bAllowPreviewAndReset;
	bool m_bStacked;
	int m_nInlineNameWidth, m_nInlineValueWidth, m_nInlineFreeWidth;
	bool m_bPercent;
	double* m_pLinkedValue;
	double m_dLinkFactor;
	bool* m_pAutoEnable;
	double* m_pOtherValue;

	double Value() const { return (m_pAutoEnable != NULL && !*m_pAutoEnable) ? 0.0 : *m_pValue; }
	int GetPercent(double dSliderValue) const;
	double PercentToValue(int nPercent) const;
	void DrawModern(CDC & dc, CRect position);
	void DrawModernTrack(CDC & dc, int nYMid, bool bEnabled);
	CString GetValueText();
	CRect GetNumberRect();
	CRect GetRowRect();
	void InvalidateSlider();
	void SetValue(double dValue);
	int ValueToSliderPos(double dValue, int nSliderStart, int nSliderEnd);
	double SliderPosToValue(int nSliderPos, int nSliderStart, int nSliderEnd);
};
