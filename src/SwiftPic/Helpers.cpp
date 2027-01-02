#include "StdAfx.h"
#include "Helpers.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "immintrin.h"
#include "NLS.h"
#include "MultiMonitorSupport.h"
#include "JPEGImage.h"
#include "FileList.h"
#include "SettingsProvider.h"
#include <math.h>
#include <shlwapi.h>

namespace Helpers {

float ScreenScaling = -1.0f;

TCHAR CReplacePipe::sm_buffer[MAX_SIZE_REPLACE_PIPE];

CReplacePipe::CReplacePipe(LPCTSTR sText) {
	_tcsncpy_s(sm_buffer, MAX_SIZE_REPLACE_PIPE, sText, MAX_SIZE_REPLACE_PIPE);
	sm_buffer[MAX_SIZE_REPLACE_PIPE-1] = 0;
	TCHAR* pPtr = sm_buffer;
	while (*pPtr != 0) {
		if (*pPtr == _T('|')) *pPtr = 0;
		pPtr++;
	}
}

static TCHAR buffAppPath[MAX_PATH + 32] = _T("");

LPCTSTR SettingsName() {
	static TCHAR sName[32] = _T("");
	if (sName[0] == 0) {
		DWORD nLen = ::GetEnvironmentVariable(_T("SWIFTPIC_PROFILE"), sName, 32);
		if (nLen == 0 || nLen >= 32) _tcscpy_s(sName, 32, _T("SwiftPic"));
	}
	return sName;
}

LPCTSTR StoreAppId() {
	static const CString sAppId = []() -> CString {
		// Not declared in the headers for the WINVER that is used
		typedef LONG (WINAPI *PackageFunction)(UINT32*, PWSTR);
		HMODULE hKernel = ::GetModuleHandle(_T("kernel32.dll"));
		PackageFunction getPath = (PackageFunction)::GetProcAddress(hKernel, "GetCurrentPackagePath");
		PackageFunction getAppId = (PackageFunction)::GetProcAddress(hKernel, "GetCurrentApplicationUserModelId");
		WCHAR sPath[MAX_PATH], sId[256];
		TCHAR sExe[MAX_PATH];
		UINT32 nPath = MAX_PATH, nId = 256;
		DWORD nExe = ::GetModuleFileName(NULL, sExe, MAX_PATH);
		if (getPath == NULL || getAppId == NULL || getPath(&nPath, sPath) != ERROR_SUCCESS || getAppId(&nId, sId) != ERROR_SUCCESS ||
			nExe == 0 || nExe >= MAX_PATH) {
			return CString();
		}
		// A program started by a Store app gets the identity of that app, so the folder is compared, too
		CString sFolder = CString(sPath) + _T("\\");
		return (_tcsnicmp(sExe, sFolder, sFolder.GetLength()) == 0) ? CString(sId) : CString();
	}();
	return sAppId;
}

LPCTSTR AppDataPath() {
	if (buffAppPath[0] == 0) {
		::SHGetFolderPath(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT, buffAppPath);
		_tcscat_s(buffAppPath, MAX_PATH + 32, CString(_T("\\")) + SettingsName() + _T("\\"));
	}
	return buffAppPath;
}

CSize GetImageRect(int nWidth, int nHeight, int nScreenWidth, int nScreenHeight, 
					bool bAllowZoomIn, double & dZoom) {
	double dAR = max((double)nWidth/nScreenWidth, (double)nHeight/nScreenHeight);
	if (dAR <= 1.0 && !bAllowZoomIn) {
		dZoom = 1.0;
		return CSize(nWidth, nHeight);
	}
	dZoom = 1.0/dAR;
	dZoom = min(ZoomMax, dZoom);
	CSize size((int)(nWidth/dAR + 0.5), (int)(nHeight/dAR + 0.5));
	if (abs(size.cx - nScreenWidth) <= 1 && abs(size.cy - nScreenHeight) <= 1) {
		// allow 1 pixel tolerance to screen size - prefer screen size in this case to prevent another resize operation to fit image
		dZoom = (nScreenWidth > nScreenHeight) ? (double)nScreenWidth/nWidth : (double)nScreenHeight/nHeight;
		dZoom = min(ZoomMax, dZoom);
		return CSize(nScreenWidth, nScreenHeight);
	}
	return size;
}

CString SystemTimeToString(const SYSTEMTIME &time) {
	TCHAR sBufferDate[64];
	TCHAR sBufferDay[8];
	TCHAR sBufferTime[64];
	::GetDateFormat(LOCALE_USER_DEFAULT, 0, &time, _T("ddd"), sBufferDay, 8);
	::GetDateFormat(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &time, NULL, sBufferDate, 64);
	::GetTimeFormat(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &time, NULL, sBufferTime, 64);
	return CString(sBufferDay) + _T(" ") + sBufferDate + _T(" ") + sBufferTime;
}

CSize GetImageRect(int nWidth, int nHeight, int nScreenWidth, int nScreenHeight, EAutoZoomMode eAutoZoomMode, double & dZoom) {
	CSize newSize = GetImageRect(nWidth, nHeight, nScreenWidth, nScreenHeight,
		eAutoZoomMode == ZM_FitToScreen, dZoom);
	return CSize((int)(nWidth*dZoom + 0.5), (int)(nHeight*dZoom + 0.5));
}

CSize GetVirtualImageSize(CSize originalImageSize, CSize screenSize, EAutoZoomMode eAutoZoomMode, double & dZoom) {
	CSize newSize;
	if (dZoom < 0.0) {
		// zoom not set, interpret as 'fit to screen'
		// ---------------------------------------------
		newSize = Helpers::GetImageRect(originalImageSize.cx, originalImageSize.cy, screenSize.cx, screenSize.cy, eAutoZoomMode, dZoom);
	} else {
		// zoom set, use this value for the new size
		// ---------------------------------------------
		newSize = CSize((int)(originalImageSize.cx * dZoom + 0.5), (int)(originalImageSize.cy * dZoom + 0.5));
	}
	newSize.cx = max(1, min(65535, newSize.cx));
	newSize.cy = max(1, min(65535, newSize.cy));
	return newSize;
}

CPoint LimitOffsets(const CPoint& offsets, const CSize & rectSize, const CSize & outerRect) {
	int nMaxOffsetX = (outerRect.cx - rectSize.cx)/2;
	nMaxOffsetX = max(0, nMaxOffsetX);
	int nMaxOffsetY = (outerRect.cy - rectSize.cy)/2;
	nMaxOffsetY = max(0, nMaxOffsetY);
	return CPoint(max(-nMaxOffsetX, min(+nMaxOffsetX, offsets.x)), max(-nMaxOffsetY, min(+nMaxOffsetY, offsets.y)));
}

CRect InflateRect(const CRect& rect, float fAmount) {
	CRect r(rect);
	int nAmount = (int)(fAmount * r.Width());
	r.InflateRect(-nAmount, -nAmount);
	return ((r.Height() & 1) == 1) ? CRect(r.left, r.top, r.right, r.bottom - 1) : r;
}

CRect FitRectIntoRect(CSize size, CRect fitRect) {
	double ratioSource = (double)size.cx / size.cy;
	double ratioTarget = (double)fitRect.Width() / fitRect.Height();
	if (ratioSource > ratioTarget) {
		// fit x
		int targetHeight = Helpers::RoundToInt(fitRect.Width() / ratioSource);
		int startY = fitRect.top + (fitRect.Height() - targetHeight) / 2;
		return CRect(fitRect.left, startY, fitRect.right, startY + targetHeight);
	} else {
		// fit y
		int targetWidth = Helpers::RoundToInt(fitRect.Height() * ratioSource);
		int startX = fitRect.left + (fitRect.Width() - targetWidth) / 2;
		return CRect(startX, fitRect.top, startX + targetWidth, fitRect.bottom);
	}
}

CRect FillRectAroundRect(CSize size, CRect fillRect) {
	double ratioSource = (double)size.cx / size.cy;
	double ratioTarget = (double)fillRect.Width() / fillRect.Height();
	if (ratioSource > ratioTarget) {
		// fill height
		int targetWidth = Helpers::RoundToInt(fillRect.Height() * ratioSource);
		int startX = fillRect.left + (fillRect.Width() - targetWidth) / 2;
		return CRect(startX, fillRect.top, startX + targetWidth, fillRect.bottom);
	} else {
		// fill width
		int targetHeight = Helpers::RoundToInt(fillRect.Width() / ratioSource);
		int startY = fillRect.top + (fillRect.Height() - targetHeight) / 2;
		return CRect(fillRect.left, startY, fillRect.right, startY + targetHeight);
	}
}

void GetZoomParameters(float & fZoom, CPoint & offsets, CSize imageSize, CSize windowSize, CRect zoomRect) {
	int nZoomWidth = zoomRect.Width();
	int nZoomHeight = zoomRect.Height();

	bool bTakeW = ((float)windowSize.cx/windowSize.cy < (float)nZoomWidth/nZoomHeight);
	if (bTakeW) {
		// Width is dominating
		fZoom = (float)windowSize.cx/nZoomWidth;
	} else {
		// Height is dominating
		fZoom = (float)windowSize.cy/nZoomHeight;
	}
	if (fZoom < 0.0001 || fZoom > Helpers::ZoomMax) {
		fZoom = -1.0f;
		return;
	}

	int nZoomRectMiddleX = (zoomRect.right + zoomRect.left)/2;
	int nOffsetX = Helpers::RoundToInt(fZoom*imageSize.cx*0.5 - fZoom*nZoomRectMiddleX);

	int nZoomRectMiddleY = (zoomRect.bottom + zoomRect.top)/2;
	int nOffsetY = Helpers::RoundToInt(fZoom*imageSize.cy*0.5 - fZoom*nZoomRectMiddleY);

	offsets = CPoint(nOffsetX, nOffsetY);
}

#ifdef _WIN64
static CPUType ProbeSSEorAVX2() {
	__try {
		// check if CPU supports AVX and the xgetbv instruction
		int abcd[4];
		__cpuid(abcd, 1);
		if ((abcd[2] & 0x18000000) != 0x18000000) // AVX and OSXSAVE bits
			return CPU_SSE;
		if ((abcd[2] & 0x04000000) == 0) // XSAVE bit, support for xgetbv
			return CPU_SSE;

		// check if operating system supports AVX(2)
		unsigned long long xcr0 = _xgetbv(0);
		if ((xcr0 & 6) != 6)
			return CPU_SSE; // nope, only use SSE

		// check if AVX2 instructions are supported
		const int AVX2BITMASK = 1 << 5;
		__cpuidex(abcd, 7, 0);
		return (abcd[1] & AVX2BITMASK) ? CPU_AVX2 : CPU_SSE;
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
		return CPU_SSE;
	}
}
#endif

CPUType ProbeCPU(void) {
	static CPUType cpuType = CPU_Unknown;
	if (cpuType != CPU_Unknown) {
		return cpuType;
	}

#ifdef _WIN64
	return ProbeSSEorAVX2(); // 64 bit always supports at least SSE
#else
	// Structured exception handling is mandatory, try/catch(...) does not catch such severe stuff.
	cpuType = CPU_Generic;
	__try {
		uint32 FeatureMask;
		_asm {
			mov eax, 1
			cpuid
			mov FeatureMask, edx
		}
		if ((FeatureMask & (1 << 26)) != 0) {
			cpuType = CPU_SSE; // this means SSE2
		} else if ((FeatureMask & (1 << 25)) != 0) {
			cpuType = CPU_MMX; // yes, we need SSE as the pmax/pmin stuff was coming with the PIII and SSE
		} else {
			// last chance - check if AMD and if yes, test for AMD MMX extensions that also implement pmax/pmin
			_asm {
				mov eax, 0
				cpuid
				cmp ebx, 0x68747541 // is AMD processor?
				jne GiveUp
				mov eax, 0x80000001
				cpuid
				mov FeatureMask, edx
GiveUp:
				mov FeatureMask, 0
			}
			if ((FeatureMask & (1 << 22)) != 0) {
				cpuType = CPU_MMX; // extended AMD MMX instructions
			}
		}
		
	} __except ( EXCEPTION_EXECUTE_HANDLER ) {
		// even CPUID is not supported, use generic code
		return cpuType;
	}
	return cpuType;
#endif
}

// returns if the CPU supports some form of hardware multiprocessing, e.g. hyperthreading or multicore
static bool CPUSupportsHWMultiprocessing(void) {   
	if (ProbeCPU() >= CPU_SSE) {
		int output[4];
		__cpuid(output, 1);
		return (output[3] & 0x10000000);
	} else {
		return false;
	}  
}

int NumCoresPerPhysicalProc(void) {
	if (!CPUSupportsHWMultiprocessing()) {
		return 1;
	}

	int output[4];

	// check if cpuid supports leaf 4
	__cpuid(output, 0);
	if (output[0] < 4)
		return 1; // not support, single core

	// start with index = 0; Leaf 4 reports
	__cpuidex(output, 4, 0);

	return (int)((output[0] & 0xFC000000) >> 26) + 1;
}

bool PatternMatch(LPCTSTR & sMatchingPattern, LPCTSTR sString, LPCTSTR sPattern) {
	sMatchingPattern = NULL;
	if (sString == NULL || sPattern == NULL || *sPattern == 0) return false;
	LPCTSTR pInStr = sString;
	LPCTSTR pInPat = sPattern;
	while (*pInPat != 0) {
		bool bThisPatternFails = false;
		while (*pInPat == _T(';')) pInPat++; // skip sequences of separators
		sMatchingPattern = pInPat;
		while (*pInPat != 0 && *pInPat != _T(';')) {
			bool bAsterix = false;
			if (*pInPat == _T('*')) {
				pInPat++;
				bAsterix = true;
			}
			LPCTSTR pPatStart = pInPat;
			while (*pPatStart != 0 && *pPatStart != _T('*') && *pPatStart != _T(';')) pPatStart++;
			int nPatLen = (int)(pPatStart - pInPat);
			if (nPatLen > 0) {
				if (bAsterix) {
					while (*pInStr != 0 && _tcsnicmp(pInPat, pInStr, nPatLen) != 0) pInStr++;
					if (*pInStr == 0) {
						bThisPatternFails = true;
						while (*pInPat != 0 && *pInPat != _T(';')) pInPat++;
					} else {
						pInStr += nPatLen;
						pInPat += nPatLen;
					}
				} else {
					if (_tcsnicmp(pInPat, pInStr, nPatLen) != 0) {
						bThisPatternFails = true;
						while (*pInPat != 0 && *pInPat != _T(';')) pInPat++;
					} else {
						pInStr += nPatLen;
						pInPat += nPatLen;
					}
				}
			}
		}
		if (!bThisPatternFails) return true;
		pInStr = sString;
		if (*pInPat != 0) pInPat++;
	}
	return false;
}

int FindMoreSpecificPattern(LPCTSTR sPattern1, LPCTSTR sPattern2) {
	if (sPattern1 == NULL) {
		return (sPattern2 == NULL) ? 0 : -1;
	} else if (sPattern2 == NULL) {
		return 1;
	}
	while (*sPattern1 != 0 && *sPattern1 != _T(';') && *sPattern2 != 0 && *sPattern2 != _T(';') &&
		_totlower(*sPattern1) == _totlower(*sPattern2)) {
		sPattern1++;
		sPattern2++;
	}
	if (*sPattern1 == 0 || *sPattern1 == _T(';')) {
		if (*sPattern2 == 0 || *sPattern2 == _T(';')) {
			return 0; // no one is more specific
		} else {
			return -1; // sPattern2 is more specific
		}
	} else if (*sPattern2 == 0 || *sPattern2 == _T(';')) {
		return 1; // sPattern1 is more specific
	} else {
		if (*sPattern1 == _T('*')) {
			return -1; // pattern 1 accepts any char, thus sPattern2 is more specific
		} else if (*sPattern2 == _T('*')) {
			return 1; // sPattern1 is more specific
		}
		return 0;
	}
}

// calculate CRT table
void CalcCRCTable(unsigned int crc_table[256]) {
	 for (int n = 0; n < 256; n++) {
	   unsigned int c = (unsigned int) n;
	   for (int k = 0; k < 8; k++) {
		 if (c & 1)
		   c = 0xedb88320L ^ (c >> 1);
		 else
		   c = c >> 1;
	   }
	   crc_table[n] = c;
	 }
}

void* FindJPEGMarker(void* pJPEGStream, int nStreamLength, unsigned char nMarker) {
	uint8* pStream = (uint8*) pJPEGStream;
	if (pStream == NULL || nStreamLength < 3 || pStream[0] != 0xFF || pStream[1] != 0xD8) {
		return NULL; // not a JPEG
	}
	int nIndex = 2;
	do {
		if (pStream[nIndex] == 0xFF) {
			// block header found, skip padding bytes
			while (nIndex < nStreamLength && pStream[nIndex] == 0xFF) nIndex++;
			if (nIndex >= nStreamLength) {
				break;
			}
			if (pStream[nIndex] == 0 || pStream[nIndex] == nMarker) {
				break; // 0xFF 0x00 is part of pixel block, break
			} else {
				// it's a block marker, read length of block and skip the block
				nIndex++;
				if (nIndex+1 < nStreamLength) {
					nIndex += pStream[nIndex]*256 + pStream[nIndex+1];
				} else {
					nIndex = nStreamLength;
				}
			}
		} else {
			break; // block with pixel data found, start hashing from here
		}
	} while (nIndex < nStreamLength);

	if (nIndex >= nStreamLength) {
		// end of stream reached without finding the marker, the length of the last block can point beyond the stream
		return (nMarker == 0) ? &(pStream[nStreamLength - 1]) : NULL;
	}

	if (nMarker == 0 || (pStream[nIndex] == nMarker && pStream[nIndex-1] == 0xFF)) {
		return &(pStream[nIndex-1]); // place on marker start
	} else {
		return NULL;
	}
}

void* FindEXIFBlock(void* pJPEGStream, int nStreamLength) {
	const int EXIF_HEADER_SIZE = 10; // marker, block length and "Exif\0\0"
	uint8* pStream = (uint8*)pJPEGStream;
	if (pStream == NULL || nStreamLength < 2 || pStream[0] != 0xFF || pStream[1] != 0xD8) {
		return NULL; // not a JPEG
	}
	// XMP data uses the same marker and can come first
	int nIndex = 2;
	while (nStreamLength - nIndex >= EXIF_HEADER_SIZE && pStream[nIndex] == 0xFF) {
		uint8 nMarker = pStream[nIndex + 1];
		if (nMarker == 0xFF) {
			nIndex++; // padding
			continue;
		}
		if (nMarker == 0 || nMarker == 0xD9 || nMarker == 0xDA) {
			break; // end of the header
		}
		int nBlockSize = pStream[nIndex + 2] * 256 + pStream[nIndex + 3] + 2;
		if (nBlockSize < 4 || nBlockSize > nStreamLength - nIndex) {
			break; // truncated or corrupt
		}
		if (nMarker == 0xE1 && nBlockSize >= EXIF_HEADER_SIZE && memcmp(pStream + nIndex + 4, "Exif", 4) == 0) {
			return pStream + nIndex;
		}
		nIndex += nBlockSize;
	}
	return NULL;
}

__int64 CalculateJPEGFileHash(void* pJPEGStream, int nStreamLength) {
	uint8* pStream = (uint8*) pJPEGStream;
	void* pPixelStart = FindJPEGMarker(pJPEGStream, nStreamLength, 0);
	if (pPixelStart == NULL) {
		return 0;
	}
	int nIndex = (int)((uint8*)pPixelStart - (uint8*)pJPEGStream + 1);
	
	// take whole stream in case of inconsistency or if remaining part is too small
	if (nStreamLength - nIndex < 4) {
		nIndex = 0;
		assert(false);
	}

	// now we can calculate the hash over the compressed pixel data
	// do not look at every byte due to performance reasons
	const int nTotalLookups = 10000;
	int nIncrement = (nStreamLength - nIndex)/nTotalLookups;
	nIncrement = max(1, nIncrement);

	unsigned int crc_table[256];
	CalcCRCTable(crc_table);
	uint32 crcValue = 0xffffffff;
	unsigned int sumValue = 0;
	while (nIndex < nStreamLength) {
		sumValue += pStream[nIndex];
		crcValue = crc_table[(crcValue ^ pStream[nIndex]) & 0xff] ^ (crcValue >> 8);
		nIndex += nIncrement;
	}

	return ((__int64)crcValue << 32) + sumValue;
}

CString TryConvertFromUTF8(uint8* pComment, int nLengthInBytes) {
	wchar_t* pCommentUnicode = new wchar_t[nLengthInBytes + 1];
	char* pCommentBack = new char[nLengthInBytes + 1];
	CString result;
	int nCharsConverted = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (LPCSTR)pComment, nLengthInBytes, pCommentUnicode, nLengthInBytes);
	if (nCharsConverted > 0) {
		pCommentUnicode[nCharsConverted] = 0;
		if (::WideCharToMultiByte(CP_UTF8, 0, pCommentUnicode, -1, pCommentBack, nLengthInBytes + 1, NULL , NULL) > 0) {
			if (memcmp(pComment, pCommentBack, nLengthInBytes) == 0) {
				result = CString((LPCWSTR)pCommentUnicode);
			}
		}
	}
	delete[] pCommentUnicode;
	delete[] pCommentBack;
	return result;
}

