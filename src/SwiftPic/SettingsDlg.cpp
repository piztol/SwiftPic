#include "StdAfx.h"
#include "MessageDlg.h"
#include "ColorPickerDlg.h"
#include "SettingsDlg.h"
#include "MainDlg.h"
#include "SettingsProvider.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "NLS.h"
#include "Helpers.h"
#include "ProcessParams.h"
#include "UpdateCheck.h"
#include "LicensesDlg.h"

using namespace SettingsItems;

static const UINT_PTR TIMER_COMMIT_NUMBER = 1;
static const int COMBO_GAP = 4; // space above and below the visible box, separates it from the opened list
static const int COMMIT_DELAY_MS = 700;

// Values of list entries that are not stored
static const LPCTSTR VALUE_CHOOSE_COLOR = _T("\x01") _T("color");

static const UITheme::EIcon PAGE_ICONS[] = { UITheme::Icon_Settings, UITheme::Icon_Image, UITheme::Icon_Help, UITheme::Icon_Info };

static const int ABOUT_ICON_SIZE = 64;

static int Scale(int nPixels) {
	return HelpersGUI::ScaleToScreen(nPixels);
}

static void OpenUrl(HWND hWnd, LPCTSTR sUrl) {
	::ShellExecute(hWnd, _T("open"), sUrl, NULL, NULL, SW_SHOWNORMAL);
}

static bool ParseNumber(LPCTSTR sText, double& dValue) {
	TCHAR* pEnd = NULL;
	dValue = _tcstod(sText, &pEnd);
	while (pEnd != NULL && *pEnd == _T(' ')) pEnd++;
	return pEnd != NULL && pEnd != sText && *pEnd == 0;
}

static bool ParseColor(LPCTSTR sText, COLORREF& color) {
	int nRed, nGreen, nBlue;
	if (_stscanf(sText, _T(" %d %d %d"), &nRed, &nGreen, &nBlue) != 3) {
		return false;
	}
	color = RGB(nRed, nGreen, nBlue);
	return true;
}

static bool ToBool(LPCTSTR sValue, LPCTSTR sDefault) {
	if (_tcsicmp(sValue, _T("true")) == 0) return true;
	if (_tcsicmp(sValue, _T("false")) == 0) return false;
	return _tcsicmp(sDefault, _T("true")) == 0;
}

static CString GetText(HWND hWnd) {
	CString sText;
	int nLen = ::GetWindowTextLength(hWnd);
	::GetWindowText(hWnd, sText.GetBuffer(nLen + 1), nLen + 1);
	sText.ReleaseBuffer();
	return sText;
}

// Gets the native name of a language, e.g. "Deutsch (de)" for "de"
static CString GetLanguageName(LPCTSTR sCode) {
	typedef int (WINAPI *GetLocaleInfoExFn)(LPCWSTR, LCTYPE, LPWSTR, int);
	const LCTYPE NATIVE_DISPLAY_NAME = 0x73; // LOCALE_SNATIVEDISPLAYNAME, since Windows 7
	static GetLocaleInfoExFn pGetLocaleInfoEx = (GetLocaleInfoExFn)(void*)::GetProcAddress(::GetModuleHandle(_T("kernel32.dll")), "GetLocaleInfoEx");
	WCHAR sName[128];
	if (pGetLocaleInfoEx == NULL || pGetLocaleInfoEx(sCode, NATIVE_DISPLAY_NAME, sName, 128) <= 0) {
		return sCode;
	}
	return CString(sName) + _T(" (") + sCode + _T(")");
}

// Value shown in the lists. Empty values are only possible if they have a meaning on their own.
static CString NormalizeValue(const Item& item, const CString& sValue) {
	if (sValue.IsEmpty() && item.Default != NULL) {
		for (const Option* pOption = item.Options; pOption != NULL && pOption->Value != NULL; pOption++) {
			if (pOption->Value[0] == 0) return sValue;
		}
		return item.Default;
	}
	return sValue;
}

///////////////////////////////////////////////////////////////////////////////////
// CSettingsStyle
///////////////////////////////////////////////////////////////////////////////////

void CSettingsStyle::Create(HWND hWnd) {
	NONCLIENTMETRICS metrics{ 0 };
	LOGFONT logFont{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		logFont = metrics.lfMessageFont;
	} else {
		::GetObject((HFONT)::GetStockObject(DEFAULT_GUI_FONT), sizeof(logFont), &logFont);
	}
	Font.CreateFontIndirect(&logFont);
	LOGFONT titleFont = logFont;
	titleFont.lfHeight = (logFont.lfHeight * 8) / 5;
	titleFont.lfWeight = FW_SEMIBOLD;
	TitleFont.CreateFontIndirect(&titleFont);
	LOGFONT groupFont = logFont;
	groupFont.lfWeight = FW_SEMIBOLD;
	GroupFont.CreateFontIndirect(&groupFont);
	LOGFONT smallFont = logFont;
	smallFont.lfHeight = (logFont.lfHeight * 5) / 6;
	SmallFont.CreateFontIndirect(&smallFont);

	UpdateColors();

	CClientDC dc(hWnd);
	HFONT hOldFont = dc.SelectFont(Font);
	TEXTMETRIC textMetric;
	dc.GetTextMetrics(&textMetric);
	TextHeight = textMetric.tmHeight;
	dc.SelectFont(hOldFont);
}

void CSettingsStyle::UpdateColors() {
	const UITheme::Palette& colors = UITheme::Colors();
	Text = colors.Text;
	TextDim = colors.TextDim;
	Accent = colors.Accent;
	TextOnAccent = colors.TextOnAccent;
	if (UITheme::IsHighContrast()) {
		Page = Card = Nav = Tag = colors.Panel;
		TextDim = TagText = CardBorder = Control = colors.Text;
		NavSelected = Accent;
	} else {
		bool bDark = UITheme::IsDark();
		Page = bDark ? RGB(0x26, 0x2b, 0x29) : RGB(0xf6, 0xf8, 0xf7);
		Card = bDark ? RGB(0x30, 0x37, 0x35) : RGB(0xff, 0xff, 0xff);
		CardBorder = bDark ? RGB(0x41, 0x4b, 0x47) : RGB(0xdf, 0xe4, 0xe2);
		Nav = bDark ? RGB(0x1f, 0x24, 0x22) : RGB(0xee, 0xf1, 0xef);
		NavSelected = bDark ? RGB(0x3a, 0x42, 0x3f) : RGB(0xda, 0xdf, 0xdd);
		Control = bDark ? RGB(0x8a, 0x95, 0x8f) : RGB(0x87, 0x91, 0x8d);
		Tag = bDark ? RGB(0x4a, 0x42, 0x30) : RGB(0xf6, 0xec, 0xd2);
		TagText = bDark ? RGB(0xe8, 0xcf, 0x92) : RGB(0x6d, 0x50, 0x10);
	}
	struct { CBrush& Brush; COLORREF Color; } brushes[] = { { PageBrush, Page }, { CardBrush, Card }, { TagBrush, Tag }, { NavBrush, Nav } };
	for (auto& entry : brushes) {
		if (!entry.Brush.IsNull()) entry.Brush.DeleteObject();
		entry.Brush.CreateSolidBrush(entry.Color);
	}
}

