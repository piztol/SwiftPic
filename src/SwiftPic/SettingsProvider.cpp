#include "StdAfx.h"
#include "SettingsProvider.h"
#include "SettingsItems.h"
#include "NLS.h"
#include "UITheme.h"
#include <shlobj.h>

// Section of the file with the settings, only used if it contains the key Portable
static LPCTSTR PORTABLE_SECTION = _T("Settings");
static LPCTSTR KEY_PORTABLE = _T("Portable");

static LPCTSTR KEY_STICKY_WINDOW_RECT = _T("StickyWindowRect");
static LPCTSTR KEY_FULL_SCREEN = _T("ShowFullScreen");

CSettingsProvider* CSettingsProvider::sm_instance;

CSettingsProvider& CSettingsProvider::This() {
	if (sm_instance == NULL) {
		sm_instance = new CSettingsProvider();
	}
	return *sm_instance;
}

CSettingsProvider::CSettingsProvider(void) {
	// parse command line to find the process startup path
	LPTSTR pCmdLine = ::GetCommandLine();
	LPTSTR pStart = pCmdLine;
	bool bQuot = false;
	if (pCmdLine[0] == _T('"')) {
		pStart++;
		bQuot = true;
	}
	LPTSTR pEnd = pStart;
	int nLastIdx = -1;
	int nIdx = 0;
	while (((bQuot && *pEnd != _T('"')) || (!bQuot && *pEnd != _T(' '))) && *pEnd != 0) {
		if (*pEnd == _T('\\')) {
			nLastIdx = nIdx;
		}
		pEnd++;
		nIdx++;
	}

	if (nIdx > 0 && nLastIdx > 0) {
		m_sEXEPath = CString(pStart, nLastIdx+1);
	} else {
		m_sEXEPath = _T(".\\");
	}

	// The parent key is also used to register the file types, it can exist without any settings
	m_sRegistryKey = CString(_T("Software\\")) + Helpers::SettingsName() + _T("\\Settings");
	TCHAR sFile[MAX_PATH];
	DWORD nLen = ::GetModuleFileName(NULL, sFile, MAX_PATH);
	if (nLen > 0 && nLen < MAX_PATH) {
		m_sPortableFile = CString(sFile);
		m_sPortableFile = m_sPortableFile.Left(m_sPortableFile.ReverseFind(_T('\\')) + 1) + Helpers::SettingsName() + _T(".ini");
	}
	if (!HasPortableFile()) ImportOldSettings();
	ReadSettings();

	m_eCPUAlgorithm = Helpers::ProbeCPU();
	m_nNumCores = min(4, Helpers::NumCoresPerPhysicalProc());
	m_sFileEndingsRAW = _T("*.pef;*.dng;*.crw;*.nef;*.cr2;*.mrw;*.rw2;*.orf;*.x3f;*.arw;*.kdc;*.nrw;*.dcr;*.sr2;*.raf;*.kc2;*.erf;*.3fr;*.raw;*.mef;*.mos;*.mdc;*.cr3");

}

float* CSettingsProvider::ColorCorrectionAmounts() {
	static float AMOUNTS[6] = { 0.2f, 0.1f, 0.35f, 0.1f, 0.3f, 0.15f }; // red, green, blue, cyan, magenta, yellow
	return AMOUNTS;
}

CImageProcessingParams CSettingsProvider::LandscapeModeParams(const CImageProcessingParams& templParams) {
	return CImageProcessingParams(templParams.Contrast, templParams.Gamma, templParams.Saturation, templParams.Sharpen,
		templParams.ColorCorrectionFactor, 0.5, // contrast correction
		1.0, 0.75, 0.4, // lighten shadows, darken highlights, deep shadows
		templParams.CyanRed, templParams.MagentaGreen, templParams.YellowBlue);
}

static const COLORREF DEFAULT_BACKGROUND = RGB(64, 64, 64);

COLORREF CSettingsProvider::ColorImageBackground() {
	return (m_colorBackground == DEFAULT_BACKGROUND) ? 0 : m_colorBackground;
}

