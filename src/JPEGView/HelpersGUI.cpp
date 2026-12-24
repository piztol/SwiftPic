#include "StdAfx.h"
#include "resource.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include "ProcessParams.h"
#include "KeyMap.h"
#include "SettingsProvider.h"
#include "UITheme.h"

// Creates a font from a description:
// "Font face" fontSizePoints [bold]
// Returns NULL if default font shall be used
static HFONT CreateFontFromDescription(HDC dc, LPCTSTR sDescription)
{
	CString sIniDesc(sDescription);
	sIniDesc.TrimLeft(); sIniDesc.TrimRight();

	CString sFontName;
	float fFontSize = 9.0f;
	bool isBold = false;
	if (sIniDesc.CompareNoCase(_T("default")) != 0) {
		if (sIniDesc.Find(_T(' ')) == -1) {
			sIniDesc.TrimLeft(_T('"')); sIniDesc.TrimRight(_T('"'));
			sFontName = sIniDesc;
		} else {
			TCHAR delimiter = (sIniDesc.GetAt(0) == _T('"')) ? _T('"') : _T(' ');
			sIniDesc.TrimLeft(_T('"'));
			if (delimiter != _T('"') && sIniDesc.FindOneOf(_T("0123456789")) == -1) {
				sFontName = sIniDesc;
			} else {
				int indexEndOfFilename = sIniDesc.Find(delimiter);
				if (indexEndOfFilename < 0) {
					sFontName = sIniDesc;
				} else {
					sFontName =  sIniDesc.Left(indexEndOfFilename);
					sIniDesc = sIniDesc.Mid(indexEndOfFilename + 1);
					fFontSize = (float)_ttof(sIniDesc);
					if (fFontSize <= 0.0)
						fFontSize = 9.0;
					fFontSize = max(7.0f, min(30.0f, fFontSize));
					isBold = sIniDesc.Find(_T("bold")) != -1;
				}
			}
		}
	}

	if (sFontName.IsEmpty())
		return (HFONT)NULL;

	int nHeight = - (int)(0.5f + fFontSize * 10 * HelpersGUI::GetPointSizeScaling(dc) * ::GetDeviceCaps(dc, LOGPIXELSY) / 720);
	return ::CreateFont(nHeight, 0, 0, 0, isBold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_OUTLINE_PRECIS,
			CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, VARIABLE_PITCH, sFontName);
}

namespace HelpersGUI {

	float ScreenScaling = -1.0f;

	HFONT DefaultGUIFont = NULL;
	HFONT SystemFont = NULL;
	HFONT DefaultFileNameFont = NULL;
	HFONT ScaledStockFont = NULL; // only used if the screen is not scaled as the system

static CRect s_dockedInsets(0, 0, 0, 0);
static CSize s_requestedDockedSize(0, 0);

void SetDockedInsets(const CRect& currentInsets, CSize requestedSize) {
	s_dockedInsets = currentInsets;
	s_requestedDockedSize = requestedSize;
}

CSize GetRequestedDockedSize() {
	return s_requestedDockedSize;
}

CRect GetImageAreaRect(HWND hMainWnd) {
	CRect rect;
	::GetClientRect(hMainWnd, &rect);
	rect.left += s_dockedInsets.left;
	rect.top += s_dockedInsets.top;
	rect.right = max(rect.left, rect.right - s_dockedInsets.right);
	rect.bottom = max(rect.top, rect.bottom - s_dockedInsets.bottom);
	return rect;
}

	int ScaleToScreen(int value)
	{
		return (int)(value * ScreenScaling + 0.5f);
	}

	static FARPROC GetUser32Proc(LPCSTR sName) {
		return ::GetProcAddress(::GetModuleHandle(_T("user32.dll")), sName);
	}

	float GetScalingOfWindow(HWND hWnd) {
		typedef UINT(WINAPI* GetDpiForWindowProc)(HWND);
		static GetDpiForWindowProc pGetDpiForWindow = (GetDpiForWindowProc)(void*)GetUser32Proc("GetDpiForWindow");
		UINT nDPI = (pGetDpiForWindow == NULL) ? 0 : pGetDpiForWindow(hWnd);
		if (nDPI == 0) {
			CClientDC dc(hWnd);
			nDPI = dc.GetDeviceCaps(LOGPIXELSX);
		}
		return nDPI / 96.0f;
	}

