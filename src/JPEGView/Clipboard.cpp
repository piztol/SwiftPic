#include "StdAfx.h"
#include "Clipboard.h"
#include <shlobj.h>
#include "JPEGImage.h"
#include "Helpers.h"
#include "BasicProcessing.h"
#include "MaxImageDef.h"
#include "AnnotationRenderer.h"
#include <new>
#include <gdiplus.h>

static void CopyOriginalFileNameToClipboard(LPCWSTR filename) {
	int fileNameLength = (int)wcslen(filename);
	DWORD fileNameLengthBytes = sizeof(wchar_t) * (fileNameLength + 1);
	DROPFILES df = {sizeof(DROPFILES), {0, 0}, 0, TRUE};
	HGLOBAL hMem = ::GlobalAlloc(GMEM_ZEROINIT|GMEM_MOVEABLE|GMEM_DDESHARE, sizeof(DROPFILES) + fileNameLengthBytes + sizeof(wchar_t)); // for double NULL char
	int offset = sizeof(DROPFILES) / sizeof(wchar_t);
	WCHAR *pGlobal = (WCHAR *) ::GlobalLock(hMem);
	::CopyMemory(pGlobal, &df, sizeof(DROPFILES));
	::CopyMemory(pGlobal + offset, filename, fileNameLengthBytes); // that's pGlobal + 20 bytes (the size of DROPFILES);
	pGlobal[offset + fileNameLength + 1] = 0; // add additional NULL character
	::GlobalUnlock(hMem);
	::SetClipboardData(CF_HDROP, hMem);
}

// The clipboard data comes from another application, check that all pixels are in the memory block
static bool IsValidDIB(const BITMAPINFO* pbmInfo, SIZE_T nMemorySize) {
	const BITMAPINFOHEADER& header = pbmInfo->bmiHeader;
	if (nMemorySize < sizeof(BITMAPINFOHEADER) || header.biSize < sizeof(BITMAPINFOHEADER) || header.biSize > nMemorySize ||
		header.biWidth <= 0 || header.biWidth > (int)MAX_IMAGE_DIMENSION ||
		header.biHeight == 0 || header.biHeight == LONG_MIN || abs(header.biHeight) > (int)MAX_IMAGE_DIMENSION ||
		(double)header.biWidth * abs(header.biHeight) > MAX_IMAGE_PIXELS || header.biClrUsed > 256) {
		return false;
	}
	unsigned __int64 nNumColors = header.biClrUsed;
	if (nNumColors == 0 && header.biBitCount <= 8) {
		nNumColors = 1ull << header.biBitCount;
	}
	if (header.biCompression == BI_BITFIELDS && header.biSize == sizeof(BITMAPINFOHEADER)) { // newer headers contain the masks
		nNumColors = 3;
	}
	unsigned __int64 nPixelBytes = header.biSizeImage; // compressed formats
	if (header.biCompression == BI_RGB || header.biCompression == BI_BITFIELDS) {
		nPixelBytes = ((unsigned __int64)header.biWidth * header.biBitCount + 31) / 32 * 4 * abs(header.biHeight);
	}
	return header.biSize + nNumColors * sizeof(RGBQUAD) + nPixelBytes <= nMemorySize;
}

void CClipboard::CopyImageToClipboard(HWND hWnd, CJPEGImage * pImage, LPCTSTR fileName) {
	if (pImage == NULL || pImage->DIBPixelsLastProcessed(true) == NULL) {
		return;
	}

	CJPEGImage::CAlphaModeScope alphaMode(pImage, CJPEGImage::Alpha_White);
	pImage->EnableDimming(false);
	DoCopy(hWnd, pImage->DIBWidth(), pImage->DIBHeight(), pImage->DIBPixelsLastProcessed(true), pImage->IsClipboardImage() ? NULL : fileName);
	pImage->EnableDimming(true);
}

