#include "StdAfx.h"
#include "AnnotationPanel.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include <gdiplus.h>

#define ANNOTATION_PANEL_BORDER 8
#define ANNOTATION_PANEL_BUTTON_SIZE_MODERN 32
#define ANNOTATION_PANEL_GAPY 6
#define ANNOTATION_PANEL_GAPGROUPS 10
#define ANNOTATION_PANEL_MARGIN 30

// Sizes for the modern style
static const int PADDING_X = 20;
static const int PADDING_TOP = 10;
static const int OPTION_HEIGHT = 30;
static const int OPTION_GAP = 16; // between the rows
static const int BUTTON_GAP = 6; // between the buttons of a row
static const int GROUP_GAP = 20;
static const int TOOL_HEIGHT = 50;
static const int TOOL_SIZE_NO_LABEL = 36;
static const int TOOL_COLUMNS = 4;
static const int TOOL_COLUMNS_COMPACT = 5;
static const int DELETE_HEIGHT = 36;
// Order of the tools on the panel
static const CAnnotationPanel::ETool TOOLS_MODERN[CAnnotationPanel::NUM_TOOLS] = {
	CAnnotationPanel::TOOL_Select, CAnnotationPanel::TOOL_Pen, CAnnotationPanel::TOOL_Line, CAnnotationPanel::TOOL_Arrow, CAnnotationPanel::TOOL_Ellipse,
	CAnnotationPanel::TOOL_Rectangle, CAnnotationPanel::TOOL_Highlighter, CAnnotationPanel::TOOL_Mosaic, CAnnotationPanel::TOOL_Number, CAnnotationPanel::TOOL_Text
};

static const unsigned int DEFAULT_COLORS[CAnnotationPanel::NUM_COLORS] = {
	0xE81224, 0xFFC800, 0x16C60C, 0x0078D7, 0xB146C2, 0x000000, 0xFFFFFF, 0xB146C2
};

