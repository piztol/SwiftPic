#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "StartPanelCtl.h"
#include "SettingsProvider.h"
#include "HelpersGUI.h"
#include "KeyMap.h"
#include "UITheme.h"
#include "NLS.h"

static const int ICON_SIZE = 40;
static const int TITLE_HEIGHT = 28;
static const int BUTTON_HEIGHT = 36;
static const int HINT_HEIGHT = 20;
static const int GAP = 14;
static const int BUTTON_GAP = 10;
static const int BUTTON_PADDING = 18;
static const int CORNER_BUTTON_SIZE = 36;
static const int CORNER_MARGIN = 12;

static int Scale(int nPixels) {
	return HelpersGUI::ScaleToScreen(nPixels);
}

static COLORREF Mix(COLORREF color1, COLORREF color2, double dPart2) {
	auto Channel = [&](int n1, int n2) { return (int)(n1 + (n2 - n1) * dPart2 + 0.5); };
	return RGB(Channel(GetRValue(color1), GetRValue(color2)), Channel(GetGValue(color1), GetGValue(color2)), Channel(GetBValue(color1), GetBValue(color2)));
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CStartPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CStartPanel::CStartPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CMainDlg* pMainDlg) : CPanel(hWnd, pNotifyMouseCapture) {
	m_pMainDlg = pMainDlg;
	AddButton(ID_btnOpen, CNLS::GetString(_T("Open image...")));
	AddButton(ID_btnPaste, CNLS::GetString(_T("Paste")));
	GetBtnOpen()->SetPrimary(true);
}

int CStartPanel::GetButtonWidth() {
	return max(GetBtnOpen()->GetTextLabelWidth(), GetBtnPaste()->GetTextLabelWidth()) + 2 * Scale(BUTTON_PADDING);
}

CRect CStartPanel::PanelRect() {
	int nButtons = 2 * GetButtonWidth() + Scale(BUTTON_GAP);
	int nTitle = TextWidth(CNLS::GetString(_T("Drop an image here"))) * 3 / 2; // larger font
	CSize size(max(nTitle, nButtons) + 2 * Scale(8), Scale(ICON_SIZE) + Scale(TITLE_HEIGHT) + Scale(BUTTON_HEIGHT) + Scale(HINT_HEIGHT) + 3 * Scale(GAP));
	CPoint center = m_pMainDlg->ClientRect().CenterPoint();
	return CRect(CPoint(center.x - size.cx / 2, center.y - size.cy / 2), size);
}

void CStartPanel::RepositionAll() {
	CRect rect = PanelRect();
	int nWidth = GetButtonWidth(); // the same for both, the gap is in the middle below the text
	int nLeft = (rect.left + rect.right - 2 * nWidth - Scale(BUTTON_GAP)) / 2;
	int nTop = rect.top + Scale(ICON_SIZE) + Scale(TITLE_HEIGHT) + 2 * Scale(GAP);
	GetBtnOpen()->SetPosition(CRect(CPoint(nLeft, nTop), CSize(nWidth, Scale(BUTTON_HEIGHT))));
	GetBtnPaste()->SetPosition(CRect(CPoint(nLeft + nWidth + Scale(BUTTON_GAP), nTop), CSize(nWidth, Scale(BUTTON_HEIGHT))));
}

void CStartPanel::PaintBackground(CDC & dc, const CPoint& offset) {
	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	dc.FillSolidRect(&rect, CSettingsProvider::This().ColorBackground());
}

