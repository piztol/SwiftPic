#include "StdAfx.h"
#include "MessageDlg.h"
#include "ResizeDlg.h"
#include "NLS.h"
#include "MaxImageDef.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")

double CResizeDlg::sm_dPercents = 100.0;

CResizeDlg::CResizeDlg(CSize originalSize) {
	m_blockUpdate = false;
	m_bDraggingSlider = false;
	m_nWheelRest = 0;
	m_originalSize = originalSize;
	m_newSize = CSize(0, 0);
}

CResizeDlg::~CResizeDlg(void) {
}

LRESULT CResizeDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	this->SetWindowText(CNLS::GetString(_T("Resize Image")));

	m_btnOk.Attach(GetDlgItem(IDOK));
	m_btnCancel.Attach(GetDlgItem(IDCANCEL));

	m_lblPercents.Attach(GetDlgItem(IDC_RS_LABEL_NEW_PERCENTS));
	m_lblWidth.Attach(GetDlgItem(IDC_RS_LABEL_NEW__WIDTH));
	m_lblHeight.Attach(GetDlgItem(IDC_RS_LABEL_NEW_HEIGHT));
	m_lblPixel.Attach(GetDlgItem(IDC_RS_PIXELS));
	m_lblPixel2.Attach(GetDlgItem(IDC_RS_PIXELS2));

	m_edtPercents.Attach(GetDlgItem(IDC_RS_ED_PERCENTS));
	m_edtWidth.Attach(GetDlgItem(IDC_RS_ED_WIDTH));
	m_edtHeight.Attach(GetDlgItem(IDC_RS_ED_HEIGHT));

	m_edtPercents.LimitText(4);
	m_edtWidth.LimitText(5);
	m_edtHeight.LimitText(5);


	m_btnOk.SetWindowText(CNLS::GetString(_T("OK")));
	m_btnCancel.SetWindowText(CNLS::GetString(_T("Cancel")));
	m_lblPercents.SetWindowText(CNLS::GetString(_T("New size:")));
	m_lblWidth.SetWindowText(CNLS::GetString(_T("New width:")));
	m_lblHeight.SetWindowText(CNLS::GetString(_T("New height:")));
	m_lblPixel.SetWindowText(CNLS::GetString(_T("Pixels")));
	m_lblPixel2.SetWindowText(CNLS::GetString(_T("Pixels")));



	m_blockUpdate = true;
	SetNumber(m_edtPercents, Helpers::RoundToInt(sm_dPercents));
	SetNumber(m_edtWidth, Helpers::RoundToInt(sm_dPercents * 0.01 * m_originalSize.cx));
	SetNumber(m_edtHeight, Helpers::RoundToInt(sm_dPercents * 0.01 * m_originalSize.cy));
	m_blockUpdate = false;

	m_dLastPercent = sm_dPercents;

	ApplyStyle();

	return TRUE;
}

