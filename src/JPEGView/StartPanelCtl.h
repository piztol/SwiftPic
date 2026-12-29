#pragma once

#include "PanelController.h"

// Content of the window when it was opened without an image: buttons to open or paste one
class CStartPanel : public CPanel {
public:
	enum {
		ID_btnOpen,
		ID_btnPaste
	};

	CStartPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CMainDlg* pMainDlg);

	virtual CRect PanelRect();
	virtual void RequestRepositioning() { RepositionAll(); }
	virtual void OnPaint(CDC & dc, const CPoint& offset);

	CButtonCtrl* GetBtnOpen() { return GetControl<CButtonCtrl*>(ID_btnOpen); }
	CButtonCtrl* GetBtnPaste() { return GetControl<CButtonCtrl*>(ID_btnPaste); }

protected:
	virtual void RepositionAll();
	virtual void PaintBackground(CDC & dc, const CPoint& offset);

private:
	CMainDlg* m_pMainDlg;

	CString GetShortcuts();
};

class CStartPanelCtl : public CPanelController
{
public:
	CStartPanelCtl(CMainDlg* pMainDlg);
	virtual ~CStartPanelCtl();

	virtual float DimFactor() { return 0.0f; }

	virtual bool IsVisible();
	virtual bool IsActive() { return IsVisible(); }
	virtual void SetVisible(bool bVisible) {}
	virtual void SetActive(bool bActive) {}

	virtual bool OnMouseMove(int nX, int nY);
	virtual void OnPrePaintMainDlg(HDC hPaintDC);

private:
	CStartPanel* m_pStartPanel;
};
