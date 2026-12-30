#include "StdAfx.h"
#include "AdjustPanel.h"
#include "ProcessParams.h"
#include "HistogramCorr.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"

// All sizes are for a screen scaling of 100 %

static const int PADDING_TOP = 6;
static const int PADDING_X = 20;
static const int SLIDER_ROW_HEIGHT = 30;
static const int BUTTON_ROW_HEIGHT = 32;
static const int EXPANDER_ROW_HEIGHT = 30;
static const int CAPTION_HEIGHT = 20;
static const int CAPTION_GAP = 2;
static const int NAME_WIDTH = 88;
static const int VALUE_WIDTH = 34;
static const int RESET_BUTTON_SIZE = 22;
static const int RESET_BUTTON_GAP = 2;
static const int RESET_BUTTON_OVERHANG = 8; // into the free space at the right side of the panel
static const int SCROLL_BAR_WIDTH = 10;
static const int HISTOGRAM_HEIGHT = 46;

/////////////////////////////////////////////////////////////////////////////////////////////
// CAdjustRowCtrl
/////////////////////////////////////////////////////////////////////////////////////////////

CAdjustRowCtrl::CAdjustRowCtrl(CPanel* pPanel, EKind eKind, LPCTSTR sText) : CUICtrl(pPanel) {
	m_eKind = eKind;
	m_sText = sText;
	m_bOn = false;
	m_bEnabled = true;
	m_bPressed = false;
	m_clickHandler = NULL;
	m_pContext = NULL;
	m_nParameter = 0;
}

void CAdjustRowCtrl::SetClickHandler(RowClickedHandler* handler, void* pContext, int nParameter) {
	m_clickHandler = handler;
	m_pContext = pContext;
	m_nParameter = nParameter;
}

CSize CAdjustRowCtrl::GetMinSize() {
	CClientDC dc(m_pPanel->GetHWND());
	HelpersGUI::SelectDefaultGUIFont(dc);
	CSize size(0, 0);
	dc.GetTextExtent(m_sText, m_sText.GetLength(), &size);
	return size;
}

bool CAdjustRowCtrl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bInside = m_position.PtInRect(CPoint(nX, nY)) != FALSE;
	if (eMouseEvent == MouseEvent_BtnUp) {
		bool bClicked = m_bPressed && bInside;
		if (m_bPressed) {
			m_bPressed = false;
			m_pPanel->ReleaseMouse(this);
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
		if (bClicked && m_bEnabled && m_clickHandler != NULL) {
			m_clickHandler(m_pContext, m_nParameter);
		}
		return bClicked;
	}
	// a double click is handled as two clicks
	if (bInside && m_bEnabled) {
		m_bPressed = true;
		m_pPanel->CaptureMouse(this);
	}
	return bInside;
}

bool CAdjustRowCtrl::OnMouseMove(int nX, int nY) {
	bool bHighlight = m_bEnabled && m_position.PtInRect(CPoint(nX, nY));
	if (bHighlight != m_bHighlight) {
		m_bHighlight = bHighlight;
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
	}
	return false;
}