	void SetScreenScaling(float fScaling) {
		if (fScaling == ScreenScaling) {
			return;
		}
		ScreenScaling = fScaling;
		HFONT* fonts[] = { &DefaultGUIFont, &SystemFont, &DefaultFileNameFont, &ScaledStockFont };
		for (int i = 0; i < 4; i++) {
			if (*fonts[i] != NULL) {
				::DeleteObject(*fonts[i]); // has no effect for stock fonts
				*fonts[i] = NULL;
			}
		}
	}

	float GetPointSizeScaling(HDC dc) {
		return (ScreenScaling <= 0) ? 1.0f : ScreenScaling * 96 / ::GetDeviceCaps(dc, LOGPIXELSY);
	}

	HFONT GetStockGUIFont(HDC dc) {
		HFONT hStockFont = (HFONT)::GetStockObject(DEFAULT_GUI_FONT);
		float fScaling = GetPointSizeScaling(dc); // the size of the stock font only depends on the scaling of the system
		if (fabs(fScaling - 1.0f) < 0.01f) {
			return hStockFont;
		}
		LOGFONT logFont{ 0 };
		if (ScaledStockFont == NULL && ::GetObject(hStockFont, sizeof(logFont), &logFont) != 0) {
			logFont.lfHeight = Helpers::RoundToInt(logFont.lfHeight * fScaling);
			logFont.lfWidth = 0;
			ScaledStockFont = ::CreateFontIndirect(&logFont);
		}
		return (ScaledStockFont != NULL) ? ScaledStockFont : hStockFont;
	}

	int GetSystemMetricsForScreen(int nIndex) {
		typedef int(WINAPI* GetSystemMetricsForDpiProc)(int, UINT);
		static GetSystemMetricsForDpiProc pMetricsForDpi = (GetSystemMetricsForDpiProc)(void*)GetUser32Proc("GetSystemMetricsForDpi");
		return (pMetricsForDpi == NULL || ScreenScaling <= 0) ? ::GetSystemMetrics(nIndex) : pMetricsForDpi(nIndex, (UINT)(ScreenScaling * 96 + 0.5f));
	}

	void DisableDialogScaling(HWND hDialog) {
		const int DISABLE_ALL = 1; // DDC_DISABLE_ALL
		typedef BOOL(WINAPI* SetDialogDpiChangeBehaviorProc)(HWND, int, int);
		static SetDialogDpiChangeBehaviorProc pSetBehavior = (SetDialogDpiChangeBehaviorProc)(void*)GetUser32Proc("SetDialogDpiChangeBehavior");
		if (pSetBehavior != NULL) {
			pSetBehavior(hDialog, DISABLE_ALL, DISABLE_ALL);
		}
	}

	HFONT CreateBoldFontOfSelectedFont(CDC & dc) {
		TCHAR buff[LF_FACESIZE];
		if (::GetTextFace(dc, LF_FACESIZE, buff) != 0) {
			TEXTMETRIC textMetrics;
			::GetTextMetrics(dc, &textMetrics);
			LOGFONT logFont{ 0 };
			logFont.lfHeight = textMetrics.tmHeight;
			logFont.lfWeight = FW_BOLD;
			_tcsncpy_s(logFont.lfFaceName, LF_FACESIZE, buff, LF_FACESIZE);  
			return ::CreateFontIndirect(&logFont);
		}
		return NULL;
	}

	// With the default character set and a UTF-8 or East Asian system code page, Windows breaks lines within Cyrillic words
	// and before umlauts. Only Chinese and Japanese texts need these breaks.
	static void SetCharsetForLineBreaks(NONCLIENTMETRICS& metrics) {
		if (CNLS::GetString(_T("Cancel"))[0] < 0x2E80) {
			metrics.lfMessageFont.lfCharSet = ANSI_CHARSET;
			metrics.lfMenuFont.lfCharSet = ANSI_CHARSET;
		}
	}