LRESULT CSettingsStyle::OnNotify(LPARAM lParam, COLORREF backColor, BOOL& bHandled) {
	const NMCUSTOMDRAW& draw = *(const NMCUSTOMDRAW*)lParam;
	TCHAR sClass[32] = { 0 };
	if (draw.hdr.code == NM_CUSTOMDRAW) ::GetClassName(draw.hdr.hwndFrom, sClass, _countof(sClass));
	DWORD nType = ::GetWindowLong(draw.hdr.hwndFrom, GWL_STYLE) & BS_TYPEMASK;
	if (_tcsicmp(sClass, WC_BUTTON) != 0 || (nType != BS_PUSHBUTTON && nType != BS_DEFPUSHBUTTON)) {
		bHandled = FALSE;
		return 0;
	}
	if (draw.dwDrawStage != CDDS_PREERASE) return CDRF_DODEFAULT;

	const UITheme::Palette& colors = UITheme::Colors();
	HWND hButton = draw.hdr.hwndFrom;
	CRect rect;
	::GetClientRect(hButton, &rect);
	CDCHandle dc(draw.hdc);
	dc.FillSolidRect(&rect, backColor);
	bool bEnabled = ::IsWindowEnabled(hButton) != FALSE;
	bool bPressed = (draw.uItemState & CDIS_SELECTED) != 0, bHot = (draw.uItemState & CDIS_HOT) != 0;
	bool bPrimary = hButton == PrimaryButton && bEnabled && !bPressed;
	UITheme::FillRoundRect(dc, rect, (float)Scale(7), !bEnabled ? backColor : bPrimary ? Accent : bPressed ? colors.Pressed : bHot ? colors.Hover : colors.Field,
		bPrimary ? (bHot ? Text : Accent) : bEnabled ? colors.Control : colors.Border);
	HFONT hOldFont = dc.SelectFont(Font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(bPrimary ? TextOnAccent : bEnabled ? Text : colors.TextDisabled);
	dc.DrawText(GetText(hButton), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	if ((draw.uItemState & CDIS_FOCUS) && (::SendMessage(hButton, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0) {
		rect.DeflateRect(Scale(3), Scale(3));
		dc.SetTextColor(RGB(0, 0, 0));
		dc.SetBkColor(RGB(255, 255, 255));
		dc.DrawFocusRect(&rect);
	}
	dc.SelectFont(hOldFont);
	return CDRF_SKIPDEFAULT;
}

///////////////////////////////////////////////////////////////////////////////////
// CSettingsSwitch
///////////////////////////////////////////////////////////////////////////////////

LRESULT CSettingsSwitch::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC paintDC(m_hWnd);
	CRect rect;
	GetClientRect(&rect);
	CDC dc;
	dc.CreateCompatibleDC(paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(paintDC, rect.Width(), rect.Height());
	HBITMAP hOldBitmap = dc.SelectBitmap(bitmap);
	dc.FillRect(&rect, m_pStyle->CardBrush);

	bool bOn = GetCheck() == BST_CHECKED;
	int nHeight = Scale(20), nWidth = Scale(40);
	CRect rectSwitch(CPoint(rect.right - nWidth - Scale(2), (rect.Height() - nHeight) / 2), CSize(nWidth, nHeight));
	UITheme::FillRoundRect(dc, rectSwitch, nHeight * 0.5f, bOn ? m_pStyle->Accent : m_pStyle->Card, bOn ? m_pStyle->Accent : m_pStyle->Control);
	float fRadius = nHeight * 0.5f - Scale(4);
	float fCenterX = bOn ? rectSwitch.right - nHeight * 0.5f : rectSwitch.left + nHeight * 0.5f;
	UITheme::FillCircle(dc, fCenterX, (rectSwitch.top + rectSwitch.bottom) * 0.5f, fRadius, bOn ? m_pStyle->TextOnAccent : m_pStyle->Control);

	HFONT hOldFont = dc.SelectFont(m_pStyle->Font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(m_pStyle->Text);
	CRect rectText(rect.left, rect.top, rectSwitch.left - Scale(10), rect.bottom);
	dc.DrawText(CNLS::GetString(bOn ? _T("On") : _T("Off")), -1, &rectText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	if (::GetFocus() == m_hWnd && (SendMessage(WM_QUERYUISTATE) & UISF_HIDEFOCUS) == 0) {
		dc.SetTextColor(RGB(0, 0, 0));
		dc.SetBkColor(RGB(255, 255, 255));
		dc.DrawFocusRect(&rect);
	}
	dc.SelectFont(hOldFont);

	paintDC.BitBlt(0, 0, rect.Width(), rect.Height(), dc, 0, 0, SRCCOPY);
	dc.SelectBitmap(hOldBitmap);
	return 0;
}

LRESULT CSettingsSwitch::OnStateChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	// Windows draws the check box immediately when the state changes, avoid this
	bool bVisible = IsWindowVisible() != FALSE;
	if (bVisible) SetRedraw(FALSE);
	LRESULT nResult = DefWindowProc(uMsg, wParam, lParam);
	if (bVisible) SetRedraw(TRUE);
	Invalidate(FALSE);
	return nResult;
}

///////////////////////////////////////////////////////////////////////////////////
// CSettingsCombo
///////////////////////////////////////////////////////////////////////////////////

LRESULT CSettingsCombo::OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	if (GetDroppedState()) {
		bHandled = FALSE;
		return 0;
	}
	return ::SendMessage(GetParent(), uMsg, wParam, lParam);
}

void CSettingsCombo::InitLook() {
	SetItemHeight(0, m_pStyle->TextHeight + Scale(12));
	// Windows adds its own border to the height of the closed list
	CRect rect;
	GetWindowRect(&rect);
	SetItemHeight(-1, GetItemHeight(-1) + m_pStyle->TextHeight + Scale(14) + 2 * Scale(COMBO_GAP) - rect.Height());
	COMBOBOXINFO info{ 0 };
	info.cbSize = sizeof(info);
	if (GetComboBoxInfo(&info)) UITheme::RoundCorners(info.hwndList);
}

// Windows slides in the entries, but the frame and shadow of a round window are complete at once. It does not animate
// a window that is already visible. Windows sets the right position after CBN_DROPDOWN, the list is cloaked until then.
void CSettingsCombo::SkipAnimation() {
	COMBOBOXINFO info{ 0 };
	info.cbSize = sizeof(info);
	if (GetComboBoxInfo(&info)) {
		UITheme::Cloak(info.hwndList, true);
		::SetWindowPos(info.hwndList, NULL, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
		PostMessage(WM_UNCLOAK_LIST);
	}
}

LRESULT CSettingsCombo::OnUncloakList(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	COMBOBOXINFO info{ 0 };
	info.cbSize = sizeof(info);
	if (GetComboBoxInfo(&info)) {
		::UpdateWindow(info.hwndList);
		UITheme::Cloak(info.hwndList, false);
	}
	return 0;
}

void CSettingsCombo::Paint(HDC hDC) {
	const UITheme::Palette& colors = UITheme::Colors();
	CRect rect;
	GetClientRect(&rect);
	CDC dc;
	dc.CreateCompatibleDC(hDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(hDC, rect.Width(), rect.Height());
	HBITMAP hOldBitmap = dc.SelectBitmap(bitmap);
	dc.FillRect(&rect, m_pStyle->CardBrush);
	bool bEnabled = IsWindowEnabled() != FALSE;
	bool bFocus = ::GetFocus() == m_hWnd && (SendMessage(WM_QUERYUISTATE) & UISF_HIDEFOCUS) == 0;
	CRect boxRect(rect);
	boxRect.DeflateRect(0, Scale(COMBO_GAP));
	UITheme::FillRoundRect(dc, boxRect, (float)Scale(7), (m_bHot && bEnabled) ? colors.Hover : colors.Field, (bFocus && !GetDroppedState()) ? m_pStyle->Accent : colors.Control);

	CRect iconRect(rect.right - Scale(28), (rect.Height() - Scale(22)) / 2, rect.right - Scale(6), (rect.Height() - Scale(22)) / 2 + Scale(22));
	UITheme::DrawIcon(dc, UITheme::Icon_ChevronDown, iconRect, bEnabled ? m_pStyle->TextDim : colors.TextDisabled);
	int nSelected = GetCurSel();
	if (nSelected >= 0) {
		CString sText;
		GetLBText(nSelected, sText.GetBuffer(GetLBTextLen(nSelected) + 1));
		sText.ReleaseBuffer();
		CRect textRect(rect.left + Scale(11), rect.top, iconRect.left, rect.bottom);
		HFONT hOldFont = dc.SelectFont(m_pStyle->Font);
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(bEnabled ? m_pStyle->Text : colors.TextDisabled);
		dc.DrawText(sText, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		dc.SelectFont(hOldFont);
	}
	::BitBlt(hDC, 0, 0, rect.Width(), rect.Height(), dc, 0, 0, SRCCOPY);
	dc.SelectBitmap(hOldBitmap);
}

void CSettingsCombo::DrawItem(const DRAWITEMSTRUCT& draw) {
	if (draw.itemState & ODS_COMBOBOXEDIT) {
		// Windows wants to paint the text of the closed list
		Paint(draw.hDC);
		return;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	CRect rect(draw.rcItem);
	CDCHandle dc(draw.hDC);
	bool bSelected = (draw.itemState & ODS_SELECTED) != 0;
	dc.FillSolidRect(&rect, bSelected ? colors.Selected : colors.Field);
	if ((int)draw.itemID < 0) return;
	CString sText;
	GetLBText(draw.itemID, sText.GetBuffer(GetLBTextLen(draw.itemID) + 1));
	sText.ReleaseBuffer();
	rect.left += Scale(10);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(bSelected ? colors.TextSelected : m_pStyle->Text);
	dc.DrawText(sText, -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

LRESULT CSettingsCombo::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC dc(m_hWnd);
	Paint(dc);
	return 0;
}

LRESULT CSettingsCombo::OnPrintClient(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	Paint((HDC)wParam);
	return 0;
}

// Windows would paint its own button while the mouse is used
LRESULT CSettingsCombo::OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (::GetFocus() != m_hWnd) SetFocus();
	ShowDropDown(!GetDroppedState());
	return 0;
}

LRESULT CSettingsCombo::OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	if (!m_bHot) {
		m_bHot = true;
		TRACKMOUSEEVENT trackEvent = { sizeof(trackEvent), TME_LEAVE, m_hWnd, 0 };
		::TrackMouseEvent(&trackEvent);
		Invalidate(FALSE);
	}
	bHandled = !GetDroppedState();
	return 0;
}

LRESULT CSettingsCombo::OnMouseLeave(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	m_bHot = false;
	Invalidate(FALSE);
	return 0;
}

LRESULT CSettingsCombo::OnStateChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	LRESULT nResult = DefWindowProc(uMsg, wParam, lParam);
	if (IsWindow()) RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
	return nResult;
}

///////////////////////////////////////////////////////////////////////////////////
// CSettingsPage
///////////////////////////////////////////////////////////////////////////////////

HWND CSettingsPage::Row::GetMainControl() {
	return (btnSwitch.m_hWnd != NULL) ? btnSwitch.m_hWnd : (cbValues.m_hWnd != NULL) ? cbValues.m_hWnd :
		(edtNumber.m_hWnd != NULL) ? edtNumber.m_hWnd : btnCommand.m_hWnd;
}

CSettingsPage::CSettingsPage(CSettingsDlg* pParent, CSettingsStyle* pStyle) {
	m_pParent = pParent;
	m_pStyle = pStyle;
	m_nHeight = m_nScrollPos = 0;
	m_bUpdating = false;
	m_pEditedRow = NULL;
}

CSettingsPage::~CSettingsPage() {
	for (size_t i = 0; i < m_rows.size(); i++) {
		delete m_rows[i];
	}
}

void CSettingsPage::Clear() {
	CommitEdit();
	m_bUpdating = true;
	if (m_tooltip.IsWindow()) m_tooltip.DestroyWindow();
	if (m_lblTitle.IsWindow()) m_lblTitle.DestroyWindow();
	if (m_lblAbout.IsWindow()) m_lblAbout.DestroyWindow();
	std::vector<Row*> rows;
	rows.swap(m_rows);
	for (size_t i = 0; i < rows.size(); i++) {
		Row* pRow = rows[i];
		HWND windows[] = { pRow->lblText, pRow->lblTag, pRow->lblHelp, pRow->btnSwitch, pRow->cbValues, pRow->updNumber, pRow->edtNumber, 
			pRow->btnCommand, pRow->btnReset };
		for (int w = 0; w < sizeof(windows) / sizeof(windows[0]); w++) {
			if (windows[w] != NULL) ::DestroyWindow(windows[w]);
		}
		delete pRow;
	}
	m_bUpdating = false;
}

void CSettingsPage::ShowItems(int nPage) {
	SetRedraw(FALSE);
	Clear();
	m_nScrollPos = 0;

	m_tooltip.Create(m_hWnd, rcDefault, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST);

	for (int i = 0; i < NUM_ITEMS; i++) {
		const Item& item = GetItem(i);
		if (item.Page != nPage || (item.Command == Command_Portable && !CSettingsProvider::This().CanBePortable())) continue;
		CreateRow(i);
	}

	bool bAbout = nPage == Page_About;
	m_lblTitle.Create(m_hWnd, rcDefault, bAbout ? _T("SwiftPic ") _T(SWIFTPIC_VERSION) : CNLS::GetString(GetPageName(nPage)), WS_CHILD | WS_VISIBLE | SS_NOPREFIX);
	m_lblTitle.SetFont(m_pStyle->TitleFont);
	if (bAbout) {
		CString sAbout = CString(CNLS::GetString(_T("A small, fast image viewer with basic editing: crop, adjust and annotate"))) + _T("\nCopyright 2026 Luke W\n") +
			CNLS::GetString(_T("Licensed under the GNU general public license (GPL)")) + _T("\n") +
			CNLS::GetString(_T("Based on JPEGView")) + _T(", Copyright 2006-2018 David Kleiner, 2020-2023 Kevin M");
		m_lblAbout.Create(m_hWnd, rcDefault, sAbout, WS_CHILD | WS_VISIBLE | SS_NOPREFIX);
		m_lblAbout.SetFont(m_pStyle->Font);
		if (m_icon.IsNull()) {
			m_icon = AtlLoadIconImage(IDR_MAINFRAME, LR_DEFAULTCOLOR, Scale(ABOUT_ICON_SIZE), Scale(ABOUT_ICON_SIZE));
		}
	}

	UITheme::ApplyToControls(m_hWnd);
	UpdateValues();
	Layout();
	SetRedraw(TRUE);
	RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void CSettingsPage::CreateRow(int nIndex) {
	const Item& item = GetItem(nIndex);
	Row* pRow = new Row();
	pRow->pItem = &item;
	pRow->nIndex = nIndex;
	pRow->color = CLR_INVALID;
	m_rows.push_back(pRow);
	CString sButton = (item.ButtonText == NULL) ? CString() : CString(CNLS::GetString(item.ButtonText));
	if (item.Help != NULL) pRow->sHelp = CNLS::GetString(item.Help);
	if (item.Command == Command_CheckUpdates) m_pParent->GetUpdateTexts(pRow->sHelp, sButton);

	int nControlId = 1000 + 10 * (int)m_rows.size();
	DWORD nStaticStyle = WS_CHILD | WS_VISIBLE | SS_NOPREFIX;
	DWORD nControlStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
	if (item.Restart) {
		pRow->lblTag.Create(m_hWnd, rcDefault, CNLS::GetString(_T("After restart")), nStaticStyle | SS_CENTER | SS_CENTERIMAGE);
		pRow->lblTag.SetFont(m_pStyle->Font);
	}
	if (!pRow->sHelp.IsEmpty()) {
		pRow->lblHelp.Create(m_hWnd, rcDefault, pRow->sHelp, nStaticStyle);
		pRow->lblHelp.SetFont(m_pStyle->Font);
	}
	// The label must directly precede the control, screen readers use it as name of the control
	pRow->lblText.Create(m_hWnd, rcDefault, CNLS::GetString(item.Label), nStaticStyle);
	pRow->lblText.SetFont(m_pStyle->Font);

	switch (item.Type) {
		case Type_Bool:
		{
			HWND hSwitch = ::CreateWindow(_T("BUTTON"), CNLS::GetString(item.Label), nControlStyle | BS_AUTOCHECKBOX | BS_NOTIFY, 0, 0, 10, 10, 
				m_hWnd, (HMENU)(INT_PTR)nControlId, _Module.GetModuleInstance(), NULL);
			pRow->btnSwitch.SetStyle(m_pStyle);
			pRow->btnSwitch.SubclassWindow(hSwitch);
			break;
		}
		case Type_Choice:
		case Type_Color:
		{
			HWND hCombo = ::CreateWindow(_T("COMBOBOX"), NULL, nControlStyle | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL, 0, 0, Scale(230), Scale(300),
				m_hWnd, (HMENU)(INT_PTR)nControlId, _Module.GetModuleInstance(), NULL);
			pRow->cbValues.SetStyle(m_pStyle);
			pRow->cbValues.SubclassWindow(hCombo);
			pRow->cbValues.SetFont(m_pStyle->Font);
			pRow->cbValues.InitLook();
			break;
		}
		case Type_Int:
			pRow->edtNumber.Create(m_hWnd, rcDefault, NULL, nControlStyle | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, nControlId);
			pRow->edtNumber.SetFont(m_pStyle->Font);
			pRow->edtNumber.SetLimitText(6);
			pRow->updNumber.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS);
			pRow->updNumber.SetRange32(item.Min, item.Max);
			pRow->updNumber.SetBuddy(pRow->edtNumber);
			break;
		case Type_Command:
			pRow->btnCommand.Create(m_hWnd, rcDefault, sButton, nControlStyle | BS_PUSHBUTTON | BS_NOTIFY, 0, nControlId);
			pRow->btnCommand.SetFont(m_pStyle->Font);
			break;
	}

	if (item.Key != NULL) {
		CString sName;
		sName.Format(_T("%s: %s"), CNLS::GetString(item.Label), CNLS::GetString(_T("Restore default")));
		pRow->btnReset.Create(m_hWnd, rcDefault, sName, WS_CHILD | WS_TABSTOP | BS_OWNERDRAW | BS_NOTIFY, 0, nControlId + 1);
		CToolInfo toolInfo(TTF_IDISHWND | TTF_SUBCLASS, m_hWnd, (UINT_PTR)pRow->btnReset.m_hWnd, NULL, (LPTSTR)CNLS::GetString(_T("Restore default")));
		m_tooltip.AddTool(&toolInfo);
	}
}

void CSettingsPage::FillValues(Row* pRow) {
	const Item& item = *pRow->pItem;
	std::vector<CString> labels;
	pRow->values.clear();
	if (item.Options != NULL) {
		for (const Option* pOption = item.Options; pOption->Value != NULL; pOption++) {
			pRow->values.push_back(pOption->Value);
			labels.push_back(CNLS::GetString(pOption->Label));
		}
		if (_tcscmp(item.Key, _T("DefaultWindowRect")) == 0) {
			CRect rect = m_pParent->GetMainDlg()->GetNormalWindowRect();
			if (!rect.IsRectEmpty()) {
				CString sRect;
				sRect.Format(_T("%d %d %d %d"), rect.left, rect.top, rect.right, rect.bottom);
				pRow->values.push_back(sRect);
				labels.push_back(CNLS::GetString(_T("Current window size and position")));
			}
		}
	} else if (_tcscmp(item.Key, _T("Language")) == 0) {
		pRow->values.push_back(_T("auto"));
		labels.push_back(CNLS::GetString(_T("Same as Windows")));
		pRow->values.push_back(_T("en"));
		labels.push_back(_T("English"));
		// All languages with a translation
		std::vector<CString> languages = CNLS::GetLanguages();
		for (size_t i = 0; i < languages.size(); i++) {
			if (languages[i].CompareNoCase(_T("en")) == 0) continue;
			CString sLabel = GetLanguageName(languages[i]);
			size_t nPos = 2;
			while (nPos < labels.size() && labels[nPos].CompareNoCase(sLabel) < 0) nPos++;
			pRow->values.insert(pRow->values.begin() + nPos, languages[i]);
			labels.insert(labels.begin() + nPos, sLabel);
		}
	}

	// Colors, window sizes and numbers that have no name are shown as they are. Other unknown values are of earlier versions, the default is used.
	CString sValue = CSettingsDlg::GetValue(item);
	bool bShowUnknown = item.Type == Type_Color || _tcscmp(item.Key, _T("DefaultWindowRect")) == 0 || _tcscmp(item.Key, _T("Sharpen")) == 0;
	int nSelected = -1;
	for (size_t i = 0; i < pRow->values.size() && nSelected < 0; i++) {
		if (CSettingsDlg::AreValuesEqual(item, sValue, pRow->values[i])) nSelected = (int)i;
	}
	for (size_t i = 0; i < pRow->values.size() && nSelected < 0 && !bShowUnknown; i++) {
		if (CSettingsDlg::AreValuesEqual(item, item.Default, pRow->values[i])) nSelected = (int)i;
	}
	if (nSelected < 0) {
		nSelected = (int)pRow->values.size();
		pRow->values.push_back(sValue);
		labels.push_back(sValue);
	}
	if (item.Type == Type_Color) {
		pRow->values.push_back(VALUE_CHOOSE_COLOR);
		labels.push_back(CNLS::GetString(_T("Choose color...")));
	}

	pRow->cbValues.SetRedraw(FALSE);
	pRow->cbValues.ResetContent();
	for (size_t i = 0; i < labels.size(); i++) {
		pRow->cbValues.AddString(labels[i]);
	}
	pRow->cbValues.SetCurSel(nSelected);
	pRow->cbValues.SetRedraw(TRUE);
	pRow->cbValues.Invalidate();
}

void CSettingsPage::UpdateRow(Row* pRow) {
	const Item& item = *pRow->pItem;
	if (item.Command == Command_Portable) {
		bool bPortable = CSettingsProvider::This().IsPortable();
		pRow->btnSwitch.SetCheck(bPortable ? BST_CHECKED : BST_UNCHECKED);
		CString sHelp = CNLS::GetString(bPortable ? _T("Settings are stored in SwiftPic.ini next to the program") : item.Help);
		if (sHelp != pRow->sHelp) {
			pRow->sHelp = sHelp;
			pRow->lblHelp.SetWindowText(sHelp);
			::NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, pRow->lblHelp, OBJID_CLIENT, CHILDID_SELF);
			Layout();
		}
		return;
	}
	if (item.Key == NULL) return;
	CString sValue = CSettingsDlg::GetValue(item);
	switch (item.Type) {
		case Type_Bool:
		{
			int nCheck = ToBool(sValue, item.Default) ? BST_CHECKED : BST_UNCHECKED;
			if (pRow->btnSwitch.GetCheck() != nCheck) pRow->btnSwitch.SetCheck(nCheck);
			break;
		}
		case Type_Choice:
		case Type_Color:
			FillValues(pRow);
			break;
		case Type_Int:
		{
			double dValue;
			if (!ParseNumber(sValue, dValue)) ParseNumber(item.Default, dValue);
			CString sNumber;
			sNumber.Format(_T("%d"), max(item.Min, min(item.Max, (int)dValue)));
			if (GetText(pRow->edtNumber) != sNumber) pRow->edtNumber.SetWindowText(sNumber);
			break;
		}
	}
	if (item.Type == Type_Color) {
		COLORREF color;
		if (!ParseColor(sValue, color)) {
			color = CSettingsProvider::This().ColorBackground();
		}
		pRow->color = color;
		CRect rectColor = pRow->rectColor;
		rectColor.OffsetRect(0, -m_nScrollPos);
		InvalidateRect(&rectColor, FALSE);
	}
	UpdateResetButton(pRow);
}

void CSettingsPage::UpdateCheckState() {
	for (Row* pRow : m_rows) {
		if (pRow->pItem->Command == Command_CheckUpdates) {
			CString sButton;
			m_pParent->GetUpdateTexts(pRow->sHelp, sButton);
			pRow->lblHelp.SetWindowText(pRow->sHelp);
			pRow->btnCommand.SetWindowText(sButton);
			::NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, pRow->lblHelp, OBJID_CLIENT, CHILDID_SELF);
			Layout();
		}
	}
}

void CSettingsPage::UpdateResetButton(Row* pRow) {
	const Item& item = *pRow->pItem;
	bool bShow = !CSettingsDlg::AreValuesEqual(item, CSettingsDlg::GetValue(item), item.Default);
	if (!bShow && ::GetFocus() == pRow->btnReset.m_hWnd) {
		::SetFocus(pRow->GetMainControl());
	}
	pRow->btnReset.ShowWindow(bShow ? SW_SHOWNA : SW_HIDE);
}

void CSettingsPage::UpdateValues() {
	m_bUpdating = true;
	for (size_t i = 0; i < m_rows.size(); i++) {
		if (m_rows[i] != m_pEditedRow) UpdateRow(m_rows[i]);
	}
	m_bUpdating = false;
}

void CSettingsPage::CommitEdit() {
	if (m_hWnd == NULL) return;
	KillTimer(TIMER_COMMIT_NUMBER);
	Row* pRow = m_pEditedRow;
	if (pRow == NULL) return;
	m_pEditedRow = NULL;
	double dValue;
	const Item& item = *pRow->pItem;
	if (ParseNumber(GetText(pRow->edtNumber), dValue)) {
		CString sValue;
		sValue.Format(_T("%d"), (int)max((double)item.Min, min((double)item.Max, dValue)));
		m_pParent->SetValue(item, sValue);
	}
	UpdateValues();
}

int CSettingsPage::MeasureText(LPCTSTR sText, HFONT hFont, int nWidth, int* pTextWidth) {
	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(hFont);
	CRect rect(0, 0, max(1, nWidth), 0);
	dc.DrawText(sText, -1, &rect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	if (pTextWidth != NULL) *pTextWidth = rect.Width();
	return rect.Height();
}

void CSettingsPage::Layout() {
	if (m_lblTitle.m_hWnd == NULL) return;
	CRect rectClient;
	GetClientRect(&rectClient);
	int nMargin = Scale(24), nPadX = Scale(16), nPadY = Scale(9);
	int nLeft = nMargin, nRight = max(rectClient.right - nMargin, nLeft + Scale(300));
	int nControlWidth = min(Scale(210), (nRight - nLeft) / 2);
	int nY = Scale(16);
	HDWP hDeferPos = ::BeginDeferWindowPos((int)m_rows.size() * 8 + 2);
	int nOffset = -m_nScrollPos;
	#define PLACE(wnd, x, y, w, h) hDeferPos = ::DeferWindowPos(hDeferPos, wnd, NULL, x, (y) + nOffset, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS)

	int nTitleLeft = nLeft + ((m_lblAbout.m_hWnd != NULL) ? Scale(ABOUT_ICON_SIZE + 16) : 0);
	int nHeight = MeasureText(GetText(m_lblTitle), m_pStyle->TitleFont, nRight - nTitleLeft);
	PLACE(m_lblTitle, nTitleLeft, nY, nRight - nTitleLeft, nHeight);
	nY += nHeight + Scale((m_lblAbout.m_hWnd != NULL) ? 4 : 14);
	if (m_lblAbout.m_hWnd != NULL) {
		int nAboutHeight = MeasureText(GetText(m_lblAbout), m_pStyle->Font, nRight - nTitleLeft);
		PLACE(m_lblAbout, nTitleLeft, nY, nRight - nTitleLeft, nAboutHeight);
		nY = max(nY + nAboutHeight, Scale(16 + ABOUT_ICON_SIZE)) + Scale(16);
	}

	for (size_t i = 0; i < m_rows.size(); i++) {
		Row* pRow = m_rows[i];
		const Item& item = *pRow->pItem;
		// Size of the control
		int nWidth = nControlWidth, nControlHeight = m_pStyle->TextHeight + Scale(12), nGaps = 0;
		if (item.Type == Type_Bool) {
			nWidth = Scale(110);
		} else if (item.Type == Type_Int) {
			nWidth = Scale(64) + Scale(20);
		} else if (item.Type == Type_Command) {
			int nTextWidth;
			MeasureText(GetText(pRow->btnCommand), m_pStyle->Font, Scale(400), &nTextWidth);
			nWidth = max(Scale(110), nTextWidth + Scale(32));
		} else {
			CRect rectCombo;
			pRow->cbValues.GetWindowRect(&rectCombo);
			nControlHeight = rectCombo.Height();
			nGaps = 2 * Scale(COMBO_GAP);
		}
		int nResetWidth = Scale(28);
		int nTextRight = nRight - nPadX - nWidth - Scale(12) - ((item.Key != NULL) ? nResetWidth : 0) - ((item.Type == Type_Color) ? Scale(30) : 0);
		int nTextWidth = nTextRight - nLeft - nPadX;

		// Texts on the left
		int nTagWidth = 0, nTagHeight = m_pStyle->TextHeight + Scale(4);
		CString sText = CNLS::GetString(item.Label);
		if (pRow->lblTag.m_hWnd != NULL) {
			MeasureText(GetText(pRow->lblTag), m_pStyle->Font, Scale(300), &nTagWidth);
			nTagWidth += Scale(14);
		}
		int nLabelWidth;
		int nLabelHeight = MeasureText(sText, m_pStyle->Font, nTextWidth, &nLabelWidth);
		bool bTagOnSameLine = nTagWidth == 0 || nLabelWidth + Scale(10) + nTagWidth <= nTextWidth;
		int nHelpHeight = pRow->sHelp.IsEmpty() ? 0 : MeasureText(pRow->sHelp, m_pStyle->Font, nTextWidth) + Scale(2);
		int nTextHeight = nLabelHeight + nHelpHeight + (bTagOnSameLine ? 0 : nTagHeight + Scale(2));
		int nCardHeight = max(max(nTextHeight, nControlHeight - nGaps) + 2 * nPadY, Scale(48));

		pRow->rectCard = CRect(nLeft, nY, nRight, nY + nCardHeight);
		int nTextY = nY + (nCardHeight - nTextHeight) / 2;
		PLACE(pRow->lblText, nLeft + nPadX, nTextY, bTagOnSameLine ? nLabelWidth + 1 : nTextWidth, nLabelHeight);
		if (nTagWidth > 0) {
			if (bTagOnSameLine) {
				PLACE(pRow->lblTag, nLeft + nPadX + nLabelWidth + Scale(10), nTextY + (nLabelHeight - nTagHeight) / 2, nTagWidth, nTagHeight);
			} else {
				nTextY += nTagHeight + Scale(2);
				PLACE(pRow->lblTag, nLeft + nPadX, nTextY + nLabelHeight - nTagHeight, nTagWidth, nTagHeight);
			}
		}
		if (!pRow->sHelp.IsEmpty()) {
			PLACE(pRow->lblHelp, nLeft + nPadX, nTextY + nLabelHeight + Scale(2), nTextWidth, nHelpHeight - Scale(2));
		}

		// Control on the right
		int nControlX = nRight - nPadX - nWidth;
		int nControlY = nY + (nCardHeight - nControlHeight) / 2;
		if (pRow->edtNumber.m_hWnd != NULL) {
			PLACE(pRow->edtNumber, nControlX, nControlY + Scale(3), nWidth - Scale(20), nControlHeight - Scale(6));
			PLACE(pRow->updNumber, nControlX + nWidth - Scale(20), nControlY + Scale(3), Scale(20), nControlHeight - Scale(6));
		} else if (pRow->cbValues.m_hWnd != NULL) {
			PLACE(pRow->cbValues, nControlX, nControlY, nWidth, Scale(320));
		} else {
			PLACE(pRow->GetMainControl(), nControlX, nControlY, nWidth, nControlHeight);
		}
		int nX = nControlX - Scale(6);
		if (item.Type == Type_Color) {
			int nSize = Scale(22);
			pRow->rectColor = CRect(CPoint(nX - nSize, nY + (nCardHeight - nSize) / 2), CSize(nSize, nSize));
			nX -= nSize + Scale(6);
		}
		if (pRow->btnReset.m_hWnd != NULL) {
			PLACE(pRow->btnReset, nX - nResetWidth, nY + (nCardHeight - nResetWidth) / 2, nResetWidth, nResetWidth);
		}
		nY += nCardHeight + Scale(6);
	}
	#undef PLACE
	if (hDeferPos != NULL) ::EndDeferWindowPos(hDeferPos);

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

void CSettingsPage::ScrollTo(int nPos) {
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

void CSettingsPage::MakeVisible(Row* pRow) {
	if (::GetKeyState(VK_LBUTTON) < 0) return; // moving the clicked control away would lose the click
	CRect rectClient;
	GetClientRect(&rectClient);
	int nTop = pRow->rectCard.top - Scale(12), nBottom = pRow->rectCard.bottom + Scale(12);
	if (nTop < m_nScrollPos) {
		// show also the title of the page
		ScrollTo((pRow == m_rows.front()) ? 0 : nTop);
	} else if (nBottom > m_nScrollPos + rectClient.Height()) {
		ScrollTo(nBottom - rectClient.Height());
	}
}

LRESULT CSettingsPage::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC paintDC(m_hWnd);
	CRect rectPaint(paintDC.m_ps.rcPaint);
	if (rectPaint.IsRectEmpty()) return 0;
	CDC dc;
	dc.CreateCompatibleDC(paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(paintDC, rectPaint.Width(), rectPaint.Height());
	HBITMAP hOldBitmap = dc.SelectBitmap(bitmap);
	dc.FillRect(CRect(0, 0, rectPaint.Width(), rectPaint.Height()), m_pStyle->PageBrush);
	if (m_lblAbout.m_hWnd != NULL) {
		dc.DrawIconEx(Scale(24) - rectPaint.left, Scale(16) - m_nScrollPos - rectPaint.top, m_icon, Scale(ABOUT_ICON_SIZE), Scale(ABOUT_ICON_SIZE));
	}
	for (size_t i = 0; i < m_rows.size(); i++) {
		CRect rectCard = m_rows[i]->rectCard;
		rectCard.OffsetRect(-rectPaint.left, -m_nScrollPos - rectPaint.top);
		if (rectCard.bottom < 0 || rectCard.top > rectPaint.Height()) continue;
		UITheme::FillRoundRect(dc, rectCard, (float)Scale(9), m_pStyle->Card, m_pStyle->CardBorder);
		if (m_rows[i]->pItem->Type == Type_Color) {
			CRect rectColor = m_rows[i]->rectColor;
			rectColor.OffsetRect(-rectPaint.left, -m_nScrollPos - rectPaint.top);
			UITheme::FillRoundRect(dc, rectColor, (float)Scale(4), m_rows[i]->color, m_pStyle->Control);
		}
	}
	paintDC.BitBlt(rectPaint.left, rectPaint.top, rectPaint.Width(), rectPaint.Height(), dc, 0, 0, SRCCOPY);
	dc.SelectBitmap(hOldBitmap);
	return 0;
}

LRESULT CSettingsPage::OnSize(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	Layout();
	return 0;
}

LRESULT CSettingsPage::OnVScroll(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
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

LRESULT CSettingsPage::OnMouseWheel(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	ScrollTo(m_nScrollPos - (GET_WHEEL_DELTA_WPARAM(wParam) * Scale(90)) / WHEEL_DELTA);
	return 0;
}

LRESULT CSettingsPage::OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	CommitEdit();
	Row* pRow = FindColorSquare(CPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
	if (pRow != NULL) {
		pRow->cbValues.SetFocus();
		PostMessage(WM_CHOOSE_COLOR, pRow->nIndex);
	}
	return 0;
}

CSettingsPage::Row* CSettingsPage::FindColorSquare(CPoint pt) {
	pt.y += m_nScrollPos;
	for (Row* pRow : m_rows) {
		if (pRow->pItem->Type == Type_Color && pRow->rectColor.PtInRect(pt)) return pRow;
	}
	return NULL;
}

LRESULT CSettingsPage::OnSetCursor(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	CPoint pt;
	::GetCursorPos(&pt);
	ScreenToClient(&pt);
	if ((HWND)wParam == m_hWnd && FindColorSquare(pt) != NULL) {
		::SetCursor(::LoadCursor(NULL, IDC_HAND));
		return TRUE;
	}
	bHandled = FALSE;
	return FALSE;
}

LRESULT CSettingsPage::OnTimer(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (wParam == TIMER_COMMIT_NUMBER) {
		KillTimer(TIMER_COMMIT_NUMBER);
		double dValue;
		// do not correct numbers while they are entered
		if (m_pEditedRow != NULL && ParseNumber(GetText(m_pEditedRow->edtNumber), dValue) && dValue >= m_pEditedRow->pItem->Min && dValue <= m_pEditedRow->pItem->Max) {
			CommitEdit();
		}
	}
	return 0;
}

LRESULT CSettingsPage::OnCtlColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	HDC hDC = (HDC)wParam;
	HWND hControl = (HWND)lParam;
	COLORREF textColor = m_pStyle->Text, backColor = m_pStyle->Card;
	HBRUSH hBrush = m_pStyle->CardBrush;
	if (hControl == m_lblTitle.m_hWnd || hControl == m_lblAbout.m_hWnd) {
		if (hControl == m_lblAbout.m_hWnd) textColor = m_pStyle->TextDim;
		backColor = m_pStyle->Page;
		hBrush = m_pStyle->PageBrush;
	} else {
		for (size_t i = 0; i < m_rows.size(); i++) {
			if (hControl == m_rows[i]->lblHelp.m_hWnd) {
				textColor = m_pStyle->TextDim;
			} else if (hControl == m_rows[i]->lblTag.m_hWnd) {
				textColor = m_pStyle->TagText;
				backColor = m_pStyle->Tag;
				hBrush = m_pStyle->TagBrush;
			}
		}
	}
	::SetTextColor(hDC, textColor);
	::SetBkColor(hDC, backColor);
	return (LRESULT)hBrush;
}

LRESULT CSettingsPage::OnCtlColorField(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetTextColor((HDC)wParam, m_pStyle->Text);
	::SetBkColor((HDC)wParam, m_pStyle->Card);
	return (LRESULT)(HBRUSH)m_pStyle->CardBrush;
}

LRESULT CSettingsPage::OnCtlColorButton(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	return (LRESULT)(HBRUSH)m_pStyle->CardBrush; // visible at the corners of the buttons
}

LRESULT CSettingsPage::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlType == ODT_COMBOBOX) {
		for (Row* pRow : m_rows) {
			if (pRow->cbValues.m_hWnd == pDraw->hwndItem) pRow->cbValues.DrawItem(*pDraw);
		}
		return TRUE;
	}
	if (pDraw->CtlType != ODT_BUTTON) {
		bHandled = FALSE;
		return FALSE;
	}
	// Button to restore the default value
	CRect rect(pDraw->rcItem);
	::FillRect(pDraw->hDC, &rect, m_pStyle->CardBrush);
	if (pDraw->itemState & ODS_SELECTED) {
		UITheme::FillRoundRect(pDraw->hDC, rect, (float)Scale(4), m_pStyle->NavSelected, m_pStyle->NavSelected);
	}
	UITheme::DrawIcon(pDraw->hDC, UITheme::Icon_Undo, rect, m_pStyle->Accent);
	if ((pDraw->itemState & ODS_FOCUS) && (pDraw->itemState & ODS_NOFOCUSRECT) == 0) {
		::DrawFocusRect(pDraw->hDC, &rect);
	}
	return TRUE;
}

LRESULT CSettingsPage::OnCommand(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	if (m_bUpdating) return 0;
	HWND hControl = (HWND)lParam;
	int nCode = HIWORD(wParam);
	Row* pRow = NULL;
	for (size_t i = 0; i < m_rows.size() && pRow == NULL && hControl != NULL; i++) {
		if (hControl == m_rows[i]->GetMainControl() || hControl == m_rows[i]->btnReset.m_hWnd) pRow = m_rows[i];
	}
	if (pRow == NULL) return 0;
	const Item& item = *pRow->pItem;

	if (hControl == pRow->btnReset.m_hWnd) {
		if (nCode == BN_SETFOCUS) {
			MakeVisible(pRow);
		} else if (nCode == BN_CLICKED) {
			CommitEdit();
			m_pParent->SetValue(item, NULL);
			UpdateValues();
		}
		return 0;
	}

	switch (item.Type) {
		case Type_Bool:
			if (nCode == BN_SETFOCUS) {
				MakeVisible(pRow);
			} else if (nCode == BN_CLICKED && item.Command == Command_Portable) {
				CommitEdit();
				m_pParent->SetPortable(pRow->btnSwitch.GetCheck() == BST_CHECKED);
				UpdateValues();
			} else if (nCode == BN_CLICKED) {
				m_pParent->SetValue(item, (pRow->btnSwitch.GetCheck() == BST_CHECKED) ? _T("true") : _T("false"));
				UpdateValues();
			}
			break;
		case Type_Choice:
		case Type_Color:
			if (nCode == CBN_SETFOCUS) {
				MakeVisible(pRow);
			} else if (nCode == CBN_DROPDOWN) {
				pRow->cbValues.SkipAnimation();
			} else if (nCode == CBN_SELCHANGE && pRow->cbValues.GetDroppedState()) {
				break; // wait until the list is closed
			} else if (nCode == CBN_SELENDCANCEL) {
				PostMessage(WM_UPDATE_VALUES); // show the used value again
			} else if (nCode == CBN_SELENDOK || nCode == CBN_SELCHANGE) {
				int nSelected = pRow->cbValues.GetCurSel();
				if (nSelected < 0 || nSelected >= (int)pRow->values.size()) break;
				CString sValue = pRow->values[nSelected];
				if (sValue == VALUE_CHOOSE_COLOR) {
					if (nCode != CBN_SELENDOK) {
						break; // do not open the dialog when using the cursor keys
					}
					PostMessage(WM_CHOOSE_COLOR, pRow->nIndex);
				} else if (!CSettingsDlg::AreValuesEqual(item, sValue, CSettingsDlg::GetValue(item))) {
					m_pParent->SetValue(item, sValue);
					PostMessage(WM_UPDATE_VALUES); // the list must not be changed while it is being closed
				}
			}
			break;
		case Type_Int:
			if (nCode == EN_SETFOCUS) {
				MakeVisible(pRow);
			} else if (nCode == EN_CHANGE) {
				m_pEditedRow = pRow;
				SetTimer(TIMER_COMMIT_NUMBER, COMMIT_DELAY_MS);
			} else if (nCode == EN_KILLFOCUS) {
				CommitEdit();
			}
			break;
		case Type_Command:
			if (nCode == BN_SETFOCUS) {
				MakeVisible(pRow);
			} else if (nCode == BN_CLICKED) {
				m_pParent->ExecuteCommand(item.Command);
			}
			break;
	}
	return 0;
}

LRESULT CSettingsPage::OnUpdateValues(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	UpdateValues();
	return 0;
}

LRESULT CSettingsPage::OnChooseColor(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	for (size_t i = 0; i < m_rows.size(); i++) {
		if (m_rows[i]->nIndex == (int)wParam) {
			const Item& item = *m_rows[i]->pItem;
			COLORREF color = m_rows[i]->color;
			if (CColorPickerDlg::Choose(m_pParent->m_hWnd, color)) {
				CString sValue;
				sValue.Format(_T("%d %d %d"), GetRValue(color), GetGValue(color), GetBValue(color));
				m_pParent->SetValue(item, sValue);
			}
			UpdateValues();
			break;
		}
	}
	return 0;
}

///////////////////////////////////////////////////////////////////////////////////
// CSettingsDlg
///////////////////////////////////////////////////////////////////////////////////

static const int NAV_WIDTH = 176; // list of the pages

CSettingsDlg::CSettingsDlg(CMainDlg* pMainDlg, int nPage) : m_page(this, &m_style), m_shortcutsPage(&m_style), m_fileTypesPage(&m_style) {
	m_pMainDlg = pMainDlg;
	m_bInitialized = false;
	m_bInWheelMessage = false;
	m_nLatestVersion = CSettingsProvider::This().GetLatestVersion();
	m_eUpdateState = (m_nLatestVersion > UpdateCheck::CurrentVersion()) ? Update_Checked : Update_NotChecked;
	m_nPage = nPage;
}

CSettingsDlg::~CSettingsDlg() {
}

CString CSettingsDlg::GetValue(const Item& item) {
	return NormalizeValue(item, CSettingsProvider::This().GetSetting(item.Key, item.Default));
}

bool CSettingsDlg::AreValuesEqual(const Item& item, LPCTSTR sValue1, LPCTSTR sValue2) {
	if (_tcsicmp(sValue1, sValue2) == 0) return true;
	if (item.Type == Type_Bool) return ToBool(sValue1, item.Default) == ToBool(sValue2, item.Default);
	if (item.Type == Type_Color) {
		COLORREF color1, color2;
		return ParseColor(sValue1, color1) && ParseColor(sValue2, color2) && color1 == color2;
	}
	CString sText1(sValue1), sText2(sValue2);
	while (sText1.Replace(_T("  "), _T(" ")) > 0);
	while (sText2.Replace(_T("  "), _T(" ")) > 0);
	if (sText1.CompareNoCase(sText2) == 0) return true;
	double dValue1, dValue2;
	return ParseNumber(sValue1, dValue1) && ParseNumber(sValue2, dValue2) && fabs(dValue1 - dValue2) < 1e-6;
}

void CSettingsDlg::ReadValues(std::vector<CString>& values) {
	values.clear();
	for (int i = 0; i < NUM_ITEMS; i++) {
		values.push_back((GetItem(i).Key == NULL) ? CString() : GetValue(GetItem(i)));
	}
}

void CSettingsDlg::ApplyChanges() {
	CSettingsProvider::This().ReloadSettings();
	std::vector<CString> values;
	ReadValues(values);
	std::vector<LPCTSTR> changedKeys;
	for (size_t i = 0; i < values.size(); i++) {
		if (values[i] != m_values[i]) {
			changedKeys.push_back(GetItem((int)i).Key);
		}
	}
	m_values = values;
	if (!changedKeys.empty()) {
		m_pMainDlg->ApplyChangedSettings(changedKeys);
	}
	UpdateTheme();
}

void CSettingsDlg::UpdateTheme() {
	COLORREF oldPage = m_style.Page, oldText = m_style.Text;
	m_style.UpdateColors();
	if (m_style.Page != oldPage || m_style.Text != oldText) {
		UITheme::ApplyToTitleBar(m_hWnd);
		UITheme::ApplyToControls(m_hWnd);
		RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
	}
}

LRESULT CSettingsDlg::OnSettingChange(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	PostMessage(WM_UPDATE_THEME); // the main window reads the new colors when it gets this message
	bHandled = FALSE;
	return 0;
}

LRESULT CSettingsDlg::OnUpdateTheme(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	UpdateTheme();
	return 0;
}

void CSettingsDlg::ShowSaveError() {
	CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("The settings cannot be saved.")), CNLS::GetString(_T("Settings")), MB_OK | MB_ICONERROR);
}

void CSettingsDlg::SetValue(const Item& item, LPCTSTR sValue) {
	if (sValue != NULL && AreValuesEqual(item, sValue, GetValue(item))) {
		return;
	}
	// only values that differ from the default are stored
	if (sValue != NULL && AreValuesEqual(item, sValue, item.Default)) {
		sValue = NULL;
	}
	bool bSuccess = CSettingsProvider::This().ChangeSetting(item.Key, sValue);
	ApplyChanges();
	if (!bSuccess) {
		ShowSaveError();
	}
}

void CSettingsDlg::SetPortable(bool bPortable) {
	bool bSuccess = CSettingsProvider::This().SetPortable(bPortable);
	ApplyChanges();
	if (!bSuccess) {
		if (bPortable) {
			CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("The program folder is write-protected. Move SwiftPic to another folder, for example on a USB stick.")),
				CNLS::GetString(_T("Settings")), MB_OK | MB_ICONERROR);
		} else {
			ShowSaveError();
		}
	}
}

void CSettingsDlg::ResetAll() {
	if (CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("Restore the default values of all settings in this window?")), CNLS::GetString(_T("Settings")),
		MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
		return;
	}
	bool bSuccess = true;
	for (int i = 0; i < NUM_ITEMS && bSuccess; i++) {
		if (GetItem(i).Key != NULL) {
			bSuccess = CSettingsProvider::This().ChangeSetting(GetItem(i).Key, NULL);
		}
	}
	std::vector<LPCTSTR> menuKeys(MENU_KEYS, MENU_KEYS + NUM_MENU_KEYS);
	for (size_t i = 0; i < menuKeys.size() && bSuccess; i++) {
		bSuccess = CSettingsProvider::This().ChangeSetting(menuKeys[i], NULL);
	}
	ApplyChanges();
	m_pMainDlg->ApplyChangedSettings(menuKeys);
	m_page.UpdateValues();
	if (!bSuccess) {
		ShowSaveError();
	}
}

