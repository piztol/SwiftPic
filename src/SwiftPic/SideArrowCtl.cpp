#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "SideArrowCtl.h"
#include "PanelMgr.h"
#include "NavigationPanelCtl.h"
#include "ZoomNavigatorCtl.h"
#include "FileList.h"
#include "TimerEventIDs.h"
#include "HelpersGUI.h"
#include "UITheme.h"

static const int ARROW_SIZE = 64;
static const int ARROW_MARGIN = 32;
static const int ARROW_ICON_SIZE = 32;
static const double ARROW_OPACITY = 0.88;
static const int MIN_NEAR_WIDTH = 112;
static const int MAX_NEAR_WIDTH = 240;
static const int MIN_AREA_WIDTH = 360; // no arrows if the image area is smaller
static const int MIN_AREA_HEIGHT = 120;
static const int HIDE_TIMEOUT = 2000; // in milliseconds

/////////////////////////////////////////////////////////////////////////////////////////////
// CSideArrowPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CSideArrowPanel::CSideArrowPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, bool bNext) : CPanel(hWnd, pNotifyMouseCapture) {
	m_bNext = bNext;
	m_bHighlight = m_bPressed = false;
}

CRect CSideArrowPanel::PanelRect() {
	CRect area = HelpersGUI::GetImageAreaRect(m_hWnd);
	int nSize = HelpersGUI::ScaleToScreen(ARROW_SIZE), nMargin = HelpersGUI::ScaleToScreen(ARROW_MARGIN);
	return CRect(CPoint(m_bNext ? area.right - nMargin - nSize : area.left + nMargin, (area.top + area.bottom - nSize) / 2), CSize(nSize, nSize));
}

bool CSideArrowPanel::IsPointInCircle(CPoint pt) {
	CRect rect = PanelRect();
	double dX = pt.x + 0.5 - (rect.left + rect.right) * 0.5, dY = pt.y + 0.5 - (rect.top + rect.bottom) * 0.5;
	return dX * dX + dY * dY <= rect.Width() * rect.Width() * 0.25;
}

void CSideArrowPanel::SetState(bool bHighlight, bool bPressed) {
	if (bHighlight != m_bHighlight || bPressed != m_bPressed) {
		m_bHighlight = bHighlight;
		m_bPressed = bPressed;
		::InvalidateRect(m_hWnd, &PanelRect(), FALSE);
	}
}

