#include "StdAfx.h"
#include "GUIControls.h"
#include "Panel.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"
#include <math.h>

#define WINPROP_THIS _T("JV_THIS")

/////////////////////////////////////////////////////////////////////////////////////////////
// Helpers
/////////////////////////////////////////////////////////////////////////////////////////////

static CSize GetTextRect(HWND hWnd, LPCTSTR sText) {
	CClientDC dc(hWnd); // no CPaintDC, this would validate the window when the size is needed while painting is pending
	HFONT hOldFont = dc.GetCurrentFont();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CSize textlen;
	dc.GetTextExtent(sText, (int)_tcslen(sText), &textlen);
	dc.SelectFont(hOldFont);
	return textlen;
}

static CSize GetTextRect(CDC & dc, LPCTSTR sText) {
	HelpersGUI::SelectDefaultGUIFont(dc);
	CSize textlen;
	dc.GetTextExtent(sText, (int)_tcslen(sText), &textlen);
	return textlen;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CUICtrl
/////////////////////////////////////////////////////////////////////////////////////////////

CUICtrl::CUICtrl(CPanel* pPanel) { 
	m_pPanel = pPanel; 
	m_bShow = true; 
	m_bHighlight = false; 
	m_position = CRect(0, 0, 0, 0);
	m_pos2Screen = CPoint(0, 0);
}

void CUICtrl::OnPaint(CDC & dc, const CPoint& offset) {
	HelpersGUI::SelectDefaultGUIFont(dc);
	dc.SetBkMode(TRANSPARENT);

	m_pos2Screen = CPoint(-offset.x, -offset.y);

	CRect pos(m_position);
	pos.OffsetRect(offset);
	PreDraw(dc, pos);
	// the modern style has panels with a solid background, no outline is needed to make the controls visible
	Draw(dc, pos, false);
	return;
}

void CUICtrl::SetShow(bool bShow, bool bInvalidate) { 
	if (bShow != m_bShow) {
		m_bShow = bShow;
		if (m_pPanel != NULL && bInvalidate) {
			CRect pos(m_position);
			pos.InflateRect(1, 1);
			::InvalidateRect(m_pPanel->GetHWND(), &pos, FALSE); // trigger redraw of area
		}
	}
}

void CUICtrl::SetTooltip(LPCTSTR sTooltipText) {
	m_pPanel->GetTooltipMgr().AddTooltip(this, sTooltipText);
}

void CUICtrl::SetTooltipHandler(TooltipHandler ttHandler, void* pContext) {
	m_pPanel->GetTooltipMgr().AddTooltipHandler(this, ttHandler, pContext);
}

void CUICtrl::PreDraw(CDC & dc, CRect position) {
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CTextCtrl
/////////////////////////////////////////////////////////////////////////////////////////////

CTextCtrl::CTextCtrl(CPanel* pPanel, LPCTSTR sTextInit, bool bEditable, 
					 TextChangedHandler* textChangedHandler, void* pContext) : CUICtrl(pPanel) {
	 m_bEditable = bEditable;
	 m_bRightAligned = false;
	 m_bBold = false;
	 m_bAllowMultiline = false;
	 m_textChangedHandler = textChangedHandler;
	 m_pContext = pContext;
	 m_textSize = CSize(0, 0);
	 m_nMaxTextWidth = HelpersGUI::ScaleToScreen(200);
	 m_pEdit = NULL;
	 m_hBoldFont = NULL;
	 m_highlightOnMouseOver = false;
	 SetText((sTextInit == NULL) ? _T("") : sTextInit);
}

CTextCtrl::~CTextCtrl() {
	if (m_hBoldFont != NULL) {
		::DeleteObject(m_hBoldFont);
	}
}

void CTextCtrl::SetText(LPCTSTR sText) {
	m_sText = sText;
	m_textSize = GetTextRectangle(m_pPanel->GetHWND(), m_sText);
	m_pPanel->RequestRepositioning();
	TerminateEditMode(false);
}

void CTextCtrl::SetEditable(bool bEditable) {
	m_bEditable = bEditable;
	TerminateEditMode(false);
}

void CTextCtrl::SetBold(bool bValue) {
	m_bBold = bValue;
	m_textSize = GetTextRectangle(m_pPanel->GetHWND(), m_sText);
	m_pPanel->RequestRepositioning();
}

void CTextCtrl::OnScreenScalingChanged(float fFactor) {
	TerminateEditMode(true);
	if (m_hBoldFont != NULL) {
		::DeleteObject(m_hBoldFont);
		m_hBoldFont = NULL;
	}
	m_nMaxTextWidth = (int)(m_nMaxTextWidth * fFactor + 0.5f);
	m_textSize = GetTextRectangle(m_pPanel->GetHWND(), m_sText);
}

bool CTextCtrl::EnterEditMode() {
	if (!IsShown() || !m_bEditable) return false;
	if (m_pEdit != NULL) return true; // already in edit mode

	CRect rectEdit = m_position;
	int nDiff = m_position.Height() / 6;
	rectEdit.left -= 2;
	rectEdit.right = rectEdit.left + m_nMaxTextWidth;
	rectEdit.top += nDiff + 1;
	rectEdit.bottom -= nDiff - 1;
	m_pEdit = new CEdit();
	m_pEdit->Create(m_pPanel->GetHWND(), _U_RECT(&rectEdit), 0, WS_BORDER | WS_CHILD | ES_AUTOHSCROLL, 0);

	// Subclass edit control to capture the ESC and ENTER keys
	// ms-help://MS.VSExpressCC.v80/MS.VSIPCC.v80/MS.PSDKSVR2003R2.1033/winui/winui/windowsuserinterface/windowing/windowprocedures/usingwindowprocedures.htm
	m_OrigEditProc = (WNDPROC) ::SetWindowLongPtr(m_pEdit->m_hWnd, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);
	SetProp(m_pEdit->m_hWnd, WINPROP_THIS, (HANDLE) this);

	m_pEdit->SetFont(HelpersGUI::GetStockGUIFont(CClientDC(m_pEdit->m_hWnd)));
	m_pEdit->SetWindowText(m_sText);
	m_pEdit->LimitText(256);
	m_pEdit->ShowWindow(SW_SHOW);
	m_pEdit->SetFocus();
	int last_dot_pos = m_sText.ReverseFind(_T('.'));
	if (last_dot_pos == -1) {
		// this selects the whole box
		m_pEdit->SetSelAll();
	} else {
		// select up till the extension
		m_pEdit->SetSel(0, last_dot_pos, FALSE);
	}
	return true;
}

void CTextCtrl::TerminateEditMode(bool bAcceptNewText) {
	if (m_pEdit) {
		TCHAR newName[MAX_PATH];
		m_pEdit->GetWindowText(newName, MAX_PATH);
		::RemoveProp(m_pEdit->m_hWnd, WINPROP_THIS);
		::SetWindowLongPtr(m_pEdit->m_hWnd, GWLP_WNDPROC, (LONG_PTR)m_OrigEditProc);
		m_pEdit->DestroyWindow();
		delete m_pEdit;
		::SetFocus(m_pPanel->GetHWND());
		m_pEdit = NULL;
		if (bAcceptNewText) {
			if (_tcscmp(newName, m_sText) != 0) {
				bool bSetNewName = true;
				if (m_textChangedHandler != NULL) {
					bSetNewName = m_textChangedHandler(m_pContext, *this, newName);
				}
				if (bSetNewName) SetText(newName);
			}
		}
		CRect rect(m_position);
		rect.right = rect.left + m_textSize.cx + HelpersGUI::ScaleToScreen(20);
		::InvalidateRect(m_pPanel->GetHWND(), &rect, FALSE);
	}
}

bool CTextCtrl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (m_bEditable) {
		CPoint mousePos(nX, nY);
		if (m_position.PtInRect(mousePos)) {
			if (eMouseEvent == MouseEvent_BtnDown) {
				EnterEditMode();
			}
			return true;
		} else {
			TerminateEditMode(true);
		}
	}
	return false;
}

bool CTextCtrl::OnMouseMove(int nX, int nY) {
	if (m_highlightOnMouseOver || (m_bEditable && m_pEdit == NULL)) {
		CPoint mousePos(nX, nY);
		if (m_position.PtInRect(mousePos)) {
			if (!m_bHighlight) {
				m_bHighlight = true;
				::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
			}
		} else if (m_bHighlight) {
			m_bHighlight = false;
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
	}

	return m_pEdit != NULL;
}

void CTextCtrl::CreateBoldFont(CDC & dc) {
	if (m_hBoldFont == NULL) {
		HelpersGUI::SelectDefaultGUIFont(dc);
		m_hBoldFont = HelpersGUI::CreateBoldFontOfSelectedFont(dc);
	}
}

int CTextCtrl::GetTextRectangleHeight(HWND hWnd, int nWidth) {
	if (m_bAllowMultiline) {
		CClientDC dc(hWnd);
		if (m_bBold) {
			CreateBoldFont(dc);
			dc.SelectFont(m_hBoldFont);
		} else {
			HelpersGUI::SelectDefaultGUIFont(dc);
		}
		CRect textRect(0, 0, nWidth, 1);
		dc.DrawText(m_sText, m_sText.GetLength(), &textRect, DT_WORDBREAK | DT_CALCRECT | DT_VCENTER | DT_LEFT);
		dc.SelectStockFont(DEFAULT_GUI_FONT);
		return textRect.Height();
	} else {
		return GetTextRectangle(hWnd, m_sText).cy;
	}
}

CSize CTextCtrl::GetTextRectangle(HWND hWnd, LPCTSTR sText) {
	if (m_bBold) {
		CClientDC dc(hWnd);
		CreateBoldFont(dc);
		dc.SelectFont(m_hBoldFont);
		CSize textlen;
		dc.GetTextExtent(sText, (int)_tcslen(sText), &textlen);
		dc.SelectStockFont(DEFAULT_GUI_FONT);
		return CSize(textlen.cx + 1, textlen.cy);
	} else {
		return GetTextRect(hWnd, sText);
	}
}

void CTextCtrl::Draw(CDC & dc, CRect position, bool bBlack) {
	if (m_bBold) {
		CreateBoldFont(dc);
		dc.SelectFont(m_hBoldFont);
	} else {
		HelpersGUI::SelectDefaultGUIFont(dc);
	}
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(m_bHighlight ? UITheme::Colors().Accent : UITheme::Colors().Text);
	unsigned int nAlignment = m_bRightAligned ? DT_RIGHT : DT_LEFT;
	unsigned int nMultiline = m_bAllowMultiline ? DT_WORDBREAK : DT_SINGLELINE | DT_WORD_ELLIPSIS;
	unsigned int nFlags = nAlignment | DT_VCENTER | nMultiline | DT_NOPREFIX;
	if (m_bAllowMultiline) {
		CRect pos(position);
		int nHeight = dc.DrawText(m_sText, m_sText.GetLength(), &pos, nFlags | DT_CALCRECT);
		position.OffsetRect(0, (position.Height() - nHeight) / 2);
	}
	dc.DrawText(m_sText, m_sText.GetLength(), &position, nFlags);
	dc.SelectStockFont(DEFAULT_GUI_FONT);
}

// Subclass procedure 
LRESULT APIENTRY CTextCtrl::EditSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
	CTextCtrl* pThis = (CTextCtrl*)::GetProp(hwnd, WINPROP_THIS);
	if (uMsg == WM_GETDLGCODE) {
		return DLGC_WANTALLKEYS; // else we never get the ESC key...
	} else if (uMsg == WM_KEYDOWN) {
		if (wParam == VK_ESCAPE) {
			pThis->TerminateEditMode(false);
			return TRUE;
		} else if (wParam == VK_RETURN) {
			pThis->TerminateEditMode(true);
			return TRUE;
		}
	}

	return ::CallWindowProc(pThis->m_OrigEditProc, hwnd, uMsg, 
		wParam, lParam); 
} 

/////////////////////////////////////////////////////////////////////////////////////////////
// CURLCtrl
/////////////////////////////////////////////////////////////////////////////////////////////

CURLCtrl::CURLCtrl(CPanel* pPanel, LPCTSTR sText, LPCTSTR sURL, bool outlineText, void* pContext) : CTextCtrl(pPanel, sText, false, NULL, pContext)
{
	m_sURL = sURL;
	m_outlineText = outlineText;
	m_highlightOnMouseOver = true;
	m_handCursorSet = false;
}

void CURLCtrl::SetURL(LPCTSTR sURL) {
	m_sURL = sURL;
}

bool CURLCtrl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	CPoint mousePos(nX, nY);
	if (m_position.PtInRect(mousePos)) {
		if (eMouseEvent == MouseEvent_BtnDown) {
			NavigateToURL();
		}
		return true;
	}
	return false;
}

