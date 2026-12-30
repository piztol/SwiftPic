#include "StdAfx.h"
#include "NLS.h"
#include "SettingsProvider.h"
#include <string>

stdext::hash_map<LPCTSTR, LPCTSTR, CHashCompareLPCTSTR> CNLS::sm_texts;
bool CNLS::sm_bTableRead = false;


static LPCTSTR TRANSLATION_TYPE = _T("TRANSLATION");
static LPCTSTR TRANSLATION_PREFIX = _T("STRINGS_");

// The translations are resources of the program. A file strings_<code>.txt in the program folder is used instead if there is one.
static bool ReadTranslation(LPCTSTR sLanguageCode, std::string& sUtf8) {
	FILE* pFile = NULL;
	CString sFileName = CString(CSettingsProvider::This().GetEXEPath()) + _T("strings_") + sLanguageCode + _T(".txt");
	if (_tfopen_s(&pFile, sFileName, _T("rb")) == 0 && pFile != NULL) {
		char buffer[4096];
		size_t nRead;
		while ((nRead = fread(buffer, 1, sizeof(buffer), pFile)) > 0) {
			sUtf8.append(buffer, nRead);
		}
		fclose(pFile);
		return true;
	}

	CString sName = CString(TRANSLATION_PREFIX) + sLanguageCode;
	sName.Replace(_T('-'), _T('_'));
	sName.MakeUpper();
	HMODULE hModule = ::GetModuleHandle(NULL);
	HRSRC hResource = ::FindResource(hModule, sName, TRANSLATION_TYPE);
	if (hResource == NULL) {
		return false;
	}
	HGLOBAL hData = ::LoadResource(hModule, hResource);
	const char* pData = (hData == NULL) ? NULL : (const char*)::LockResource(hData);
	if (pData == NULL) {
		return false;
	}
	sUtf8.assign(pData, ::SizeofResource(hModule, hResource));
	return true;
}

static void AddLanguage(std::vector<CString>& languages, CString sCode) {
	for (size_t i = 0; i < languages.size(); i++) {
		if (languages[i].CompareNoCase(sCode) == 0) return;
	}
	languages.push_back(sCode);
}

static BOOL CALLBACK EnumTranslation(HMODULE /*hModule*/, LPCTSTR /*sType*/, LPTSTR sName, LONG_PTR lParam) {
	int nPrefixLen = (int)_tcslen(TRANSLATION_PREFIX);
	if (!IS_INTRESOURCE(sName) && _tcsncmp(sName, TRANSLATION_PREFIX, nPrefixLen) == 0) {
		CString sCode(sName + nPrefixLen);
		sCode.Replace(_T('_'), _T('-'));
		sCode.MakeLower();
		AddLanguage(*(std::vector<CString>*)lParam, sCode);
	}
	return TRUE;
}

std::vector<CString> CNLS::GetLanguages() {
	std::vector<CString> languages;
	::EnumResourceNames(::GetModuleHandle(NULL), TRANSLATION_TYPE, EnumTranslation, (LONG_PTR)&languages);
	CFindFile findFile;
	if (findFile.FindFile(CString(CSettingsProvider::This().GetEXEPath()) + _T("strings_*.txt"))) {
		do {
			CString sCode = findFile.GetFileTitle().Mid(8);
			if (!sCode.IsEmpty()) AddLanguage(languages, sCode);
		} while (findFile.FindNextFile());
	}
	return languages;
}

// ignores newlines, ignores invalid lines
void CNLS::ReadStringTable(LPCTSTR sLanguageCode) {
	std::string sUtf8;
	if (_tcsicmp(sLanguageCode, _T("auto")) == 0) {
		TCHAR sLanguage[16], sCountry[16];
		// the language Windows is displayed in, not the format for dates and numbers
		LCID displayLocale = MAKELCID(::GetUserDefaultUILanguage(), SORT_DEFAULT);
		::GetLocaleInfo(displayLocale, LOCALE_SISO639LANGNAME, sLanguage, _countof(sLanguage));
		::GetLocaleInfo(displayLocale, LOCALE_SISO3166CTRYNAME, sCountry, _countof(sCountry));
		if (!ReadTranslation(CString(sLanguage) + _T("-") + sCountry, sUtf8) && !ReadTranslation(sLanguage, sUtf8) &&
			// the only Portuguese translation is the Brazilian one
			(_tcsicmp(sLanguage, _T("pt")) != 0 || !ReadTranslation(_T("pt-br"), sUtf8))) {
			return;
		}
	} else if (!ReadTranslation(sLanguageCode, sUtf8)) {
		return;
	}

	size_t nStart = (sUtf8.compare(0, 3, "\xEF\xBB\xBF") == 0) ? 3 : 0;
	int nUtf8Len = (int)(sUtf8.size() - nStart);
	int nLen = ::MultiByteToWideChar(CP_UTF8, 0, sUtf8.data() + nStart, nUtf8Len, NULL, 0);
	if (nLen <= 0) {
		return;
	}
	TCHAR* pLineBuff = new TCHAR[nLen + 1];
	::MultiByteToWideChar(CP_UTF8, 0, sUtf8.data() + nStart, nUtf8Len, pLineBuff, nLen);
	pLineBuff[nLen] = 0;
	TCHAR* pRunning = pLineBuff;
	while (*pRunning != 0) {
		if (pRunning[0] == _T('/') && pRunning[1] == _T('/')) {
			// comment line, ignore
			while (*pRunning != 0 && *pRunning != _T('\n') && *pRunning != _T('\r')) {
				pRunning++;
			}
		} else {
			TCHAR* pStartLine = pRunning;
			while (*pRunning != _T('\t') && *pRunning != _T('\n') && *pRunning != 0) {
				pRunning++;
			}
			if (*pRunning == _T('\t')) {
				*pRunning = 0;
				pRunning++;
				TCHAR* pStartTranslated = pRunning;
				while (*pRunning != _T('\r') && *pRunning != _T('\n') && *pRunning != 0) {
					pRunning++;
				}
				bool bIncrement = (*pRunning != 0);
				*pRunning = 0;
				if (*pStartTranslated != 0) {
					// copy strings to permanent buffer
					int nTargetBuffSize = (int)(pRunning - pStartLine + 1);
					TCHAR* pTargetBuff = new TCHAR[nTargetBuffSize];
					memcpy(pTargetBuff, pStartLine, nTargetBuffSize*sizeof(TCHAR));
					TCHAR* pTranslated = pTargetBuff + (pStartTranslated - pStartLine);
					sm_texts[pTargetBuff] = pTranslated;
				}
				if (bIncrement) pRunning++;
			}
		}
		// go past newline, ingores empty lines
		while (*pRunning != 0 && (*pRunning == _T('\n') || *pRunning == _T('\r'))) {
			pRunning++;
		}
	}
	delete[] pLineBuff;

	sm_bTableRead = true;
}

LPCTSTR CNLS::GetString(LPCTSTR sString) {
	if (!sm_bTableRead) {
		return sString; // no translation available, use English
	}
	hash_map<LPCTSTR, LPCTSTR, CHashCompareLPCTSTR>::const_iterator iter;
	iter = sm_texts.find(sString);
	if (iter == sm_texts.end()) {
		return sString; // not found
	} else {
		return iter->second;
	}
}