// The default values must be the same as in SettingsItems.cpp
void CSettingsProvider::ReadSettings() {
	m_bPortable = HasPortableFile();
	m_sLanguage = GetString(_T("Language"), _T("auto"));
	m_sUITheme = GetString(_T("UITheme"), _T("auto"));
	m_bSingleInstance = GetBool(_T("SingleInstance"), false);
	// Value of the last use, offered in the menu
	m_nSlideshowSeconds = min(60, max(1, _ttoi(GetString(_T("SlideshowSeconds"), _T("3")))));
	CString sEffect = GetString(_T("SlideshowTransition"), _T("Blend"));
	m_eTransitionEffect = (sEffect.CompareNoCase(_T("None")) == 0) ? Helpers::TE_None :
		(sEffect.CompareNoCase(_T("Slide")) == 0) ? Helpers::TE_Slide : Helpers::TE_Blend;
	m_bShowThumbnails = GetBool(_T("ShowThumbnails"), false);
	m_nThumbnailColumns = min(8, max(1, _ttoi(GetString(_T("ThumbnailColumns"), _T("1")))));
	m_dSharpen = min(max(_tstof(GetString(_T("Sharpen"), _T("0.1"))), 0.0), 0.5);
	m_bShowInfoLine = GetBool(_T("ShowInfoLine"), false);
	m_bIsSortedAscending = GetBool(_T("FileSortAscending"), true);
	m_bNavigateMouseWheel = GetBool(_T("NavigateWithMouseWheel"), false);

	CString sColor = GetString(_T("BackgroundColor"), _T("64 64 64"));
	int nRed, nGreen, nBlue;
	bool bValidColor = _stscanf(sColor, _T(" %d %d %d"), &nRed, &nGreen, &nBlue) == 3;
	m_colorBackground = bValidColor ? RGB(nRed, nGreen, nBlue) : DEFAULT_BACKGROUND;

	CString sSorting = GetString(_T("FileDisplayOrder"), _T(""));
	m_eSorting = (sSorting.CompareNoCase(_T("LastModDate")) == 0) ? Helpers::FS_LastModTime :
		(sSorting.CompareNoCase(_T("Random")) == 0) ? Helpers::FS_Random :
		(sSorting.CompareNoCase(_T("FileSize")) == 0) ? Helpers::FS_FileSize : Helpers::FS_FileName;

	CString sZoom = GetString(_T("AutoZoomMode"), _T(""));
	m_eAutoZoomMode = (sZoom.CompareNoCase(_T("Fit")) == 0) ? Helpers::ZM_FitToScreen :
		Helpers::ZM_FitToScreenNoZoom;

	if (!GetString(KEY_FULL_SCREEN, _T("")).IsEmpty()) {
		// up to version 1.7 a setting of its own
		if (GetBool(KEY_FULL_SCREEN, false)) ChangeSetting(_T("DefaultWindowRect"), _T("full"));
		ChangeSetting(KEY_FULL_SCREEN, NULL);
	}
	CString sWindow = GetString(_T("DefaultWindowRect"), _T("image"));
	m_bShowFullScreen = sWindow.CompareNoCase(_T("full")) == 0;
	m_defaultWindowRect = GetRect(_T("DefaultWindowRect"));
	m_stickyWindowRect = GetRect(KEY_STICKY_WINDOW_RECT);
	m_bDefaultMaximized = sWindow.CompareNoCase(_T("max")) == 0;
	m_bDefaultWndToImage = m_bShowFullScreen || sWindow.CompareNoCase(_T("image")) == 0;
	m_bStickyWindowSize = sWindow.CompareNoCase(_T("sticky")) == 0;
	m_bExplicitWindowRect = m_bStickyWindowSize ? !m_stickyWindowRect.IsRectEmpty() : !m_defaultWindowRect.IsRectEmpty();
}

