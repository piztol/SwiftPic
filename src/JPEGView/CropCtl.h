#pragma once

class CMainDlg;

// Selects an area of the image with the mouse, to copy it or to zoom into it. Also keeps the crop mode of the crop panel. Binds to main dialog.
class CCropCtl {
public:
	enum Handle {
		HH_None,
		HH_Border,
		HH_TopLeft,
		HH_TopRight,
		HH_BottomLeft,
		HH_BottomRight,
		HH_Left,
		HH_Right,
		HH_Top,
		HH_Bottom
	};

	enum CropMode {
		CM_Free,
		CM_FixedAspectRatio,
		CM_FixedAspectRatioImage
	};
public:
	CCropCtl(CMainDlg* pMainDlg);

	bool IsCropping() { return m_bCropping; } // during cropping
	bool IsDoCropping() { return m_bDoCropping; } // during cropping and cropping rectangle visible
	
	// Set aspect ratio of cropping rectangle, 0 is invalid.  Only used for CM_FixedAspectRatio
	void SetCropRectAR(CSize sizeAR);
	
	// Cropping rectangle in image coordinates (in original size image)
	CRect GetImageCropRect();

	void SetCropMode(CropMode eMode) { m_eCropMode = eMode; }
	CropMode GetCropMode() { return m_eCropMode; }
	CSize GetCropRectAspectRatio() { return m_sizeCropRectAspectRatio; } // only valid for CM_FixedAspectRatio

	void OnPaint(CPaintDC& dc); // paints cropping rectangle when in cropping
	bool OnTimer(int nTimerId);

	// nX, nY is the current mouse coordinate
	void StartCropping(int nX, int nY);
	bool DoCropping(int nX, int nY);
	void EndCropping(bool bShowMenu);
	void AbortCropping();

	void CancelCropping() { m_bCropping = false; m_bDoCropping = false; }
	void ResetStartCropOnNextClick() { m_bDontStartCropOnNextClick = false; }


	// Gets the handle hit at the given mouse position
	Handle HitHandle(int nX, int nY);

	// Shows the menu for the selected area and executes the chosen menu command (if a menu item was chosen)
	// Returns the executed menu command ID, zero if none
	int ShowCropContextMenu();

private:
	CMainDlg* m_pMainDlg;
	CPoint m_cropStart;
	CPoint m_cropEnd;
	bool m_bCropping;
	bool m_bDoCropping;
	bool m_bDoTracking;
	bool m_bTrackingMode;
	bool m_bDontStartCropOnNextClick;
	CPoint m_cropMouse;
	CPoint m_startTrackMousePos;
	
	CSize m_sizeCropRectAspectRatio;

	int m_nHandleSize;
	Handle m_eHitHandle;
	CropMode m_eCropMode;

	void TrackCroppingRect(int nX, int nY, Handle eHandle);
	void UpdateCroppingRect(int nX, int nY, HDC hPaintDC, bool bShow);
	void PaintCropRect(HDC hPaintDC);
	void InvalidateSceenCropRect();
	CRect GetScreenCropRect();
	CPoint ScreenToImage(int nX, int nY);
	void NormalizeCroppingRect();
	void SetMouseCursor(int nX, int nY);
};