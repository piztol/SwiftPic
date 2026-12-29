#include "StdAfx.h"
#include "NavigationPanel.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"
#include "NLS.h"
#include "KeyMap.h"
#include "resource.h"

#define NAV_PANEL_HEIGHT 32
#define NAV_PANEL_BORDER 6
#define NAV_PANEL_GAP 5

// modern style
#define TOOLBAR_HEIGHT 48
#define TOOLBAR_BORDER 6
#define TOOLBAR_GAP 2
#define TOOLBAR_GAP_SEPARATOR 13
#define TOOLBAR_ITEM_SEPARATOR -1
#define MENU_ARROW_SIZE 12

/////////////////////////////////////////////////////////////////////////////////////////////
// CNavigationPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CNavigationPanel::CNavigationPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CPanel* pImageProcPanel, CKeyMap* keyMap, bool* pFullScreenMode,
		DecisionMethod* isCurrentImageFitToScreen, void* pDecisionMethodParam) : CPanel(hWnd, pNotifyMouseCapture) {
	m_pImageProcPanel = pImageProcPanel;
	m_clientRect = CRect(0, 0, 0, 0);
	SetPanelScale((float)CSettingsProvider::This().ScaleFactorNavPanel());
	SetScaledWidth(1.0f);
	m_isCurrentImageFitToScreen = isCurrentImageFitToScreen;
	m_pDecisionMethodParam = pDecisionMethodParam;
	m_keyMap = keyMap;
	m_pFullScreenMode = pFullScreenMode;
	m_nMaxWidth = INT_MAX;
	m_nCounterDigits = 3;
	m_bHasAnimation = false;
	m_bHasThumbnails = true;
	m_bStartPage = false;
	m_bDocked = false;
	m_pTextProvider = NULL;
	m_pTextContext = NULL;

	CreateModernToolbar();
}

CString CNavigationPanel::GetTooltip(int nID, LPCTSTR sTooltip, int nCommand) {
	ButtonTooltip tooltip = { nID, sTooltip, nCommand };
	m_tooltips.push_back(tooltip);
	return GetTooltip(m_keyMap, sTooltip, nCommand);
}

int CNavigationPanel::GetDeleteCommand() {
	return m_keyMap->GetKeyStringForCommand(IDM_MOVE_TO_RECYCLE_BIN).IsEmpty() ? IDM_MOVE_TO_RECYCLE_BIN_CONFIRM : IDM_MOVE_TO_RECYCLE_BIN;
}

CString CNavigationPanel::GetTooltip(CKeyMap* keyMap, LPCTSTR tooltip, int command)
{
	CString shortCut = keyMap->GetKeyStringForCommand(command);
	if (shortCut.IsEmpty()) {
		return CString(CNLS::GetString(tooltip));
	}
	CString result;
	result.Format(_T("%s (%s)"), CNLS::GetString(tooltip), shortCut);
	return result;
}

void CNavigationPanel::AddGap(int nID, int nGap) {
	CGapCtrl* pGapCtrl = new CGapCtrl(this, nGap);
	m_controls[nID] = pGapCtrl;
}

void CNavigationPanel::AddToolbarItem(int nID, int nHideOrder, LPCTSTR sLabel) {
	ToolbarItem item;
	item.ID = nID;
	item.HideOrder = nHideOrder;
	item.Label = (sLabel == NULL) ? _T("") : sLabel;
	item.Shown = true;
	m_items.push_back(item);
}

static LPCTSTR EditTooltip(void* pContext) {
	bool bGrayed = ((CNavigationPanel*)pContext)->GetBtnEdit()->IsGrayed();
	return CNLS::GetString(bGrayed ? _T("Animated images can't be edited") : _T("Edit: adjust, crop and annotate"));
}

