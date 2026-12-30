#pragma once

#include "PanelController.h"
#include "AnnotationPanel.h"
#include "AnnotationModel.h"

class CJPEGImage;

// Implements the annotation mode. As long as this (modal) panel is visible, the user can draw annotations on the current image.
// The annotations only exist in this mode, the image and the image file are not changed until the annotations are
// - applied to the image in memory, or
// - saved together with the image to a file selected by the user.
class CAnnotationPanelCtl : public CPanelController
{
public:
	CAnnotationPanelCtl(CMainDlg* pMainDlg, CPanel* pImageProcPanel);
	virtual ~CAnnotationPanelCtl();

	virtual float DimFactor() { return 0.0f; }

	virtual bool IsVisible() { return m_bVisible; }
	virtual bool IsActive() { return m_bVisible; }

	// Does not ask to save the annotations, use QueryLeave() before
	virtual void SetVisible(bool bVisible);
	virtual void SetActive(bool bActive) { SetVisible(bActive); }

	virtual void CancelModalPanel() { SetVisible(false); }

	virtual void AfterNewImageLoaded();

	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool MouseCursorCaptured();
	bool OnMouseWheel(int nDelta); // changes the size of the selected annotation, returns false if none is selected
	virtual bool OnKeyDown(unsigned int nVirtualKey, bool bShift, bool bAlt, bool bCtrl);

	// If there are unsaved annotations, asks the user to save them.
	// Returns false if the user cancelled and the annotation mode must not be left. Returns true if panel not visible.
	bool QueryLeave();
	bool HasUnsavedAnnotations() { return m_bVisible && (IsEditingText() || m_model.HasUnsavedAnnotations()); }

	// Called by the main dialog when painting. Returns a DIB containing the image section plus the annotations.
	// The returned DIB is owned by this class and only valid until the next call. The passed DIB is not modified.
	// fullSize: Virtual size of the zoomed image, clippedSize: Size of the DIB, offsetsInImage: Position of the DIB in the zoomed image
	// dibStart: Position of the DIB on the screen (in client coordinates)
	void* GetDIBWithAnnotations(void* pDIB, CSize fullSize, CSize clippedSize, CPoint offsetsInImage, CPoint dibStart);

	// Called when the file of the current image was changed on disk. Must not be reloaded while annotating, is done after leaving.
	void OnFileChangedOnDisk() { m_bReloadRequired = true; }

	// Commands of the panel, also used by the bar at the top of the window
	void Undo();
	void Redo();
	void Reset(); // removes all annotations, can be undone
	void UndoImage(bool bRedo); // for changes made before annotating
	void DeleteSelected();
	void Copy(); // the image, and the selected annotation for Paste()
	void Paste(); // adds the annotation that was copied last
	bool Save();
	// For overwriting the original file: ends a text input and returns the annotations to draw into the file
	const Annotations::AnnotationList* PrepareOverwrite() { EndTextEdit(true); return &(m_model.GetAnnotations()); }
	void SetSaved() { m_model.SetSaved(); }
	void Apply();

	// Colors of the field for the label, NULL if it is another control
	HBRUSH OnCtlColorEdit(HDC hDC, HWND hWnd);

	// The text cursor, painted last
	void PaintCaret(HDC hDC);
	void Close();

	bool CanUndo() { return m_model.CanUndo(); }
	bool CanRedo() { return m_model.CanRedo(); }
	bool HasAnnotations() { return !m_model.IsEmpty(); }
	bool IsTextEntered() { return IsEditingText() && !m_shownText.text.empty(); } // not yet accepted

	// Height that is reserved for the panel at the bottom of the window, zero if not visible or not docked

	bool IsPointInPanel(CPoint pt) { return IsVisible() && PanelRect().PtInRect(pt); }

private:
	enum EDragMode {
		DRAG_None,
		DRAG_Draw,
		DRAG_Move,
		DRAG_Handle
	};

	CAnnotationPanel* m_pAnnotationPanel;
	bool m_bVisible;
	bool m_bOldShowNavPanel;
	bool m_bReloadRequired;

	Annotations::Model m_model;
	int m_nSelected; // index of selected annotation, -1 if none
	Annotations::AnnotationPtr m_pCopied; // NULL if none

	// Current drawing settings
	CAnnotationPanel::ETool m_eTool;
	int m_nColorIndex;
	int m_nWidthIndex;
	bool m_bFill;
	bool m_bFillText;
	bool m_bHighlighterBox;
	int m_nTextSizeIndex;
	int m_nLabelSizeIndex; // same sizes as for texts
	Annotations::ELineStyle m_eLineStyle;
	Annotations::EArrowKind m_eArrowKind;
	std::wstring m_sLabel; // of the next arrow
	CString m_sFontName;

	// Drawing or changing an annotation with the mouse. The annotation is added to the model at the end of the operation.
	EDragMode m_eDragMode;
	Annotations::Annotation m_dragged;
	Annotations::Annotation m_dragOriginal; // state before moving
	Annotations::Point m_dragStart;
	CPoint m_dragStartScreen;
	bool m_bDragMoved;
	int m_nDraggedHandle;
	bool m_bClickThrough; // clicking without moving draws on top of the annotation instead of selecting it
	int m_nBelowClickThrough; // the annotation on which the last click has added something, else -1
	bool m_bHoverDelete; // the mouse is on the delete button
	bool m_bDeletedByClick; // by the last click
	CRect m_imageRect; // visible part of the image, in client coordinates