/////////////////////////////////////////////////////////////////////////////////////////////
// CAnnotationPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CAnnotationPanel::CAnnotationPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pImageProcPanel)
: CPanel(hWnd, pNotifyMouseCapture, true) {
	m_pImageProcPanel = pImageProcPanel;
	m_clientRect = CRect(0, 0, 0, 0);
	OnDPIScaleChanged();
	m_eFillKind = Fill_None;
	m_bUserColorSet = false;
	m_sDelete = CNLS::GetString(_T("Delete"));
	memcpy(m_colors, DEFAULT_COLORS, sizeof(m_colors));

	struct {
		LPCTSTR Tooltip;
		LPCTSTR Label;
		LPCTSTR Key;
		PaintHandler* Paint;
	} tools[NUM_TOOLS] = {
		{ _T("Select, move or change an annotation"), _T("Move"), _T("V"), &PaintSelectBtn },
		{ _T("Freehand line"), _T("Pen"), _T("P"), &PaintPenBtn },
		{ _T("Highlighter"), _T("Highlighter"), _T("H"), &PaintHighlighterBtn },
		{ _T("Line"), _T("Line"), _T("L"), &PaintLineBtn },
		{ _T("Arrow"), _T("Arrow"), _T("A"), &PaintArrowBtn },
		{ _T("Rectangle"), _T("Rectangle"), _T("R"), &PaintRectangleBtn },
		{ _T("Ellipse"), _T("Ellipse"), _T("E"), &PaintEllipseBtn },
		{ _T("Text"), _T("Text"), _T("T"), &PaintTextBtn },
		{ _T("Mosaic (make area unrecognizable)"), _T("Mosaic"), _T("M"), &PaintMosaicBtn },
		{ _T("Numbers, each click adds the next one"), _T("Number"), _T("N"), &PaintNumberBtn }
	};
	for (int i = 0; i < NUM_TOOLS; i++) {
		CString sTooltip = CString(CNLS::GetString(tools[i].Tooltip)) + _T(" (") + tools[i].Key + _T(")");
		AddUserPaintButton(ID_btnTool + i, (LPCTSTR)sTooltip, tools[i].Paint);
		m_toolLabels[i] = CNLS::GetString(tools[i].Label);
	}
	AddGap(ID_gap1, ANNOTATION_PANEL_GAPGROUPS);
	for (int i = 0; i < NUM_COLORS; i++) {
		if (i == NUM_COLORS - 1) {
			AddUserPaintButton(ID_btnColor + i, CNLS::GetString(_T("User defined color...")), &PaintUserColorBtn, NULL, this);
		} else {
			AddUserPaintButton(ID_btnColor + i, CNLS::GetString(_T("Color")), &PaintColorBtn, NULL, &(m_colors[i]));
		}
	}
	AddGap(ID_gap2, ANNOTATION_PANEL_GAPGROUPS);
	static const struct { LPCTSTR Tooltip; float DotRadius; } WIDTHS[NUM_WIDTHS] = {
		{ _T("Very thin line, very fine mosaic"), 0.05f },
		{ _T("Thin line, fine mosaic"), 0.085f },
		{ _T("Medium line, medium mosaic"), 0.13f },
		{ _T("Thick line, coarse mosaic"), 0.19f },
		{ _T("Very thick line, very coarse mosaic"), 0.26f }
	};
	for (int i = 0; i < NUM_WIDTHS; i++) {
		AddUserPaintButton(ID_btnWidth + i, CNLS::GetString(WIDTHS[i].Tooltip), &PaintWidthBtn, NULL, (void*)&(WIDTHS[i].DotRadius));
		GetBtnWidth(i)->SetOutlined(true);
	}
	static const struct { LPCTSTR Tooltip; int Style; } STYLES[NUM_STYLES] = { { _T("Solid line"), 0 }, { _T("Dashed line"), 1 }, { _T("Dotted line"), 2 } };
	for (int i = 0; i < NUM_STYLES; i++) {
		AddUserPaintButton(ID_btnStyle + i, CNLS::GetString(STYLES[i].Tooltip), &PaintStyleBtn, NULL, (void*)&(STYLES[i].Style));
		GetBtnStyle(i)->SetOutlined(true);
	}
	static const struct { LPCTSTR Tooltip; int Kind; } KINDS[NUM_KINDS] = {
		{ _T("Arrow with one head"), 0 }, { _T("Arrow with two heads"), 1 }, { _T("Dimension arrow with a label, e.g. 10 cm"), 2 }
	};
	for (int i = 0; i < NUM_KINDS; i++) {
		AddUserPaintButton(ID_btnKind + i, CNLS::GetString(KINDS[i].Tooltip), &PaintKindBtn, NULL, (void*)&(KINDS[i].Kind));
		GetBtnKind(i)->SetOutlined(true);
	}
	AddUserPaintButton(ID_btnLabel, CNLS::GetString(_T("Text on the arrow")), &PaintLabelBtn, NULL, this);
	AddUserPaintButton(ID_btnOutline, CNLS::GetString(_T("Without background")), &PaintOutlineBtn, NULL, this);
	GetBtnOutline()->SetLabel(CNLS::GetString(_T("Outline")));
	AddUserPaintButton(ID_btnFill, CNLS::GetString(_T("With background in the selected color")), &PaintFillBtn, NULL, this);
	GetBtnFill()->SetLabel(CNLS::GetString(_T("Filled")));
	GetBtnOutline()->SetOutlined(true);
	GetBtnFill()->SetOutlined(true);
	AddUserPaintButton(ID_btnFont, CNLS::GetString(_T("Font")), &PaintFontBtn, NULL, this);
	AddUserPaintButton(ID_btnTextSize, CNLS::GetString(_T("Text size in pixels of the image")), &PaintTextSizeBtn, NULL, this);
	ShowTextOptions(false, _T(""), _T(""));
	ShowLineOptions(-1, -1);
	ShowLabel(false, _T(""));
	ShowFillChoice(Fill_None, false);
	AddGap(ID_gap3, ANNOTATION_PANEL_GAPGROUPS);
	AddUserPaintButton(ID_btnDelete, (LPCTSTR)(CString(CNLS::GetString(_T("Delete selected annotation"))) + _T(" (Del)")), &PaintDeleteBtn, NULL, this);
}