void CResizeDlg::ApplyStyle() {
	const UITheme::Palette& colors = UITheme::Colors();
	m_backBrush.CreateSolidBrush(colors.Panel);
	m_fieldBrush.CreateSolidBrush(colors.Field);
	UITheme::ApplyToTitleBar(m_hWnd);

	NONCLIENTMETRICS metrics{ 0 };
	LOGFONT logFont{ 0 };
	if (HelpersGUI::GetNonClientMetricsForScreen(metrics)) {
		logFont = metrics.lfMessageFont;
	} else {
		::GetObject((HFONT)::GetStockObject(DEFAULT_GUI_FONT), sizeof(logFont), &logFont);
	}
	m_font.CreateFontIndirect(&logFont);
	CClientDC dc(m_hWnd);
	HFONT hOldFont = dc.SelectFont(m_font);
	TEXTMETRIC textMetric;
	dc.GetTextMetrics(&textMetric);
	dc.SelectFont(hOldFont);

	for (HWND hChild = ::GetWindow(m_hWnd, GW_CHILD); hChild != NULL; hChild = ::GetWindow(hChild, GW_HWNDNEXT)) {
		::SendMessage(hChild, WM_SETFONT, (WPARAM)(HFONT)m_font, FALSE);
	}

	const int nWidth = HelpersGUI::ScaleToScreen(520), nMargin = HelpersGUI::ScaleToScreen(24), nGap = HelpersGUI::ScaleToScreen(10);
	const int nRow = HelpersGUI::ScaleToScreen(32), nPadding = HelpersGUI::ScaleToScreen(10);
	const int nLabel = HelpersGUI::ScaleToScreen(120), nUnit = HelpersGUI::ScaleToScreen(60);
	const int nFieldLeft = nMargin + nLabel, nFieldRight = nWidth - nMargin;
	int nY = HelpersGUI::ScaleToScreen(18);

	m_sizeRect = CRect(nMargin, nY, nFieldRight, nY + textMetric.tmHeight);
	nY = m_sizeRect.bottom + HelpersGUI::ScaleToScreen(14);

	const int labels[] = { IDC_RS_LABEL_NEW_PERCENTS, IDC_RS_LABEL_NEW__WIDTH, IDC_RS_LABEL_NEW_HEIGHT };
	const int edits[] = { IDC_RS_ED_PERCENTS, IDC_RS_ED_WIDTH, IDC_RS_ED_HEIGHT };
	const int units[] = { IDC_RS_LABEL_PERCENTS, IDC_RS_PIXELS, IDC_RS_PIXELS2 };
	for (int i = 0; i < 3; i++) {
		CWindow label(GetDlgItem(labels[i])), edit(GetDlgItem(edits[i])), unit(GetDlgItem(units[i]));
		label.ModifyStyle(0, SS_CENTERIMAGE);
		label.SetWindowPos(NULL, nMargin, nY, nLabel - nGap, nRow, SWP_NOZORDER);
		if (i == 0) {
			// slider and a small field for the exact number
			m_fields[i] = CRect(nFieldRight - nUnit - HelpersGUI::ScaleToScreen(60), nY, nFieldRight - nUnit, nY + nRow);
			m_sliderRect = CRect(nFieldLeft, nY, m_fields[i].left - HelpersGUI::ScaleToScreen(6), nY + nRow);
		} else {
			m_fields[i] = CRect(nFieldLeft, nY, nFieldRight - nUnit, nY + nRow);
		}
		edit.ModifyStyle(WS_BORDER, 0);
		edit.ModifyStyleEx(WS_EX_CLIENTEDGE, 0);
		edit.SetWindowPos(NULL, m_fields[i].left + nPadding, nY + (nRow - textMetric.tmHeight) / 2, m_fields[i].Width() - 2 * nPadding, textMetric.tmHeight,
			SWP_NOZORDER | SWP_FRAMECHANGED);
		unit.ModifyStyle(0, SS_CENTERIMAGE);
		unit.SetWindowPos(NULL, m_fields[i].right + nGap, nY, nUnit - nGap, nRow, SWP_NOZORDER);
		nY += nRow + nGap;
	}

	nY += HelpersGUI::ScaleToScreen(12);

	const int nButton = HelpersGUI::ScaleToScreen(104);
	m_btnOk.ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
	m_btnCancel.ModifyStyle(BS_TYPEMASK, BS_OWNERDRAW);
	m_btnCancel.SetWindowPos(NULL, nFieldRight - nButton, nY, nButton, nRow, SWP_NOZORDER);
	m_btnOk.SetWindowPos(NULL, nFieldRight - 2 * nButton - nGap, nY, nButton, nRow, SWP_NOZORDER);
	nY += nRow + HelpersGUI::ScaleToScreen(20);

	CRect rect(0, 0, nWidth, nY);
	::AdjustWindowRectEx(&rect, GetStyle(), FALSE, GetExStyle());
	SetWindowPos(NULL, 0, 0, rect.Width(), rect.Height(), SWP_NOMOVE | SWP_NOZORDER);
	CenterWindow(GetParent());
}

