#include "StdAfx.h"
#include "MessageDlg.h"
#include "ColorPickerDlg.h"
#include "resource.h"
#include "MainDlg.h"
#include "AnnotationPanelCtl.h"
#include "AnnotationRenderer.h"
#include "ModeBarCtl.h"
#include "UITheme.h"
#include "NavigationPanelCtl.h"
#include "ZoomNavigatorCtl.h"
#include "WndButtonPanelCtl.h"
#include "InfoButtonPanelCtl.h"
#include "PanelMgr.h"
#include "JPEGImage.h"
#include "Clipboard.h"
#include "KeyMap.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include <math.h>
#include <new>
#include <vector>
#include <algorithm>
#include <imm.h>

#pragma comment(lib, "imm32.lib")

using namespace Annotations;

#define ANNOTATION_LABEL_THIS _T("AnnotationPanelCtl_Label")
#define ANNOTATION_EDIT_THIS _T("AnnotationPanelCtl_This")

static const int HANDLE_SIZE = 8; // in screen pixels, not DPI scaled
static const int HIT_TOLERANCE = 5;
static const int MIN_DRAG_DISTANCE = 3;

// Factors relative to the base size, for the three selectable widths
static const double LINE_WIDTH_FACTORS[CAnnotationPanel::NUM_WIDTHS] = { 0.7, 1.1, 1.7, 3.0, 5.0 };
static const double TEXT_SIZE_FACTORS[] = { 2.5, 3.5, 5.0, 6.5, 8.0, 11.0, 14.0, 18.0, 24.0, 32.0 };
static const double MOSAIC_SIZE_FACTORS[CAnnotationPanel::NUM_WIDTHS] = { 2.0, 3.0, 5.0, 9.0, 15.0 };
// the thickest one covers a line of text like a box
static const int PASTE_OFFSET = 16; // on the screen
static const double HIGHLIGHTER_FACTORS[CAnnotationPanel::NUM_WIDTHS] = { 6.0, 10.0, 16.0, 26.0, 42.0 };
static const double CORNER_RADIUS_FACTOR = 3.0;
// diameter of the circle
static const double NUMBER_SIZE_FACTORS[CAnnotationPanel::NUM_WIDTHS] = { 5.5, 7.5, 10.0, 14.0, 20.0 };
static const UINT_PTR CARET_TIMER_ID = 0x5350;
static const double MIN_MOSAIC_SIZE = 8.0;
static const double MIN_TEXT_SIZE = 8.0;
static const int DELETE_BUTTON_RADIUS = 9;
static const int DELETE_BUTTON_DISTANCE = 13; // from the corner to its center, in both directions
static const DWORD MERGE_TIMEOUT = 1000; // moving with the arrow keys or turning the wheel is one step to undo until there is a pause of this many milliseconds
static const double MIN_NUMBER_SIZE = 14.0;

static EType ToolToType(CAnnotationPanel::ETool eTool) {
	switch (eTool) {
	case CAnnotationPanel::TOOL_Pen: return TYPE_Pen;
	case CAnnotationPanel::TOOL_Highlighter: return TYPE_Highlighter;
	case CAnnotationPanel::TOOL_Arrow: return TYPE_Arrow;
	case CAnnotationPanel::TOOL_Rectangle: return TYPE_Rectangle;
	case CAnnotationPanel::TOOL_Ellipse: return TYPE_Ellipse;
	case CAnnotationPanel::TOOL_Text: return TYPE_Text;
	case CAnnotationPanel::TOOL_Mosaic: return TYPE_Mosaic;
	case CAnnotationPanel::TOOL_Number: return TYPE_Number;
	default: return TYPE_Line;
	}
}

static bool HasLineStyle(EType eType) {
	Annotation annotation;
	annotation.type = eType;
	return annotation.HasLineStyle();
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Public
/////////////////////////////////////////////////////////////////////////////////////////////

CAnnotationPanelCtl::CAnnotationPanelCtl(CMainDlg* pMainDlg, CPanel* pImageProcPanel) : CPanelController(pMainDlg, true) {
	m_bVisible = false;
	m_bOldShowNavPanel = false;
	m_bReloadRequired = false;
	m_nSelected = -1;
	m_eTool = CAnnotationPanel::TOOL_Arrow;
	m_nColorIndex = 0;
	m_nWidthIndex = 2;
	m_bFill = false;
	m_bFillText = false;
	m_bHighlighterBox = false;
	m_bEditedChanged = false;
	m_nTextSizeIndex = 4;
	m_nLabelSizeIndex = 4;
	m_eLineStyle = LINE_Solid;
	m_eArrowKind = ARROW_OneHead;
	m_origLabelProc = NULL;
	m_bClickThrough = false;
	m_nBelowClickThrough = -1;
	m_bHoverDelete = m_bDeletedByClick = false;
	m_imageRect = CRect(0, 0, 0, 0);
	m_eMergeKind = MERGE_None;
	m_nMergeState = -1;
	m_nMergeTime = 0;
	m_nWheelDelta = 0;
	m_sFontName = _T("Segoe UI");
	m_eDragMode = DRAG_None;
	m_bDragMoved = false;
	m_nDraggedHandle = -1;
	m_dOriginX = m_dOriginY = 0;
	m_dScaleX = m_dScaleY = 1;
	m_pDIB = NULL;
	m_nDIBSize = 0;
	m_origEditProc = NULL;
	m_nEditedIndex = -1;
	m_nSelStart = m_nSelEnd = 0;
	m_nSelAnchor = -1;
	m_bCaretShown = false;
	m_caretRect = CRect(0, 0, 0, 0);

	m_pPanel = m_pAnnotationPanel = new CAnnotationPanel(pMainDlg->m_hWnd, this, pImageProcPanel);
	for (int i = 0; i < CAnnotationPanel::NUM_TOOLS; i++) {
		m_pAnnotationPanel->GetBtnTool(i)->SetButtonPressedHandler(&OnTool, this, i);
	}
	for (int i = 0; i < CAnnotationPanel::NUM_COLORS; i++) {
		m_pAnnotationPanel->GetBtnColor(i)->SetButtonPressedHandler(&OnColor, this, i);
	}
	for (int i = 0; i < CAnnotationPanel::NUM_WIDTHS; i++) {
		m_pAnnotationPanel->GetBtnWidth(i)->SetButtonPressedHandler(&OnWidth, this, i);
	}
	for (int i = 0; i < CAnnotationPanel::NUM_STYLES; i++) {
		m_pAnnotationPanel->GetBtnStyle(i)->SetButtonPressedHandler(&OnStyle, this, i);
	}
	for (int i = 0; i < CAnnotationPanel::NUM_KINDS; i++) {
		m_pAnnotationPanel->GetBtnKind(i)->SetButtonPressedHandler(&OnKind, this, i);
	}
	static const int COMMAND_BUTTONS[] = { CAnnotationPanel::ID_btnLabel, CAnnotationPanel::ID_btnFont, CAnnotationPanel::ID_btnTextSize, CAnnotationPanel::ID_btnOutline, CAnnotationPanel::ID_btnFill };
	for (int i = 0; i < sizeof(COMMAND_BUTTONS) / sizeof(COMMAND_BUTTONS[0]); i++) {
		m_pAnnotationPanel->GetControl<CButtonCtrl*>(COMMAND_BUTTONS[i])->SetButtonPressedHandler(&OnCommand, this, COMMAND_BUTTONS[i]);
	}
	UpdateButtons();
}

CAnnotationPanelCtl::~CAnnotationPanelCtl() {
	delete m_pAnnotationPanel;
	m_pAnnotationPanel = NULL;
	delete[] (char*)m_pDIB;
	m_pDIB = NULL;
}

void CAnnotationPanelCtl::SetVisible(bool bVisible) {
	if (bVisible != m_bVisible) {
		if (bVisible) {
			StartPanel();
		} else {
			TerminatePanel();
		}
	}
}

void CAnnotationPanelCtl::AfterNewImageLoaded() {
	// The annotations belong to one single image. Normally the image cannot change while annotating.
	if (m_bVisible) {
		m_bReloadRequired = false;
		TerminatePanel();
	}
}

bool CAnnotationPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnUp) {
		if (m_eDragMode != DRAG_None) {
			DoDragging(nX, nY);
			bool bClickThrough = m_eDragMode == DRAG_Move && m_bClickThrough && !m_bDragMoved;
			EndDragging();
			if (bClickThrough) {
				int nBelow = m_nSelected;
				if (ClickThrough(nX, nY)) m_nBelowClickThrough = nBelow;
			}
			return true;
		}
		if (m_nSelAnchor >= 0) {
			m_nSelAnchor = -1;
			return true;
		}
		return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
	}

	if (eMouseEvent == MouseEvent_BtnDblClk && m_nBelowClickThrough >= 0) {
		// a double click is for the annotation below, remove what the first click has added
		if (IsEditingText()) EndTextEdit(false); else m_model.TakeBack();
	}
	m_nBelowClickThrough = -1;

	// The first click after editing a text only accepts the text
	bool bWasEditing = IsEditingText();
	if (bWasEditing) {
		// the options can be changed while editing
		CPoint pt(nX, nY);
		for (int nID = CAnnotationPanel::ID_btnColor; nID <= CAnnotationPanel::ID_btnTextSize; nID++) {
			CUICtrl* pCtrl = m_pAnnotationPanel->GetControl(nID);
			if (nID != CAnnotationPanel::ID_gap2 && pCtrl->IsShown() && pCtrl->GetPosition().PtInRect(pt)) {
				return CPanelController::OnMouseLButton(MouseEvent_BtnDown, nX, nY);
			}
		}
		if (IsInEditedText(nX, nY)) {
			int nIndex = CAnnotationRenderer::GetTextIndex(m_shownText, ScreenToImage(nX, nY));
			if (eMouseEvent == MouseEvent_BtnDblClk) {
				// select the word
				const std::wstring& sText = m_shownText.text;
				int nStart = nIndex, nEnd = nIndex;
				while (nStart > 0 && !iswspace(sText[nStart - 1])) nStart--;
				while (nEnd < (int)sText.size() && !iswspace(sText[nEnd])) nEnd++;
				SelectText(nStart, nEnd);
			} else {
				::SetCapture(m_pMainDlg->GetHWND());
				m_nSelAnchor = nIndex;
				SelectText(nIndex, nIndex);
			}
			return true;
		}
	}
	EndTextEdit(true);

	bool bDblClick = eMouseEvent == MouseEvent_BtnDblClk;
	bool bAfterDelete = m_bDeletedByClick;
	m_bDeletedByClick = false;
	if (bDblClick && bAfterDelete) {
		return true; // a double click on the delete button must not draw anything
	}
	if (bDblClick) {
		// Two fast clicks on a button or two short lines are not a double click, treat as button down.
		::SetCapture(m_pMainDlg->GetHWND());
	}
	if (CPanelController::OnMouseLButton(MouseEvent_BtnDown, nX, nY)) {
		return true;
	}
	if (IsPointOnOtherPanel(nX, nY)) {
		return false;
	}

	int nDelete = HitTestDeleteButton(nX, nY);
	if (nDelete >= 0) {
		Delete(nDelete);
		m_bDeletedByClick = true;
		return true;
	}

	Point p = ScreenToImage(nX, nY);
	double dTolerance = ScreenToImageDistance(HelpersGUI::ScaleToScreen(HIT_TOLERANCE));
	if (CanMoveAnnotations()) {
		if (m_nSelected >= 0) {
			int nHandle = m_model.GetAnnotations()[m_nSelected]->HitTestHandle(p, dTolerance);
			if (nHandle >= 0) {
				m_nDraggedHandle = nHandle;
				StartDragging(DRAG_Handle, nX, nY);
				return true;
			}
		}
		int nHit = HitTestMovable(nX, nY);
		if (nHit >= 0) {
			Select(nHit);
			EType eHitType = m_model.GetAnnotations()[nHit]->type;
			if (bDblClick && eHitType == TYPE_Text) {
				StartTextEdit(*m_model.GetAnnotations()[nHit], nHit);
			} else if (bDblClick && eHitType == TYPE_Arrow) {
				StartLabelEdit();
			} else {
				// texts and numbers are often placed on other annotations
				m_bClickThrough = !bWasEditing && !bDblClick && (m_eTool == CAnnotationPanel::TOOL_Text || (m_eTool == CAnnotationPanel::TOOL_Number && eHitType != TYPE_Number));
				StartDragging(DRAG_Move, nX, nY);
			}
			return true;
		}
		if (m_eTool == CAnnotationPanel::TOOL_Select) {
			Select(-1);
			return bDblClick; // allows to pan the image when clicking besides the annotations
		}
	}

	if (m_eTool == CAnnotationPanel::TOOL_Text) {
		if (m_nSelected >= 0) Select(-1);
		if (!bWasEditing) ClickThrough(nX, nY);
		return true;
	}

	StartDragging(DRAG_Draw, nX, nY);
	return true;
}

