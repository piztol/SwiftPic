#pragma once

#include "Panel.h"

// Toolbar for annotating images
class CAnnotationPanel : public CPanel {
public:
	// Tools in the order as shown on the panel
	enum ETool {
		TOOL_Select,
		TOOL_Pen,
		TOOL_Highlighter,
		TOOL_Line,
		TOOL_Arrow,
		TOOL_Rectangle,
		TOOL_Ellipse,
		TOOL_Text,
		TOOL_Mosaic,
		TOOL_Number,
		NUM_TOOLS
	};

	enum {
		NUM_COLORS = 8, // the last one is the user defined color
		NUM_WIDTHS = 5,
		NUM_STYLES = 3,
		NUM_KINDS = 3
	};

	// IDs of the controls on this panel. The controls are placed on the panel in this order.
	enum {
		ID_btnTool,
		ID_gap1 = ID_btnTool + NUM_TOOLS,
		ID_btnColor,
		ID_gap2 = ID_btnColor + NUM_COLORS,
		ID_btnWidth,
		ID_btnStyle = ID_btnWidth + NUM_WIDTHS, // same order as Annotations::ELineStyle
		ID_btnKind = ID_btnStyle + NUM_STYLES, // same order as Annotations::EArrowKind
		ID_btnLabel = ID_btnKind + NUM_KINDS,
		ID_btnOutline,
		ID_btnFill,
		ID_btnFont,
		ID_btnTextSize,
		ID_gap3,
		ID_btnDelete
	};
public:
	// The panel is on the given window, centered above the image processing panel or on top of the window
	CAnnotationPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pImageProcPanel);

	CButtonCtrl* GetBtnTool(int nIndex) { return GetControl<CButtonCtrl*>(ID_btnTool + nIndex); }
	CButtonCtrl* GetBtnColor(int nIndex) { return GetControl<CButtonCtrl*>(ID_btnColor + nIndex); }
	CButtonCtrl* GetBtnWidth(int nIndex) { return GetControl<CButtonCtrl*>(ID_btnWidth + nIndex); }
	CButtonCtrl* GetBtnStyle(int nIndex) { return GetControl<CButtonCtrl*>(ID_btnStyle + nIndex); }
	CButtonCtrl* GetBtnKind(int nIndex) { return GetControl<CButtonCtrl*>(ID_btnKind + nIndex); }
	CButtonCtrl* GetBtnOutline() { return GetControl<CButtonCtrl*>(ID_btnOutline); }
	CButtonCtrl* GetBtnFill() { return GetControl<CButtonCtrl*>(ID_btnFill); }
	CButtonCtrl* GetBtnDelete() { return GetControl<CButtonCtrl*>(ID_btnDelete); }

	// Shows the choice between outline and filled for the given kind of shape
	enum EFillKind {
		Fill_None, // no choice
		Fill_Rectangle,
		Fill_Ellipse,
		Fill_Text // plain text or text with a background
	};
	void ShowFillChoice(EFillKind eKind, bool bFilled);

	// Shows the font and its size instead of the line width
	void ShowTextOptions(bool bShow, LPCTSTR sFont, LPCTSTR sSize);

	// Shows the buttons for the line style and the kind of arrow, with the selected one. -1 to hide them.
	void ShowLineOptions(int nStyle, int nArrowKind);
	// Shows the field for the label of a dimension arrow
	void ShowLabel(bool bShow, LPCTSTR sLabel);
	CRect GetLabelTextRect(); // in client coordinates

	// Gets the rectangle around all line widths or the text size, empty if not visible
	CRect GetSizeRect();

	// Color format is 0x00RRGGBB
	unsigned int GetColor(int nIndex) const { return m_colors[nIndex]; }
	void SetColor(int nIndex, unsigned int nColor) { m_colors[nIndex] = nColor; if (nIndex == NUM_COLORS - 1) m_bUserColorSet = true; }


	virtual CRect PanelRect();
	virtual void RequestRepositioning();

protected:
	virtual void RepositionAll();
	virtual void OnDPIScaleChanged();
	virtual void PaintBackground(CDC & dc, const CPoint& offset);

private:
	CPanel* m_pImageProcPanel;
	CRect m_clientRect;
	int m_nButtonSize;
	unsigned int m_colors[NUM_COLORS];

	// Modern style: Panel at the right side of the window, the tools are above the options
	CString m_toolLabels[NUM_TOOLS];
	CString m_sDelete;
	EFillKind m_eFillKind; // shape shown on the buttons for outline and filled
	CString m_sFont, m_sTextSize, m_sLabel;
	bool m_bUserColorSet;


	int Scale(int nValue) const { return (int)(nValue * m_fDPIScale + 0.5f); }
	CSize CalculateLayoutModern(std::map<int, CRect>& positions);
	void AddGap(int nID, int nGap);

	// Painting handlers for the buttons
	static void PaintSelectBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintPenBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintHighlighterBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintLineBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintArrowBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintRectangleBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintEllipseBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintTextBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintMosaicBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintNumberBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintColorBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the color
	static void PaintUserColorBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintWidthBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the size of the dot
	static void PaintStyleBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the style
	static void PaintKindBtn(void* pContext, const CRect& rect, CDC& dc); // pContext is a pointer to the kind
	static void PaintLabelBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintOutlineBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintFillBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintFontBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintTextSizeBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintDeleteBtn(void* pContext, const CRect& rect, CDC& dc);
};