void CAnnotationPanel::AddGap(int nID, int nGap) {
	m_controls[nID] = new CGapCtrl(this, nGap);
}

CSize CAnnotationPanel::CalculateLayoutModern(std::map<int, CRect>& positions) {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	CSize size(Scale(SIDE_PANEL_WIDTH), max(0, clientRect.Height() - Scale(SIDE_HEADER_HEIGHT) - Scale(SIDE_FOOTER_HEIGHT)));
	const int nLeft = Scale(PADDING_X), nInnerWidth = size.cx - 2 * nLeft;
	const int nHeight = Scale(OPTION_HEIGHT);
	int nGap = Scale(OPTION_GAP), nGroupGap = Scale(GROUP_GAP);

	// Tools: with labels if the window is high enough
	int nRowsWithLabels = (NUM_TOOLS + TOOL_COLUMNS - 1) / TOOL_COLUMNS;
	int nNeeded = Scale(PADDING_TOP) + nRowsWithLabels * Scale(TOOL_HEIGHT) + Scale(GROUP_GAP) + 5 * nHeight + 4 * nGap + Scale(GROUP_GAP) + Scale(DELETE_HEIGHT) + Scale(PADDING_TOP);
	bool bLabels = nNeeded <= size.cy;
	if (!bLabels) {
		// the rows are closer together in low windows
		nGap /= 2;
		nGroupGap /= 2;
	}
	int nOptionHeight = nHeight;
	if (nNeeded - nRowsWithLabels * (Scale(TOOL_HEIGHT) - Scale(TOOL_SIZE_NO_LABEL)) - Scale(TOOL_SIZE_NO_LABEL) - Scale(GROUP_GAP) - 4 * nGap > size.cy) {
		// very low window
		nGap /= 2;
		nOptionHeight = Scale(OPTION_HEIGHT - 4);
	}
	int nColumns = bLabels ? TOOL_COLUMNS : TOOL_COLUMNS_COMPACT;
	int nToolWidth = nInnerWidth / nColumns;
	int nToolHeight = bLabels ? Scale(TOOL_HEIGHT) : Scale(TOOL_SIZE_NO_LABEL);
	for (int i = 0; i < NUM_TOOLS; i++) {
		CButtonCtrl* pButton = GetBtnTool(TOOLS_MODERN[i]);
		pButton->SetLabel(bLabels ? (LPCTSTR)m_toolLabels[TOOLS_MODERN[i]] : _T(""));
		pButton->SetLabelBelow(bLabels);
		CPoint pos(nLeft + (i % nColumns) * nToolWidth, Scale(PADDING_TOP) + (i / nColumns) * nToolHeight);
		positions[ID_btnTool + TOOLS_MODERN[i]] = CRect(pos, CSize(nToolWidth, nToolHeight));
	}
	int nY = Scale(PADDING_TOP) + ((NUM_TOOLS + nColumns - 1) / nColumns) * nToolHeight + nGroupGap;

	// Options: colors, line width, line style, outline or filled. Rows that are not needed take no space, the common ones are at the top.
	// Below them the button to delete the selected annotation.
	int nColorWidth = nInnerWidth / NUM_COLORS;
	for (int i = 0; i < NUM_COLORS; i++) {
		positions[ID_btnColor + i] = CRect(CPoint(nLeft + i * nColorWidth, nY), CSize(nColorWidth, nOptionHeight));
	}
	nY += nOptionHeight + nGap;
	const int nButtonGap = Scale(BUTTON_GAP);
	auto PlaceRow = [&](int nFirstID, int nCount) {
		for (int i = 0; i < nCount; i++) {
			// equal gaps, the last button ends at the right border
			int nStart = i * (nInnerWidth + nButtonGap) / nCount, nEnd = (i + 1) * (nInnerWidth + nButtonGap) / nCount - nButtonGap;
			positions[nFirstID + i] = CRect(nLeft + nStart, nY, nLeft + nEnd, nY + nOptionHeight);
		}
	};
	PlaceRow(ID_btnWidth, NUM_WIDTHS);
	int nSizeWidth = Scale(84);
	positions[ID_btnFont] = CRect(CPoint(nLeft, nY), CSize(nInnerWidth - nSizeWidth - nButtonGap, nOptionHeight));
	positions[ID_btnTextSize] = CRect(CPoint(nLeft + nInnerWidth - nSizeWidth, nY), CSize(nSizeWidth, nOptionHeight));
	nY += nOptionHeight + nGap;
	static const struct { int ID; int Count; } ROWS[] = { { ID_btnStyle, NUM_STYLES }, { ID_btnKind, NUM_KINDS }, { ID_btnLabel, 1 }, { ID_btnOutline, 2 } };
	for (int i = 0; i < _countof(ROWS); i++) {
		PlaceRow(ROWS[i].ID, ROWS[i].Count);
		if (GetControl(ROWS[i].ID)->IsShown()) nY += nOptionHeight + nGap;
	}
	nY += nGroupGap - nGap;
	positions[ID_btnDelete] = CRect(CPoint(nLeft, nY), CSize(nInnerWidth, Scale(DELETE_HEIGHT)));
	return size;
}

