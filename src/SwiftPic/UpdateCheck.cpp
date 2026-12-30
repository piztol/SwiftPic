#include "StdAfx.h"
#include "UpdateCheck.h"
#include "resource.h"
#include <winhttp.h>
#include <thread>
#include <vector>
#include <string>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <zlib.h>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")

namespace UpdateCheck {

const LPCTSTR WEBSITE_URL = _T("https://github.com/piztol/SwiftPic");
const LPCTSTR DOWNLOAD_URL = _T("https://github.com/piztol/SwiftPic/releases/latest");
const LPCTSTR ISSUES_URL = _T("https://github.com/piztol/SwiftPic/issues");

static const wchar_t HOST[] = L"github.com";
static const wchar_t PATH[] = L"/piztol/SwiftPic/releases/latest";
static const wchar_t TAG_PREFIX[] = L"https://github.com/piztol/SwiftPic/releases/tag/v";
static const int TIMEOUT_MS = 10000;

static int ParseVersion(LPCWSTR sText) {
	int nMajor = 0, nMinor = 0, nPatch = 0;
	if (swscanf_s(sText, L"%d.%d.%d", &nMajor, &nMinor, &nPatch) < 2 ||
		nMajor < 0 || nMajor > 999 || nMinor < 0 || nMinor > 999 || nPatch < 0 || nPatch > 999) {
		return 0;
	}
	return (nMajor * 1000 + nMinor) * 1000 + nPatch;
}

struct CInternetHandle {
	HINTERNET Handle;
	CInternetHandle(HINTERNET hHandle) : Handle(hHandle) {}
	~CInternetHandle() { if (Handle != NULL) ::WinHttpCloseHandle(Handle); }
	CInternetHandle(const CInternetHandle&) = delete;
	CInternetHandle& operator=(const CInternetHandle&) = delete;
};

// The page of the latest release redirects to the page of its version, only this address is read
static int ReadLatestVersion() {
	CInternetHandle session(::WinHttpOpen(L"SwiftPic", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
	if (session.Handle == NULL) return 0;
	::WinHttpSetTimeouts(session.Handle, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS);
	CInternetHandle connection(::WinHttpConnect(session.Handle, HOST, INTERNET_DEFAULT_HTTPS_PORT, 0));
	if (connection.Handle == NULL) return 0;
	CInternetHandle request(::WinHttpOpenRequest(connection.Handle, L"HEAD", PATH, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
	if (request.Handle == NULL) return 0;
	DWORD nDisable = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
	if (!::WinHttpSetOption(request.Handle, WINHTTP_OPTION_DISABLE_FEATURE, &nDisable, sizeof(nDisable)) ||
		!::WinHttpSendRequest(request.Handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		!::WinHttpReceiveResponse(request.Handle, NULL)) {
		return 0;
	}
	wchar_t sLocation[512];
	DWORD nSize = sizeof(sLocation);
	if (!::WinHttpQueryHeaders(request.Handle, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, sLocation, &nSize, WINHTTP_NO_HEADER_INDEX)) {
		return 0;
	}
	const size_t nPrefix = _countof(TAG_PREFIX) - 1;
	return (_wcsnicmp(sLocation, TAG_PREFIX, nPrefix) == 0) ? ParseVersion(sLocation + nPrefix) : 0;
}

void Start(HWND hWnd, UINT nMessage) {
	std::thread([hWnd, nMessage]() {
		int nVersion = ReadLatestVersion();
		::PostMessage(hWnd, nMessage, 0, nVersion); // does nothing if the window has been closed
	}).detach();
}

int CurrentVersion() {
	return ParseVersion(CStringW(SWIFTPIC_VERSION));
}

CString VersionText(int nVersion) {
	CString sText;
	sText.Format(_T("%d.%d.%d"), nVersion / 1000000, nVersion / 1000 % 1000, nVersion % 1000);
	return sText;
}

CString ReleaseUrl(int nVersion) {
	return CString(WEBSITE_URL) + _T("/releases/tag/v") + VersionText(nVersion);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Installation
/////////////////////////////////////////////////////////////////////////////////////////////

static const size_t MAX_DOWNLOAD = 64 * 1024 * 1024;

static std::vector<BYTE> s_file; // the downloaded and verified file
static int s_nVersion = 0;
static EKind s_eKind = Kind_Unknown;
static bool s_bPrepared = false, s_bRestart = false;
static CString s_sSetup, s_sImageFile;
static HANDLE s_hSetup = INVALID_HANDLE_VALUE; // open to prevent changes of the file until it is started

static CString ExePath() {
	TCHAR sPath[MAX_PATH];
	DWORD nLen = ::GetModuleFileName(NULL, sPath, MAX_PATH);
	return (nLen > 0 && nLen < MAX_PATH) ? CString(sPath) : CString();
}

static CString Folder(const CString& sPath) {
	return sPath.Left(sPath.ReverseFind(_T('\\')) + 1);
}

// The previous version, it can be renamed while it is running
static CString OldExePath() {
	return ExePath() + _T(".old");
}

static CString SetupFolder() {
	TCHAR sTemp[MAX_PATH];
	DWORD nLen = ::GetTempPath(MAX_PATH, sTemp);
	return (nLen > 0 && nLen < MAX_PATH) ? CString(sTemp) + _T("SwiftPicUpdate\\") : CString();
}

static bool IsInstalledIn(HKEY hRoot, const CString& sFolder) {
	CRegKey key;
	TCHAR sLocation[MAX_PATH];
	ULONG nChars = _countof(sLocation);
	return key.Open(hRoot, _T("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{6B0E2C5B-7D0C-4C39-9B2A-5F1D3A8E7C41}_is1"), KEY_READ) == ERROR_SUCCESS &&
		key.QueryStringValue(_T("InstallLocation"), sLocation, &nChars) == ERROR_SUCCESS && sFolder.CompareNoCase(sLocation) == 0;
}

EKind GetKind() {
	CString sPath = ExePath();
	if (sPath.IsEmpty()) {
		return Kind_Unknown;
	}
	CString sFolder = Folder(sPath);
	if (CString(sFolder).MakeLower().Find(_T("\\scoop\\apps\\")) >= 0) {
		return Kind_Scoop;
	}
	if (::GetFileAttributes(sFolder + _T("unins000.exe")) != INVALID_FILE_ATTRIBUTES) {
		return IsInstalledIn(HKEY_CURRENT_USER, sFolder) ? Kind_CurrentUser : IsInstalledIn(HKEY_LOCAL_MACHINE, sFolder) ? Kind_AllUsers : Kind_Unknown;
	}
	HANDLE hTest = ::CreateFile(sPath + _T(".new"), GENERIC_WRITE | DELETE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
	if (hTest == INVALID_HANDLE_VALUE) {
		return Kind_Unknown;
	}
	::CloseHandle(hTest);
	return Kind_Portable;
}

// Reads a file with HTTPS. The message with the progress is only sent if a window is given.
static bool ReadFromServer(LPCWSTR sHost, LPCWSTR sPath, size_t nMaxSize, std::vector<BYTE>& data, HWND hWnd, UINT nMessage) {
	data.clear();
	CInternetHandle session(::WinHttpOpen(L"SwiftPic", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
	if (session.Handle == NULL) return false;
	::WinHttpSetTimeouts(session.Handle, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS);
	CInternetHandle connection(::WinHttpConnect(session.Handle, sHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
	if (connection.Handle == NULL) return false;
	CInternetHandle request(::WinHttpOpenRequest(connection.Handle, L"GET", sPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
	if (request.Handle == NULL) return false;
	DWORD nDisable = WINHTTP_DISABLE_COOKIES, nStatus = 0, nLength = 0, nSize = sizeof(DWORD);
	if (!::WinHttpSetOption(request.Handle, WINHTTP_OPTION_DISABLE_FEATURE, &nDisable, sizeof(nDisable)) ||
		!::WinHttpSendRequest(request.Handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		!::WinHttpReceiveResponse(request.Handle, NULL) ||
		!::WinHttpQueryHeaders(request.Handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &nStatus, &nSize, WINHTTP_NO_HEADER_INDEX) ||
		nStatus != 200) {
		return false;
	}
	nSize = sizeof(DWORD);
	::WinHttpQueryHeaders(request.Handle, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &nLength, &nSize, WINHTTP_NO_HEADER_INDEX);
	const DWORD BLOCK = 64 * 1024;
	int nLastPercent = 0;
	while (true) {
		size_t nOffset = data.size();
		if (nOffset > nMaxSize) return false;
		data.resize(nOffset + BLOCK);
		DWORD nRead = 0;
		if (!::WinHttpReadData(request.Handle, &data[nOffset], BLOCK, &nRead)) return false;
		data.resize(nOffset + nRead);
		if (nRead == 0) break;
		int nPercent = (nLength > 0) ? (int)(100.0 * data.size() / nLength) : 0;
		if (hWnd != NULL && nPercent >= nLastPercent + 5) {
			nLastPercent = nPercent;
			::PostMessage(hWnd, nMessage, nPercent, 0);
		}
	}
	return nLength == 0 || data.size() == nLength;
}

static std::string Sha256(const std::vector<BYTE>& data) {
	BYTE hash[32];
	BCRYPT_ALG_HANDLE hAlgorithm = NULL;
	BCRYPT_HASH_HANDLE hHash = NULL;
	bool bSuccess = !data.empty() && ::BCryptOpenAlgorithmProvider(&hAlgorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) >= 0 &&
		::BCryptCreateHash(hAlgorithm, &hHash, NULL, 0, NULL, 0, 0) >= 0 &&
		::BCryptHashData(hHash, (PUCHAR)&data[0], (ULONG)data.size(), 0) >= 0 &&
		::BCryptFinishHash(hHash, hash, sizeof(hash), 0) >= 0;
	if (hHash != NULL) ::BCryptDestroyHash(hHash);
	if (hAlgorithm != NULL) ::BCryptCloseAlgorithmProvider(hAlgorithm, 0);
	if (!bSuccess) {
		return std::string();
	}
	std::string sText;
	for (BYTE nByte : hash) {
		sText += "0123456789abcdef"[nByte >> 4];
		sText += "0123456789abcdef"[nByte & 15];
	}
	return sText;
}

// Finds the SHA-256 value of a file in the description of the release, empty if there is none
static std::string FindDigest(const std::vector<BYTE>& json, const std::string& sFileName) {
	std::string sText(json.begin(), json.end());
	const std::string PREFIX = "sha256:";
	size_t nFile = sText.find("\"" + sFileName + "\"");
	if (nFile == std::string::npos) return std::string();
	size_t nEnd = sText.find("\"browser_download_url\"", nFile);
	size_t nDigest = sText.find(PREFIX, nFile);
	if (nDigest == std::string::npos || nEnd == std::string::npos || nDigest > nEnd) return std::string();
	return sText.substr(nDigest + PREFIX.size(), 64);
}

static bool DownloadFile(HWND hWnd, UINT nMessage, int nVersion, EKind eKind, std::vector<BYTE>& file) {
	CStringA sVersion(VersionText(nVersion));
	std::string sName = std::string("SwiftPic-") + (LPCSTR)sVersion + ((eKind == Kind_Portable) ? "-x64.zip" : "-x64-setup.exe");
	std::vector<BYTE> json;
	if (!ReadFromServer(L"api.github.com", CStringW("/repos/piztol/SwiftPic/releases/tags/v" + sVersion), 1024 * 1024, json, NULL, 0)) {
		return false;
	}
	std::string sDigest = FindDigest(json, sName);
	return sDigest.size() == 64 &&
		ReadFromServer(HOST, CStringW("/piztol/SwiftPic/releases/download/v" + sVersion + "/" + sName.c_str()), MAX_DOWNLOAD, file, hWnd, nMessage) &&
		Sha256(file) == sDigest;
}

void Download(HWND hWnd, UINT nMessage, int nVersion) {
	EKind eKind = GetKind();
	s_bPrepared = false;
	std::thread([hWnd, nMessage, nVersion, eKind]() {
		std::vector<BYTE> file;
		bool bSuccess = false;
		try {
			bSuccess = DownloadFile(hWnd, nMessage, nVersion, eKind, file);
		} catch (...) {
		}
		if (bSuccess) {
			// not used by the window before it gets the message
			s_file.swap(file);
			s_eKind = eKind;
			s_nVersion = nVersion;
		}
		::PostMessage(hWnd, nMessage, DOWNLOAD_END, bSuccess ? 1 : 0);
	}).detach();
}

bool AreOtherWindowsOpen() {
	if (s_eKind == Kind_Portable) {
		return false; // they continue to work with the previous version
	}
	bool bFound = false;
	CString sPath = ExePath(), sName = sPath.Mid(sPath.ReverseFind(_T('\\')) + 1);
	HANDLE hSnapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hSnapshot != INVALID_HANDLE_VALUE) {
		PROCESSENTRY32 entry{ 0 };
		entry.dwSize = sizeof(entry);
		for (BOOL bNext = ::Process32First(hSnapshot, &entry); bNext && !bFound; bNext = ::Process32Next(hSnapshot, &entry)) {
			bFound = entry.th32ProcessID != ::GetCurrentProcessId() && sName.CompareNoCase(entry.szExeFile) == 0;
		}
		::CloseHandle(hSnapshot);
	}
	return bFound;
}

// Reads the EXE from the ZIP file as it is created for the releases: compressed, sizes in the header of the file
static bool Unzip(const std::vector<BYTE>& zip, std::vector<BYTE>& exe) {
	const std::string NAME = "SwiftPic.exe";
	const size_t HEADER = 30;
	size_t nPos = 0;
	while (nPos + HEADER <= zip.size() && memcmp(&zip[nPos], "PK\x03\x04", 4) == 0) {
		auto Read16 = [&](size_t nOffset) { return (size_t)zip[nPos + nOffset] | ((size_t)zip[nPos + nOffset + 1] << 8); };
		auto Read32 = [&](size_t nOffset) { return Read16(nOffset) | (Read16(nOffset + 2) << 16); };
		size_t nFlags = Read16(6), nMethod = Read16(8), nPacked = Read32(18), nUnpacked = Read32(22), nName = Read16(26);
		size_t nData = nPos + HEADER + nName + Read16(28);
		if ((nFlags & 9) != 0 || nData > zip.size() || nPacked > zip.size() - nData) {
			return false;
		}
		std::string sName((const char*)&zip[nPos] + HEADER, nName);
		if (nMethod == Z_DEFLATED && sName.size() >= NAME.size() && sName.compare(sName.size() - NAME.size(), NAME.size(), NAME) == 0) {
			if (nUnpacked < 1024 || nUnpacked > MAX_DOWNLOAD) return false;
			exe.resize(nUnpacked);
			z_stream stream{ 0 };
			stream.next_in = (Bytef*)&zip[nData];
			stream.avail_in = (uInt)nPacked;
			stream.next_out = &exe[0];
			stream.avail_out = (uInt)nUnpacked;
			if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
			int nResult = inflate(&stream, Z_FINISH);
			inflateEnd(&stream);
			return nResult == Z_STREAM_END && stream.total_out == nUnpacked && exe[0] == 'M' && exe[1] == 'Z';
		}
		nPos = nData + nPacked;
	}
	return false;
}

static bool WriteNewFile(LPCTSTR sFile, const std::vector<BYTE>& data) {
	HANDLE hFile = ::CreateFile(sFile, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE) return false;
	DWORD nWritten = 0;
	bool bSuccess = ::WriteFile(hFile, &data[0], (DWORD)data.size(), &nWritten, NULL) && nWritten == data.size() && ::FlushFileBuffers(hFile);
	::CloseHandle(hFile);
	if (!bSuccess) ::DeleteFile(sFile);
	return bSuccess;
}

static bool ReplaceExe() {
	CString sExe = ExePath(), sNew = sExe + _T(".new");
	std::vector<BYTE> exe;
	if (!Unzip(s_file, exe) || !WriteNewFile(sNew, exe)) {
		return false;
	}
	if (!::MoveFileEx(sExe, OldExePath(), MOVEFILE_REPLACE_EXISTING)) {
		::DeleteFile(sNew);
		return false;
	}
	if (!::MoveFile(sNew, sExe)) {
		::MoveFile(OldExePath(), sExe);
		::DeleteFile(sNew);
		return false;
	}
	return true;
}

static bool WriteSetup() {
	CString sFolder = SetupFolder();
	if (sFolder.IsEmpty()) return false;
	::CreateDirectory(sFolder, NULL);
	s_sSetup = sFolder + _T("SwiftPic-") + VersionText(s_nVersion) + _T("-x64-setup.exe");
	if (!WriteNewFile(s_sSetup, s_file)) return false;
	// check again what is on the disk, nobody can change it anymore
	s_hSetup = ::CreateFile(s_sSetup, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (s_hSetup == INVALID_HANDLE_VALUE) return false;
	std::vector<BYTE> check(s_file.size());
	DWORD nRead = 0;
	if (::GetFileSize(s_hSetup, NULL) != s_file.size() || !::ReadFile(s_hSetup, &check[0], (DWORD)check.size(), &nRead, NULL) || nRead != check.size() || check != s_file) {
		::CloseHandle(s_hSetup);
		s_hSetup = INVALID_HANDLE_VALUE;
		return false;
	}
	return true;
}

bool Prepare() {
	if (!s_bPrepared && !s_file.empty()) {
		s_bPrepared = (s_eKind == Kind_Portable) ? ReplaceExe() : WriteSetup();
	}
	return s_bPrepared;
}

void SetRestart(LPCTSTR sImageFile) {
	s_sImageFile = sImageFile;
	s_bRestart = s_bPrepared;
}

void StartNewVersion() {
	if (!s_bRestart) {
		return;
	}
	CString sProgram = ExePath(), sParameters;
	if (s_eKind == Kind_Portable) {
		if (!s_sImageFile.IsEmpty()) sParameters = _T(" \"") + s_sImageFile + _T("\"");
	} else {
		sProgram = s_sSetup;
		// shows its progress, but asks nothing. It asks for administrator rights itself if needed.
		sParameters = CString(_T(" /SILENT /NORESTART /RESTARTAPP ")) + ((s_eKind == Kind_AllUsers) ? _T("/ALLUSERS") : _T("/CURRENTUSER"));
		if (!s_sImageFile.IsEmpty()) sParameters += _T(" \"/OPENFILE=") + s_sImageFile + _T("\"");
	}
	CString sCommand = _T("\"") + sProgram + _T("\"") + sParameters;
	STARTUPINFO startupInfo{ 0 };
	startupInfo.cb = sizeof(startupInfo);
	PROCESS_INFORMATION processInfo{ 0 };
	if (::CreateProcess(sProgram, sCommand.GetBuffer(), NULL, NULL, FALSE, 0, NULL, Folder(sProgram), &startupInfo, &processInfo)) {
		::AllowSetForegroundWindow(processInfo.dwProcessId);
		::CloseHandle(processInfo.hThread);
		::CloseHandle(processInfo.hProcess);
	}
}

void RemoveOldFiles() {
	::DeleteFile(OldExePath()); // fails if the previous version is still running in another window
	CString sFolder = SetupFolder();
	if (!sFolder.IsEmpty() && ::GetFileAttributes(sFolder) != INVALID_FILE_ATTRIBUTES) {
		WIN32_FIND_DATA findData;
		HANDLE hFind = ::FindFirstFile(sFolder + _T("SwiftPic-*-x64-setup.exe"), &findData);
		if (hFind != INVALID_HANDLE_VALUE) {
			do {
				::DeleteFile(sFolder + findData.cFileName);
			} while (::FindNextFile(hFind, &findData));
			::FindClose(hFind);
		}
		::RemoveDirectory(sFolder);
	}
}

}