// Finds the comment in the JPEG stream, returns NULL if there is none or if it is not completely in the stream
static uint8* FindJPEGCommentText(void* pJPEGStream, int nStreamLength, int& nCommentLen) {
	uint8* pCommentSeg = (uint8*)FindJPEGMarker(pJPEGStream, nStreamLength, 0xFE);
	if (pCommentSeg == NULL) {
		return NULL;
	}
	int nBytesLeft = nStreamLength - (int)(pCommentSeg - (uint8*)pJPEGStream) - 4; // 4: marker and segment length
	if (nBytesLeft <= 0) {
		return NULL;
	}
	nCommentLen = pCommentSeg[2]*256 + pCommentSeg[3] - 2;
	return (nCommentLen <= 0 || nCommentLen > nBytesLeft) ? NULL : pCommentSeg + 4;
}

CString GetJPEGComment(void* pJPEGStream, int nStreamLength) {
	int nCommentLen;
	uint8* pComment = FindJPEGCommentText(pJPEGStream, nStreamLength, nCommentLen);
	if (pComment == NULL) {
		return CString("");
	}

	if (nCommentLen > 2 && (nCommentLen & 1) == 0) {
		if (pComment[0] == 0xFF && pComment[1] == 0xFE) {
			// UTF16 little endian
			return CString((LPCWSTR)&(pComment[2]), (nCommentLen - 2) / 2);
		} else if (pComment[0] == 0xFE && pComment[1] == 0xFF) {
			// UTF16 big endian -> cannot read
			return CString("");
		}
	}

	CString sConvertedFromUTF8 = TryConvertFromUTF8(pComment, nCommentLen);
	if (!sConvertedFromUTF8.IsEmpty()) {
		return (sConvertedFromUTF8.Find(_T("Intel(R) JPEG Library")) != -1) ? CString("") : sConvertedFromUTF8;
	}

	// check if this is a reasonable string - it must contain enough characters between a and z and A and Z
	if (nCommentLen < 7) {
		return CString(""); // cannot check for such short strings, do not use
	}
	int nGoodChars = 0;
	for (int i = 0; i < nCommentLen; i++) {
		uint8 ch = pComment[i];
		if (ch >= 'a' && ch <= 'z' ||  ch >= 'A' && ch <= 'Z' || ch == ' ' || ch == ',' || ch == '.' || ch >= '0' && ch <= '9') {
			nGoodChars++;
		}
	}
	// The Intel lib puts this useless comment into each JPEG it writes - filter this out as nobody is interested in that...
	CString sComment((LPCSTR)pComment, nCommentLen);
	if (nCommentLen > 20 && sComment.Find(_T("Intel(R) JPEG Library")) != -1) {
		return CString("");
	}

	return (nGoodChars > nCommentLen * 8 / 10) ? sComment : CString("");
}