void CAnnotationPanel::ShowFillChoice(EFillKind eKind, bool bFilled) {
	if (eKind != Fill_None) {
		m_eFillKind = eKind;
		GetBtnOutline()->SetLabel(CNLS::GetString((eKind == Fill_Text) ? _T("Plain") : _T("Outline")));
	}
	GetBtnOutline()->SetShow(eKind != Fill_None);
	GetBtnFill()->SetShow(eKind != Fill_None);
	GetBtnOutline()->SetActive(!bFilled);
	GetBtnFill()->SetActive(bFilled);
}

void CAnnotationPanel::ShowTextOptions(bool bShow, LPCTSTR sFont, LPCTSTR sSize) {
	m_sFont = sFont;
	m_sTextSize = sSize;
	GetControl(ID_btnFont)->SetShow(bShow);
	GetControl(ID_btnTextSize)->SetShow(bShow);
	for (int i = 0; i < NUM_WIDTHS; i++) {
		GetBtnWidth(i)->SetShow(!bShow);
	}
}

void CAnnotationPanel::ShowLineOptions(int nStyle, int nArrowKind) {
	for (int i = 0; i < NUM_STYLES; i++) {
		GetBtnStyle(i)->SetShow(nStyle >= 0);
		GetBtnStyle(i)->SetActive(i == nStyle);
	}
	for (int i = 0; i < NUM_KINDS; i++) {
		GetBtnKind(i)->SetShow(nArrowKind >= 0);
		GetBtnKind(i)->SetActive(i == nArrowKind);
	}
}

void CAnnotationPanel::ShowLabel(bool bShow, LPCTSTR sLabel) {
	m_sLabel = sLabel;
	GetControl(ID_btnLabel)->SetShow(bShow);
}

CRect CAnnotationPanel::GetLabelFieldRect(CDC& dc, const CRect& rowRect) {
	CRect rect(rowRect);
	CSize size;
	CString sLabel = CString(CNLS::GetString(_T("Label"))) + _T(":");
	dc.GetTextExtent(sLabel, sLabel.GetLength(), &size);
	rect.left += size.cx + HelpersGUI::ScaleToScreen(8);
	return rect;
}

