#include "StdAfx.h"
#include "UpdateCheck.h"
#include "resource.h"
#include <winhttp.h>
#include <thread>

#pragma comment(lib, "winhttp.lib")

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

}