void ClearJPEGComment(void* pJPEGStream, int nStreamLength) {
	int nCommentLen;
	uint8* pComment = FindJPEGCommentText(pJPEGStream, nStreamLength, nCommentLen);
	if (pComment != NULL) {
		memset(pComment, 0, nCommentLen);
	}
}

double GetExactTickCount() {
	static __int64 nFrequency = -1;
	if (nFrequency == -1) {
		if (!::QueryPerformanceFrequency((LARGE_INTEGER*)&nFrequency)) {
			nFrequency = 0;
		}
	}
	if (nFrequency == 0) {
		return ::GetTickCount();
	} else {
		__int64 nCounter;
		::QueryPerformanceCounter((LARGE_INTEGER*)&nCounter);
		return (1000*(double)nCounter)/nFrequency;
	}
}

int GetWindowCaptionSize() {
	return HelpersGUI::GetSystemMetricsForScreen(SM_CYCAPTION);
}

CSize GetTotalBorderSize() {
	const int SM_CXP_ADDEDBORDER = 92;  // in MSDN this is SM_CXPADDEDBORDER, but for some reason it's not always available depending on configuration
	int nBorderWidth = (HelpersGUI::GetSystemMetricsForScreen(SM_CXSIZEFRAME) + HelpersGUI::GetSystemMetricsForScreen(SM_CXP_ADDEDBORDER)) * 2;
	int nBorderHeight = (HelpersGUI::GetSystemMetricsForScreen(SM_CYSIZEFRAME) + HelpersGUI::GetSystemMetricsForScreen(SM_CXP_ADDEDBORDER)) * 2 + HelpersGUI::GetSystemMetricsForScreen(SM_CYCAPTION);
	return CSize(nBorderWidth, nBorderHeight);
}

