#pragma once

#include "PanelController.h"

class CModeBarPanel;

// Controls the tabs above and the buttons below the side panel that are shown when adjusting, cropping or annotating
// the image and allow to switch between these modes. Only used by the modern style.
class CModeBarCtl : public CPanelController
{
public:
	enum EMode {
		Mode_View,
		Mode_Adjust,
		Mode_Crop,
		Mode_Annotate,
		Mode_Info // not an edit mode, the panel shows information about the image
	};

	CModeBarCtl(CMainDlg* pMainDlg);
	virtual ~CModeBarCtl();

	virtual float DimFactor() { return 0.0f; }

	// The visibility only depends on the current mode
	virtual bool IsVisible();
	virtual bool IsActive() { return IsVisible(); }
	virtual void SetVisible(bool bVisible) {}
	virtual void SetActive(bool bActive) {}

	virtual void OnPrePaintMainDlg(HDC hPaintDC);


	EMode GetMode();

	// True when adjusting, cropping or annotating
	bool IsEditing() { EMode eMode = GetMode(); return eMode != Mode_View && eMode != Mode_Info; }

	// Replaces the original file with the edited image after asking, does nothing if the image has not been changed
	void Overwrite() { DoOverwrite(true); }

	// Asks to save the changes if the image has unsaved changes. Returns false if the user wants to stay at the image.
	bool QueryUnsavedChanges();

	// Leaves the current mode and starts the new mode. The user can cancel leaving the annotation mode, returns false in this case.
	// Does nothing if the mode is already active.
	bool SwitchTo(EMode eMode);

	bool IsPointInPanel(CPoint pt);

	// The buttons at the bottom need their own controller, both controllers must be added to the panel manager
	CPanelController* GetFooterCtl() { return m_pFooterCtl; }

	// Undo or redo of the last step in the current mode, this can be a step that was made in another mode
	bool CanUndo(bool bRedo);
	void Undo(bool bRedo);
	void InvalidateButtons(); // to be called when a change can be undone now

	// Enters the mode that has been used last, does nothing if already in an edit mode
	void EnterLastMode();

	// Leaves the current mode, a frame that has not been applied in crop mode is discarded
	void SwitchToView();

	// Repaints the main window immediately, a running animation must not paint over an old layout.
	// Does nothing while switching between two modes, this avoids flickering.
	void UpdateMainWindow();

	// Edits, a crop frame or annotations that are not saved
	bool IsAskingToSave() { return m_bAskingToSave; }
	bool HasUnsavedChanges();

	// Animations cannot be edited, only a single frame could be saved
	bool IsEditingAllowed();
	void ShowEditingNotAllowed();
	CString GetNotEditableText(); // the reason, empty if the image can be edited

	// To be called when another image is shown: replaces the edit mode by the information while an animation is shown
	void AfterImageChanged();

private:
	CModeBarPanel* m_pModeBarPanel;
	CModeBarPanel* m_pFooterPanel;
	CPanelController* m_pFooterCtl; // owned by the panel manager
	EMode m_eLastMode;
	bool m_bBackToEditing; // the edit mode is used again for the next image that can be edited
	bool LeaveMode(EMode eOldMode); // returns false if the user wants to stay
	void EnterMode(EMode eMode);
	void SetInfoVisible(bool bVisible);

	bool m_bToView; // leaving the edit modes with the close button or Esc
	int m_nSwitching; // larger than zero while switching between modes

	void Reset();
	void Copy();
	void Save();
	bool CanOverwrite();
	bool IsModified();
	bool DoOverwrite(bool bAsk); // returns true if the file has been saved
	bool SaveAs();
	bool m_bAskingToSave;

	static void OnButton(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnCompare(void* pContext, int nParameter, CButtonCtrl & sender);
};
