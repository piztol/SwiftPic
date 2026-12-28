#include "StdAfx.h"
#include "EXIFDisplay.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "HistogramCorr.h"
#include "UITheme.h"
#include "NLS.h"
#include "resource.h"
#include <math.h>

// All sizes are for a screen scaling of 100 %
static const int PADDING_X = 20;
static const int ICON_SIZE = 20;
static const int TEXT_INDENT = 32; // of the texts beside an icon
static const int BLOCK_GAP = 14;
static const int HISTOGRAM_HEIGHT = 80;
static const int MIN_HISTOGRAM_HEIGHT = 30;

static HFONT CreateFontLike(CDC& dc, double dFactor, int nWeight) {
	LOGFONT logFont{ 0 };
	::GetObject(::GetCurrentObject(dc, OBJ_FONT), sizeof(logFont), &logFont);
	logFont.lfHeight = Helpers::RoundToInt(logFont.lfHeight * dFactor);
	if (nWeight > 0) logFont.lfWeight = nWeight;
	return ::CreateFontIndirect(&logFont);
}

CEXIFDisplay::CEXIFDisplay(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, TextClickedHandler* pTextClickedHandler, void* pContext)
: CPanel(hWnd, pNotifyMouseCapture, true, true) {
	m_pHistogram = NULL;
	m_hTitleFont = NULL;
	m_hSmallFont = NULL;
	m_hVersionFont = NULL;
	m_nHoveredItem = m_nPressedItem = -1;
	m_pTextClickedHandler = pTextClickedHandler;
	m_pContext = pContext;
	AddUserPaintButton(ID_btnMap, CNLS::GetString(_T("Show on a map")), &PaintMapBtn, &OnMap, this, this);
	GetControl(ID_btnMap)->SetShow(false, false);
	AddButton(ID_btnCorrectEnding, _T(""), &OnCorrectEnding, this);
	GetControl(ID_btnCorrectEnding)->SetShow(false, false);
	AddUserPaintButton(ID_btnSettings, (LPCTSTR)(CString(CNLS::GetString(_T("Settings"))) + _T(" (Ctrl+,)")), &PaintSettingsBtn, &OnSettings, this, this);
	GetControl(ID_btnSettings)->SetShow(false, false);
}

CEXIFDisplay::~CEXIFDisplay() {
	OnDPIScaleChanged();
}

void CEXIFDisplay::OnDPIScaleChanged() {
	if (m_hTitleFont != NULL) ::DeleteObject(m_hTitleFont);
	if (m_hSmallFont != NULL) ::DeleteObject(m_hSmallFont);
	if (m_hVersionFont != NULL) ::DeleteObject(m_hVersionFont);
	m_hTitleFont = m_hSmallFont = m_hVersionFont = NULL;
}

void CEXIFDisplay::SetInfo(const CImageInfo& info) {
	if (!(info == m_info)) {
		m_info = info;
		m_nHoveredItem = m_nPressedItem = -1;
		m_items.clear();
	}
}

CRect CEXIFDisplay::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nTop = HelpersGUI::ScaleToScreen(SIDE_HEADER_HEIGHT);
	return CRect(clientRect.right - HelpersGUI::ScaleToScreen(SIDE_PANEL_WIDTH), nTop, clientRect.right, max(nTop, (int)clientRect.bottom));
}

int CEXIFDisplay::FindItem(CPoint pt) {
	CUICtrl* pMapBtn = GetControl(ID_btnMap);
	if (pMapBtn->IsShown() && pMapBtn->GetPosition().PtInRect(pt)) {
		return -1;
	}
	for (size_t i = 0; i < m_items.size(); i++) {
		if (m_items[i].Rect.PtInRect(pt)) return (int)i;
	}
	return -1;
}