CRect GetWindowRectMatchingImageSize(HWND hWnd, CSize minSize, CSize maxSize, double& dZoom, CJPEGImage* pImage, bool bForceCenterWindow, bool bKeepAspectRatio) {
	int nOrigWidth = (pImage == NULL) ? ::GetSystemMetrics(SM_CXSCREEN) / 2 : pImage->FullSize().cx;
	int nOrigWidthUnzoomed = nOrigWidth;
	int nOrigHeight = (pImage == NULL) ? ::GetSystemMetrics(SM_CYSCREEN) / 2 : pImage->FullSize().cy;
	if (pImage == NULL) {
		nOrigWidthUnzoomed = nOrigWidth = min(nOrigWidth, nOrigHeight * 16 / 9); // not wider than usual on ultra-wide monitors
	}
	if (dZoom == ZoomMax) {
		// NOTE: somewhat hacky, but the original code did not account for ZoomMax == DBL_MAX, causing overflows
		//       This workaround artificially calculates an image that is == the maximum allowed dimensions,
		//       so as to not overflow int or double
		//
		// when dZoom was unbounded to DBL_MAX in 1.1.44, doing any arithmetic would cause the nOrig* to overflow
		// So just set to scaled maximum allowed image dimension on one side
		// the math below will not overflow, and it stays within the bounds of an integer
		if (nOrigWidth == nOrigHeight) {
			// ratio is 1:1
			nOrigWidth = nOrigHeight = MAX_IMAGE_DIMENSION;
		} else if (nOrigWidth > nOrigHeight) {
			// wider than high
			nOrigHeight = (int)((double)nOrigHeight / nOrigWidth * MAX_IMAGE_DIMENSION);  // max * height/width ratio
			nOrigWidth = MAX_IMAGE_DIMENSION;
		} else {
			// higher than wide
			nOrigWidth = (int)((double)nOrigWidth / nOrigHeight * MAX_IMAGE_DIMENSION);  // max * width/height ratio
			nOrigHeight = MAX_IMAGE_DIMENSION;
		}
	} else if (dZoom > 0) {
		nOrigWidth = (int)(nOrigWidth * dZoom + 0.5);
		nOrigHeight = (int)(nOrigHeight * dZoom + 0.5);
	}

	CSize borderSize = GetTotalBorderSize();
	// The docked panels need space around the image
	CSize dockedSize = HelpersGUI::GetRequestedDockedSize();
	borderSize.cx += dockedSize.cx;
	borderSize.cy += dockedSize.cy;
	minSize.cx += dockedSize.cx;
	minSize.cy += dockedSize.cy;

	int nRequiredWidth = borderSize.cx + nOrigWidth;
	int nRequiredHeight = borderSize.cy + nOrigHeight;
	CRect workingArea = CMultiMonitorSupport::GetWorkingRect(hWnd);
	// a small image is shown with a margin, so that all buttons and most of the side panel are visible
	minSize.cx = max(minSize.cx, min(workingArea.Width(), HelpersGUI::ScaleToScreen(1000)));
	minSize.cy = max(minSize.cy, min(workingArea.Height(), HelpersGUI::ScaleToScreen(720)));
	if (bKeepAspectRatio && (nRequiredWidth > workingArea.Width() || nRequiredHeight > workingArea.Height())) {
		double dZoom;
		CSize imageRect = Helpers::GetImageRect(nOrigWidth, nOrigHeight, 
			min(maxSize.cx, workingArea.Width() - borderSize.cx),
			min(maxSize.cy, workingArea.Height() - borderSize.cy),
			false, dZoom);
		nRequiredWidth = imageRect.cx + borderSize.cx;
		nRequiredHeight = imageRect.cy + borderSize.cy;
	} else {
		nRequiredWidth = min(maxSize.cx, min(workingArea.Width(), nRequiredWidth));
		nRequiredHeight = min(maxSize.cy, min(workingArea.Height(), nRequiredHeight));
	}
	nRequiredWidth = max(minSize.cx, nRequiredWidth);
	nRequiredHeight = max(minSize.cy, nRequiredHeight);
	dZoom = ((double)(nRequiredWidth - borderSize.cx)) / nOrigWidthUnzoomed;
	CRect wndRect;
	::GetWindowRect(hWnd, &wndRect);
	int nNewLeft = (wndRect.left + wndRect.right - nRequiredWidth) / 2;
	int nNewTop = (wndRect.top + wndRect.bottom - nRequiredHeight) / 2;
	nNewLeft = max(workingArea.left, min(workingArea.right - nRequiredWidth, nNewLeft));
	nNewTop = max(workingArea.top, min(workingArea.bottom - nRequiredHeight, nNewTop));

	if (!bForceCenterWindow) {
		return CRect(CPoint(nNewLeft, nNewTop), CSize(nRequiredWidth, nRequiredHeight));
	} else {
		return CRect(CPoint(workingArea.left + (workingArea.Width() - nRequiredWidth) / 2, workingArea.top + (workingArea.Height() - nRequiredHeight) / 2), CSize(nRequiredWidth, nRequiredHeight));
	}
}

