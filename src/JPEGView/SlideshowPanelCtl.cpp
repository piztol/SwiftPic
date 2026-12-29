#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "SlideshowPanelCtl.h"
#include "TimerEventIDs.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"

static const int BAR_HEIGHT = 48;
static const int BAR_BORDER = 6;
static const int BAR_GAP = 2;
static const int SECONDS_WIDTH = 46;
static const int ARROW_SIZE = 14;
static const int HIDE_TIMEOUT = 2000; // in milliseconds

/////////////////////////////////////////////////////////////////////////////////////////////
// CSlideshowPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CSlideshowPanel::CSlideshowPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pBottomAnchor, CMainDlg* pMainDlg)
	: CPanel(hWnd, pNotifyMouseCapture) {
	m_pBottomAnchor = pBottomAnchor;
	m_pMainDlg = pMainDlg;
	AddUserPaintButton(ID_btnPrevious, CNLS::GetString(_T("Show previous image")), &PaintPreviousBtn);
	AddUserPaintButton(ID_btnPause, &PauseTooltip, &PaintPauseBtn, NULL, this, this);
	AddUserPaintButton(ID_btnNext, CNLS::GetString(_T("Show next image")), &PaintNextBtn);
	AddUserPaintButton(ID_btnShorter, CNLS::GetString(_T("Show each image for a shorter time")), &PaintShorterBtn);
	AddUserPaintButton(ID_btnLonger, CNLS::GetString(_T("Show each image for a longer time")), &PaintLongerBtn);
	AddUserPaintButton(ID_btnEffect, CNLS::GetString(_T("Transition Effect")), &PaintEffectBtn, NULL, this);
	AddUserPaintButton(ID_btnStop, (LPCTSTR)(CString(CNLS::GetString(_T("Stop slideshow"))) + _T(" (Esc)")), &PaintStopBtn);
	GetControl<CButtonCtrl*>(ID_btnStop)->SetLabel(CNLS::GetString(_T("Stop")));
}

LPCTSTR CSlideshowPanel::EffectText(int nEffect) {
	static const LPCTSTR TEXTS[] = { _T("None"), _T("Blend"), _T("Slide") };
	return CNLS::GetString(TEXTS[max(0, min(2, nEffect))]);
}

bool CSlideshowPanel::Layout(std::map<int, CRect>* pPositions, CSize& size) {
	const int nBorder = (int)(BAR_BORDER * m_fDPIScale), nGap = (int)(BAR_GAP * m_fDPIScale);
	const int nButtonSize = (int)(BAR_HEIGHT * m_fDPIScale) - 2 * nBorder;
	int nX = nBorder;
	for (int nID = ID_btnPrevious; nID <= ID_btnStop; nID++) {
		int nWidth = nButtonSize;
		if (nID == ID_btnShorter) {
			nX += 2 * nGap;
		} else if (nID == ID_btnLonger) {
			// the time is between the two buttons
			int nSecondsWidth = (int)(SECONDS_WIDTH * m_fDPIScale);
			if (pPositions != NULL) m_secondsRect = CRect(CPoint(nX - nGap, nBorder), CSize(nSecondsWidth, nButtonSize));
			nX += nSecondsWidth - nGap;
		} else if (nID == ID_btnEffect) {
			nX += 2 * nGap;
			for (int i = 0; i < 3; i++) nWidth = max(nWidth, TextWidth(EffectText(i)) + 4 * nBorder + (int)(ARROW_SIZE * m_fDPIScale)); // the bar keeps its size
		} else if (nID == ID_btnStop) {
			nX += 2 * nGap;
			nWidth += TextWidth(CNLS::GetString(_T("Stop"))) + 2 * nBorder;
		}
		if (pPositions != NULL) (*pPositions)[nID] = CRect(CPoint(nX, nBorder), CSize(nWidth, nButtonSize));
		nX += nWidth + nGap;
	}
	size = CSize(nX - nGap + nBorder, nButtonSize + 2 * nBorder);
	return true;
}

CRect CSlideshowPanel::PanelRect() {
	CSize size;
	Layout(NULL, size);
	CRect anchorRect = m_pBottomAnchor->PanelRect();
	return CRect(CPoint((anchorRect.left + anchorRect.right - size.cx) / 2, anchorRect.bottom - HelpersGUI::ScaleToScreen(26) - size.cy), size);
}

