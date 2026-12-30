#include "StdAfx.h"
#include "EXIFReader.h"
#include "ImageProcessingTypes.h"
#include "Helpers.h"

double CEXIFReader::UNKNOWN_DOUBLE_VALUE = 283740261.192864;

static uint32 ReadUInt(void * ptr, bool bLittleEndian) {
	uint32 nValue = *((uint32*)ptr);
	if (!bLittleEndian) {
		return _byteswap_ulong(nValue);
	} else {
		return nValue;
	}
}

static void WriteUInt(void * ptr, uint32 nValue, bool bLittleEndian) {
	uint32 nVal = nValue;
	if (!bLittleEndian) {
		nVal = _byteswap_ulong(nVal);
	}
	*((uint32*)ptr) = nVal;
}

static uint16 ReadUShort(void * ptr, bool bLittleEndian) {
	uint16 nValue = *((uint16*)ptr);
	if (!bLittleEndian) {
		return _byteswap_ushort(nValue);
	} else {
		return nValue;
	}
}

static void WriteUShort(void * ptr, uint16 nValue, bool bLittleEndian) {
	uint16 nVal = nValue;
	if (!bLittleEndian) {
		nVal = _byteswap_ushort(nVal);
	}
	*((uint16*)ptr) = nVal;
}

// Gets the size in bytes of one element of the given TIFF tag type
static uint32 GetTagTypeSize(uint16 nType) {
	switch (nType) {
		case 3: case 8: return 2; // short
		case 4: case 9: case 11: return 4; // long, float
		case 5: case 10: case 12: return 8; // rational, double
		default: return 1; // byte, ASCII, undefined
	}
}

static void ReadStringTag(CString & strOut, uint8* ptr, uint8* pTIFFHeader, bool bLittleEndian, bool bTryReadAsUTF8 = false, uint32 maxLength = 65536) {
	try {
		if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 2) {
			uint32 nSize = ReadUInt(ptr + 4, bLittleEndian);
			if (nSize > maxLength) {
				strOut.Empty();
				return;
			}
			LPCSTR pString = (nSize <= 4) ? (LPCSTR)(ptr + 8) : (LPCSTR)(pTIFFHeader + ReadUInt(ptr + 8, bLittleEndian));
			int nMaxChars = (int)strnlen(pString, nSize); // string may not be zero terminated
			if (bTryReadAsUTF8) {
				CString strUTF8 = Helpers::TryConvertFromUTF8((uint8*)pString, nMaxChars);
				if (!strUTF8.IsEmpty()) {
					strOut = strUTF8;
					return;
				}
			}
			strOut = CString(pString, nMaxChars);
		} else {
			strOut.Empty();
		}
	} catch (...) {
		// EXIF corrupt?
		strOut.Empty();
	}
}

static void ReadUserCommentTag(CString & strOut, uint8* ptr, uint8* pTIFFHeader, bool bLittleEndian) {
	try {
		if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 7) {
			int nSize = ReadUInt(ptr + 4, bLittleEndian);
			if (nSize > 10 && nSize <= 4096) {
				LPCSTR sCodeDesc = (LPCSTR)(pTIFFHeader + ReadUInt(ptr + 8, bLittleEndian));
				if (strcmp(sCodeDesc, "ASCII") == 0) {
					strOut = CString((LPCSTR)(sCodeDesc + 8), nSize - 8);
				} else if (strcmp(sCodeDesc, "UNICODE") == 0) {
					bool bLE = bLittleEndian;
					nSize -= 8;
					sCodeDesc += 8;
					if ((uint8)sCodeDesc[0] == 0xFF && (uint8)sCodeDesc[1] == 0xFE) {
						bLE = true;
						nSize -= 2; sCodeDesc += 2;
					} else if ((uint8)sCodeDesc[0] == 0xFE && (uint8)sCodeDesc[1] == 0xFF) {
						bLE = false;
						nSize -= 2; sCodeDesc += 2;
					}
					if (bLE) {
						strOut = CString((LPCWSTR)sCodeDesc, nSize / 2);
					} else {
						// swap 16 bit characters to little endian
						char* pString = new char[nSize];
						char* pSwap = pString;
						memcpy(pString, sCodeDesc, nSize);
						for (int i = 0; i < nSize / 2; i++) {
							char t = *pSwap;
							*pSwap = pSwap[1];
							pSwap[1] = t;
							pSwap += 2;
						}
						strOut = CString((LPCWSTR)pString, nSize / 2);
						delete[] pString;
					}
				}
			} // else comment is corrupt or too big
		}
	} catch (...) {
		// EXIF corrupt?
		strOut.Empty();
	}
}