void CNavigationPanel::CreateModernToolbar() {
	static UITheme::EIcon icons[] = { UITheme::Icon_ZoomOut, UITheme::Icon_ZoomIn, UITheme::Icon_More, UITheme::Icon_Thumbnails, UITheme::Icon_Settings };

	AddUserPaintButton(ID_btnThumbnails, CNLS::GetString(_T("Show the images in this folder")), &PaintIconBtn, NULL, &icons[3]);
	AddUserPaintButton(ID_btnPrev, GetTooltip(ID_btnPrev, _T("Show previous image"), IDM_PREV), &PaintPrevBtn);
	AddUserPaintButton(ID_btnNext, GetTooltip(ID_btnNext, _T("Show next image"), IDM_NEXT), &PaintNextBtn);
	AddUserPaintButton(ID_btnCounter, CNLS::GetString(_T("Sort order and slideshow")), &PaintCounterBtn, NULL, this);
	AddUserPaintButton(ID_btnAnimation, &AnimationTooltip, &PaintAnimationBtn, NULL, this);
	AddUserPaintButton(ID_btnZoomOut, GetTooltip(ID_btnZoomOut, _T("Zoom out"), IDM_ZOOM_DEC), &PaintIconBtn, NULL, &icons[0]);
	AddUserPaintButton(ID_btnZoomValue, GetTooltip(ID_btnZoomValue, _T("Choose zoom factor"), IDM_ZOOM_MENU), &PaintZoomValueBtn, NULL, this);
	AddUserPaintButton(ID_btnZoomIn, GetTooltip(ID_btnZoomIn, _T("Zoom in"), IDM_ZOOM_INC), &PaintIconBtn, NULL, &icons[1]);
	AddUserPaintButton(ID_btnFitToScreen, &ZoomFitToggleTooltip, &PaintZoomFitToggleBtn, NULL, this);
	AddUserPaintButton(ID_btnEdit, &EditTooltip, NULL, NULL, this);
	GetControl<CButtonCtrl*>(ID_btnEdit)->SetSoft(true);
	AddUserPaintButton(ID_btnUpdate, CNLS::GetString(_T("Update SwiftPic")), NULL, NULL, this);
	GetControl<CButtonCtrl*>(ID_btnUpdate)->SetSoft(true);
	AddUserPaintButton(ID_btnSettings, GetTooltip(ID_btnSettings, _T("Settings"), IDM_SETTINGS), &PaintIconBtn, NULL, &icons[4]);
	AddUserPaintButton(ID_btnShowInfo, GetTooltip(ID_btnShowInfo, _T("Display image (EXIF) information"), IDM_SHOW_FILEINFO), &PaintInfoBtn);
	if (CSettingsProvider::This().AllowFileDeletion()) {
		AddUserPaintButton(ID_btnDelete, GetTooltip(ID_btnDelete, _T("Delete image file"),
			GetDeleteCommand()), &PaintDeleteBtn);
	}
	AddUserPaintButton(ID_btnWindowMode, &WindowModeTooltip, &PaintWindowModeBtn, NULL, this);
	AddUserPaintButton(ID_btnMore, GetTooltip(ID_btnMore, _T("More commands and settings"), IDM_MORE_MENU), &PaintIconBtn, NULL, &icons[2]);

	AddToolbarItem(ID_btnThumbnails, 6);
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnPrev, 0);
	AddToolbarItem(ID_btnCounter, 5);
	AddToolbarItem(ID_btnNext, 0);
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnAnimation, 2);
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnZoomOut, 7);
	AddToolbarItem(ID_btnZoomValue, 8);
	AddToolbarItem(ID_btnZoomIn, 7);
	AddToolbarItem(ID_btnFitToScreen, 4);
	AddToolbarItem(ID_btnWindowMode, 6);
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnEdit, 1, CNLS::GetString(_T("Edit")));
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnShowInfo, 10);
	if (GetBtnDelete() != NULL) {
		AddToolbarItem(ID_btnDelete, 11);
	}
	AddToolbarItem(TOOLBAR_ITEM_SEPARATOR, 0);
	AddToolbarItem(ID_btnUpdate, 3);
	AddToolbarItem(ID_btnSettings, 0);
	AddToolbarItem(ID_btnMore, 0);
}

