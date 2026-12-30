#include "StdAfx.h"
#include "FileTypesPage.h"
#include "SettingsDlg.h"
#include "SettingsProvider.h"
#include "FileExtensionsRegistry.h"
#include "MessageDlg.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include <algorithm>

static const LPCTSTR GROUPS[] = { _T("Common formats"), _T("Newer formats"), _T("Other formats"), _T("Camera RAW") };
static const int NUM_GROUPS = _countof(GROUPS);
static const int GROUP_RAW = NUM_GROUPS - 1;

static const struct { LPCTSTR Extension; int Group; } TYPES[] = {
	{ _T(".jpg"), 0 }, { _T(".jpeg"), 0 }, { _T(".png"), 0 }, { _T(".gif"), 0 }, { _T(".bmp"), 0 }, { _T(".jfif"), 0 }, { _T(".tif"), 0 }, { _T(".tiff"), 0 },
	{ _T(".webp"), 1 }, { _T(".avif"), 1 }, { _T(".heic"), 1 }, { _T(".heif"), 1 }, { _T(".hif"), 1 }, { _T(".jxl"), 1 },
	{ _T(".psd"), 2 }, { _T(".psb"), 2 }, { _T(".ico"), 2 }
};

static int Scale(int nPixels) {
	return HelpersGUI::ScaleToScreen(nPixels);
}

CFileTypesPage::CFileTypesPage(CSettingsStyle* pStyle) {
	m_pStyle = pStyle;
	m_bRawOpen = false;
	m_nHeight = m_nScrollPos = m_nSetWidth = 0;
}

CFileTypesPage::~CFileTypesPage() {
}

LRESULT CFileTypesPage::OnCreate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	m_lblTitle.Create(m_hWnd, rcDefault, CNLS::GetString(_T("File types")), WS_CHILD | WS_VISIBLE | SS_NOPREFIX);
	m_lblTitle.SetFont(m_pStyle->TitleFont);
	m_btnSettings.Create(m_hWnd, rcDefault, CNLS::GetString(_T("Default Apps Settings")), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, ID_OPEN_SETTINGS);
	m_btnSettings.SetFont(m_pStyle->Font);
	m_pStyle->PrimaryButton = m_btnSettings;

	for (const auto& entry : TYPES) {
		Type type;
		type.Extension = entry.Extension;
		type.Group = entry.Group;
		m_types.push_back(std::move(type));
	}
	// RAW formats, in the form "*.nef;*.cr2"
	CString sRaw(CSettingsProvider::This().FileEndingsRAW());
	int nPos = 0;
	for (CString sToken = sRaw.Tokenize(_T(";"), nPos); nPos >= 0; sToken = sRaw.Tokenize(_T(";"), nPos)) {
		Type type;
		type.Extension = sToken.Mid(1);
		type.Group = GROUP_RAW;
		m_types.push_back(std::move(type));
	}
	std::sort(m_types.begin() + _countof(TYPES), m_types.end(), [](const Type& a, const Type& b) { return a.Extension < b.Extension; });
	for (size_t i = 0; i < m_types.size(); i++) {
		if (m_types[i].Group == GROUP_RAW && m_btnRaw.m_hWnd == NULL) {
			m_btnRaw.Create(m_hWnd, rcDefault, CNLS::GetString(GROUPS[GROUP_RAW]), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_NOTIFY, 0, ID_RAW);
		}
		m_types[i].IsSwiftPic = false;
		m_types[i].Button.reset(new CButton());
		m_types[i].Button->Create(m_hWnd, rcDefault, CNLS::GetString(_T("Set")), WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | BS_NOTIFY, 0, (UINT)(ID_FIRST_TYPE + i));
		m_types[i].Button->SetFont(m_pStyle->Font);
	}
	return 0;
}

LRESULT CFileTypesPage::OnShowWindow(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (wParam) {
		Refresh();
	} else {
		m_sHint.Empty();
	}
	bHandled = FALSE;
	return 0;
}