static uint32 ReadLongTag(uint8* ptr, bool bLittleEndian) {
	if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 4) {
		return ReadUInt(ptr + 8, bLittleEndian);
	} else {
		return 0;
	}
}

static uint16 ReadShortTag(uint8* ptr, bool bLittleEndian) {
	if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 3) {
		return ReadUShort(ptr + 8, bLittleEndian);
	} else {
		return 0;
	}
}

static uint32 ReadShortOrLongTag(uint8* ptr, bool bLittleEndian) {
	if (ptr != NULL) {
		uint16 nType = ReadUShort(ptr + 2, bLittleEndian);
		if (nType == 3) {
			return ReadUShort(ptr + 8, bLittleEndian);
		} else if (nType == 4) {
			return ReadUInt(ptr + 8, bLittleEndian);
		}
	}
	return 0;
}

static void WriteShortTag(uint8* ptr, uint16 nValue, bool bLittleEndian) {
	if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 3) {
		WriteUShort(ptr + 8, nValue, bLittleEndian);
	}
}

static void WriteLongTag(uint8* ptr, uint32 nValue, bool bLittleEndian) {
	if (ptr != NULL && ReadUShort(ptr + 2, bLittleEndian) == 4) {
		WriteUInt(ptr + 8, nValue, bLittleEndian);
	}
}

static int ReadRationalTag(Rational & rational, uint8* ptr, uint8* pTIFFHeader, int index, bool bLittleEndian) {
	rational.Numerator = 0;
	rational.Denominator = 0;
	if (ptr != NULL) {
		uint16 nType = ReadUShort(ptr + 2, bLittleEndian);
		uint16 nCount = ReadUInt(ptr + 4, bLittleEndian);
		if (index < nCount) {
			if (nType == 5 || nType == 10) {
				int nOffset = ReadUInt(ptr + 8, bLittleEndian) + index * 8;
				rational.Numerator = ReadUInt(pTIFFHeader + nOffset, bLittleEndian);
				rational.Denominator = ReadUInt(pTIFFHeader + nOffset + 4, bLittleEndian);
				if (rational.Numerator != 0 && rational.Denominator != 0) {
					// Calculate the ggT
					uint32 nModulo;
					uint32 nA = (nType == 10) ? abs((int)rational.Numerator) : rational.Numerator;
					uint32 nB = (nType == 10) ? abs((int)rational.Denominator) : rational.Denominator;
					do {
						nModulo = nA % nB;
						nA = nB;
						nB = nModulo;
					} while (nB != 0);
					// normalize
					if (nType == 10) {
						rational.Numerator = (int)rational.Numerator / (int)nA;
						rational.Denominator = (int)rational.Denominator / (int)nA;
					}
					else {
						rational.Numerator /= nA;
						rational.Denominator /= nA;
					}
				}
			}
		}
		return nType;
	}
	return 0;
}

static int ReadRationalTag(Rational & rational, uint8* ptr, uint8* pTIFFHeader, bool bLittleEndian) {
	return ReadRationalTag(rational, ptr, pTIFFHeader, 0, bLittleEndian);
}