CRect CAnnotationPanel::GetLabelTextRect() {
	CClientDC dc(m_hWnd);
	CFontHandle oldFont = dc.GetCurrentFont();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CRect rect = GetLabelFieldRect(dc, GetControl(ID_btnLabel)->GetPosition());
	dc.SelectFont(oldFont);
	rect.DeflateRect(HelpersGUI::ScaleToScreen(10), HelpersGUI::ScaleToScreen(5));
	return rect;
}

void CAnnotationPanel::OnDPIScaleChanged() {
	m_nButtonSize = (int)(ANNOTATION_PANEL_BUTTON_SIZE_MODERN * m_fDPIScale);
}

void CAnnotationPanel::PaintBackground(CDC & dc, const CPoint& offset) {
	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	UITheme::DrawPanelBackground(dc, rect, UITheme::Shape_DockedRight);
}
CRect CAnnotationPanel::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	std::map<int, CRect> positions;
	CSize size = CalculateLayoutModern(positions);
	m_clientRect = CRect(CPoint(clientRect.right - size.cx, clientRect.bottom - Scale(SIDE_FOOTER_HEIGHT) - size.cy), size);
	return m_clientRect;
}

void CAnnotationPanel::RequestRepositioning() {
	RepositionAll();
}

void CAnnotationPanel::RepositionAll() {
	PanelRect();
	std::map<int, CRect> positions;
	CalculateLayoutModern(positions);
	std::map<int, CRect>::iterator iter;
	for (iter = positions.begin(); iter != positions.end(); iter++) {
		CRect rect = iter->second;
		rect.OffsetRect(m_clientRect.TopLeft());
		m_controls[iter->first]->SetPosition(rect);
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Painting of buttons
/////////////////////////////////////////////////////////////////////////////////////////////

// Fills a rectangle with the current text color, the text color is set by the button control
static void FillWithButtonColor(CDC& dc, const CRect& rect) {
	CBrush brush;
	brush.CreateSolidBrush(dc.GetTextColor());
	dc.FillRect(&rect, brush);
}

static void DrawButtonLetter(CDC& dc, const CRect& rect, LPCTSTR sLetter) {
	CFont font;
	font.CreatePointFont((int)(1500 * rect.Width() / 300 / HelpersGUI::ScreenScaling * HelpersGUI::GetPointSizeScaling(dc)), _T("Times New Roman"), dc, true, false);
	HFONT oldFont = dc.SelectFont(font);
	dc.DrawText(sLetter, 1, (LPRECT)&rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
	dc.SelectFont(oldFont);
}

void CAnnotationPanel::PaintSelectBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Select, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintPenBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Pen, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintHighlighterBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Highlighter, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintLineBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Line, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintArrowBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Arrow, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintRectangleBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Rectangle, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintEllipseBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Ellipse, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintTextBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Text, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintMosaicBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Mosaic, rect, dc.GetTextColor());
	return;
}

void CAnnotationPanel::PaintNumberBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Number, rect, dc.GetTextColor());
}

static COLORREF ToColorRef(unsigned int nColor) {
	return RGB((nColor >> 16) & 0xFF, (nColor >> 8) & 0xFF, nColor & 0xFF);
}

static int ColorDistance(COLORREF a, COLORREF b) {
	return abs(GetRValue(a) - GetRValue(b)) + abs(GetGValue(a) - GetGValue(b)) + abs(GetBValue(a) - GetBValue(b));
}

// Radius of the circles showing a color
static float GetColorRadius(const CRect& rect) {
	return min(rect.Width(), rect.Height()) * 0.40f;
}