void CSlideshowPanel::RepositionAll() {
	CSize size;
	std::map<int, CRect> positions;
	Layout(&positions, size);
	CPoint topLeft = PanelRect().TopLeft();
	for (std::map<int, CRect>::iterator iter = positions.begin(); iter != positions.end(); iter++) {
		CRect rect = iter->second;
		rect.OffsetRect(topLeft);
		GetControl(iter->first)->SetPosition(rect);
	}
}

void CSlideshowPanel::OnPaint(CDC & dc, const CPoint& offset) {
	CPanel::OnPaint(dc, offset);
	CString sSeconds;
	sSeconds.Format(CNLS::GetString(_T("%d s")), m_pMainDlg->GetSecondsPerImage());
	CRect rect(m_secondsRect);
	rect.OffsetRect(PanelRect().TopLeft() + offset);
	HelpersGUI::SelectDefaultGUIFont(dc);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(UITheme::Colors().Text);
	dc.DrawText(sSeconds, sSeconds.GetLength(), &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

LPCTSTR CSlideshowPanel::PauseTooltip(void* pContext) {
	return CNLS::GetString(((CSlideshowPanel*)pContext)->m_pMainDlg->IsSlideShowPaused() ? _T("Resume slideshow") : _T("Pause slideshow"));
}

void CSlideshowPanel::PaintPreviousBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Previous, rect, dc.GetTextColor());
}

void CSlideshowPanel::PaintPauseBtn(void* pContext, const CRect& rect, CDC& dc) {
	bool bPaused = ((CSlideshowPanel*)pContext)->m_pMainDlg->IsSlideShowPaused();
	UITheme::DrawIcon(dc, bPaused ? UITheme::Icon_Play : UITheme::Icon_Pause, rect, dc.GetTextColor());
}

void CSlideshowPanel::PaintNextBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Next, rect, dc.GetTextColor());
}

void CSlideshowPanel::PaintShorterBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Minus, rect, dc.GetTextColor());
}

void CSlideshowPanel::PaintLongerBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Plus, rect, dc.GetTextColor());
}

void CSlideshowPanel::PaintEffectBtn(void* pContext, const CRect& rect, CDC& dc) {
	CSlideshowPanel* pThis = (CSlideshowPanel*)pContext;
	LPCTSTR sText = EffectText(pThis->m_pMainDlg->GetTransitionEffect());
	int nArrow = (int)(ARROW_SIZE * pThis->m_fDPIScale), nTop = (rect.top + rect.bottom - nArrow) / 2;
	HelpersGUI::SelectDefaultGUIFont(dc);
	int nTextWidth = pThis->TextWidth(sText);
	CRect textRect(rect);
	textRect.left = (rect.left + rect.right - nTextWidth - nArrow) / 2;
	textRect.right = textRect.left + nTextWidth;
	dc.SetBkMode(TRANSPARENT);
	dc.DrawText(sText, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
	UITheme::DrawIconInSquare(dc, UITheme::Icon_ChevronDown, CRect(CPoint(textRect.right + nArrow / 4, nTop), CSize(nArrow, nArrow)), UITheme::Colors().TextDim);
}

void CSlideshowPanel::PaintStopBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Stop, rect, dc.GetTextColor());
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CSlideshowPanelCtl
/////////////////////////////////////////////////////////////////////////////////////////////

CSlideshowPanelCtl::CSlideshowPanelCtl(CMainDlg* pMainDlg, CPanel* pBottomAnchor) : CPanelController(pMainDlg, false) {
	m_bShown = false;
	m_bMenuShown = false;
	m_lastMousePos = CPoint(-1, -1);
	m_pPanel = m_pSlideshowPanel = new CSlideshowPanel(pMainDlg->m_hWnd, this, pBottomAnchor, pMainDlg);
	for (int nID = CSlideshowPanel::ID_btnPrevious; nID <= CSlideshowPanel::ID_btnStop; nID++) {
		m_pSlideshowPanel->GetControl<CButtonCtrl*>(nID)->SetButtonPressedHandler(&OnButton, this, nID);
	}
}

CSlideshowPanelCtl::~CSlideshowPanelCtl() {
	delete m_pSlideshowPanel;
	m_pSlideshowPanel = NULL;
}

bool CSlideshowPanelCtl::IsActive() {
	return m_pMainDlg->IsInMovieMode();
}

bool CSlideshowPanelCtl::IsVisible() {
	return m_bShown && IsActive();
}