	bool GetNonClientMetricsForScreen(NONCLIENTMETRICS& metrics) {
		metrics.cbSize = sizeof(metrics);
		// The function for a given DPI value exists since Windows 10 version 1607, older versions have one scaling for all screens
		typedef BOOL(WINAPI* SystemParametersInfoForDpiProc)(UINT, UINT, PVOID, UINT, UINT);
		static SystemParametersInfoForDpiProc pInfoForDpi = (SystemParametersInfoForDpiProc)(void*)GetUser32Proc("SystemParametersInfoForDpi");
		if (pInfoForDpi != NULL && ScreenScaling > 0 &&
			pInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, (UINT)(ScreenScaling * 96 + 0.5f))) {
			SetCharsetForLineBreaks(metrics);
			return true;
		}
		if (!::SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
			return false;
		}
		SetCharsetForLineBreaks(metrics);
		return true;
	}

	void SelectDefaultGUIFont(HDC dc) {
		if (DefaultGUIFont == NULL) {
			DefaultGUIFont = CreateFontFromDescription(dc, CSettingsProvider::This().DefaultGUIFont());
			if (DefaultGUIFont == NULL) {
				// Font used by Windows for messages, e.g. Segoe UI or Microsoft YaHei UI
				NONCLIENTMETRICS metrics{ 0 };
				if (GetNonClientMetricsForScreen(metrics)) {
					DefaultGUIFont = ::CreateFontIndirect(&metrics.lfMessageFont);
				}
			}
			if (DefaultGUIFont == NULL) {
				::SelectObject(dc, GetStockGUIFont(dc)); // not owned by DefaultGUIFont
				return;
			}
		}
		::SelectObject(dc, DefaultGUIFont);
	}

	void SelectDefaultSystemFont(HDC dc) {
		if (SystemFont == NULL) {
			SystemFont = CreateFontFromDescription(dc, _T("\"Arial\" 12.0 bold"));
		}
		::SelectObject(dc, SystemFont);
	}

	void SelectDefaultFileNameFont(HDC dc) {
		if (DefaultFileNameFont == NULL) {
			DefaultFileNameFont = CreateFontFromDescription(dc, CSettingsProvider::This().FileNameFont());
			if (DefaultFileNameFont == NULL)
				DefaultFileNameFont = CreateFontFromDescription(dc, _T("\"Arial\" 10.0 bold"));
		}
		::SelectObject(dc, DefaultFileNameFont);
	}

	void TranslateMenuStrings(HMENU hMenu, CKeyMap* pKeyMap) {
		int nMenuItemCount = ::GetMenuItemCount(hMenu);
		for (int i = 0; i < nMenuItemCount; i++) {
			const int TEXT_BUFF_LEN = 128;
			TCHAR menuText[TEXT_BUFF_LEN];
			::GetMenuString(hMenu, i, (LPTSTR)&menuText, TEXT_BUFF_LEN, MF_BYPOSITION);
			menuText[TEXT_BUFF_LEN-1] = 0;
			TCHAR* pTab = _tcschr(menuText, _T('\t'));
			if (pTab != NULL) {
				*pTab = 0;
				pTab++;
			}
			CString sKeyDesc;
			if (pKeyMap != NULL) {
				int nMenuItemId = ::GetMenuItemID(hMenu, i);
				sKeyDesc = pKeyMap->GetKeyStringForCommand(nMenuItemId);
			}
			CString sNewMenuText = CNLS::GetString(menuText);
			if (sNewMenuText != menuText || !sKeyDesc.IsEmpty() || pTab != NULL) {
				if (pTab != NULL && pTab[0] != 0) {
					sNewMenuText += _T('\t');
					if (pTab[0] == _T('0') && pTab[1] == _T('x')) {
						// These hexadecimal mappings force to use the shortcut for the given command id
						// when the menu item command id has no shortcut of its own.
						int nCommand;
						_stscanf(pTab, _T("%x"), &nCommand);
						if (nCommand == 0xFFFF) {
							// Exit JPEGView is special
							CString shortCutExit = pKeyMap->GetKeyStringForCommand(0xFF);
							if (shortCutExit.IsEmpty()) {
								shortCutExit = pKeyMap->GetKeyStringForCommand(IDM_EXIT);
							}
							sNewMenuText += shortCutExit;
						} else {
							sNewMenuText += sKeyDesc.IsEmpty() ? pKeyMap->GetKeyStringForCommand(nCommand) : sKeyDesc;
						}
					} else {
						// if the text after the \t is not a hex code, append it translated
						sNewMenuText += CNLS::GetString(pTab);
					}
				} else if (!sKeyDesc.IsEmpty()) {
					sNewMenuText += _T('\t');
					sNewMenuText += sKeyDesc;
				}
				MENUITEMINFO menuInfo{ 0 };
				menuInfo.cbSize = sizeof(MENUITEMINFO);
				menuInfo.fMask = MIIM_STRING;
				menuInfo.dwTypeData = (LPTSTR)(LPCTSTR)sNewMenuText;
				::SetMenuItemInfo(hMenu, i, TRUE, &menuInfo);
			}

			HMENU hSubMenu = ::GetSubMenu(hMenu, i);
			if (hSubMenu != NULL) {
				TranslateMenuStrings(hSubMenu, pKeyMap);
			}
		}
	}

	void DrawTextBordered(CDC& dc, LPCTSTR sText, const CRect& rect, UINT nFormat) {
		// Text on a small panel
		int nPadX = ScaleToScreen(8), nPadY = ScaleToScreen(4);
		CRect rectText(0, 0, max(1, rect.Width() - 3 * nPadX), rect.Height());
		dc.DrawText(sText, -1, &rectText, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
		CSize size(min(rectText.Width(), rect.Width() - 3 * nPadX), rectText.Height());
		if (size.cx <= 0) return;
		CRect rectBox(CPoint(rect.left + nPadX / 2, rect.top + nPadX / 2), CSize(size.cx + 2 * nPadX, size.cy + 2 * nPadY));
		if (nFormat & DT_RIGHT) {
			rectBox.OffsetRect(rect.right - nPadX / 2 - rectBox.right, 0);
		}
		UITheme::FillRoundRect(dc, rectBox, (float)ScaleToScreen(6), UITheme::Colors().Panel, UITheme::Colors().Border);
		rectBox.DeflateRect(nPadX, 0);
		COLORREF oldTextColor = dc.SetTextColor(UITheme::Colors().Text);
		int nOldMode = dc.SetBkMode(TRANSPARENT);
		dc.DrawText(sText, -1, &rectBox, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
		dc.SetBkMode(nOldMode);
		dc.SetTextColor(oldTextColor);
		return;
	}

	void DrawRectangle(CDC & dc, const CRect& rect) {
		dc.Rectangle(rect);
		if (HelpersGUI::ScreenScaling >= 2) {
			CRect copy(rect);
			copy.DeflateRect(1, 1);
			dc.Rectangle(copy);
		}
	}

	CPoint DrawDIB32bppWithBlackBorders(CDC& dc, BITMAPINFO& bmInfo, void* pDIBData, HBRUSH backBrush, const CRect& targetArea, CSize dibSize, CPoint offset) {
		memset(&bmInfo, 0, sizeof(BITMAPINFO));
		bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmInfo.bmiHeader.biWidth = dibSize.cx;
		bmInfo.bmiHeader.biHeight = -dibSize.cy;
		bmInfo.bmiHeader.biPlanes = 1;
		bmInfo.bmiHeader.biBitCount = 32;
		bmInfo.bmiHeader.biCompression = BI_RGB;
		int xDest = targetArea.left + (targetArea.Width() - dibSize.cx) / 2 + offset.x;
		int yDest = targetArea.top + (targetArea.Height() - dibSize.cy) / 2 + offset.y;

		// remaining client area is painted black
		if (xDest > targetArea.left) {
			CRect r(targetArea.left, targetArea.top, xDest, targetArea.bottom);
			dc.FillRect(&r, backBrush);
		}
		if (xDest + dibSize.cx < targetArea.right) {
			CRect r(xDest + dibSize.cx, targetArea.top, targetArea.right, targetArea.bottom);
			dc.FillRect(&r, backBrush);
		}
		if (yDest > targetArea.top) {
			CRect r(xDest, targetArea.top, xDest + dibSize.cx, yDest);
			dc.FillRect(&r, backBrush);
		}
		if (yDest + dibSize.cy < targetArea.bottom) {
			CRect r(xDest, yDest + dibSize.cy, xDest + dibSize.cx, targetArea.bottom);
			dc.FillRect(&r, backBrush);
		}

		dc.SetDIBitsToDevice(xDest, yDest, dibSize.cx, dibSize.cy, 0, 0, 0, dibSize.cy, pDIBData, 
			&bmInfo, DIB_RGB_COLORS);

		return CPoint(xDest, yDest);
	}

	void DisableInputMethod(HWND hWnd) {
		typedef HANDLE (WINAPI *ImmAssociateContextFn)(HWND, HANDLE);
		static ImmAssociateContextFn pImmAssociateContext = (ImmAssociateContextFn)(void*)::GetProcAddress(::LoadLibrary(_T("imm32.dll")), "ImmAssociateContext");
		if (pImmAssociateContext != NULL) {
			pImmAssociateContext(hWnd, NULL);
		}
	}

	void DrawImageLoadErrorText(CDC& dc, const CRect& clientRect, LPCTSTR sFailedFileName, int nFileLoadError, int nLoadErrorDetail) {
		bool bOutOfMemory = nLoadErrorDetail & FileLoad_OutOfMemory;
		bool bExceptionError = nLoadErrorDetail & FileLoad_ExceptionError;

		const int BUF_LEN = 512;
		TCHAR buff[BUF_LEN];
		buff[0] = 0;
		CRect rectText(clientRect.left, clientRect.CenterPoint().y - HelpersGUI::ScaleToScreen(40), clientRect.right, clientRect.bottom);
		switch (nFileLoadError) {
			case FileLoad_PasteFromClipboardFailed:
				_tcsncpy_s(buff, BUF_LEN, CNLS::GetString(_T("Pasting image from clipboard failed!")), BUF_LEN);
				break;
			case FileLoad_LoadError:
				_stprintf_s(buff, BUF_LEN, CNLS::GetString(_T("The file '%s' could not be read!")), sFailedFileName);
				break;
			case FileLoad_SlideShowListInvalid:
				_stprintf_s(buff, BUF_LEN, CNLS::GetString(_T("The file '%s' does not contain a list of file names!")), sFailedFileName);
				break;
			case FileLoad_NoFilesInDirectory:
				_stprintf_s(buff, BUF_LEN, CNLS::GetString(_T("The directory '%s' does not contain any image files!")), sFailedFileName);
				break;
			default:
				return;
		}
		if (bOutOfMemory) {
			_tcscat_s(buff, BUF_LEN, _T("\n"));
			_tcscat_s(buff, BUF_LEN, CString(CNLS::GetString(_T("Reason:"))) + _T(" ") + CNLS::GetString(_T("Not enough memory available")));
		} else if (nFileLoadError == FileLoad_LoadError) {
			LPCTSTR sEnding = _tcsrchr(sFailedFileName, _T('.'));
			if (sEnding != NULL) {
				sEnding += 1;
				if (_tcsicmp(sEnding, _T("JXL")) == 0 ||
					_tcsicmp(sEnding, _T("HEIF")) == 0 ||
					_tcsicmp(sEnding, _T("HEIC")) == 0 ||
					_tcsicmp(sEnding, _T("AVIF")) == 0) {

					if (bExceptionError) {
						_tcscat_s(buff, BUF_LEN, _T("\n"));
						_tcscat_s(buff, BUF_LEN, CNLS::GetString(_T("Decoding this format requires the Microsoft Visual C++ Redistributable.")));
					}
				}
			}
		}
		dc.DrawText(buff, -1, &rectText, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
	}

	bool SetMenuTextById(HMENU hMenu, int nMenuId, CString sText) {
		// While ModifyMenu works... it destroys and recreates menu, so it wouldn't preserve any existing properties like disabled or checked...
		// https://stackoverflow.com/questions/6834541/problems-with-cmenumodifymenu
		// ::ModifyMenu(hMenuCropMode, IDM_CROPMODE_5_4, MF_CHECKED | MF_STRING, 0, _T("Test AR")) ... you would have to re-set all the previous properties

		MENUITEMINFO itemInfo{ 0 };
		itemInfo.cbSize = sizeof(MENUITEMINFO);
		itemInfo.fMask = MIIM_STRING;
		itemInfo.dwTypeData = (LPTSTR)(LPCTSTR)sText;
		itemInfo.cch = sText.GetLength();
		return ::SetMenuItemInfo(hMenu, nMenuId, FALSE, &itemInfo);
	}
}