void CSettingsDlg::ExecuteCommand(int nCommand) {
	switch (nCommand) {
		case Command_ResetAll:
			ResetAll();
			break;
		case Command_CheckUpdates:
			if (m_eUpdateState == Update_Checked && m_nLatestVersion > UpdateCheck::CurrentVersion()) {
				::PostMessage(m_pMainDlg->m_hWnd, WM_SHOW_UPDATE, 0, m_nLatestVersion);
				EndDialog(IDCANCEL);
			} else if (m_eUpdateState != Update_Checking) {
				m_eUpdateState = Update_Checking;
				m_page.UpdateCheckState();
				UpdateCheck::Start(m_hWnd, WM_VERSION_READ);
			}
			break;
		case Command_OpenWebsite:
			OpenUrl(m_hWnd, UpdateCheck::WEBSITE_URL);
			break;
		case Command_OpenIssues:
			OpenUrl(m_hWnd, UpdateCheck::ISSUES_URL);
			break;
		case Command_ShowLicenses:
			CLicensesDlg().DoModal(m_hWnd);
			break;
	}
}

LRESULT CSettingsDlg::OnVersionRead(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	m_nLatestVersion = (int)lParam;
	m_eUpdateState = (m_nLatestVersion > 0) ? Update_Checked : Update_Failed;
	m_page.UpdateCheckState();
	return 0;
}

