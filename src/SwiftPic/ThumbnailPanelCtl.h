#pragma once

#include "PanelController.h"

class CThumbnailPanel;

// Shows the images of the folder at the left side of the window, only while viewing images in a window
class CThumbnailPanelCtl : public CPanelController
{
public:
	CThumbnailPanelCtl(CMainDlg* pMainDlg);
	virtual ~CThumbnailPanelCtl();

	virtual float DimFactor() { return 0.0f; }
	virtual bool IsVisible();
	virtual bool IsActive() { return IsVisible(); }
	virtual void SetVisible(bool bVisible) { SetOpen(bVisible); }
	virtual void SetActive(bool bActive) {}

	// The user has switched it on, can be hidden in spite of this. The state is remembered.
	bool IsOpen() { return m_bOpen; }
	void SetOpen(bool bOpen);

	int Width();
	bool IsPointInPanel(CPoint pt) { return IsVisible() && PanelRect().PtInRect(pt); }
	void OnMouseWheel(int nDelta);
	void OnThumbnailLoaded();
	// Shows the image above or below the current one. Returns false if there is only one column.
	bool GotoRow(bool bDown);

	virtual void OnPrePaintMainDlg(HDC hPaintDC);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool MouseCursorCaptured() { return m_bDraggingEdge || m_bOnEdge; }
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);

private:
	bool m_bOpen;
	bool m_bDraggingEdge; // changes the number of columns
	bool m_bOnEdge;
	int m_nDragOffset;

	bool IsOnEdge(int nX, int nY);
	void SetColumns(int nColumns);
	CThumbnailPanel* m_pThumbnailPanel;

	static void OnFileSelected(void* pContext, LPCTSTR sFileName);
};
