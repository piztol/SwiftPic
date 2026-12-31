#include "StdAfx.h"
#include "ModeBarPanel.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include "resource.h"
#include "KeyMap.h"

// All sizes are for a screen scaling of 100 %
static const int BUTTON_HEIGHT = 32;
static const int TAB_HEIGHT = 44;
static const int CLOSE_SIZE = 28;
static const int CLOSE_ICON_SIZE = 16;
static const int BAR_PADDING = 8;
static const int SEGMENT_PADDING = 3;

static UITheme::EIcon s_icons[CModeBarPanel::NUM_BUTTONS];

CModeBarPanel::CModeBarPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, bool bFooter) : CPanel(hWnd, pNotifyMouseCapture) {
	m_bFooter = bFooter;
	m_nHeight = HelpersGUI::ScaleToScreen(bFooter ? SIDE_FOOTER_HEIGHT : SIDE_HEADER_HEIGHT);
	m_segmentRect = CRect(0, 0, 0, 0);

	if (bFooter) {
		AddButton(ID_btnCopy, CNLS::GetString(_T("Copy")));
		GetButton(ID_btnCopy)->SetTooltip(CNLS::GetString(_T("Copy the edited image to the clipboard")));
		AddButton(ID_btnOverwrite, CNLS::GetString(_T("Save")));
		GetButton(ID_btnOverwrite)->SetTooltip(CNLS::GetString(_T("Save and overwrite the original file")));
		AddButton(ID_btnSave, CNLS::GetString(_T("Save as")));
		GetButton(ID_btnSave)->SetPrimary(true);
	} else {
		AddUserPaintButton(ID_btnBack, CNLS::GetString(_T("Back to viewing")), &PaintCloseBtn);
		GetButton(ID_btnBack)->SetRound(true);
		AddIconButton(ID_btnAdjust, UITheme::Icon_Adjust, _T("Adjust"), _T("Adjust brightness, contrast and color"));
		AddIconButton(ID_btnCrop, UITheme::Icon_Crop, _T("Crop"), _T("Crop, rotate and mirror"));
		AddIconButton(ID_btnAnnotate, UITheme::Icon_Annotate, _T("Annotate"), _T("Annotate image (lines, arrows, shapes, text, mosaic)"));
		AddIconButton(ID_btnInfo, UITheme::Icon_Info, _T("Info"), _T("Image information"));
		CKeyMap keyMap;
		GetButton(ID_btnCrop)->SetTooltip(CString(CNLS::GetString(_T("Crop, rotate and mirror"))) + _T(" (") + keyMap.GetKeyStringForCommand(IDM_CROP_MODE) + _T(")"));
		GetButton(ID_btnAnnotate)->SetTooltip(CString(CNLS::GetString(_T("Annotate image (lines, arrows, shapes, text, mosaic)"))) + _T(" (") + keyMap.GetKeyStringForCommand(IDM_ANNOTATE) + _T(")"));
		GetButton(ID_btnInfo)->SetTooltip(CString(CNLS::GetString(_T("Image information"))) + _T(" (") + keyMap.GetKeyStringForCommand(IDM_TOGGLE_INFO) + _T(")"));
		for (int nID = ID_btnAdjust; nID <= ID_btnInfo; nID++) {
			GetButton(nID)->SetSegment(true);
			GetButton(nID)->SetLabel((LPCTSTR)m_labels[nID]);
			GetButton(nID)->SetLabelBelow(true);
		}
		AddIconButton(ID_btnUndo, UITheme::Icon_Undo, NULL, _T("Undo"));
		AddIconButton(ID_btnRedo, UITheme::Icon_Redo, NULL, _T("Redo"));
		AddIconButton(ID_btnCompare, UITheme::Icon_Eye, NULL, _T("Hold to see the original image"));
		AddButton(ID_btnReset, CNLS::GetString(_T("Reset")));
		GetButton(ID_btnReset)->SetFlat(true);
		GetButton(ID_btnReset)->SetTooltip(CNLS::GetString(_T("Reset"))); // the text can be too long for the button
	}
}

void CModeBarPanel::AddIconButton(int nID, UITheme::EIcon eIcon, LPCTSTR sLabel, LPCTSTR sTooltip) {
	s_icons[nID] = eIcon;
	CString sTooltipText((sTooltip != NULL) ? CNLS::GetString(sTooltip) : (sLabel != NULL) ? CNLS::GetString(sLabel) : _T(""));
	AddUserPaintButton(nID, (LPCTSTR)sTooltipText, &PaintIconBtn, NULL, &s_icons[nID]);
	if (sLabel != NULL) {
		m_labels[nID] = CNLS::GetString(sLabel);
	}
}

CRect CModeBarPanel::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nLeft = clientRect.right - Scale(SIDE_PANEL_WIDTH);
	if (m_bFooter) {
		return CRect(nLeft, clientRect.bottom - m_nHeight, clientRect.right, clientRect.bottom);
	}
	return CRect(nLeft, 0, clientRect.right, m_nHeight + (GetButton(ID_btnUndo)->IsShown() ? Scale(SIDE_TOOLBAR_HEIGHT) : 0));
}

void CModeBarPanel::ShowToolbar(bool bShow) {
	for (int nID = ID_btnUndo; nID <= ID_btnReset; nID++) {
		GetButton(nID)->SetShow(bShow, false);
	}
}

