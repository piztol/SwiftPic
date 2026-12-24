#include "StdAfx.h"
#include "MessageDlg.h"
#include "resource.h"
#include "MainDlg.h"
#include "CropPanelCtl.h"
#include "CropPanel.h"
#include "CropCtl.h"
#include "CropSizeDlg.h"
#include "ModeBarCtl.h"
#include "NavigationPanelCtl.h"
#include "TiltCorrectionPanelCtl.h"
#include "WndButtonPanelCtl.h"
#include "InfoButtonPanelCtl.h"
#include "ZoomNavigatorCtl.h"
#include "PanelMgr.h"
#include "JPEGImage.h"
#include "Clipboard.h"
#include "KeyMap.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include <math.h>

static const int HIT_TOLERANCE = 9; // for a screen scaling of 100 %
static const int BRACKET_LENGTH = 22;
static const int BRACKET_WIDTH = 4;
static const int MIN_DRAG_DISTANCE = 4;
static const double MIN_FRAME_SIZE = 4; // in image pixels
static const double MIN_ANGLE = 0.05; // smaller angles are treated as no angle
static const double WHEEL_ANGLE = 0.1;
static const double EPSILON = 1e-6;
static const int ID_REVERSE_RATIO = 1; // in ratio menu

static double Limit(double dMin, double dValue, double dMax) {
	return max(dMin, min(dMax, dValue));
}

CCropPanelCtl::CCropPanelCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, true) {
	m_bStarted = false;
	m_bOldShowNavPanel = false;
	m_bKeepFrame = false;
	m_dAngle = m_dLastAngle = 0;
	m_imageSize = CSize(0, 0);
	m_eDragged = Handle_None;
	m_bDragMoved = false;
	m_dDragStartX = m_dDragStartY = 0;
	m_bRatioReversed = false;
	m_dOriginX = m_dOriginY = 0;
	m_dScaleX = m_dScaleY = 1;
	m_pDIB = NULL;
	m_nDIBSize = 0;

	m_pPanel = m_pCropPanel = new CCropPanel(pMainDlg->GetHWND(), this, &m_dAngle);
	for (int nID = 0; nID < CCropPanel::NUM_CONTROLS; nID++) {
		if (nID != CCropPanel::ID_slAngle) m_pCropPanel->GetButton(nID)->SetButtonPressedHandler(&OnButton, this, nID);
	}
}

CCropPanelCtl::~CCropPanelCtl() {
	delete m_pCropPanel;
	m_pCropPanel = NULL;
	delete[] (char*)m_pDIB;
	m_pDIB = NULL;
}

bool CCropPanelCtl::IsSuspended() {
	return m_pMainDlg->GetTiltCorrectionPanelCtl()->IsVisible();
}

void CCropPanelCtl::SetVisible(bool bVisible) {
	if (bVisible != m_bStarted) {
		if (bVisible) {
			Start();
		} else {
			Terminate();
		}
	}
}

void CCropPanelCtl::Start() {
	if (CurrentImage() == NULL || m_pMainDlg->GetPanelMgr()->IsModalPanelShown()) {
		return;
	}
	m_pMainDlg->GetCropCtl()->AbortCropping();
	m_bOldShowNavPanel = m_pMainDlg->PrepareForModalPanel();
	if (CurrentImage() == NULL) {
		return; // PrepareForModalPanel() may load another image
	}
	m_bStarted = true;
	m_eDragged = Handle_None;
	m_bRatioReversed = false;
	m_imageSize = CSize(0, 0);
	ResetFrame();
	if (GetRatio() > 0) {
		ApplyRatio();
	}
	m_pMainDlg->AfterDockedPanelToggled();

	// The whole image must be visible to position the frame
	CRect clientRect = m_pMainDlg->ClientRect();
	if (m_pMainDlg->VirtualImageSize().cx > clientRect.Width() || m_pMainDlg->VirtualImageSize().cy > clientRect.Height()) {
		m_pMainDlg->ExecuteCommand(IDM_FIT_TO_SCREEN_NO_ENLARGE);
	}
	m_pMainDlg->GetModeBarCtl()->UpdateMainWindow();
}

void CCropPanelCtl::Terminate() {
	m_bStarted = false;
	m_eDragged = Handle_None;
	m_dAngle = m_dLastAngle = 0;
	delete[] (char*)m_pDIB;
	m_pDIB = NULL;
	m_nDIBSize = 0;
	m_pCropPanel->CancelMouseCapture();
	m_pCropPanel->GetTooltipMgr().RemoveActiveTooltip();
	m_pMainDlg->GetNavPanelCtl()->SetActive(m_bOldShowNavPanel);
	::SetCursor(::LoadCursor(NULL, IDC_ARROW));
	m_pMainDlg->AfterDockedPanelToggled();
	m_pMainDlg->GetModeBarCtl()->UpdateMainWindow();
}

void CCropPanelCtl::Close() {
	SetVisible(false);
}