void CFileTypesPage::Refresh() {
	for (Type& type : m_types) {
		bool bIsSwiftPic;
		CString sProgram = CFileExtensionsRegistration::GetProgram(type.Extension, bIsSwiftPic);
		if (sProgram.IsEmpty()) {
			sProgram = CNLS::GetString(_T("No program"));
		}
		if (type.IsSwiftPic != bIsSwiftPic) {
			m_sHint.Empty(); // done
			type.IsSwiftPic = bIsSwiftPic;
		}
		type.Program = sProgram;
	}
	Layout();
	m_btnRaw.Invalidate();
}

CString CFileTypesPage::GetSummary(bool bRawOnly) {
	int nCount = 0, nTotal = 0;
	for (const Type& type : m_types) {
		if (!bRawOnly || type.Group == GROUP_RAW) {
			nTotal++;
			if (type.IsSwiftPic) nCount++;
		}
	}
	CString sText;
	sText.Format(CNLS::GetString(_T("%d of %d open with SwiftPic")), nCount, nTotal);
	return sText;
}

void CFileTypesPage::Layout() {
	CRect rectClient;
	GetClientRect(&rectClient);
	if (rectClient.IsRectEmpty() || m_types.empty()) return;
	int nMargin = Scale(24), nRowHeight = m_pStyle->TextHeight + Scale(16), nWidth = rectClient.Width() - 2 * nMargin;

	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(m_pStyle->Font);
	CString sButton(CNLS::GetString(_T("Default Apps Settings"))), sSet(CNLS::GetString(_T("Set")));
	CSize buttonSize;
	dc.GetTextExtent(sButton, sButton.GetLength(), &buttonSize);
	CSize setSize;
	dc.GetTextExtent(sSet, sSet.GetLength(), &setSize);
	m_nSetWidth = max(Scale(44), setSize.cx + Scale(20));
	int nButtonWidth = buttonSize.cx + Scale(28), nButtonHeight = m_pStyle->TextHeight + Scale(12);

	int nY = Scale(18), nTitleHeight = (m_pStyle->TextHeight * 8) / 5 + Scale(4);
	m_lblTitle.MoveWindow(nMargin, nY - m_nScrollPos, nWidth, nTitleHeight);
	nY += nTitleHeight + Scale(8);
	m_summaryRect = CRect(nMargin, nY, max(nMargin + 1, nMargin + nWidth - nButtonWidth - Scale(16)), nY);
	dc.DrawText(m_sHint.IsEmpty() ? GetSummary(false) : m_sHint, -1, &m_summaryRect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	m_noteRect = CRect(m_summaryRect.left, m_summaryRect.bottom + Scale(2), max(nMargin + 1, nMargin + nWidth - nButtonWidth - Scale(16)), m_summaryRect.bottom + Scale(2));
	if (m_sHint.IsEmpty()) {
		dc.DrawText(CNLS::GetString(_T("Windows asks you to confirm the common types")), -1, &m_noteRect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	}
	dc.SelectFont(hOldFont);
	int nTextHeight = m_noteRect.bottom - m_summaryRect.top;
	int nHeadHeight = max(nButtonHeight, nTextHeight);
	m_summaryRect.OffsetRect(0, (nHeadHeight - nTextHeight) / 2);
	m_noteRect.OffsetRect(0, (nHeadHeight - nTextHeight) / 2);
	m_btnSettings.MoveWindow(nMargin + nWidth - nButtonWidth, nY + (nHeadHeight - nButtonHeight) / 2 - m_nScrollPos, nButtonWidth, nButtonHeight);
	nY += nHeadHeight + Scale(6);

	// two columns in each group
	m_cards.assign(NUM_GROUPS, CRect(0, 0, 0, 0));
	int nPad = Scale(6), nInner = Scale(16), nGap = Scale(32), nSetHeight = nRowHeight - Scale(6);
	int nColumnWidth = (nWidth - 2 * nInner - nGap) / 2;
	for (int nGroup = 0; nGroup < NUM_GROUPS; nGroup++) {
		bool bRaw = nGroup == GROUP_RAW;
		if (bRaw) {
			nY += Scale(12);
		} else {
			nY += Scale(10) + m_pStyle->TextHeight + Scale(5); // title
		}
		CRect& card = m_cards[nGroup];
		card = CRect(nMargin, nY, nMargin + nWidth, nY + nPad);
		if (bRaw) {
			m_btnRaw.MoveWindow(card.left + Scale(2), card.top + Scale(3) - m_nScrollPos, card.Width() - Scale(4), nRowHeight + nPad);
			card.bottom += nRowHeight + nPad;
		}
		int nIndex = 0;
		for (Type& type : m_types) {
			if (type.Group != nGroup) continue;
			if (bRaw && !m_bRawOpen) {
				type.Rect.SetRectEmpty();
				type.Button->ShowWindow(SW_HIDE);
				continue;
			}
			int nLeft = card.left + nInner + (nIndex % 2) * (nColumnWidth + nGap);
			int nTop = card.bottom + (nIndex / 2) * nRowHeight;
			type.Rect = CRect(nLeft, nTop, nLeft + nColumnWidth, nTop + nRowHeight);
			type.Button->SetWindowPos(NULL, type.Rect.right - m_nSetWidth, nTop + (nRowHeight - nSetHeight) / 2 - m_nScrollPos, m_nSetWidth, nSetHeight,
				SWP_NOZORDER | SWP_NOACTIVATE | (type.IsSwiftPic ? SWP_HIDEWINDOW : SWP_SHOWWINDOW));
			nIndex++;
		}
		card.bottom += ((nIndex + 1) / 2) * nRowHeight + (bRaw && !m_bRawOpen ? 0 : nPad);
		nY = card.bottom;
	}
	m_nHeight = nY + Scale(16);

	SCROLLINFO scrollInfo{ 0 };
	scrollInfo.cbSize = sizeof(scrollInfo);
	scrollInfo.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
	scrollInfo.nMax = m_nHeight - 1;
	scrollInfo.nPage = rectClient.Height();
	scrollInfo.nPos = m_nScrollPos;
	SetScrollInfo(SB_VERT, &scrollInfo, TRUE); // may send WM_SIZE
	ScrollTo(m_nScrollPos);
	Invalidate(FALSE);
}

void CFileTypesPage::ScrollTo(int nPos) {
	CRect rectClient;
	GetClientRect(&rectClient);
	nPos = max(0, min(nPos, m_nHeight - rectClient.Height()));
	if (nPos == m_nScrollPos) return;
	int nDelta = m_nScrollPos - nPos;
	m_nScrollPos = nPos;
	SetScrollPos(SB_VERT, nPos, TRUE);
	ScrollWindowEx(0, nDelta, NULL, NULL, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
	UpdateWindow();
}

void CFileTypesPage::MakeVisible(const CRect& rect) {
	if (::GetKeyState(VK_LBUTTON) < 0) return; // moving the clicked control away would lose the click
	CRect rectClient;
	GetClientRect(&rectClient);
	if (rect.top - Scale(40) < m_nScrollPos) {
		ScrollTo(rect.top - Scale(40));
	} else if (rect.bottom + Scale(12) > m_nScrollPos + rectClient.Height()) {
		ScrollTo(rect.bottom + Scale(12) - rectClient.Height());
	}
}

LRESULT CFileTypesPage::OnSize(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	Layout();
	return 0;
}

LRESULT CFileTypesPage::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC paintDC(m_hWnd);
	CRect rectPaint(paintDC.m_ps.rcPaint);
	if (rectPaint.IsRectEmpty()) return 0;
	CDC dc;
	dc.CreateCompatibleDC(paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(paintDC, rectPaint.Width(), rectPaint.Height());
	HBITMAP hOldBitmap = dc.SelectBitmap(bitmap);
	dc.FillRect(CRect(0, 0, rectPaint.Width(), rectPaint.Height()), m_pStyle->PageBrush);
	CPoint offset(-rectPaint.left, -m_nScrollPos - rectPaint.top);
	HFONT hOldFont = dc.SelectFont(m_pStyle->Font);
	dc.SetBkMode(TRANSPARENT);

	CRect rect(m_summaryRect);
	rect.OffsetRect(offset);
	dc.SetTextColor(m_sHint.IsEmpty() ? m_pStyle->Text : m_pStyle->Accent);
	dc.DrawText(m_sHint.IsEmpty() ? GetSummary(false) : m_sHint, -1, &rect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
	if (m_sHint.IsEmpty()) {
		rect = m_noteRect;
		rect.OffsetRect(offset);
		dc.SetTextColor(m_pStyle->TextDim);
		dc.DrawText(CNLS::GetString(_T("Windows asks you to confirm the common types")), -1, &rect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
	}

	for (int nGroup = 0; nGroup < (int)m_cards.size(); nGroup++) {
		CRect card(m_cards[nGroup]);
		card.OffsetRect(offset);
		UITheme::FillRoundRect(dc, card, (float)Scale(9), m_pStyle->Card, m_pStyle->CardBorder);
		dc.SetBkMode(TRANSPARENT);
		if (nGroup != GROUP_RAW) {
			CRect rectTitle(card.left, card.top - m_pStyle->TextHeight - Scale(5), card.right, card.top);
			dc.SelectFont(m_pStyle->GroupFont);
			dc.SetTextColor(m_pStyle->Text);
			dc.DrawText(CNLS::GetString(GROUPS[nGroup]), -1, &rectTitle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
		}
	}
	int nNameWidth = Scale(62);
	for (const Type& type : m_types) {
		if (type.Rect.IsRectEmpty()) continue;
		CRect rectText(type.Rect);
		rectText.OffsetRect(offset);
		dc.SelectFont(m_pStyle->GroupFont);
		dc.SetTextColor(m_pStyle->Text);
		dc.DrawText(type.Extension, -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		rectText.left += nNameWidth;
		int nIcon = Scale(18);
		CRect rectIcon(CPoint(rectText.right - Scale(4) - nIcon, (rectText.top + rectText.bottom - nIcon) / 2), CSize(nIcon, nIcon));
		rectText.right -= type.IsSwiftPic ? nIcon + Scale(8) : m_nSetWidth + Scale(8);
		if (type.IsSwiftPic) {
			UITheme::DrawIconInSquare(dc, UITheme::Icon_Check, rectIcon, m_pStyle->Accent);
			dc.SetBkMode(TRANSPARENT);
		}
		dc.SelectFont(m_pStyle->Font);
		dc.SetTextColor(type.IsSwiftPic ? m_pStyle->Accent : m_pStyle->TextDim);
		dc.DrawText(type.Program, -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	}
	dc.SelectFont(hOldFont);
	paintDC.BitBlt(rectPaint.left, rectPaint.top, rectPaint.Width(), rectPaint.Height(), dc, 0, 0, SRCCOPY);
	dc.SelectBitmap(hOldBitmap);
	return 0;
}

LRESULT CFileTypesPage::OnVScroll(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	SCROLLINFO scrollInfo{ 0 };
	scrollInfo.cbSize = sizeof(scrollInfo);
	scrollInfo.fMask = SIF_ALL;
	GetScrollInfo(SB_VERT, &scrollInfo);
	int nPos = m_nScrollPos;
	switch (LOWORD(wParam)) {
		case SB_LINEUP: nPos -= Scale(40); break;
		case SB_LINEDOWN: nPos += Scale(40); break;
		case SB_PAGEUP: nPos -= scrollInfo.nPage; break;
		case SB_PAGEDOWN: nPos += scrollInfo.nPage; break;
		case SB_TOP: nPos = 0; break;
		case SB_BOTTOM: nPos = m_nHeight; break;
		case SB_THUMBTRACK:
		case SB_THUMBPOSITION: nPos = scrollInfo.nTrackPos; break;
	}
	ScrollTo(nPos);
	return 0;
}

LRESULT CFileTypesPage::OnMouseWheel(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	ScrollTo(m_nScrollPos - (GET_WHEEL_DELTA_WPARAM(wParam) * Scale(90)) / WHEEL_DELTA);
	return 0;
}

LRESULT CFileTypesPage::OnCtlColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetTextColor((HDC)wParam, m_pStyle->Text);
	::SetBkColor((HDC)wParam, m_pStyle->Page);
	return (LRESULT)(HBRUSH)m_pStyle->PageBrush;
}

LRESULT CFileTypesPage::OnNotify(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	return m_pStyle->OnNotify(lParam, ((NMHDR*)lParam)->hwndFrom == m_btnSettings ? m_pStyle->Page : m_pStyle->Card, bHandled);
}

// Line of the RAW formats, shows or hides them
LRESULT CFileTypesPage::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlID != ID_RAW) {
		bHandled = FALSE;
		return FALSE;
	}
	CDCHandle dc(pDraw->hDC);
	CRect rect(pDraw->rcItem);
	dc.FillRect(&rect, m_pStyle->CardBrush);
	int nIconSize = Scale(20);
	CRect rectIcon(CPoint(rect.right - Scale(16) - nIconSize, (rect.top + rect.bottom - nIconSize) / 2), CSize(nIconSize, nIconSize));
	UITheme::DrawIconInSquare(dc, m_bRawOpen ? UITheme::Icon_ChevronUp : UITheme::Icon_ChevronDown, rectIcon, m_pStyle->TextDim);
	CRect rectText(rect.left + Scale(14), rect.top, rectIcon.left - Scale(12), rect.bottom);
	HFONT hOldFont = dc.SelectFont(m_pStyle->GroupFont);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(m_pStyle->Text);
	dc.DrawText(CNLS::GetString(GROUPS[GROUP_RAW]), -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	dc.SelectFont(m_pStyle->Font);
	dc.SetTextColor(m_pStyle->TextDim);
	dc.DrawText(GetSummary(true), -1, &rectText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	if ((pDraw->itemState & ODS_FOCUS) && (pDraw->itemState & ODS_NOFOCUSRECT) == 0) {
		dc.SetTextColor(RGB(0, 0, 0));
		dc.SetBkColor(RGB(255, 255, 255));
		dc.DrawFocusRect(&rect);
	}
	return TRUE;
}

LRESULT CFileTypesPage::OnCommand(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	int nId = LOWORD(wParam), nCode = HIWORD(wParam);
	int nIndex = nId - ID_FIRST_TYPE;
	bool bType = nIndex >= 0 && nIndex < (int)m_types.size();
	if (nCode == BN_SETFOCUS) {
		if (bType) {
			MakeVisible(m_types[nIndex].Rect);
		} else if (nId == ID_RAW) {
			MakeVisible(m_cards[GROUP_RAW]);
		}
	} else if (nCode == BN_CLICKED || nCode == BN_DOUBLECLICKED) {
		if (bType) {
			SetType(m_types[nIndex]);
		} else if (nId == ID_RAW) {
			m_bRawOpen = !m_bRawOpen;
			Layout();
			m_btnRaw.Invalidate();
			if (m_bRawOpen) ScrollTo(m_nHeight);
		} else if (nId == ID_OPEN_SETTINGS && Register()) {
			m_sHint.Empty();
			OpenWindowsSettings();
		}
	}
	return 0;
}

bool CFileTypesPage::Register() {
	CFileExtensionsRegistration registry;
	if (registry.Register()) {
		return true;
	}
	CString sError = CNLS::GetString(_T("Error while writing the following registry key"));
	sError += _T(":\n");
	sError += registry.GetLastFailedRegistryKey();
	CMessageDlg::Show(GetParent(), sError, CNLS::GetString(_T("Error")), MB_OK | MB_ICONERROR);
	return false;
}

void CFileTypesPage::OpenWindowsSettings() {
	CFileExtensionsRegistration().LaunchApplicationAssociationDialog();
	Layout();
}

void CFileTypesPage::SetType(Type& type) {
	if (!Register()) {
		return;
	}
	if (CFileExtensionsRegistration::SetProgram(type.Extension)) {
		Refresh();
		if (type.IsSwiftPic) {
			m_btnSettings.SetFocus(); // the button is hidden now
			return;
		}
	}
	// The user has already chosen a program for this type, Windows only lets the user change it in its own settings
	m_sHint.Format(CNLS::GetString(_T("In the Windows settings, click the program below %s and choose SwiftPic.")), (LPCTSTR)type.Extension);
	OpenWindowsSettings();
}