void CSettingsDlg::GetUpdateTexts(CString& sHelp, CString& sButton) {
	sButton = CNLS::GetString(_T("Check now"));
	switch (m_eUpdateState) {
		case Update_NotChecked:
			sHelp = CNLS::GetString(_T("Checks GitHub for a new version"));
			break;
		case Update_Checking:
			sHelp = CNLS::GetString(_T("Checking..."));
			break;
		case Update_Failed:
			sHelp = CNLS::GetString(_T("The check failed. Is there an internet connection?"));
			break;
		case Update_Checked:
			if (m_nLatestVersion > UpdateCheck::CurrentVersion()) {
				sHelp.Format(CNLS::GetString(_T("SwiftPic %s is available")), (LPCTSTR)UpdateCheck::VersionText(m_nLatestVersion));
				sButton = CNLS::GetString(_T("Update..."));
			} else {
				sHelp = CNLS::GetString(_T("You have the latest version"));
			}
			break;
	}
}

HWND CSettingsDlg::VisiblePage() {
	HWND pages[] = { m_shortcutsPage.m_hWnd, m_fileTypesPage.m_hWnd };
	for (HWND hPage : pages) {
		if (hPage != NULL && (::GetWindowLong(hPage, GWL_STYLE) & WS_VISIBLE) != 0) return hPage;
	}
	return m_page.m_hWnd;
}

