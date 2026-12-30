#include "StdAfx.h"
#include "Panel.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"

/////////////////////////////////////////////////////////////////////////////////////////////
// CPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CPanel::CPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, bool bFramed, bool bClickThrough) : m_tooltipMgr(hWnd) {
	m_hWnd = hWnd;
	m_bFramed = bFramed;
	m_bClickThrough = bClickThrough;
	m_fScreenScaling = HelpersGUI::ScreenScaling;
	SetPanelScale(1.0f);
	m_pCtrlCaptureMouse = NULL;
	m_pNotifyMouseCapture = pNotifyMouseCapture;
}

CPanel::~CPanel(void) {
	ControlsIterator iter;
	for (iter = m_controls.begin( ); iter != m_controls.end( ); iter++ ) {
		delete iter->second;
	}
	m_controls.clear();
}

void CPanel::SetPanelScale(float fScale) {
	m_fPanelScale = fScale;
	m_fDPIScale = m_fScreenScaling * m_fPanelScale;
}

void CPanel::UpdateScreenScaling() {
	float fFactor = HelpersGUI::ScreenScaling / m_fScreenScaling;
	m_fScreenScaling = HelpersGUI::ScreenScaling;
	SetPanelScale(m_fPanelScale);
	ControlsIterator iter;
	for (iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		iter->second->OnScreenScalingChanged(fFactor);
	}
	OnDPIScaleChanged();
	m_tooltipMgr.RemoveActiveTooltip();
	RequestRepositioning();
}

CUICtrl* CPanel::GetControl(int nID) {
	ControlsIterator iter = m_controls.find(nID);
	if (iter == m_controls.end()) {
		return NULL;
	}
	return iter->second;
}

CSliderDouble* CPanel::AddSlider(int nID, LPCTSTR sName, double* pdValue, bool* pbEnable, 
								 double dMin, double dMax, double dDefaultValue, bool bAllowPreviewAndReset, bool bLogarithmic, bool bInvert, int nWidth) {
	CSliderDouble* pSlider = new CSliderDouble(this, sName, nWidth, pdValue, pbEnable, dMin, dMax, dDefaultValue, 
		bAllowPreviewAndReset, bLogarithmic, bInvert);
	m_controls[nID] = pSlider;
	return pSlider;
}

CTextCtrl* CPanel::AddText(int nID, LPCTSTR sTextInit, bool bEditable, TextChangedHandler* textChangedHandler, void* pContext) {
	CTextCtrl* pTextCtrl = new CTextCtrl(this, sTextInit, bEditable, textChangedHandler, pContext);
	m_controls[nID] = pTextCtrl;
	return pTextCtrl;
}

CURLCtrl* CPanel::AddURL(int nID, LPCTSTR sText, LPCTSTR sURL, bool outlineText, void* pContext) {
	CURLCtrl* pUrlCtrl = new CURLCtrl(this, sText, sURL, outlineText, pContext);
	m_controls[nID] = pUrlCtrl;
	return pUrlCtrl;
}

CButtonCtrl* CPanel::AddButton(int nID, LPCTSTR sButtonText, ButtonPressedHandler* buttonPressedHandler, void* pContext, int nParameter) {
	CButtonCtrl* pButtonCtrl = new CButtonCtrl(this, sButtonText, buttonPressedHandler, pContext, nParameter);
	m_controls[nID] = pButtonCtrl;
	return pButtonCtrl;
}

CButtonCtrl* CPanel::AddUserPaintButton(int nID, LPCTSTR sTooltip, PaintHandler* paintHandler, ButtonPressedHandler* buttonPressedHandler, 
										void* pPaintContext, void* pContext, int nParameter) {
	CButtonCtrl* pButtonCtrl = new CButtonCtrl(this, paintHandler, buttonPressedHandler, pPaintContext, pContext, nParameter);
	if (sTooltip != NULL) {
		pButtonCtrl->SetTooltip(sTooltip);
	}
	m_controls[nID] = pButtonCtrl;
	return pButtonCtrl;
}