static double ReadDoubleTag(uint8* ptr, uint8* pTIFFHeader, int index, bool bLittleEndian) {
	Rational rational(0, 0);
	int nType = ReadRationalTag(rational, ptr, pTIFFHeader, index, bLittleEndian);
	if (rational.Denominator != 0) {
		if (nType == 5) {
			return (double)rational.Numerator / rational.Denominator;
		} else {
			int nNum = rational.Numerator;
			int nDenum = rational.Denominator;
			return (double)nNum/nDenum;
		}
	}
	return CEXIFReader::UNKNOWN_DOUBLE_VALUE;
}

static double ReadDoubleTag(uint8* ptr, uint8* pTIFFHeader, bool bLittleEndian) {
	return ReadDoubleTag(ptr, pTIFFHeader, 0, bLittleEndian);
}

bool CEXIFReader::ParseDateString(SYSTEMTIME & date, const CString& str) {
	int nYear, nMonth, nDay, nHour, nMin, nSec;
	if (_stscanf(str, _T("%d:%d:%d %d:%d:%d"), &nYear, &nMonth, &nDay, &nHour, &nMin, &nSec) == 6) {
		date.wYear = nYear;
		date.wMonth = nMonth;
		date.wDay = nDay;
		date.wHour = nHour;
		date.wMinute = nMin;
		date.wSecond = nSec;
		date.wMilliseconds = 0;
		date.wDayOfWeek = 0;
		return true;
	}
	return false;
}