bool CEXIFDisplay::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bHandled = CPanel::OnMouseLButton(eMouseEvent, nX, nY);
	if (eMouseEvent == MouseEvent_BtnDown) {
		m_nPressedItem = FindItem(CPoint(nX, nY));
	} else if (eMouseEvent == MouseEvent_BtnUp) {
		int nItem = FindItem(CPoint(nX, nY));
		if (nItem >= 0 && nItem == m_nPressedItem && m_pTextClickedHandler != NULL) {
			CTextItem item = m_items[nItem];
			m_nPressedItem = -1;
			m_pTextClickedHandler(m_pContext, item.Action, item.Text);
		}
		m_nPressedItem = -1;
	}
	// clicks on the side panel must not reach the image
	return bHandled || (PanelRect().PtInRect(CPoint(nX, nY)));
}

bool CEXIFDisplay::OnMouseMove(int nX, int nY) {
	int nItem = FindItem(CPoint(nX, nY));
	if (nItem != m_nHoveredItem) {
		m_nHoveredItem = nItem;
		CRect rect = PanelRect();
		::InvalidateRect(m_hWnd, &rect, FALSE);
	}
	return CPanel::OnMouseMove(nX, nY);
}

void CEXIFDisplay::OnPaint(CDC & dc, const CPoint& offset) {
	PaintBackground(dc, offset);

	const UITheme::Palette& colors = UITheme::Colors();
	auto Scale = [](int nValue) { return HelpersGUI::ScaleToScreen(nValue); };
	CRect panelRect = PanelRect();
	panelRect.OffsetRect(offset);
	const int nLeft = panelRect.left + Scale(PADDING_X), nRight = panelRect.right - Scale(PADDING_X);
	int nY = panelRect.top + Scale(10);

	HelpersGUI::SelectDefaultGUIFont(dc);
	HFONT hFont = (HFONT)::GetCurrentObject(dc, OBJ_FONT);
	if (m_hTitleFont == NULL) m_hTitleFont = CreateFontLike(dc, 1.25, FW_SEMIBOLD);
	if (m_hSmallFont == NULL) m_hSmallFont = CreateFontLike(dc, 0.92, 0);
	if (m_hVersionFont == NULL) m_hVersionFont = CreateFontLike(dc, 0.84, 0);
	dc.SetBkMode(TRANSPARENT);
	m_items.clear();

	// Draws wrapped text (file names have no spaces, these are broken at any character) and returns its height
	auto DrawWrapped = [&](LPCTSTR sText, HFONT hTextFont, COLORREF color, int nX, int nTop, int nTextRight, int nMaxLines, bool bDraw) {
		const UINT FLAGS = DT_NOPREFIX | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS;
		::SelectObject(dc, hTextFont);
		TEXTMETRIC metrics;
		::GetTextMetrics(dc, &metrics);
		CRect rect(nX, nTop, nTextRight, nTop);
		::DrawText(dc, sText, -1, &rect, FLAGS | DT_CALCRECT);
		rect = CRect(nX, nTop, nTextRight, nTop + min(rect.Height(), nMaxLines * (int)metrics.tmHeight));
		if (bDraw) {
			dc.SetTextColor(color);
			::DrawText(dc, sText, -1, &rect, FLAGS);
		}
		return rect.Height();
	};
	// Remembers a text that can be clicked and highlights it. An icon shows if the click does something else than copying the text.
	auto AddItem = [&](EAction eAction, LPCTSTR sText, const CRect& rect) {
		if (m_nHoveredItem == (int)m_items.size()) {
			UITheme::FillRoundRect(dc, rect, 6 * HelpersGUI::ScreenScaling, colors.Hover, colors.Hover);
			if (eAction == Action_OpenFolder || eAction == Action_Resize) {
				int nSize = Scale(16);
				UITheme::DrawIconInSquare(dc, (eAction == Action_Resize) ? UITheme::Icon_Resize : UITheme::Icon_OpenExternal,
					CRect(CPoint(rect.right - nSize - Scale(6), rect.CenterPoint().y - nSize / 2), CSize(nSize, nSize)), colors.TextDim);
			}
		}
		CTextItem item;
		item.Rect = rect;
		item.Rect.OffsetRect(-offset.x, -offset.y);
		item.Text = sText;
		item.Action = eAction;
		m_items.push_back(item);
	};
	// nTextRight is without the space for a button
	auto DrawItem = [&](EAction eAction, LPCTSTR sText, HFONT hTextFont, COLORREF color, int nX, int nTop, int nTextRight, int nMaxLines) {
		int nHeight = DrawWrapped(sText, hTextFont, color, nX, nTop, nTextRight, nMaxLines, false);
		CRect rect(nX - Scale(6), nTop - Scale(2), nTextRight + Scale(6), nTop + nHeight + Scale(2));
		AddItem(eAction, sText, rect);
		return DrawWrapped(sText, hTextFont, color, nX, nTop, nTextRight, nMaxLines, true);
	};
	// Draws an icon with one or two texts
	auto DrawBlock = [&](UITheme::EIcon eIcon, const CString& sText, const CString& sDetails, EAction eAction, bool bButton) {
		if (sText.IsEmpty() && sDetails.IsEmpty()) return;
		nY += Scale(BLOCK_GAP);
		UITheme::DrawIconInSquare(dc, eIcon, CRect(CPoint(nLeft, nY), CSize(Scale(ICON_SIZE), Scale(ICON_SIZE))), colors.TextDim);
		int nX = nLeft + Scale(TEXT_INDENT), nTextRight = nRight - (bButton ? Scale(34) : 0);
		if (bButton) {
			CUICtrl* pButton = GetControl(ID_btnMap);
			pButton->SetPosition(CRect(CPoint(nRight - Scale(26) - offset.x, nY - Scale(3) - offset.y), CSize(Scale(28), Scale(28))));
			pButton->OnPaint(dc, offset);
			dc.SetBkMode(TRANSPARENT);
		}
		if (!sText.IsEmpty()) nY += DrawItem(eAction, sText, hFont, colors.Text, nX, nY, nTextRight, 2) + Scale(1);
		if (!sDetails.IsEmpty()) nY += DrawWrapped(sDetails, m_hSmallFont, colors.TextDim, nX, nY, nRight, 2, true);
	};

	if (!m_info.Title.IsEmpty()) nY += DrawItem(Action_Copy, m_info.Title, m_hTitleFont, colors.Text, nLeft, nY, nRight, 3) + Scale(2);
	if (!m_info.Folder.IsEmpty()) {
		// long paths are shortened in the middle
		::SelectObject(dc, m_hSmallFont);
		TEXTMETRIC metrics;
		::GetTextMetrics(dc, &metrics);
		nY += Scale(3);
		AddItem(Action_OpenFolder, m_info.Folder, CRect(nLeft - Scale(6), nY - Scale(3), nRight + Scale(6), nY + metrics.tmHeight + Scale(3)));
		CRect rect(nLeft, nY, nRight - Scale(20), nY + metrics.tmHeight);
		dc.SetTextColor(colors.TextDim);
		::DrawText(dc, m_info.Folder, -1, &rect, DT_SINGLELINE | DT_NOPREFIX | DT_PATH_ELLIPSIS);
		nY = rect.bottom;
	}
	nY += Scale(4);

	CButtonCtrl* pButtonEnding = GetControl<CButtonCtrl*>(ID_btnCorrectEnding);
	pButtonEnding->SetShow(!m_info.CorrectEnding.IsEmpty(), false);
	if (!m_info.CorrectEnding.IsEmpty()) {
		nY += Scale(BLOCK_GAP);
		UITheme::DrawIconInSquare(dc, UITheme::Icon_Info, CRect(CPoint(nLeft, nY), CSize(Scale(ICON_SIZE), Scale(ICON_SIZE))), colors.TextDim);
		nY += DrawWrapped(m_info.WrongEnding, hFont, colors.Text, nLeft + Scale(TEXT_INDENT), nY, nRight, 3, true) + Scale(8);
		CString sButton;
		sButton.Format(CNLS::GetString(_T("Rename to .%s")), (LPCTSTR)m_info.CorrectEnding);
		pButtonEnding->SetText(sButton);
		::SelectObject(dc, hFont);
		CSize size(0, 0);
		dc.GetTextExtent(sButton, sButton.GetLength(), &size);
		pButtonEnding->SetPosition(CRect(CPoint(nLeft + Scale(TEXT_INDENT) - offset.x, nY - offset.y), CSize(size.cx + Scale(28), Scale(30))));
		pButtonEnding->OnPaint(dc, offset);
		dc.SetBkMode(TRANSPARENT);
		nY += Scale(30);
	}

	DrawBlock(UITheme::Icon_Image, m_info.Size, m_info.SizeDetails, Action_Resize, false);
	DrawBlock(UITheme::Icon_Calendar, m_info.Date, m_info.DateDetails, Action_Copy, false);
	DrawBlock(UITheme::Icon_Camera, m_info.Camera, m_info.CameraDetails, Action_Copy, false);

	if (!m_info.Figures.empty()) {
		nY += Scale(BLOCK_GAP);
		::SelectObject(dc, m_hSmallFont);
		CSize smallSize(0, 0), size(0, 0);
		dc.GetTextExtent(_T("Mg"), 2, &smallSize);
		::SelectObject(dc, hFont);
		dc.GetTextExtent(_T("Mg"), 2, &size);
		CRect box(nLeft, nY, nRight, nY + size.cy + smallSize.cy + Scale(18));
		UITheme::FillRoundRect(dc, box, 10 * HelpersGUI::ScreenScaling, colors.Field, colors.Field);
		int nWidth = box.Width() / (int)m_info.Figures.size();
		for (size_t i = 0; i < m_info.Figures.size(); i++) {
			const UINT FLAGS = DT_CENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
			CRect rect(box.left + (int)i * nWidth, box.top + Scale(8), box.left + ((int)i + 1) * nWidth, box.top + Scale(8) + size.cy);
			::SelectObject(dc, hFont);
			dc.SetTextColor(colors.Text);
			dc.DrawText(m_info.Figures[i].first, -1, &rect, FLAGS);
			rect = CRect(rect.left, rect.bottom + Scale(1), rect.right, rect.bottom + Scale(1) + smallSize.cy);
			::SelectObject(dc, m_hSmallFont);
			dc.SetTextColor(colors.TextDim);
			dc.DrawText(m_info.Figures[i].second, -1, &rect, FLAGS);
		}
		nY = box.bottom + Scale(2);
	}

	bool bMap = !m_info.MapURL.IsEmpty();
	GetControl(ID_btnMap)->SetShow(bMap, false);
	DrawBlock(UITheme::Icon_Place, m_info.Place, m_info.PlaceDetails, Action_Map, bMap);

	if (!m_info.Remarks.empty()) {
		nY += Scale(BLOCK_GAP);
		for (size_t i = 0; i < m_info.Remarks.size(); i++) {
			nY += DrawItem(Action_Copy, m_info.Remarks[i], m_hSmallFont, colors.TextDim, nLeft, nY, nRight, 4) + Scale(4);
		}
	}

	// histogram, smaller if there is not enough space
	nY += Scale(16);
	::SelectObject(dc, m_hSmallFont);
	CSize captionSize(0, 0);
	dc.GetTextExtent(_T("Mg"), 2, &captionSize);
	int nTop = nY + Scale(12) + captionSize.cy + Scale(8);
	int nHeight = min(Scale(HISTOGRAM_HEIGHT), panelRect.bottom - Scale(16) - nTop);
	if (m_pHistogram != NULL && nHeight >= Scale(MIN_HISTOGRAM_HEIGHT)) {
		CRect line(nLeft, nY, nRight, nY + max(1, (int)HelpersGUI::ScreenScaling));
		dc.FillSolidRect(&line, colors.Border);
		dc.SetBkMode(TRANSPARENT);
		DrawWrapped(CNLS::GetString(_T("Histogram")), m_hSmallFont, colors.TextDim, nLeft, nY + Scale(12), nRight, 1, true);
		PaintHistogram(dc, CRect(nLeft, nTop, nRight, nTop + nHeight));
		nY = nTop + nHeight;
	}

	// version of the program and button for the settings at the bottom, only if there is enough space
	::SelectObject(dc, m_hVersionFont);
	CSize versionSize(0, 0);
	dc.GetTextExtent(_T("Mg"), 2, &versionSize);
	int nVersionTop = panelRect.bottom - Scale(12) - versionSize.cy;
	if (nVersionTop >= nY + Scale(12)) {
		DrawWrapped(_T("SwiftPic ") _T(SWIFTPIC_VERSION), m_hVersionFont, colors.TextDim, nLeft, nVersionTop, nRight, 1, true);
	}
	CUICtrl* pButtonSettings = GetControl(ID_btnSettings);
	int nButtonTop = nVersionTop + versionSize.cy / 2 - Scale(14);
	pButtonSettings->SetShow(nButtonTop >= nY + Scale(6), false);
	if (pButtonSettings->IsShown()) {
		pButtonSettings->SetPosition(CRect(CPoint(nRight - Scale(24) - offset.x, nButtonTop - offset.y), CSize(Scale(28), Scale(28))));
		pButtonSettings->OnPaint(dc, offset);
	}
	::SelectObject(dc, hFont);
}

