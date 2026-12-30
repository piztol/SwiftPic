#include "StdAfx.h"
#include "ColorPickerDlg.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include "UITheme.h"
#include <math.h>

static const COLORREF SWATCHES[] = {
	RGB(0, 0, 0), RGB(64, 64, 64), RGB(128, 128, 128), RGB(192, 192, 192), RGB(233, 237, 242), RGB(255, 255, 255),
	RGB(229, 57, 53), RGB(251, 140, 0), RGB(253, 216, 53), RGB(67, 160, 71), RGB(30, 136, 229), RGB(142, 36, 170)
};
static const int NUM_SWATCHES = _countof(SWATCHES);

static double Limit01(double dValue) {
	return max(0.0, min(1.0, dValue));
}

static COLORREF HSVToRGB(double dHue, double dSaturation, double dValue) {
	double channels[3];
	for (int i = 0; i < 3; i++) {
		// position on the color circle relative to red, green and blue
		double dPosition = fmod(dHue * 6 + ((i == 0) ? 5 : (i == 1) ? 3 : 1), 6.0);
		channels[i] = 255 * (dValue - dValue * dSaturation * Limit01(min(dPosition, 4 - dPosition)));
	}
	return RGB(Helpers::RoundToInt(channels[0]), Helpers::RoundToInt(channels[1]), Helpers::RoundToInt(channels[2]));
}

CColorPickerDlg::CColorPickerDlg(COLORREF color) {
	m_oldColor = color;
	m_dHue = m_dSaturation = m_dValue = 0;
	m_dragPart = Part_None;
	m_bUpdating = false;
	SetColor(color);
}

bool CColorPickerDlg::Choose(HWND hWnd, COLORREF& color) {
	CColorPickerDlg dialog(color & 0xFFFFFF);
	if (dialog.DoModal(hWnd) != IDOK) {
		return false;
	}
	color = dialog.m_color;
	return true;
}

void CColorPickerDlg::SetColor(COLORREF color) {
	m_color = color;
	double r = GetRValue(color) / 255.0, g = GetGValue(color) / 255.0, b = GetBValue(color) / 255.0;
	double dMax = max(r, max(g, b)), dRange = dMax - min(r, min(g, b));
	m_dValue = dMax;
	m_dSaturation = (dMax > 0) ? dRange / dMax : 0;
	if (dRange > 0) { // the hue of a gray color is not defined, keep the last one
		double dHue = (dMax == r) ? (g - b) / dRange : (dMax == g) ? 2 + (b - r) / dRange : 4 + (r - g) / dRange;
		m_dHue = ((dHue < 0) ? dHue + 6 : dHue) / 6;
	}
}

LRESULT CColorPickerDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	SetWindowText(CNLS::GetString(_T("Select Color")));
	SetDlgItemText(IDOK, CNLS::GetString(_T("OK")));
	SetDlgItemText(IDCANCEL, CNLS::GetString(_T("Cancel")));
	CEdit(GetDlgItem(IDC_CP_HEX)).LimitText(7);
	CEdit(GetDlgItem(IDC_CP_RED)).LimitText(3);
	CEdit(GetDlgItem(IDC_CP_GREEN)).LimitText(3);
	CEdit(GetDlgItem(IDC_CP_BLUE)).LimitText(3);
	m_style.Apply(m_hWnd, IDOK);

	// the template contains hidden controls at the position of the parts painted here
	m_areaRect = CDialogStyle::GetControlRect(m_hWnd, IDC_CP_AREA);
	m_hueRect = CDialogStyle::GetControlRect(m_hWnd, IDC_CP_HUE);
	m_previewRect = CDialogStyle::GetControlRect(m_hWnd, IDC_CP_PREVIEW);
	m_swatchRect = CDialogStyle::GetControlRect(m_hWnd, IDC_CP_SWATCHES);

	UpdateFields(true, true);
	CenterWindow(GetParent());
	return TRUE;
}