void CAdjustRowCtrl::Draw(CDC & dc, CRect position, bool bBlack) {
	const UITheme::Palette& colors = UITheme::Colors();
	const UINT DRAW_FLAGS = DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
	COLORREF textColor = m_bEnabled ? colors.Text : colors.TextDisabled;
	CRect textRect(position);

	switch (m_eKind) {
		case Row_Switch: {
			int nHeight = HelpersGUI::ScaleToScreen(18), nWidth = HelpersGUI::ScaleToScreen(36);
			CRect switchRect(position.right - nWidth, position.CenterPoint().y - nHeight / 2, position.right, position.CenterPoint().y - nHeight / 2 + nHeight);
			float fRadius = nHeight * 0.5f;
			COLORREF knobColor;
			if (m_bOn && m_bEnabled) {
				UITheme::FillRoundRect(dc, switchRect, fRadius, colors.Accent, colors.Accent);
				knobColor = colors.TextOnAccent;
			} else {
				UITheme::FillRoundRect(dc, switchRect, fRadius, m_bHighlight ? colors.Hover : colors.Field, m_bHighlight ? colors.Accent : colors.Control);
				knobColor = m_bEnabled ? colors.TextDim : colors.TextDisabled;
			}
			UITheme::FillCircle(dc, m_bOn ? switchRect.right - fRadius : switchRect.left + fRadius, (switchRect.top + switchRect.bottom) * 0.5f, 
				fRadius - 4 * HelpersGUI::ScreenScaling, knobColor);
			textRect.right = switchRect.left - HelpersGUI::ScaleToScreen(8);
			break;
		}
		case Row_Button: {
			bool bPressed = m_bPressed && m_bHighlight;
			UITheme::FillRoundRect(dc, position, 6 * HelpersGUI::ScreenScaling, bPressed ? colors.Pressed : m_bHighlight ? colors.Hover : colors.Field, colors.Control);
			dc.SetTextColor(textColor);
			dc.DrawText(m_sText, m_sText.GetLength(), &textRect, DRAW_FLAGS | DT_CENTER);
			return;
		}
		case Row_Link:
			textColor = m_bEnabled ? colors.Accent : colors.TextDisabled;
			break;
	}

	dc.SetTextColor(textColor);
	dc.DrawText(m_sText, m_sText.GetLength(), &textRect, DRAW_FLAGS);
	if (m_eKind == Row_Link && m_bHighlight) {
		CSize size(0, 0);
		dc.GetTextExtent(m_sText, m_sText.GetLength(), &size);
		int nY = (textRect.top + textRect.bottom + size.cy) / 2 - 1;
		CRect line(textRect.left, nY, min(textRect.right, textRect.left + size.cx), nY + max(1, (int)HelpersGUI::ScreenScaling));
		dc.FillSolidRect(&line, colors.Accent);
		dc.SetBkMode(TRANSPARENT);
	}
	if (!m_sHint.IsEmpty()) {
		CSize size(0, 0);
		dc.GetTextExtent(m_sText, m_sText.GetLength(), &size);
		textRect.left += size.cx + HelpersGUI::ScaleToScreen(10);
		if (textRect.left < textRect.right) {
			dc.SetTextColor(m_bEnabled ? colors.TextDim : colors.TextDisabled);
			dc.DrawText(m_sHint, m_sHint.GetLength(), &textRect, DRAW_FLAGS);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CAdjustScrollBar
/////////////////////////////////////////////////////////////////////////////////////////////

CAdjustScrollBar::CAdjustScrollBar(CAdjustPanel* pPanel) : CUICtrl(pPanel) {
	m_pAdjustPanel = pPanel;
	m_bDragging = false;
	m_nDragStartY = 0;
	m_nScrollAtDragStart = 0;
}

bool CAdjustScrollBar::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnUp) {
		bool bHandled = m_bDragging;
		m_bDragging = false;
		m_pPanel->ReleaseMouse(this);
		return bHandled;
	}
	if (!m_position.PtInRect(CPoint(nX, nY))) {
		return false;
	}
	m_bDragging = true;
	m_nDragStartY = nY;
	m_nScrollAtDragStart = m_pAdjustPanel->GetScrollPos();
	m_pPanel->CaptureMouse(this);
	return true;
}

bool CAdjustScrollBar::OnMouseMove(int nX, int nY) {
	if (m_bDragging) {
		if (m_position.Height() > 0) {
			m_pAdjustPanel->SetScrollPos(m_nScrollAtDragStart + ::MulDiv(nY - m_nDragStartY, m_pAdjustPanel->GetContentHeight(), m_position.Height()));
		}
		return true;
	}
	bool bHighlight = m_position.PtInRect(CPoint(nX, nY)) != FALSE;
	if (bHighlight != m_bHighlight) {
		m_bHighlight = bHighlight;
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
	}
	return false;
}

void CAdjustScrollBar::Draw(CDC & dc, CRect position, bool bBlack) {
	int nContentHeight = max(1, m_pAdjustPanel->GetContentHeight());
	int nThumbHeight = ::MulDiv(position.Height(), m_pAdjustPanel->GetVisibleHeight(), nContentHeight);
	int nThumbTop = position.top + ::MulDiv(position.Height(), m_pAdjustPanel->GetScrollPos(), nContentHeight);
	int nWidth = HelpersGUI::ScaleToScreen((m_bHighlight || m_bDragging) ? 6 : 4);
	int nCenterX = position.CenterPoint().x;
	CRect thumb(nCenterX - nWidth / 2, nThumbTop, nCenterX - nWidth / 2 + nWidth, nThumbTop + nThumbHeight);
	COLORREF color = (m_bHighlight || m_bDragging) ? UITheme::Colors().TextDim : UITheme::Colors().Track;
	UITheme::FillRoundRect(dc, thumb, nWidth * 0.5f, color, color);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CSliderResetButton
/////////////////////////////////////////////////////////////////////////////////////////////

bool CSliderResetButton::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bInside = m_position.PtInRect(CPoint(nX, nY)) != FALSE;
	if (eMouseEvent == MouseEvent_BtnUp) {
		bool bClicked = m_bPressed && bInside;
		if (m_bPressed) {
			m_bPressed = false;
			m_pPanel->ReleaseMouse(this);
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
		if (bClicked) {
			m_bHighlight = false;
			m_pSlider->SetToDefault();
		}
		return bClicked;
	}
	if (bInside) {
		m_bPressed = true;
		m_pPanel->CaptureMouse(this);
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
	}
	return bInside;
}

bool CSliderResetButton::OnMouseMove(int nX, int nY) {
	bool bHighlight = m_position.PtInRect(CPoint(nX, nY)) != FALSE;
	if (bHighlight != m_bHighlight) {
		m_bHighlight = bHighlight;
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
	}
	return false;
}

void CSliderResetButton::Draw(CDC & dc, CRect position, bool bBlack) {
	const UITheme::Palette& colors = UITheme::Colors();
	if (m_bHighlight) {
		COLORREF color = m_bPressed ? colors.Control : colors.Pressed;
		UITheme::FillRoundRect(dc, position, 5 * HelpersGUI::ScreenScaling, color, color);
	}
	int nSize = HelpersGUI::ScaleToScreen(16);
	UITheme::DrawIconInSquare(dc, UITheme::Icon_Undo, CRect(CPoint(position.CenterPoint().x - nSize / 2, position.CenterPoint().y - nSize / 2), CSize(nSize, nSize)),
		m_bHighlight ? colors.Text : colors.TextDim);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CAdjustPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CAdjustPanel::CAdjustPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CImageProcessingParams* pParams, bool* pEnableLDC, bool* pEnableContrastCorr) 
: CPanel(hWnd, pNotifyMouseCapture) {
	m_histogramRect = CRect(0, 0, 0, 0);
	m_nWidth = Scale(SIDE_PANEL_WIDTH);
	m_nScrollPos = 0;
	m_nContentHeight = 0;
	m_bShowZoomHint = false;

	m_controls[ID_scrollBar] = new CAdjustScrollBar(this);
	m_controls[ID_scrollBar]->SetShow(false, false);

	AddRow(ID_btnAutoCorrection, CAdjustRowCtrl::Row_Button, CNLS::GetString(_T("Auto correction")));
	AddInlineSlider(ID_slBrightness, _T("Brightness"), &(pParams->Gamma), NULL, 0.5, 2.0, 1.0, true, true);
	AddInlineSlider(ID_slContrast, _T("Contrast"), &(pParams->Contrast), NULL, -0.5, 0.5, 0.0);
	// a positive value makes highlights and shadows brighter
	AddInlineSlider(ID_slHighlights, _T("Highlights"), &(pParams->DarkenHighlights), NULL, -1.0, 1.0, 0.0, false, true);
	AddInlineSlider(ID_slShadows, _T("Shadows"), &(pParams->LightenShadows), NULL, -1.0, 1.0, 0.0);
	GetControl<CSliderDouble*>(ID_slHighlights)->SetAutoEnable(pEnableLDC, &(pParams->LightenShadows));
	GetControl<CSliderDouble*>(ID_slShadows)->SetAutoEnable(pEnableLDC, &(pParams->DarkenHighlights));
	AddInlineSlider(ID_slSaturation, _T("Saturation"), &(pParams->Saturation), NULL, 0.0, 2.0, 1.0);
	// warmer: more red, less blue
	AddInlineSlider(ID_slTemperature, _T("Temperature"), &(pParams->CyanRed), NULL, -COLOR_CAST_RANGE, COLOR_CAST_RANGE, 0.0);
	GetControl<CSliderDouble*>(ID_slTemperature)->SetLinkedValue(&(pParams->YellowBlue), -1.0);
	AddInlineSlider(ID_slTint, _T("Tint"), &(pParams->MagentaGreen), NULL, -COLOR_CAST_RANGE, COLOR_CAST_RANGE, 0.0, false, true);
	AddInlineSlider(ID_slSharpen, _T("Sharpen"), &(pParams->UnsharpAmount), NULL, 0.0, 3.0, 0.0);
	AddRow(ID_lnkZoom100, CAdjustRowCtrl::Row_Link, CNLS::GetString(_T("Zoom to 100 % to judge the sharpness")));
	for (int nID = ID_slBrightness; nID <= ID_slSharpen; nID++) {
		CSliderDouble* pSlider = dynamic_cast<CSliderDouble*>(GetControl(nID));
		if (pSlider != NULL) {
			pSlider->SetPercent();
			CSliderResetButton* pButton = new CSliderResetButton(this, pSlider);
			m_controls[ID_btnResetSlider + nID] = pButton;
			pButton->SetTooltip(CNLS::GetString(_T("Reset")));
		}
	}
}

void CAdjustPanel::AddRow(int nID, CAdjustRowCtrl::EKind eKind, LPCTSTR sText) {
	m_controls[nID] = new CAdjustRowCtrl(this, eKind, sText);
}

void CAdjustPanel::AddInlineSlider(int nID, LPCTSTR sName, double* pdValue, bool* pbEnable, double dMin, double dMax, double dDefaultValue,
	bool bLogarithmic, bool bInvert) {
	AddSlider(nID, CNLS::GetString(sName), pdValue, pbEnable, dMin, dMax, dDefaultValue, true, bLogarithmic, bInvert, 100)->SetInline(NAME_WIDTH, VALUE_WIDTH,
		RESET_BUTTON_SIZE + RESET_BUTTON_GAP);
}

CRect CAdjustPanel::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nTop = Scale(SIDE_HEADER_HEIGHT);
	int nBottom = Scale(SIDE_FOOTER_HEIGHT);
	return CRect(clientRect.right - m_nWidth, nTop, clientRect.right, max(nTop, clientRect.bottom - nBottom));
}

CRect CAdjustPanel::ContentRect() {
	CRect rect = PanelRect();
	rect.top += Scale(PADDING_TOP);
	return rect;
}

int CAdjustPanel::GetVisibleHeight() {
	return max(0, ContentRect().Height());
}

bool CAdjustPanel::SetScrollPos(int nScrollPos) {
	int nMaxScrollPos = max(0, m_nContentHeight - GetVisibleHeight());
	nScrollPos = max(0, min(nMaxScrollPos, nScrollPos));
	if (nScrollPos != m_nScrollPos) {
		m_nScrollPos = nScrollPos;
		RepositionAll();
		CRect rect = PanelRect();
		::InvalidateRect(m_hWnd, &rect, FALSE);
	}
	return nMaxScrollPos > 0;
}

void CAdjustPanel::OnDPIScaleChanged() {
	m_nWidth = Scale(SIDE_PANEL_WIDTH);
}

void CAdjustPanel::RepositionAll() {
	CRect panelRect = PanelRect();
	int nPadding = Scale(PADDING_X);
	int nLeft = panelRect.left + nPadding, nRight = panelRect.right - nPadding;

	// Limit the scroll position, the window or the content may have changed since the last call
	int nVisibleHeight = GetVisibleHeight();
	if (m_nContentHeight > 0) {
		m_nScrollPos = max(0, min(m_nContentHeight - nVisibleHeight, m_nScrollPos));
	}

	m_captions.clear();
	int nTop = panelRect.top + Scale(PADDING_TOP) - m_nScrollPos;
	int nY = nTop;

	auto Place = [&](int nID, int nHeight, int nIndent) {
		CUICtrl* pCtrl = GetControl(nID);
		pCtrl->SetShow(true, false);
		pCtrl->SetPosition(CRect(nLeft + nIndent, nY, nRight, nY + nHeight));
		nY += nHeight;
	};
	auto Hide = [&](int nID) {
		GetControl(nID)->SetShow(false, false);
	};
	auto Section = [&](LPCTSTR sText) {
		nY += Scale(10);
		CCaption caption;
		caption.Rect = CRect(nLeft, nY, nRight, nY + Scale(CAPTION_HEIGHT));
		caption.Text = CNLS::GetString(sText);
		m_captions.push_back(caption);
		nY += Scale(CAPTION_HEIGHT + CAPTION_GAP);
	};
	const int nSliderHeight = Scale(SLIDER_ROW_HEIGHT);

	m_histogramRect = CRect(nLeft, nY, nRight, nY + Scale(HISTOGRAM_HEIGHT));
	nY += Scale(HISTOGRAM_HEIGHT + 10);
	Place(ID_btnAutoCorrection, Scale(BUTTON_ROW_HEIGHT), 0);

	static const struct { LPCTSTR Caption; int FirstID; int LastID; } SECTIONS[] = {
		{ _T("Lighting"), ID_slBrightness, ID_slShadows }, { _T("Color"), ID_slSaturation, ID_slTint }, { _T("Detail"), ID_slSharpen, ID_slSharpen }
	};
	for (const auto& section : SECTIONS) {
		Section(section.Caption);
		for (int nID = section.FirstID; nID <= section.LastID; nID++) {
			CSliderDouble* pSlider = GetControl<CSliderDouble*>(nID);
			int nSize = Scale(RESET_BUTTON_SIZE), nRowRight = nRight + Scale(RESET_BUTTON_OVERHANG);
			CUICtrl* pButton = GetControl(ID_btnResetSlider + nID);
			pButton->SetPosition(CRect(CPoint(nRowRight - nSize, nY + (nSliderHeight - nSize) / 2), CSize(nSize, nSize)));
			pButton->SetShow(pSlider->IsChanged(), false);
			pSlider->SetShow(true, false);
			pSlider->SetPosition(CRect(nLeft, nY, nRowRight, nY + nSliderHeight));
			nY += nSliderHeight;
		}
	}
	if (m_bShowZoomHint) Place(ID_lnkZoom100, Scale(22), 0); else Hide(ID_lnkZoom100);
	nY += Scale(12);
	m_nContentHeight = nY - nTop;

	CUICtrl* pScrollBar = GetControl(ID_scrollBar);
	pScrollBar->SetShow(m_nContentHeight > nVisibleHeight, false);
	pScrollBar->SetPosition(CRect(panelRect.right - Scale(SCROLL_BAR_WIDTH) - Scale(2), panelRect.top + Scale(PADDING_TOP), panelRect.right - Scale(2), panelRect.bottom - Scale(4)));

	// The content may have become smaller, e.g. when a group has been closed
	int nMaxScrollPos = max(0, m_nContentHeight - nVisibleHeight);
	if (m_nScrollPos > nMaxScrollPos) {
		m_nScrollPos = nMaxScrollPos;
		RepositionAll();
	}
}

bool CAdjustPanel::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	GetTooltipMgr().OnMouseLButton(eMouseEvent, nX, nY);

	CPoint point(nX, nY);
	bool bInPanel = PanelRect().PtInRect(point) != FALSE;
	CUICtrl* pCtrlCapturedMouse = m_pCtrlCaptureMouse;
	if (pCtrlCapturedMouse != NULL) {
		pCtrlCapturedMouse->OnMouseLButton(eMouseEvent, nX, nY);
		return true;
	}
	if (bInPanel) {
		// controls scrolled below the header must not get mouse events when clicking on the header
		bool bInContent = ContentRect().PtInRect(point) != FALSE;
		for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
			if (iter->second->IsShown() && (bInContent || IsFixedControl(iter->first)) && iter->second->OnMouseLButton(eMouseEvent, nX, nY)) {
				break;
			}
		}
	}
	return bInPanel;
}