CRect CalculateMaxIncludedRectKeepAR(const CTrapezoid& trapezoid, double dAspectRatio) {
	int w1 = trapezoid.x1e - trapezoid.x1s;
	int w2 = trapezoid.x2e - trapezoid.x2s;
	if ((trapezoid.x1s >= trapezoid.x2s && trapezoid.x1e <= trapezoid.x2e) || (trapezoid.x1s <= trapezoid.x2s && trapezoid.x1e >= trapezoid.x2e)) {
		int h = trapezoid.y2 - trapezoid.y1;
		double dTerm = (double)(w2 - w1)/h;
		bool bPyramid = w1 < w2;
		double dY =  bPyramid ? (dAspectRatio * h - w1)/(dAspectRatio + dTerm) : w1/(dAspectRatio - dTerm);
		double dAlpha = dY/h;
		double dX = (trapezoid.x2s - trapezoid.x1s)*dAlpha;
		dX += trapezoid.x1s;
		dY += trapezoid.y1;
		return CRect((int)(dX + 0.5), bPyramid ? (int)(dY + 0.5) : trapezoid.y1, 
			(int)(trapezoid.x1e + (trapezoid.x2e - trapezoid.x1e)*dAlpha + 0.5), bPyramid ? trapezoid.y2 : (int)(dY + 0.5));
	}
	if (trapezoid.x1s < trapezoid.x2s) {
		if (w1 < w2) 
			return CalculateMaxIncludedRectKeepAR(CTrapezoid(trapezoid.x2s, trapezoid.x1e, trapezoid.y1, trapezoid.x2s, trapezoid.x2e, trapezoid.y2), dAspectRatio);
		else
			return CalculateMaxIncludedRectKeepAR(CTrapezoid(trapezoid.x1s, trapezoid.x1e, trapezoid.y1, trapezoid.x2s, trapezoid.x1e, trapezoid.y2), dAspectRatio);
	} else {
		if (w1 < w2) 
			return CalculateMaxIncludedRectKeepAR(CTrapezoid(trapezoid.x1s, trapezoid.x2e, trapezoid.y1, trapezoid.x2s, trapezoid.x2e, trapezoid.y2), dAspectRatio);
		else
			return CalculateMaxIncludedRectKeepAR(CTrapezoid(trapezoid.x1s, trapezoid.x1e, trapezoid.y1, trapezoid.x1s, trapezoid.x2e, trapezoid.y2), dAspectRatio);
	}
}

