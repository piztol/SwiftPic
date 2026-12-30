#pragma once

#include "Panel.h"
#include "ThumbnailLoader.h"

class CFileDesc;
class CFileList;

// Column at the left side of the window with small pictures of all images in the folder
class CThumbnailPanel : public CPanel
{
public:
	typedef void FileSelectedHandler(void* pContext, LPCTSTR sFileName);

	// The handler is called when the user clicks on a picture
	CThumbnailPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, FileSelectedHandler* pHandler, void* pContext);
	virtual ~CThumbnailPanel();

	int Width() { return Scale(WIDTH); }

	// Call before painting. The list can be NULL and is only used until the next message is processed.
	void SetFileList(CFileList* pFileList);

	virtual CRect PanelRect();
	virtual void RequestRepositioning() {}
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual void OnPaint(CDC & dc, const CPoint& offset);

	void OnMouseWheel(int nDelta);

protected:
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedLeft; }
	virtual void RepositionAll() {}

private:
	static const int WIDTH = 120; // for a screen scaling of 100 %

	CThumbnailLoader* m_pLoader; // created when needed
	FileSelectedHandler* m_pHandler;
	void* m_pContext;
	CFileList* m_pFileList;
	CString m_sCurrent; // file that was visible for sure the last time
	int m_nCount;
	int m_nScrollPos;
	int m_nHover; // index of the file below the mouse or -1
	bool m_bDraggingScrollBar;
	int m_nDragOffset;

	int Scale(int nSize);
	int RowHeight();
	int MaxScrollPos();
	void SetScrollPos(int nPos);
	int HitTest(int nX, int nY);
	CRect ScrollThumbRect(); // empty if all files are visible
	void RequestThumbnails();
	void PaintFile(CDC& dc, const CRect& rowRect, const CFileDesc& file, bool bCurrent, bool bHover);
	static CThumbnailLoader::File GetKey(const CFileDesc& file);
};