CEXIFReader::CEXIFReader(void* pApp1Block, EImageFormat eImageFormat)
	: m_exposureTime{ 0, 0 },
	m_acqDate{ 0 },
	m_dateTime{ 0 }
{
	m_bFlashFired = false;
	m_bFlashFlagPresent = false;
	m_dFocalLength = m_dExposureBias = m_dFNumber = UNKNOWN_DOUBLE_VALUE;
	m_nISOSpeed = 0;
	m_nImageOrientation = 0;
	m_pTagOrientation = NULL;
	m_bLittleEndian = true;
	m_nThumbWidth = -1;
	m_nThumbHeight = -1;
	m_pLastIFD0 = NULL;
	m_pIFD1 = NULL;
	m_pLastIFD1 = NULL;
	m_bHasJPEGCompressedThumbnail = false;
	m_nJPEGThumbStreamLen = 0;
	m_pLatitude = NULL;
	m_pLongitude = NULL;
	m_dAltitude = UNKNOWN_DOUBLE_VALUE;

	m_pTIFFHeader = NULL;
	m_nTIFFSize = 0;
	m_pTagMakerNote = NULL;

	m_pApp1 = (uint8*)pApp1Block;
	// APP1 marker
	if (m_pApp1[0] != 0xFF || m_pApp1[1] != 0xE1) {
		return;
	}
	const int TIFF_HEADER_SIZE = 8;
	int nTIFFSize = m_pApp1[2]*256 + m_pApp1[3] + 2 - 10; // 10: marker, segment length and "Exif\0\0"
	if (nTIFFSize < TIFF_HEADER_SIZE) {
		return;
	}

	// Read TIFF header
	uint8* pTIFFHeader = m_pApp1 + 10;
	bool bLittleEndian;
	if (*(short*)pTIFFHeader == 0x4949) {
		bLittleEndian = true;
	} else if (*(short*)pTIFFHeader == 0x4D4D) {
		bLittleEndian = false;
	} else {
		return;
	}
	m_bLittleEndian = bLittleEndian;
	m_pTIFFHeader = pTIFFHeader;
	m_nTIFFSize = nTIFFSize;

	// Read IFD0, it is followed by the offset of IFD1
	uint8* pIFD0;
	uint8* pLastIFD0;
	if (!FindIFD(ReadUInt(pTIFFHeader + 4, bLittleEndian), 4, pIFD0, pLastIFD0)) {
		return;
	}
	uint32 nOffsetIFD1 = ReadUInt(pLastIFD0, bLittleEndian);
	m_pLastIFD0 = pLastIFD0;

	// image orientation
	uint8* pTagOrientation = NULL;
	// orientation tags must be ignored for JXL and HEIF/AVIF
	if (eImageFormat != IF_JXL && eImageFormat != IF_HEIF && eImageFormat != IF_AVIF) {
		pTagOrientation = FindTag(pIFD0, pLastIFD0, 0x112);
	}
	if (pTagOrientation != NULL) {
		m_nImageOrientation = ReadShortTag(pTagOrientation, bLittleEndian);
	}
	m_pTagOrientation = pTagOrientation;

	uint8* pTagModel = FindTag(pIFD0, pLastIFD0, 0x110);
	ReadStringTag(m_sModel, pTagModel, pTIFFHeader, bLittleEndian);

	uint8* pTagImageDesc = FindTag(pIFD0, pLastIFD0, 0x10E);
	ReadStringTag(m_sImageDescription, pTagImageDesc, pTIFFHeader, bLittleEndian, true);

	// Add the manufacturer name if not contained in model name
	if (!m_sModel.IsEmpty()) {
		CString sMake;
		uint8* pTagMake = FindTag(pIFD0, pLastIFD0, 0x10F);
		ReadStringTag(sMake, pTagMake, pTIFFHeader, bLittleEndian);
		if (!sMake.IsEmpty()) {
			int nSpace = sMake.Find(_T(' '));
			CString sMakeL(nSpace > 0 ? sMake.Left(nSpace) : sMake);
			if (m_sModel.Find(sMakeL) == -1) {
				m_sModel = sMakeL + _T(" ") + m_sModel;
			}
		}
	}

	uint8* pTagSoftware = FindTag(pIFD0, pLastIFD0, 0x0131);
	ReadStringTag(m_sSoftware, pTagSoftware, pTIFFHeader, bLittleEndian);

	uint8* pTagModDate = FindTag(pIFD0, pLastIFD0, 0x0132);
	CString sModDate;
	ReadStringTag(sModDate, pTagModDate, pTIFFHeader, bLittleEndian);
	ParseDateString(m_dateTime, sModDate);

	uint8* pTagEXIFIFD = FindTag(pIFD0, pLastIFD0, 0x8769);
	if (pTagEXIFIFD == NULL) {
		return;
	}

	uint8* pTagGPSIFD = FindTag(pIFD0, pLastIFD0, 0x8825);
	if (pTagGPSIFD != NULL) {
		ReadGPSData(pTIFFHeader, pTagGPSIFD, bLittleEndian);
	}

	// Read EXIF IFD
	uint32 nOffsetEXIF = ReadLongTag(pTagEXIFIFD, bLittleEndian);
	if (nOffsetEXIF == 0) {
		return;
	}
	uint8* pEXIFIFD;
	uint8* pLastEXIF;
	if (!FindIFD(nOffsetEXIF, 0, pEXIFIFD, pLastEXIF)) {
		return;
	}
	m_pTagMakerNote = FindTag(pEXIFIFD, pLastEXIF, 0x927C);
	uint8* pTagAcquisitionDate = FindTag(pEXIFIFD, pLastEXIF, 0x9003);
	CString sAcqDate;
	ReadStringTag(sAcqDate, pTagAcquisitionDate, pTIFFHeader, bLittleEndian);
	ParseDateString(m_acqDate, sAcqDate);

	uint8* pTagExposureTime = FindTag(pEXIFIFD, pLastEXIF, 0x829A);
	ReadRationalTag(m_exposureTime, pTagExposureTime, pTIFFHeader, bLittleEndian);

	uint8* pTagExposureBias = FindTag(pEXIFIFD, pLastEXIF, 0x9204);
	m_dExposureBias = ReadDoubleTag(pTagExposureBias, pTIFFHeader, bLittleEndian);

	uint8* pTagFlash = FindTag(pEXIFIFD, pLastEXIF, 0x9209);
	uint16 nFlash = ReadShortTag(pTagFlash, bLittleEndian);
	m_bFlashFired = (nFlash & 1) != 0;
	m_bFlashFlagPresent = pTagFlash != NULL;

	uint8* pTagFocalLength = FindTag(pEXIFIFD, pLastEXIF, 0x920A);
	m_dFocalLength = ReadDoubleTag(pTagFocalLength, pTIFFHeader, bLittleEndian);

	uint8* pTagFNumber = FindTag(pEXIFIFD, pLastEXIF, 0x829D);
	m_dFNumber = ReadDoubleTag(pTagFNumber, pTIFFHeader, bLittleEndian);

	uint8* pTagISOSpeed = FindTag(pEXIFIFD, pLastEXIF, 0x8827);

	uint8* pTagISOSpeed2 = FindTag(pEXIFIFD, pLastEXIF, 0x8833);

	m_nISOSpeed = (pTagISOSpeed != NULL) ? ReadShortTag(pTagISOSpeed, bLittleEndian) :
		ReadLongTag(pTagISOSpeed2, bLittleEndian);

	uint8* pTagLens = FindTag(pEXIFIFD, pLastEXIF, 0xA434);
	ReadStringTag(m_sLens, pTagLens, pTIFFHeader, bLittleEndian, true, 256);

	uint8* pTagUserComment = FindTag(pEXIFIFD, pLastEXIF, 0x9286);
	ReadUserCommentTag(m_sUserComment, pTagUserComment, pTIFFHeader, bLittleEndian);
	// Samsung Galaxy puts this useless comment into each JPEG, just ignore
	if (m_sUserComment == "User comments") {	
		m_sUserComment = "";
	}

	// https://exiv2.org/tags.html
	// uint8* pTagXPComment = FindTag(pIFD0, pLastIFD0, 0x9c9c);  // this is the XPComment tag to resolve this issue https://github.com/sylikc/jpegview/issues/72 , but I'm not sure how to decode it


	if (nOffsetIFD1 != 0) {
		uint8* pFirstIFD1;
		uint8* pLastIFD1;
		if (!FindIFD(nOffsetIFD1, 0, pFirstIFD1, pLastIFD1)) {
			return;
		}
		m_pIFD1 = pFirstIFD1;
		m_pLastIFD1 = pLastIFD1;
		uint8* pTagCompression = FindTag(m_pIFD1, pLastIFD1, 0x103);
		if (pTagCompression == NULL) {
			return;
		}
		if (ReadShortTag(pTagCompression, bLittleEndian) == 6) {
			// compressed
			uint8* pTagOffsetSOI = FindTag(m_pIFD1, pLastIFD1, 0x0201);
			uint8* pTagJPEGLen = FindTag(m_pIFD1, pLastIFD1, 0x0202);
			if (pTagOffsetSOI != NULL && pTagJPEGLen != NULL) {
				uint32 nOffsetSOI = ReadLongTag(pTagOffsetSOI, bLittleEndian);
				uint32 nJPEGBytes = ReadLongTag(pTagJPEGLen, bLittleEndian);
				if (!IsInTIFFBlock(nOffsetSOI, nJPEGBytes)) {
					return;
				}
				uint8* pSOI = pTIFFHeader + nOffsetSOI;
				uint8* pSOF = (uint8*) Helpers::FindJPEGMarker(pSOI, nJPEGBytes, 0xC0);
				if (pSOF != NULL && pSOF + 8 < pSOI + nJPEGBytes) {
					m_nThumbWidth = pSOF[7]*256 + pSOF[8];
					m_nThumbHeight = pSOF[5]*256 + pSOF[6];
					m_nJPEGThumbStreamLen = nJPEGBytes;
					m_bHasJPEGCompressedThumbnail = true;
				}
			}
		} else {
			// uncompressed
			uint8* pTagThumbWidth = FindTag(m_pIFD1, pLastIFD1, 0x0001);
			uint8* pTagThumbHeight = FindTag(m_pIFD1, pLastIFD1, 0x0101);
			if (pTagThumbWidth != NULL && pTagThumbHeight != NULL) {
				m_nThumbWidth = ReadShortOrLongTag(pTagThumbWidth, bLittleEndian);
				m_nThumbHeight = ReadShortOrLongTag(pTagThumbHeight, bLittleEndian);
			}
		}
	}
}