void CColorPickerDlg::UpdateFields(bool bHex, bool bRGB) {
	m_bUpdating = true;
	if (bHex) {
		CString sHex;
		sHex.Format(_T("#%02X%02X%02X"), GetRValue(m_color), GetGValue(m_color), GetBValue(m_color));
		SetDlgItemText(IDC_CP_HEX, sHex);
	}
	if (bRGB) {
		SetDlgItemInt(IDC_CP_RED, GetRValue(m_color), FALSE);
		SetDlgItemInt(IDC_CP_GREEN, GetGValue(m_color), FALSE);
		SetDlgItemInt(IDC_CP_BLUE, GetBValue(m_color), FALSE);
	}
	m_bUpdating = false;
	CRect rect(m_areaRect);
	rect.UnionRect(rect, m_hueRect);
	rect.InflateRect(HelpersGUI::ScaleToScreen(8), HelpersGUI::ScaleToScreen(8));
	InvalidateRect(&rect, FALSE);
	InvalidateRect(&m_previewRect, FALSE);
}

CRect CColorPickerDlg::GetSwatch(int nIndex) const {
	const int nPerRow = NUM_SWATCHES / 2;
	int nCell = min(m_swatchRect.Width() / nPerRow, m_swatchRect.Height() / 2), nSize = nCell - HelpersGUI::ScaleToScreen(6);
	return CRect(CPoint(m_swatchRect.left + (nIndex % nPerRow) * nCell, m_swatchRect.top + (nIndex / nPerRow) * nCell), CSize(nSize, nSize));
}

LRESULT CColorPickerDlg::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	CPaintDC paintDC(m_hWnd);
	const UITheme::Palette& colors = UITheme::Colors();
	const float fBorder = (float)HelpersGUI::ScaleToScreen(4);

	// area and hue bar are painted into a bitmap to avoid flickering when dragging
	int nBorder = HelpersGUI::ScaleToScreen(8);
	CRect rect;
	rect.UnionRect(m_areaRect, m_hueRect);
	rect.InflateRect(nBorder, nBorder);
	BITMAPINFO bmInfo{ 0 };
	bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmInfo.bmiHeader.biWidth = rect.Width();
	bmInfo.bmiHeader.biHeight = -rect.Height();
	bmInfo.bmiHeader.biPlanes = 1;
	bmInfo.bmiHeader.biBitCount = 32;
	uint32* pPixels = NULL;
	CBitmap bitmap;
	bitmap.CreateDIBSection(paintDC, &bmInfo, DIB_RGB_COLORS, (void**)&pPixels, NULL, 0);
	if (pPixels != NULL) {
		COLORREF hue = HSVToRGB(m_dHue, 1, 1);
		for (int y = 0; y < rect.Height(); y++) {
			for (int x = 0; x < rect.Width(); x++) {
				CPoint point(rect.left + x, rect.top + y);
				COLORREF color = colors.Panel;
				if (m_areaRect.PtInRect(point)) {
					double s = (double)(point.x - m_areaRect.left) / max(1, m_areaRect.Width() - 1);
					double v = 1 - (double)(point.y - m_areaRect.top) / max(1, m_areaRect.Height() - 1);
					color = RGB((int)(v * (255 - s * (255 - GetRValue(hue))) + 0.5), (int)(v * (255 - s * (255 - GetGValue(hue))) + 0.5),
						(int)(v * (255 - s * (255 - GetBValue(hue))) + 0.5));
				} else if (m_hueRect.PtInRect(point)) {
					color = HSVToRGB((double)(point.y - m_hueRect.top) / m_hueRect.Height(), 1, 1);
				}
				pPixels[y * rect.Width() + x] = (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
			}
		}
		CDC memDC;
		memDC.CreateCompatibleDC(paintDC);
		HBITMAP hOldBitmap = memDC.SelectBitmap(bitmap);
		memDC.SetViewportOrg(-rect.left, -rect.top);
		float fX = (float)(m_areaRect.left + m_dSaturation * (m_areaRect.Width() - 1)), fY = (float)(m_areaRect.top + (1 - m_dValue) * (m_areaRect.Height() - 1));
		float fScale = HelpersGUI::ScreenScaling;
		UITheme::FillCircle(memDC, fX, fY, 7 * fScale, RGB(40, 40, 40));
		UITheme::FillCircle(memDC, fX, fY, 6 * fScale, RGB(255, 255, 255));
		UITheme::FillCircle(memDC, fX, fY, 4 * fScale, m_color);
		int nMarkerY = m_hueRect.top + Helpers::RoundToInt(m_dHue * (m_hueRect.Height() - 1)), nHalf = HelpersGUI::ScaleToScreen(4);
		CRect marker(m_hueRect.left - nHalf, nMarkerY - nHalf, m_hueRect.right + nHalf, nMarkerY + nHalf);
		UITheme::FillRoundRect(memDC, marker, fBorder, RGB(255, 255, 255), RGB(40, 40, 40));
		memDC.SetViewportOrg(0, 0);
		paintDC.BitBlt(rect.left, rect.top, rect.Width(), rect.Height(), memDC, 0, 0, SRCCOPY);
		memDC.SelectBitmap(hOldBitmap);
	}

	// old and new color side by side
	CRect preview(m_previewRect);
	paintDC.FillSolidRect(&preview, colors.Panel);
	UITheme::FillRoundRect(paintDC, preview, fBorder, m_color, colors.Control);
	CRect oldRect(preview.left + 1, preview.top + 1, preview.left + preview.Width() / 2, preview.bottom - 1);
	paintDC.FillSolidRect(&oldRect, m_oldColor);
	for (int i = 0; i < NUM_SWATCHES; i++) {
		UITheme::FillRoundRect(paintDC, GetSwatch(i), fBorder, SWATCHES[i], colors.Control);
	}
	return 0;
}