// Takes over the settings of earlier versions, which were stored in an INI file, or of JPEGView, from which this
// program is derived. Only done once, when this program has not stored any settings yet.
void CSettingsProvider::ImportOldSettings() {
	CRegKey key;
	if (key.Open(HKEY_CURRENT_USER, m_sRegistryKey, KEY_READ) == ERROR_SUCCESS) {
		return;
	}
	if (key.Create(HKEY_CURRENT_USER, m_sRegistryKey) != ERROR_SUCCESS) {
		return;
	}

	CString sFolder = Helpers::AppDataPath();
	CString sOldFile = sFolder + _T("SwiftPic.ini");
	LPCTSTR sSection = _T("SwiftPic");
	if (::GetFileAttributes(sFolder) == INVALID_FILE_ATTRIBUTES) {
		TCHAR sAppData[MAX_PATH];
		if (FAILED(::SHGetFolderPath(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, sAppData))) {
			return;
		}
		CString sSource = CString(sAppData) + _T("\\JPEGView\\");
		if (::GetFileAttributes(sSource) == INVALID_FILE_ATTRIBUTES || !::CreateDirectory(sFolder, NULL)) {
			return;
		}
		sOldFile = sSource + _T("JPEGView.ini");
		sSection = _T("JPEGView");
	}
	if (::GetFileAttributes(sOldFile) == INVALID_FILE_ATTRIBUTES) {
		return;
	}
	std::vector<LPCTSTR> keys(SettingsItems::MENU_KEYS, SettingsItems::MENU_KEYS + SettingsItems::NUM_MENU_KEYS);
	keys.push_back(KEY_STICKY_WINDOW_RECT);
	keys.push_back(KEY_FULL_SCREEN);
	for (int i = 0; i < SettingsItems::NUM_ITEMS; i++) {
		keys.push_back(SettingsItems::GetItem(i).Key);
	}
	for (LPCTSTR sKey : keys) {
		TCHAR sValue[256];
		if (sKey != NULL && ::GetPrivateProfileString(sSection, sKey, _T(""), sValue, _countof(sValue), sOldFile) > 0) {
			key.SetStringValue(sKey, sValue);
		}
	}
}

bool CSettingsProvider::HasPortableFile() {
	return !m_sPortableFile.IsEmpty() && ::GetPrivateProfileInt(PORTABLE_SECTION, KEY_PORTABLE, 0, m_sPortableFile) == 1;
}

bool CSettingsProvider::CanBePortable() {
	if (m_sPortableFile.IsEmpty() || *Helpers::StoreAppId() != 0) {
		return false;
	}
	CString sFolder = m_sPortableFile.Left(m_sPortableFile.ReverseFind(_T('\\')) + 1);
	bool bInstalled = ::GetFileAttributes(sFolder + _T("unins000.exe")) != INVALID_FILE_ATTRIBUTES;
	bool bScoop = CString(sFolder).MakeLower().Find(_T("\\scoop\\apps\\")) >= 0;
	return m_bPortable || (!bInstalled && !bScoop);
}

