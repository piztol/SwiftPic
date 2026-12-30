#pragma once

#include "HashCompareLPCTSTR.h"
#include <hash_map>
#include <vector>

using namespace stdext;

// Supports translation of texts from English to a target language using texts
// with (key, value) pairs and English text as key and translated text as value.
class CNLS
{
public:
	// Gets the codes of all languages with a translation, e.g. "de" or "zh-tw"
	static std::vector<CString> GetLanguages();

	// Reads the string table mapping strings from English to the language with the given ISO 639 code, "auto" for the language of Windows
	static void ReadStringTable(LPCTSTR sLanguageCode);
	// Translates a string, key is the English string, output the translated string
	static LPCTSTR GetString(LPCTSTR sString);

private:
	CNLS(void);
	~CNLS(void);

	static stdext::hash_map<LPCTSTR, LPCTSTR, CHashCompareLPCTSTR> sm_texts;
	static bool sm_bTableRead;
};
