// Does not use the precompiled header because the shell interfaces need a newer Windows version than the rest of the program
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <tchar.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atlbase.h>
#include "OpenWith.h"
#include "resource.h"

static const int MAX_PROGRAMS = IDM_OPEN_WITH_LAST - IDM_OPEN_WITH_FIRST + 1;

struct COpenWith::Program {
	std::wstring Name;
	std::wstring Id; // path of the program, or the identifier of an app from the store
	CComPtr<IAssocHandler> Handler;
	HBITMAP Icon;

	Program() : Icon(NULL) {}
	~Program() { if (Icon != NULL) ::DeleteObject(Icon); }
};

static bool FileExists(const std::wstring& sPath) {
	return !sPath.empty() && ::GetFileAttributes(sPath.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool HasExtension(const std::wstring& sPath, LPCTSTR sExtension) {
	return _tcsicmp(::PathFindExtension(sPath.c_str()), sExtension) == 0;
}

// File that contains the icon of the program: an executable, or an image for apps from the store
static std::wstring GetIconFile(IAssocHandler* pHandler) {
	LPWSTR sLocation = NULL;
	int nIndex = 0;
	if (FAILED(pHandler->GetIconLocation(&sLocation, &nIndex)) || sLocation == NULL) {
		return std::wstring();
	}
	TCHAR sPath[1024];
	sPath[0] = 0;
	if (sLocation[0] == _T('@')) {
		if (FAILED(::SHLoadIndirectString(sLocation, sPath, 1024, NULL))) sPath[0] = 0;
	} else if (::ExpandEnvironmentStrings(sLocation, sPath, 1024) > 1024) {
		sPath[0] = 0;
	}
	::CoTaskMemFree(sLocation);
	::PathUnquoteSpaces(sPath);
	return sPath;
}

static HBITMAP LoadProgramIcon(const std::wstring& sFile, int nSize) {
	CComPtr<IShellItemImageFactory> pFactory;
	HBITMAP hBitmap = NULL;
	SIZE size = { nSize, nSize };
	if (FAILED(::SHCreateItemFromParsingName(sFile.c_str(), NULL, IID_PPV_ARGS(&pFactory))) ||
		FAILED(pFactory->GetImage(size, HasExtension(sFile, _T(".exe")) ? SIIGBF_ICONONLY : SIIGBF_THUMBNAILONLY, &hBitmap))) {
		return NULL;
	}
	return hBitmap;
}

COpenWith::COpenWith() {
}

COpenWith::~COpenWith() {
}

void COpenWith::Load(LPCTSTR sFileName, int nIconSize) {
	m_programs.clear();
	CComPtr<IEnumAssocHandlers> pEnum;
	LPCTSTR sExtension = ::PathFindExtension(sFileName);
	if (*sExtension == 0 || FAILED(::SHAssocEnumHandlers(sExtension, ASSOC_FILTER_RECOMMENDED, &pEnum))) {
		return;
	}
	TCHAR sOwnPath[MAX_PATH];
	sOwnPath[0] = 0;
	::GetModuleFileName(NULL, sOwnPath, MAX_PATH);
	LPCTSTR sOwnName = ::PathFindFileName(sOwnPath);
	CComPtr<IAssocHandler> pHandler;
	while ((int)m_programs.size() < MAX_PROGRAMS && pEnum->Next(1, &pHandler, NULL) == S_OK) {
		std::unique_ptr<Program> pProgram(new Program());
		LPWSTR sText = NULL;
		if (SUCCEEDED(pHandler->GetUIName(&sText))) {
			pProgram->Name = sText;
			::CoTaskMemFree(sText);
		}
		sText = NULL;
		if (SUCCEEDED(pHandler->GetName(&sText))) {
			pProgram->Id = sText;
			::CoTaskMemFree(sText);
		}
		pProgram->Handler = pHandler;
		pHandler.Release();
		// not SwiftPic itself, also not another copy of it
		if (!pProgram->Name.empty() && _tcsicmp(::PathFindFileName(pProgram->Id.c_str()), sOwnName) != 0) {
			std::wstring sIconFile = FileExists(pProgram->Id) ? pProgram->Id : GetIconFile(pProgram->Handler);
			if (HasExtension(sIconFile, _T(".exe")) && !::PathIsRelative(sIconFile.c_str()) && !FileExists(sIconFile)) {
				continue; // has been removed, but is still registered
			}
			if (FileExists(sIconFile)) {
				pProgram->Icon = LoadProgramIcon(sIconFile, nIconSize);
			}
			m_programs.push_back(std::move(pProgram));
		}
	}
}

void COpenWith::FillMenu(HMENU hMenu, int nShortcutIndex, LPCTSTR sShortcut, LPCTSTR sChooseText) {
	for (int i = 0; i < (int)m_programs.size(); i++) {
		std::wstring sText;
		for (wchar_t c : m_programs[i]->Name) {
			sText += c;
			if (c == L'&') sText += c; // else it marks the access key
		}
		if (i == nShortcutIndex) {
			sText += std::wstring(L"\t") + sShortcut;
		}
		::AppendMenu(hMenu, MF_STRING, IDM_OPEN_WITH_FIRST + i, sText.c_str());
		MENUITEMINFO info{ 0 };
		info.cbSize = sizeof(info);
		info.fMask = MIIM_BITMAP;
		info.hbmpItem = m_programs[i]->Icon;
		::SetMenuItemInfo(hMenu, ::GetMenuItemCount(hMenu) - 1, TRUE, &info);
	}
	if (!m_programs.empty()) {
		::AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
	}
	::AppendMenu(hMenu, MF_STRING, IDM_OPEN_WITH_CHOOSE, sChooseText);
}

int COpenWith::Find(LPCTSTR sId) const {
	for (int i = 0; i < (int)m_programs.size(); i++) {
		if (_tcsicmp(m_programs[i]->Id.c_str(), sId) == 0) return i;
	}
	return -1;
}

LPCTSTR COpenWith::GetId(int nIndex) const {
	return m_programs[nIndex]->Id.c_str();
}

bool COpenWith::Open(int nIndex, LPCTSTR sFileName) {
	if (nIndex < 0 || nIndex >= (int)m_programs.size()) {
		return false;
	}
	CComPtr<IShellItem> pItem;
	CComPtr<IDataObject> pDataObject;
	return SUCCEEDED(::SHCreateItemFromParsingName(sFileName, NULL, IID_PPV_ARGS(&pItem))) &&
		SUCCEEDED(pItem->BindToHandler(NULL, BHID_DataObject, IID_PPV_ARGS(&pDataObject))) &&
		SUCCEEDED(m_programs[nIndex]->Handler->Invoke(pDataObject));
}

void COpenWith::ChooseProgram(HWND hWnd, LPCTSTR sFileName) {
	OPENASINFO info{ 0 };
	info.pcszFile = sFileName;
	info.oaifInFlags = OAIF_EXEC;
	::SHOpenWithDialog(hWnd, &info);
}