void CClipboard::CopyFullImageToClipboard(HWND hWnd, CJPEGImage * pImage, const CImageProcessingParams& procParams,
										  EProcessingFlags eFlags, LPCTSTR fileName, const Annotations::AnnotationList* pAnnotations) {
	if (pImage != NULL && pAnnotations != NULL && !pAnnotations->empty()) {
		CSize size = pImage->OrigSize();
		size_t nSizeBytes = (size_t)size.cx * size.cy * 4;
		CJPEGImage::CAlphaModeScope alphaMode(pImage, CJPEGImage::Alpha_White);
		pImage->EnableDimming(false);
		void* pDIB = pImage->GetDIB(size, size, CPoint(0, 0), procParams, eFlags);
		pImage->EnableDimming(true);
		// Draw on a copy, the DIB is cached by the image
		char* pAnnotatedDIB = (pDIB == NULL) ? NULL : new(std::nothrow) char[nSizeBytes];
		if (pAnnotatedDIB != NULL) {
			memcpy(pAnnotatedDIB, pDIB, nSizeBytes);
			CAnnotationRenderer::Render(CAnnotationRenderer::CTarget(pAnnotatedDIB, size, 4), *pAnnotations);
			DoCopy(hWnd, size.cx, size.cy, pAnnotatedDIB, fileName);
			delete[] pAnnotatedDIB;
		}
		return;
	}
	CopyFullImageToClipboard(hWnd, pImage, procParams, eFlags, CRect(0, 0, pImage->OrigWidth(), pImage->OrigHeight()), fileName);
}

void CClipboard::CopyFullImageToClipboard(HWND hWnd, CJPEGImage * pImage, const CImageProcessingParams& procParams,
										  EProcessingFlags eFlags, CRect clipRect, LPCTSTR fileName) {
	if (pImage == NULL) {
		return;
	}

	clipRect.left = max(0, clipRect.left);
	clipRect.top = max(0, clipRect.top);
	clipRect.right = min(pImage->OrigWidth(), clipRect.right);
	clipRect.bottom = min(pImage->OrigHeight(), clipRect.bottom);

	CJPEGImage::CAlphaModeScope alphaMode(pImage, CJPEGImage::Alpha_White);

	pImage->EnableDimming(false);
	void* pDIB = pImage->GetDIB(pImage->OrigSize(), clipRect.Size(), clipRect.TopLeft(), procParams, eFlags);
	DoCopy(hWnd, clipRect.Width(), clipRect.Height(), pDIB, pImage->IsClipboardImage() ? NULL : fileName);
	pImage->EnableDimming(true);
}

bool CClipboard::CopyText(HWND hWnd, LPCTSTR sText) {
	if (!::OpenClipboard(hWnd)) {
		return false;
	}
	bool bSuccess = false;
	size_t nSize = (_tcslen(sText) + 1) * sizeof(TCHAR);
	HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, nSize);
	if (hMem != NULL) {
		void* pMem = ::GlobalLock(hMem);
		if (pMem != NULL) {
			memcpy(pMem, sText, nSize);
			::GlobalUnlock(hMem);
			::EmptyClipboard();
			bSuccess = ::SetClipboardData(CF_UNICODETEXT, hMem) != NULL;
		}
		if (!bSuccess) ::GlobalFree(hMem); // else owned by the clipboard
	}
	::CloseClipboard();
	return bSuccess;
}

