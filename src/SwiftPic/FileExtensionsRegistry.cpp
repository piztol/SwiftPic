#include "StdAfx.h"
#include "FileExtensionsRegistry.h"
#include "Helpers.h"
#include "SettingsProvider.h"
#include "NLS.h"
#include "FileList.h"
#include "resource.h"
#include <shlobj.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

// The names contain the name of the settings, so that tests do not change the registration of the user
static CString ProgId() { return CString(Helpers::SettingsName()) + _T("ImageFile"); }
static CString ProgIdKey() { return _T("Software\\Classes\\") + ProgId(); }
static CString CapabilitiesKey() { return CString(_T("Software\\")) + Helpers::SettingsName() + _T("\\Capabilities"); }

///////////////////////////////////////////////////////////////////////////////////
// Helpers
///////////////////////////////////////////////////////////////////////////////////

// Auto closing registry key on destructor
class auto_hkey {
public:
	auto_hkey(HKEY hKey) {
		m_hKey = hKey;
	}
	~auto_hkey() {
		RegCloseKey(m_hKey);
	}
private:
	HKEY m_hKey;
};

// Gets a string value from the registry, given an open key and the name of the string value to get.
// If the name is NULL, the default value for the key is returned.
static bool GetRegistryStringValue(HKEY key, LPCTSTR name, CString & outValue) {
	DWORD type;
	const int buffsize = 512;
	TCHAR buff[buffsize];
	DWORD size = buffsize * sizeof(TCHAR);
	bool bOk = RegQueryValueEx(key, name, NULL, &type, (LPBYTE)&buff, &size) == ERROR_SUCCESS;
	bOk = bOk && (type == REG_SZ || type == REG_EXPAND_SZ);
	if (bOk) outValue = buff;
	return bOk;
}

// Checks if a registry key relative to the given root key has the specified string value.
// If expectedValue is NULL, it is just checked if the keyName exists.
static bool ExistsAndHasStringValue(HKEY root, LPCTSTR path, LPCTSTR keyName, LPCTSTR expectedValue) {
	HKEY key;
	if (RegOpenKeyEx(root, path, 0, KEY_READ, &key) == ERROR_SUCCESS) {
		CString value;
		bool bOk = GetRegistryStringValue(key, keyName, value);
		bOk = bOk && (expectedValue == NULL || _tcsicmp(value, expectedValue) == 0);
		RegCloseKey(key);
		return bOk;
	}
	return false;
}

