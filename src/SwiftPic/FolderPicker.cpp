// The file dialogs of Windows need Vista or newer, the rest of the program targets older versions.
// This file is therefore compiled without the precompiled header.
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <string>
#include <vector>
#include <algorithm>
#include "FolderPicker.h"

static bool ShowAndGetPath(IFileDialog* pDialog, HWND hWnd, TCHAR* sFileName, size_t nSize) {
	bool bSelected = false;
	IShellItem* pItem = NULL;
	if (SUCCEEDED(pDialog->Show(hWnd)) && SUCCEEDED(pDialog->GetResult(&pItem))) {
		LPWSTR sPath = NULL;
		if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &sPath))) {
			bSelected = wcslen(sPath) < nSize && wcscpy_s(sFileName, nSize, sPath) == 0;
			::CoTaskMemFree(sPath);
		}
		pItem->Release();
	}
	return bSelected;
}

static void SetInitialFile(IFileDialog* pDialog, LPCWSTR sInitialFile) {
	if (sInitialFile == NULL || *sInitialFile == 0) {
		return;
	}
	std::wstring sPath(sInitialFile);
	size_t nPos = sPath.find_last_of(L'\\');
	if (nPos != std::wstring::npos) {
		std::wstring sFolder = sPath.substr(0, nPos + 1);
		IShellItem* pFolder = NULL;
		if (SUCCEEDED(::SHCreateItemFromParsingName(sFolder.c_str(), NULL, IID_PPV_ARGS(&pFolder)))) {
			pDialog->SetFolder(pFolder);
			pFolder->Release();
		}
		sPath = sPath.substr(nPos + 1);
	}
	pDialog->SetFileName(sPath.c_str());
}

static void SetFilter(IFileDialog* pDialog, LPCWSTR sFilter) {
	std::vector<std::wstring> parts;
	std::wstring sPart;
	for (LPCWSTR p = sFilter; *p != 0; p++) {
		if (*p == L'|') {
			parts.push_back(sPart);
			sPart.clear();
		} else {
			sPart += *p;
		}
	}
	std::vector<COMDLG_FILTERSPEC> specs;
	for (size_t i = 0; i + 1 < parts.size(); i += 2) {
		COMDLG_FILTERSPEC spec = { parts[i].c_str(), parts[i + 1].c_str() };
		specs.push_back(spec);
	}
	if (!specs.empty()) {
		pDialog->SetFileTypes((UINT)specs.size(), &specs[0]);
	}
}

bool OpenFileDialog(HWND hWnd, LPCTSTR sInitialFile, LPCTSTR sFilter, TCHAR* sFileName, size_t nSize) {
	IFileOpenDialog* pDialog = NULL;
	if (FAILED(::CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog)))) {
		return false;
	}
	DWORD nOptions = 0;
	pDialog->GetOptions(&nOptions);
	pDialog->SetOptions(nOptions | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
	SetFilter(pDialog, sFilter);
	SetInitialFile(pDialog, sInitialFile);
	bool bSelected = ShowAndGetPath(pDialog, hWnd, sFileName, nSize);
	pDialog->Release();
	return bSelected;
}

// Quality and expected file size below the file type
class CSaveOptionsControls {
public:
	CSaveOptionsControls(IFileDialog* pDialog, UINT nType, ISaveDialogOptions* pOptions) : m_pDialog(pDialog), m_pCustomize(NULL), m_pOptions(pOptions), m_nTimer(0) {
		if (pOptions == NULL || FAILED(pDialog->QueryInterface(IID_PPV_ARGS(&m_pCustomize)))) {
			m_pCustomize = NULL;
			return;
		}
		m_nType = nType;
		m_nQuality = (pOptions->Quality > 0) ? pOptions->Quality : pOptions->DefaultQuality(nType);
		m_pCustomize->StartVisualGroup(ID_GroupQuality, pOptions->SizeLabel.c_str());
		m_pCustomize->AddComboBox(ID_Quality);
		m_pCustomize->EndVisualGroup();
		m_pCustomize->MakeProminent(ID_GroupQuality); // beside the buttons, only possible for one group
		FillQualities();
		sm_pThis = this;
		m_nTimer = ::SetTimer(NULL, 0, 150, &TimerProc);
	}

	~CSaveOptionsControls() {
		if (m_pCustomize != NULL) {
			::KillTimer(NULL, m_nTimer);
			sm_pThis = NULL;
			m_pCustomize->Release();
		}
	}

	// Call after the dialog has been closed with OK
	void StoreQuality() {
		if (m_pCustomize != NULL && m_pOptions->HasQuality(m_nType)) {
			ReadQuality();
			m_pOptions->Quality = (m_nQuality == m_pOptions->DefaultQuality(m_nType)) ? 0 : m_nQuality;
		}
	}

private:
	enum { ID_GroupQuality = 101, ID_Quality };