bool CAdjustPanel::OnMouseMove(int nX, int nY) {
	GetTooltipMgr().OnMouseMove(nX, nY);

	CUICtrl* pCtrlCapturedMouse = m_pCtrlCaptureMouse;
	if (pCtrlCapturedMouse != NULL) {
		pCtrlCapturedMouse->OnMouseMove(nX, nY);
		return true;
	}
	bool bInContent = ContentRect().PtInRect(CPoint(nX, nY)) != FALSE;
	for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		if (iter->second->IsShown()) {
			// all controls need the event to be able to remove the highlighting
			if (bInContent || IsFixedControl(iter->first)) {
				iter->second->OnMouseMove(nX, nY);
			} else {
				iter->second->OnMouseMove(-1, -1);
			}
		}
	}
	return false;
}

bool CAdjustPanel::OnMouseWheel(CPoint mousePos, int nPercents) {
	if (!ContentRect().PtInRect(mousePos)) {
		return false;
	}
	for (int nID = ID_slBrightness; nID <= ID_slSharpen; nID++) {
		if (GetControl<CSliderDouble*>(nID)->OnMouseWheel(mousePos, nPercents)) {
			return true;
		}
	}
	return false;
}

void CAdjustPanel::OnPaint(CDC & dc, const CPoint& offset) {
	RepositionAll();
	PaintBackground(dc, offset);

	const UITheme::Palette& colors = UITheme::Colors();
	HelpersGUI::SelectDefaultGUIFont(dc);
	dc.SetBkMode(TRANSPARENT);

	CRect contentRect = ContentRect();
	contentRect.OffsetRect(offset);
	int nSavedDC = dc.SaveDC();
	dc.IntersectClipRect(&contentRect);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.TextDim);
	for (size_t i = 0; i < m_captions.size(); i++) {
		CRect rect(m_captions[i].Rect);
		rect.OffsetRect(offset);
		dc.DrawText(m_captions[i].Text, m_captions[i].Text.GetLength(), &rect, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}
	if (!m_histogramRect.IsRectEmpty() && m_histogram.size() == 256) {
		CRect rect(m_histogramRect);
		rect.OffsetRect(offset);
		int nMaxValue = 1;
		for (int i = 0; i < 256; i++) {
			nMaxValue = max(m_histogram[i], nMaxValue);
		}
		double dScaling = rect.Height() / sqrt((double)nMaxValue);
		for (int i = 0; i < rect.Width(); i++) {
			int nLine = (int)(sqrt((double)m_histogram[i * 256 / rect.Width()]) * dScaling + 0.5);
			CRect column(rect.left + i, rect.bottom - nLine, rect.left + i + 1, rect.bottom);
			dc.FillSolidRect(&column, colors.Track);
		}
		CRect axis(rect.left, rect.bottom, rect.right, rect.bottom + 1);
		dc.FillSolidRect(&axis, colors.Border);
		dc.SetBkMode(TRANSPARENT);
	}
	for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		if (iter->second->IsShown() && !IsFixedControl(iter->first)) {
			iter->second->OnPaint(dc, offset);
		}
	}
	dc.RestoreDC(nSavedDC);

	for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		if (iter->second->IsShown() && IsFixedControl(iter->first)) {
			iter->second->OnPaint(dc, offset);
		}
	}
	if (m_nScrollPos > 0) {
		CRect line(contentRect.left, contentRect.top, contentRect.right, contentRect.top + max(1, (int)m_fDPIScale));
		dc.FillSolidRect(&line, colors.Border);
	}
}

void CAdjustPanel::SetHistogram(const CHistogram* pHistogram) {
	if (pHistogram == NULL) {
		m_histogram.clear();
	} else {
		m_histogram.assign(pHistogram->GetChannelGrey(), pHistogram->GetChannelGrey() + 256);
	}
}