CString CNavigationPanel::GetToolbarText(EToolbarText eText) {
	return (m_pTextProvider == NULL) ? CString(_T("")) : m_pTextProvider(m_pTextContext, eText);
}

// Items that do not need an image
static bool IsWindowItem(int nID) {
	return nID == CNavigationPanel::ID_btnThumbnails || nID == CNavigationPanel::ID_btnUpdate || nID == CNavigationPanel::ID_btnSettings || nID == CNavigationPanel::ID_btnMore;
}

// Calculates the position of all items relative to the panel. If there is not enough space, the labels are removed first, then
// the items in descending order of their HideOrder value. All of the commands remain accessible in the menus.
void CNavigationPanel::LayoutModernToolbar() {
	int nBorder = (int)(TOOLBAR_BORDER * m_fDPIScale);
	int nGap = (int)(TOOLBAR_GAP * m_fDPIScale);
	int nSeparator = (int)(TOOLBAR_GAP_SEPARATOR * m_fDPIScale);
	m_nHeight = (int)(TOOLBAR_HEIGHT * m_fDPIScale);
	int nButtonSize = m_nHeight - 2 * nBorder;
	int nCounterWidth = TextWidth(CString(_T('0'), 2 * m_nCounterDigits) + _T(" / ")) + 2 * nBorder + (int)(MENU_ARROW_SIZE * m_fDPIScale);
	int nZoomWidth = TextWidth(_T("0000 %")) + 2 * nBorder + (int)(MENU_ARROW_SIZE * m_fDPIScale);

	bool bLabels = true;
	int nMaxHideOrder = INT_MAX;
	while (true) {
		int nX = nBorder;
		bool bPendingSeparator = false;
		bool bFirst = true;
		int nHighestShown = 0;
		int nLastSeparator = -1;
		for (size_t i = 0; i < m_items.size(); i++) {
			ToolbarItem& item = m_items[i];
			item.Shown = item.HideOrder < nMaxHideOrder && (item.ID != ID_btnAnimation || m_bHasAnimation) &&
				(item.ID != ID_btnThumbnails || m_bHasThumbnails) && (item.ID != ID_btnUpdate || !m_sUpdateText.IsEmpty()) &&
				(IsWindowItem(item.ID) ? (item.ID != ID_btnSettings || m_bStartPage) : !m_bStartPage);
			if (item.ID == TOOLBAR_ITEM_SEPARATOR) {
				item.Shown = false;
				bPendingSeparator = !bFirst;
				nLastSeparator = (int)i;
				continue;
			}
			if (!item.Shown) continue;
			nHighestShown = max(nHighestShown, item.HideOrder);
			if (bPendingSeparator) {
				m_items[nLastSeparator].Shown = true;
				m_items[nLastSeparator].Rect = CRect(CPoint(nX - nGap + nSeparator / 2, (m_nHeight - nButtonSize * 5 / 9) / 2), CSize(1, nButtonSize * 5 / 9));
				nX += nSeparator - nGap;
				bPendingSeparator = false;
			}
			int nItemWidth = nButtonSize;
			if (item.ID == ID_btnCounter) {
				nItemWidth = nCounterWidth;
			} else if (item.ID == ID_btnZoomValue) {
				nItemWidth = nZoomWidth;
			} else if (item.ID == ID_btnEdit) {
				nItemWidth = max(2 * nButtonSize, TextWidth(item.Label) + 2 * HelpersGUI::ScaleToScreen(22));
			} else if (item.ID == ID_btnUpdate) {
				item.Label = m_sUpdateText;
				nItemWidth = TextWidth(item.Label) + 2 * HelpersGUI::ScaleToScreen(12);
			} else if (bLabels && !item.Label.IsEmpty()) {
				nItemWidth += TextWidth(item.Label) + nBorder;
			}
			item.Rect = CRect(CPoint(nX, nBorder), CSize(nItemWidth, nButtonSize));
			nX += nItemWidth + nGap;
			bFirst = false;
		}
		m_nWidth = nX - nGap + nBorder;
		if (m_nWidth <= m_nMaxWidth || (!bLabels && nHighestShown == 0)) {
			break;
		}
		if (bLabels) {
			bLabels = false;
		} else {
			nMaxHideOrder = nHighestShown;
		}
	}
	if (m_bDocked && m_nMaxWidth != INT_MAX && m_nWidth < m_nMaxWidth) {
		AlignToBar(m_nWidth);
		m_nWidth = m_nMaxWidth;
	}

	for (size_t i = 0; i < m_items.size(); i++) {
		CButtonCtrl* pButton = GetControl<CButtonCtrl*>(m_items[i].ID);
		if (pButton != NULL) {
			pButton->SetShow(m_items[i].Shown, false);
			pButton->SetLabel((bLabels || m_items[i].ID == ID_btnEdit || m_items[i].ID == ID_btnUpdate) ? (LPCTSTR)m_items[i].Label : _T(""));
		}
	}
}