	IFileDialog* m_pDialog;
	IFileDialogCustomize* m_pCustomize;
	ISaveDialogOptions* m_pOptions;
	UINT_PTR m_nTimer;
	UINT m_nType;
	int m_nQuality;
	std::wstring m_sSize;
	std::vector<int> m_items; // qualities in the list
	static CSaveOptionsControls* sm_pThis;

	// The size is a part of the label, it is also shown for the types without a quality.
	// Windows calculates the width of the label only once, therefore the first text contains spaces for the longest one.
	void UpdateLabel() {
		bool bFirst = m_sSize.size() <= 3; // not yet calculated
		std::wstring sLabel = m_pOptions->SizeLabel + L" " + (m_sSize.empty() ? L"-" : m_sSize) + (bFirst ? std::wstring(4, 0x2003) : L"");
		if (m_pOptions->HasQuality(m_nType)) {
			sLabel += std::wstring(2, 0x2003) + m_pOptions->QualityLabel;
		} else if (bFirst) {
			sLabel += std::wstring(2 + m_pOptions->QualityLabel.size(), 0x2003);
		}
		m_pCustomize->SetControlLabel(ID_GroupQuality, sLabel.c_str());
	}

	// The ID of an item is the quality
	void FillQualities() {
		// RemoveAllControlItems() is not implemented for lists
		for (int nItem : m_items) m_pCustomize->RemoveControlItem(ID_Quality, nItem);
		m_items.clear();
		int nDefault = m_pOptions->DefaultQuality(m_nType);
		for (int nQuality = 100; nQuality > 0; nQuality--) {
			if ((nQuality % 10 == 0 && nQuality >= 50) || nQuality == 95 || nQuality == nDefault || nQuality == m_nQuality) {
				std::wstring sText = std::to_wstring(nQuality);
				if (nQuality == nDefault) sText += L" (" + m_pOptions->DefaultText + L")";
				m_pCustomize->AddControlItem(ID_Quality, nQuality, sText.c_str());
				m_items.push_back(nQuality);
			}
		}
		m_pCustomize->SetSelectedControlItem(ID_Quality, m_nQuality);
		CDCONTROLSTATEF nState = m_pOptions->HasQuality(m_nType) ? CDCS_ENABLEDVISIBLE : CDCS_INACTIVE; // hidden for lossless types
		m_pCustomize->SetControlState(ID_Quality, nState);
		UpdateLabel();
	}

	void ReadQuality() {
		DWORD nItem = 0;
		if (SUCCEEDED(m_pCustomize->GetSelectedControlItem(ID_Quality, &nItem)) && nItem > 0) {
			m_nQuality = (int)nItem;
		}
	}

	void Update() {
		ReadQuality();
		UINT nType = m_nType;
		if (SUCCEEDED(m_pDialog->GetFileTypeIndex(&nType)) && nType != m_nType) {
			// the default quality is not the same for all types
			if (m_pOptions->HasQuality(nType) && m_nQuality == m_pOptions->DefaultQuality(m_nType)) {
				m_nQuality = m_pOptions->DefaultQuality(nType);
			}
			m_nType = nType;
			FillQualities();
		}
		std::wstring sSize = m_pOptions->GetSizeText(m_nType, m_nQuality);
		if (sSize != m_sSize) {
			m_sSize = sSize;
			UpdateLabel();
		}
	}

	static BOOL CALLBACK FindListProc(HWND hWnd, LPARAM lParam) {
		wchar_t sClass[16];
		if (::IsWindowVisible(hWnd) && ::GetClassNameW(hWnd, sClass, 16) > 0 && wcscmp(sClass, L"ComboBox") == 0) {
			((std::vector<HWND>*)lParam)->push_back(hWnd);
		}
		return TRUE;
	}

	static RECT GetRect(HWND hWnd) {
		RECT rect;
		::GetWindowRect(hWnd, &rect);
		return rect;
	}