CSize GetMaxClientSize(HWND hWnd) {
	CRect workingArea = CMultiMonitorSupport::GetWorkingRect(hWnd);
	CSize borderSize = GetTotalBorderSize();
	CSize dockedSize = HelpersGUI::GetRequestedDockedSize();
	return CSize(workingArea.Width() - borderSize.cx - dockedSize.cx, workingArea.Height() - borderSize.cy - dockedSize.cy);
}

static bool IsInFileEndingList(LPCTSTR sFileEndings, LPCTSTR sEnding) {
	const int BUFFER_SIZE = 256;
	TCHAR buffer[BUFFER_SIZE];
	_tcsncpy_s(buffer, BUFFER_SIZE, sFileEndings, _TRUNCATE);
	LPTSTR sStart = buffer, sCurrent = buffer;
	while (*sCurrent != 0) {
		while (*sCurrent != 0 && *sCurrent != _T(';')) {
			sCurrent++;
		}
		if (*sCurrent == _T(';')) {
			*sCurrent = 0;
			sCurrent++;
		}
		if (_tcsicmp(sStart + 1, sEnding - 1) == 0) {
			return true;
		}
		sStart = sCurrent;
	}
	return false;
}

EImageFormat GetImageFormat(LPCTSTR sFileName) {
	LPCTSTR sEnding = _tcsrchr(sFileName, _T('.'));
	if (sEnding != NULL) {
		sEnding += 1;
		if (_tcsicmp(sEnding, _T("JPG")) == 0 || _tcsicmp(sEnding, _T("JPEG")) == 0 || _tcsicmp(sEnding, _T("JFIF")) == 0) {
			return IF_JPEG;
		} else if (_tcsicmp(sEnding, _T("BMP")) == 0) {
			return IF_WindowsBMP;
		} else if (_tcsicmp(sEnding, _T("PNG")) == 0) {
			return IF_PNG;
		} else if (_tcsicmp(sEnding, _T("TIF")) == 0 || _tcsicmp(sEnding, _T("TIFF")) == 0) {
			return IF_TIFF;
		} else if (_tcsicmp(sEnding, _T("WEBP")) == 0) {
			return IF_WEBP;
		} else if (_tcsicmp(sEnding, _T("JXL")) == 0) {
			return IF_JXL;
		} else if (_tcsicmp(sEnding, _T("AVIF")) == 0) {
			return IF_AVIF;
		} else if (_tcsicmp(sEnding, _T("HEIF")) == 0 || _tcsicmp(sEnding, _T("HEIC")) == 0 || _tcsicmp(sEnding, _T("HIF")) == 0) {
			return IF_HEIF;
		} else if (_tcsicmp(sEnding, _T("PSD")) == 0) {
			return IF_PSD;
		} else if (_tcsicmp(sEnding, _T("ICO")) == 0) {
			return IF_ICO;
		} else if (IsInFileEndingList(CSettingsProvider::This().FileEndingsRAW(), sEnding)) {
			return IF_CameraRAW;
		}
	}
	return IF_Unknown;
}

