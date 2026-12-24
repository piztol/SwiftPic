#pragma once

#include "Panel.h"

// Panel at the right side of the window in crop mode: Aspect ratio, angle to straighten the image and buttons to transform the image
class CCropPanel : public CPanel {
public:
	enum {
		// aspect ratios, in the order as shown
		ID_btnRatioFree,
		ID_btnRatioImage,
		ID_btnRatio1_1,
		ID_btnRatio4_3,
		ID_btnRatio3_2,
		ID_btnRatio16_9,
		ID_btnRatio5_4,
		ID_btnRatioMore,
		ID_slAngle,
		ID_btnRotateLeft,
		ID_btnRotateRight,
		ID_btnMirrorH,
		ID_btnMirrorV,
		ID_btnPerspective,
		ID_btnResize,
		ID_btnApply,
		NUM_CONTROLS
	};

	// pdAngle: Angle in degrees, changed by the slider of this panel
	CCropPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, double* pdAngle);

	CButtonCtrl* GetButton(int nID) { return GetControl<CButtonCtrl*>(nID); }

	// Marks the button for the ratio as selected. If it is the button for more ratios, the given text is shown on this button.
	void SetRatio(int nButtonID, LPCTSTR sText);
	void SetSizeText(LPCTSTR sText) { m_sSize = sText; }

	void CancelMouseCapture() { if (m_pCtrlCaptureMouse != NULL) ReleaseMouse(m_pCtrlCaptureMouse); }

	virtual CRect PanelRect();
	virtual void RequestRepositioning() { if (m_controls.size() == NUM_CONTROLS) RepositionAll(); } // may be called when creating the controls
	virtual void OnPaint(CDC & dc, const CPoint& offset);
protected:
	virtual void RepositionAll();
	virtual void OnDPIScaleChanged();
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedRight; }

private:
	struct Caption {
		CRect Rect; // relative to the panel
		CString Text;
	};

	CString m_sSize;
	CString m_labels[NUM_CONTROLS]; // short texts on the buttons
	std::vector<Caption> m_captions;
	bool m_bCompact; // not enough space for the labels
	CSize m_size; // size of the panel, depends on the height of the window
	bool m_bLayoutValid;
	CPoint m_origin; // position of the panel that was used to set the positions of the controls

	void CalculateLayout();

	static void PaintIconBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the icon
};