// Sets a string value in the registry, given an open key and the name of the string value to set.
// If the name is NULL, the default value for the key is set.
static bool SetRegistryStringValue(HKEY key, LPCTSTR name, LPCTSTR stringValue) {
	return RegSetValueEx(key, name, 0, REG_SZ, (const BYTE *)stringValue, ((int)_tcslen(stringValue) + 1) * sizeof(TCHAR)) == ERROR_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////////
// Class definition
///////////////////////////////////////////////////////////////////////////////////

CString CFileExtensionsRegistration::GetStartupCommand() {
	CString startupCommand;
	startupCommand.Format(_T("\"%sSwiftPic.exe\" \"%%1\""), CSettingsProvider::This().GetEXEPath());
	return startupCommand;
}

bool CFileExtensionsRegistration::WriteFileIcon() {
	CString iconKey = ProgIdKey() + _T("\\DefaultIcon");
	CString icon;
	icon.Format(_T("\"%sSwiftPic.exe\",-%d"), CSettingsProvider::This().GetEXEPath(), IDI_IMAGEFILE);
	if (ExistsAndHasStringValue(m_root, iconKey, NULL, icon)) {
		return true;
	}
	if (!WriteStringValue(iconKey, NULL, icon)) {
		return false;
	}
	::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
	return true;
}

void CFileExtensionsRegistration::UpdateFileIcon() {
	if (ExistsAndHasStringValue(m_root, ProgIdKey() + _T("\\shell\\open\\command"), NULL, GetStartupCommand())) {
		WriteFileIcon();
	}
}

bool CFileExtensionsRegistration::IsRegisteredForAllUsers() {
	CString commandKey = ProgIdKey() + _T("\\shell\\open\\command");
	return ExistsAndHasStringValue(HKEY_LOCAL_MACHINE, commandKey, NULL, GetStartupCommand()) &&
		!ExistsAndHasStringValue(HKEY_CURRENT_USER, commandKey, NULL, NULL);
}

bool CFileExtensionsRegistration::Register(bool allUsers) {
	if (*Helpers::StoreAppId() != 0) {
		return true; // declared in the package
	}
	if (!allUsers && IsRegisteredForAllUsers()) {
		return true; // done by the installer
	}
	m_root = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;

	// ProgId
	if (!WriteStringValue(ProgIdKey() + _T("\\shell\\open\\command"), NULL, GetStartupCommand())) {
		return false;
	}
	if (!WriteFileIcon()) {
		return false;
	}

	// Set as RegisteredApplications and declare capabilities
	if (!WriteStringValue(_T("Software\\RegisteredApplications"), Helpers::SettingsName(), CapabilitiesKey())) {
		return false;
	}
	if (!WriteStringValue(CapabilitiesKey(), _T("ApplicationDescription"), 
		CNLS::GetString(_T("SwiftPic is a small and fast image viewer and editor.")))) {
		return false;
	}
	if (!WriteStringValue(CapabilitiesKey(), _T("ApplicationName"), _T("SwiftPic"))) {
		return false;
	}
	
	// Declare all supported file endings, without the ones of earlier versions
	::RegDeleteKey(m_root, CapabilitiesKey() + _T("\\FileAssociations"));
	CString fileEndings = CFileList::GetSupportedFileEndings();
	int length = fileEndings.GetLength();
	LPTSTR buffer = fileEndings.GetBuffer(length + 1);
	LPCTSTR fileEnding = buffer;
	for (int i = 0; i <= length; i++) {
		if (buffer[i] == _T(';') || buffer[i] == 0) {
			fileEnding++; // strip the *
			buffer[i] = 0;
			if (!WriteStringValue(CapabilitiesKey() + _T("\\FileAssociations"), fileEnding, ProgId())) {
				return false;
			}
			fileEnding = &(buffer[i + 1]); 
		}
	}
	fileEndings.ReleaseBuffer();

	::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
	return true;
}

CString CFileExtensionsRegistration::GetProgram(LPCTSTR extension, bool& isSwiftPic) {
	TCHAR text[MAX_PATH] = { 0 };
	DWORD size = MAX_PATH;
	LPCTSTR storeAppId = Helpers::StoreAppId();
	if (*storeAppId != 0) {
		const ASSOCSTR ASSOCSTR_APPID_ = (ASSOCSTR)21; // not defined in the headers for the WINVER that is used
		isSwiftPic = SUCCEEDED(::AssocQueryString(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_APPID_, extension, NULL, text, &size)) &&
			_tcsicmp(text, storeAppId) == 0;
	} else {
		isSwiftPic = SUCCEEDED(::AssocQueryString(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_EXECUTABLE, extension, NULL, text, &size)) &&
			_tcsicmp(::PathFindFileName(text), _T("SwiftPic.exe")) == 0;
	}
	if (isSwiftPic) {
		return _T("SwiftPic");
	}
	size = MAX_PATH;
	text[0] = 0;
	return SUCCEEDED(::AssocQueryString(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_FRIENDLYAPPNAME, extension, NULL, text, &size)) ? text : _T("");
}

// Name of the value with the previous program, also used by the uninstaller
static const LPCTSTR PREVIOUS_PROGID = _T("SwiftPic.Previous");

bool CFileExtensionsRegistration::SetProgram(LPCTSTR extension) {
	if (*Helpers::StoreAppId() != 0) {
		return false; // Windows keeps registry changes of Store apps private
	}
	CString choiceKey = CString(_T("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\")) + extension + _T("\\UserChoice");
	if (ExistsAndHasStringValue(HKEY_CURRENT_USER, choiceKey, _T("ProgId"), NULL)) {
		return false;
	}
	CString extensionKey = CString(_T("Software\\Classes\\")) + extension;
	if (ExistsAndHasStringValue(HKEY_CURRENT_USER, extensionKey, NULL, ProgId())) {
		return true;
	}
	HKEY key;
	if (RegCreateKeyEx(HKEY_CURRENT_USER, extensionKey, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &key, NULL) != ERROR_SUCCESS) {
		return false;
	}
	auto_hkey closeKey(key);
	CString previous;
	if (GetRegistryStringValue(key, NULL, previous) && !previous.IsEmpty()) {
		SetRegistryStringValue(key, PREVIOUS_PROGID, previous);
	}
	bool success = SetRegistryStringValue(key, NULL, ProgId());
	::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
	return success;
}

// Not defined in the headers for the WINVER that is used
MIDL_INTERFACE("1f76a169-f994-40ac-8fc8-0959e8874710")
IApplicationAssociationRegistrationUI_ : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE LaunchAdvancedAssociationUI(
		/* [string][in] */ __RPC__in_string LPCWSTR pszAppRegistryName) = 0;

};

void CFileExtensionsRegistration::LaunchApplicationAssociationDialog() {
	const GUID CLSID_ApplicationAssociationRegistrationUI_ = { 0x1968106d, 0xf3b5, 0x44cf, { 0x89, 0x0e, 0x11, 0x6f, 0xcb, 0x9e, 0xce, 0xf1 } };

	CString settingsPage = (*Helpers::StoreAppId() != 0) ? CString(_T("ms-settings:defaultapps?registeredAUMID=")) + Helpers::StoreAppId() :
		IsRegisteredForAllUsers() ? _T("ms-settings:defaultapps?registeredAppMachine=SwiftPic") : _T("ms-settings:defaultapps?registeredAppUser=SwiftPic");
	if ((INT_PTR)::ShellExecute(NULL, _T("open"), settingsPage, NULL, NULL, SW_SHOWNORMAL) > 32) {
		return;
	}

	IApplicationAssociationRegistrationUI_ *applicationAssociationRegistrationUI = NULL;

	::CoCreateInstance(CLSID_ApplicationAssociationRegistrationUI_,
		NULL,
		CLSCTX_INPROC_SERVER,
		__uuidof(IApplicationAssociationRegistrationUI_),
		(LPVOID*)&applicationAssociationRegistrationUI);

	if (applicationAssociationRegistrationUI) {
		applicationAssociationRegistrationUI->AddRef();
		applicationAssociationRegistrationUI->LaunchAdvancedAssociationUI(L"SwiftPic");
		applicationAssociationRegistrationUI->Release();
	}
}

bool CFileExtensionsRegistration::WriteStringValue(LPCTSTR path, LPCTSTR keyName, LPCTSTR value) {
	if (!ExistsAndHasStringValue(m_root, path, keyName, value)) {
		HKEY key;
		if (RegOpenKeyEx(m_root, path, 0, KEY_WRITE, &key) != ERROR_SUCCESS) {
			if (RegCreateKeyEx(m_root, path, 0, NULL, 0, KEY_WRITE | KEY_READ, NULL, &key, NULL) != ERROR_SUCCESS) {
				m_lastFailedRegistryKey = path;
				return false;
			}
		}

		bool canWrite = SetRegistryStringValue(key, keyName, value);
		if (!canWrite)
			m_lastFailedRegistryKey = CString(path) + _T('-') + ((keyName == NULL) ? _T("[Default]") : keyName);

		RegCloseKey(key);

		return canWrite;
	}
	// String value already exists and has the correct value
	return true;
}