CString GetFileSizeText(LPCTSTR sFileName) {
	WIN32_FILE_ATTRIBUTE_DATA fileData;
	TCHAR sText[32];
	if (sFileName == NULL || !::GetFileAttributesEx(sFileName, GetFileExInfoStandard, &fileData) ||
		::StrFormatByteSizeW(((__int64)fileData.nFileSizeHigh << 32) + fileData.nFileSizeLow, sText, _countof(sText)) == NULL) {
		return CString();
	}
	return CString(sText);
}

static const struct { EImageFormat Format; LPCTSTR Name; LPCTSTR Ending; } FORMATS[] = {
	{ IF_JPEG, _T("JPEG"), _T("jpg") }, { IF_WindowsBMP, _T("BMP"), _T("bmp") }, { IF_PNG, _T("PNG"), _T("png") }, { IF_GIF, _T("GIF"), _T("gif") },
	{ IF_TIFF, _T("TIFF"), _T("tif") }, { IF_WEBP, _T("WebP"), _T("webp") }, { IF_JXL, _T("JPEG XL"), _T("jxl") }, { IF_HEIF, _T("HEIC"), _T("heic") },
	{ IF_AVIF, _T("AVIF"), _T("avif") }, { IF_PSD, _T("PSD"), _T("psd") }, { IF_ICO, _T("ICO"), _T("ico") }
};

CString GetFormatName(EImageFormat eFormat, LPCTSTR sFileName) {
	for (const auto& format : FORMATS) {
		if (format.Format == eFormat) return format.Name;
	}
	LPCTSTR sEnding = (sFileName == NULL) ? NULL : _tcsrchr(sFileName, _T('.'));
	return (sEnding == NULL) ? CString() : CString(sEnding + 1).MakeUpper();
}