void CAnnotationPanel::PaintColorBtn(void* pContext, const CRect& rect, CDC& dc) {
	const UITheme::Palette& colors = UITheme::Colors();
	COLORREF color = ToColorRef(*(unsigned int*)pContext);
	float fCenterX = (rect.left + rect.right) * 0.5f, fCenterY = (rect.top + rect.bottom) * 0.5f;
	float fRadius = GetColorRadius(rect);
	if (ColorDistance(color, colors.Panel) < 150) {
		// white on a light panel or black on a dark one
		UITheme::FillCircle(dc, fCenterX, fCenterY, fRadius, colors.TextDim);
		fRadius -= 1.8f * HelpersGUI::ScreenScaling;
	}
	UITheme::FillCircle(dc, fCenterX, fCenterY, fRadius, color);
}

void CAnnotationPanel::PaintUserColorBtn(void* pContext, const CRect& rect, CDC& dc) {
	CAnnotationPanel* pThis = (CAnnotationPanel*)pContext;
	const UITheme::Palette& colors = UITheme::Colors();
	float fCenterX = (rect.left + rect.right) * 0.5f, fCenterY = (rect.top + rect.bottom) * 0.5f;
	float fRadius = GetColorRadius(rect), fLine = 2.2f * HelpersGUI::ScreenScaling;
	bool bActive = pThis->GetBtnColor(NUM_COLORS - 1)->IsActive();
	COLORREF backColor = bActive ? colors.Selected : pThis->GetBtnColor(NUM_COLORS - 1)->IsHighlighted() ? colors.Hover : colors.Panel;
	// a ring with all colors, the selected color is shown within the ring
	UITheme::DrawColorRing(dc, fCenterX, fCenterY, fRadius, fRadius - 1.6f * fLine);
	if (pThis->m_bUserColorSet) {
		UITheme::FillCircle(dc, fCenterX, fCenterY, fRadius - 2.4f * fLine, ToColorRef(pThis->m_colors[NUM_COLORS - 1]));
	}
}

