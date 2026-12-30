#pragma once

#include "Panel.h"

// Invisible area at the bottom of the window. The toolbar and other panels are positioned relative to it.
class CBottomAnchorPanel : public CPanel {
public:
	CBottomAnchorPanel(HWND hWnd) : CPanel(hWnd, NULL) {}

	virtual CRect PanelRect();
	virtual void RequestRepositioning() {}

protected:
	virtual void RepositionAll() {}
};