CEXIFReader::~CEXIFReader(void) {
	delete m_pLatitude;
	delete m_pLongitude;
}

void CEXIFReader::WriteImageOrientation(int nOrientation) {
	if (m_pTagOrientation != NULL && ImageOrientationPresent()) {
		WriteShortTag(m_pTagOrientation, nOrientation, m_bLittleEndian);
	}
}

bool CEXIFReader::IsInTIFFBlock(uint32 nOffset, uint32 nSize) const {
	return nOffset <= m_nTIFFSize && nSize <= m_nTIFFSize - nOffset;
}

bool CEXIFReader::FindIFD(uint32 nOffset, uint32 nBytesAfterIFD, uint8*& pFirstTag, uint8*& pLastTag) const {
	if (!IsInTIFFBlock(nOffset, 2)) {
		return false;
	}
	uint32 nSizeOfTags = 12 * (uint32)ReadUShort(m_pTIFFHeader + nOffset, m_bLittleEndian);
	if (!IsInTIFFBlock(nOffset + 2, nSizeOfTags + nBytesAfterIFD)) {
		return false;
	}
	pFirstTag = m_pTIFFHeader + nOffset + 2;
	pLastTag = pFirstTag + nSizeOfTags;
	return true;
}

uint8* CEXIFReader::GetTagData(uint8* pTag, uint32& nSizeInBytes) const {
	uint64_t nSize = (uint64_t)ReadUInt(pTag + 4, m_bLittleEndian) * GetTagTypeSize(ReadUShort(pTag + 2, m_bLittleEndian));
	nSizeInBytes = (uint32)min(nSize, (uint64_t)0xFFFFFFFF);
	if (nSizeInBytes <= 4) {
		return pTag + 8;
	}
	uint32 nOffset = ReadUInt(pTag + 8, m_bLittleEndian);
	return IsInTIFFBlock(nOffset, nSizeInBytes) ? m_pTIFFHeader + nOffset : NULL;
}