// Button like a drop down list: text at the left, arrow at the right
static void PaintListButton(CDC& dc, const CRect& rect, const CString& sText, bool bHighlighted) {
	const UITheme::Palette& colors = UITheme::Colors();
	UITheme::FillRoundRect(dc, rect, (float)HelpersGUI::ScaleToScreen(6), bHighlighted ? colors.Hover : colors.Field, colors.Control);
	int nArrow = HelpersGUI::ScaleToScreen(26);
	CRect arrowRect(rect.right - nArrow, rect.CenterPoint().y - nArrow / 2, rect.right, rect.CenterPoint().y - nArrow / 2 + nArrow);
	UITheme::DrawIcon(dc, UITheme::Icon_ChevronDown, arrowRect, colors.TextDim);
	CRect textRect(rect.left + HelpersGUI::ScaleToScreen(10), rect.top, arrowRect.left, rect.bottom);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.Text);
	dc.DrawText(sText, sText.GetLength(), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

void CAnnotationPanel::PaintFontBtn(void* pContext, const CRect& rect, CDC& dc) {
	CAnnotationPanel* pThis = (CAnnotationPanel*)pContext;
	PaintListButton(dc, rect, pThis->m_sFont, pThis->GetControl(ID_btnFont)->IsHighlighted());
}

void CAnnotationPanel::PaintTextSizeBtn(void* pContext, const CRect& rect, CDC& dc) {
	CAnnotationPanel* pThis = (CAnnotationPanel*)pContext;
	PaintListButton(dc, rect, pThis->m_sTextSize, pThis->GetControl(ID_btnTextSize)->IsHighlighted());
}

void CAnnotationPanel::PaintWidthBtn(void* pContext, const CRect& rect, CDC& dc) {
	// a dot is easier to distinguish from the line tool than a line
	UITheme::FillCircle(dc, (rect.left + rect.right) * 0.5f, (rect.top + rect.bottom) * 0.5f, rect.Height() * *(const float*)pContext, dc.GetTextColor());
}

static Gdiplus::Color ToGdiplusColor(COLORREF color) {
	return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}

void CAnnotationPanel::PaintStyleBtn(void* pContext, const CRect& rect, CDC& dc) {
	int nStyle = *(const int*)pContext;
	float fScale = HelpersGUI::ScreenScaling, fHalf = min(rect.Width() * 0.32f, 24 * fScale), fX = (rect.left + rect.right) * 0.5f, fY = (rect.top + rect.bottom) * 0.5f;
	COLORREF color = dc.GetTextColor();
	if (nStyle == 2) {
		for (int i = -3; i <= 3; i++) {
			UITheme::FillCircle(dc, fX + i * fHalf / 3.2f, fY, 1.4f * fScale, color);
		}
		return;
	}
	Gdiplus::Graphics graphics(dc);
	graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
	Gdiplus::Pen pen(ToGdiplusColor(color), 2 * fScale);
	if (nStyle == 0) {
		graphics.DrawLine(&pen, fX - fHalf, fY, fX + fHalf, fY);
	} else {
		float fPart = 2 * fHalf / 11; // four dashes and three gaps
		for (int i = 0; i < 4; i++) {
			graphics.DrawLine(&pen, fX - fHalf + 3 * i * fPart, fY, fX - fHalf + (3 * i + 2) * fPart, fY);
		}
	}
}

void CAnnotationPanel::PaintKindBtn(void* pContext, const CRect& rect, CDC& dc) {
	int nKind = *(const int*)pContext;
	float fScale = HelpersGUI::ScreenScaling, fHalf = 20 * fScale, fX = (rect.left + rect.right) * 0.5f, fY = (rect.top + rect.bottom) * 0.5f, fHead = 5 * fScale;
	Gdiplus::Graphics graphics(dc);
	graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
	Gdiplus::Pen pen(ToGdiplusColor(dc.GetTextColor()), 1.5f * fScale);
	pen.SetStartCap(Gdiplus::LineCapRound);
	pen.SetEndCap(Gdiplus::LineCapRound);
	pen.SetLineJoin(Gdiplus::LineJoinRound);
	float fTip = fHalf;
	if (nKind == 2) {
		graphics.DrawLine(&pen, fX - fHalf, fY - 1.3f * fHead, fX - fHalf, fY + 1.3f * fHead);
		graphics.DrawLine(&pen, fX + fHalf, fY - 1.3f * fHead, fX + fHalf, fY + 1.3f * fHead);
		fTip -= 2.5f * fScale;
	}
	graphics.DrawLine(&pen, fX - ((nKind == 0) ? fHalf : fTip), fY, fX + fTip, fY);
	Gdiplus::PointF right[] = { Gdiplus::PointF(fX + fTip - fHead, fY - fHead), Gdiplus::PointF(fX + fTip, fY), Gdiplus::PointF(fX + fTip - fHead, fY + fHead) };
	graphics.DrawLines(&pen, right, 3);
	if (nKind != 0) {
		Gdiplus::PointF left[] = { Gdiplus::PointF(fX - fTip + fHead, fY - fHead), Gdiplus::PointF(fX - fTip, fY), Gdiplus::PointF(fX - fTip + fHead, fY + fHead) };
		graphics.DrawLines(&pen, left, 3);
	}
}

void CAnnotationPanel::PaintLabelBtn(void* pContext, const CRect& rect, CDC& dc) {
	// looks like an edit field, the edit control is placed on it when it is clicked
	CAnnotationPanel* pThis = (CAnnotationPanel*)pContext;
	const UITheme::Palette& colors = UITheme::Colors();
	CRect fieldRect = GetLabelFieldRect(dc, rect), textRect(rect);
	UITheme::FillRoundRect(dc, fieldRect, (float)HelpersGUI::ScaleToScreen(6), colors.Field, pThis->GetControl(ID_btnLabel)->IsHighlighted() ? colors.TextDim : colors.Control);
	CString sLabel = CString(CNLS::GetString(_T("Label"))) + _T(":");
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.Text);
	dc.DrawText(sLabel, sLabel.GetLength(), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	fieldRect.DeflateRect(HelpersGUI::ScaleToScreen(10), 0);
	dc.DrawText(pThis->m_sLabel, pThis->m_sLabel.GetLength(), &fieldRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

void CAnnotationPanel::PaintOutlineBtn(void* pContext, const CRect& rect, CDC& dc) {
	EFillKind eKind = ((CAnnotationPanel*)pContext)->m_eFillKind;
	UITheme::DrawIcon(dc, (eKind == Fill_Text) ? UITheme::Icon_Text : (eKind == Fill_Ellipse) ? UITheme::Icon_Ellipse : UITheme::Icon_Rectangle, rect, dc.GetTextColor());
}

void CAnnotationPanel::PaintFillBtn(void* pContext, const CRect& rect, CDC& dc) {
	COLORREF color = dc.GetTextColor();
	if (((CAnnotationPanel*)pContext)->m_eFillKind == Fill_Text) {
		// a light letter on a dark square
		int nHalf = (int)(min(rect.Width(), rect.Height()) * 0.30f + 0.5f);
		CPoint center = rect.CenterPoint();
		UITheme::FillRoundRect(dc, CRect(center.x - nHalf, center.y - nHalf, center.x + nHalf, center.y + nHalf), nHalf * 0.35f, color, color);
		CRect letterRect(rect);
		letterRect.DeflateRect(rect.Width() / 7, rect.Height() / 7);
		UITheme::DrawIcon(dc, UITheme::Icon_Text, letterRect, UITheme::Colors().Panel);
		return;
	}
	PaintOutlineBtn(pContext, rect, dc);
	float fCenterX = (rect.left + rect.right) * 0.5f, fCenterY = (rect.top + rect.bottom) * 0.5f;
	float fUnit = min(rect.Width(), rect.Height()) * 0.58f / 24;
	// covers the inner part of the icons
	CRect inner((int)(fCenterX - 8 * fUnit + 0.5f), (int)(fCenterY - 6 * fUnit + 0.5f), (int)(fCenterX + 8 * fUnit + 0.5f), (int)(fCenterY + 6 * fUnit + 0.5f));
	UITheme::FillRoundRect(dc, inner, ((CAnnotationPanel*)pContext)->m_eFillKind == Fill_Ellipse ? inner.Height() * 0.5f : fUnit * 1.5f, color, color);
}

void CAnnotationPanel::PaintDeleteBtn(void* pContext, const CRect& rect, CDC& dc) {
	// a wide button with a border: icon and text, centered
	CButtonCtrl* pButton = ((CAnnotationPanel*)pContext)->GetBtnDelete();
	const CString& sText = ((CAnnotationPanel*)pContext)->m_sDelete;
	const UITheme::Palette& colors = UITheme::Colors();
	COLORREF textColor = dc.GetTextColor();
	COLORREF fillColor = (pButton->IsHighlighted() && !pButton->IsGrayed()) ? colors.Hover : colors.Field;
	UITheme::FillRoundRect(dc, rect, (float)HelpersGUI::ScaleToScreen(7), fillColor, colors.Control);
	CSize textSize;
	dc.GetTextExtent(sText, sText.GetLength(), &textSize);
	int nIconSize = rect.Height(), nGap = HelpersGUI::ScaleToScreen(3);
	int nLeft = rect.left + (rect.Width() - (nIconSize - nGap + textSize.cx)) / 2 - nGap;
	UITheme::DrawIcon(dc, UITheme::Icon_Delete, CRect(CPoint(nLeft, rect.top), CSize(nIconSize, nIconSize)), textColor);
	CRect textRect(nLeft + nIconSize - nGap, rect.top, rect.right, rect.bottom);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(textColor);
	dc.DrawText(sText, sText.GetLength(), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	return;
}