LRESULT CSettingsDlg::OnActivate(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (LOWORD(wParam) != WA_INACTIVE && m_bInitialized && VisiblePage() == m_fileTypesPage.m_hWnd) {
		m_fileTypesPage.Refresh(); // the user comes back from the Windows settings
	}
	bHandled = FALSE;
	return 0;
}

void CSettingsDlg::ShowPage() {
	HWND hPage = (m_nPage == Page_Help) ? m_shortcutsPage.m_hWnd :
		(m_nPage == Page_FileTypes) ? m_fileTypesPage.m_hWnd : m_page.m_hWnd;
	if (hPage != m_page.m_hWnd) {
		m_page.CommitEdit();
	} else {
		m_page.ShowItems(m_nPage);
	}
	HWND hOldPage = VisiblePage();
	if (hPage != hOldPage) {
		::ShowWindow(hOldPage, SW_HIDE);
		::ShowWindow(hPage, SW_SHOW);
		Layout();
	}
}

void CSettingsDlg::Layout() {
	CRect rect;
	GetClientRect(&rect);
	int nNavWidth = Scale(NAV_WIDTH), nPad = Scale(12);
	int nButtonHeight = m_style.TextHeight + Scale(12);
	int nFooterHeight = nButtonHeight + 2 * nPad;
	int nListTop = Scale(14);
	m_lbPages.MoveWindow(Scale(8), nListTop, nNavWidth - Scale(16), max(0, rect.bottom - nListTop - nFooterHeight));
	m_lblVersion.MoveWindow(Scale(21), rect.bottom - (nFooterHeight + m_style.TextHeight) / 2, max(0, nNavWidth - Scale(29)), m_style.TextHeight);
	m_page.MoveWindow(nNavWidth, 0, max(0, rect.right - nNavWidth), max(0, rect.bottom - nFooterHeight));
	m_shortcutsPage.MoveWindow(nNavWidth, 0, max(0, rect.right - nNavWidth), max(0, rect.bottom - nFooterHeight));
	m_fileTypesPage.MoveWindow(nNavWidth, 0, max(0, rect.right - nNavWidth), max(0, rect.bottom - nFooterHeight));

	int nCloseWidth = Scale(96);
	int nButtonY = rect.bottom - nPad - nButtonHeight;
	m_btnClose.MoveWindow(rect.right - Scale(24) - nCloseWidth, nButtonY, nCloseWidth, nButtonHeight);
	int nInfoX = nNavWidth + Scale(24);
	int nInfoWidth = max(0, rect.right - Scale(40) - nCloseWidth - nInfoX);
	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(m_style.Font);
	CRect rectText(0, 0, max(1, nInfoWidth), 0);
	dc.DrawText(GetText(m_lblInfo), -1, &rectText, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	int nTextHeight = min(rectText.Height(), nFooterHeight);
	m_lblInfo.MoveWindow(nInfoX, rect.bottom - (nFooterHeight + nTextHeight) / 2, nInfoWidth, nTextHeight);
}

LRESULT CSettingsDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	HelpersGUI::DisableDialogScaling(m_hWnd); // keeps the scaling of the main window
	m_style.Create(m_hWnd);
	SetWindowText(CNLS::GetString(_T("Settings")));
	SetIcon(AtlLoadIconImage(IDR_MAINFRAME, LR_DEFAULTCOLOR, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON)), FALSE);

	UITheme::ApplyToTitleBar(m_hWnd);

	ReadValues(m_values);

	DWORD nStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
	m_lbPages.Create(m_hWnd, rcDefault, NULL, nStyle | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, IDC_SETTINGS_PAGES);
	m_lbPages.SetFont(m_style.Font);
	for (int i = 0; i < NUM_PAGES; i++) {
		m_lbPages.AddString(CNLS::GetString(GetPageName(i)));
	}
	m_lbPages.SetItemHeight(0, m_style.TextHeight + Scale(20));
	m_lbPages.SetCurSel(m_nPage);
	m_page.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT);
	m_shortcutsPage.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT);
	m_fileTypesPage.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VSCROLL | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT);
	m_lblInfo.Create(m_hWnd, rcDefault, CNLS::GetString(_T("Changes are saved immediately.")), WS_CHILD | WS_VISIBLE | SS_NOPREFIX);
	m_lblInfo.SetFont(m_style.Font);
	m_lblVersion.Create(m_hWnd, rcDefault, _T("SwiftPic ") _T(SWIFTPIC_VERSION), WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_CENTERIMAGE);
	m_lblVersion.SetFont(m_style.SmallFont);
	m_btnClose.Create(m_hWnd, rcDefault, CNLS::GetString(_T("Close")), nStyle | BS_PUSHBUTTON, 0, IDCANCEL);
	m_btnClose.SetFont(m_style.Font);

	UITheme::ApplyToControls(m_hWnd);

	// Size of the window, limited to the size of the monitor
	CRect rectWork(0, 0, 1024, 768);
	MONITORINFO monitorInfo{ 0 };
	monitorInfo.cbSize = sizeof(monitorInfo);
	if (::GetMonitorInfo(::MonitorFromWindow(m_pMainDlg->m_hWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo)) {
		rectWork = monitorInfo.rcWork;
	}
	int nWidth = min(Scale(720), rectWork.Width()), nHeight = min(Scale(664), rectWork.Height());
	CRect rectMain;
	m_pMainDlg->GetWindowRect(&rectMain);
	if (rectMain.Width() < nWidth / 2 || rectMain.Height() < nHeight / 2) rectMain = rectWork;
	int nX = max(rectWork.left, min((rectMain.left + rectMain.right - nWidth) / 2, rectWork.right - nWidth));
	int nY = max(rectWork.top, min((rectMain.top + rectMain.bottom - nHeight) / 2, rectWork.bottom - nHeight));
	m_bInitialized = true;
	SetWindowPos(NULL, nX, nY, nWidth, nHeight, SWP_NOZORDER | SWP_NOACTIVATE);
	Layout();
	ShowPage();

	m_lbPages.SetFocus();
	return FALSE; // focus has been set
}