void CSlideshowPanelCtl::SetVisible(bool bVisible) {
	if (!bVisible) ::KillTimer(m_pMainDlg->GetHWND(), SLIDESHOW_BAR_TIMER_EVENT_ID);
	if (bVisible != m_bShown) {
		m_bShown = bVisible;
		if (bVisible) m_pSlideshowPanel->RequestRepositioning();
		::InvalidateRect(m_pMainDlg->GetHWND(), &PanelRect(), FALSE);
	}
}

void CSlideshowPanelCtl::StartHideTimer() {
	::SetTimer(m_pMainDlg->GetHWND(), SLIDESHOW_BAR_TIMER_EVENT_ID, HIDE_TIMEOUT, NULL);
}

bool CSlideshowPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bOnPanel = PanelRect().PtInRect(CPoint(nX, nY)) != FALSE; // the click may end the slideshow
	bool bHandled = CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
	return bHandled || bOnPanel;
}

bool CSlideshowPanelCtl::OnMouseMove(int nX, int nY) {
	// Windows also sends mouse messages without a movement, e.g. when a window is shown
	CPoint pos(nX, nY);
	if (pos != m_lastMousePos && m_pMainDlg->IsMouseOn()) {
		SetVisible(true);
		StartHideTimer();
	}
	m_lastMousePos = pos;
	return IsVisible() && CPanelController::OnMouseMove(nX, nY);
}

bool CSlideshowPanelCtl::OnTimer(int nTimerId) {
	if (nTimerId != SLIDESHOW_BAR_TIMER_EVENT_ID) {
		return false;
	}
	if (m_bMenuShown) {
		return true;
	}
	CPoint mousePos;
	::GetCursorPos(&mousePos);
	::ScreenToClient(m_pMainDlg->GetHWND(), &mousePos);
	if (!PanelRect().PtInRect(mousePos)) { // else wait until the mouse has left the bar
		SetVisible(false);
		m_pMainDlg->MouseOff();
	}
	return true;
}

void CSlideshowPanelCtl::OnButton(void* pContext, int nParameter, CButtonCtrl& sender) {
	CSlideshowPanelCtl* pThis = (CSlideshowPanelCtl*)pContext;
	switch (nParameter) {
	case CSlideshowPanel::ID_btnPrevious:
		pThis->m_pMainDlg->GotoImage(CMainDlg::POS_Previous);
		break;
	case CSlideshowPanel::ID_btnPause:
		pThis->m_pMainDlg->PauseSlideShow(!pThis->m_pMainDlg->IsSlideShowPaused());
		::InvalidateRect(pThis->m_pMainDlg->GetHWND(), &(pThis->PanelRect()), FALSE);
		break;
	case CSlideshowPanel::ID_btnNext:
		pThis->m_pMainDlg->GotoImage(CMainDlg::POS_Next);
		break;
	case CSlideshowPanel::ID_btnShorter:
	case CSlideshowPanel::ID_btnLonger: {
		static const int SECONDS[] = { 1, 2, 3, 4, 5, 7, 10, 15, 20, 30, 60 };
		int nOld = pThis->m_pMainDlg->GetSecondsPerImage(), nNew = nOld;
		for (int nSeconds : SECONDS) {
			if (nParameter == CSlideshowPanel::ID_btnShorter && nSeconds < nOld) {
				nNew = nSeconds; // the largest smaller value
			} else if (nParameter == CSlideshowPanel::ID_btnLonger && nSeconds > nOld) {
				nNew = nSeconds;
				break;
			}
		}
		pThis->m_pMainDlg->SetSecondsPerImage(nNew);
		::InvalidateRect(pThis->m_pMainDlg->GetHWND(), &(pThis->PanelRect()), FALSE);
		break;
	}
	case CSlideshowPanel::ID_btnEffect:
		pThis->m_bMenuShown = true;
		pThis->m_pMainDlg->ShowTransitionMenu(sender.GetPosition());
		pThis->m_bMenuShown = false;
		pThis->StartHideTimer();
		::InvalidateRect(pThis->m_pMainDlg->GetHWND(), &(pThis->PanelRect()), FALSE);
		break;
	case CSlideshowPanel::ID_btnStop:
		pThis->SetVisible(false);
		pThis->m_pMainDlg->ExecuteCommand(IDM_STOP_MOVIE);
		break;
	}
}