void CModeBarPanel::RepositionAll() {
	CRect panelRect = PanelRect();
	int nPadding = Scale(BAR_PADDING), nGap = Scale(4), nButtonHeight = Scale(BUTTON_HEIGHT);

	if (m_bFooter) {
		// copy, save, save as over the full width
		int nTop = panelRect.bottom - nPadding - nButtonHeight - Scale(2);
		int nWidth = panelRect.Width() - 2 * nPadding - 2 * nGap;
		int nMinWidth = 0;
		for (int nID = ID_btnCopy; nID <= ID_btnSave; nID++) {
			nMinWidth += GetButton(nID)->GetMinSize().cx;
		}
		bool bEqual = true;
		for (int nID = ID_btnCopy; nID <= ID_btnSave; nID++) {
			bEqual = bEqual && GetButton(nID)->GetMinSize().cx <= nWidth / 3;
		}
		int nX = panelRect.left + nPadding;
		for (int nID = ID_btnCopy; nID <= ID_btnSave; nID++) {
			int nButtonWidth = bEqual ? nWidth / 3 : ::MulDiv(GetButton(nID)->GetMinSize().cx, nWidth, nMinWidth);
			int nEnd = (nID == ID_btnSave) ? panelRect.right - nPadding : nX + nButtonWidth;
			GetButton(nID)->SetPosition(CRect(nX, nTop, nEnd, nTop + nButtonHeight));
			nX = nEnd + nGap;
		}
	} else {
		int nTabHeight = Scale(TAB_HEIGHT), nSegmentPadding = Scale(SEGMENT_PADDING);
		int nTop = panelRect.top + (m_nHeight - nTabHeight) / 2;
		int nRight = panelRect.right - nPadding;
		int nCloseSize = Scale(CLOSE_SIZE), nCloseTop = panelRect.top + (m_nHeight - nCloseSize) / 2;
		GetButton(ID_btnBack)->SetPosition(CRect(nRight - nCloseSize, nCloseTop, nRight, nCloseTop + nCloseSize));
		nRight -= nCloseSize + nPadding;
		int nX = panelRect.left + nPadding;
		m_segmentRect = CRect(nX, nTop - nSegmentPadding, nRight, nTop + nTabHeight + nSegmentPadding);
		nX += nSegmentPadding;
		int nTabWidth = (m_segmentRect.Width() - 2 * nSegmentPadding) / 4;
		const int TABS[] = { ID_btnInfo, ID_btnAdjust, ID_btnCrop, ID_btnAnnotate };
		for (int nID : TABS) {
			GetButton(nID)->SetPosition(CRect(nX, nTop, nX + nTabWidth, nTop + nTabHeight));
			nX += nTabWidth;
		}
		if (!GetButton(ID_btnAdjust)->IsShown()) {
			m_segmentRect.right = m_segmentRect.left + nTabWidth + 2 * nSegmentPadding; // only the information
		}

		// below the tabs: undo and redo, reset
		nTop = panelRect.top + m_nHeight + Scale(8);
		int nIconWidth = Scale(32);
		nX = panelRect.left + nPadding;
		for (int nID = ID_btnUndo; nID <= ID_btnRedo; nID++) {
			GetButton(nID)->SetPosition(CRect(nX, nTop, nX + nIconWidth, nTop + nButtonHeight));
			nX += nIconWidth + Scale(2);
		}
		nRight = panelRect.right - nPadding;
		int nResetWidth = min(GetButton(ID_btnReset)->GetMinSize().cx, nRight - nX - nIconWidth);
		GetButton(ID_btnReset)->SetPosition(CRect(nRight - nResetWidth, nTop, nRight, nTop + nButtonHeight));
		nRight -= nResetWidth + Scale(2);
		GetButton(ID_btnCompare)->SetPosition(CRect(nRight - nIconWidth, nTop, nRight, nTop + nButtonHeight));
	}
}

void CModeBarPanel::OnPaint(CDC & dc, const CPoint& offset) {
	RepositionAll();
	PaintBackground(dc, offset);

	if (!m_bFooter) {
		const UITheme::Palette& colors = UITheme::Colors();
		CRect segmentRect(m_segmentRect);
		segmentRect.OffsetRect(offset);
		COLORREF trackColor = UITheme::IsDark() ? colors.Field : colors.Hover;
		UITheme::FillRoundRect(dc, segmentRect, (float)Scale(9), trackColor, trackColor);

		if (GetButton(ID_btnUndo)->IsShown()) {
			// separates the buttons from the tools, to avoid clicking them by accident
			CRect panelRect = PanelRect();
			panelRect.OffsetRect(offset);
			dc.FillSolidRect(panelRect.left + Scale(BAR_PADDING), panelRect.bottom - Scale(1), panelRect.Width() - 2 * Scale(BAR_PADDING), Scale(1), colors.Border);
		}
	}

	for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		if (iter->second->IsShown()) {
			iter->second->OnPaint(dc, offset);
		}
	}
}

void CModeBarPanel::PaintIconBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, *(UITheme::EIcon*)pContext, rect, dc.GetTextColor());
}

void CModeBarPanel::PaintCloseBtn(void* /*pContext*/, const CRect& rect, CDC& dc) {
	int nSize = HelpersGUI::ScaleToScreen(CLOSE_ICON_SIZE);
	CPoint topLeft((rect.left + rect.right - nSize) / 2, (rect.top + rect.bottom - nSize) / 2);
	UITheme::DrawIconInSquare(dc, UITheme::Icon_Close, CRect(topLeft, CSize(nSize, nSize)), dc.GetTextColor());
}

void CModeBarPanel::OnDPIScaleChanged() {
	m_nHeight = HelpersGUI::ScaleToScreen(m_bFooter ? SIDE_FOOTER_HEIGHT : SIDE_HEADER_HEIGHT);
}