LRESULT CSettingsDlg::OnSize(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_bInitialized && wParam != SIZE_MINIMIZED) {
		Layout();
		Invalidate();
	}
	return 0;
}

LRESULT CSettingsDlg::OnGetMinMaxInfo(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	MINMAXINFO* pInfo = (MINMAXINFO*)lParam;
	pInfo->ptMinTrackSize = CPoint(min(Scale(600), ::GetSystemMetrics(SM_CXSCREEN)), min(Scale(420), ::GetSystemMetrics(SM_CYSCREEN)));
	return 0;
}

LRESULT CSettingsDlg::OnEraseBackground(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (!m_bInitialized) return 1;
	CRect rect;
	GetClientRect(&rect);
	CRect rectNav(0, 0, Scale(NAV_WIDTH), rect.bottom);
	::FillRect((HDC)wParam, &rectNav, m_style.NavBrush);
	rect.left = rectNav.right;
	::FillRect((HDC)wParam, &rect, m_style.PageBrush);
	return 1;
}

LRESULT CSettingsDlg::OnCtlColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	::SetTextColor((HDC)wParam, m_style.TextDim);
	if ((HWND)lParam == m_lblVersion.m_hWnd) {
		::SetBkColor((HDC)wParam, m_style.Nav);
		return (LRESULT)(HBRUSH)m_style.NavBrush;
	}
	::SetBkColor((HDC)wParam, m_style.Page);
	return (LRESULT)(HBRUSH)m_style.PageBrush;
}