// Uses the text or the number tool at the given point, returns true if something has been added
bool CAnnotationPanelCtl::ClickThrough(int nX, int nY) {
	Point p = ScreenToImage(nX, nY);
	Select(-1);
	if (m_eTool == CAnnotationPanel::TOOL_Number) {
		Annotation annotation = CreateAnnotation(TYPE_Number, p);
		bool bAdd = IsOnImage(annotation);
		if (bAdd) m_model.Add(annotation);
		UpdateButtons();
		return bAdd;
	}
	int nHit = m_model.HitTest(p, 0);
	if (nHit >= 0 && m_model.GetAnnotations()[nHit]->type == TYPE_Text) {
		StartTextEdit(*m_model.GetAnnotations()[nHit], nHit);
	} else if (CurrentImage() != NULL && p.x >= 0 && p.y >= 0 && p.x < CurrentImage()->OrigWidth() && p.y < CurrentImage()->OrigHeight()) {
		StartTextEdit(CreateAnnotation(TYPE_Text, p), -1);
		return true;
	}
	return false;
}

bool CAnnotationPanelCtl::OnMouseMove(int nX, int nY) {
	if (m_eDragMode != DRAG_None) {
		if ((::GetKeyState(VK_LBUTTON) & 0x8000) == 0) {
			EndDragging(); // mouse button was released while another window had the mouse capture
		} else {
			DoDragging(nX, nY);
		}
		SetMouseCursor(nX, nY);
		return true;
	}
	if (m_nSelAnchor >= 0) {
		if (IsEditingText() && (::GetKeyState(VK_LBUTTON) & 0x8000) != 0) {
			SelectText(m_nSelAnchor, CAnnotationRenderer::GetTextIndex(m_shownText, ScreenToImage(nX, nY)));
		} else {
			m_nSelAnchor = -1;
		}
		return true;
	}
	bool bHandled = CPanelController::OnMouseMove(nX, nY);
	UpdateHover(nX, nY);
	if (!m_pMainDlg->IsPanMouseCursorSet()) {
		SetMouseCursor(nX, nY);
	}
	return bHandled;
}

bool CAnnotationPanelCtl::MouseCursorCaptured() {
	return true; // mouse cursor is set in OnMouseMove
}

bool CAnnotationPanelCtl::OnMouseWheel(int nDelta) {
	if (!m_bVisible || m_nSelected < 0 || m_eDragMode != DRAG_None || GetCurrent()->IsHighlighterBox()) {
		m_nWheelDelta = 0;
		return false;
	}
	if ((nDelta > 0) != (m_nWheelDelta > 0)) {
		m_nWheelDelta = 0; // other direction
	}
	m_nWheelDelta += nDelta;
	if (abs(m_nWheelDelta) < WHEEL_DELTA) {
		return true;
	}
	m_nWheelDelta %= WHEEL_DELTA;
	// the next size, starting from the size of the annotation
	const Annotation* pCurrent = GetCurrent();
	bool bText = pCurrent->type == TYPE_Text;
	int nNewIndex = -1;
	for (int i = 0; i < (bText ? _countof(TEXT_SIZE_FACTORS) : CAnnotationPanel::NUM_WIDTHS); i++) {
		double dSize = GetSize(pCurrent->type, i);
		if (nDelta > 0 && nNewIndex < 0 && dSize > pCurrent->width * 1.01) nNewIndex = i;
		if (nDelta < 0 && dSize < pCurrent->width * 0.99) nNewIndex = i;
	}
	if (nNewIndex >= 0) {
		(bText ? m_nTextSizeIndex : m_nWidthIndex) = nNewIndex;
		ChangeSelected(CHANGE_Width, MERGE_Wheel);
	}
	return true;
}

bool CAnnotationPanelCtl::OnKeyDown(unsigned int nVirtualKey, bool bShift, bool bAlt, bool bCtrl) {
	if (nVirtualKey == VK_ESCAPE) {
		if (m_eDragMode != DRAG_None) {
			CancelDragging();
		} else if (m_nSelected >= 0) {
			Select(-1);
		} else {
			Close();
		}
		return true;
	}
	if (nVirtualKey == VK_SHIFT) {
		if (m_eDragMode != DRAG_None) {
			DoDragging(m_pMainDlg->GetMousePos().x, m_pMainDlg->GetMousePos().y);
		}
		return true;
	}
	if (nVirtualKey == VK_CONTROL) {
		// allows to draw on top of other annotations
		SetMouseCursor(m_pMainDlg->GetMousePos().x, m_pMainDlg->GetMousePos().y);
		return true;
	}
	if (m_eDragMode != DRAG_None) {
		return true;
	}

	if (!bCtrl && !bAlt && nVirtualKey >= VK_LEFT && nVirtualKey <= VK_DOWN && m_nSelected >= 0) {
		double dStep = bShift ? 10 : 1;
		MoveSelected((nVirtualKey == VK_LEFT) ? -dStep : (nVirtualKey == VK_RIGHT) ? dStep : 0, (nVirtualKey == VK_UP) ? -dStep : (nVirtualKey == VK_DOWN) ? dStep : 0);
		return true;
	}

	if (bCtrl && !bAlt) {
		switch (nVirtualKey) {
		case 'Z':
			m_pMainDlg->GetModeBarCtl()->Undo(bShift);
			return true;
		case 'Y':
			m_pMainDlg->GetModeBarCtl()->Undo(true);
			return true;
		case 'C':
			Copy();
			return true;
		case 'V':
			Paste();
			return true;
		}
	} else if (!bAlt && !bShift) {
		static const TCHAR TOOL_KEYS[] = _T("VPHLARETMN"); // same order as in CAnnotationPanel::ETool
		for (int i = 0; i < CAnnotationPanel::NUM_TOOLS; i++) {
			if (nVirtualKey == (unsigned int)TOOL_KEYS[i]) {
				SetTool((CAnnotationPanel::ETool)i);
				return true;
			}
		}
		if (nVirtualKey == VK_DELETE || nVirtualKey == VK_BACK) {
			DeleteSelected();
			return true;
		}
		if (nVirtualKey == VK_RETURN) {
			Apply();
			return true;
		}
	}

	int nCommand = m_pMainDlg->GetKeyMap()->GetCommandIdForKey(nVirtualKey, bAlt, bCtrl, bShift);
	if (IsViewCommand(nCommand)) {
		m_pMainDlg->ExecuteCommand(nCommand);
	} else if (nCommand == IDM_OVERWRITE) {
		m_pMainDlg->GetModeBarCtl()->Overwrite();
	} else if (nCommand == IDM_SAVE) {
		Save();
	} else if (nCommand == IDM_ANNOTATE) {
		m_pMainDlg->GetModeBarCtl()->SwitchToView();
	} else if ((nCommand == IDM_CROP_MODE || nCommand == IDM_ADJUST_PANEL)) {
		m_pMainDlg->GetModeBarCtl()->SwitchTo((nCommand == IDM_CROP_MODE) ? CModeBarCtl::Mode_Crop : CModeBarCtl::Mode_Adjust);
	}
	return true; // all other keys are ignored in annotation mode
}