uint8* CEXIFReader::FindTag(uint8* ptr, uint8* ptrLast, uint16 nTag) const {
	for (; ptr < ptrLast; ptr += 12) {
		if (ReadUShort(ptr, m_bLittleEndian) == nTag) {
			// Data outside of the EXIF block: EXIF is corrupt, treat the tag as not present
			uint32 nSizeInBytes;
			return (GetTagData(ptr, nSizeInBytes) != NULL) ? ptr : NULL;
		}
	}
	return NULL;
}

void CEXIFReader::ClearTagData(uint8* pTag) {
	if (pTag != NULL) {
		uint32 nSizeInBytes;
		uint8* pData = GetTagData(pTag, nSizeInBytes);
		if (pData != NULL) {
			memset(pData, 0, nSizeInBytes);
		}
	}
}

void CEXIFReader::ClearReferencedData(uint16 nTagOffsets, uint16 nTagSizes) {
	uint8* pTagOffsets = FindTag(m_pIFD1, m_pLastIFD1, nTagOffsets);
	uint8* pTagSizes = FindTag(m_pIFD1, m_pLastIFD1, nTagSizes);
	if (pTagOffsets == NULL || pTagSizes == NULL) {
		return;
	}
	uint32 nBytesOffsets, nBytesSizes;
	uint8* pOffsets = GetTagData(pTagOffsets, nBytesOffsets);
	uint8* pSizes = GetTagData(pTagSizes, nBytesSizes);
	bool bShortOffsets = ReadUShort(pTagOffsets + 2, m_bLittleEndian) == 3;
	bool bShortSizes = ReadUShort(pTagSizes + 2, m_bLittleEndian) == 3;
	uint32 nCount = min(nBytesOffsets / (bShortOffsets ? 2 : 4), nBytesSizes / (bShortSizes ? 2 : 4));
	for (uint32 i = 0; i < nCount; i++) {
		uint32 nOffset = bShortOffsets ? ReadUShort(pOffsets + i * 2, m_bLittleEndian) : ReadUInt(pOffsets + i * 4, m_bLittleEndian);
		uint32 nSize = bShortSizes ? ReadUShort(pSizes + i * 2, m_bLittleEndian) : ReadUInt(pSizes + i * 4, m_bLittleEndian);
		// never touch the TIFF header and do not follow offsets that point into the IFD we are reading
		uint32 nIFD1 = (uint32)(m_pIFD1 - m_pTIFFHeader);
		uint32 nLastIFD1 = (uint32)(m_pLastIFD1 - m_pTIFFHeader);
		if (nOffset >= 8 && IsInTIFFBlock(nOffset, nSize) && (nOffset + nSize <= nIFD1 || nOffset >= nLastIFD1)) {
			memset(m_pTIFFHeader + nOffset, 0, nSize);
		}
	}
}