LRESULT CSettingsDlg::OnCtlColorButton(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	return (LRESULT)(HBRUSH)m_style.PageBrush;
}

LRESULT CSettingsDlg::OnCtlColorListBox(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetBkColor((HDC)wParam, m_style.Nav);
	return (LRESULT)(HBRUSH)m_style.NavBrush;
}

LRESULT CSettingsDlg::OnMeasureItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	((MEASUREITEMSTRUCT*)lParam)->itemHeight = m_style.TextHeight + Scale(20);
	return TRUE;
}

LRESULT CSettingsDlg::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlType != ODT_LISTBOX || (int)pDraw->itemID < 0 || (int)pDraw->itemID >= NUM_PAGES) {
		bHandled = FALSE;
		return FALSE;
	}
	CDCHandle dc(pDraw->hDC);
	CRect rect(pDraw->rcItem);
	dc.FillRect(&rect, m_style.NavBrush);
	rect.DeflateRect(0, Scale(2));
	bool bSelected = (pDraw->itemState & ODS_SELECTED) != 0;
	COLORREF textColor = m_style.Text, iconColor = m_style.TextDim;
	if (bSelected) {
		UITheme::FillRoundRect(dc, rect, (float)Scale(6), m_style.NavSelected, m_style.NavSelected);
		if (m_style.NavSelected == m_style.Accent) {
			textColor = iconColor = m_style.TextOnAccent; // high contrast colors
		} else {
			iconColor = m_style.Accent;
			CRect rectMark(rect.left, rect.top + Scale(9), rect.left + Scale(3), rect.bottom - Scale(9));
			UITheme::FillRoundRect(dc, rectMark, Scale(3) * 0.5f, m_style.Accent, m_style.Accent);
		}
	}
	int nIconSize = Scale(20);
	CRect rectIcon(CPoint(rect.left + Scale(13), (rect.top + rect.bottom - nIconSize) / 2), CSize(nIconSize, nIconSize));
	UITheme::DrawIconInSquare(dc, PAGE_ICONS[pDraw->itemID], rectIcon, iconColor);
	CRect rectText(rectIcon.right + Scale(11), rect.top, rect.right - Scale(4), rect.bottom);
	HFONT hOldFont = dc.SelectFont(m_style.Font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(textColor);
	dc.DrawText(CNLS::GetString(GetPageName(pDraw->itemID)), -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	if ((pDraw->itemState & ODS_FOCUS) && (pDraw->itemState & ODS_NOFOCUSRECT) == 0) {
		dc.SetTextColor(RGB(0, 0, 0));
		dc.DrawFocusRect(&rect);
	}
	return TRUE;
}

LRESULT CSettingsDlg::OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	if (!m_bInWheelMessage) { // sent back by the page if it cannot scroll
		m_bInWheelMessage = true;
		::SendMessage(VisiblePage(), uMsg, wParam, lParam);
		m_bInWheelMessage = false;
	}
	return 0;
}

LRESULT CSettingsDlg::OnPageChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	int nPage = m_lbPages.GetCurSel();
	if (nPage >= 0) {
		m_nPage = nPage;
		ShowPage();
	}
	return 0;
}

LRESULT CSettingsDlg::OnOK(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	// Return key: use the entered number but keep the window open
	m_page.CommitEdit();
	return 0;
}

LRESULT CSettingsDlg::OnCancel(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	m_page.CommitEdit();
	EndDialog(IDCANCEL);
	return 0;
}
