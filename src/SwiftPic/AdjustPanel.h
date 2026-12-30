#pragma once

#include "Panel.h"
#include <vector>

class CImageProcessingParams;
class CAdjustPanel;
class CHistogram;

// Row on the adjust panel that can be clicked: Switch, button or link
class CAdjustRowCtrl : public CUICtrl {
public:
	enum EKind {
		Row_Switch,
		Row_Button,
		Row_Link
	};
	typedef void RowClickedHandler(void* pContext, int nParameter);

	CAdjustRowCtrl(CPanel* pPanel, EKind eKind, LPCTSTR sText);

	void SetClickHandler(RowClickedHandler* handler, void* pContext, int nParameter);
	void SetOn(bool bOn) { m_bOn = bOn; }
	void SetEnabled(bool bEnabled) { m_bEnabled = bEnabled; }
	// Shortcut shown in gray after the text
	void SetHint(LPCTSTR sHint) { m_sHint = sHint; }

	virtual CSize GetMinSize();
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

private:
	EKind m_eKind;
	CString m_sText;
	CString m_sHint;
	bool m_bOn;
	bool m_bEnabled;
	bool m_bPressed;
	RowClickedHandler* m_clickHandler;
	void* m_pContext;
	int m_nParameter;
};

// Scroll bar of the adjust panel, only shown if the panel content is higher than the window
class CAdjustScrollBar : public CUICtrl {
public:
	CAdjustScrollBar(CAdjustPanel* pPanel);

	virtual CSize GetMinSize() { return CSize(0, 0); }
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

private:
	CAdjustPanel* m_pAdjustPanel;
	bool m_bDragging;
	int m_nDragStartY;
	int m_nScrollAtDragStart;
};

// Button that sets a slider to its default value, only shown if the slider has another value
class CSliderResetButton : public CUICtrl {
public:
	CSliderResetButton(CPanel* pPanel, CSliderDouble* pSlider) : CUICtrl(pPanel), m_pSlider(pSlider), m_bPressed(false) {}

	virtual CSize GetMinSize() { return CSize(0, 0); }
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);

protected:
	virtual void Draw(CDC & dc, CRect position, bool bBlack);

private:
	CSliderDouble* m_pSlider;
	bool m_bPressed;
};

// Panel docked at the right side of the window with all sliders to adjust the image.
class CAdjustPanel : public CPanel {
public:
	enum {
		// controls of the header, not scrolled
		ID_scrollBar,
		// scrolled controls
		ID_btnAutoCorrection,
		ID_slBrightness,
		ID_slContrast,
		ID_slHighlights,
		ID_slShadows,
		ID_slSaturation,
		ID_slTemperature,
		ID_slTint,
		ID_slSharpen,
		ID_lnkZoom100,
		// button beside a slider: this number plus the ID of the slider
		ID_btnResetSlider = 100,
	};

	// The sliders modify the given parameters
	CAdjustPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CImageProcessingParams* pParams, bool* pEnableLDC, bool* pEnableContrastCorr);

	// Copies the values of the histogram shown on top of the panel
	void SetHistogram(const CHistogram* pHistogram);

	// Shows the hint that sharpness can only be judged in original size
	void SetShowZoomHint(bool bShow) { m_bShowZoomHint = bShow; }

	virtual CRect PanelRect();
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual void OnPaint(CDC & dc, const CPoint& offset);
	virtual void RequestRepositioning() {}

	// Width of the panel in pixels
	int Width() const { return m_nWidth; }

	CAdjustRowCtrl* GetRow(int nID) { return GetControl<CAdjustRowCtrl*>(nID); }

	// Scrolls the content, returns false if there is nothing to scroll
	bool SetScrollPos(int nScrollPos);
	int GetScrollPos() const { return m_nScrollPos; }
	int GetVisibleHeight();
	// Changes the slider below the mouse, returns false if there is none
	bool OnMouseWheel(CPoint mousePos, int nPercents);
	int GetContentHeight() const { return m_nContentHeight; }

	// Releases the mouse if it is captured by a control
	void CancelMouseCapture() { if (m_pCtrlCaptureMouse != NULL) ReleaseMouse(m_pCtrlCaptureMouse); }

protected:
	virtual void RepositionAll();
	virtual void OnDPIScaleChanged();
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedRight; }

private:
	struct CCaption {
		CRect Rect;
		CString Text;
	};

	int m_nWidth;
	int m_nScrollPos;
	int m_nContentHeight;
	bool m_bShowZoomHint;
	std::vector<int> m_histogram;
	CRect m_histogramRect;
	std::vector<CCaption> m_captions;

	int Scale(int nValue) const { return (int)(nValue * m_fDPIScale + 0.5f); }
	bool IsFixedControl(int nID) const { return nID == ID_scrollBar; } // not scrolled
	CRect ContentRect();
	void AddRow(int nID, CAdjustRowCtrl::EKind eKind, LPCTSTR sText);
	void AddInlineSlider(int nID, LPCTSTR sName, double* pdValue, bool* pbEnable, double dMin, double dMax, double dDefaultValue,
		bool bLogarithmic = false, bool bInvert = false);

};