LRESULT CResizeDlg::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC dc(m_hWnd);
	const UITheme::Palette& colors = UITheme::Colors();
	HWND edits[] = { m_edtPercents, m_edtWidth, m_edtHeight };
	for (int i = 0; i < 3; i++) {
		UITheme::FillRoundRect(dc, m_fields[i], (float)HelpersGUI::ScaleToScreen(4), colors.Field, (::GetFocus() == edits[i]) ? colors.Accent : colors.Control);
	}
	PaintSlider(dc.m_hDC);
	CString sSize;
	sSize.Format(_T("%s %d x %d"), CNLS::GetString(_T("Current size:")), m_originalSize.cx, m_originalSize.cy);
	HFONT hOldFont = dc.SelectFont(m_font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.TextDim);
	dc.DrawText(sSize, -1, &m_sizeRect, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	dc.SelectFont(hOldFont);
	return 0;
}

int CResizeDlg::SliderPosition(double dPercent) {
	int nRadius = HelpersGUI::ScaleToScreen(10);
	int nLeft = m_sliderRect.left + nRadius, nRight = m_sliderRect.right - nRadius;
	dPercent = min((double)MAX_SLIDER_PERCENT, max(1.0, dPercent));
	return nLeft + Helpers::RoundToInt((nRight - nLeft) * (dPercent - 1) / (MAX_SLIDER_PERCENT - 1));
}

void CResizeDlg::PaintSlider(HDC hPaintDC) {
	const UITheme::Palette& colors = UITheme::Colors();
	CDC dc;
	dc.CreateCompatibleDC(hPaintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(hPaintDC, m_sliderRect.Width(), m_sliderRect.Height());
	HBITMAP hOldBitmap = dc.SelectBitmap(bitmap);
	CRect rect(0, 0, m_sliderRect.Width(), m_sliderRect.Height());
	dc.FillRect(&rect, m_backBrush);
	int nThickness = max(2, HelpersGUI::ScaleToScreen(3)), nMid = rect.Height() / 2;
	int nStart = SliderPosition(1) - m_sliderRect.left, nEnd = SliderPosition(MAX_SLIDER_PERCENT) - m_sliderRect.left;
	int nPos = SliderPosition(m_dLastPercent) - m_sliderRect.left, nOriginal = SliderPosition(100) - m_sliderRect.left;
	CRect track(nStart, nMid - nThickness / 2, nEnd, nMid - nThickness / 2 + nThickness);
	UITheme::FillRoundRect(dc, track, nThickness * 0.5f, colors.Track, colors.Track);
	CRect mark(nOriginal, nMid - HelpersGUI::ScaleToScreen(6), nOriginal + max(1, HelpersGUI::ScaleToScreen(1)), nMid + HelpersGUI::ScaleToScreen(6));
	dc.FillSolidRect(&mark, colors.Track);
	CRect changed(min(nPos, nOriginal), track.top, max(nPos, nOriginal), track.bottom);
	if (changed.Width() > 1) UITheme::FillRoundRect(dc, changed, 0, colors.Accent, colors.Accent);
	float fRadius = (float)HelpersGUI::ScaleToScreen(m_bDraggingSlider ? 9 : 8), fCenterY = (track.top + track.bottom) * 0.5f;
	UITheme::FillCircle(dc, (float)nPos, fCenterY, fRadius, colors.Accent);
	UITheme::FillCircle(dc, (float)nPos, fCenterY, fRadius - 2.5f * HelpersGUI::ScreenScaling, colors.Panel);
	::BitBlt(hPaintDC, m_sliderRect.left, m_sliderRect.top, rect.Width(), rect.Height(), dc, 0, 0, SRCCOPY);
	dc.SelectBitmap(hOldBitmap);
}

void CResizeDlg::DragSlider(int nX) {
	int nStart = SliderPosition(1), nEnd = SliderPosition(MAX_SLIDER_PERCENT);
	int nPercent = 1 + Helpers::RoundToInt((MAX_SLIDER_PERCENT - 1) * (double)(min(nEnd, max(nStart, nX)) - nStart) / max(1, nEnd - nStart));
	if (abs(nPercent - 100) <= 2) nPercent = 100; // easier to find the original size
	if (nPercent != ConvertToNumber(m_edtPercents)) {
		SetNumber(m_edtPercents, nPercent); // updates the other fields
	}
}

LRESULT CResizeDlg::OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	if (!m_sliderRect.PtInRect(CPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)))) {
		bHandled = FALSE;
		return 0;
	}
	SetCapture();
	m_bDraggingSlider = true;
	DragSlider(GET_X_LPARAM(lParam));
	InvalidateRect(&m_sliderRect, FALSE);
	return 0;
}