// The thumbnails are at the left, a new version and the menu are at the right end of the bar, the other items are centered if there is enough space
void CNavigationPanel::AlignToBar(int nUsedWidth) {
	int nFirst = -1, nLast = -1; // centered items
	for (size_t i = 0; i < m_items.size(); i++) {
		ToolbarItem& item = m_items[i];
		if (!item.Shown || item.ID == ID_btnThumbnails) continue;
		if (item.ID == ID_btnMore || item.ID == ID_btnUpdate || item.ID == ID_btnSettings) {
			item.Rect.OffsetRect(m_nMaxWidth - nUsedWidth, 0);
			continue;
		}
		if (item.ID != TOOLBAR_ITEM_SEPARATOR) {
			if (nFirst < 0) nFirst = (int)i;
			nLast = (int)i;
		}
	}
	if (nFirst < 0) {
		for (ToolbarItem& item : m_items) {
			if (item.ID == TOOLBAR_ITEM_SEPARATOR) item.Shown = false;
		}
		return;
	}
	int nWidth = m_items[nLast].Rect.right - m_items[nFirst].Rect.left;
	int nOffset = (m_nMaxWidth - nWidth) / 2 - m_items[nFirst].Rect.left;
	nOffset = max(0, min(m_nMaxWidth - nUsedWidth, nOffset));
	for (size_t i = 0; i < m_items.size(); i++) {
		if ((int)i >= nFirst && (int)i <= nLast) {
			m_items[i].Rect.OffsetRect(nOffset, 0);
		} else if (m_items[i].ID == TOOLBAR_ITEM_SEPARATOR) {
			m_items[i].Shown = false; // the items at the ends are already separated by the space
		}
	}
}

int CNavigationPanel::GetBarHeight() const {
	return (int)(TOOLBAR_HEIGHT * m_fDPIScale);
}

bool CNavigationPanel::SetDocked(bool bDocked) {
	if (bDocked == m_bDocked) {
		return false;
	}
	m_bDocked = bDocked;
	m_nWidth = 0; // new layout
	return true;
}

void CNavigationPanel::OnPaint(CDC & dc, const CPoint& offset) {
	CPanel::OnPaint(dc, offset);
	CRect panelRect = PanelRect();
	for (size_t i = 0; i < m_items.size(); i++) {
		if (!m_items[i].Shown) continue;
		CRect rect = m_items[i].Rect;
		rect.OffsetRect(panelRect.TopLeft());
		rect.OffsetRect(offset);
		if (m_items[i].ID == TOOLBAR_ITEM_SEPARATOR) {
			dc.FillSolidRect(&rect, UITheme::Colors().Border);
		}
	}
}