void CEXIFDisplay::PaintHistogram(CDC & dc, const CRect& rect) {
	const UITheme::Palette& colors = UITheme::Colors();
	const int* pChannelGrey = m_pHistogram->GetChannelGrey();
	int nMaxValue = 1;
	for (int i = 0; i < 256; i++) {
		nMaxValue = max(pChannelGrey[i], nMaxValue);
	}
	double dScaling = rect.Height() / sqrt((double)nMaxValue);
	for (int i = 0; i < rect.Width(); i++) {
		int nLine = (int)(sqrt((double)pChannelGrey[i * 256 / rect.Width()]) * dScaling + 0.5);
		CRect column(rect.left + i, rect.bottom - nLine, rect.left + i + 1, rect.bottom);
		dc.FillSolidRect(&column, colors.Track);
	}
	CRect axis(rect.left, rect.bottom, rect.right, rect.bottom + 1);
	dc.FillSolidRect(&axis, colors.Border);
	dc.SetBkMode(TRANSPARENT);
}

void CEXIFDisplay::OnMap(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CEXIFDisplay*)pContext)->OpenMap();
}

void CEXIFDisplay::OnCorrectEnding(void* pContext, int nParameter, CButtonCtrl & sender) {
	CEXIFDisplay* pThis = (CEXIFDisplay*)pContext;
	pThis->m_pTextClickedHandler(pThis->m_pContext, Action_CorrectEnding, CString(pThis->m_info.CorrectEnding));
}

void CEXIFDisplay::OpenMap() {
	if (!m_info.MapURL.IsEmpty()) ::ShellExecute(m_hWnd, _T("open"), m_info.MapURL, NULL, NULL, SW_SHOW);
}

void CEXIFDisplay::OnSettings(void* pContext, int nParameter, CButtonCtrl & sender) {
	CEXIFDisplay* pThis = (CEXIFDisplay*)pContext;
	pThis->m_pTextClickedHandler(pThis->m_pContext, Action_Settings, _T(""));
}

void CEXIFDisplay::PaintSettingsBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Settings, rect, dc.GetTextColor());
}

void CEXIFDisplay::PaintMapBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_OpenExternal, rect, dc.GetTextColor());
}