CString GetCorrectEnding(EImageFormat eFormat, LPCTSTR sFileName) {
	LPCTSTR sEnding = (sFileName == NULL) ? NULL : _tcsrchr(sFileName, _T('.'));
	if (sEnding == NULL) {
		return CString();
	}
	EImageFormat eNamedFormat = (_tcsicmp(sEnding, _T(".gif")) == 0) ? IF_GIF : GetImageFormat(sFileName);
	if (eNamedFormat == eFormat || eNamedFormat == IF_Unknown || eNamedFormat == IF_CameraRAW) {
		return CString();
	}
	for (const auto& format : FORMATS) {
		if (format.Format == eFormat) return format.Ending;
	}
	return CString();
}

// Returns the short form of the path (including the file name)
CString GetShortFilePath(LPCTSTR sPath) {
	TCHAR shortPath[MAX_PATH];
	if (::GetShortPathName(sPath, (LPTSTR)(&shortPath), MAX_PATH) != 0) {
		return CString(shortPath);
	} else {
		int nError = ::GetLastError();
		return CString(sPath);
	}
}

// Returns the short form of the path but the file name remains untouched
CString ReplacePathByShortForm(LPCTSTR sPath) {
	LPCTSTR sLast = _tcsrchr(sPath, _T('\\'));
	if (sLast != NULL) {
		CString sShortPath = GetShortFilePath(CString(sPath).Left((int)(sLast - sPath)));
		return sShortPath + sLast;
	}
	return CString(sPath);
}

// strstr() ignoring case
LPTSTR stristr(LPCTSTR szStringToBeSearched, LPCTSTR szSubstringToSearchFor) {
	LPCTSTR pPos = NULL;
	LPCTSTR szCopy1 = NULL;
	LPCTSTR szCopy2 = NULL;
	 
	// verify parameters
	if ( szStringToBeSearched == NULL || szSubstringToSearchFor == NULL ) {
		return (LPTSTR)szStringToBeSearched;
	}
	 
	// empty substring - return input (consistent with strstr)
	if ( _tcslen(szSubstringToSearchFor) == 0 ) {
		return (LPTSTR)szStringToBeSearched;
	}
	 
	szCopy1 = _tcslwr(_tcsdup(szStringToBeSearched));
	szCopy2 = _tcslwr(_tcsdup(szSubstringToSearchFor));
	 
	if ( szCopy1 == NULL || szCopy2 == NULL ) {
		// another option is to raise an exception here
		free((void*)szCopy1);
		free((void*)szCopy2);
		return NULL;
	}
	 
	pPos = _tcsstr(szCopy1, szCopy2);
	 
	if ( pPos != NULL ) {
		// map to the original string
		pPos = szStringToBeSearched + (pPos - szCopy1);
	}
	 
	free((void*)szCopy1);
	free((void*)szCopy2);
	 
	return (LPTSTR)pPos;
 } // stristr(...)

__int64 GetFileSize(LPCTSTR sPath) {
	HANDLE hFile = ::CreateFile(sPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return 0;
	}
	__int64 fileSize = 0;
	::GetFileSizeEx(hFile, (PLARGE_INTEGER)&fileSize);
	::CloseHandle(hFile);
	return fileSize;
}

__int64 GetFileSize(HANDLE hFile) {
	__int64 fileSize = 0;
	::GetFileSizeEx(hFile, (PLARGE_INTEGER)&fileSize);
	return fileSize;
}

// Gets the frame index of the next frame, depending on the index of the last image (relevant if the image is a multiframe image)
int GetFrameIndex(CJPEGImage* pImage, bool bNext, bool bPlayAnimation, bool & switchImage) {
	bool isMultiFrame = pImage != NULL && pImage->NumberOfFrames() > 1;
	bool isAnimation = pImage != NULL && pImage->IsAnimation();
	int nFrameIndex = 0;
	switchImage = true;
	if (isMultiFrame) {
		switchImage = false;
		nFrameIndex = pImage->FrameIndex() + (bNext ? 1 : -1);
		if (isAnimation) {
			if (bPlayAnimation) {
				if (nFrameIndex < 0) {
					nFrameIndex = pImage->NumberOfFrames() - 1;
				} else if (nFrameIndex > pImage->NumberOfFrames() - 1) {
					nFrameIndex = 0;
				}
			} else {
				switchImage = true;
				nFrameIndex = 0;
			}
		} else {
			if (nFrameIndex < 0 || nFrameIndex >= pImage->NumberOfFrames()) {
				nFrameIndex = 0;
				switchImage = true;
			}
		}
	}
	if (bPlayAnimation && pImage == NULL) {
		switchImage = false; // never switch image when error during animation playing
	}

	return nFrameIndex;
}

// Gets an index string of the form [a/b] for multiframe images, empty string for single frame images
CString GetMultiframeIndex(CJPEGImage* pImage) {
	bool isMultiFrame = pImage != NULL && pImage->NumberOfFrames() > 1;
	if (isMultiFrame && !pImage->IsAnimation()) {
		CString s;
		s.Format(_T(" [%d/%d]"), pImage->FrameIndex() + 1, pImage->NumberOfFrames());
		return s;
	}
	return CString(_T(""));
}

int GetWindowsVersion() {
#pragma warning(push)
#pragma warning(disable:4996)
	OSVERSIONINFO osvi;
	ZeroMemory(&osvi, sizeof(OSVERSIONINFO));
	osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
	GetVersionEx(&osvi);
#pragma warning(pop)
	return osvi.dwMajorVersion * 100 + osvi.dwMinorVersion;
}

}