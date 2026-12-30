#pragma once

#include "Panel.h"

// Bar at the top of the window when adjusting, cropping or annotating the image: Allows to return to viewing, to switch
// to another mode and to copy or save the result. Only used by the modern style.
class CModeBarPanel : public CPanel {
public:
	enum {
		ID_btnBack,
		ID_btnAdjust,
		ID_btnCrop,
		ID_btnAnnotate,
		ID_btnInfo,
		ID_btnUndo,
		ID_btnRedo,
		ID_btnCompare,
		ID_btnReset,
		ID_btnCopy,
		ID_btnOverwrite,
		ID_btnSave,
		NUM_BUTTONS
	};

	// The tabs at the top of the side panel, with undo, redo and reset below them while editing. With bFooter the buttons at the bottom.
	CModeBarPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, bool bFooter);

	CButtonCtrl* GetButton(int nID) { return GetControl<CButtonCtrl*>(nID); }

	void ShowToolbar(bool bShow);

	virtual CRect PanelRect();
	virtual void RequestRepositioning() { RepositionAll(); }
	virtual void OnPaint(CDC & dc, const CPoint& offset);

protected:
	virtual void RepositionAll();
	virtual void OnDPIScaleChanged();
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedRight; }

private:
	bool m_bFooter;
	int m_nHeight;
	CRect m_segmentRect; // background of the tabs, empty in the footer
	CString m_labels[NUM_BUTTONS];

	void AddIconButton(int nID, UITheme::EIcon eIcon, LPCTSTR sLabel, LPCTSTR sTooltip);
	int Scale(int nValue) const { return (int)(nValue * m_fDPIScale + 0.5f); }
	static void PaintCloseBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintIconBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the icon
};