bool CSettingsProvider::SetPortable(bool bPortable) {
	m_bPortable = HasPortableFile();
	if (bPortable == m_bPortable) {
		return true;
	}
	const int MAX_CHARS = 32767; // of a section
	CRegKey key;
	if (bPortable) {
		// list of texts, each with a terminating zero, plus another zero at the end
		std::vector<TCHAR> section;
		auto Add = [&](const CString& sLine) { section.insert(section.end(), (LPCTSTR)sLine, (LPCTSTR)sLine + sLine.GetLength() + 1); };
		Add(CString(KEY_PORTABLE) + _T("=1"));
		if (key.Open(HKEY_CURRENT_USER, m_sRegistryKey, KEY_READ) == ERROR_SUCCESS) {
			TCHAR sName[256];
			DWORD nNameLen = _countof(sName);
			for (DWORD i = 0; ::RegEnumValue(key, i, sName, &nNameLen, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; i++) {
				TCHAR sValue[1024];
				ULONG nChars = _countof(sValue);
				if (nNameLen > 0 && key.QueryStringValue(sName, sValue, &nChars) == ERROR_SUCCESS) {
					Add(CString(sName) + _T("=\"") + sValue + _T("\"")); // the quotes are removed when reading
				}
				nNameLen = _countof(sName);
			}
		}
		section.push_back(0);
		if (section.size() >= MAX_CHARS) {
			return false;
		}
		// Windows only writes Unicode if the file already is a Unicode file. An existing file is not overwritten.
		HANDLE hFile = ::CreateFile(m_sPortableFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hFile != INVALID_HANDLE_VALUE) {
			const BYTE BOM[2] = { 0xff, 0xfe };
			DWORD nWritten;
			::WriteFile(hFile, BOM, 2, &nWritten, NULL);
			::CloseHandle(hFile);
		} else if (::GetLastError() != ERROR_FILE_EXISTS) {
			return false;
		}
		::WritePrivateProfileSection(PORTABLE_SECTION, &section[0], m_sPortableFile);
	} else {
		std::vector<TCHAR> names(MAX_CHARS);
		::GetPrivateProfileString(PORTABLE_SECTION, NULL, _T(""), &names[0], MAX_CHARS, m_sPortableFile);
		if (key.Create(HKEY_CURRENT_USER, m_sRegistryKey) != ERROR_SUCCESS) {
			return false;
		}
		// check first if the file can be changed, else it would still be used
		if (!::WritePrivateProfileString(PORTABLE_SECTION, KEY_PORTABLE, _T("0"), m_sPortableFile)) {
			return false;
		}
		TCHAR sName[256];
		DWORD nNameLen = _countof(sName);
		while (::RegEnumValue(key, 0, sName, &nNameLen, NULL, NULL, NULL, NULL) == ERROR_SUCCESS && key.DeleteValue(sName) == ERROR_SUCCESS) {
			nNameLen = _countof(sName);
		}
		for (LPCTSTR pName = &names[0]; *pName != 0; pName += _tcslen(pName) + 1) {
			TCHAR sValue[1024];
			if (_tcsicmp(pName, KEY_PORTABLE) != 0) {
				::GetPrivateProfileString(PORTABLE_SECTION, pName, _T(""), sValue, _countof(sValue), m_sPortableFile);
				key.SetStringValue(pName, sValue);
			}
		}
		// the file is only deleted if it contains nothing else
		::WritePrivateProfileString(PORTABLE_SECTION, NULL, NULL, m_sPortableFile);
		::WritePrivateProfileString(NULL, NULL, NULL, m_sPortableFile);
		WIN32_FILE_ATTRIBUTE_DATA data;
		if (::GetFileAttributesEx(m_sPortableFile, GetFileExInfoStandard, &data) && data.nFileSizeHigh == 0 && data.nFileSizeLow <= 6) {
			::DeleteFile(m_sPortableFile);
		}
	}
	m_bPortable = HasPortableFile();
	return m_bPortable == bPortable;
}

bool CSettingsProvider::ChangeSetting(LPCTSTR sKey, LPCTSTR sValue) {
	m_bPortable = HasPortableFile(); // can have been changed by another window
	if (m_bPortable) {
		CString sQuoted = CString(_T("\"")) + sValue + _T("\"");
		return ::WritePrivateProfileString(PORTABLE_SECTION, sKey, (sValue == NULL) ? NULL : (LPCTSTR)sQuoted, m_sPortableFile) != FALSE;
	}
	CRegKey key;
	if (key.Create(HKEY_CURRENT_USER, m_sRegistryKey) != ERROR_SUCCESS) {
		return false;
	}
	LONG nResult = (sValue == NULL) ? key.DeleteValue(sKey) : key.SetStringValue(sKey, sValue);
	return nResult == ERROR_SUCCESS || (sValue == NULL && nResult == ERROR_FILE_NOT_FOUND);
}

void CSettingsProvider::SaveSlideshowSeconds(int nSeconds) {
	CString sValue;
	sValue.Format(_T("%d"), nSeconds);
	ChangeSetting(_T("SlideshowSeconds"), sValue);
}

void CSettingsProvider::SaveShowThumbnails(bool bShow) {
	m_bShowThumbnails = bShow;
	ChangeSetting(_T("ShowThumbnails"), bShow ? _T("true") : _T("false"));
}

void CSettingsProvider::SaveThumbnailColumns(int nColumns) {
	m_nThumbnailColumns = nColumns;
	CString sValue;
	sValue.Format(_T("%d"), nColumns);
	ChangeSetting(_T("ThumbnailColumns"), sValue);
}

void CSettingsProvider::SaveShowInfoLine(bool bShow) {
	m_bShowInfoLine = bShow;
	ChangeSetting(_T("ShowInfoLine"), bShow ? _T("true") : _T("false"));
}

void CSettingsProvider::SaveSorting(Helpers::ESorting eSorting, bool bAscending) {
	if (eSorting != Helpers::FS_Random) {
		m_eSorting = eSorting;
		m_bIsSortedAscending = bAscending;
		ChangeSetting(_T("FileDisplayOrder"), (eSorting == Helpers::FS_LastModTime) ? _T("LastModDate") : (eSorting == Helpers::FS_FileSize) ? _T("FileSize") : _T("FileName"));
		ChangeSetting(_T("FileSortAscending"), bAscending ? _T("true") : _T("false"));
	}
}

void CSettingsProvider::SaveAutoZoomMode(Helpers::EAutoZoomMode eMode) {
	m_eAutoZoomMode = eMode;
	ChangeSetting(_T("AutoZoomMode"), (eMode == Helpers::ZM_FitToScreen) ? _T("Fit") : _T("FitNoZoom"));
}

void CSettingsProvider::SaveUpdateCheck(LPCTSTR sDate, int nLatestVersion) {
	CString sVersion;
	sVersion.Format(_T("%d"), nLatestVersion);
	ChangeSetting(_T("LastUpdateCheck"), sDate);
	ChangeSetting(_T("LatestVersion"), sVersion);
}

void CSettingsProvider::SaveSkippedVersion(int nVersion) {
	CString sVersion;
	sVersion.Format(_T("%d"), nVersion);
	ChangeSetting(_T("SkippedVersion"), sVersion);
}

void CSettingsProvider::SaveSlideShowTransitionEffect(Helpers::ETransitionEffect eEffect) {
	m_eTransitionEffect = eEffect;
	ChangeSetting(_T("SlideshowTransition"), (eEffect == Helpers::TE_None) ? _T("None") : (eEffect == Helpers::TE_Slide) ? _T("Slide") : _T("Blend"));
}

void CSettingsProvider::SaveStickyWindowRect(CRect rect) {
	if (rect != m_stickyWindowRect && !rect.IsRectEmpty()) {
		CString sRect;
		sRect.Format(_T("%d %d %d %d"), rect.left, rect.top, rect.right, rect.bottom);
		ChangeSetting(KEY_STICKY_WINDOW_RECT, sRect);
	}
}

CString CSettingsProvider::GetString(LPCTSTR sKey, LPCTSTR sDefault) {
	if (m_bPortable) {
		const TCHAR* const NOT_FOUND = _T("\x01");
		TCHAR sText[1024];
		::GetPrivateProfileString(PORTABLE_SECTION, sKey, NOT_FOUND, sText, _countof(sText), m_sPortableFile);
		return (_tcscmp(sText, NOT_FOUND) == 0) ? CString(sDefault) : CString(sText);
	}
	CRegKey key;
	TCHAR sValue[256];
	ULONG nChars = _countof(sValue);
	if (key.Open(HKEY_CURRENT_USER, m_sRegistryKey, KEY_READ) == ERROR_SUCCESS &&
		key.QueryStringValue(sKey, sValue, &nChars) == ERROR_SUCCESS) {
		return CString(sValue);
	}
	return CString(sDefault);
}

bool CSettingsProvider::GetBool(LPCTSTR sKey, bool bDefault) {
	CString sValue = GetString(sKey, _T(""));
	return (sValue.CompareNoCase(_T("true")) == 0) ? true : (sValue.CompareNoCase(_T("false")) == 0) ? false : bDefault;
}

CRect CSettingsProvider::GetRect(LPCTSTR sKey) {
	CRect rect(0, 0, 0, 0);
	int nLeft, nTop, nRight, nBottom;
	if (_stscanf(GetString(sKey, _T("")), _T(" %d %d %d %d "), &nLeft, &nTop, &nRight, &nBottom) == 4) {
		rect = CRect(nLeft, nTop, nRight, nBottom);
		rect.NormalizeRect();
	}
	return rect;
}
