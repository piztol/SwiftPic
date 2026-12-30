#pragma once

#include "PanelController.h"

// Round button over the image, at its left or right side
class CSideArrowPanel : public CPanel {
public:
	CSideArrowPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, bool bNext);

	virtual CRect PanelRect();
	virtual void OnPaint(CDC & dc, const CPoint& offset);
	virtual void RequestRepositioning() {}

	bool IsPointInCircle(CPoint pt);
	void SetState(bool bHighlight, bool bPressed);
	bool IsHighlighted() const { return m_bHighlight; }
	bool IsPressed() const { return m_bPressed; }

protected:
	virtual void RepositionAll() {}
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_None; }

private:
	bool m_bNext;
	bool m_bHighlight;
	bool m_bPressed;
};

// Arrow to go to the next or previous image, only while viewing images.
// It is shown when the mouse gets near to that side of the image and hidden when the mouse is not moved anymore.
class CSideArrowCtl : public CPanelController
{
public:
	CSideArrowCtl(CMainDlg* pMainDlg, bool bNext);
	virtual ~CSideArrowCtl();

	virtual float DimFactor() { return 0.0f; }

	virtual bool IsVisible();
	virtual bool IsActive();
	virtual void SetVisible(bool bVisible);
	virtual void SetActive(bool bActive) {}

	// The mouse is on the visible arrow
	bool IsMouseOnArrow() { return IsVisible() && m_pArrow->IsHighlighted(); }

	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool OnTimer(int nTimerId);

private:
	CSideArrowPanel* m_pArrow;
	bool m_bNext;
	bool m_bShown;
	CPoint m_lastMousePos;

	int TimerId() const;
	bool IsNear(CPoint pt);
	bool IsCovered(); // by the toolbar or the zoom navigator, in a small window
};
