#pragma once

#include "PanelController.h"

#include "NavigationPanel.h"

// Implements functionality of the navigation panel
class CNavigationPanelCtl : public CPanelController
{
public:
	// Sets the pFullScreenMode when corresponding button is pressed
	CNavigationPanelCtl(CMainDlg* pMainDlg, CPanel* pImageProcPanel, bool* pFullScreenMode);
	virtual ~CNavigationPanelCtl();

	// Current blending factor with background, 1 -> fully visible, 0 -> invisible
	float CurrentBlendingFactor() { return m_fCurrentBlendingFactorNavPanel; }

	virtual bool BlendPanel() { return !m_bMouseInNavPanel; }
	virtual float DimFactor() { return 0.0f; }

	void AdjustMaximalWidth(int nMaxWidth);
	// Bar at the bottom of the window, always visible, else the panel lies over the image and disappears after some time
	void SetDocked(bool bDocked);

	virtual bool IsVisible();
	virtual void OnPrePaintMainDlg(HDC hPaintDC);
	virtual bool IsActive() { return m_bEnabled; }

	virtual void SetVisible(bool bVisible) {} // not possible
	virtual void SetActive(bool bActive);

	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool OnTimer(int nTimerId);

	// Starts blending in or out (bFadeOut parameter) the navigation panel
	void StartNavPanelAnimation(bool bFadeOut, bool bFast);
	// Immediately terminates any ongoing animation of the navigation panel
	void EndNavPanelAnimation();
	// Hides the navigation panel temporarily (invisible) - the panel remains active however
	void HideNavPanelTemporary(bool bForce = false);
	// Shows the navigation panel when it is blended out (CurrentBlendingFactor zero)
	void ShowNavPanelTemporary();
	// Gets managed panel containing the buttons
	CNavigationPanel* GetNavPanel() { return m_pNavPanel; }

	// Sets the button to active state, does nothing if there is no such button. The button ID is one of the IDs in CNavigationPanel.
	void SetButtonActive(int nButtonID, bool bActive);

	// Gets the command ID of the file deletion command according to the INI file setting
	static int GetDeleteCommandId();
	// The toolbar is available with all its buttons

private:
	bool m_bEnabled;
	CNavigationPanel* m_pNavPanel;
	bool m_bMouseInNavPanel;
	int m_nMouseX, m_nMouseY;

	// navigation panel animation
	bool m_bInNavPanelAnimation;
	bool m_bFadeOut;
	float m_fCurrentBlendingFactorNavPanel;
	int m_nBlendInNavPanelCountdown;
	CDC* m_pMemDCAnimation;
	HBITMAP m_hOffScreenBitmapAnimation;
	CSize m_sizeAnimation; // size of the off screen bitmap

	void SetMouseInNavPanel(bool value);
	bool CheckMouseInNavPanel(int nX, int nY);
	void DoNavPanelAnimation();
	static void OnHoldAnimation(void* pContext, int nParameter, CButtonCtrl & sender);
	static CString GetToolbarText(void* pContext, CNavigationPanel::EToolbarText eText);
	void StartNavPanelTimer(int nMilliseconds);
	void MoveMouseCursorToButton(CButtonCtrl & sender, const CRect & oldRect);

	static void OnEdit(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnGotoImage(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnToggleZoomFit(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnToggleWindowMode(void* pContext, int nParameter, CButtonCtrl & sender);
};