bool CURLCtrl::OnMouseMove(int nX, int nY) {
	bool result = CTextCtrl::OnMouseMove(nX, nY);
	CPoint mousePos(nX, nY);
	if (m_position.PtInRect(mousePos)) {
		if (!m_handCursorSet) {
			::SetCursor(::LoadCursor(NULL, IDC_HAND));
			m_handCursorSet = true;
		}
	}
	else if (m_handCursorSet) {
		m_handCursorSet = false;
	}
	return result;
}

bool CURLCtrl::MouseCursorCaptured() {
	return m_handCursorSet;
}

void CURLCtrl::Draw(CDC & dc, CRect position, bool bBlack) {
	if (m_outlineText || !bBlack) {
		CTextCtrl::Draw(dc, position, bBlack);
	}
}

void CURLCtrl::NavigateToURL() {
	if (!m_sURL.IsEmpty())
		::ShellExecute(m_pPanel->GetHWND(), _T("open"), m_sURL, NULL, NULL, SW_SHOW);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CButtonCtrl
/////////////////////////////////////////////////////////////////////////////////////////////

CButtonCtrl::CButtonCtrl(CPanel* pPanel, LPCTSTR sButtonText, 
						 ButtonPressedHandler* buttonPressedHandler, void* pContext, int nParameter) : CUICtrl(pPanel) {
	m_sText = sButtonText;
	m_paintHandler = NULL;
	m_pPaintContext = NULL;
	m_buttonPressedHandler = buttonPressedHandler;
	m_pContext = pContext;
	m_nParameter = nParameter;
	m_textSize = GetTextRect(m_pPanel->GetHWND(), m_sText);
	m_bDragging = false;
	m_bActive = false;
	m_extendedArea = CRect(0, 0, 0, 0);
	m_dimmingFactor = 0.0f;
	m_bPrimary = false;
	m_backColor = m_backTextColor = CLR_INVALID;
	m_bGrayed = false;
	m_bLabelBelow = false;
	m_bSegment = false;
	m_bRound = false;
	m_bFlat = false;
	m_bSoft = false;
	m_bOutlined = false;
	m_holdHandler = NULL;
	m_dSwapProgress = 1;
}

CButtonCtrl::CButtonCtrl(CPanel* pPanel, PaintHandler* paintHandler, ButtonPressedHandler* buttonPressedHandler,
						 void* pPaintContext, void* pContext, int nParameter) : CUICtrl(pPanel) {
	m_paintHandler = paintHandler;
	m_pPaintContext = pPaintContext;
	m_buttonPressedHandler = buttonPressedHandler;
	m_pContext = pContext;
	m_nParameter = nParameter;
	m_textSize = CSize(0, 0);
	m_bDragging = false;
	m_bActive = false;
	m_extendedArea = CRect(0, 0, 0, 0);
	m_dimmingFactor = 0.0f;
	m_bPrimary = false;
	m_backColor = m_backTextColor = CLR_INVALID;
	m_bGrayed = false;
	m_bLabelBelow = false;
	m_bSegment = false;
	m_bRound = false;
	m_bFlat = false;
	m_bSoft = false;
	m_bOutlined = false;
	m_holdHandler = NULL;
	m_dSwapProgress = 1;
}

void CButtonCtrl::SetActive(bool bActive) {
	if (bActive != m_bActive) {
		m_bActive = bActive;
		if (this->m_bShow) {
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
	}
}

void CButtonCtrl::SetGrayed(bool bGrayed) {
	if (bGrayed != m_bGrayed) {
		m_bGrayed = bGrayed;
		if (m_bShow) {
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
	}
}

void CButtonCtrl::SetText(LPCTSTR sText) {
	if (m_sText != sText) {
		m_sText = sText;
		m_textSize = GetTextRect(m_pPanel->GetHWND(), m_sText);
	}
}

void CButtonCtrl::SetSwapProgress(double dProgress) {
	m_dSwapProgress = dProgress;
	::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
}

void CButtonCtrl::DrawSwappedText(CDC & dc, const CRect& position) {
	int nColon = m_sText.Find(_T(':'));
	CString sLeft = m_sText.Left(nColon), sRight = m_sText.Mid(nColon + 1);
	CSize left, colon, right;
	dc.GetTextExtent(sLeft, sLeft.GetLength(), &left);
	dc.GetTextExtent(_T(":"), 1, &colon);
	dc.GetTextExtent(sRight, sRight.GetLength(), &right);
	double dPos = m_dSwapProgress * m_dSwapProgress * (3 - 2 * m_dSwapProgress); // slow at start and end
	int nX = (position.left + position.right - left.cx - colon.cx - right.cx) / 2;
	int nArc = (int)(HelpersGUI::ScaleToScreen(8) * sin(dPos * 3.14159265358979) + 0.5); // one number passes above, the other one below
	auto DrawPart = [&](LPCTSTR sPart, int nFrom, int nTo, int nOffsetY) {
		CRect rect(position);
		rect.left = nX + (int)floor(nFrom + (nTo - nFrom) * dPos + 0.5);
		rect.OffsetRect(0, nOffsetY);
		dc.DrawText(sPart, -1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
	};
	DrawPart(sLeft, right.cx + colon.cx, 0, -nArc);
	DrawPart(_T(":"), right.cx, left.cx, 0);
	DrawPart(sRight, 0, left.cx + colon.cx, nArc);
}

void CButtonCtrl::SetLabel(LPCTSTR sLabel) {
	m_sLabel = sLabel;
	m_textSize = GetTextRect(m_pPanel->GetHWND(), m_sLabel);
}

void CButtonCtrl::OnScreenScalingChanged(float fFactor) {
	m_textSize = GetTextRect(m_pPanel->GetHWND(), m_sLabel.IsEmpty() ? m_sText : m_sLabel);
}

CSize CButtonCtrl::GetMinSize() {
	return CSize(m_textSize.cx + HelpersGUI::ScaleToScreen(26), m_textSize.cy + HelpersGUI::ScaleToScreen(6));
}

bool CButtonCtrl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	bool bRetVal = false;
	CPoint mousePos(nX, nY);
	CRect extendedPosition(m_position.left + m_extendedArea.left, m_position.top + m_extendedArea.top,
		m_position.right + m_extendedArea.right, m_position.bottom + m_extendedArea.bottom);
	if (extendedPosition.PtInRect(mousePos)) {
		if (eMouseEvent == MouseEvent_BtnDown) {
			m_pPanel->CaptureMouse(this);
			m_bDragging = true;
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
			if (m_holdHandler != NULL) m_holdHandler(m_pContext, m_nParameter, *this);
			return true;
		}
		if (eMouseEvent == MouseEvent_BtnUp && m_buttonPressedHandler != NULL) {
			m_buttonPressedHandler(m_pContext, m_nParameter, *this);
			bRetVal = true;
		}
	}
	
	if (m_bDragging) {
		m_pPanel->ReleaseMouse(this);
		m_bDragging = false;
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		if (m_holdHandler != NULL) m_holdHandler(m_pContext, m_nParameter, *this);
		bRetVal = true; // eat this event when the mouse was captured
	}
	return bRetVal;
}

bool CButtonCtrl::OnMouseMove(int nX, int nY) {
	CPoint mousePos(nX, nY);
	CRect extendedPosition(m_position.left + m_extendedArea.left, m_position.top + m_extendedArea.top,
		m_position.right + m_extendedArea.right, m_position.bottom + m_extendedArea.bottom);
	if (extendedPosition.PtInRect(mousePos)) {
		if (!m_bHighlight) {
			m_bHighlight = true;
			::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
		}
	} else if (m_bHighlight) {
		m_bHighlight = false;
		::InvalidateRect(m_pPanel->GetHWND(), &m_position, FALSE);
	}

	return false;
}

void CButtonCtrl::PreDraw(CDC & dc, CRect position) {
}

// Draws the button without border when it shows an icon and as a field with border when it shows only text
void CButtonCtrl::DrawModern(CDC & dc, CRect position) {
	const UITheme::Palette& colors = UITheme::Colors();
	bool bPressed = m_bDragging && m_bHighlight;
	bool bTextButton = m_sText.GetLength() > 0;
	float fRadius = (float)min(HelpersGUI::ScaleToScreen(8), position.Height() / 3);
	COLORREF textColor = m_bGrayed ? colors.TextDisabled : m_bActive ? colors.TextSelected : colors.Text;
	if (m_backColor != CLR_INVALID) {
		auto Mix = [&](double dText) {
			auto Channel = [&](int nBack, int nText) { return (int)(nBack + (nText - nBack) * dText + 0.5); };
			return RGB(Channel(GetRValue(m_backColor), GetRValue(m_backTextColor)), Channel(GetGValue(m_backColor), GetGValue(m_backTextColor)), Channel(GetBValue(m_backColor), GetBValue(m_backTextColor)));
		};
		bool bFill = m_bPrimary && !bPressed && !m_bGrayed;
		if (bTextButton || m_bHighlight) UITheme::FillRoundRect(dc, position, fRadius, bFill ? colors.Accent : Mix(m_bGrayed ? 0.04 : bPressed ? 0.3 : m_bHighlight ? 0.2 : 0.1), Mix(m_bGrayed ? 0.15 : m_bHighlight ? 0.75 : 0.4));
		textColor = m_bGrayed ? Mix(0.45) : bFill ? colors.TextOnAccent : m_backTextColor;
	} else if (m_bPrimary) {
		UITheme::FillRoundRect(dc, position, fRadius, colors.Accent, bPressed ? colors.Pressed : m_bHighlight ? colors.Text : colors.Accent);
		textColor = colors.TextOnAccent;
	} else if (m_bSoft) {
		COLORREF fillColor = m_bGrayed ? colors.Hover : (bPressed || m_bHighlight) ? colors.Pressed : colors.Selected;
		UITheme::FillRoundRect(dc, position, fRadius, fillColor, fillColor);
		textColor = m_bGrayed ? colors.TextDisabled : colors.TextSelected;
	} else if (m_bRound) {
		COLORREF fillColor = (bPressed || m_bHighlight) ? colors.Pressed : UITheme::IsDark() ? colors.Field : colors.Hover;
		UITheme::FillRoundRect(dc, position, position.Height() * 0.5f, fillColor, fillColor);
		textColor = m_bHighlight ? colors.Text : colors.TextDim;
	} else if (m_bSegment) {
		textColor = m_bGrayed ? colors.TextDisabled : (m_bActive || m_bHighlight) ? colors.Text : colors.TextDim;
		if (m_bActive) {
			UITheme::FillRoundRect(dc, position, fRadius, UITheme::IsDark() ? colors.Pressed : colors.Panel, UITheme::IsDark() ? colors.Pressed : colors.Border);
		}
	} else if (m_bFlat) {
		if (m_bHighlight && !m_bGrayed) {
			UITheme::FillRoundRect(dc, position, fRadius, bPressed ? colors.Pressed : colors.Hover, bPressed ? colors.Pressed : colors.Hover);
		} else if (!m_bGrayed) {
			textColor = colors.TextDim;
		}
	} else {
		bool bHover = m_bHighlight && !m_bGrayed;
		COLORREF fillColor = (bPressed && !m_bGrayed) ? colors.Pressed : m_bActive ? colors.Selected : bHover ? colors.Hover : bTextButton ? colors.Field : colors.Panel;
		COLORREF borderColor = (bTextButton || m_bOutlined) ? (m_bActive ? colors.Selected : colors.Control) : fillColor;
		if (fillColor != colors.Panel || borderColor != fillColor) {
			UITheme::FillRoundRect(dc, position, fRadius, fillColor, borderColor);
		}
	}

	HelpersGUI::SelectDefaultGUIFont(dc);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(textColor);
	if (bTextButton && m_dSwapProgress < 1 && m_sText.Find(_T(':')) > 0) {
		DrawSwappedText(dc, position);
	} else if (bTextButton) {
		dc.DrawText(m_sText, m_sText.GetLength(), &position, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_WORD_ELLIPSIS | DT_NOPREFIX);
	} else if (m_paintHandler == NULL) {
		dc.DrawText(m_sLabel, m_sLabel.GetLength(), &position, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	} else {
		CRect iconRect(position);
		if (m_sLabel.GetLength() > 0 && m_bLabelBelow) {
			CRect labelRect(position.left, position.bottom - m_textSize.cy - HelpersGUI::ScaleToScreen(3), position.right, position.bottom - HelpersGUI::ScaleToScreen(3));
			dc.DrawText(m_sLabel, m_sLabel.GetLength(), &labelRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
			iconRect.top += HelpersGUI::ScaleToScreen(2);
			iconRect.bottom = labelRect.top + HelpersGUI::ScaleToScreen(2);
			iconRect.left += (position.Width() - iconRect.Height()) / 2;
			iconRect.right = iconRect.left + iconRect.Height();
		} else if (m_sLabel.GetLength() > 0) {
			iconRect.right = iconRect.left + iconRect.Height();
			int nGap = HelpersGUI::ScaleToScreen(3);
			CRect labelRect(iconRect.right - nGap, position.top, position.right - nGap, position.bottom);
			dc.DrawText(m_sLabel, m_sLabel.GetLength(), &labelRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
		}
		// user paint handlers without an icon draw with the current pen
		HPEN hPen = ::CreatePen(PS_SOLID, max(1, (int)HelpersGUI::ScreenScaling), textColor);
		HPEN hOldPen = dc.SelectPen(hPen);
		dc.SelectStockBrush(HOLLOW_BRUSH);
		if (m_bSegment && m_bActive) {
			dc.SetTextColor(colors.Accent);
		}
		m_paintHandler(m_pPaintContext, iconRect, dc);
		dc.SelectPen(hOldPen);
		::DeleteObject(hPen);
	}
}

void CButtonCtrl::Draw(CDC & dc, CRect position, bool bBlack) {
	DrawModern(dc, position);
	return;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CSliderDouble
/////////////////////////////////////////////////////////////////////////////////////////////

CSliderDouble::CSliderDouble(CPanel* pPanel, LPCTSTR sName, int nSliderLen, double* pdValue, bool* pbEnable,
	double dMin, double dMax, double dDefaultValue, bool bAllowPreviewAndReset, bool bLogarithmic, bool bInvert) : CUICtrl(pPanel) {
	m_sName = sName;
	m_nSliderLen = nSliderLen;
	m_pValue = pdValue;
	m_pEnable = pbEnable;
	m_dMin = bLogarithmic ? log10(dMin) : dMin;;
	m_dMax = bLogarithmic ? log10(dMax) : dMax;
	m_dDefaultValue = dDefaultValue;
	m_sliderRect = CRect(0, 0, 0, 0);
	m_checkRect = CRect(0, 0, 0, 0);
	m_checkRectFull = CRect(0, 0, 0, 0);
	m_bLogarithmic = bLogarithmic;
	m_nSign = bInvert ? -1 : +1;
	m_bDragging = false;
	m_bHighlightCheck = false;
	m_bHighlight = false;
	m_bHighlightNumber = false;
	m_bHighlightRow = false;
	m_bNumberClicked = false;
	m_bAllowPreviewAndReset = bAllowPreviewAndReset;
	m_bStacked = false;
	m_nInlineNameWidth = m_nInlineValueWidth = m_nInlineFreeWidth = 0;
	m_bPercent = false;
	m_pLinkedValue = NULL;
	m_dLinkFactor = 1.0;
	m_pAutoEnable = NULL;
	m_pOtherValue = NULL;
	m_nSliderStart = 0;

	CalculateTextSizes();
}

void CSliderDouble::CalculateTextSizes() {
	m_nNumberWidth = GetTextRect(m_pPanel->GetHWND(), _T("--X.XX")).cx;
	m_textSize = GetTextRect(m_pPanel->GetHWND(), m_sName);
	m_nSliderHeight = m_nNumberWidth/6;
	m_nCheckHeight = m_pEnable ? m_nNumberWidth/3 : 0;
	m_nNameWidth = m_pEnable ? m_textSize.cx + m_nCheckHeight + m_nCheckHeight/2 : m_textSize.cx;
	if (!m_sValueFormat.IsEmpty()) {
		TCHAR buff[16]; _stprintf_s(buff, 16, m_sValueFormat, m_dMin);
		m_nNumberWidth = max(m_nNumberWidth, GetTextRect(m_pPanel->GetHWND(), buff).cx + HelpersGUI::ScaleToScreen(12));
	}
}

void CSliderDouble::OnScreenScalingChanged(float fFactor) {
	m_nSliderLen = (int)(m_nSliderLen * fFactor + 0.5f);
	CalculateTextSizes();
}

void CSliderDouble::SetValueFormat(LPCTSTR sFormat) {
	m_sValueFormat = sFormat;
	CalculateTextSizes();
}

CSize CSliderDouble::GetMinSize() {
	if (m_bStacked) {
		return CSize(m_nNumberWidth * 2 + m_textSize.cx, m_textSize.cy + HelpersGUI::ScaleToScreen(28));
	}
	return CSize(m_nNumberWidth + m_nNameWidth + m_nSliderLen + m_nNumberWidth / 4, m_nSliderHeight + m_textSize.cy);
}

bool CSliderDouble::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	CPoint mousePos(nX, nY);

	m_bNumberClicked = false;
	bool bEatEvent = false;

	if (eMouseEvent == MouseEvent_BtnDown) {
		CRect ownRect(m_position);
		ownRect.right -= HelpersGUI::ScaleToScreen(m_nInlineFreeWidth);
		if (ownRect.PtInRect(mousePos) || m_sliderRect.PtInRect(mousePos)) m_pPanel->CaptureMouse(this);
	} else if (eMouseEvent == MouseEvent_BtnUp) {
		m_pPanel->ReleaseMouse(this);
		bEatEvent = true;
	}

	if (eMouseEvent == MouseEvent_BtnUp && m_bDragging) {
		m_bDragging = false;
		return true;
	} else if (eMouseEvent == MouseEvent_BtnDown && m_sliderRect.PtInRect(mousePos) && !(m_pEnable && !*m_pEnable)) {
		m_bDragging = true;
		OnMouseMove(nX, nY);
		return true;
	} else if (m_pEnable && eMouseEvent == MouseEvent_BtnUp && m_checkRectFull.PtInRect(mousePos)) {
		*m_pEnable = !(*m_pEnable);
		::InvalidateRect(m_pPanel->GetHWND(), NULL, FALSE); // trigger redraw of window
	} else if (eMouseEvent == MouseEvent_BtnDblClk) {
		CRect resetRect(m_sliderRect.left, m_position.top, m_sliderRect.right, m_position.bottom);
		if ((!m_pEnable || *m_pEnable) && resetRect.PtInRect(mousePos)) {
			SetToDefault();
		}
	} else if (m_bHighlightNumber) {
		OnMouseMove(nX, nY);
		m_bNumberClicked = eMouseEvent == MouseEvent_BtnDown && m_bHighlightNumber;
		if (m_bNumberClicked) m_dSavedValue = Value();
		SetValue(m_bNumberClicked ? m_dDefaultValue : m_dSavedValue);
		return true;
	}

	return bEatEvent;
}

bool CSliderDouble::OnMouseMove(int nX, int nY) {
	CPoint mousePos(nX, nY);

	if (m_pEnable && !m_bDragging) {
		if (m_checkRectFull.PtInRect(mousePos)) {
			if (!m_bHighlightCheck) {
				m_bHighlightCheck = true;
				::InvalidateRect(m_pPanel->GetHWND(), &m_checkRectFull, FALSE);
			}
		} else if (m_bHighlightCheck) {
			m_bHighlightCheck = false;
			::InvalidateRect(m_pPanel->GetHWND(), &m_checkRectFull, FALSE);
		}
	}

	if (m_pEnable && !*m_pEnable) { return false; }

	bool bOnRow = m_bPercent && m_position.PtInRect(mousePos);
	if (bOnRow != m_bHighlightRow && !m_bDragging) {
		m_bHighlightRow = bOnRow;
		CRect rowRect = GetRowRect();
		::InvalidateRect(m_pPanel->GetHWND(), &rowRect, FALSE);
	}

	if (m_bDragging) {
		SetValue(SliderPosToValue(nX - m_pos2Screen.x, m_nSliderStart, m_nSliderStart + m_nSliderLen));
		return true;
	} else {
		if (m_sliderRect.PtInRect(mousePos) && !m_bNumberClicked) {
			if (!m_bHighlight) {
				m_bHighlight = true;
				InvalidateSlider();
			}
		} else if (m_bHighlight) {
			m_bHighlight = false;
			InvalidateSlider();
		}
		CRect numberRect = GetNumberRect();
		if (numberRect.PtInRect(mousePos)) {
			if (!m_bHighlightNumber && IsChanged()) {
				m_bHighlightNumber = true;
				::InvalidateRect(m_pPanel->GetHWND(), &numberRect, FALSE);
			}
		} else if (m_bHighlightNumber && !m_bNumberClicked) {
			m_bHighlightNumber = false;
			::InvalidateRect(m_pPanel->GetHWND(), &numberRect, FALSE);
		}
	}

	return m_bNumberClicked;
}

void CSliderDouble::InvalidateSlider() {
	CRect invRect(&m_sliderRect);
	invRect.InflateRect(2, 2);
	::InvalidateRect(m_pPanel->GetHWND(), &invRect, FALSE);
}

void CSliderDouble::OnPaint(CDC & dc, const CPoint& offset)  {
	if (m_pEnable && !*m_pEnable) { m_bHighlight = false; m_bHighlightNumber = false; }
	CUICtrl::OnPaint(dc, offset);
}

CRect CSliderDouble::GetNumberRect() {
	if (m_nInlineNameWidth > 0) {
		int nRight = m_position.right - HelpersGUI::ScaleToScreen(m_nInlineFreeWidth);
		return CRect(nRight - HelpersGUI::ScaleToScreen(m_nInlineValueWidth), m_position.top, nRight, m_position.bottom);
	}
	if (m_bStacked) {
		return CRect(m_position.right - m_nNumberWidth, m_position.top, m_position.right, m_sliderRect.top);
	}
	return CRect(m_sliderRect.right + HelpersGUI::ScaleToScreen(2), m_position.top, m_position.right, m_position.bottom);
}

// The area highlighted if the mouse wheel changes this slider
CRect CSliderDouble::GetRowRect() {
	CRect rowRect(m_position);
	rowRect.InflateRect(HelpersGUI::ScaleToScreen(10), 0);
	if (m_nInlineFreeWidth > 0) rowRect.right = m_position.right + HelpersGUI::ScaleToScreen(2);
	return rowRect;
}

void CSliderDouble::SetToDefault() {
	m_dSavedValue = m_dDefaultValue;
	SetValue(m_dDefaultValue);
}

bool CSliderDouble::IsChanged() const {
	if (m_bPercent) {
		return GetPercent(m_nSign * (m_bLogarithmic ? log10(Value()) : Value())) != 0;
	}
	return fabs(Value() - m_dDefaultValue) > 5e-3;
}

int CSliderDouble::GetPercent(double dSliderValue) const {
	double dDefault = m_nSign * (m_bLogarithmic ? log10(m_dDefaultValue) : m_dDefaultValue);
	double dRange = (dSliderValue >= dDefault) ? m_dMax - dDefault : dDefault - m_dMin;
	return (dRange <= 0) ? 0 : (int)floor((dSliderValue - dDefault) / dRange * 100 + 0.5);
}

CString CSliderDouble::GetValueText() {
	TCHAR buff[16];
	if (m_bPercent) {
		int nPercent = GetPercent(m_nSign * (m_bLogarithmic ? log10(Value()) : Value()));
		_stprintf_s(buff, 16, (nPercent == 0 || m_dDefaultValue <= m_dMin) ? _T("%d") : _T("%+d"), nPercent);
		return CString(buff);
	}
	double dValue = m_bLogarithmic ? m_nSign * log10(*m_pValue) / log10(2.0) : *m_pValue;
	bool bSigned = (m_bStacked || m_nInlineNameWidth > 0) && (m_bLogarithmic || (m_dMin < 0 && m_dDefaultValue == 0));
	if (!m_sValueFormat.IsEmpty()) {
		_stprintf_s(buff, 16, m_sValueFormat, *m_pValue);
	} else if (!bSigned) {
		_stprintf_s(buff, 16, _T("%.2f"), *m_pValue);
	} else if (fabs(dValue) < 0.005) {
		_tcscpy_s(buff, 16, _T("0.00"));
	} else {
		_stprintf_s(buff, 16, _T("%+.2f"), dValue);
	}
	return CString(buff);
}

void CSliderDouble::DrawModern(CDC & dc, CRect position) {
	const UITheme::Palette& colors = UITheme::Colors();
	bool bEnabled = m_pEnable == NULL || *m_pEnable;
	if (m_bHighlightRow && bEnabled) {
		// the mouse wheel changes this slider
		CRect rowRect = GetRowRect();
		rowRect.OffsetRect(position.TopLeft() - m_position.TopLeft());
		UITheme::FillRoundRect(dc, rowRect, (float)HelpersGUI::ScaleToScreen(6), colors.Hover, colors.Hover);
	}
	// the value is highlighted if a click on it shows the image with the default value
	dc.SetTextColor(!bEnabled ? colors.TextDisabled : m_bHighlightNumber ? colors.Accent : (m_bPercent && IsChanged()) ? colors.Text : colors.TextDim);
	CString sValue = GetValueText();
	if (m_bStacked) {
		CRect line(position.left, position.top, position.right, position.top + m_textSize.cy);
		dc.DrawText(sValue, sValue.GetLength(), &line, DT_VCENTER | DT_SINGLELINE | DT_RIGHT | DT_NOPREFIX);
		line.right -= m_nNumberWidth;
		dc.SetTextColor(bEnabled ? colors.Text : colors.TextDisabled);
		dc.DrawText(m_sName, m_sName.GetLength(), &line, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		m_nSliderStart = position.left;
		m_nSliderLen = position.Width();
		DrawModernTrack(dc, position.bottom - HelpersGUI::ScaleToScreen(15), bEnabled);
		return;
	}
	position.right -= HelpersGUI::ScaleToScreen(m_nInlineFreeWidth);
	dc.DrawText(sValue, sValue.GetLength(), &position, DT_VCENTER | DT_SINGLELINE | DT_RIGHT | DT_NOPREFIX);

	if (m_nInlineNameWidth > 0) {
		int nRadius = HelpersGUI::ScaleToScreen(8);
		int nNameWidth = HelpersGUI::ScaleToScreen(m_nInlineNameWidth);
		CRect nameRect(position.left, position.top, position.left + nNameWidth, position.bottom);
		dc.SetTextColor(bEnabled ? colors.Text : colors.TextDisabled);
		dc.DrawText(m_sName, m_sName.GetLength(), &nameRect, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		m_nSliderStart = nameRect.right + nRadius;
		m_nSliderLen = position.right - HelpersGUI::ScaleToScreen(m_nInlineValueWidth) - nRadius - m_nSliderStart;
		DrawModernTrack(dc, position.CenterPoint().y, bEnabled);
		return;
	}
	if (m_pEnable != NULL) {
		m_checkRect = CRect(CPoint(position.left, position.top + ((position.Height() - m_nCheckHeight) >> 1)), CSize(m_nCheckHeight, m_nCheckHeight));
		m_checkRectFull = CRect(m_checkRect.left, m_checkRect.top, m_checkRect.right + m_nCheckHeight/2 + m_nNameWidth, m_checkRect.bottom);
		m_checkRectFull.OffsetRect(m_pos2Screen.x, m_pos2Screen.y);
		UITheme::DrawCheckBox(dc, m_checkRect, *m_pEnable, m_bHighlightCheck);
		position.left += m_nCheckHeight + m_nCheckHeight/2;
	}
	dc.SetTextColor(colors.Text);
	dc.DrawText(m_sName, (int)_tcslen(m_sName), &position, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	m_nSliderStart = position.right - m_nNumberWidth - m_nSliderLen;
	DrawModernTrack(dc, position.CenterPoint().y, bEnabled);
}

void CSliderDouble::DrawModernTrack(CDC & dc, int nYMid, bool bEnabled) {
	const UITheme::Palette& colors = UITheme::Colors();
	int nXPos = m_nSliderStart + m_nSliderLen;
	int nRadius = HelpersGUI::ScaleToScreen(8);
	int nThickness = max(2, HelpersGUI::ScaleToScreen(3));
	CRect track(m_nSliderStart, nYMid - nThickness / 2, nXPos, nYMid - nThickness / 2 + nThickness);
	UITheme::FillRoundRect(dc, track, nThickness * 0.5f, colors.Track, colors.Track);
	if (bEnabled) {
		int nSliderPos = min(nXPos, max(m_nSliderStart, ValueToSliderPos(Value(), m_nSliderStart, nXPos)));
		int nDefaultPos = min(nXPos, max(m_nSliderStart, ValueToSliderPos(m_dDefaultValue, m_nSliderStart, nXPos)));
		// the part between the default value and the current value is in the accent color
		CRect changed(min(nSliderPos, nDefaultPos), track.top, max(nSliderPos, nDefaultPos), track.bottom);
		if (changed.Width() > 1) {
			UITheme::FillRoundRect(dc, changed, 0, colors.Accent, colors.Accent);
		}
		float fRadius = nRadius + ((m_bHighlight || m_bDragging) ? 1.5f * HelpersGUI::ScreenScaling : 0.0f);
		float fCenterY = (track.top + track.bottom) * 0.5f;
		UITheme::FillCircle(dc, (float)nSliderPos, fCenterY, fRadius, colors.Accent);
		UITheme::FillCircle(dc, (float)nSliderPos, fCenterY, fRadius - 2.5f * HelpersGUI::ScreenScaling, colors.Panel);
	}
	m_sliderRect = CRect(m_nSliderStart - nRadius - HelpersGUI::ScaleToScreen(5), nYMid - HelpersGUI::ScaleToScreen(15), nXPos + nRadius + HelpersGUI::ScaleToScreen(5), nYMid + HelpersGUI::ScaleToScreen(15));
	m_sliderRect.OffsetRect(m_pos2Screen.x, m_pos2Screen.y);
}

void CSliderDouble::Draw(CDC & dc, CRect position, bool bBlack) {
	DrawModern(dc, position);
	return;
}

void CSliderDouble::SetValue(double dValue) {
	double dOldValue = Value();
	if (m_pAutoEnable != NULL) {
		if (!*m_pAutoEnable) {
			if (dValue == 0.0) return;
			*m_pOtherValue = 0.0;
		}
		*m_pAutoEnable = dValue != 0.0 || *m_pOtherValue != 0.0;
	}
	*m_pValue = dValue;
	if (m_pLinkedValue != NULL) {
		*m_pLinkedValue = dValue * m_dLinkFactor;
	}
	if (dOldValue != dValue) {
		::InvalidateRect(m_pPanel->GetHWND(), NULL, FALSE);
	}
}

int CSliderDouble::ValueToSliderPos(double dValue, int nSliderStart, int nSliderEnd) {
	double dVal = m_bLogarithmic ? m_nSign*log10(dValue) : m_nSign*dValue;
	int nSliderPos = nSliderStart + (int)((nSliderEnd - nSliderStart)*(dVal - m_dMin)/(m_dMax - m_dMin) + 0.5);
	return nSliderPos;
}

double CSliderDouble::SliderPosToValue(int nSliderPos, int nSliderStart, int nSliderEnd) {
	nSliderPos = max(nSliderStart, min(nSliderEnd, nSliderPos));
	double dValLog = m_dMin + (nSliderPos - nSliderStart)*(m_dMax - m_dMin)/(nSliderEnd - nSliderStart);
	if (m_bPercent) {
		// only full percents, else it is difficult to get the default value
		double dDefault = m_nSign * (m_bLogarithmic ? log10(m_dDefaultValue) : m_dDefaultValue);
		dValLog = dDefault + GetPercent(dValLog) * 0.01 * ((dValLog >= dDefault) ? m_dMax - dDefault : dDefault - m_dMin);
	}
	return m_bLogarithmic ? pow(10, m_nSign*dValLog) : m_nSign*dValLog;
}

double CSliderDouble::PercentToValue(int nPercent) const {
	double dDefault = m_nSign * (m_bLogarithmic ? log10(m_dDefaultValue) : m_dDefaultValue);
	double dValue = dDefault + nPercent * 0.01 * ((nPercent >= 0) ? m_dMax - dDefault : dDefault - m_dMin);
	return m_bLogarithmic ? pow(10, m_nSign*dValue) : m_nSign*dValue;
}

bool CSliderDouble::OnMouseWheel(CPoint mousePos, int nPercents) {
	if (!m_bPercent || !IsShown() || !m_position.PtInRect(mousePos)) {
		return false;
	}
	if (nPercents != 0 && !m_bDragging && !m_bNumberClicked && !(m_pEnable && !*m_pEnable)) {
		int nOld = GetPercent(m_nSign * (m_bLogarithmic ? log10(Value()) : Value()));
		int nNew = max(GetPercent(m_dMin), min(GetPercent(m_dMax), nOld + nPercents));
		if ((nOld > 0 && nNew < 0) || (nOld < 0 && nNew > 0)) nNew = 0; // do not jump over the default value
		if (nNew != nOld) {
			SetValue(PercentToValue(nNew));
		}
	}
	return true;
}
