#include "StdAfx.h"
#include "MultiMonitorSupport.h"
#include "SettingsProvider.h"
#include "HelpersGUI.h"

struct EnumMonitorParams {
	EnumMonitorParams(int nIndexMonitor) {
		IndexMonitor = nIndexMonitor;
		NumPixels = 0;
		Iterations = 0;
		rectMonitor = CRect(0, 0, 0, 0);
	}

	int Iterations;
	int IndexMonitor;
	int NumPixels;
	CRect rectMonitor;
};

static CRect defaultWindowRect = CRect(0, 0, 0, 0);

bool CMultiMonitorSupport::IsMultiMonitorSystem() {
	return ::GetSystemMetrics(SM_CMONITORS) > 1;
}

CRect CMultiMonitorSupport::GetVirtualDesktop() {
	return CRect(CPoint(::GetSystemMetrics(SM_XVIRTUALSCREEN), ::GetSystemMetrics(SM_YVIRTUALSCREEN)),
		CSize(::GetSystemMetrics(SM_CXVIRTUALSCREEN), ::GetSystemMetrics(SM_CYVIRTUALSCREEN)));
}

// Callback called during enumeration of monitors
static BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData) {
	MONITORINFO monitorInfo;
	monitorInfo.cbSize = sizeof(MONITORINFO);
	EnumMonitorParams* pParams = (EnumMonitorParams*) dwData;
	if (pParams->IndexMonitor == -1) {
		// Use the monitor with largest number of pixels
		int nNumPixels = (lprcMonitor->right - lprcMonitor->left)*(lprcMonitor->bottom - lprcMonitor->top);
		if (nNumPixels > pParams->NumPixels) {
			pParams->NumPixels = nNumPixels;
			pParams->rectMonitor = CRect(lprcMonitor);
		} else if (nNumPixels == pParams->NumPixels) {
			// if same size take primary
			::GetMonitorInfo(hMonitor, &monitorInfo);
			if (monitorInfo.dwFlags & MONITORINFOF_PRIMARY) {
				pParams->rectMonitor = CRect(lprcMonitor);
			}
		}
	} else {
		::GetMonitorInfo(hMonitor, &monitorInfo);
		if (pParams->IndexMonitor == 0) {
			// take primary monitor
			if (monitorInfo.dwFlags & MONITORINFOF_PRIMARY) {
				pParams->rectMonitor = CRect(lprcMonitor);
				return FALSE;
			}
		} else {
			// take the i-th non primary monitor
			if (!(monitorInfo.dwFlags & MONITORINFOF_PRIMARY)) {
				pParams->Iterations += 1;
				if (pParams->IndexMonitor == pParams->Iterations) {
					pParams->rectMonitor = CRect(lprcMonitor);
					return FALSE;
				}
			}
		}
	}
	return TRUE;
}

CRect CMultiMonitorSupport::GetMonitorRect(int nIndex) {
	if (!CMultiMonitorSupport::IsMultiMonitorSystem()) {
		return CRect(0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN));
	}
	EnumMonitorParams params(nIndex);
	::EnumDisplayMonitors(NULL, NULL, &MonitorEnumProc, (LPARAM) &params);
	if (params.rectMonitor.Width() == 0) {
		return CRect(0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN));
	} else {
		return params.rectMonitor;
	}
}

CRect CMultiMonitorSupport::GetMonitorRect(HWND hWnd) {
	HMONITOR hMonitor = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO monitorInfo;
	monitorInfo.cbSize = sizeof(MONITORINFO);
	::GetMonitorInfo(hMonitor, &monitorInfo);
	return CRect(monitorInfo.rcMonitor);
}

CRect CMultiMonitorSupport::GetWorkingRect(HWND hWnd) {
	HMONITOR hMonitor = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO monitorInfo;
	monitorInfo.cbSize = sizeof(MONITORINFO);
	::GetMonitorInfo(hMonitor, &monitorInfo);
	return CRect(monitorInfo.rcWork);
}

CRect CMultiMonitorSupport::GetDefaultWindowRect() {
	CSettingsProvider& settings = CSettingsProvider::This();
	CRect windowRect = !defaultWindowRect.IsRectEmpty() ? defaultWindowRect : settings.StickyWindowSize() ? settings.StickyWindowRect() : settings.DefaultWindowRect();
	CRect rectAllScreens = CMultiMonitorSupport::GetVirtualDesktop();
	if (windowRect.IsRectEmpty() || !rectAllScreens.IntersectRect(&rectAllScreens, &windowRect)) {
		// Two thirds of the space without the task bar in both directions, monitors can have any aspect ratio.
		// On small monitors the window is larger so that all buttons are visible.
		CRect workRect = CMultiMonitorSupport::GetMonitorRect(settings.DisplayMonitor());
		MONITORINFO monitorInfo;
		monitorInfo.cbSize = sizeof(MONITORINFO);
		if (::GetMonitorInfo(::MonitorFromRect(&workRect, MONITOR_DEFAULTTOPRIMARY), &monitorInfo)) {
			workRect = CRect(monitorInfo.rcWork);
		}
		int nWidth = min(workRect.Width(), max(workRect.Width() * 2 / 3, HelpersGUI::ScaleToScreen(1000)));
		int nHeight = min(workRect.Height(), max(workRect.Height() * 2 / 3, HelpersGUI::ScaleToScreen(720)));
		// Not wider than usual on ultra-wide monitors
		nWidth = min(nWidth, max(nHeight * 16 / 9, HelpersGUI::ScaleToScreen(1000)));
		windowRect = CRect(CPoint(workRect.left + (workRect.Width() - nWidth) / 2, workRect.top + (workRect.Height() - nHeight) / 2), CSize(nWidth, nHeight));
	}
	return windowRect;
}

void CMultiMonitorSupport::SetDefaultWindowRect(CRect rect) {
	defaultWindowRect = rect;
}

CRect CMultiMonitorSupport::GetDefaultClientRectInWindowMode() {
	CRect wndRect = CMultiMonitorSupport::GetDefaultWindowRect();
	CSize borderSize = Helpers::GetTotalBorderSize();
	return CRect(0, 0, wndRect.Width() - borderSize.cx, wndRect.Height() - borderSize.cy);
}