CJPEGImage* CClipboard::PasteImageFromClipboard(HWND hWnd, const CImageProcessingParams& procParams, 
												EProcessingFlags eFlags) {
	if (!::OpenClipboard(hWnd)) {
		return NULL;
	}

	CJPEGImage* pImage = NULL;
	HANDLE handle = ::GetClipboardData(CF_DIB);
	if (handle != NULL) {
		BITMAPINFO* pbmInfo = (BITMAPINFO*)::GlobalLock(handle);
		if (pbmInfo != NULL && IsValidDIB(pbmInfo, ::GlobalSize(handle))) {
			int nNumColors = pbmInfo->bmiHeader.biClrUsed;
			if (nNumColors == 0 && pbmInfo->bmiHeader.biBitCount <= 8) {
				nNumColors = 1 << pbmInfo->bmiHeader.biBitCount;
			}
			if (pbmInfo->bmiHeader.biCompression == BI_BITFIELDS && pbmInfo->bmiHeader.biSize == sizeof(BITMAPINFOHEADER)) {
				nNumColors = 3;
			}
			char* pDIBBits = (char*)pbmInfo + pbmInfo->bmiHeader.biSize + nNumColors*sizeof(RGBQUAD);

			{
				Gdiplus::Bitmap* pBitmap = new Gdiplus::Bitmap(pbmInfo, pDIBBits);
				if (pBitmap->GetLastStatus() == Gdiplus::Ok) {
					Gdiplus::Rect bmRect(0, 0, pBitmap->GetWidth(), pBitmap->GetHeight());
					Gdiplus::BitmapData bmData;
					if (pBitmap->LockBits(&bmRect, Gdiplus::ImageLockModeRead, PixelFormat32bppRGB, &bmData) == Gdiplus::Ok) {
						assert(bmData.PixelFormat == PixelFormat32bppRGB);
						void* pDIB = CBasicProcessing::ConvertGdiplus32bpp(bmRect.Width, bmRect.Height, bmData.Stride, bmData.Scan0, false);
						pImage = (pDIB == NULL) ? NULL : new CJPEGImage(bmRect.Width, bmRect.Height, pDIB, NULL, 4, 0, IF_CLIPBOARD, false, 0, 1, 0);
						pBitmap->UnlockBits(&bmData);
					}
				}
				delete pBitmap;
			}
		}
		if (pbmInfo != NULL) {
			::GlobalUnlock(handle);
		}
	}

	::CloseClipboard();

	return pImage;
}


void CClipboard::DoCopy(HWND hWnd, int nWidth, int nHeight, const void* pSourceImageDIB32, LPCTSTR fileName) {
	if (!::OpenClipboard(hWnd)) {
		return;
	}
	::EmptyClipboard();

	// get needed size of memory block
	uint32 nSizeLinePadded = Helpers::DoPadding(nWidth*3, 4);
	uint32 nSizeBytes = sizeof(BITMAPINFO) + nSizeLinePadded * nHeight;
	
	// Allocate memory
	HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, nSizeBytes);
	if (hMem == NULL) {
		::CloseClipboard();
		return;
	}
	void* pMemory = ::GlobalLock(hMem); 

	BITMAPINFO* pBMInfo = (BITMAPINFO*) pMemory;
	memset(pBMInfo, 0, sizeof(BITMAPINFO));

	pBMInfo->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	pBMInfo->bmiHeader.biWidth = nWidth;
	pBMInfo->bmiHeader.biHeight = nHeight;
	pBMInfo->bmiHeader.biPlanes = 1;
	pBMInfo->bmiHeader.biBitCount = 24;
	pBMInfo->bmiHeader.biCompression = BI_RGB;
	pBMInfo->bmiHeader.biXPelsPerMeter = 10000;
	pBMInfo->bmiHeader.biYPelsPerMeter = 10000;
	pBMInfo->bmiHeader.biClrUsed = 0;

	uint8* pDIBPixelsTarget = (uint8*)pMemory + sizeof(BITMAPINFO) - sizeof(RGBQUAD);
	CBasicProcessing::Convert32bppTo24bppDIB(nWidth, nHeight, pDIBPixelsTarget, pSourceImageDIB32, true);

	::GlobalUnlock(hMem); 
	::SetClipboardData(CF_DIB, hMem);

	if (fileName != NULL) {
		CopyOriginalFileNameToClipboard(fileName);
	}

	::CloseClipboard();
}