bool CAnnotationPanelCtl::QueryLeave() {
	if (!m_bVisible) {
		return true;
	}
	CancelDragging();
	EndTextEdit(true);
	if (!m_model.HasUnsavedAnnotations()) {
		return true;
	}
	m_pMainDlg->MouseOn();
	int nResult = CMessageDlg::ShowButtons(m_pMainDlg->GetHWND(), CNLS::GetString(_T("Do you want to save the annotated image?")), _T(""), CNLS::GetString(_T("Annotations")), MB_ICONQUESTION,
		{ { IDYES, CNLS::GetString(_T("Save")) }, { IDNO, CNLS::GetString(_T("Discard")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDYES, IDCANCEL);
	if (nResult == IDYES) {
		return Save();
	}
	return nResult == IDNO;
}

void* CAnnotationPanelCtl::GetDIBWithAnnotations(void* pDIB, CSize fullSize, CSize clippedSize, CPoint offsetsInImage, CPoint dibStart) {
	if (!m_bVisible || pDIB == NULL || CurrentImage() == NULL) {
		return pDIB;
	}
	m_dScaleX = (double)fullSize.cx / CurrentImage()->OrigWidth();
	m_dScaleY = (double)fullSize.cy / CurrentImage()->OrigHeight();
	m_dOriginX = dibStart.x - offsetsInImage.x;
	m_dOriginY = dibStart.y - offsetsInImage.y;
	CRect dibRect(dibStart, clippedSize);
	m_imageRect.IntersectRect(dibRect, m_pMainDlg->ClientRect());
	if (IsEditingText()) {
		UpdateCaretRect();
	}
	if (m_labelEdit.m_hWnd != NULL) {
		// the size of the window may have been changed
		CRect rect = GetLabelEditRect(), oldRect;
		m_labelEdit.GetWindowRect(&oldRect);
		::MapWindowPoints(NULL, m_pMainDlg->GetHWND(), (POINT*)&oldRect, 2);
		if (rect != oldRect) m_labelEdit.MoveWindow(&rect);
	}
	if (m_model.IsEmpty() && m_eDragMode == DRAG_None && !IsEditingText()) {
		return pDIB;
	}

	size_t nSize = (size_t)clippedSize.cx * clippedSize.cy * 4;
	if (nSize > m_nDIBSize) {
		delete[] (char*)m_pDIB;
		m_pDIB = new(std::nothrow) char[nSize];
		m_nDIBSize = (m_pDIB == NULL) ? 0 : nSize;
	}
	if (m_pDIB == NULL) {
		return pDIB;
	}
	memcpy(m_pDIB, pDIB, nSize);

	CAnnotationRenderer::CTarget target(m_pDIB, clippedSize, 4);
	target.OriginX = -offsetsInImage.x;
	target.OriginY = -offsetsInImage.y;
	target.ScaleX = m_dScaleX;
	target.ScaleY = m_dScaleY;

	// The changed annotation replaces the original one at the same position in the drawing order
	const AnnotationList& annotations = m_model.GetAnnotations();
	bool bReplace = m_eDragMode == DRAG_Move || m_eDragMode == DRAG_Handle;
	for (int i = 0; i < (int)annotations.size(); i++) {
		if (bReplace && i == m_nSelected) {
			CAnnotationRenderer::Render(target, m_dragged);
		} else if (IsEditingText() && i == m_nEditedIndex) {
			CAnnotationRenderer::Render(target, m_shownText);
		} else {
			CAnnotationRenderer::Render(target, *annotations[i]);
		}
	}
	if (m_eDragMode == DRAG_Draw) {
		CAnnotationRenderer::Render(target, m_dragged);
		if (m_dragged.type == TYPE_Mosaic) {
			// the border of a mosaic is hard to see, only shown while drawing
			CAnnotationRenderer::RenderSelection(target, m_dragged, 0);
		}
	}
	if (IsEditingText()) {
		if (m_nEditedIndex < 0) {
			CAnnotationRenderer::Render(target, m_shownText);
		}
		if (!m_sComposition.empty()) {
			CAnnotationRenderer::RenderTextRange(target, m_shownText, m_nSelStart, m_nSelStart + (int)m_sComposition.size(), true);
		} else {
			CAnnotationRenderer::RenderTextRange(target, m_shownText, m_nSelStart, m_nSelEnd, false);
		}
		CAnnotationRenderer::RenderSelection(target, m_shownText, 0);
	} else if (m_nSelected >= 0) {
		CAnnotationRenderer::RenderSelection(target, bReplace ? m_dragged : *annotations[m_nSelected], HelpersGUI::ScaleToScreen(HANDLE_SIZE));
	}
	CPoint center;
	if (GetDeleteButton(center) >= 0) {
		CAnnotationRenderer::RenderDeleteButton(target, center - dibStart, HelpersGUI::ScaleToScreen(DELETE_BUTTON_RADIUS), m_bHoverDelete);
	}
	return m_pDIB;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Start and end of annotation mode
/////////////////////////////////////////////////////////////////////////////////////////////

void CAnnotationPanelCtl::StartPanel() {
	if (CurrentImage() == NULL || m_pMainDlg->GetPanelMgr()->IsModalPanelShown()) {
		return;
	}
	m_model.Reset();
	m_nSelected = -1;
	m_eDragMode = DRAG_None;
	m_bReloadRequired = false;
	m_bOldShowNavPanel = m_pMainDlg->PrepareForModalPanel();
	m_bVisible = true; // must be after PrepareForModalPanel(), this may load another image
	UpdateButtons();
	m_pMainDlg->AfterDockedPanelToggled();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::TerminatePanel() {
	EndTextEdit(false);
	m_eDragMode = DRAG_None;
	m_bVisible = false;
	m_model.Reset();
	m_nSelected = -1;
	delete[] (char*)m_pDIB;
	m_pDIB = NULL;
	m_nDIBSize = 0;
	m_pMainDlg->GetNavPanelCtl()->SetActive(m_bOldShowNavPanel);
	::SetCursor(::LoadCursor(NULL, IDC_ARROW));
	m_pMainDlg->AfterDockedPanelToggled();
	m_pMainDlg->GetModeBarCtl()->UpdateMainWindow();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::Close() {
	if (QueryLeave()) {
		bool bReload = m_bReloadRequired;
		TerminatePanel();
		if (bReload) {
			m_pMainDlg->SetKeepWindowSize(true);
			m_pMainDlg->ReloadImage(false);
			m_pMainDlg->SetKeepWindowSize(false);
		}
	}
}

void CAnnotationPanelCtl::Apply() {
	EndTextEdit(true);
	if (CurrentImage() != NULL && !m_model.IsEmpty()) {
		HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
		m_pMainDlg->BeginPixelEdit();
		m_pMainDlg->EndPixelEdit(CurrentImage()->ApplyAnnotations(m_model.GetAnnotations()));
		::SetCursor(hOldCursor);
	}
	TerminatePanel();
}

bool CAnnotationPanelCtl::Save() {
	EndTextEdit(true);
	if (CurrentImage() == NULL) {
		return false;
	}
	CString sSavedFile;
	if (!m_pMainDlg->SaveImage(&(m_model.GetAnnotations()), &sSavedFile)) {
		return false;
	}
	m_model.SetSaved();
	if (!CurrentImage()->IsClipboardImage() && sSavedFile.CompareNoCase(m_pMainDlg->CurrentFileName(false)) == 0) {
		m_bReloadRequired = true; // displayed image was overwritten
	}
	return true;
}

void CAnnotationPanelCtl::Copy() {
	EndTextEdit(true);
	if (CurrentImage() != NULL) {
		HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
		// Do not pass the file name, else pasting into other applications may use the original file without annotations
		DWORD nSequenceNumber = ::GetClipboardSequenceNumber();
		CClipboard::CopyFullImageToClipboard(m_pMainDlg->GetHWND(), CurrentImage(), *m_pMainDlg->GetImageProcessingParams(),
			m_pMainDlg->CreateDefaultProcessingFlags(), NULL, &(m_model.GetAnnotations()));
		::SetCursor(hOldCursor);
		bool bCopied = m_pMainDlg->ShowCopyToast(nSequenceNumber, false);
		if (m_nSelected >= 0) {
			m_pCopied = m_model.GetAnnotations()[m_nSelected];
			if (bCopied) m_pMainDlg->ShowToast(CNLS::GetString(_T("The image was copied. Ctrl+V duplicates the selected annotation.")));
		}
		InvalidateMainDlg();
	}
}

void CAnnotationPanelCtl::Paste() {
	EndTextEdit(true);
	if (m_pCopied == NULL || CurrentImage() == NULL) {
		return;
	}
	Annotation annotation = *m_pCopied;
	double dOffset = ScreenToImageDistance(HelpersGUI::ScaleToScreen(PASTE_OFFSET));
	annotation.Move(dOffset, dOffset);
	Rect bounds = annotation.GetBounds();
	double dCenterX = (bounds.left + bounds.right) / 2, dCenterY = (bounds.top + bounds.bottom) / 2;
	if (dCenterX >= CurrentImage()->OrigWidth() || dCenterY >= CurrentImage()->OrigHeight()) {
		// at the border or copied from a larger image
		annotation.Move(CurrentImage()->OrigWidth() / 2 - dCenterX, CurrentImage()->OrigHeight() / 2 - dCenterY);
	}
	if (annotation.type == TYPE_Number) annotation.text = std::to_wstring(m_model.GetNextNumber());
	int nIndex = m_model.Add(annotation);
	m_pCopied = m_model.GetAnnotations()[nIndex]; // the next one is placed beside this one
	Select(nIndex);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Coordinates and sizes
/////////////////////////////////////////////////////////////////////////////////////////////

Point CAnnotationPanelCtl::ScreenToImage(int nX, int nY) const {
	// +0.5: use the center of the screen pixel
	return Point((nX + 0.5 - m_dOriginX) / m_dScaleX, (nY + 0.5 - m_dOriginY) / m_dScaleY);
}

bool CAnnotationPanelCtl::IsOnImage(const Annotation& annotation) {
	Rect bounds = annotation.GetBounds();
	return CurrentImage() != NULL && bounds.right > 0 && bounds.bottom > 0 &&
		bounds.left < CurrentImage()->OrigWidth() && bounds.top < CurrentImage()->OrigHeight();
}

double CAnnotationPanelCtl::GetBaseSize() {
	if (CurrentImage() == NULL) {
		return 2.0;
	}
	return max(2.0, sqrt((double)CurrentImage()->OrigWidth() * CurrentImage()->OrigHeight()) / 300);
}

double CAnnotationPanelCtl::GetTextSize(int nIndex) {
	// only sizes that are easy to read, e.g. 72 or 260
	double dSize = max(MIN_TEXT_SIZE + 2 * nIndex, GetBaseSize() * TEXT_SIZE_FACTORS[nIndex]);
	double dStep = (dSize < 40) ? 1 : (dSize < 100) ? 2 : (dSize < 400) ? 10 : 50;
	return floor(dSize / dStep + 0.5) * dStep;
}

double CAnnotationPanelCtl::GetSize(EType eType, int nIndex) {
	switch (eType) {
	case TYPE_Text:
		return GetTextSize(nIndex);
	case TYPE_Mosaic:
		return max(MIN_MOSAIC_SIZE, GetBaseSize() * MOSAIC_SIZE_FACTORS[nIndex]);
	case TYPE_Number:
		return max(MIN_NUMBER_SIZE + 4 * nIndex, GetBaseSize() * NUMBER_SIZE_FACTORS[nIndex]);
	case TYPE_Highlighter:
		return GetBaseSize() * HIGHLIGHTER_FACTORS[nIndex];
	default:
		return GetBaseSize() * LINE_WIDTH_FACTORS[nIndex];
	}
}

double CAnnotationPanelCtl::GetSizeForType(EType eType) {
	return GetSize(eType, (eType == TYPE_Text) ? m_nTextSizeIndex : m_nWidthIndex);
}

Annotation CAnnotationPanelCtl::CreateAnnotation(EType eType, const Point& p) {
	Annotation annotation;
	annotation.type = eType;
	annotation.color = m_pAnnotationPanel->GetColor(m_nColorIndex);
	annotation.width = GetSizeForType(eType);
	if (eType == TYPE_Rectangle) annotation.cornerRadius = GetBaseSize() * CORNER_RADIUS_FACTOR;
	annotation.filled = (eType == TYPE_Text) ? m_bFillText : (eType == TYPE_Highlighter) ? m_bHighlighterBox : m_bFill && (eType == TYPE_Rectangle || eType == TYPE_Ellipse);
	if (eType == TYPE_Text) annotation.fontName = (LPCTSTR)m_sFontName;
	if (eType == TYPE_Number) annotation.text = std::to_wstring(m_model.GetNextNumber());
	if (annotation.HasLineStyle()) annotation.lineStyle = m_eLineStyle;
	if (eType == TYPE_Arrow) {
		annotation.arrowKind = m_eArrowKind;
		annotation.labelSize = GetTextSize(m_nLabelSizeIndex);
		annotation.fontName = (LPCTSTR)m_sFontName;
		annotation.text = m_sLabel;
		CAnnotationRenderer::MeasureText(annotation);
	}
	annotation.points.push_back(p);
	if (annotation.IsTwoPointShape()) {
		annotation.points.push_back(p);
	}
	return annotation;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Mouse handling
/////////////////////////////////////////////////////////////////////////////////////////////

bool CAnnotationPanelCtl::IsPointOnOtherPanel(int nX, int nY) {
	CPoint p(nX, nY);
	return m_pMainDlg->GetModeBarCtl()->IsPointInPanel(p) ||
		m_pMainDlg->GetZoomNavigatorCtl()->IsPointInZoomNavigatorThumbnail(p) ||
		m_pMainDlg->GetWndButtonPanelCtl()->IsPointInWndButtonPanel(p) ||
		m_pMainDlg->GetInfoButtonPanelCtl()->IsPointInInfoButtonPanel(p);
}

void CAnnotationPanelCtl::StartDragging(EDragMode eMode, int nX, int nY) {
	m_eDragMode = eMode;
	m_dragStart = ScreenToImage(nX, nY);
	m_dragStartScreen = CPoint(nX, nY);
	m_bDragMoved = false;
	if (eMode == DRAG_Draw) {
		m_nSelected = -1;
		m_dragged = CreateAnnotation(ToolToType(m_eTool), m_dragStart);
	} else {
		m_dragged = m_dragOriginal = *m_model.GetAnnotations()[m_nSelected];
	}
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::DoDragging(int nX, int nY) {
	if (!m_bDragMoved && abs(nX - m_dragStartScreen.x) < MIN_DRAG_DISTANCE && abs(nY - m_dragStartScreen.y) < MIN_DRAG_DISTANCE) {
		return; // avoid moving an annotation by accident when selecting it
	}
	m_bDragMoved = true;
	Point p = ScreenToImage(nX, nY);
	bool bConstrain = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
	switch (m_eDragMode) {
	case DRAG_Draw:
		if (m_dragged.IsTwoPointShape()) {
			m_dragged.points[1] = bConstrain ? ConstrainPoint(m_dragged.type, m_dragged.points[0], p) : p;
		} else if (m_dragged.type == TYPE_Number) {
			m_dragged.points[0] = p; // follows the mouse until the button is released
		} else if (bConstrain && m_dragged.type == TYPE_Highlighter) {
			// a straight line instead of a freehand line
			m_dragged.points.resize(1);
			m_dragged.points.push_back(ConstrainPoint(TYPE_Line, m_dragged.points[0], p));
		} else {
			const Point& last = m_dragged.points.back();
			double dMinDistance = ScreenToImageDistance(1.0);
			if (fabs(last.x - p.x) >= dMinDistance || fabs(last.y - p.y) >= dMinDistance) {
				m_dragged.points.push_back(p);
			}
		}
		break;
	case DRAG_Move:
		m_dragged = m_dragOriginal;
		m_dragged.Move(p.x - m_dragStart.x, p.y - m_dragStart.y);
		break;
	case DRAG_Handle:
		m_dragged = m_dragOriginal;
		m_dragged.MoveHandle(m_nDraggedHandle, p, bConstrain);
		if (m_dragged.type == TYPE_Text) {
			// the real size may differ a little, keep the opposite corner in place
			int nFixed = (m_nDraggedHandle + 2) % 4;
			CAnnotationRenderer::MeasureText(m_dragged);
			Point before = m_dragOriginal.GetHandles()[nFixed], after = m_dragged.GetHandles()[nFixed];
			m_dragged.Move(before.x - after.x, before.y - after.y);
		}
		break;
	default:
		return;
	}
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::EndDragging() {
	EDragMode eMode = m_eDragMode;
	m_eDragMode = DRAG_None;
	bool bOk = m_dragged.IsValid(ScreenToImageDistance(MIN_DRAG_DISTANCE)) && IsOnImage(m_dragged);
	if (eMode == DRAG_Draw) {
		if (bOk) {
			int nIndex = m_model.Add(m_dragged);
			if (m_dragged.type == TYPE_Arrow) {
				// a label can be typed at once
				m_sLabel.clear();
				Select(nIndex);
				StartLabelEdit();
				return;
			}
		}
	} else if (bOk && m_bDragMoved) {
		m_model.Replace(m_nSelected, m_dragged);
	}
	UpdateButtons();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::MoveSelected(double dX, double dY) {
	Annotation annotation = *m_model.GetAnnotations()[m_nSelected];
	annotation.Move(dX / m_dScaleX, dY / m_dScaleY);
	if (IsOnImage(annotation)) {
		ReplaceSelected(annotation, MERGE_Keys);
		UpdateButtons();
		InvalidateMainDlg();
	}
}

void CAnnotationPanelCtl::CancelDragging() {
	if (m_eDragMode != DRAG_None) {
		m_eDragMode = DRAG_None;
		InvalidateMainDlg();
	}
}

// Annotations can be moved with all tools except those for freehand lines - these lines often touch each other. Ctrl allows to draw on top.
bool CAnnotationPanelCtl::CanMoveAnnotations() {
	return m_eTool == CAnnotationPanel::TOOL_Select ||
		(m_eTool != CAnnotationPanel::TOOL_Pen && (m_eTool != CAnnotationPanel::TOOL_Highlighter || m_bHighlighterBox) && (::GetKeyState(VK_CONTROL) & 0x8000) == 0);
}

int CAnnotationPanelCtl::HitTestMovable(int nX, int nY) {
	return !CanMoveAnnotations() ? -1 :
		m_model.HitTest(ScreenToImage(nX, nY), ScreenToImageDistance(HelpersGUI::ScaleToScreen(HIT_TOLERANCE)), m_eTool != CAnnotationPanel::TOOL_Select);
}

int CAnnotationPanelCtl::GetDeleteButton(CPoint& center) {
	if (m_eDragMode != DRAG_None || IsEditingText() || m_nSelected < 0 || m_imageRect.IsRectEmpty()) {
		return -1;
	}
	Point corner = m_model.GetAnnotations()[m_nSelected]->GetTopRightPoint();
	int nDistance = HelpersGUI::ScaleToScreen(DELETE_BUTTON_DISTANCE), nRadius = HelpersGUI::ScaleToScreen(DELETE_BUTTON_RADIUS) + 1;
	double dX = m_dOriginX + corner.x * m_dScaleX + nDistance, dY = m_dOriginY + corner.y * m_dScaleY - nDistance;
	// always on the visible part of the image
	center.x = (int)max((double)m_imageRect.left + nRadius, min((double)m_imageRect.right - nRadius, dX));
	center.y = (int)min((double)m_imageRect.bottom - nRadius, max((double)m_imageRect.top + nRadius, dY));
	return m_nSelected;
}

static bool IsNear(const CPoint& center, int nX, int nY, int nDistance) {
	return (nX - center.x) * (nX - center.x) + (nY - center.y) * (nY - center.y) <= nDistance * nDistance;
}

int CAnnotationPanelCtl::HitTestDeleteButton(int nX, int nY) {
	CPoint center;
	int nIndex = GetDeleteButton(center);
	return (nIndex >= 0 && IsNear(center, nX, nY, HelpersGUI::ScaleToScreen(DELETE_BUTTON_RADIUS + 1))) ? nIndex : -1;
}

void CAnnotationPanelCtl::UpdateHover(int nX, int nY) {
	bool bHoverDelete = !m_pAnnotationPanel->PanelRect().PtInRect(CPoint(nX, nY)) && !IsPointOnOtherPanel(nX, nY) && HitTestDeleteButton(nX, nY) >= 0;
	if (bHoverDelete != m_bHoverDelete) {
		m_bHoverDelete = bHoverDelete;
		InvalidateMainDlg();
	}
}

void CAnnotationPanelCtl::SetMouseCursor(int nX, int nY) {
	LPCTSTR sCursor = (m_eTool == CAnnotationPanel::TOOL_Select) ? IDC_ARROW : (m_eTool == CAnnotationPanel::TOOL_Text) ? IDC_IBEAM : IDC_CROSS;
	Point p = ScreenToImage(nX, nY);
	double dTolerance = ScreenToImageDistance(HelpersGUI::ScaleToScreen(HIT_TOLERANCE));
	int nHandle = (m_eDragMode == DRAG_Handle) ? m_nDraggedHandle :
		(m_eDragMode == DRAG_None && m_nSelected >= 0 && CanMoveAnnotations()) ? m_model.GetAnnotations()[m_nSelected]->HitTestHandle(p, dTolerance) : -1;
	if (m_eDragMode == DRAG_None && (m_pAnnotationPanel->PanelRect().PtInRect(CPoint(nX, nY)) || IsPointOnOtherPanel(nX, nY))) {
		sCursor = IDC_ARROW;
	} else if (IsInEditedText(nX, nY)) {
		sCursor = IDC_IBEAM;
	} else if (m_eDragMode == DRAG_Move) {
		sCursor = IDC_SIZEALL;
	} else if (m_eDragMode == DRAG_Draw) {
		sCursor = IDC_CROSS;
	} else if (HitTestDeleteButton(nX, nY) >= 0) {
		sCursor = IDC_HAND;
	} else if (nHandle >= 0) {
		const Annotation& annotation = (m_eDragMode == DRAG_Handle) ? m_dragged : *m_model.GetAnnotations()[m_nSelected];
		if (annotation.type == TYPE_Line || annotation.type == TYPE_Arrow) {
			sCursor = IDC_CROSS;
		} else {
			Rect bounds = annotation.GetBounds();
			sCursor = ((p.x > (bounds.left + bounds.right) / 2) == (p.y > (bounds.top + bounds.bottom) / 2)) ? IDC_SIZENWSE : IDC_SIZENESW;
		}
	} else {
		int nHit = HitTestMovable(nX, nY);
		if (nHit >= 0) {
			// with the text tool, clicking into a text changes it. It can be dragged, too.
			const Annotation& annotation = *m_model.GetAnnotations()[nHit];
			bool bChangeText = m_eTool == CAnnotationPanel::TOOL_Text && annotation.type == TYPE_Text && annotation.GetBounds().Contains(p, -dTolerance);
			sCursor = bChangeText ? IDC_IBEAM : IDC_SIZEALL;
		}
	}
	::SetCursor(::LoadCursor(NULL, sCursor));
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Label of an arrow
/////////////////////////////////////////////////////////////////////////////////////////////

// same font as in the panel
LOGFONT CAnnotationPanelCtl::GetLabelFont() {
	CClientDC dc(m_pMainDlg->GetHWND());
	CFontHandle oldFont = dc.GetCurrentFont();
	HelpersGUI::SelectDefaultGUIFont(dc);
	LOGFONT logFont;
	dc.GetCurrentFont().GetLogFont(&logFont);
	dc.SelectFont(oldFont);
	return logFont;
}

// The text is at the same place as in the panel
CRect CAnnotationPanelCtl::GetLabelEditRect() {
	CRect rect = m_pAnnotationPanel->GetLabelTextRect();
	CClientDC dc(m_pMainDlg->GetHWND());
	CFont font;
	font.CreateFontIndirect(&GetLabelFont());
	HFONT hOldFont = dc.SelectFont(font);
	TEXTMETRIC metric;
	dc.GetTextMetrics(&metric);
	dc.SelectFont(hOldFont);
	rect.top += (rect.Height() - metric.tmHeight) / 2;
	rect.bottom = rect.top + metric.tmHeight;
	return rect;
}

std::wstring CAnnotationPanelCtl::GetLabel() {
	const Annotation* pCurrent = GetCurrent();
	return (pCurrent != NULL && pCurrent->type == TYPE_Arrow) ? pCurrent->text : m_sLabel;
}

void CAnnotationPanelCtl::StartLabelEdit() {
	if (m_labelEdit.m_hWnd != NULL) {
		return;
	}
	m_sLabelBeforeEdit = GetLabel();
	CRect rect = GetLabelEditRect();
	HWND hWndMain = m_pMainDlg->GetHWND();
	::SetWindowLongPtr(hWndMain, GWL_STYLE, ::GetWindowLongPtr(hWndMain, GWL_STYLE) | WS_CLIPCHILDREN); // the image is painted while the edit control is visible
	m_labelEdit.Create(hWndMain, rect, m_sLabelBeforeEdit.c_str(), WS_CHILD | ES_AUTOHSCROLL);
	if (m_labelEdit.m_hWnd == NULL) {
		return;
	}
	if (m_labelFont.m_hFont == NULL) m_labelFont.CreateFontIndirect(&GetLabelFont());
	m_labelEdit.SetFont(m_labelFont);
	m_labelEdit.SendMessage(EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
	m_labelEdit.LimitText(60);
	::SetProp(m_labelEdit.m_hWnd, ANNOTATION_LABEL_THIS, (HANDLE)this);
	m_origLabelProc = (WNDPROC)::SetWindowLongPtr(m_labelEdit.m_hWnd, GWLP_WNDPROC, (LONG_PTR)LabelSubclassProc);
	m_labelEdit.ShowWindow(SW_SHOW);
	m_labelEdit.SetFocus();
	m_labelEdit.SetSelAll();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::EndLabelEdit(bool bAccept) {
	if (m_labelEdit.m_hWnd == NULL) {
		return;
	}
	HWND hWndEdit = m_labelEdit.Detach();
	::SetWindowLongPtr(hWndEdit, GWLP_WNDPROC, (LONG_PTR)m_origLabelProc);
	::RemoveProp(hWndEdit, ANNOTATION_LABEL_THIS);
	HWND hWndMain = m_pMainDlg->GetHWND();
	bool bHadFocus = ::GetFocus() == hWndEdit;
	::DestroyWindow(hWndEdit);
	if (m_labelFont.m_hFont != NULL) m_labelFont.DeleteObject();
	if (bHadFocus) ::SetFocus(hWndMain);
	::SetWindowLongPtr(hWndMain, GWL_STYLE, ::GetWindowLongPtr(hWndMain, GWL_STYLE) & ~WS_CLIPCHILDREN);
	if (!bAccept && GetLabel() != m_sLabelBeforeEdit) {
		m_sLabel = m_sLabelBeforeEdit;
		ChangeSelected(CHANGE_Label, MERGE_Label);
	}
	m_eMergeKind = MERGE_None; // changing the label again is another step
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::OnLabelChanged() {
	if (m_labelEdit.m_hWnd == NULL) {
		return;
	}
	CString sText;
	int nLength = m_labelEdit.GetWindowTextLength();
	m_labelEdit.GetWindowText(sText.GetBuffer(nLength + 1), nLength + 1);
	sText.ReleaseBuffer();
	std::wstring sNew = (LPCTSTR)sText;
	if (sNew != GetLabel()) {
		m_sLabel = sNew;
		ChangeSelected(CHANGE_Label, MERGE_Label);
	}
}

LRESULT APIENTRY CAnnotationPanelCtl::LabelSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
	CAnnotationPanelCtl* pThis = (CAnnotationPanelCtl*)::GetProp(hWnd, ANNOTATION_LABEL_THIS);
	if (pThis == NULL) {
		return ::DefWindowProc(hWnd, uMsg, wParam, lParam);
	}
	WNDPROC origProc = pThis->m_origLabelProc;
	switch (uMsg) {
	case WM_GETDLGCODE:
		return DLGC_WANTALLKEYS;
	case WM_KEYDOWN:
		if (wParam == VK_RETURN || wParam == VK_ESCAPE) {
			pThis->EndLabelEdit(wParam == VK_RETURN);
			if (wParam == VK_RETURN) pThis->Select(-1); // finished, the settings are for the next annotation
			return 0;
		}
		if (wParam == VK_DELETE && (lParam & 0x40000000) == 0 && pThis->m_nSelected >= 0 && pThis->m_sLabelBeforeEdit.empty() && ::GetWindowTextLength(hWnd) == 0) {
			// nothing to delete in the field of a new arrow, not while the key is held down
			pThis->DeleteSelected();
			return 0;
		}
		if ((::GetKeyState(VK_CONTROL) & 0x8000) != 0 && (::GetKeyState(VK_RMENU) & 0x8000) == 0) {
			// the field opens after drawing each arrow, these keys must still work
			bool bAlt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
			DWORD nSelStart = 0, nSelEnd = 0;
			::SendMessage(hWnd, EM_GETSEL, (WPARAM)&nSelStart, (LPARAM)&nSelEnd);
			if (wParam == 'S' || (!bAlt && wParam == 'C' && nSelStart == nSelEnd) || (!bAlt && (wParam == 'Z' || wParam == 'Y') && !::SendMessage(hWnd, EM_CANUNDO, 0, 0)) ||
				(!bAlt && wParam == 'V' && !::IsClipboardFormatAvailable(CF_UNICODETEXT))) {
				pThis->EndLabelEdit();
				pThis->OnKeyDown((unsigned int)wParam, (::GetKeyState(VK_SHIFT) & 0x8000) != 0, bAlt, true);
				return 0;
			}
		}
		break;
	case WM_CHAR:
		if (wParam == VK_RETURN || wParam == VK_ESCAPE) return 0; // no beep
		break;
	case WM_MOUSEWHEEL:
		return ::SendMessage(pThis->m_pMainDlg->GetHWND(), uMsg, wParam, lParam);
	}
	LRESULT nResult = ::CallWindowProc(origProc, hWnd, uMsg, wParam, lParam);
	if (uMsg == WM_KILLFOCUS) {
		pThis->EndLabelEdit();
	} else if (uMsg == WM_CHAR || uMsg == WM_KEYDOWN || uMsg == WM_PASTE || uMsg == WM_CUT || uMsg == WM_CLEAR || uMsg == WM_UNDO || uMsg == EM_UNDO || uMsg == WM_IME_COMPOSITION ||
		uMsg == WM_IME_ENDCOMPOSITION || uMsg == WM_IME_CHAR) {
		pThis->OnLabelChanged();
	}
	return nResult;
}

HBRUSH CAnnotationPanelCtl::OnCtlColorEdit(HDC hDC, HWND hWnd) {
	if (hWnd == NULL || hWnd != m_labelEdit.m_hWnd) {
		return NULL;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	::SetTextColor(hDC, colors.Text);
	::SetBkColor(hDC, colors.Field);
	if (m_labelBrush.m_hBrush != NULL) m_labelBrush.DeleteObject();
	m_labelBrush.CreateSolidBrush(colors.Field);
	return m_labelBrush;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Text editing
/////////////////////////////////////////////////////////////////////////////////////////////

void CAnnotationPanelCtl::StartTextEdit(const Annotation& annotation, int nIndex) {
	EndTextEdit(true);
	m_editedText = annotation;
	m_sTextBeforeEdit = annotation.text;
	m_sComposition.clear();
	m_nEditedIndex = nIndex;
	m_bEditedChanged = false;
	m_nSelected = -1;
	// the window can be painted before the edit control reports its text
	m_shownText = annotation;
	CAnnotationRenderer::MeasureText(m_shownText);
	m_nSelStart = m_nSelEnd = (int)annotation.text.size();

	// The edit control uses CR LF to separate lines
	CString sText(annotation.text.c_str());
	sText.Replace(_T("\n"), _T("\r\n"));

	CRect rect(0, 0, 1, 1);
	m_edit.Create(m_pMainDlg->GetHWND(), rect, sText, WS_CHILD | ES_MULTILINE | ES_WANTRETURN | ES_AUTOHSCROLL | ES_AUTOVSCROLL);
	if (m_edit.m_hWnd == NULL) {
		return;
	}
	m_edit.SetWindowRgn(::CreateRectRgn(0, 0, 0, 0), FALSE); // nothing is visible, but it can have the focus
	::SetProp(m_edit.m_hWnd, ANNOTATION_EDIT_THIS, (HANDLE)this);
	m_origEditProc = (WNDPROC)::SetWindowLongPtr(m_edit.m_hWnd, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);
	m_edit.ShowWindow(SW_SHOW);
	m_edit.SetFocus();
	SelectText((int)annotation.text.size(), (int)annotation.text.size());
	UpdateButtons();
}

void CAnnotationPanelCtl::OnTextEditChanged() {
	if (!IsEditingText()) {
		return;
	}
	CString sText;
	int nLength = m_edit.GetWindowTextLength();
	m_edit.GetWindowText(sText.GetBuffer(nLength + 1), nLength + 1);
	sText.ReleaseBuffer();
	int nStart, nEnd;
	m_edit.GetSel(nStart, nEnd);
	// lines are separated by two characters in the edit control but only by one in the annotation
	CString sBeforeStart = sText.Left(nStart), sBeforeEnd = sText.Left(nEnd);
	m_nSelStart = nStart - sBeforeStart.Remove(_T('\r'));
	m_nSelEnd = nEnd - sBeforeEnd.Remove(_T('\r'));
	sText.Remove(_T('\r'));
	m_editedText.text = (LPCTSTR)sText;

	m_shownText = m_editedText;
	if (!m_sComposition.empty()) {
		m_shownText.text.replace(m_nSelStart, m_nSelEnd - m_nSelStart, m_sComposition);
	}
	// the frame has the size of one character if there is no text yet
	bool bEmpty = m_shownText.text.empty();
	if (bEmpty) m_shownText.text = L"n";
	CAnnotationRenderer::MeasureText(m_shownText);
	if (bEmpty) m_shownText.text.clear();

	m_bCaretShown = true;
	UINT nBlinkTime = ::GetCaretBlinkTime();
	if (nBlinkTime != 0 && nBlinkTime != INFINITE) {
		::SetTimer(m_edit.m_hWnd, CARET_TIMER_ID, nBlinkTime, NULL);
	}
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::UpdateCaretRect() {
	int nIndex = m_sComposition.empty() ? m_nSelEnd : m_nSelStart + (int)m_sComposition.size();
	Rect caret = CAnnotationRenderer::GetTextCaret(m_shownText, nIndex);
	CPoint pos((int)(m_dOriginX + caret.left * m_dScaleX), (int)(m_dOriginY + caret.top * m_dScaleY));
	CSize size(HelpersGUI::ScaleToScreen(2), max(4, (int)(caret.Height() * m_dScaleY + 0.5)));
	CRect rect(pos, size);
	if (rect == m_caretRect) {
		return;
	}
	m_caretRect = rect;
	// The window of the input method appears beside the caret
	m_edit.SetWindowPos(NULL, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
	HIMC hIMC = ::ImmGetContext(m_edit.m_hWnd);
	if (hIMC != NULL) {
		COMPOSITIONFORM composition = { CFS_POINT, { 0, 0 }, { 0, 0, 0, 0 } };
		::ImmSetCompositionWindow(hIMC, &composition);
		CANDIDATEFORM candidates = { 0, CFS_EXCLUDE, { 0, size.cy }, { 0, 0, size.cx, size.cy } };
		::ImmSetCandidateWindow(hIMC, &candidates);
		::ImmReleaseContext(m_edit.m_hWnd, hIMC);
	}
}

void CAnnotationPanelCtl::PaintCaret(HDC hDC) {
	if (IsEditingText() && m_bCaretShown && (m_nSelStart == m_nSelEnd || !m_sComposition.empty())) {
		// inverted, thus visible on any background
		CRect rect;
		if (rect.IntersectRect(m_caretRect, m_pMainDlg->ClientRect())) ::PatBlt(hDC, rect.left, rect.top, rect.Width(), rect.Height(), DSTINVERT);
	}
}

void CAnnotationPanelCtl::SelectText(int nStart, int nEnd) {
	// index in the edit control, see OnTextEditChanged()
	const std::wstring& sText = m_editedText.text;
	int nEditStart = nStart + (int)std::count(sText.begin(), sText.begin() + min(nStart, (int)sText.size()), L'\n');
	int nEditEnd = nEnd + (int)std::count(sText.begin(), sText.begin() + min(nEnd, (int)sText.size()), L'\n');
	m_edit.SetSel(nEditStart, nEditEnd); // calls OnTextEditChanged()
}

bool CAnnotationPanelCtl::IsInEditedText(int nX, int nY) {
	return IsEditingText() && m_shownText.GetBounds().Contains(ScreenToImage(nX, nY), ScreenToImageDistance(HelpersGUI::ScaleToScreen(HIT_TOLERANCE)));
}

void CAnnotationPanelCtl::EndTextEdit(bool bAccept) {
	EndLabelEdit(bAccept);
	if (!IsEditingText()) {
		return;
	}
	if (!m_sComposition.empty()) {
		// accept what the input method shows
		HIMC hIMC = ::ImmGetContext(m_edit.m_hWnd);
		if (hIMC != NULL) {
			::ImmNotifyIME(hIMC, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
			::ImmReleaseContext(m_edit.m_hWnd, hIMC);
		}
	}
	CString sText;
	int nLength = m_edit.GetWindowTextLength();
	m_edit.GetWindowText(sText.GetBuffer(nLength + 1), nLength + 1);
	sText.ReleaseBuffer();
	sText.Replace(_T("\r\n"), _T("\n"));
	sText.TrimRight();
	::KillTimer(m_edit.m_hWnd, CARET_TIMER_ID);
	m_nSelAnchor = -1;

	HWND hWndEdit = m_edit.Detach(); // editing has ended now, also for messages received while destroying the window
	::SetWindowLongPtr(hWndEdit, GWLP_WNDPROC, (LONG_PTR)m_origEditProc);
	::RemoveProp(hWndEdit, ANNOTATION_EDIT_THIS);
	::DestroyWindow(hWndEdit);
	::SetFocus(m_pMainDlg->GetHWND()); // after destroying - a dialog passes the focus to its child window if there is one

	int nIndex = m_nEditedIndex;
	m_nEditedIndex = -1;
	if (bAccept && (m_bEditedChanged || m_sTextBeforeEdit != (LPCTSTR)sText) && !(sText.IsEmpty() && nIndex < 0)) {
		m_editedText.text = (LPCTSTR)sText;
		CAnnotationRenderer::MeasureText(m_editedText);
		if (sText.IsEmpty()) {
			m_model.Remove(nIndex); // does nothing for new texts
		} else if (nIndex >= 0) {
			m_model.Replace(nIndex, m_editedText);
		} else {
			m_model.Add(m_editedText);
		}
	}
	UpdateButtons();
	InvalidateMainDlg();
}

static std::wstring GetCompositionText(HWND hWnd) {
	std::wstring sText;
	HIMC hIMC = ::ImmGetContext(hWnd);
	if (hIMC != NULL) {
		LONG nBytes = ::ImmGetCompositionString(hIMC, GCS_COMPSTR, NULL, 0);
		if (nBytes > 0) {
			sText.resize(nBytes / sizeof(wchar_t));
			::ImmGetCompositionString(hIMC, GCS_COMPSTR, &sText[0], nBytes);
		}
		::ImmReleaseContext(hWnd, hIMC);
	}
	return sText;
}

LRESULT APIENTRY CAnnotationPanelCtl::EditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
	CAnnotationPanelCtl* pThis = (CAnnotationPanelCtl*)::GetProp(hWnd, ANNOTATION_EDIT_THIS);
	if (pThis == NULL) {
		return ::DefWindowProc(hWnd, uMsg, wParam, lParam);
	}
	bool bCanChange = false; // the text or the selection
	switch (uMsg) {
	case WM_PAINT:
		::ValidateRect(hWnd, NULL); // invisible
		return 0;
	case WM_ERASEBKGND:
		return 1;
	case WM_PRINT:
	case WM_PRINTCLIENT:
		return 0;
	case WM_GETDLGCODE:
		return DLGC_WANTALLKEYS; // else we never get the ESC key...
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE) {
			pThis->EndTextEdit(false);
			return 0;
		}
		if (wParam == VK_RETURN && (::GetKeyState(VK_SHIFT) & 0x8000) == 0 && (::GetKeyState(VK_CONTROL) & 0x8000) == 0) {
			pThis->EndTextEdit(true);
			return 0;
		}
		bCanChange = true;
		break;
	case WM_CHAR:
	case WM_PASTE:
	case WM_CUT:
	case WM_CLEAR:
	case WM_UNDO:
	case EM_UNDO:
	case EM_SETSEL:
		bCanChange = true;
		break;
	case WM_TIMER:
		if (wParam == CARET_TIMER_ID) {
			pThis->m_bCaretShown = !pThis->m_bCaretShown;
			::InvalidateRect(pThis->m_pMainDlg->GetHWND(), &(pThis->m_caretRect), FALSE);
			return 0;
		}
		break;
	case WM_IME_SETCONTEXT:
		lParam &= ~ISC_SHOWUICOMPOSITIONWINDOW; // the text is shown on the image instead
		break;
	case WM_IME_STARTCOMPOSITION:
		return 0;
	case WM_IME_ENDCOMPOSITION:
		pThis->m_sComposition.clear();
		pThis->OnTextEditChanged();
		return 0;
	case WM_IME_COMPOSITION:
		pThis->m_sComposition.clear();
		if (lParam & GCS_RESULTSTR) {
			::CallWindowProc(pThis->m_origEditProc, hWnd, uMsg, wParam, GCS_RESULTSTR);
		}
		if (lParam & GCS_COMPSTR) {
			pThis->m_sComposition = GetCompositionText(hWnd);
		}
		pThis->OnTextEditChanged();
		return 0;
	case WM_MOUSEWHEEL:
		// zoom image
		return ::SendMessage(pThis->m_pMainDlg->GetHWND(), uMsg, wParam, lParam);
	}
	LRESULT nResult = ::CallWindowProc(pThis->m_origEditProc, hWnd, uMsg, wParam, lParam);
	if (bCanChange) {
		pThis->OnTextEditChanged();
	}
	return nResult;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Commands
/////////////////////////////////////////////////////////////////////////////////////////////

void CAnnotationPanelCtl::UpdateButtons() {
	for (int i = 0; i < CAnnotationPanel::NUM_TOOLS; i++) {
		m_pAnnotationPanel->GetBtnTool(i)->SetActive(i == m_eTool);
	}
	for (int i = 0; i < CAnnotationPanel::NUM_COLORS; i++) {
		m_pAnnotationPanel->GetBtnColor(i)->SetActive(i == m_nColorIndex);
	}
	const Annotation* pCurrent = GetCurrent();
	for (int i = 0; i < CAnnotationPanel::NUM_WIDTHS; i++) {
		m_pAnnotationPanel->GetBtnWidth(i)->SetActive((pCurrent != NULL) ? fabs(GetSize(pCurrent->type, i) - pCurrent->width) < 0.01 * pCurrent->width : i == m_nWidthIndex);
	}
	EType eType = (pCurrent != NULL) ? pCurrent->type : ToolToType(m_eTool);
	bool bText = eType == TYPE_Text && (pCurrent != NULL || m_eTool == CAnnotationPanel::TOOL_Text);
	bool bLabel = IsForLabel();
	CString sSize;
	sSize.Format(_T("%.0f px"), (pCurrent != NULL) ? pCurrent->FontSize() : GetTextSize(bLabel ? m_nLabelSizeIndex : m_nTextSizeIndex));
	bool bBox = eType == TYPE_Highlighter && ((pCurrent != NULL) ? pCurrent->filled : m_bHighlighterBox);
	m_pAnnotationPanel->ShowTextOptions(bText || bLabel, !bText && !bBox, (pCurrent != NULL && !pCurrent->fontName.empty()) ? pCurrent->fontName.c_str() : (LPCTSTR)m_sFontName, sSize);
	// only rectangles, ellipses and texts can be filled
	bool bShape = pCurrent != NULL || m_eTool != CAnnotationPanel::TOOL_Select;
	m_pAnnotationPanel->ShowFillChoice(bText ? CAnnotationPanel::Fill_Text : (bShape && eType == TYPE_Ellipse) ? CAnnotationPanel::Fill_Ellipse :
		(bShape && eType == TYPE_Rectangle) ? CAnnotationPanel::Fill_Rectangle :
		(m_eTool == CAnnotationPanel::TOOL_Highlighter && eType == TYPE_Highlighter) ? CAnnotationPanel::Fill_Highlighter : CAnnotationPanel::Fill_None,
		(eType == TYPE_Highlighter) ? m_bHighlighterBox : (pCurrent != NULL) ? pCurrent->filled : bText ? m_bFillText : m_bFill);
	m_pAnnotationPanel->ShowLineOptions((bShape && HasLineStyle(eType)) ? ((pCurrent != NULL) ? pCurrent->lineStyle : m_eLineStyle) : -1,
		(bShape && eType == TYPE_Arrow) ? ((pCurrent != NULL) ? pCurrent->arrowKind : m_eArrowKind) : -1);
	m_pAnnotationPanel->ShowLabel(bShape && eType == TYPE_Arrow,
		(pCurrent != NULL) ? pCurrent->text.c_str() : m_sLabel.c_str());
	m_pAnnotationPanel->RequestRepositioning(); // only the visible rows take space
}

void CAnnotationPanelCtl::SetTool(CAnnotationPanel::ETool eTool) {
	EndLabelEdit();
	m_eTool = eTool;
	if (eTool != CAnnotationPanel::TOOL_Select) {
		m_nSelected = -1; // the settings are for the next annotation
	}
	SetMouseCursor(m_pMainDlg->GetMousePos().x, m_pMainDlg->GetMousePos().y);
	UpdateButtons();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::Select(int nIndex) {
	m_nSelected = nIndex;
	UpdateButtons();
	InvalidateMainDlg();
}

const Annotation* CAnnotationPanelCtl::GetCurrent() {
	return IsEditingText() ? &m_editedText : (m_nSelected >= 0) ? m_model.GetAnnotations()[m_nSelected].get() : NULL;
}

// Gets if the font and its size are for the label of an arrow
bool CAnnotationPanelCtl::IsForLabel() {
	const Annotation* pCurrent = GetCurrent();
	return (pCurrent != NULL) ? pCurrent->type == TYPE_Arrow : m_eTool == CAnnotationPanel::TOOL_Arrow;
}

void CAnnotationPanelCtl::ReplaceSelected(const Annotation& annotation, EMergeKind eMergeKind) {
	DWORD nTime = ::GetTickCount();
	// another change or undo results in another state
	bool bSameStep = eMergeKind != MERGE_None && eMergeKind == m_eMergeKind && m_model.GetStateId() == m_nMergeState &&
		(eMergeKind == MERGE_Label || nTime - m_nMergeTime < MERGE_TIMEOUT);
	m_model.Replace(m_nSelected, annotation, bSameStep);
	m_eMergeKind = eMergeKind;
	m_nMergeState = m_model.GetStateId();
	m_nMergeTime = nTime;
}

void CAnnotationPanelCtl::ChangeSelected(int nChanges, EMergeKind eMergeKind) {
	if (GetCurrent() != NULL) {
		Annotation annotation = *GetCurrent();
		if (nChanges & CHANGE_Color) {
			annotation.color = m_pAnnotationPanel->GetColor(m_nColorIndex);
		}
		if (nChanges & CHANGE_Width) {
			annotation.width = GetSizeForType(annotation.type);
		}
		if (nChanges & CHANGE_Fill) {
			annotation.filled = (annotation.type == TYPE_Text) ? m_bFillText : m_bFill && (annotation.type == TYPE_Rectangle || annotation.type == TYPE_Ellipse);
		}
		if ((nChanges & CHANGE_Font) && (annotation.type == TYPE_Text || annotation.type == TYPE_Arrow)) {
			annotation.fontName = (LPCTSTR)m_sFontName;
		}
		if ((nChanges & CHANGE_Style) && annotation.HasLineStyle()) {
			annotation.lineStyle = m_eLineStyle;
		}
		if (annotation.type == TYPE_Arrow) {
			if (nChanges & CHANGE_Kind) annotation.arrowKind = m_eArrowKind;
			if (nChanges & CHANGE_Label) {
				annotation.text = m_sLabel;
				m_sLabel.clear(); // not for the next arrow
			}
			if (nChanges & CHANGE_LabelSize) annotation.labelSize = GetTextSize(m_nLabelSizeIndex);
			CAnnotationRenderer::MeasureText(annotation);
		}
		if (IsEditingText()) {
			m_editedText = annotation; // the text itself is set when editing ends
			m_bEditedChanged = true;
			OnTextEditChanged();
			m_edit.SetFocus();
		} else {
			if (annotation.type == TYPE_Text) {
				CAnnotationRenderer::MeasureText(annotation);
			}
			ReplaceSelected(annotation, eMergeKind);
		}
	}
	UpdateButtons();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::Undo() {
	EndTextEdit(true);
	m_nSelected = -1; // the index may not be valid anymore
	m_model.Undo();
	UpdateButtons();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::UndoImage(bool bRedo) {
	EndTextEdit(true);
	if (HasAnnotations() || !m_pMainDlg->CanUndoEdit(bRedo)) {
		return;
	}
	// annotations that can be restored do not fit to the other image
	m_nSelected = -1;
	m_model.Reset();
	m_pMainDlg->UndoEdit(bRedo);
	UpdateButtons();
}

void CAnnotationPanelCtl::Redo() {
	EndTextEdit(true);
	m_nSelected = -1;
	m_model.Redo();
	UpdateButtons();
	InvalidateMainDlg();
}

void CAnnotationPanelCtl::DeleteSelected() {
	if (m_nSelected >= 0) Delete(m_nSelected);
}

void CAnnotationPanelCtl::Delete(int nIndex) {
	EndLabelEdit();
	m_bHoverDelete = false;
	m_model.Remove(nIndex);
	Select(-1);
}

void CAnnotationPanelCtl::Reset() {
	EndTextEdit(true);
	m_bHoverDelete = false;
	m_model.RemoveAll();
	Select(-1);
}

void CAnnotationPanelCtl::SelectColor(int nIndex) {
	if (nIndex == CAnnotationPanel::NUM_COLORS - 1) {
		unsigned int nOldColor = m_pAnnotationPanel->GetColor(nIndex);
		COLORREF color = RGB((nOldColor >> 16) & 0xFF, (nOldColor >> 8) & 0xFF, nOldColor & 0xFF);
		if (!CColorPickerDlg::Choose(m_pMainDlg->GetHWND(), color)) {
			return;
		}
		m_pAnnotationPanel->SetColor(nIndex, (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color));
	}
	m_nColorIndex = nIndex;
	ChangeSelected(CHANGE_Color);
}

void CAnnotationPanelCtl::SelectWidth(int nIndex, EMergeKind eMergeKind) {
	m_nWidthIndex = nIndex;
	ChangeSelected(CHANGE_Width, eMergeKind);
}

void CAnnotationPanelCtl::SelectStyle(int nIndex) {
	m_eLineStyle = (ELineStyle)nIndex;
	ChangeSelected(CHANGE_Style);
}

void CAnnotationPanelCtl::SelectKind(int nIndex) {
	m_eArrowKind = (EArrowKind)nIndex;
	ChangeSelected(CHANGE_Kind);
}

void CAnnotationPanelCtl::SelectFill(bool bFill) {
	const Annotation* pCurrent = GetCurrent();
	if ((pCurrent != NULL) ? pCurrent->type == TYPE_Highlighter : m_eTool == CAnnotationPanel::TOOL_Highlighter) {
		m_bHighlighterBox = bFill;
		Select(-1); // a line cannot be changed to a box, this is for the next annotation
		return;
	}
	if ((pCurrent != NULL) ? pCurrent->type == TYPE_Text : m_eTool == CAnnotationPanel::TOOL_Text) {
		m_bFillText = bFill;
	} else {
		m_bFill = bFill;
	}
	ChangeSelected(CHANGE_Fill);
}

static int CALLBACK FontFoundProc(const LOGFONT* pLogFont, const TEXTMETRIC*, DWORD, LPARAM lParam) {
	*(CString*)lParam = pLogFont->lfFaceName; // the name in the language of Windows
	return 0;
}

// Shows a menu below the button, returns the index of the selected text or -1
static int SelectFromMenu(CMainDlg* pMainDlg, const CRect& buttonRect, const std::vector<CString>& texts, int nChecked) {
	HMENU hMenu = ::CreatePopupMenu();
	for (size_t i = 0; i < texts.size(); i++) {
		::AppendMenu(hMenu, MF_STRING | (((int)i == nChecked) ? MF_CHECKED : 0), i + 1, texts[i]);
	}
	CPoint pos(buttonRect.right, buttonRect.bottom + HelpersGUI::ScaleToScreen(4));
	pMainDlg->ClientToScreen(&pos);
	int nCommand = pMainDlg->TrackPopupMenu(pos, hMenu, NULL, TPM_RIGHTALIGN);
	::DestroyMenu(hMenu);
	return nCommand - 1;
}

void CAnnotationPanelCtl::SelectFont() {
	// common fonts with a different look, only the installed ones are offered
	static const LPCTSTR FONTS[] = {
		_T("Segoe UI"), _T("Arial"), _T("Calibri"), _T("Verdana"), _T("Georgia"), _T("Times New Roman"), _T("Consolas"), _T("Comic Sans MS"), _T("Segoe Print"), CAnnotationRenderer::EMBEDDED_FONT, _T("Impact"),
		_T("Microsoft YaHei"), _T("SimSun"), _T("KaiTi"), _T("Microsoft JhengHei"), _T("Yu Gothic"), _T("Malgun Gothic")
	};
	const Annotation* pCurrent = GetCurrent();
	CString sCurrent((pCurrent != NULL && !pCurrent->fontName.empty()) ? pCurrent->fontName.c_str() : (LPCTSTR)m_sFontName);
	std::vector<CString> names;
	int nChecked = -1;
	CClientDC dc(m_pMainDlg->GetHWND());
	for (LPCTSTR sFont : FONTS) {
		LOGFONT logFont{ 0 };
		logFont.lfCharSet = DEFAULT_CHARSET;
		_tcscpy_s(logFont.lfFaceName, sFont);
		CString sName;
		::EnumFontFamiliesEx(dc, &logFont, (FONTENUMPROC)&FontFoundProc, (LPARAM)&sName, 0);
		if (!sName.IsEmpty() || _tcscmp(sFont, CAnnotationRenderer::EMBEDDED_FONT) == 0) {
			if (sCurrent == sFont) nChecked = (int)names.size();
			names.push_back(sFont);
		}
	}
	int nIndex = SelectFromMenu(m_pMainDlg, m_pAnnotationPanel->GetControl(CAnnotationPanel::ID_btnFont)->GetPosition(), names, nChecked);
	if (nIndex >= 0) {
		m_sFontName = names[nIndex];
		ChangeSelected(CHANGE_Font);
	}
}

void CAnnotationPanelCtl::SelectTextSize() {
	const Annotation* pCurrent = GetCurrent();
	bool bLabel = IsForLabel();
	double dCurrent = (pCurrent != NULL) ? pCurrent->FontSize() : GetTextSize(bLabel ? m_nLabelSizeIndex : m_nTextSizeIndex);
	std::vector<CString> sizes;
	int nChecked = -1;
	for (int i = 0; i < _countof(TEXT_SIZE_FACTORS); i++) {
		CString sSize;
		sSize.Format(_T("%.0f px"), GetTextSize(i));
		if (fabs(GetTextSize(i) - dCurrent) < 0.5) nChecked = i;
		sizes.push_back(sSize);
	}
	int nIndex = SelectFromMenu(m_pMainDlg, m_pAnnotationPanel->GetControl(CAnnotationPanel::ID_btnTextSize)->GetPosition(), sizes, nChecked);
	if (nIndex >= 0) {
		(bLabel ? m_nLabelSizeIndex : m_nTextSizeIndex) = nIndex;
		ChangeSelected(bLabel ? CHANGE_LabelSize : CHANGE_Width);
	}
}

void CAnnotationPanelCtl::OnTool(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CAnnotationPanelCtl*)pContext)->SetTool((CAnnotationPanel::ETool)nParameter);
}

void CAnnotationPanelCtl::OnColor(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CAnnotationPanelCtl*)pContext)->SelectColor(nParameter);
}

void CAnnotationPanelCtl::OnWidth(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CAnnotationPanelCtl*)pContext)->SelectWidth(nParameter);
}

void CAnnotationPanelCtl::OnStyle(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CAnnotationPanelCtl*)pContext)->SelectStyle(nParameter);
}

void CAnnotationPanelCtl::OnKind(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CAnnotationPanelCtl*)pContext)->SelectKind(nParameter);
}

void CAnnotationPanelCtl::OnCommand(void* pContext, int nParameter, CButtonCtrl & sender) {
	CAnnotationPanelCtl* pThis = (CAnnotationPanelCtl*)pContext;
	switch (nParameter) {
	case CAnnotationPanel::ID_btnLabel:
		pThis->StartLabelEdit();
		break;
	case CAnnotationPanel::ID_btnOutline:
	case CAnnotationPanel::ID_btnFill:
		pThis->SelectFill(nParameter == CAnnotationPanel::ID_btnFill);
		break;
	case CAnnotationPanel::ID_btnFont:
		pThis->SelectFont();
		break;
	case CAnnotationPanel::ID_btnTextSize:
		pThis->SelectTextSize();
		break;
	}
}