void CEXIFReader::DeleteThumbnail() {
	if (m_pIFD1 != NULL) {
		// Overwrite the pixel data, just removing the reference to it would leave the old thumbnail in the file
		ClearReferencedData(0x0201, 0x0202); // JPEG compressed thumbnail
		ClearReferencedData(0x0111, 0x0117); // strips of uncompressed thumbnail
	}
	if (m_pLastIFD0 != NULL) {
		WriteUInt(m_pLastIFD0, 0, m_bLittleEndian);
	}
	m_pIFD1 = NULL;
	m_pLastIFD1 = NULL;
	m_bHasJPEGCompressedThumbnail = false;
	m_nJPEGThumbStreamLen = 0;
}

void CEXIFReader::ClearMakerNote() {
	ClearTagData(m_pTagMakerNote);
}

bool CEXIFReader::UpdateJPEGThumbnail(const unsigned char* pJPEGStream, int nStreamLen, int nMaxAdditionalBytes, int& nEXIFBlockLenCorrection) {
	nEXIFBlockLenCorrection = 0;
	if (!m_bHasJPEGCompressedThumbnail) {
		return false;
	}
	uint8* pTagOffsetSOI = FindTag(m_pIFD1, m_pLastIFD1, 0x0201);
	uint8* pTagJPEGBytes = FindTag(m_pIFD1, m_pLastIFD1, 0x0202);
	uint32 nOffsetSOI = ReadLongTag(pTagOffsetSOI, m_bLittleEndian);
	uint32 nOldLen = m_nJPEGThumbStreamLen;
	uint32 nNewLen = nStreamLen + 2; // SOI is stripped in given stream

	int nCorrection = 0;
	uint32 nNewOffsetSOI = nOffsetSOI;
	if (nOffsetSOI + nOldLen == m_nTIFFSize) {
		// The thumbnail is the last item in the EXIF block, the block can grow or shrink
		nCorrection = (int)nNewLen - (int)nOldLen;
	} else if (nNewLen > nOldLen) {
		// There is other data after the thumbnail that must not be overwritten, append new thumbnail to the block
		nNewOffsetSOI = m_nTIFFSize;
		nCorrection = nNewLen;
	}
	int nNewApp1Size = m_pApp1[2] * 256 + m_pApp1[3] + nCorrection;
	if (nCorrection > nMaxAdditionalBytes || nNewApp1Size > 65535) {
		return false;
	}

	memset(m_pTIFFHeader + nOffsetSOI, 0, nOldLen);
	uint8* pSOI = m_pTIFFHeader + nNewOffsetSOI;
	pSOI[0] = 0xFF;
	pSOI[1] = 0xD8;
	memcpy(pSOI + 2, pJPEGStream, nStreamLen);
	WriteLongTag(pTagOffsetSOI, nNewOffsetSOI, m_bLittleEndian);
	WriteLongTag(pTagJPEGBytes, nNewLen, m_bLittleEndian);
	m_pApp1[2] = nNewApp1Size >> 8;
	m_pApp1[3] = nNewApp1Size & 0xFF;
	m_nTIFFSize += nCorrection;
	m_nJPEGThumbStreamLen = nNewLen;
	nEXIFBlockLenCorrection = nCorrection;
	return true;
}