	// Similar changes one after the other are one step to undo
	enum EMergeKind {
		MERGE_None,
		MERGE_Keys,
		MERGE_Wheel,
		MERGE_Label
	};
	EMergeKind m_eMergeKind; // of the last change
	int m_nMergeState; // state of the model after this change
	DWORD m_nMergeTime;
	int m_nWheelDelta; // not yet used

	// Transformation from image to screen as of last painting
	double m_dOriginX, m_dOriginY;
	double m_dScaleX, m_dScaleY;

	void* m_pDIB; // DIB with annotations
	size_t m_nDIBSize;

	// In-place text editing
	CEdit m_edit;
	WNDPROC m_origEditProc;
	Annotations::Annotation m_editedText;
	int m_nEditedIndex; // index of annotation that is edited, -1 for new text
	// The edit control is invisible, it only handles the keyboard and the input method. The text is drawn like all other texts.
	std::wstring m_sTextBeforeEdit;
	std::wstring m_sComposition; // not yet confirmed by the input method
	Annotations::Annotation m_shownText; // m_editedText including m_sComposition
	int m_nSelStart, m_nSelEnd; // selection in the edited text
	int m_nSelAnchor; // where selecting with the mouse has started, -1 if not selecting
	bool m_bCaretShown; // the caret is blinking
	CRect m_caretRect;
	bool m_bEditedChanged; // color, font, size or background

	// Field for the label of a dimension arrow
	CEdit m_labelEdit;
	WNDPROC m_origLabelProc;
	std::wstring m_sLabelBeforeEdit;
	CBrush m_labelBrush;
	CFont m_labelFont;
	LOGFONT GetLabelFont();
	CRect GetLabelEditRect();

	Annotations::Point ScreenToImage(int nX, int nY) const;
	double ScreenToImageDistance(double dDistance) const { return dDistance / m_dScaleX; }
	bool IsOnImage(const Annotations::Annotation& annotation);
	double GetBaseSize(); // basic line width, depends on the image size
	double GetSize(Annotations::EType eType, int nIndex);
	double GetSizeForType(Annotations::EType eType); // with the current settings
	Annotations::Annotation CreateAnnotation(Annotations::EType eType, const Annotations::Point& p);

	void StartPanel();
	void TerminatePanel();
	void UpdateButtons();
	void SetTool(CAnnotationPanel::ETool eTool);
	void Select(int nIndex);
	enum {
		CHANGE_Color = 1,
		CHANGE_Width = 2,
		CHANGE_Fill = 4,
		CHANGE_Font = 8,
		CHANGE_Style = 16,
		CHANGE_Kind = 32,
		CHANGE_Label = 64,
		CHANGE_LabelSize = 128
	};
	bool IsForLabel();
	void ChangeSelected(int nChanges, EMergeKind eMergeKind = MERGE_None);
	void ReplaceSelected(const Annotations::Annotation& annotation, EMergeKind eMergeKind);
	const Annotations::Annotation* GetCurrent(); // the selected annotation or the text that is edited, NULL if none
	double GetTextSize(int nIndex);
	void StartDragging(EDragMode eMode, int nX, int nY);
	void DoDragging(int nX, int nY);
	void EndDragging();
	void CancelDragging();
	void MoveSelected(double dX, double dY); // with the arrow keys, in pixels of the screen
	void SetMouseCursor(int nX, int nY);
	bool CanMoveAnnotations(); // with the current tool
	int HitTestMovable(int nX, int nY);
	int GetDeleteButton(CPoint& center); // index of the annotation that has the button, -1 if none
	int HitTestDeleteButton(int nX, int nY);
	void UpdateHover(int nX, int nY);
	void Delete(int nIndex);
	bool ClickThrough(int nX, int nY);
	bool IsPointOnOtherPanel(int nX, int nY);

	bool IsEditingText() const { return m_edit.m_hWnd != NULL; }
	void StartTextEdit(const Annotations::Annotation& annotation, int nIndex);
	void OnTextEditChanged(); // text, selection or appearance
	void UpdateCaretRect();
	void SelectText(int nStart, int nEnd);
	bool IsInEditedText(int nX, int nY);
	void EndTextEdit(bool bAccept);
	static LRESULT APIENTRY EditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	std::wstring GetLabel(); // of the selected arrow or the next one
	void StartLabelEdit();
	void EndLabelEdit(bool bAccept = true);
	void OnLabelChanged();
	static LRESULT APIENTRY LabelSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	void SelectColor(int nIndex);
	void SelectWidth(int nIndex, EMergeKind eMergeKind = MERGE_None);
	void SelectStyle(int nIndex);
	void SelectKind(int nIndex);
	void SelectFill(bool bFill);
	void SelectFont();
	void SelectTextSize();

	static void OnTool(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnColor(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnWidth(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnStyle(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnKind(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnCommand(void* pContext, int nParameter, CButtonCtrl & sender);
};