	// Corrects two things in the layout of Windows: The list of the qualities is much too wide, and the dialog is not high enough
	// for the name of the file while the folders are hidden.
	void CorrectLayout() {
		IOleWindow* pWindow = NULL;
		HWND hDialog = NULL;
		if (SUCCEEDED(m_pDialog->QueryInterface(IID_PPV_ARGS(&pWindow)))) {
			pWindow->GetWindow(&hDialog);
			pWindow->Release();
		}
		std::vector<HWND> lists; // name, type and quality from top to bottom
		if (hDialog != NULL) ::EnumChildWindows(hDialog, &FindListProc, (LPARAM)&lists);
		if (lists.size() < 2 || lists.size() > 3) return;
		std::sort(lists.begin(), lists.end(), [](HWND h1, HWND h2) { return GetRect(h1).top < GetRect(h2).top; });

		RECT name = GetRect(lists[0]), type = GetRect(lists[1]);
		int nHeight = name.bottom - name.top;
		int nMissing = nHeight + nHeight / 10 - (type.top - name.top);
		if (nMissing > 0 && nMissing <= 2 * nHeight) {
			RECT dialog = GetRect(hDialog);
			::SetWindowPos(hDialog, NULL, 0, 0, dialog.right - dialog.left, dialog.bottom - dialog.top + nMissing + nHeight / 3, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}

		if (lists.size() == 3 && ::SendMessage(lists[2], CB_GETDROPPEDSTATE, 0, 0) == 0) {
			RECT quality = GetRect(lists[2]);
			HDC hDC = ::GetDC(lists[2]);
			HGDIOBJ hOldFont = ::SelectObject(hDC, (HGDIOBJ)::SendMessage(lists[2], WM_GETFONT, 0, 0));
			std::wstring sLongest = L"100 (" + m_pOptions->DefaultText + L")";
			SIZE size = { 0, 0 };
			::GetTextExtentPoint32W(hDC, sLongest.c_str(), (int)sLongest.size(), &size);
			::SelectObject(hDC, hOldFont);
			::ReleaseDC(lists[2], hDC);
			int nListHeight = quality.bottom - quality.top;
			int nWidth = size.cx + nListHeight + nListHeight / 4; // with the arrow
			if (size.cx > 0 && quality.right - quality.left > nWidth) {
				::SetWindowPos(lists[2], NULL, 0, 0, nWidth, nListHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			}
		}
	}

	static void CALLBACK TimerProc(HWND, UINT, UINT_PTR, DWORD) {
		if (sm_pThis != NULL) {
			sm_pThis->Update();
			sm_pThis->CorrectLayout();
		}
	}
};

CSaveOptionsControls* CSaveOptionsControls::sm_pThis = NULL;

bool SaveFileDialog(HWND hWnd, LPCTSTR sTitle, LPCTSTR sInitialFile, LPCTSTR sDefaultExtension, LPCTSTR sFilter, UINT& nFilterIndex, TCHAR* sFileName, size_t nSize,
	ISaveDialogOptions* pOptions) {
	IFileSaveDialog* pDialog = NULL;
	if (FAILED(::CoCreateInstance(CLSID_FileSaveDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog)))) {
		return false;
	}
	DWORD nOptions = 0;
	pDialog->GetOptions(&nOptions);
	pDialog->SetOptions(nOptions | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_NOREADONLYRETURN | FOS_PATHMUSTEXIST);
	if (sTitle != NULL) {
		pDialog->SetTitle(sTitle);
	}
	SetFilter(pDialog, sFilter);
	pDialog->SetFileTypeIndex(nFilterIndex);
	pDialog->SetDefaultExtension(sDefaultExtension); // also lets the dialog change the extension when another type is selected
	SetInitialFile(pDialog, sInitialFile);
	bool bSelected;
	{
		CSaveOptionsControls controls(pDialog, nFilterIndex, pOptions);
		bSelected = ShowAndGetPath(pDialog, hWnd, sFileName, nSize);
		if (bSelected) controls.StoreQuality();
	}
	pDialog->GetFileTypeIndex(&nFilterIndex);
	pDialog->Release();
	return bSelected;
}

bool OpenPhotoPrintWindow(LPCTSTR sFile) {
	static const CLSID CLSID_PrintPhotosDropTarget = { 0x60fd46de, 0xf830, 0x4894, { 0xa6, 0x28, 0x6f, 0xa8, 0x1b, 0xc0, 0x19, 0x0d } };
	IShellItem* pItem = NULL;
	IDataObject* pData = NULL;
	IDropTarget* pTarget = NULL;
	bool bOpened = false;
	if (SUCCEEDED(::SHCreateItemFromParsingName(sFile, NULL, IID_PPV_ARGS(&pItem))) &&
		SUCCEEDED(pItem->BindToHandler(NULL, BHID_DataObject, IID_PPV_ARGS(&pData))) &&
		SUCCEEDED(::CoCreateInstance(CLSID_PrintPhotosDropTarget, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pTarget)))) {
		POINTL pos = { 0, 0 };
		DWORD nEffect = DROPEFFECT_COPY;
		if (SUCCEEDED(pTarget->DragEnter(pData, MK_LBUTTON, pos, &nEffect))) {
			nEffect = DROPEFFECT_COPY;
			bOpened = SUCCEEDED(pTarget->Drop(pData, MK_LBUTTON, pos, &nEffect));
		}
	}
	if (pTarget != NULL) pTarget->Release();
	if (pData != NULL) pData->Release();
	if (pItem != NULL) pItem->Release();
	return bOpened;
}
