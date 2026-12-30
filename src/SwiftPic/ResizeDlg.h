// Change size of image dialog
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include "resource.h"
#include "ImageProcessingTypes.h"

// Allows to change image size, i.e. resample the image.
class CResizeDlg : public CDialogImpl<CResizeDlg>
{
public:
	enum { IDD = IDD_RESIZE };

	BEGIN_MSG_MAP(CResizeDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnCtlColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColor)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnCtlColor)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnCtlColorField)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		COMMAND_CODE_HANDLER(EN_SETFOCUS, OnEditFocus)
		COMMAND_CODE_HANDLER(EN_KILLFOCUS, OnEditFocus)
		COMMAND_ID_HANDLER(IDOK, OnResizeAndClose)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
		COMMAND_HANDLER(IDC_RS_ED_PERCENTS, EN_CHANGE, OnPercentChanged)
		COMMAND_HANDLER(IDC_RS_ED_WIDTH, EN_CHANGE, OnWidthChanged)
		COMMAND_HANDLER(IDC_RS_ED_HEIGHT, EN_CHANGE, OnHeightChanged)
	END_MSG_MAP()

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnResizeAndClose(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnCancel(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnPercentChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnWidthChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnHeightChanged(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);

	LRESULT OnPaint(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColor(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCtlColorField(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnLButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnLButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnCaptureChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnMouseWheel(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEditFocus(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled);

	CResizeDlg(CSize originalSize);
	~CResizeDlg(void);

	// only valid when dialog confirmed with OK
	CSize GetNewSize() { return m_newSize; }


private:
	CButton m_btnOk;
	CButton m_btnCancel;
	CStatic m_lblPercents;
	CStatic m_lblWidth;
	CStatic m_lblHeight;
	CStatic m_lblPixel;
	CStatic m_lblPixel2;
	CEdit m_edtPercents;
	CEdit m_edtWidth;
	CEdit m_edtHeight;

	CSize m_originalSize;
	CSize m_newSize;
	bool m_blockUpdate;
	double m_dLastPercent;

	// Layout, fonts and colors of the user interface style
	void ApplyStyle();

	CFont m_font;
	CBrush m_backBrush;
	CBrush m_fieldBrush;
	CRect m_fields[3]; // frames painted around the edit fields
	CRect m_sliderRect;
	bool m_bDraggingSlider;
	int m_nWheelRest; // for mice that send parts of a step
	CRect m_sizeRect; // text with the current size of the image

	static double sm_dPercents;

	enum { MAX_SLIDER_PERCENT = 200 }; // larger values can be entered as number
	int SliderPosition(double dPercent);
	void PaintSlider(HDC hPaintDC);
	void DragSlider(int nX);
	void Close();
	int ConvertToNumber(CEdit& editControl);
	void SetNumber(CEdit& editControl, int number);
	bool CheckValidSize(CSize size);
};