void CColorPickerDlg::Drag(CPoint point) {
	if (m_dragPart == Part_Area) {
		m_dSaturation = Limit01((double)(point.x - m_areaRect.left) / max(1, m_areaRect.Width() - 1));
		m_dValue = 1 - Limit01((double)(point.y - m_areaRect.top) / max(1, m_areaRect.Height() - 1));
	} else if (m_dragPart == Part_Hue) {
		m_dHue = min(0.9999, Limit01((double)(point.y - m_hueRect.top) / m_hueRect.Height()));
	} else {
		return;
	}
	m_color = HSVToRGB(m_dHue, m_dSaturation, m_dValue);
	UpdateFields(true, true);
}

LRESULT CColorPickerDlg::OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	CPoint point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	CRect hueRect(m_hueRect);
	hueRect.InflateRect(HelpersGUI::ScaleToScreen(4), HelpersGUI::ScaleToScreen(4));
	m_dragPart = m_areaRect.PtInRect(point) ? Part_Area : hueRect.PtInRect(point) ? Part_Hue : Part_None;
	if (m_dragPart != Part_None) {
		SetCapture();
		Drag(point);
	}
	for (int i = 0; i < NUM_SWATCHES; i++) {
		if (GetSwatch(i).PtInRect(point)) {
			SetColor(SWATCHES[i]);
			UpdateFields(true, true);
		}
	}
	return 0;
}

LRESULT CColorPickerDlg::OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (::GetCapture() == m_hWnd) {
		Drag(CPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
	}
	return 0;
}

LRESULT CColorPickerDlg::OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (::GetCapture() == m_hWnd) {
		::ReleaseCapture();
	}
	m_dragPart = Part_None;
	return 0;
}

LRESULT CColorPickerDlg::OnHexChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	if (m_bUpdating) return 0;
	TCHAR sText[16] = { 0 };
	GetDlgItemText(IDC_CP_HEX, sText, _countof(sText));
	CString sHex(sText);
	sHex.Remove(_T('#'));
	if (sHex.GetLength() == 6 && sHex.SpanIncluding(_T("0123456789abcdefABCDEF")).GetLength() == 6) {
		unsigned long nColor = _tcstoul(sHex, NULL, 16);
		SetColor(RGB((nColor >> 16) & 0xFF, (nColor >> 8) & 0xFF, nColor & 0xFF));
		UpdateFields(false, true);
	}
	return 0;
}

LRESULT CColorPickerDlg::OnRGBChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	if (m_bUpdating) return 0;
	SetColor(RGB(min(255u, GetDlgItemInt(IDC_CP_RED, NULL, FALSE)), min(255u, GetDlgItemInt(IDC_CP_GREEN, NULL, FALSE)),
		min(255u, GetDlgItemInt(IDC_CP_BLUE, NULL, FALSE))));
	UpdateFields(true, false);
	return 0;
}

LRESULT CColorPickerDlg::OnClose(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(wID);
	return 0;
}