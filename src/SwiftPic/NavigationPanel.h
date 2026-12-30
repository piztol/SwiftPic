#pragma once

#include "Panel.h"

class CKeyMap;

// Navigation panel containing buttons for quick access to most important commands (e.g. next, previous).
class CNavigationPanel : public CPanel {
public:
	// IDs of the controls on this panel
	enum {
		ID_btnPrev,
		ID_btnNext,
		ID_btnDelete,
		ID_btnFitToScreen,
		ID_btnWindowMode,
		ID_btnShowInfo,
		ID_btnZoomOut,
		ID_btnZoomValue,
		ID_btnZoomIn,
		ID_btnEdit,
		ID_btnMore,
		ID_btnCounter,
		ID_btnThumbnails,
		ID_btnAnimation,
		ID_btnUpdate
	};

	// Provides the text for the image counter and the zoom factor, and the state of an animated image: "playing", "paused" or empty if there is none.
	// Text_Thumbnails is empty if the strip with the thumbnails cannot be shown now
	// Text_NotEditable is the reason why the image cannot be edited, empty if it can
	// Text_Update is the text on the button for a new version, empty if there is none
	enum EToolbarText { Text_Counter, Text_Zoom, Text_Animation, Text_Thumbnails, Text_Update, Text_NotEditable };
	typedef CString ToolbarTextProvider(void* pContext, EToolbarText eText);
public:
	// The panel is on the given window above the image processing panel
	CNavigationPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pImageProcPanel, CKeyMap* keyMap, bool* pFullScreenMode,
		DecisionMethod* isCurrentImageFitToScreen, void* pDecisionMethodParam);

	// Shows the current shortcuts in the tooltips

	CButtonCtrl* GetBtnThumbnails() { return GetControl<CButtonCtrl*>(ID_btnThumbnails); }
	CButtonCtrl* GetBtnPrev() { return GetControl<CButtonCtrl*>(ID_btnPrev); }
	CButtonCtrl* GetBtnNext() { return GetControl<CButtonCtrl*>(ID_btnNext); }
	CButtonCtrl* GetBtnDelete() { return GetControl<CButtonCtrl*>(ID_btnDelete); }
	CButtonCtrl* GetBtnFitToScreen() { return GetControl<CButtonCtrl*>(ID_btnFitToScreen); }
	CButtonCtrl* GetBtnWindowMode() { return GetControl<CButtonCtrl*>(ID_btnWindowMode); }
	CButtonCtrl* GetBtnShowInfo() { return GetControl<CButtonCtrl*>(ID_btnShowInfo); }

	// The getters return NULL if the button does not exist (deletion can be disabled).
	CButtonCtrl* GetBtnZoomOut() { return GetControl<CButtonCtrl*>(ID_btnZoomOut); }
	CButtonCtrl* GetBtnZoomValue() { return GetControl<CButtonCtrl*>(ID_btnZoomValue); }
	CButtonCtrl* GetBtnZoomIn() { return GetControl<CButtonCtrl*>(ID_btnZoomIn); }
	CButtonCtrl* GetBtnEdit() { return GetControl<CButtonCtrl*>(ID_btnEdit); }
	CButtonCtrl* GetBtnCounter() { return GetControl<CButtonCtrl*>(ID_btnCounter); }
	CButtonCtrl* GetBtnAnimation() { return GetControl<CButtonCtrl*>(ID_btnAnimation); }
	CButtonCtrl* GetBtnUpdate() { return GetControl<CButtonCtrl*>(ID_btnUpdate); }
	CButtonCtrl* GetBtnMore() { return GetControl<CButtonCtrl*>(ID_btnMore); }

	void SetToolbarTextProvider(ToolbarTextProvider* pProvider, void* pContext) { m_pTextProvider = pProvider; m_pTextContext = pContext; }

	virtual void OnPaint(CDC & dc, const CPoint& offset);
	virtual CRect PanelRect();
	virtual void RequestRepositioning();

	bool AdjustMaximalWidth(int nMaxWidth); // return if the width has been adjusted

	// The panel is a bar at the bottom of the window using the whole width, else it floats over the image
	bool SetDocked(bool bDocked); // returns if this has been changed
	bool IsDocked() const { return m_bDocked; }
	// Height of the bar
	int GetBarHeight() const;

protected:
	virtual void RepositionAll();
	virtual void OnDPIScaleChanged();
	virtual UITheme::EPanelShape GetShape() { return m_bDocked ? UITheme::Shape_DockedBottom : UITheme::Shape_Floating; }

private:
	// Painting handlers for the buttons
	static void PaintPrevBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintNextBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintDeleteBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintZoomFitToggleBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintWindowModeBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintCounterBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintAnimationBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintInfoBtn(void* pContext, const CRect& rect, CDC& dc);

	static LPCTSTR WindowModeTooltip(void* pContext);
	static LPCTSTR ZoomFitToggleTooltip(void* pContext);
	static LPCTSTR AnimationTooltip(void* pContext);
	static LPCTSTR EditTooltip(void* pContext);

	// Tooltip of a button showing the shortcut of the command
	struct ButtonTooltip {
		int ID; // control ID
		LPCTSTR Text;
		int Command;
	};
	std::vector<ButtonTooltip> m_tooltips;

	CString GetTooltip(int nID, LPCTSTR sTooltip, int nCommand);
	CString GetTooltip(CKeyMap* keyMap, LPCTSTR tooltip, int command);
	int GetDeleteCommand();
	void AddGap(int nID, int nGap);
	void SetScaledWidth(float fScale);

	// Implementation of modern style
	struct ToolbarItem {
		int ID; // control ID, -1 for a separator, -2 for the image counter
		int HideOrder; // Items with higher values are removed first if there is not enough space, 0 is never removed
		CString Label; // shown right of the icon if there is enough space
		CRect Rect; // relative to top, left position of the panel
		bool Shown;
	};
	void CreateModernToolbar();
	void AddToolbarItem(int nID, int nHideOrder, LPCTSTR sLabel = NULL);
	void LayoutModernToolbar();
	void AlignToBar(int nUsedWidth);
	CString GetToolbarText(EToolbarText eText);
	static void PaintZoomValueBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintIconBtn(void* pContext, const CRect& rect, CDC& dc);

	std::vector<ToolbarItem> m_items;
	int m_nMaxWidth;
	int m_nCounterDigits;
	bool m_bDocked;
	int m_nControlsLeft; // left side of the panel when the controls were positioned
	bool m_bHasThumbnails;
	CString m_sUpdateText;
	bool m_bHasAnimation; // the button to pause replaces the button to edit
	ToolbarTextProvider* m_pTextProvider;
	void* m_pTextContext;

	CKeyMap* m_keyMap;
	bool* m_pFullScreenMode;
	DecisionMethod* m_isCurrentImageFitToScreen;
	void* m_pDecisionMethodParam;
	CPanel* m_pImageProcPanel;
	CRect m_clientRect;
	int m_nWidth, m_nHeight;
	int m_nBorder;
	int m_nGap;
	int m_nOptimalWidth;
	float m_fAdditionalScale;
};
