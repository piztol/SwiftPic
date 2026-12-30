#include "stdafx.h"

#include "ICOWrapper.h"
#include "BasicProcessing.h"
#include "Helpers.h"
#include "MaxImageDef.h"
#include <gdiplus.h>
#include <vector>
#include <algorithm>

// Only the uncompressed formats that are used in icons: 1, 4, 8, 24 and 32 bits per pixel, or a PNG file.
// Everything read from the file is checked against the size of the file.

static const int MAX_ICON_SIZE = 4096;
static const unsigned char PNG_SIGNATURE[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };

struct CIconEntry {
	const uint8* pData;
	size_t nSize;
	int nWidth, nHeight, nBitsPerPixel;
	bool bPNG;
};

static uint32 ReadLE32(const uint8* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24); }
static uint32 ReadBE32(const uint8* p) { return p[3] | (p[2] << 8) | (p[1] << 16) | ((uint32)p[0] << 24); }
static uint32 ReadLE16(const uint8* p) { return p[0] | (p[1] << 8); }

// Reads the real size and color depth of an image, the values in the directory of the file are often wrong
static bool ReadEntry(const uint8* pData, size_t nSize, CIconEntry& entry) {
	if (nSize < 40) {
		return false;
	}
	entry.pData = pData;
	entry.nSize = nSize;
	entry.bPNG = memcmp(pData, PNG_SIGNATURE, sizeof(PNG_SIGNATURE)) == 0;
	uint32 nWidth, nHeight;
	if (entry.bPNG) {
		nWidth = ReadBE32(pData + 16);
		nHeight = ReadBE32(pData + 20);
		entry.nBitsPerPixel = 32;
	} else {
		if (ReadLE32(pData) < 40 || ReadLE32(pData) > nSize || ReadLE32(pData + 16) != BI_RGB) {
			return false;
		}
		nWidth = ReadLE32(pData + 4);
		nHeight = ReadLE32(pData + 8) / 2; // contains the image and the mask
		entry.nBitsPerPixel = ReadLE16(pData + 14);
	}
	if (nWidth == 0 || nHeight == 0 || nWidth > MAX_ICON_SIZE || nHeight > MAX_ICON_SIZE) {
		return false;
	}
	entry.nWidth = nWidth;
	entry.nHeight = nHeight;
	return true;
}

// Returns BGRA pixels or NULL
static uint8* DecodePNG(const CIconEntry& entry) {
	uint8* pPixels = NULL;
	HGLOBAL hBuffer = ::GlobalAlloc(GMEM_MOVEABLE, entry.nSize);
	void* pBuffer = (hBuffer == NULL) ? NULL : ::GlobalLock(hBuffer);
	if (pBuffer != NULL) {
		memcpy(pBuffer, entry.pData, entry.nSize);
		::GlobalUnlock(hBuffer);
		IStream* pStream = NULL;
		if (::CreateStreamOnHGlobal(hBuffer, FALSE, &pStream) == S_OK) {
			Gdiplus::Bitmap* pBitmap = Gdiplus::Bitmap::FromStream(pStream);
			if (pBitmap != NULL && pBitmap->GetLastStatus() == Gdiplus::Ok &&
				pBitmap->GetWidth() == entry.nWidth && pBitmap->GetHeight() == entry.nHeight) {
				pPixels = new(std::nothrow) uint8[(size_t)entry.nWidth * entry.nHeight * 4];
				if (pPixels != NULL) {
					Gdiplus::Rect rect(0, 0, entry.nWidth, entry.nHeight);
					Gdiplus::BitmapData data;
					data.Width = entry.nWidth;
					data.Height = entry.nHeight;
					data.Stride = entry.nWidth * 4;
					data.PixelFormat = PixelFormat32bppARGB;
					data.Scan0 = pPixels;
					data.Reserved = 0;
					if (pBitmap->LockBits(&rect, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeUserInputBuf, PixelFormat32bppARGB, &data) == Gdiplus::Ok) {
						pBitmap->UnlockBits(&data);
					} else {
						delete[] pPixels;
						pPixels = NULL;
					}
				}
			}
			delete pBitmap;
			pStream->Release();
		}
	}
	if (hBuffer != NULL) {
		::GlobalFree(hBuffer);
	}
	return pPixels;
}

