#pragma once

#include "PanelController.h"

class CCropPanel;

// Implements the crop mode: The user positions a frame on the image, straightens, rotates and mirrors the image.
// As long as nothing is applied, only the angle and the frame are stored, the pixels of the image are not changed.
// The frame uses the coordinates of the pixels of the image, or of the straightened image shown on a canvas having the size of the image.
class CCropPanelCtl : public CPanelController
{
public:
	CCropPanelCtl(CMainDlg* pMainDlg);
	virtual ~CCropPanelCtl();

	virtual float DimFactor() { return 0.0f; }

	// Not visible while the panels for rotation or perspective correction are shown on top of the crop mode
	virtual bool IsVisible() { return m_bStarted && !IsSuspended(); }
	virtual bool IsActive() { return IsVisible(); }

	// Does not apply pending changes, use ApplyPending() before
	virtual void SetVisible(bool bVisible);
	virtual void SetActive(bool bActive) { SetVisible(bActive); }

	virtual void CancelModalPanel() { SetVisible(false); }

	virtual void AfterNewImageLoaded();

	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual bool MouseCursorCaptured();
	virtual bool OnKeyDown(unsigned int nVirtualKey, bool bShift, bool bAlt, bool bCtrl);
	virtual void OnPrePaintMainDlg(HDC hPaintDC);
	virtual bool OnTimer(int nTimerId);

	// True in crop mode, also while the panels for rotation or perspective correction are shown
	bool IsStarted() const { return m_bStarted; }
	bool IsPointInPanel(CPoint pt) { return IsVisible() && PanelRect().PtInRect(pt); }
	void OnMouseWheel(int nDelta); // only to be called if the mouse is over the panel

	// True if there is a frame or an angle that has not been applied to the image
	bool HasPendingChanges();
	// Applies angle and frame to the image in memory, returns false if this failed
	bool ApplyPending();
	// Leaves the mode without applying
	void Close();

	bool CanReset();
	void Reset();
	void Copy();
	void SaveCopy();

	// Called by the main dialog when painting. The returned DIB contains the straightened image section plus the frame, it is
	// owned by this class and only valid until the next call.
	// pDIB: Image section without straightening, ignored if NeedsRotatedDIB() returns true
	bool NeedsRotatedDIB() { return IsVisible() && fabs(m_dAngle) >= 0.05; }
	double GetAngleInRad() { return m_dAngle * 3.14159265358979 / 180; }
	void* GetDIBWithFrame(void* pDIB, CSize fullSize, CSize clippedSize, CPoint offsetsInImage, CPoint dibStart);

	// Part of the image that will remain after cropping, in pixels
	CRect GetPixelRect();

private:
	struct Frame {
		double left, top, right, bottom;
		Frame() { left = top = right = bottom = 0; }
		Frame(double l, double t, double r, double b) { left = l; top = t; right = r; bottom = b; }
		double Width() const { return right - left; }
		double Height() const { return bottom - top; }
	};

	enum EHandle {
		// The values are the position in a raster of 3 x 3 fields, starting at top left
		Handle_TopLeft, Handle_Top, Handle_TopRight,
		Handle_Left, Handle_Move, Handle_Right,
		Handle_BottomLeft, Handle_Bottom, Handle_BottomRight,
		Handle_None,
		Handle_New // new frame
	};

	CCropPanel* m_pCropPanel;
	bool m_bStarted;
	bool m_bOldShowNavPanel;
	bool m_bKeepFrame; // the image is just being rotated or mirrored, do not reset the frame

	double m_dAngle; // in degrees, clockwise
	double m_dLastAngle; // angle that was used to calculate m_frame
	Frame m_frame;
	Frame m_baseFrame; // the frame as set by the user, m_frame is smaller if required by a changed angle
	CSize m_imageSize; // size of the image that belongs to the frame

	EHandle m_eDragged;
	bool m_bDragMoved;
	CPoint m_dragStart; // on screen
	double m_dDragStartX, m_dDragStartY; // in image
	Frame m_dragFrame; // frame when dragging started

	bool m_bRatioReversed; // e.g. 2 : 3 instead of 3 : 2
	int m_nSwapButton; // button with the numbers of the ratio just changing their places, -1 if none
	DWORD m_nSwapStartTime;

	// Transformation from image to screen as of last painting
	double m_dOriginX, m_dOriginY;
	double m_dScaleX, m_dScaleY;

	void* m_pDIB; // DIB with frame
	size_t m_nDIBSize;

	bool IsSuspended();
	void Start();
	void Terminate();

	void ResetFrame();
	// Must be called when angle or image have been changed
	void UpdateFrame();
	void SetFrame(const Frame& frame);
	bool IsFullImage(const Frame& frame);
	bool IsValid(const Frame& frame);
	bool IsValidPoint(double dX, double dY);
	Frame Constrain(const Frame& validFrame, const Frame& wantedFrame);
	double GetRatio(); // width/height of the frame, zero if not fixed
	void ApplyRatio(); // sets the largest possible frame having the selected ratio
	// Button of the panel that belongs to the selected ratio
	int GetRatioButton();
	void UpdateRatioButtons();
	void SelectRatio(int nButtonID);
	// Shows that the numbers of the ratio are swapped
	void StartSwapAnimation(int nButtonID);
	void StopSwapAnimation();

	void RotateOrMirror(int nCommand);
	bool ExecuteImageCommand(int nCommand);

	EHandle HitTest(int nX, int nY);
	void DoDragging(int nX, int nY);
	void EndDragging(bool bCancel);
	void SetMouseCursor(int nX, int nY);
	bool IsPointOnOtherPanel(int nX, int nY);

	static void OnButton(void* pContext, int nParameter, CButtonCtrl & sender);
};