LRESULT CResizeDlg::OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (m_bDraggingSlider) DragSlider(GET_X_LPARAM(lParam));
	return 0;
}

LRESULT CResizeDlg::OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_bDraggingSlider) ::ReleaseCapture();
	return 0;
}

LRESULT CResizeDlg::OnMouseWheel(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	int nDelta = GET_WHEEL_DELTA_WPARAM(wParam);
	if ((nDelta > 0) != (m_nWheelRest > 0)) m_nWheelRest = 0;
	m_nWheelRest += nDelta;
	int nSteps = m_nWheelRest / WHEEL_DELTA;
	m_nWheelRest -= nSteps * WHEEL_DELTA;
	if (nSteps == 0 || m_bDraggingSlider) {
		return 0;
	}
	// to the next multiple of the step
	int nStep = (GET_KEYSTATE_WPARAM(wParam) & MK_SHIFT) ? 10 : 5;
	double dPosition = m_dLastPercent / nStep;
	int nPercent = nStep * (nSteps + (int)((nSteps > 0) ? floor(dPosition + 1e-6) : ceil(dPosition - 1e-6)));
	nPercent = min((int)MAX_SLIDER_PERCENT, max(1, nPercent));
	if ((nSteps > 0) == (nPercent > m_dLastPercent)) { // a larger number can have been entered
		SetNumber(m_edtPercents, nPercent); // updates the other fields
	}
	return 0;
}

LRESULT CResizeDlg::OnCaptureChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	m_bDraggingSlider = false;
	InvalidateRect(&m_sliderRect, FALSE);
	return 0;
}

LRESULT CResizeDlg::OnCtlColor(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (m_backBrush.IsNull()) {
		bHandled = FALSE;
		return 0;
	}
	::SetTextColor((HDC)wParam, UITheme::Colors().Text);
	::SetBkColor((HDC)wParam, UITheme::Colors().Panel);
	return (LRESULT)(HBRUSH)m_backBrush;
}

LRESULT CResizeDlg::OnCtlColorField(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (m_fieldBrush.IsNull()) {
		bHandled = FALSE;
		return 0;
	}
	::SetTextColor((HDC)wParam, UITheme::Colors().Text);
	::SetBkColor((HDC)wParam, UITheme::Colors().Field);
	return (LRESULT)(HBRUSH)m_fieldBrush;
}

