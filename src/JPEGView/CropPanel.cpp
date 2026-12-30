#include "StdAfx.h"
#include "CropPanel.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include "resource.h"
#include "KeyMap.h"

// All sizes are for a screen scaling of 100 %
static const int RATIO_HEIGHT = 32;
static const int RATIO_GAP = 6;
static const int RATIO_COLUMNS = 4;
static const int TOOL_HEIGHT = 52; // icon with the label below
static const int ROW_HEIGHT = 38; // icon with the label at its right side
static const int SLIDER_ROW_HEIGHT = 48;
static const int CAPTION_HEIGHT = 26;
static const int APPLY_HEIGHT = 36;
static const int PADDING_X = 20;
static const int PADDING_Y = 10;
static const int GROUP_GAP = 16;
static UITheme::EIcon s_icons[CCropPanel::NUM_CONTROLS];

CCropPanel::CCropPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, double* pdAngle) : CPanel(hWnd, pNotifyMouseCapture, true) {
	m_size = CSize(0, 0);
	m_bLayoutValid = false;
	m_bCompact = false;
	m_origin = CPoint(0, 0);

	static const LPCTSTR RATIOS[] = { _T("Free"), _T("Original"), _T("1:1"), _T("5:4"), _T("4:3"), _T("3:2"), _T("16:9"), _T("2:1") };
	for (int i = 0; i < _countof(RATIOS); i++) {
		m_labels[ID_btnRatioFree + i] = CNLS::GetString(RATIOS[i]);
		AddButton(ID_btnRatioFree + i, m_labels[ID_btnRatioFree + i]);
	}
	for (int nID = ID_btnRatio5_4; nID <= ID_btnRatio2_1; nID++) {
		GetButton(nID)->SetTooltip(CNLS::GetString(_T("Click again to swap width and height")));
	}

	CSliderDouble* pSlider = AddSlider(ID_slAngle, CNLS::GetString(_T("Straighten")), pdAngle, NULL, -45.0, 45.0, 0.0, false, false, false, HelpersGUI::ScaleToScreen(SIDE_PANEL_WIDTH - 2 * PADDING_X));
	pSlider->SetStacked(true);
	pSlider->SetValueFormat(_T("%.1f\x00B0"));

	static const struct { int nID; UITheme::EIcon eIcon; LPCTSTR sLabel; LPCTSTR sTooltip; } BUTTONS[] = {
		{ ID_btnRotateLeft, UITheme::Icon_RotateCCW, _T("Turn left"), _T("Rotate left") },
		{ ID_btnRotateRight, UITheme::Icon_RotateCW, _T("Turn right"), _T("Rotate right") },
		{ ID_btnMirrorH, UITheme::Icon_MirrorH, _T("Flip H"), _T("Mirror horizontally") },
		{ ID_btnMirrorV, UITheme::Icon_MirrorV, _T("Flip V"), _T("Mirror vertically") },
		{ ID_btnPerspective, UITheme::Icon_Perspective, _T("Perspective"), _T("Perspective") },
		{ ID_btnResize, UITheme::Icon_Resize, _T("Resize"), _T("Resize") }
	};
	for (const auto& button : BUTTONS) {
		s_icons[button.nID] = button.eIcon;
		m_labels[button.nID] = CNLS::GetString(button.sLabel);
		AddUserPaintButton(button.nID, CNLS::GetString(button.sTooltip), &PaintIconBtn, NULL, &s_icons[button.nID]);
	}
	GetButton(ID_btnResize)->SetTooltip(CString(CNLS::GetString(_T("Resize"))) + _T(" (") + CKeyMap().GetKeyStringForCommand(IDM_CHANGESIZE) + _T(")"));
	AddButton(ID_btnApply, CNLS::GetString(_T("Apply crop")));
	GetButton(ID_btnApply)->SetShow(false, false);
}

void CCropPanel::SetRatio(int nButtonID) {
	for (int nID = ID_btnRatioFree; nID <= ID_btnRatio2_1; nID++) {
		GetButton(nID)->SetActive(nID == nButtonID);
	}
}