CButtonCtrl* CPanel::AddUserPaintButton(int nID, TooltipHandler* ttHandler, PaintHandler* paintHandler, ButtonPressedHandler* buttonPressedHandler,
										void* pPaintContext, void* pContext, int nParameter) {
	CButtonCtrl* pButtonCtrl = new CButtonCtrl(this, paintHandler, buttonPressedHandler, pPaintContext, pContext, nParameter);
	pButtonCtrl->SetTooltipHandler(ttHandler, pPaintContext);
	m_controls[nID] = pButtonCtrl;
	return pButtonCtrl;
}

bool CPanel::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	m_tooltipMgr.OnMouseLButton(eMouseEvent, nX, nY);

	bool bHandled = false;
	CUICtrl* ctrlCapturedMouse = m_pCtrlCaptureMouse;
	ControlsIterator iter;
	for (iter = m_controls.begin( ); iter != m_controls.end( ); iter++ ) {
		CUICtrl* pCtrl = iter->second;
		if (pCtrl->IsShown() && (ctrlCapturedMouse == NULL || pCtrl == ctrlCapturedMouse)) {
			if (pCtrl->OnMouseLButton(eMouseEvent, nX, nY)) {
				bHandled = true;
			}
		}
	}
	if (!bHandled && !m_bClickThrough) {
		CRect panelRect = PanelRect();
		if (panelRect.PtInRect(CPoint(nX, nY))) {
			return true;
		}
	}
	return bHandled;
}

bool CPanel::OnMouseMove(int nX, int nY) {
	m_tooltipMgr.OnMouseMove(nX, nY);

	bool bHandled = false;
	CUICtrl* ctrlCapturedMouse = m_pCtrlCaptureMouse;
	ControlsIterator iter;
	for (iter = m_controls.begin( ); iter != m_controls.end( ); iter++ ) {
		CUICtrl* pCtrl = iter->second;
		if (pCtrl->IsShown() && (ctrlCapturedMouse == NULL || pCtrl == ctrlCapturedMouse)) {
			if (pCtrl->OnMouseMove(nX, nY)) {
				bHandled = true;
			}
		}
	}
	return bHandled || m_pCtrlCaptureMouse != NULL;
}

bool CPanel::MouseCursorCaptured() {
	CUICtrl* ctrlCapturedMouse = m_pCtrlCaptureMouse;
	ControlsIterator iter;
	for (iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		CUICtrl* pCtrl = iter->second;
		if (pCtrl->IsShown() && (ctrlCapturedMouse == NULL || pCtrl == ctrlCapturedMouse)) {
			if (pCtrl->MouseCursorCaptured()) {
				return true;
			}
		}
	}
	return false;
}

void CPanel::OnPaint(CDC & dc, const CPoint& offset) {
	RepositionAll();
	PaintBackground(dc, offset);
	ControlsIterator iter;
	for (iter = m_controls.begin( ); iter != m_controls.end( ); iter++ ) {
		CUICtrl* pCtrl = iter->second;
		if (pCtrl->IsShown()) {
			pCtrl->OnPaint(dc, offset);
		}
	}
}

void CPanel::PaintBackground(CDC & dc, const CPoint& offset) {
	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	UITheme::DrawPanelBackground(dc, rect, GetShape());
}

int CPanel::TextWidth(LPCTSTR sText) {
	CClientDC dc(m_hWnd);
	HFONT hOldFont = (HFONT)dc.GetCurrentFont();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CSize size(0, 0);
	dc.GetTextExtent(sText, (int)_tcslen(sText), &size);
	dc.SelectFont(hOldFont);
	return size.cx;
}

void CPanel::CaptureMouse(CUICtrl* pCtrl) {
	if (m_pCtrlCaptureMouse == NULL) {
		m_pCtrlCaptureMouse = pCtrl;
		if (m_pNotifyMouseCapture != NULL) {
			m_pNotifyMouseCapture->MouseCapturedOrReleased(true, pCtrl);
		}
	}
}

void CPanel::ReleaseMouse(CUICtrl* pCtrl) {
	if (pCtrl == m_pCtrlCaptureMouse) {
		m_pCtrlCaptureMouse = NULL;
		if (m_pNotifyMouseCapture != NULL) {
			m_pNotifyMouseCapture->MouseCapturedOrReleased(false, pCtrl);
		}
	}
}