void CEXIFReader::ReadGPSData(uint8* pTIFFHeader, uint8* pTagGPSIFD, bool bLittleEndian) {
	uint32 nOffsetGPS = ReadLongTag(pTagGPSIFD, bLittleEndian);
	if (nOffsetGPS == 0) {
		return;
	}
	uint8* pGPSIFD;
	uint8* pLastGPS;
	if (!FindIFD(nOffsetGPS, 0, pGPSIFD, pLastGPS)) {
		return;
	}

	uint8* pTagLatitudeRef = FindTag(pGPSIFD, pLastGPS, 0x1);
	if (pTagLatitudeRef == NULL)
		return;
	CString latitudeRef;
	ReadStringTag(latitudeRef, pTagLatitudeRef, pTIFFHeader, bLittleEndian, false, 2);

	uint8* pTagLatitude = FindTag(pGPSIFD, pLastGPS, 0x2);
	m_pLatitude = ReadGPSCoordinate(pTIFFHeader, pTagLatitude, latitudeRef, bLittleEndian);

	uint8* pTagLongitudeRef = FindTag(pGPSIFD, pLastGPS, 0x3);
	if (pTagLongitudeRef == NULL)
		return;
	CString longitudeRef;
	ReadStringTag(longitudeRef, pTagLongitudeRef, pTIFFHeader, bLittleEndian, false, 2);

	uint8* pTagLongitude = FindTag(pGPSIFD, pLastGPS, 0x4);
	m_pLongitude = ReadGPSCoordinate(pTIFFHeader, pTagLongitude, longitudeRef, bLittleEndian);

	uint8* pTagAltitude = FindTag(pGPSIFD, pLastGPS, 0x6);
	if (pTagAltitude != NULL) {
		m_dAltitude = ReadDoubleTag(pTagAltitude, pTIFFHeader, bLittleEndian);
		uint8* pTagAltitudeRef = FindTag(pGPSIFD, pLastGPS, 0x5);
		if (pTagAltitudeRef != NULL && *(pTagAltitudeRef + 8) == 1) {
			m_dAltitude *= -1;
		}
	}
}

GPSCoordinate* CEXIFReader::ReadGPSCoordinate(uint8* pTIFFHeader, uint8* pTagLatOrLong, LPCTSTR reference, bool bLittleEndian) {
	if (pTagLatOrLong == NULL)
		return NULL;
	double dDeg = ReadDoubleTag(pTagLatOrLong, pTIFFHeader, 0, bLittleEndian);
	double dMin = ReadDoubleTag(pTagLatOrLong, pTIFFHeader, 1, bLittleEndian);
	double dSec = ReadDoubleTag(pTagLatOrLong, pTIFFHeader, 2, bLittleEndian);
	if (dDeg == UNKNOWN_DOUBLE_VALUE || dMin == UNKNOWN_DOUBLE_VALUE || dSec == UNKNOWN_DOUBLE_VALUE)
		return NULL;

	return new GPSCoordinate(reference, dDeg, dMin, dSec);
}
