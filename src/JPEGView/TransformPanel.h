#pragma once

#include "AdjustPanel.h"

// Side panel to correct the perspective. It covers the crop panel and the buttons below it.
class CTransformPanel : public CPanel {
public:
	// IDs of the controls on this panel
	enum {
		ID_txtTitle,
		ID_txtHint,
		ID_swShowGrid,
		ID_swAutoCrop,
		ID_swKeepAR,
		ID_btnReset,
		ID_btnCancel,
		ID_btnApply
	};
	CTransformPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, LPCTSTR sTitleText);

	CTextCtrl* GetTextHint() { return GetControl<CTextCtrl*>(ID_txtHint); }
	CAdjustRowCtrl* GetRow(int nID) { return GetControl<CAdjustRowCtrl*>(nID); }
	CButtonCtrl* GetButton(int nID) { return GetControl<CButtonCtrl*>(nID); }

	virtual CRect PanelRect();
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual void RequestRepositioning() {}
	virtual void OnPaint(CDC & dc, const CPoint& offset);

protected:
	virtual void RepositionAll();
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedRight; }

private:
	int Scale(int nValue) const { return (int)(nValue * m_fDPIScale + 0.5f); }
};