// Returns BGRA pixels or NULL
static uint8* DecodeBitmap(const CIconEntry& entry) {
	const int nBits = entry.nBitsPerPixel;
	if (nBits != 1 && nBits != 4 && nBits != 8 && nBits != 24 && nBits != 32) {
		return NULL;
	}
	const size_t nWidth = entry.nWidth, nHeight = entry.nHeight;
	size_t nColors = 0;
	if (nBits <= 8) {
		nColors = ReadLE32(entry.pData + 32);
		if (nColors == 0 || nColors > ((size_t)1 << nBits)) {
			nColors = (size_t)1 << nBits;
		}
	}
	const size_t nPalette = ReadLE32(entry.pData);
	const size_t nImage = nPalette + nColors * 4;
	const size_t nStride = (nWidth * nBits + 31) / 32 * 4;
	const size_t nMask = nImage + nStride * nHeight;
	const size_t nMaskStride = (nWidth + 31) / 32 * 4;
	if (nMask > entry.nSize) {
		return NULL;
	}
	const bool bHasMask = nMask + nMaskStride * nHeight <= entry.nSize;

	uint8* pPixels = new(std::nothrow) uint8[nWidth * nHeight * 4];
	if (pPixels == NULL) {
		return NULL;
	}
	bool bHasAlpha = false;
	for (size_t y = 0; y < nHeight; y++) {
		const uint8* pSource = entry.pData + nImage + nStride * (nHeight - 1 - y); // stored from bottom to top
		uint8* pTarget = pPixels + y * nWidth * 4;
		for (size_t x = 0; x < nWidth; x++, pTarget += 4) {
			if (nBits >= 24) {
				const uint8* pPixel = pSource + x * (nBits / 8);
				pTarget[0] = pPixel[0]; pTarget[1] = pPixel[1]; pTarget[2] = pPixel[2];
				pTarget[3] = (nBits == 32) ? pPixel[3] : 0;
				bHasAlpha = bHasAlpha || pTarget[3] != 0;
			} else {
				size_t nIndex = (pSource[x * nBits / 8] >> (8 - nBits - (x * nBits) % 8)) & ((1 << nBits) - 1);
				const uint8* pColor = entry.pData + nPalette + nIndex * 4;
				bool bValid = nIndex < nColors;
				pTarget[0] = bValid ? pColor[0] : 0; pTarget[1] = bValid ? pColor[1] : 0; pTarget[2] = bValid ? pColor[2] : 0;
				pTarget[3] = 0;
			}
		}
	}
	if (!bHasAlpha) {
		// the mask contains the transparent pixels
		for (size_t y = 0; y < nHeight; y++) {
			const uint8* pMask = entry.pData + nMask + nMaskStride * (nHeight - 1 - y);
			for (size_t x = 0; x < nWidth; x++) {
				bool bTransparent = bHasMask && (pMask[x / 8] & (0x80 >> (x % 8))) != 0;
				pPixels[(y * nWidth + x) * 4 + 3] = bTransparent ? 0 : 255;
			}
		}
	}
	return pPixels;
}

CJPEGImage* IcoReader::ReadImage(LPCTSTR strFileName, bool& bOutOfMemory) {
	HANDLE hFile = ::CreateFile(strFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return NULL;
	}
	std::vector<uint8> buffer;
	long long nFileSize = Helpers::GetFileSize(hFile);
	bool bRead = false;
	if (nFileSize > MAX_ICO_FILE_SIZE) {
		bOutOfMemory = true;
	} else if (nFileSize >= 6 + 16) {
		buffer.resize((size_t)nFileSize);
		DWORD nRead = 0;
		bRead = ::ReadFile(hFile, buffer.data(), (DWORD)nFileSize, &nRead, NULL) && nRead == nFileSize;
	}
	::CloseHandle(hFile);
	if (!bRead || ReadLE16(buffer.data()) != 0 || ReadLE16(buffer.data() + 2) != 1) {
		return NULL;
	}

	std::vector<CIconEntry> entries;
	const size_t nCount = ReadLE16(buffer.data() + 4);
	for (size_t i = 0; i < nCount && 6 + (i + 1) * 16 <= buffer.size(); i++) {
		const uint8* pDirectory = buffer.data() + 6 + i * 16;
		size_t nSize = ReadLE32(pDirectory + 8), nOffset = ReadLE32(pDirectory + 12);
		CIconEntry entry;
		if (nOffset < buffer.size() && ReadEntry(buffer.data() + nOffset, min(nSize, buffer.size() - nOffset), entry)) {
			entries.push_back(entry);
		}
	}
	// largest image first, then the one with the most colors
	std::stable_sort(entries.begin(), entries.end(), [](const CIconEntry& a, const CIconEntry& b) {
		int nSizeA = a.nWidth * a.nHeight, nSizeB = b.nWidth * b.nHeight;
		return nSizeA != nSizeB ? nSizeA > nSizeB : a.nBitsPerPixel > b.nBitsPerPixel;
	});

	for (const CIconEntry& entry : entries) {
		uint8* pPixels = entry.bPNG ? DecodePNG(entry) : DecodeBitmap(entry);
		if (pPixels != NULL) {
			bool bTransparent = CBasicProcessing::PremultiplyAlpha(entry.nWidth, entry.nHeight, pPixels);
			CJPEGImage* pImage = new CJPEGImage(entry.nWidth, entry.nHeight, pPixels, NULL, 4, 0, IF_ICO, false, 0, 1, 0);
			pImage->SetTransparent(bTransparent);
			return pImage;
		}
	}
	return NULL;
}
