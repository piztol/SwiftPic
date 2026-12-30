#include "StdAfx.h"
#include "BottomAnchorPanel.h"
#include "HelpersGUI.h"

#define ANCHOR_HEIGHT 95

CRect CBottomAnchorPanel::PanelRect() {
	CRect clientRect = HelpersGUI::GetImageAreaRect(m_hWnd);
	return CRect(clientRect.left, clientRect.bottom - HelpersGUI::ScaleToScreen(ANCHOR_HEIGHT), clientRect.right, clientRect.bottom);
}