void CSideArrowPanel::OnPaint(CDC & dc, const CPoint& offset) {
	const UITheme::Palette& colors = UITheme::Colors();
	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	COLORREF fillColor = (m_bPressed && m_bHighlight) ? colors.Pressed : m_bHighlight ? colors.Field : colors.Panel;
	UITheme::FillFramedCircle(dc, rect, fillColor, colors.Control, m_bHighlight ? 1.0 : ARROW_OPACITY);
	int nIconSize = HelpersGUI::ScaleToScreen(ARROW_ICON_SIZE);
	CRect iconRect(CPoint((rect.left + rect.right - nIconSize) / 2, (rect.top + rect.bottom - nIconSize) / 2), CSize(nIconSize, nIconSize));
	UITheme::DrawIconInSquare(dc, m_bNext ? UITheme::Icon_Next : UITheme::Icon_Previous, iconRect, colors.Text);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CSideArrowCtl
/////////////////////////////////////////////////////////////////////////////////////////////

CSideArrowCtl::CSideArrowCtl(CMainDlg* pMainDlg, bool bNext) : CPanelController(pMainDlg, false) {
	m_bNext = bNext;
	m_bShown = false;
	m_lastMousePos = CPoint(-1, -1);
	m_pPanel = m_pArrow = new CSideArrowPanel(pMainDlg->GetHWND(), this, bNext);
}

CSideArrowCtl::~CSideArrowCtl() {
	delete m_pArrow;
	m_pArrow = NULL;
}

int CSideArrowCtl::TimerId() const {
	return m_bNext ? NEXT_ARROW_TIMER_EVENT_ID : PREVIOUS_ARROW_TIMER_EVENT_ID;
}

bool CSideArrowCtl::IsActive() {
	CFileList* pFileList = m_pMainDlg->GetFileList();
	if (pFileList == NULL || (pFileList->Size() < 2 && !pFileList->IsLoading()) || m_pMainDlg->IsInMovieMode() || m_pMainDlg->IsEditLayout() ||
		m_pMainDlg->IsCropping() || m_pMainDlg->GetPanelMgr()->IsModalPanelShown()) {
		return false;
	}
	CRect area = HelpersGUI::GetImageAreaRect(m_pMainDlg->GetHWND());
	return area.Width() >= HelpersGUI::ScaleToScreen(MIN_AREA_WIDTH) && area.Height() >= HelpersGUI::ScaleToScreen(MIN_AREA_HEIGHT);
}

bool CSideArrowCtl::IsCovered() {
	CRect rect;
	return (m_pMainDlg->GetNavPanelCtl()->IsActive() && rect.IntersectRect(PanelRect(), m_pMainDlg->GetNavPanelCtl()->PanelRect())) ||
		(m_pMainDlg->GetZoomNavigatorCtl()->IsVisible() && rect.IntersectRect(PanelRect(), m_pMainDlg->GetZoomNavigatorCtl()->PanelRect()));
}

bool CSideArrowCtl::IsVisible() {
	return m_bShown && IsActive() && !IsCovered();
}

void CSideArrowCtl::SetVisible(bool bVisible) {
	if (!bVisible) {
		::KillTimer(m_pMainDlg->GetHWND(), TimerId());
		m_pArrow->SetState(false, m_pArrow->IsPressed());
	}
	if (bVisible != m_bShown) {
		m_bShown = bVisible;
		::InvalidateRect(m_pMainDlg->GetHWND(), &PanelRect(), FALSE);
	}
}

bool CSideArrowCtl::IsNear(CPoint pt) {
	CRect area = HelpersGUI::GetImageAreaRect(m_pMainDlg->GetHWND());
	int nWidth = min(HelpersGUI::ScaleToScreen(MAX_NEAR_WIDTH), max(HelpersGUI::ScaleToScreen(MIN_NEAR_WIDTH), area.Width() / 5));
	if (m_bNext) area.left = area.right - nWidth; else area.right = area.left + nWidth;
	return area.PtInRect(pt) != FALSE;
}

bool CSideArrowCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bOnArrow = m_pArrow->IsPointInCircle(CPoint(nX, nY));
	if (eMouseEvent != MouseEvent_BtnUp) { // clicking fast also sends double clicks
		if (!bOnArrow) {
			return false; // a click on the image
		}
		m_pArrow->SetState(true, true);
		MouseCapturedOrReleased(true, NULL);
		return true;
	}
	if (!m_pArrow->IsPressed()) {
		return false;
	}
	m_pArrow->SetState(bOnArrow, false);
	MouseCapturedOrReleased(false, NULL);
	if (bOnArrow) {
		::SetTimer(m_pMainDlg->GetHWND(), TimerId(), HIDE_TIMEOUT, NULL);
		m_pMainDlg->GotoImage(m_bNext ? CMainDlg::POS_Next : CMainDlg::POS_Previous);
	}
	return true;
}

bool CSideArrowCtl::OnMouseMove(int nX, int nY) {
	// Windows also sends mouse messages without a movement, e.g. when a window is shown
	CPoint pos(nX, nY);
	if (pos != m_lastMousePos && m_pMainDlg->IsMouseOn()) {
		if (m_pArrow->IsPressed() || IsNear(pos)) {
			SetVisible(true);
			::SetTimer(m_pMainDlg->GetHWND(), TimerId(), HIDE_TIMEOUT, NULL);
		} else {
			SetVisible(false);
		}
	}
	m_lastMousePos = pos;
	if (m_bShown) {
		m_pArrow->SetState(m_pArrow->IsPointInCircle(pos), m_pArrow->IsPressed());
	}
	return m_pArrow->IsPressed(); // all other panels also need the event
}

bool CSideArrowCtl::OnTimer(int nTimerId) {
	if (nTimerId != TimerId()) {
		return false;
	}
	CPoint mousePos;
	::GetCursorPos(&mousePos);
	bool bInWindow = ::WindowFromPoint(mousePos) == m_pMainDlg->GetHWND();
	::ScreenToClient(m_pMainDlg->GetHWND(), &mousePos);
	if (!m_pArrow->IsPressed() && !(bInWindow && m_pArrow->IsPointInCircle(mousePos))) { // else wait until the mouse has left the arrow
		SetVisible(false);
	}
	return true;
}
