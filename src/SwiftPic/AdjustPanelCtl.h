#pragma once

#include "PanelController.h"
#include "ProcessParams.h"

class CAdjustPanel;
class CImageProcessingParams;

// Implements functionality of the panel to adjust the image, docked at the right side of the window.
// The image is shown in the remaining part of the window.
class CAdjustPanelCtl : public CPanelController
{
public:
	// The given image processing parameters are modified by this panel, the same applies to the given boolean values
	CAdjustPanelCtl(CMainDlg* pMainDlg, CImageProcessingParams* pParams, bool* pEnableLDC, bool* pEnableContrastCorr);
	virtual ~CAdjustPanelCtl();

	virtual float DimFactor() { return 0.0f; }

	// The open panel is hidden temporarily when a modal panel is shown, during slideshows and when the window is too narrow
	virtual bool IsVisible();
	virtual bool IsActive() { return IsVisible(); }

	virtual void SetVisible(bool bVisible) { SetOpen(bVisible); }
	virtual void SetActive(bool bActive) {}

	bool IsOpen() { return m_bOpen; }
	void SetOpen(bool bOpen);

	// Width of the panel in pixels
	int Width();
	// Width that the panel occupies currently, zero if not visible
	int DockedWidth() { return IsVisible() ? Width() : 0; }
	// Width that the panel would occupy if the window was wide enough
	int RequestedWidth() { return IsRequested() ? Width() : 0; }

	virtual void AfterNewImageLoaded();
	virtual void OnPrePaintMainDlg(HDC hPaintDC);

	bool IsPointInPanel(CPoint pt);
	// Only to be called if the mouse is over the panel
	// Changes the slider below the mouse, scrolls the panel if there is none. Returns true if a slider is below the mouse.
	bool OnMouseWheel(int nDelta, CPoint mousePos, bool bLargeSteps);

private:
	const CImageProcessingParams* m_pParams;
	bool m_bOpen;
	DWORD m_nLastScrollTime; // when the panel was scrolled with the mouse wheel, 0 for never
	int m_nWheelRest; // of touchpads and fine wheels that send less than a full step
	CAdjustPanel* m_pAdjustPanel;

	bool IsRequested();
	void UpdateControls();

	static void OnCommand(void* pContext, int nParameter);
};
