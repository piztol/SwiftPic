#pragma once

#include "PanelController.h"

// Small bar with the buttons to control a running slideshow. It is at the position of the toolbar,
// which is not available at that time.
class CSlideshowPanel : public CPanel {
public:
	enum {
		ID_btnPrevious,
		ID_btnPause,
		ID_btnNext,
		ID_btnShorter,
		ID_btnLonger,
		ID_btnEffect,
		ID_btnStop
	};

	CSlideshowPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pBottomAnchor, CMainDlg* pMainDlg);

	virtual CRect PanelRect();
	virtual void RequestRepositioning() { RepositionAll(); }
	virtual void OnPaint(CDC & dc, const CPoint& offset);

protected:
	virtual void RepositionAll();

private:
	CPanel* m_pBottomAnchor;
	CMainDlg* m_pMainDlg;
	CRect m_secondsRect; // position of the time per image
	static LPCTSTR EffectText(int nEffect); // translated, Helpers::ETransitionEffect

	bool Layout(std::map<int, CRect>* pPositions, CSize& size); // positions are relative to the panel

	static LPCTSTR PauseTooltip(void* pContext);
	static void PaintPreviousBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintPauseBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintNextBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintShorterBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintLongerBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintEffectBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintStopBtn(void* pContext, const CRect& rect, CDC& dc);
};

// Shows the bar when the mouse is moved and hides it when the mouse is not moved anymore
class CSlideshowPanelCtl : public CPanelController
{
public:
	CSlideshowPanelCtl(CMainDlg* pMainDlg, CPanel* pBottomAnchor);
	virtual ~CSlideshowPanelCtl();

	virtual float DimFactor() { return 0.0f; }

	virtual bool IsVisible();
	virtual bool IsActive();
	virtual void SetVisible(bool bVisible);
	virtual void SetActive(bool bActive) {}

	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool OnTimer(int nTimerId);

private:
	CSlideshowPanel* m_pSlideshowPanel;
	bool m_bShown;
	bool m_bMenuShown; // the bar is not hidden while its menu is open
	CPoint m_lastMousePos;

	void StartHideTimer();
	static void OnButton(void* pContext, int nParameter, CButtonCtrl& sender);
};