void CCropPanelCtl::AfterNewImageLoaded() {
	if (m_bStarted) {
		if (CurrentImage() == NULL) {
			Terminate();
		} else {
			ResetFrame();
			if (GetRatio() > 0) ApplyRatio();
		}
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Frame
/////////////////////////////////////////////////////////////////////////////////////////////

void CCropPanelCtl::ResetFrame() {
	m_dAngle = m_dLastAngle = 0;
	m_imageSize = (CurrentImage() == NULL) ? CSize(0, 0) : CurrentImage()->OrigSize();
	SetFrame(Frame(0, 0, m_imageSize.cx, m_imageSize.cy));
}

void CCropPanelCtl::SetFrame(const Frame& frame) {
	m_frame = m_baseFrame = frame;
}

void CCropPanelCtl::UpdateFrame() {
	if (CurrentImage() == NULL) {
		return;
	}
	if (m_imageSize != CurrentImage()->OrigSize()) {
		if (!m_bKeepFrame) {
			// image was changed, e.g. by a perspective correction
			ResetFrame();
			if (GetRatio() > 0) ApplyRatio();
		}
		return;
	}
	if (m_dAngle != m_dLastAngle) {
		m_dLastAngle = m_dAngle;
		// Make the frame smaller until it does not contain any pixels outside of the rotated image
		m_frame = m_baseFrame;
		if (!IsValid(m_frame)) {
			double dCenterX = m_imageSize.cx * 0.5, dCenterY = m_imageSize.cy * 0.5;
			double dValid = 0, dInvalid = 1;
			for (int i = 0; i < 40; i++) {
				double dFactor = (dValid + dInvalid) * 0.5;
				Frame frame(dCenterX + (m_baseFrame.left - dCenterX) * dFactor, dCenterY + (m_baseFrame.top - dCenterY) * dFactor,
					dCenterX + (m_baseFrame.right - dCenterX) * dFactor, dCenterY + (m_baseFrame.bottom - dCenterY) * dFactor);
				if (IsValid(frame)) {
					dValid = dFactor;
					m_frame = frame;
				} else {
					dInvalid = dFactor;
				}
			}
		}
	}
}

bool CCropPanelCtl::IsFullImage(const Frame& frame) {
	return frame.left < 0.5 && frame.top < 0.5 && frame.right > m_imageSize.cx - 0.5 && frame.bottom > m_imageSize.cy - 0.5;
}

bool CCropPanelCtl::IsValidPoint(double dX, double dY) {
	if (dX < -EPSILON || dY < -EPSILON || dX > m_imageSize.cx + EPSILON || dY > m_imageSize.cy + EPSILON) {
		return false;
	}
	if (fabs(m_dAngle) < MIN_ANGLE) {
		return true;
	}
	double dHalfWidth = m_imageSize.cx * 0.5, dHalfHeight = m_imageSize.cy * 0.5;
	double dRelX = dX - dHalfWidth, dRelY = dY - dHalfHeight;
	double dSin = sin(GetAngleInRad()), dCos = cos(GetAngleInRad());
	return fabs(dCos * dRelX + dSin * dRelY) <= dHalfWidth + EPSILON && fabs(-dSin * dRelX + dCos * dRelY) <= dHalfHeight + EPSILON;
}

bool CCropPanelCtl::IsValid(const Frame& frame) {
	return IsValidPoint(frame.left, frame.top) && IsValidPoint(frame.right, frame.top) &&
		IsValidPoint(frame.left, frame.bottom) && IsValidPoint(frame.right, frame.bottom);
}

// Gets the frame nearest to the wanted frame on the way from the valid frame to the wanted frame
CCropPanelCtl::Frame CCropPanelCtl::Constrain(const Frame& validFrame, const Frame& wantedFrame) {
	if (IsValid(wantedFrame)) {
		return wantedFrame;
	}
	Frame result(validFrame);
	double dValid = 0, dInvalid = 1;
	for (int i = 0; i < 40; i++) {
		double dFactor = (dValid + dInvalid) * 0.5;
		Frame frame(validFrame.left + (wantedFrame.left - validFrame.left) * dFactor, validFrame.top + (wantedFrame.top - validFrame.top) * dFactor,
			validFrame.right + (wantedFrame.right - validFrame.right) * dFactor, validFrame.bottom + (wantedFrame.bottom - validFrame.bottom) * dFactor);
		if (IsValid(frame)) {
			dValid = dFactor;
			result = frame;
		} else {
			dInvalid = dFactor;
		}
	}
	return result;
}

CRect CCropPanelCtl::GetPixelRect() {
	int nLeft = min(m_imageSize.cx - 1, (int)(m_frame.left + 0.5)), nTop = min(m_imageSize.cy - 1, (int)(m_frame.top + 0.5));
	int nWidth = max(1, min(m_imageSize.cx - nLeft, (int)(m_frame.Width() + 0.5)));
	int nHeight = max(1, min(m_imageSize.cy - nTop, (int)(m_frame.Height() + 0.5)));
	return CRect(CPoint(nLeft, nTop), CSize(nWidth, nHeight));
}

bool CCropPanelCtl::GetFixedSize(double& dWidth, double& dHeight) {
	if (m_pMainDlg->GetCropCtl()->GetCropMode() != CCropCtl::CM_FixedSize) {
		return false;
	}
	CSize size = CCropSizeDlg::GetCropSize();
	dWidth = size.cx;
	dHeight = size.cy;
	if (CCropSizeDlg::UseScreenPixels()) {
		dWidth /= m_dScaleX;
		dHeight /= m_dScaleY;
	}
	return dWidth >= 1 && dHeight >= 1;
}

double CCropPanelCtl::GetRatio() {
	CSize ratio(0, 0);
	double dWidth, dHeight;
	switch (m_pMainDlg->GetCropCtl()->GetCropMode()) {
	case CCropCtl::CM_FixedAspectRatio:
		ratio = m_pMainDlg->GetCropCtl()->GetCropRectAspectRatio();
		break;
	case CCropCtl::CM_FixedAspectRatioImage:
		return (double)m_imageSize.cx / max(1, m_imageSize.cy);
	case CCropCtl::CM_FixedSize:
		return GetFixedSize(dWidth, dHeight) ? dWidth / dHeight : 0;
	}
	if (ratio.cx <= 0 || ratio.cy <= 0) {
		return 0;
	}
	// The ratio has the orientation of the image if not reversed by the user
	double dRatio = (double)max(ratio.cx, ratio.cy) / min(ratio.cx, ratio.cy);
	bool bPortrait = (m_imageSize.cy > m_imageSize.cx) != m_bRatioReversed;
	return bPortrait ? 1 / dRatio : dRatio;
}

CString CCropPanelCtl::GetRatioText() {
	CString sText;
	switch (m_pMainDlg->GetCropCtl()->GetCropMode()) {
	case CCropCtl::CM_FixedAspectRatio: {
		CSize ratio = m_pMainDlg->GetCropCtl()->GetCropRectAspectRatio();
		bool bPortrait = GetRatio() < 1;
		sText.Format(_T("%d : %d"), bPortrait ? min(ratio.cx, ratio.cy) : max(ratio.cx, ratio.cy), bPortrait ? max(ratio.cx, ratio.cy) : min(ratio.cx, ratio.cy));
		break;
	}
	case CCropCtl::CM_FixedAspectRatioImage:
		sText = CNLS::GetString(_T("Same as Image"));
		break;
	case CCropCtl::CM_FixedSize: {
		CSize size = CCropSizeDlg::GetCropSize();
		sText.Format(_T("%d x %d"), size.cx, size.cy);
		break;
	}
	default:
		sText = CNLS::GetString(_T("Free"));
	}
	return sText;
}

void CCropPanelCtl::ApplyRatio() {
	double dRatio = GetRatio();
	if (dRatio <= 0 || CurrentImage() == NULL) {
		return;
	}
	double dWidth, dHeight;
	if (!GetFixedSize(dWidth, dHeight)) {
		dWidth = min((double)m_imageSize.cx, m_imageSize.cy * dRatio);
		dHeight = dWidth / dRatio;
	} else {
		double dFactor = min(1.0, min(m_imageSize.cx / dWidth, m_imageSize.cy / dHeight));
		dWidth *= dFactor;
		dHeight *= dFactor;
	}
	double dLeft = (m_imageSize.cx - dWidth) * 0.5, dTop = (m_imageSize.cy - dHeight) * 0.5;
	SetFrame(Frame(dLeft, dTop, dLeft + dWidth, dTop + dHeight));
	m_dLastAngle = 1000; // forces to consider the angle
	UpdateFrame();
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Apply, copy and save
/////////////////////////////////////////////////////////////////////////////////////////////

bool CCropPanelCtl::HasPendingChanges() {
	return m_bStarted && CurrentImage() != NULL && (fabs(m_dAngle) >= MIN_ANGLE || !IsFullImage(m_frame));
}

bool CCropPanelCtl::ApplyPending() {
	if (!HasPendingChanges()) {
		return true;
	}
	UpdateFrame();
	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	CJPEGImage* pImage = CurrentImage();
	CRect cropRect = GetPixelRect();
	bool bOk = true;
	m_pMainDlg->BeginPixelEdit();
	if (fabs(m_dAngle) >= MIN_ANGLE) {
		CSize oldSize = pImage->OrigSize();
		bOk = pImage->RotateOriginalPixels(GetAngleInRad(), false, false);
		if (bOk) {
			// the rotated image is larger but has the same center
			CSize newSize = pImage->OrigSize();
			cropRect.OffsetRect((newSize.cx - oldSize.cx) / 2, (newSize.cy - oldSize.cy) / 2);
			CRect imageRect(0, 0, newSize.cx, newSize.cy);
			cropRect.IntersectRect(&cropRect, &imageRect);
		}
	}
	if (bOk) {
		bOk = pImage->Crop(cropRect);
	}
	m_pMainDlg->EndPixelEdit(bOk);
	ResetFrame();
	if (GetRatio() > 0) ApplyRatio();
	m_pMainDlg->ExecuteCommand(IDM_FIT_TO_SCREEN_NO_ENLARGE);
	::SetCursor(hOldCursor);
	InvalidateMainDlg();
	if (!bOk) {
		CMessageDlg::Show(m_pMainDlg->GetHWND(), CNLS::GetString(_T("The operation failed because not enough memory is available!")),
			_T("SwiftPic"), MB_ICONSTOP | MB_OK);
	}
	return bOk;
}

bool CCropPanelCtl::CanReset() {
	return HasPendingChanges() || (CurrentImage() != NULL && !CurrentImage()->IsClipboardImage() &&
		(CurrentImage()->IsDestructivelyProcessed() || m_pMainDlg->GetUserRotation() != 0));
}

void CCropPanelCtl::Reset() {
	if (HasPendingChanges()) {
		// first undo what is not applied yet
		m_pMainDlg->GetCropCtl()->SetCropMode(CCropCtl::CM_Free);
		ResetFrame();
	} else if (CanReset()) {
		m_pMainDlg->GetCropCtl()->SetCropMode(CCropCtl::CM_Free);
		m_pMainDlg->ReloadImage(false);
		ResetFrame();
	}
	InvalidateMainDlg();
}

void CCropPanelCtl::Copy() {
	if (CurrentImage() == NULL || (fabs(m_dAngle) >= MIN_ANGLE && !ApplyPending())) {
		return;
	}
	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	CRect pixelRect = GetPixelRect();
	DWORD nSequenceNumber = ::GetClipboardSequenceNumber();
	CClipboard::CopyFullImageToClipboard(m_pMainDlg->GetHWND(), CurrentImage(), *m_pMainDlg->GetImageProcessingParams(),
		m_pMainDlg->CreateDefaultProcessingFlags(), pixelRect, NULL);
	::SetCursor(hOldCursor);
	m_pMainDlg->ShowCopyToast(nSequenceNumber, pixelRect.Size() != CurrentImage()->OrigSize());
	InvalidateMainDlg();
}

void CCropPanelCtl::SaveCopy() {
	if (CurrentImage() == NULL) {
		return;
	}
	m_pMainDlg->SaveImage(); // applies the pending changes after the user has selected the file
	InvalidateMainDlg();
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Rotation and mirroring
/////////////////////////////////////////////////////////////////////////////////////////////

void CCropPanelCtl::RotateOrMirror(int nCommand) {
	if (CurrentImage() == NULL) {
		return;
	}
	UpdateFrame();
	double dWidth = m_imageSize.cx, dHeight = m_imageSize.cy;
	Frame* frames[] = { &m_frame, &m_baseFrame };
	m_bKeepFrame = true;
	m_pMainDlg->ExecuteCommand(nCommand);
	for (int i = 0; i < 2; i++) {
		Frame f(*frames[i]);
		switch (nCommand) {
		case IDM_ROTATE_90:
			*frames[i] = Frame(dHeight - f.bottom, f.left, dHeight - f.top, f.right);
			break;
		case IDM_ROTATE_270:
			*frames[i] = Frame(f.top, dWidth - f.right, f.bottom, dWidth - f.left);
			break;
		case IDM_MIRROR_H:
			*frames[i] = Frame(dWidth - f.right, f.top, dWidth - f.left, f.bottom);
			break;
		case IDM_MIRROR_V:
			*frames[i] = Frame(f.left, dHeight - f.bottom, f.right, dHeight - f.top);
			break;
		}
	}
	if (nCommand == IDM_MIRROR_H || nCommand == IDM_MIRROR_V) {
		m_dAngle = m_dLastAngle = -m_dAngle;
	}
	m_imageSize = CurrentImage()->OrigSize();
	m_bKeepFrame = false;
	InvalidateMainDlg();
}

// Returns false if the command is not supported in crop mode
bool CCropPanelCtl::ExecuteImageCommand(int nCommand) {
	switch (nCommand) {
	case IDM_ROTATE_90:
	case IDM_ROTATE_270:
	case IDM_MIRROR_H:
	case IDM_MIRROR_V:
		RotateOrMirror(nCommand);
		return true;
	case IDM_PERSPECTIVE:
	case IDM_CHANGESIZE:
		// these work on the image as currently shown
		if (ApplyPending()) {
			m_pMainDlg->ExecuteCommand(nCommand);
			m_pMainDlg->UpdateLayout();
		}
		return true;
	case IDM_SAVE:
	case IDM_SAVE_ALLOW_NO_PROMPT:
		SaveCopy();
		return true;
	case IDM_OVERWRITE:
		m_pMainDlg->GetModeBarCtl()->Overwrite();
		return true;
	case IDM_UNDO:
	case IDM_REDO:
		m_pMainDlg->GetModeBarCtl()->Undo(nCommand == IDM_REDO);
		return true;
	case IDM_COPY:
	case IDM_COPY_FULL:
		Copy();
		return true;
	case IDM_CROP_MODE:
		m_pMainDlg->GetModeBarCtl()->SwitchToView();
		return true;
	case IDM_ADJUST_PANEL:
	case IDM_ANNOTATE:
		m_pMainDlg->GetModeBarCtl()->SwitchTo((nCommand == IDM_ANNOTATE) ? CModeBarCtl::Mode_Annotate : CModeBarCtl::Mode_Adjust);
		return true;
	}
	if (nCommand >= IDM_CROPMODE_FREE && nCommand <= IDM_CROPMODE_USER) {
		m_pMainDlg->ExecuteCommand(nCommand);
		if (GetRatio() > 0) {
			ApplyRatio();
		}
		InvalidateMainDlg();
		return true;
	}
	return false;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Mouse and keyboard
/////////////////////////////////////////////////////////////////////////////////////////////

bool CCropPanelCtl::IsPointOnOtherPanel(int nX, int nY) {
	CPoint p(nX, nY);
	return m_pMainDlg->GetModeBarCtl()->IsPointInPanel(p) ||
		m_pMainDlg->GetZoomNavigatorCtl()->IsPointInZoomNavigatorThumbnail(p) ||
		m_pMainDlg->GetWndButtonPanelCtl()->IsPointInWndButtonPanel(p) ||
		m_pMainDlg->GetInfoButtonPanelCtl()->IsPointInInfoButtonPanel(p);
}

CCropPanelCtl::EHandle CCropPanelCtl::HitTest(int nX, int nY) {
	double dLeft = m_dOriginX + m_frame.left * m_dScaleX, dRight = m_dOriginX + m_frame.right * m_dScaleX;
	double dTop = m_dOriginY + m_frame.top * m_dScaleY, dBottom = m_dOriginY + m_frame.bottom * m_dScaleY;
	double dTolerance = HelpersGUI::ScaleToScreen(HIT_TOLERANCE);
	if (nX < dLeft - dTolerance || nX > dRight + dTolerance || nY < dTop - dTolerance || nY > dBottom + dTolerance) {
		return Handle_New;
	}
	double dFixedWidth, dFixedHeight;
	if (GetFixedSize(dFixedWidth, dFixedHeight)) {
		return Handle_Move;
	}
	// a small frame must still have an area to move it
	double dToleranceX = min(dTolerance, max(2.0, (dRight - dLeft) / 4)), dToleranceY = min(dTolerance, max(2.0, (dBottom - dTop) / 4));
	int nColumn = (nX < dLeft + dToleranceX) ? 0 : (nX > dRight - dToleranceX) ? 2 : 1;
	int nRow = (nY < dTop + dToleranceY) ? 0 : (nY > dBottom - dToleranceY) ? 2 : 1;
	EHandle eHandle = (EHandle)(nRow * 3 + nColumn);
	// There is nothing to move if the frame has the size of the image, draw a new one in this case
	return (eHandle == Handle_Move && IsFullImage(m_frame)) ? Handle_New : eHandle;
}

bool CCropPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnUp) {
		if (m_eDragged != Handle_None) {
			DoDragging(nX, nY);
			EndDragging(false);
			return true;
		}
		return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
	}
	if (m_pCropPanel->PanelRect().PtInRect(CPoint(nX, nY)) || IsPointOnOtherPanel(nX, nY)) {
		if (eMouseEvent == MouseEvent_BtnDblClk && !m_pCropPanel->GetControl(CCropPanel::ID_slAngle)->GetPosition().PtInRect(CPoint(nX, nY))) {
			// two fast clicks on a button
			::SetCapture(m_pMainDlg->GetHWND());
			eMouseEvent = MouseEvent_BtnDown;
		}
		return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
	}
	if (eMouseEvent == MouseEvent_BtnDblClk) {
		if (HitTest(nX, nY) == Handle_Move) {
			ApplyPending();
		}
		return true;
	}

	m_eDragged = HitTest(nX, nY);
	m_bDragMoved = false;
	m_dragStart = CPoint(nX, nY);
	m_dDragStartX = (nX - m_dOriginX) / m_dScaleX;
	m_dDragStartY = (nY - m_dOriginY) / m_dScaleY;
	m_dragFrame = m_frame;
	return true;
}

bool CCropPanelCtl::OnMouseMove(int nX, int nY) {
	if (m_eDragged != Handle_None) {
		if ((::GetKeyState(VK_LBUTTON) & 0x8000) == 0) {
			EndDragging(false); // mouse button was released while another window had the mouse capture
		} else {
			DoDragging(nX, nY);
		}
		SetMouseCursor(nX, nY);
		return true;
	}
	bool bHandled = CPanelController::OnMouseMove(nX, nY);
	if (!m_pMainDlg->IsPanMouseCursorSet()) {
		SetMouseCursor(nX, nY);
	}
	return bHandled;
}

bool CCropPanelCtl::MouseCursorCaptured() {
	return true; // mouse cursor is set in OnMouseMove
}

void CCropPanelCtl::DoDragging(int nX, int nY) {
	int nMinDistance = HelpersGUI::ScaleToScreen(MIN_DRAG_DISTANCE);
	if (!m_bDragMoved && abs(nX - m_dragStart.x) < nMinDistance && abs(nY - m_dragStart.y) < nMinDistance) {
		return;
	}
	m_bDragMoved = true;

	double dX = (nX - m_dOriginX) / m_dScaleX, dY = (nY - m_dOriginY) / m_dScaleY;
	double dMoveX = dX - m_dDragStartX, dMoveY = dY - m_dDragStartY;
	const Frame& start = m_dragFrame;

	double dFixedWidth, dFixedHeight;
	bool bFixedSize = GetFixedSize(dFixedWidth, dFixedHeight);
	if (m_eDragged == Handle_Move || (m_eDragged == Handle_New && bFixedSize)) {
		if (m_eDragged == Handle_New) {
			dMoveX = dX - (start.left + start.right) * 0.5;
			dMoveY = dY - (start.top + start.bottom) * 0.5;
		}
		// move in both directions independently, allows to slide along the border
		Frame moved = Constrain(start, Frame(start.left + dMoveX, start.top, start.right + dMoveX, start.bottom));
		SetFrame(Constrain(moved, Frame(moved.left, start.top + dMoveY, moved.right, start.bottom + dMoveY)));
		InvalidateMainDlg();
		return;
	}

	double dRatio = GetRatio();
	int nColumn = m_eDragged % 3, nRow = m_eDragged / 3; // 0: left/top is dragged, 2: right/bottom is dragged
	double dFixedX, dFixedY; // corner that is not moved
	if (m_eDragged == Handle_New) {
		// start at a position inside the image
		double dCenterX = m_imageSize.cx * 0.5, dCenterY = m_imageSize.cy * 0.5;
		double dFactor = 1;
		dFixedX = Limit(0, m_dDragStartX, m_imageSize.cx);
		dFixedY = Limit(0, m_dDragStartY, m_imageSize.cy);
		while (!IsValidPoint(dFixedX, dFixedY) && dFactor > 0) {
			dFactor -= 0.01;
			dFixedX = dCenterX + (Limit(0, m_dDragStartX, m_imageSize.cx) - dCenterX) * dFactor;
			dFixedY = dCenterY + (Limit(0, m_dDragStartY, m_imageSize.cy) - dCenterY) * dFactor;
		}
		nColumn = nRow = 2;
	} else {
		dFixedX = (nColumn == 0) ? start.right : start.left;
		dFixedY = (nRow == 0) ? start.bottom : start.top;
		// position of the dragged corner
		dX = ((nColumn == 0) ? start.left : start.right) + dMoveX;
		dY = ((nRow == 0) ? start.top : start.bottom) + dMoveY;
	}

	if (nColumn != 1 && nRow != 1) {
		// corner
		double dWidth = max(MIN_FRAME_SIZE, fabs(dX - dFixedX)), dHeight = max(MIN_FRAME_SIZE, fabs(dY - dFixedY));
		double dSignX = (dX < dFixedX) ? -1 : 1, dSignY = (dY < dFixedY) ? -1 : 1;
		if (dRatio > 0) {
			dWidth = max(dWidth, dHeight * dRatio);
			dHeight = dWidth / dRatio;
			Frame wanted(min(dFixedX, dFixedX + dSignX * dWidth), min(dFixedY, dFixedY + dSignY * dHeight),
				max(dFixedX, dFixedX + dSignX * dWidth), max(dFixedY, dFixedY + dSignY * dHeight));
			SetFrame(Constrain(Frame(dFixedX, dFixedY, dFixedX, dFixedY), wanted));
		} else {
			// both directions are independent
			double dOtherX = dFixedX + dSignX * dWidth, dOtherY = dFixedY + dSignY * dHeight;
			Frame valid = Constrain(Frame(dFixedX, dFixedY, dFixedX, dFixedY), Frame(min(dFixedX, dOtherX), dFixedY, max(dFixedX, dOtherX), dFixedY));
			SetFrame(Constrain(valid, Frame(valid.left, min(dFixedY, dOtherY), valid.right, max(dFixedY, dOtherY))));
		}
	} else if (nColumn != 1) {
		// left or right border
		double dWidth = max(MIN_FRAME_SIZE, (nColumn == 0) ? dFixedX - dX : dX - dFixedX);
		double dHeight = (dRatio > 0) ? dWidth / dRatio : start.Height();
		double dCenterY = (start.top + start.bottom) * 0.5;
		Frame wanted((nColumn == 0) ? dFixedX - dWidth : dFixedX, dCenterY - dHeight * 0.5, (nColumn == 0) ? dFixedX : dFixedX + dWidth, dCenterY + dHeight * 0.5);
		SetFrame(Constrain((dRatio > 0) ? Frame(dFixedX, dCenterY, dFixedX, dCenterY) : Frame(dFixedX, start.top, dFixedX, start.bottom), wanted));
	} else {
		// top or bottom border
		double dHeight = max(MIN_FRAME_SIZE, (nRow == 0) ? dFixedY - dY : dY - dFixedY);
		double dWidth = (dRatio > 0) ? dHeight * dRatio : start.Width();
		double dCenterX = (start.left + start.right) * 0.5;
		Frame wanted(dCenterX - dWidth * 0.5, (nRow == 0) ? dFixedY - dHeight : dFixedY, dCenterX + dWidth * 0.5, (nRow == 0) ? dFixedY : dFixedY + dHeight);
		SetFrame(Constrain((dRatio > 0) ? Frame(dCenterX, dFixedY, dCenterX, dFixedY) : Frame(start.left, dFixedY, start.right, dFixedY), wanted));
	}
	InvalidateMainDlg();
}

void CCropPanelCtl::EndDragging(bool bCancel) {
	// a new frame at the border of the image can be too small
	if (bCancel || m_frame.Width() < 1 || m_frame.Height() < 1) {
		SetFrame(m_dragFrame);
	}
	m_eDragged = Handle_None;
	InvalidateMainDlg();
}

void CCropPanelCtl::SetMouseCursor(int nX, int nY) {
	LPCTSTR sCursor = IDC_ARROW;
	EHandle eHandle = m_eDragged;
	if (eHandle == Handle_None && !m_pCropPanel->PanelRect().PtInRect(CPoint(nX, nY)) && !IsPointOnOtherPanel(nX, nY)) {
		eHandle = HitTest(nX, nY);
	}
	switch (eHandle) {
	case Handle_TopLeft:
	case Handle_BottomRight:
		sCursor = IDC_SIZENWSE;
		break;
	case Handle_TopRight:
	case Handle_BottomLeft:
		sCursor = IDC_SIZENESW;
		break;
	case Handle_Left:
	case Handle_Right:
		sCursor = IDC_SIZEWE;
		break;
	case Handle_Top:
	case Handle_Bottom:
		sCursor = IDC_SIZENS;
		break;
	case Handle_Move:
		sCursor = IDC_SIZEALL;
		break;
	case Handle_New:
		sCursor = IDC_CROSS;
		break;
	}
	::SetCursor(::LoadCursor(NULL, sCursor));
}

void CCropPanelCtl::OnMouseWheel(int nDelta) {
	double dSteps = (double)nDelta / WHEEL_DELTA;
	m_dAngle = Limit(-45, floor((m_dAngle + dSteps * WHEEL_ANGLE) * 10 + 0.5) / 10, 45);
	InvalidateMainDlg();
}

bool CCropPanelCtl::OnKeyDown(unsigned int nVirtualKey, bool bShift, bool bAlt, bool bCtrl) {
	if (nVirtualKey == VK_ESCAPE) {
		if (m_eDragged != Handle_None) {
			EndDragging(true);
		} else {
			m_pMainDlg->GetModeBarCtl()->SwitchToView();
		}
		return true;
	}
	if (m_eDragged != Handle_None) {
		return true;
	}
	if (nVirtualKey == VK_RETURN && !bCtrl && !bAlt && !bShift) {
		ApplyPending();
		return true;
	}
	if (bCtrl && !bAlt && !bShift && nVirtualKey == 'C') {
		Copy();
		return true;
	}
	if (!bCtrl && !bAlt && nVirtualKey >= VK_LEFT && nVirtualKey <= VK_DOWN) {
		double dStep = bShift ? 10 : 1;
		double dMoveX = (nVirtualKey == VK_LEFT) ? -dStep : (nVirtualKey == VK_RIGHT) ? dStep : 0;
		double dMoveY = (nVirtualKey == VK_UP) ? -dStep : (nVirtualKey == VK_DOWN) ? dStep : 0;
		SetFrame(Constrain(m_frame, Frame(m_frame.left + dMoveX, m_frame.top + dMoveY, m_frame.right + dMoveX, m_frame.bottom + dMoveY)));
		InvalidateMainDlg();
		return true;
	}

	int nCommand = m_pMainDlg->GetKeyMap()->GetCommandIdForKey(nVirtualKey, bAlt, bCtrl, bShift);
	if (IsViewCommand(nCommand)) {
		m_pMainDlg->ExecuteCommand(nCommand);
	} else {
		ExecuteImageCommand(nCommand);
	}
	return true; // all other keys are ignored in crop mode
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Panel
/////////////////////////////////////////////////////////////////////////////////////////////

void CCropPanelCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	if (!IsVisible() || CurrentImage() == NULL) {
		return;
	}
	UpdateFrame();
	m_pCropPanel->SetRatio(GetRatioButton(), GetRatioText());
	CSize size = GetPixelRect().Size();
	CString sSize;
	sSize.Format(_T("%d \x00D7 %d"), size.cx, size.cy);
	m_pCropPanel->SetSizeText(sSize);
	m_pCropPanel->GetButton(CCropPanel::ID_btnApply)->SetShow(HasPendingChanges(), false);
}

static const struct { int nButtonID; int nCommand; CSize Ratio; } RATIO_BUTTONS[] = {
	{ CCropPanel::ID_btnRatioFree, IDM_CROPMODE_FREE, CSize(0, 0) }, { CCropPanel::ID_btnRatioImage, IDM_CROPMODE_IMAGE, CSize(0, 0) },
	{ CCropPanel::ID_btnRatio1_1, IDM_CROPMODE_1_1, CSize(1, 1) }, { CCropPanel::ID_btnRatio4_3, IDM_CROPMODE_4_3, CSize(4, 3) },
	{ CCropPanel::ID_btnRatio3_2, IDM_CROPMODE_3_2, CSize(3, 2) }, { CCropPanel::ID_btnRatio16_9, IDM_CROPMODE_16_9, CSize(16, 9) },
	{ CCropPanel::ID_btnRatio5_4, IDM_CROPMODE_5_4, CSize(5, 4) }
};

int CCropPanelCtl::GetRatioButton() {
	switch (m_pMainDlg->GetCropCtl()->GetCropMode()) {
	case CCropCtl::CM_Free:
		return CCropPanel::ID_btnRatioFree;
	case CCropCtl::CM_FixedAspectRatioImage:
		return CCropPanel::ID_btnRatioImage;
	case CCropCtl::CM_FixedAspectRatio: {
		CSize ratio = m_pMainDlg->GetCropCtl()->GetCropRectAspectRatio();
		for (const auto& button : RATIO_BUTTONS) {
			if (button.Ratio == ratio || button.Ratio == CSize(ratio.cy, ratio.cx)) return button.nButtonID;
		}
		break;
	}
	}
	return CCropPanel::ID_btnRatioMore;
}

void CCropPanelCtl::SelectRatio(int nButtonID) {
	if (nButtonID == GetRatioButton() && m_pMainDlg->GetCropCtl()->GetCropMode() == CCropCtl::CM_FixedAspectRatio) {
		m_bRatioReversed = !m_bRatioReversed;
		ApplyRatio();
		InvalidateMainDlg();
		return;
	}
	for (const auto& button : RATIO_BUTTONS) {
		if (button.nButtonID == nButtonID) {
			m_bRatioReversed = false;
			ExecuteImageCommand(button.nCommand);
		}
	}
}

void CCropPanelCtl::ShowRatioMenu() {
	HMENU hMenu = ::CreatePopupMenu();
	if (hMenu == NULL) {
		return;
	}
	m_pMainDlg->GetCropCtl()->FillCropModeMenu(hMenu);
	if (m_pMainDlg->GetCropCtl()->GetCropMode() == CCropCtl::CM_FixedAspectRatio) {
		::AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
		::AppendMenu(hMenu, MF_STRING, ID_REVERSE_RATIO, CNLS::GetString(_T("Swap width and height")));
	}
	CRect buttonRect = m_pCropPanel->GetButton(CCropPanel::ID_btnRatioMore)->GetPosition();
	CPoint pos(buttonRect.right, buttonRect.bottom + HelpersGUI::ScaleToScreen(4));
	m_pMainDlg->ClientToScreen(&pos);
	int nCommand = m_pMainDlg->TrackPopupMenu(pos, hMenu, NULL, TPM_RIGHTALIGN);
	::DestroyMenu(hMenu);
	if (nCommand == ID_REVERSE_RATIO) {
		m_bRatioReversed = !m_bRatioReversed;
		ApplyRatio();
		InvalidateMainDlg();
	} else if (nCommand > 0) {
		m_bRatioReversed = false;
		ExecuteImageCommand(nCommand);
	}
}

void CCropPanelCtl::OnButton(void* pContext, int nParameter, CButtonCtrl & sender) {
	CCropPanelCtl* pThis = (CCropPanelCtl*)pContext;
	if (sender.IsGrayed()) {
		return;
	}
	pThis->m_pCropPanel->GetTooltipMgr().RemoveActiveTooltip();
	switch (nParameter) {
	case CCropPanel::ID_btnRatioMore:
		pThis->ShowRatioMenu();
		break;
	case CCropPanel::ID_btnRotateLeft:
		pThis->ExecuteImageCommand(IDM_ROTATE_270);
		break;
	case CCropPanel::ID_btnRotateRight:
		pThis->ExecuteImageCommand(IDM_ROTATE_90);
		break;
	case CCropPanel::ID_btnMirrorH:
		pThis->ExecuteImageCommand(IDM_MIRROR_H);
		break;
	case CCropPanel::ID_btnMirrorV:
		pThis->ExecuteImageCommand(IDM_MIRROR_V);
		break;
	case CCropPanel::ID_btnPerspective:
		pThis->ExecuteImageCommand(IDM_PERSPECTIVE);
		break;
	case CCropPanel::ID_btnResize:
		pThis->ExecuteImageCommand(IDM_CHANGESIZE);
		break;
	case CCropPanel::ID_btnApply:
		pThis->ApplyPending();
		break;
	default:
		if (nParameter < CCropPanel::ID_btnRatioMore) pThis->SelectRatio(nParameter);
		break;
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Painting of the frame
/////////////////////////////////////////////////////////////////////////////////////////////

// Blends the given rectangle with a gray value
static void BlendRect(void* pDIB, CSize size, CRect rect, int nGray, int nAlpha) {
	rect.IntersectRect(&rect, CRect(0, 0, size.cx, size.cy));
	int nAdd = nGray * nAlpha + 128;
	int nFactor = 256 - nAlpha;
	for (int y = rect.top; y < rect.bottom; y++) {
		unsigned char* pPixel = (unsigned char*)pDIB + ((size_t)y * size.cx + rect.left) * 4;
		for (int x = rect.left; x < rect.right; x++) {
			pPixel[0] = (unsigned char)((pPixel[0] * nFactor + nAdd) >> 8);
			pPixel[1] = (unsigned char)((pPixel[1] * nFactor + nAdd) >> 8);
			pPixel[2] = (unsigned char)((pPixel[2] * nFactor + nAdd) >> 8);
			pPixel += 4;
		}
	}
}

void* CCropPanelCtl::GetDIBWithFrame(void* pDIB, CSize fullSize, CSize clippedSize, CPoint offsetsInImage, CPoint dibStart) {
	if (pDIB == NULL || CurrentImage() == NULL) {
		return pDIB;
	}
	UpdateFrame();
	m_dScaleX = (double)fullSize.cx / CurrentImage()->OrigWidth();
	m_dScaleY = (double)fullSize.cy / CurrentImage()->OrigHeight();
	m_dOriginX = dibStart.x - offsetsInImage.x;
	m_dOriginY = dibStart.y - offsetsInImage.y;

	size_t nSize = (size_t)clippedSize.cx * clippedSize.cy * 4;
	if (nSize > m_nDIBSize) {
		delete[] (char*)m_pDIB;
		m_pDIB = new(std::nothrow) char[nSize];
		m_nDIBSize = (m_pDIB == NULL) ? 0 : nSize;
	}
	if (m_pDIB == NULL) {
		return pDIB;
	}
	memcpy(m_pDIB, pDIB, nSize);

	CRect frame(Helpers::RoundToInt(m_frame.left * m_dScaleX) - offsetsInImage.x, Helpers::RoundToInt(m_frame.top * m_dScaleY) - offsetsInImage.y,
		Helpers::RoundToInt(m_frame.right * m_dScaleX) - offsetsInImage.x, Helpers::RoundToInt(m_frame.bottom * m_dScaleY) - offsetsInImage.y);

	// Darken the area that is cut off
	const int DARK = 150;
	BlendRect(m_pDIB, clippedSize, CRect(0, 0, clippedSize.cx, frame.top), 0, DARK);
	BlendRect(m_pDIB, clippedSize, CRect(0, max(0, frame.bottom), clippedSize.cx, clippedSize.cy), 0, DARK);
	BlendRect(m_pDIB, clippedSize, CRect(0, max(0, frame.top), frame.left, min((int)clippedSize.cy, frame.bottom)), 0, DARK);
	BlendRect(m_pDIB, clippedSize, CRect(max(0, frame.right), max(0, frame.top), clippedSize.cx, min((int)clippedSize.cy, frame.bottom)), 0, DARK);

	// Lines at one and two thirds, with a dark line beside for bright images
	int nLine = max(1, HelpersGUI::ScaleToScreen(1));
	for (int i = 1; i <= 2; i++) {
		int nX = frame.left + frame.Width() * i / 3, nY = frame.top + frame.Height() * i / 3;
		BlendRect(m_pDIB, clippedSize, CRect(nX + nLine, frame.top, nX + 2 * nLine, frame.bottom), 0, 60);
		BlendRect(m_pDIB, clippedSize, CRect(frame.left, nY + nLine, frame.right, nY + 2 * nLine), 0, 60);
		BlendRect(m_pDIB, clippedSize, CRect(nX, frame.top, nX + nLine, frame.bottom), 255, 140);
		BlendRect(m_pDIB, clippedSize, CRect(frame.left, nY, frame.right, nY + nLine), 255, 140);
	}

	// Border
	for (int i = 0; i < 2; i++) {
		int nGray = (i == 0) ? 0 : 255, nAlpha = (i == 0) ? 90 : 230;
		CRect border(frame);
		if (i == 0) border.DeflateRect(nLine, nLine);
		BlendRect(m_pDIB, clippedSize, CRect(border.left, border.top, border.right, border.top + nLine), nGray, nAlpha);
		BlendRect(m_pDIB, clippedSize, CRect(border.left, border.bottom - nLine, border.right, border.bottom), nGray, nAlpha);
		BlendRect(m_pDIB, clippedSize, CRect(border.left, border.top + nLine, border.left + nLine, border.bottom - nLine), nGray, nAlpha);
		BlendRect(m_pDIB, clippedSize, CRect(border.right - nLine, border.top + nLine, border.right, border.bottom - nLine), nGray, nAlpha);
	}

	// Brackets at the corners and in the middle of the borders
	double dFixedWidth, dFixedHeight;
	if (!GetFixedSize(dFixedWidth, dFixedHeight)) {
		int nWidth = HelpersGUI::ScaleToScreen(BRACKET_WIDTH);
		int nLengthX = min(HelpersGUI::ScaleToScreen(BRACKET_LENGTH), frame.Width() / 3), nLengthY = min(HelpersGUI::ScaleToScreen(BRACKET_LENGTH), frame.Height() / 3);
		for (int i = 0; i < 2; i++) {
			int nGrow = (i == 0) ? nLine : 0; // dark outline first
			int nGray = (i == 0) ? 0 : 255, nAlpha = (i == 0) ? 110 : 256;
			for (int nPos = 0; nPos < 3; nPos++) {
				int nLeft = (nPos == 0) ? frame.left : (nPos == 1) ? (frame.left + frame.right - nLengthX) / 2 : frame.right - nLengthX;
				int nTop = (nPos == 0) ? frame.top : (nPos == 1) ? (frame.top + frame.bottom - nLengthY) / 2 : frame.bottom - nLengthY;
				CRect rects[] = {
					CRect(nLeft, frame.top, nLeft + nLengthX, frame.top + nWidth), CRect(nLeft, frame.bottom - nWidth, nLeft + nLengthX, frame.bottom),
					CRect(frame.left, nTop, frame.left + nWidth, nTop + nLengthY), CRect(frame.right - nWidth, nTop, frame.right, nTop + nLengthY)
				};
				for (int j = 0; j < 4; j++) {
					rects[j].InflateRect(nGrow, nGrow);
					BlendRect(m_pDIB, clippedSize, rects[j], nGray, nAlpha);
				}
			}
		}
	}
	return m_pDIB;
}