CRect CNavigationPanel::PanelRect() {
	// The space needed for the counter depends on the number of images in the folder
	CString sCounter = GetToolbarText(Text_Counter);
	int nDigits = max(3, sCounter.GetLength() - sCounter.ReverseFind(_T(' ')) - 1);
	bool bHasAnimation = !GetToolbarText(Text_Animation).IsEmpty();
	bool bHasThumbnails = !GetToolbarText(Text_Thumbnails).IsEmpty();
	CString sUpdateText = GetToolbarText(Text_Update);
	bool bStartPage = !GetToolbarText(Text_StartPage).IsEmpty();
	if (m_nWidth == 0 || bStartPage != m_bStartPage || nDigits != m_nCounterDigits || bHasAnimation != m_bHasAnimation || bHasThumbnails != m_bHasThumbnails || sUpdateText != m_sUpdateText) {
		m_sUpdateText = sUpdateText;
		m_nCounterDigits = nDigits;
		m_bHasAnimation = bHasAnimation;
		m_bHasThumbnails = bHasThumbnails;
		m_bStartPage = bStartPage;
		LayoutModernToolbar();
	}

	if (m_bDocked) {
		CRect areaRect = HelpersGUI::GetImageAreaRect(m_hWnd);
		m_clientRect = CRect(CPoint(0, areaRect.bottom), CSize(areaRect.right, m_nHeight));
		return m_clientRect;
	}

	CRect sliderRect = m_pImageProcPanel->PanelRect();
	m_clientRect = CRect(CPoint((sliderRect.right + sliderRect.left - m_nWidth)/2, 
		sliderRect.bottom - HelpersGUI::ScaleToScreen(26) - m_nHeight),
		CSize(m_nWidth, m_nHeight));
	return m_clientRect;
}

bool CNavigationPanel::AdjustMaximalWidth(int nMaxWidth) {
	if (nMaxWidth == m_nMaxWidth) {
		return false;
	}
	int nOldWidth = m_nWidth;
	m_nMaxWidth = nMaxWidth;
	m_nWidth = 0;
	RequestRepositioning();
	return m_nWidth != nOldWidth;
}

void CNavigationPanel::OnDPIScaleChanged() {
	SetScaledWidth(1.0f);
	m_nMaxWidth = INT_MAX;
}

void CNavigationPanel::RequestRepositioning() {
	RepositionAll();
}

void CNavigationPanel::RepositionAll() {
	m_clientRect = PanelRect();
	for (size_t i = 0; i < m_items.size(); i++) {
		CUICtrl* pControl = GetControl(m_items[i].ID);
		if (pControl != NULL) {
			CRect rect = m_items[i].Rect;
			rect.OffsetRect(m_clientRect.TopLeft());
			pControl->SetPosition(rect);
		}
	}
}

void CNavigationPanel::SetScaledWidth(float fScale) {
	m_fAdditionalScale = fScale;
	m_nWidth = 0;
	m_nHeight = (int)(NAV_PANEL_HEIGHT*m_fDPIScale*fScale);
	m_nBorder = (int)(NAV_PANEL_BORDER*m_fDPIScale*fScale);
	m_nGap = (int)(NAV_PANEL_GAP*m_fDPIScale*fScale);
}

void CNavigationPanel::PaintIconBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, *(UITheme::EIcon*)pContext, rect, dc.GetTextColor());
}