void CStartPanel::OnPaint(CDC & dc, const CPoint& offset) {
	// The buttons and texts are directly on the background around the image, which can have any color
	COLORREF backColor = CSettingsProvider::This().ColorBackground(), textColor = m_pMainDlg->GetErrorTextColor();
	GetBtnOpen()->SetBackground(backColor, textColor);
	GetBtnPaste()->SetBackground(backColor, textColor);
	CPanel::OnPaint(dc, offset);

	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	int nIcon = Scale(ICON_SIZE);
	UITheme::DrawIconInSquare(dc, UITheme::Icon_Image, CRect(CPoint((rect.left + rect.right - nIcon) / 2, rect.top), CSize(nIcon, nIcon)), Mix(backColor, textColor, 0.7));

	HelpersGUI::SelectDefaultGUIFont(dc);
	LOGFONT logFont;
	CFontHandle(dc.GetCurrentFont()).GetLogFont(&logFont);
	logFont.lfHeight = logFont.lfHeight * 5 / 4;
	CFont titleFont;
	titleFont.CreateFontIndirect(&logFont);
	dc.SetBkMode(TRANSPARENT);
	CRect rectText(rect.left, rect.top + nIcon + Scale(GAP), rect.right, rect.top + nIcon + Scale(GAP) + Scale(TITLE_HEIGHT));
	HFONT hOldFont = dc.SelectFont(titleFont);
	dc.SetTextColor(textColor);
	dc.DrawText(CNLS::GetString(_T("Drop an image here")), -1, &rectText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	dc.SelectFont(hOldFont);
	// each shortcut below its button
	dc.SetTextColor(Mix(backColor, textColor, 0.7));
	CButtonCtrl* buttons[] = { GetBtnOpen(), GetBtnPaste() };
	const int COMMANDS[] = { IDM_OPEN, IDM_PASTE };
	for (int i = 0; i < 2; i++) {
		CRect rectButton = buttons[i]->GetPosition();
		rectButton.OffsetRect(offset);
		rectText = CRect(rectButton.left, rect.bottom - Scale(HINT_HEIGHT), rectButton.right, rect.bottom);
		dc.DrawText(m_pMainDlg->GetKeyMap()->GetKeyStringForCommand(COMMANDS[i]), -1, &rectText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CStartPanelCtl
/////////////////////////////////////////////////////////////////////////////////////////////

CStartPanelCtl::CStartPanelCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_pPanel = m_pStartPanel = new CStartPanel(pMainDlg->m_hWnd, this, pMainDlg);
	m_pStartPanel->GetBtnOpen()->SetButtonPressedHandler(&CMainDlg::OnExecuteCommand, pMainDlg, IDM_OPEN);
	m_pStartPanel->GetBtnPaste()->SetButtonPressedHandler(&CMainDlg::OnExecuteCommand, pMainDlg, IDM_PASTE);
}

CStartPanelCtl::~CStartPanelCtl() {
	delete m_pStartPanel;
	m_pStartPanel = NULL;
}

bool CStartPanelCtl::IsVisible() {
	return m_pMainDlg->IsStartPage();
}

bool CStartPanelCtl::OnMouseMove(int nX, int nY) {
	if (!IsVisible()) {
		return false;
	}
	// The clipboard may have changed while another program was used
	if (m_pStartPanel->GetBtnPaste()->IsGrayed() != !::IsClipboardFormatAvailable(CF_DIB)) {
		::InvalidateRect(m_pMainDlg->GetHWND(), &PanelRect(), FALSE);
	}
	return CPanelController::OnMouseMove(nX, nY);
}

bool CStartPanelCtl::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	CPoint pt(nX, nY);
	if (eMouseEvent == MouseEvent_BtnDblClk && m_pMainDlg->ClientRect().PtInRect(pt)) {
		if (!m_pStartPanel->GetBtnOpen()->GetPosition().PtInRect(pt) && !m_pStartPanel->GetBtnPaste()->GetPosition().PtInRect(pt)) {
			m_pMainDlg->ExecuteCommand(IDM_OPEN);
		}
		return true;
	}
	return CPanelController::OnMouseLButton(eMouseEvent, nX, nY);
}

void CStartPanelCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	m_pStartPanel->GetBtnPaste()->SetGrayed(!::IsClipboardFormatAvailable(CF_DIB));
}

/////////////////////////////////////////////////////////////////////////////////////////////
// CStartSettingsPanel
/////////////////////////////////////////////////////////////////////////////////////////////

CStartSettingsPanel::CStartSettingsPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, CMainDlg* pMainDlg) : CPanel(hWnd, pNotifyMouseCapture) {
	m_pMainDlg = pMainDlg;
	CString sTooltip = CString(CNLS::GetString(_T("Settings"))) + _T(" (") + pMainDlg->GetKeyMap()->GetKeyStringForCommand(IDM_SETTINGS) + _T(")");
	AddUserPaintButton(ID_btnSettings, (LPCTSTR)sTooltip, &PaintSettingsBtn, &CMainDlg::OnExecuteCommand, NULL, pMainDlg, IDM_SETTINGS);
}

void CStartSettingsPanel::PaintSettingsBtn(void* /*pContext*/, const CRect& rect, CDC& dc) {
	UITheme::DrawIcon(dc, UITheme::Icon_Settings, rect, dc.GetTextColor());
}

CRect CStartSettingsPanel::PanelRect() {
	CRect rect = m_pMainDlg->ClientRect();
	int nSize = Scale(CORNER_BUTTON_SIZE), nMargin = Scale(CORNER_MARGIN);
	return CRect(CPoint(rect.right - nMargin - nSize, rect.bottom - nMargin - nSize), CSize(nSize, nSize));
}

void CStartSettingsPanel::RepositionAll() {
	GetControl(ID_btnSettings)->SetPosition(PanelRect());
}

void CStartSettingsPanel::PaintBackground(CDC & dc, const CPoint& offset) {
	CRect rect = PanelRect();
	rect.OffsetRect(offset);
	dc.FillSolidRect(&rect, CSettingsProvider::This().ColorBackground());
}

void CStartSettingsPanel::OnPaint(CDC & dc, const CPoint& offset) {
	GetControl<CButtonCtrl*>(ID_btnSettings)->SetBackground(CSettingsProvider::This().ColorBackground(), m_pMainDlg->GetErrorTextColor());
	CPanel::OnPaint(dc, offset);
}

CStartSettingsPanelCtl::CStartSettingsPanelCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_pPanel = new CStartSettingsPanel(pMainDlg->m_hWnd, this, pMainDlg);
	m_pPanel->GetTooltipMgr().EnableTooltips(true);
}

CStartSettingsPanelCtl::~CStartSettingsPanelCtl() {
	delete m_pPanel;
	m_pPanel = NULL;
}

bool CStartSettingsPanelCtl::IsVisible() {
	return m_pMainDlg->IsStartPage();
}