LRESULT CResizeDlg::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	DRAWITEMSTRUCT* pDraw = (DRAWITEMSTRUCT*)lParam;
	if (pDraw->CtlType != ODT_BUTTON) {
		bHandled = FALSE;
		return 0;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	bool bOk = pDraw->CtlID == IDOK;
	bool bPressed = (pDraw->itemState & ODS_SELECTED) != 0;
	CRect rect(pDraw->rcItem);
	::FillRect(pDraw->hDC, &rect, m_backBrush);
	UITheme::FillRoundRect(pDraw->hDC, rect, (float)HelpersGUI::ScaleToScreen(6), bOk ? colors.Accent : bPressed ? colors.Pressed : colors.Field,
		(bOk && !bPressed) ? colors.Accent : bPressed ? colors.Text : colors.Control);
	if ((pDraw->itemState & ODS_FOCUS) && !(pDraw->itemState & ODS_NOFOCUSRECT)) {
		CRect focusRect(rect);
		focusRect.DeflateRect(HelpersGUI::ScaleToScreen(3), HelpersGUI::ScaleToScreen(3));
		::DrawFocusRect(pDraw->hDC, &focusRect);
	}
	CString sText;
	::GetWindowText(pDraw->hwndItem, sText.GetBuffer(64), 64);
	sText.ReleaseBuffer();
	::SetBkMode(pDraw->hDC, TRANSPARENT);
	::SetTextColor(pDraw->hDC, bOk ? colors.TextOnAccent : colors.Text);
	::DrawText(pDraw->hDC, sText, sText.GetLength(), &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	return TRUE;
}

LRESULT CResizeDlg::OnEditFocus(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& bHandled) {
	for (int i = 0; i < 3; i++) {
		InvalidateRect(&m_fields[i], FALSE);
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CResizeDlg::OnResizeAndClose(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	sm_dPercents = m_dLastPercent;

	CSize newSize = CSize(ConvertToNumber(m_edtWidth), ConvertToNumber(m_edtHeight));
	if (!CheckValidSize(newSize)) {
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("The new size is too large - width or height is larger than 65535 or total number of pixels is too large!")),
			CNLS::GetString(_T("Error")), MB_OK | MB_ICONERROR);
		return 0;
	}

	m_newSize = newSize;

	EndDialog(IDOK);
	return 0;
}

LRESULT CResizeDlg::OnCancel(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(IDCANCEL);
	return 0;
}

LRESULT CResizeDlg::OnPercentChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	if (m_blockUpdate) return 0;
	m_blockUpdate = true;
	m_dLastPercent = ConvertToNumber(m_edtPercents);
	SetNumber(m_edtWidth, Helpers::RoundToInt(m_dLastPercent * 0.01 * m_originalSize.cx));
	SetNumber(m_edtHeight, Helpers::RoundToInt(m_dLastPercent * 0.01 * m_originalSize.cy));
	m_blockUpdate = false;
	InvalidateRect(&m_sliderRect, FALSE);
	return 0;
}

LRESULT CResizeDlg::OnWidthChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	if (m_blockUpdate) return 0;
	m_blockUpdate = true;
	int nWidth = ConvertToNumber(m_edtWidth);
	m_dLastPercent = 100.0 * nWidth / m_originalSize.cx;
	SetNumber(m_edtPercents, Helpers::RoundToInt(m_dLastPercent));
	SetNumber(m_edtHeight, Helpers::RoundToInt(m_dLastPercent * 0.01 * m_originalSize.cy));
	m_blockUpdate = false;
	InvalidateRect(&m_sliderRect, FALSE);
	return 0;
}

LRESULT CResizeDlg::OnHeightChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	if (m_blockUpdate) return 0;
	m_blockUpdate = true;
	int nHeight = ConvertToNumber(m_edtHeight);
	m_dLastPercent = 100.0 * nHeight / m_originalSize.cy;
	SetNumber(m_edtPercents, Helpers::RoundToInt(m_dLastPercent));
	SetNumber(m_edtWidth, Helpers::RoundToInt(m_dLastPercent * 0.01 * m_originalSize.cx));
	m_blockUpdate = false;
	InvalidateRect(&m_sliderRect, FALSE);
	return 0;
}

int CResizeDlg::ConvertToNumber(CEdit& editControl) {
	const int MAX_LEN = 16;
	TCHAR sPercents[MAX_LEN];
	editControl.GetWindowText(sPercents, MAX_LEN);
	int value = -1;
	_stscanf_s(sPercents, _T("%d"), &value);
	return value;
}

void CResizeDlg::SetNumber(CEdit& editControl, int number) {
	CString strNumber;
	if (number > 0) {
		strNumber.Format(_T("%d"), number);
	}
	editControl.SetWindowText(strNumber);
}

bool CResizeDlg::CheckValidSize(CSize size) {
	if (size.cx <= 0 || size.cy <= 0) {
		return false;
	}
	if (((long long)size.cx) * size.cy > MAX_IMAGE_PIXELS) {
		return false;
	}
	if (size.cx > MAX_IMAGE_DIMENSION || size.cy > MAX_IMAGE_DIMENSION) {
		return false;
	}
	return true;
}