// Text followed by a small arrow, which shows that the button opens a menu
static void PaintTextWithArrow(CDC& dc, const CRect& rect, const CString& sText) {
	CSize textSize;
	dc.GetTextExtent(sText, sText.GetLength(), &textSize);
	int nArrow = HelpersGUI::ScaleToScreen(MENU_ARROW_SIZE);
	int nLeft = rect.left + (rect.Width() - textSize.cx - nArrow) / 2;
	CRect rectText(nLeft, rect.top, nLeft + textSize.cx, rect.bottom);
	dc.DrawText(sText, -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
	int nTop = rect.top + (rect.Height() - nArrow) / 2;
	UITheme::DrawIconInSquare(dc, UITheme::Icon_ChevronDown, CRect(CPoint(rectText.right + nArrow / 6, nTop), CSize(nArrow, nArrow)), UITheme::Colors().TextDim);
}

void CNavigationPanel::PaintZoomValueBtn(void* pContext, const CRect& rect, CDC& dc) {
	PaintTextWithArrow(dc, rect, ((CNavigationPanel*)pContext)->GetToolbarText(Text_Zoom));
}

void CNavigationPanel::PaintCounterBtn(void* pContext, const CRect& rect, CDC& dc) {
	PaintTextWithArrow(dc, rect, ((CNavigationPanel*)pContext)->GetToolbarText(Text_Counter));
}
void CNavigationPanel::PaintPrevBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Previous, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintNextBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Next, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintDeleteBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Delete, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintZoomFitToggleBtn(void* pContext, const CRect& rect, CDC& dc) {
	CNavigationPanel* pNavPanel = (CNavigationPanel*)pContext;
	UITheme::DrawIcon(dc, pNavPanel->m_isCurrentImageFitToScreen(pNavPanel->m_pDecisionMethodParam) ? UITheme::Icon_ActualSize : UITheme::Icon_Fit, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintWindowModeBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, *(((CNavigationPanel*)pContext)->m_pFullScreenMode) ? UITheme::Icon_ExitFullScreen : UITheme::Icon_FullScreen, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintAnimationBtn(void* pContext, const CRect& rect, CDC& dc) {
	bool bPaused = ((CNavigationPanel*)pContext)->GetToolbarText(Text_Animation) == _T("paused");
	UITheme::DrawIcon(dc, bPaused ? UITheme::Icon_Play : UITheme::Icon_Pause, rect, dc.GetTextColor());
}

void CNavigationPanel::PaintInfoBtn(void* pContext, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Info, rect, dc.GetTextColor());
}

static CString staticTooltip;

LPCTSTR CNavigationPanel::WindowModeTooltip(void* pContext) {
	CNavigationPanel* pNavPanel = (CNavigationPanel*)pContext;
	if (*(pNavPanel->m_pFullScreenMode)) {
		staticTooltip = pNavPanel->GetTooltip(pNavPanel->m_keyMap, _T("Window mode"), IDM_FULL_SCREEN_MODE);
	} else {
		staticTooltip = pNavPanel->GetTooltip(pNavPanel->m_keyMap, _T("Full screen mode"), IDM_FULL_SCREEN_MODE);
	}
	return staticTooltip;
}

LPCTSTR CNavigationPanel::AnimationTooltip(void* pContext) {
	CNavigationPanel* pNavPanel = (CNavigationPanel*)pContext;
	bool bPaused = pNavPanel->GetToolbarText(Text_Animation) == _T("paused");
	staticTooltip = pNavPanel->GetTooltip(pNavPanel->m_keyMap, bPaused ? _T("Play animation") : _T("Pause animation"), IDM_TOGGLE_ANIMATION);
	return staticTooltip;
}

LPCTSTR CNavigationPanel::ZoomFitToggleTooltip(void* pContext) {
	CNavigationPanel* pNavPanel = (CNavigationPanel*)pContext;
	if (pNavPanel->m_isCurrentImageFitToScreen(pNavPanel->m_pDecisionMethodParam)) {
		staticTooltip = pNavPanel->GetTooltip(pNavPanel->m_keyMap, _T("Actual size of image"), IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS);
	} else {
		staticTooltip = pNavPanel->GetTooltip(pNavPanel->m_keyMap, _T("Fit image to screen"), IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS);
	}
	return staticTooltip;
}