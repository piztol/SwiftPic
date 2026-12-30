#pragma once

#include "resource.h"
#include "DialogStyle.h"

// Dialog to select a color
class CColorPickerDlg : public CDialogImpl<CColorPickerDlg>
{
public:
	enum { IDD = IDD_COLORPICKER };

	// Returns false if cancelled, color is not changed then
	static bool Choose(HWND hWnd, COLORREF& color);

	BEGIN_MSG_MAP(CColorPickerDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDown)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		COMMAND_HANDLER(IDC_CP_HEX, EN_CHANGE, OnHexChanged)
		COMMAND_HANDLER(IDC_CP_RED, EN_CHANGE, OnRGBChanged)
		COMMAND_HANDLER(IDC_CP_GREEN, EN_CHANGE, OnRGBChanged)
		COMMAND_HANDLER(IDC_CP_BLUE, EN_CHANGE, OnRGBChanged)
		COMMAND_ID_HANDLER(IDOK, OnClose)
		COMMAND_ID_HANDLER(IDCANCEL, OnClose)
	END_MSG_MAP()

private:
	enum EPart { Part_None, Part_Area, Part_Hue };

	CColorPickerDlg(COLORREF color);

	COLORREF m_oldColor, m_color;
	double m_dHue, m_dSaturation, m_dValue; // all in [0, 1]
	EPart m_dragPart;
	bool m_bUpdating;
	CDialogStyle m_style;
	CRect m_areaRect, m_hueRect, m_previewRect, m_swatchRect;

	void SetColor(COLORREF color);
	void UpdateFields(bool bHex, bool bRGB);
	void Drag(CPoint point);
	CRect GetSwatch(int nIndex) const;

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnHexChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnRGBChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnClose(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
};