void CCropPanel::CalculateLayout() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	auto Scale = [](int nValue) { return HelpersGUI::ScaleToScreen(nValue); };
	CSize size(Scale(SIDE_PANEL_WIDTH), max(0, clientRect.Height() - Scale(SIDE_HEADER_HEIGHT) - Scale(SIDE_FOOTER_HEIGHT)));
	if (m_bLayoutValid && m_size == size) {
		return;
	}
	m_size = size;
	m_bLayoutValid = true;
	m_captions.clear();

	// All positions are relative to the left, top corner of the panel, RepositionAll() moves the controls.
	const int nLeft = Scale(PADDING_X), nRight = size.cx - nLeft, nWidth = nRight - nLeft;
	const int nRatioHeight = 2 * Scale(RATIO_HEIGHT) + Scale(RATIO_GAP);
	int nGroupGap = Scale(GROUP_GAP);
	int nY = Scale(PADDING_Y);
	const int nApplyHeight = Scale(APPLY_HEIGHT);
	int nBase = 2 * nY + Scale(CAPTION_HEIGHT) + nRatioHeight + Scale(SLIDER_ROW_HEIGHT) + nApplyHeight;
	m_bCompact = nBase + 2 * Scale(CAPTION_HEIGHT) + Scale(TOOL_HEIGHT) + 2 * Scale(ROW_HEIGHT) + 4 * nGroupGap > size.cy;
	if (m_bCompact) {
		nGroupGap = max(Scale(2), min(nGroupGap, (size.cy - nBase - Scale(ROW_HEIGHT)) / 3));
	}
	auto AddCaption = [&](LPCTSTR sText) {
		Caption caption;
		caption.Rect = CRect(nLeft, nY, nRight, nY + Scale(CAPTION_HEIGHT - 4));
		caption.Text = CNLS::GetString(sText);
		m_captions.push_back(caption);
		nY += Scale(CAPTION_HEIGHT);
	};

	AddCaption(_T("Ratio")); // must be the first one, the size is shown on the same line
	const int nRatioGap = Scale(RATIO_GAP), nRatioWidth = (nWidth - (RATIO_COLUMNS - 1) * nRatioGap) / RATIO_COLUMNS;
	for (int i = 0; i <= ID_btnRatio2_1 - ID_btnRatioFree; i++) {
		CPoint pos(nLeft + (i % RATIO_COLUMNS) * (nRatioWidth + nRatioGap), nY + (i / RATIO_COLUMNS) * (Scale(RATIO_HEIGHT) + nRatioGap));
		GetControl(ID_btnRatioFree + i)->SetPosition(CRect(pos, CSize(nRatioWidth, Scale(RATIO_HEIGHT))));
	}
	nY += nRatioHeight + nGroupGap;

	GetControl(ID_slAngle)->SetPosition(CRect(nLeft, nY, nRight, nY + Scale(SLIDER_ROW_HEIGHT)));
	nY += Scale(SLIDER_ROW_HEIGHT) + nGroupGap;

	const int nNumTools = m_bCompact ? 6 : 4, nToolWidth = nWidth / nNumTools;
	const int nToolHeight = Scale(m_bCompact ? ROW_HEIGHT : TOOL_HEIGHT);
	if (!m_bCompact) AddCaption(_T("Rotate and flip"));
	for (int i = 0; i < 6; i++) {
		int nID = ID_btnRotateLeft + i;
		GetButton(nID)->SetLabel(m_bCompact ? _T("") : (LPCTSTR)m_labels[nID]);
		GetButton(nID)->SetLabelBelow(i < 4);
		if (i < nNumTools) {
			GetControl(nID)->SetPosition(CRect(CPoint(nLeft + i * nToolWidth, nY), CSize(nToolWidth, nToolHeight)));
		}
	}
	nY += nToolHeight + nGroupGap;
	if (!m_bCompact) {
		AddCaption(_T("More"));
		for (int nID = ID_btnPerspective; nID <= ID_btnResize; nID++) {
			GetControl(nID)->SetPosition(CRect(nLeft - Scale(6), nY, nRight + Scale(6), nY + Scale(ROW_HEIGHT)));
			nY += Scale(ROW_HEIGHT);
		}
	}

	// below the other controls, not at the bottom of a high window
	int nApplyTop = min(nY + (m_bCompact ? 0 : nGroupGap), size.cy - Scale(PADDING_Y) - nApplyHeight);
	GetControl(ID_btnApply)->SetPosition(CRect(nLeft, nApplyTop, nRight, nApplyTop + nApplyHeight));

	m_origin = CPoint(0, 0);
}

void CCropPanel::OnDPIScaleChanged() {
	m_bLayoutValid = false;
}

CRect CCropPanel::PanelRect() {
	CalculateLayout();
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nFooter = HelpersGUI::ScaleToScreen(SIDE_FOOTER_HEIGHT);
	return CRect(CPoint(clientRect.right - m_size.cx, clientRect.bottom - nFooter - m_size.cy), m_size);
}

void CCropPanel::RepositionAll() {
	CPoint origin = PanelRect().TopLeft();
	if (origin == m_origin) {
		return;
	}
	for (ControlsIterator iter = m_controls.begin(); iter != m_controls.end(); iter++) {
		CRect rect = iter->second->GetPosition();
		rect.OffsetRect(origin - m_origin);
		iter->second->SetPosition(rect);
	}
	m_origin = origin;
}

void CCropPanel::OnPaint(CDC & dc, const CPoint& offset) {
	CPanel::OnPaint(dc, offset);
	const UITheme::Palette& colors = UITheme::Colors();
	const UINT DRAW_FLAGS = DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
	HelpersGUI::SelectDefaultGUIFont(dc);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.TextDim);
	CPoint origin = PanelRect().TopLeft() + offset;
	for (size_t i = 0; i < m_captions.size(); i++) {
		CRect rect(m_captions[i].Rect);
		rect.OffsetRect(origin);
		dc.DrawText(m_captions[i].Text, m_captions[i].Text.GetLength(), &rect, DRAW_FLAGS | DT_LEFT);
		if (i == 0) {
			dc.DrawText(m_sSize, m_sSize.GetLength(), &rect, DRAW_FLAGS | DT_RIGHT);
		}
	}
	if (!m_bCompact) {
		// these open another panel or window
		int nSize = HelpersGUI::ScaleToScreen(14);
		for (int nID = ID_btnPerspective; nID <= ID_btnResize; nID++) {
			CRect rect = GetControl(nID)->GetPosition();
			rect.OffsetRect(offset);
			int nTop = (rect.top + rect.bottom - nSize) / 2, nRight = rect.right - HelpersGUI::ScaleToScreen(8);
			UITheme::DrawIconInSquare(dc, UITheme::Icon_Next, CRect(nRight - nSize, nTop, nRight, nTop + nSize), colors.TextDim);
		}
	}
}

void CCropPanel::PaintIconBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, *(UITheme::EIcon*)pContext, rect, dc.GetTextColor());
}
