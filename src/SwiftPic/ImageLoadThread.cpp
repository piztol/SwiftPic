
#include "StdAfx.h"
#include "ImageLoadThread.h"
#include <gdiplus.h>
#include <wincodec.h>
#include <vector>
#include "JPEGImage.h"
#include "MessageDef.h"
#include "Helpers.h"
#include "SettingsProvider.h"
#include "ReaderBMP.h"
#include "BasicProcessing.h"
#include "TJPEGWrapper.h"
#include "PNGWrapper.h"
#include "JXLWrapper.h"
#include "HEIFWrapper.h"
#include "AVIFWrapper.h"
#include "RAWWrapper.h"
#include "WEBPWrapper.h"
#include "PSDWrapper.h"
#include "ICOWrapper.h"
#include "ICCProfileTransform.h"
#include "MaxImageDef.h"


using namespace Gdiplus;

// static initializers
volatile int CImageLoadThread::m_curHandle = 0;

/////////////////////////////////////////////////////////////////////////////////////////////
// static helpers
/////////////////////////////////////////////////////////////////////////////////////////////

// find image format of this image by reading some header bytes
static EImageFormat GetImageFormat(LPCTSTR sFileName) {
	FILE *fptr;
	if ((fptr = _tfopen(sFileName, _T("rb"))) == NULL) {
		return IF_Unknown;
	}
	unsigned char header[16] = { 0 };
	int nSize = (int)fread((void*)header, 1, 16, fptr);
	fclose(fptr);
	if (nSize < 2) {
		return IF_Unknown;
	}

	if (header[0] == 0x42 && header[1] == 0x4d) {
		return IF_WindowsBMP;
	} else if (header[0] == 0xff && header[1] == 0xd8) {
		return IF_JPEG;
	} else if (header[0] == 0x89 && header[1] == 'P' && header[2] == 'N' && header[3] == 'G' &&
		header[4] == 0x0d && header[5] == 0x0a && header[6] == 0x1a && header[7] == 0x0a) {
		return IF_PNG;
	} else if (header[0] == 'G' && header[1] == 'I' && header[2] == 'F' && header[3] == '8' &&
		(header[4] == '7' || header[4] == '9') && header[5] == 'a') {
		return IF_GIF;
	} else if (header[0] == 'R' && header[1] == 'I' && header[2] == 'F' && header[3] == 'F' &&
		header[8] == 'W' && header[9] == 'E' && header[10] == 'B' && header[11] == 'P') {
		return IF_WEBP;
	} else if ((header[0] == 0xff && header[1] == 0x0a) ||
		memcmp(header, "\x00\x00\x00\x0cJXL\x20\x0d\x0a\x87\x0a", 12) == 0) {
		return IF_JXL;
	} else if (!memcmp(header+4, "ftyp", 4)) {
		// https://github.com/strukturag/libheif/issues/83
		// https://github.com/strukturag/libheif/blob/ce1e4586b6222588c5afcd60c7ba9caa86bcc58c/libheif/heif.h#L602-L805

		// AV1: avif, avis
		if (!memcmp(header+8, "avi", 3))
			return IF_AVIF;
		// H265: heic, heix, hevc, hevx, heim, heis, hevm, hevs
		if (!memcmp(header+8, "hei", 3) || !memcmp(header+8, "hev", 3))
			return IF_HEIF;
		// Canon CR3
		if (!memcmp(header+8, "crx ", 4))
			return IF_CameraRAW;
	} else if (header[0] == '8' && header[1] == 'B' && header[2] == 'P' && header[3] == 'S') {
		return IF_PSD;
	}

	// default fallback if no matches based on magic bytes
	EImageFormat eImageFormat = Helpers::GetImageFormat(sFileName);

	bool bIsTIFF = !memcmp(header, "II*\0", 4) || !memcmp(header, "MM\0*", 4);
	if (eImageFormat != IF_Unknown && !(bIsTIFF && eImageFormat != IF_CameraRAW)) {
		return eImageFormat;
	} else if (!memcmp(header+4, "ftyp", 4)) {
		// Unspecified encoding (possibly AVIF or HEIF): mif1, mif2, msf1, miaf, 1pic
		return IF_AVIF;
	} else if (bIsTIFF) {
		// Must be checked after file extension to avoid classifying RAW as TIFF
		// A few RAW image formats use TIFF as the container
		// ex: CR2 - http://lclevy.free.fr/cr2/#key_info
		// ex: DNG - https://www.adobe.com/creativecloud/file-types/image/raw/dng-file.html#dng
		return IF_TIFF;
	}
	return IF_Unknown;
}

static EImageFormat GetBitmapFormat(Gdiplus::Bitmap * pBitmap) {
	GUID guid{ 0 };
	pBitmap->GetRawFormat(&guid);
	if (guid == Gdiplus::ImageFormatBMP) {
		return IF_WindowsBMP;
	} else if (guid == Gdiplus::ImageFormatPNG) {
		return IF_PNG;
	} else if (guid == Gdiplus::ImageFormatGIF) {
		return IF_GIF;
	} else if (guid == Gdiplus::ImageFormatTIFF) {
		return IF_TIFF;
	} else if (guid == Gdiplus::ImageFormatJPEG || guid == Gdiplus::ImageFormatEXIF) {
		return IF_JPEG;
	} else {
		return IF_Unknown;
	}
}

static bool IsTooLarge(UINT nWidth, UINT nHeight) {
	return max(nWidth, nHeight) > MAX_IMAGE_DIMENSION || (double)nWidth * nHeight > MAX_IMAGE_PIXELS;
}

// Reads an image that is too large for us at a reduced size, for viewing only. It is read in strips, so the full image is never in memory.
// Returns NULL if the image is not too large or cannot be read.
static CJPEGImage* ReadTooLargeImage(LPCTSTR sFileName, int nFrameIndex, EImageFormat eImageFormat) {
	const double MAX_REDUCED_PIXELS = 150e6;
	const UINT MAX_FULL_DIMENSION = 4000000; // the sizes below must fit into 32 bits
	CComPtr<IWICImagingFactory> pFactory;
	CComPtr<IWICBitmapDecoder> pDecoder;
	CComPtr<IWICBitmapFrameDecode> pFrame;
	CComPtr<IWICFormatConverter> pConverter;
	UINT nFrameCount, nFullWidth, nFullHeight;
	if (FAILED(pFactory.CoCreateInstance(CLSID_WICImagingFactory)) ||
		FAILED(pFactory->CreateDecoderFromFilename(sFileName, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &pDecoder)) ||
		FAILED(pDecoder->GetFrameCount(&nFrameCount)) || nFrameCount == 0) {
		return NULL;
	}
	nFrameIndex = max(0, min((int)nFrameCount - 1, nFrameIndex));
	if (FAILED(pDecoder->GetFrame(nFrameIndex, &pFrame)) || FAILED(pFrame->GetSize(&nFullWidth, &nFullHeight)) ||
		!IsTooLarge(nFullWidth, nFullHeight) || max(nFullWidth, nFullHeight) > MAX_FULL_DIMENSION) {
		return NULL;
	}
	UINT nDenominator = 2;
	while (max(nFullWidth, nFullHeight) / nDenominator >= MAX_IMAGE_DIMENSION ||
		(double)nFullWidth * nFullHeight / nDenominator / nDenominator > MAX_REDUCED_PIXELS) nDenominator *= 2;
	UINT nWidth = nFullWidth / nDenominator, nHeight = nFullHeight / nDenominator;
	if (nWidth == 0 || nHeight == 0) {
		return NULL;
	}

	WICPixelFormatGUID format;
	CComPtr<IWICComponentInfo> pInfo;
	CComPtr<IWICPixelFormatInfo2> pFormatInfo;
	BOOL bHasAlphaChannel = FALSE;
	if (SUCCEEDED(pFrame->GetPixelFormat(&format)) && SUCCEEDED(pFactory->CreateComponentInfo(format, &pInfo)) && SUCCEEDED(pInfo.QueryInterface(&pFormatInfo))) {
		pFormatInfo->SupportsTransparency(&bHasAlphaChannel);
	}

	// Large strips, because a compressed file may be decoded from its start again for each of them
	const UINT STRIP_SIZE = 64 * 1024 * 1024;
	UINT nStride = nFullWidth * 4;
	UINT nRowsPerStrip = min(nHeight, max(1u, STRIP_SIZE / nStride / nDenominator)); // rows of the reduced image
	std::unique_ptr<unsigned char[]> pPixels(new(std::nothrow) unsigned char[(size_t)nWidth * nHeight * 4]);
	std::unique_ptr<unsigned char[]> pStrip(new(std::nothrow) unsigned char[(size_t)nStride * nDenominator * nRowsPerStrip]);
	if (pPixels == NULL || pStrip == NULL || FAILED(pFactory->CreateFormatConverter(&pConverter)) ||
		FAILED(pConverter->Initialize(pFrame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) {
		return NULL;
	}
	// Average of nDenominator x nDenominator pixels. Not with IWICBitmapScaler, it returns black pixels for very wide images.
	unsigned char* pTarget = pPixels.get();
	for (UINT nRow = 0; nRow < nHeight; nRow++) {
		if (nRow % nRowsPerStrip == 0) {
			UINT nRows = min(nRowsPerStrip, nHeight - nRow) * nDenominator;
			WICRect rect = { 0, (INT)(nRow * nDenominator), (INT)nFullWidth, (INT)nRows };
			if (FAILED(pConverter->CopyPixels(&rect, nStride, nStride * nRows, pStrip.get()))) {
				return NULL;
			}
		}
		const unsigned char* pSource = pStrip.get() + (size_t)nStride * nDenominator * (nRow % nRowsPerStrip);
		for (UINT nColumn = 0; nColumn < nWidth; nColumn++, pSource += nDenominator * 4) {
			for (int nChannel = 0; nChannel < 4; nChannel++) {
				UINT nSum = 0;
				for (UINT y = 0; y < nDenominator; y++) {
					for (UINT x = 0; x < nDenominator; x++) nSum += pSource[(size_t)y * nStride + x * 4 + nChannel];
				}
				*pTarget++ = (unsigned char)(nSum / (nDenominator * nDenominator));
			}
		}
	}
	pStrip.reset();

	// convert the colors of the embedded profile to sRGB
	CComPtr<IWICColorContext> pProfile;
	UINT nProfiles = 0, nProfileSize = 0;
	if (SUCCEEDED(pFactory->CreateColorContext(&pProfile)) && SUCCEEDED(pFrame->GetColorContexts(1, &pProfile.p, &nProfiles)) && nProfiles > 0 &&
		SUCCEEDED(pProfile->GetProfileBytes(0, NULL, &nProfileSize)) && nProfileSize > 0) {
		std::vector<BYTE> profile(nProfileSize);
		if (SUCCEEDED(pProfile->GetProfileBytes(nProfileSize, profile.data(), &nProfileSize))) {
			void* transform = ICCProfileTransform::CreateTransform(profile.data(), nProfileSize, ICCProfileTransform::FORMAT_BGRA);
			ICCProfileTransform::DoTransform(transform, pPixels.get(), pPixels.get(), nWidth, nHeight);
			ICCProfileTransform::DeleteTransform(transform);
		}
	}

	bool bTransparent = bHasAlphaChannel && CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixels.get());
	CJPEGImage* pImage = new CJPEGImage(nWidth, nHeight, pPixels.get(), NULL, 4, 0, eImageFormat, false, nFrameIndex, nFrameCount, 0);
	pPixels.release();
	pImage->SetTransparent(bTransparent);
	pImage->SetReducedFrom(CSize(nFullWidth, nFullHeight));
	return pImage;
}

static CJPEGImage* ConvertGDIPlusBitmapToJPEGImage(Gdiplus::Bitmap* pBitmap, int nFrameIndex, void* pEXIFData, 
	__int64 nJPEGHash, bool &isOutOfMemory, bool &isAnimatedGIF) {

	isOutOfMemory = false;
	isAnimatedGIF = false;
	Gdiplus::Status lastStatus = pBitmap->GetLastStatus();
	if (lastStatus != Gdiplus::Ok) {
		isOutOfMemory = lastStatus == Gdiplus::OutOfMemory;
		return NULL;
	}

	if (IsTooLarge(pBitmap->GetWidth(), pBitmap->GetHeight())) {
		isOutOfMemory = true;
		return NULL;
	}

	EImageFormat eImageFormat = GetBitmapFormat(pBitmap);

	// Handle multiframe images.
	// Note that only the first frame dimension is looked at, it is unclear if GDI+ anyway supports image formats with more dimensions
	UINT nDimensions = pBitmap->GetFrameDimensionsCount();
	GUID* pDimensionIDs = new GUID[nDimensions];
	pBitmap->GetFrameDimensionsList(pDimensionIDs, nDimensions);
	int nFrameCount = (nDimensions == 0) ? 1 : pBitmap->GetFrameCount(&pDimensionIDs[0]);
	nFrameIndex = max(0, min(nFrameCount - 1, nFrameIndex));
	int nFrameTimeMs = 100;
	if (nFrameCount > 1) {
		isAnimatedGIF = eImageFormat == IF_GIF;
		int nTagFrameDelaySize = pBitmap->GetPropertyItemSize(PropertyTagFrameDelay);
		if (nTagFrameDelaySize > 0) {
			PropertyItem* pPropertyItem = (PropertyItem*)new char[nTagFrameDelaySize];
			if (pBitmap->GetPropertyItem(PropertyTagFrameDelay, nTagFrameDelaySize, pPropertyItem) == Gdiplus::Ok &&
				pPropertyItem->length / sizeof(long) > (ULONG)nFrameIndex) {
				nFrameTimeMs = ((long*)pPropertyItem->value)[nFrameIndex] * 10;
			}
			delete[] pPropertyItem;
		}
		GUID pageGuid = (eImageFormat == IF_TIFF) ? FrameDimensionPage : FrameDimensionTime;
		pBitmap->SelectActiveFrame(&pageGuid, nFrameIndex);
	}
	delete[] pDimensionIDs;

	CJPEGImage* pJPEGImage = NULL;
	bool bHasAlphaChannel = (pBitmap->GetPixelFormat() & (PixelFormatAlpha | PixelFormatPAlpha)) != 0;
	int nPaletteSize = pBitmap->GetPaletteSize();
	if (!bHasAlphaChannel && nPaletteSize > 0) {
		std::vector<uint8> palette(nPaletteSize);
		Gdiplus::ColorPalette* pPalette = (Gdiplus::ColorPalette*)palette.data();
		bHasAlphaChannel = pBitmap->GetPalette(pPalette, nPaletteSize) == Gdiplus::Ok && (pPalette->Flags & Gdiplus::PaletteFlagsHasAlpha) != 0;
	}

	Gdiplus::Rect bmRect(0, 0, pBitmap->GetWidth(), pBitmap->GetHeight());
	Gdiplus::BitmapData bmData;
	bool bLocked = true;
	lastStatus = pBitmap->LockBits(&bmRect, Gdiplus::ImageLockModeRead, bHasAlphaChannel ? PixelFormat32bppARGB : PixelFormat32bppRGB, &bmData);
	if (lastStatus == Gdiplus::Ok) {
		void* pDIB = CBasicProcessing::ConvertGdiplus32bpp(bmRect.Width, bmRect.Height, bmData.Stride, bmData.Scan0, bHasAlphaChannel);
		if (pDIB != NULL) {
			// convert the colors of the embedded profile to sRGB
			UINT nProfileSize = pBitmap->GetPropertyItemSize(PropertyTagICCProfile);
			if (nProfileSize > sizeof(Gdiplus::PropertyItem)) {
				std::vector<uint8> profile(nProfileSize);
				Gdiplus::PropertyItem* pProfile = (Gdiplus::PropertyItem*)profile.data();
				if (pBitmap->GetPropertyItem(PropertyTagICCProfile, nProfileSize, pProfile) == Gdiplus::Ok) {
					void* transform = ICCProfileTransform::CreateTransform(pProfile->value, pProfile->length, ICCProfileTransform::FORMAT_BGRA);
					ICCProfileTransform::DoTransform(transform, pDIB, pDIB, bmRect.Width, bmRect.Height);
					ICCProfileTransform::DeleteTransform(transform);
					// GDI+ converts CMYK with a standard profile, replace the colors using the embedded profile
					transform = (pBitmap->GetPixelFormat() != PixelFormat32bppCMYK) ? NULL :
						ICCProfileTransform::CreateTransform(pProfile->value, pProfile->length, ICCProfileTransform::FORMAT_CMYK);
					Gdiplus::BitmapData cmykData;
					if (transform != NULL && pBitmap->UnlockBits(&bmData) == Gdiplus::Ok) {
						if (pBitmap->LockBits(&bmRect, Gdiplus::ImageLockModeRead, PixelFormat32bppCMYK, &cmykData) == Gdiplus::Ok) {
							if (cmykData.Stride > 0) {
								ICCProfileTransform::DoTransform(transform, cmykData.Scan0, pDIB, bmRect.Width, bmRect.Height, cmykData.Stride);
							}
							pBitmap->UnlockBits(&cmykData);
						}
						bLocked = false;
					}
					ICCProfileTransform::DeleteTransform(transform);
				}
			}
			bool bTransparent = bHasAlphaChannel && CBasicProcessing::PremultiplyAlpha(bmRect.Width, bmRect.Height, pDIB);
			pJPEGImage = new CJPEGImage(bmRect.Width, bmRect.Height, pDIB, pEXIFData, 4, nJPEGHash, eImageFormat,
				eImageFormat == IF_GIF && nFrameCount > 1, nFrameIndex, nFrameCount, nFrameTimeMs);
			pJPEGImage->SetTransparent(bTransparent);
		}
		if (bLocked) pBitmap->UnlockBits(&bmData);
	} else if (lastStatus == Gdiplus::ValueOverflow || lastStatus == Gdiplus::OutOfMemory) {
		isOutOfMemory = true;
	}

	pBitmap->GetLastStatus(); // reset status

	return pJPEGImage;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Public
/////////////////////////////////////////////////////////////////////////////////////////////

CImageLoadThread::CImageLoadThread(void) : CWorkThread(true) {
	m_pLastBitmap = NULL;
}

CImageLoadThread::~CImageLoadThread(void) {
	DeleteCachedGDIBitmap();
	DeleteCachedWebpDecoder();
	DeleteCachedPngDecoder();
	DeleteCachedJxlDecoder();
	DeleteCachedAvifDecoder();
}

int CImageLoadThread::AsyncLoad(LPCTSTR strFileName, int nFrameIndex, const CProcessParams & processParams, HWND targetWnd, HANDLE eventFinished) {
	CRequest* pRequest = new CRequest(strFileName, nFrameIndex, targetWnd, processParams, eventFinished);

	ProcessAsync(pRequest);

	return pRequest->RequestHandle;
}

CImageData CImageLoadThread::GetLoadedImage(int nHandle) {
	Helpers::CAutoCriticalSection criticalSection(m_csList);
	CJPEGImage* imageFound = NULL;
	bool bFailedMemory = false;
	bool bFailedException = false;
	std::list<CRequestBase*>::iterator iter;
	for (iter = m_requestList.begin( ); iter != m_requestList.end( ); iter++ ) {
		CRequest* pRequest = (CRequest*)(*iter);
		if (pRequest->Processed && pRequest->Deleted == false && pRequest->RequestHandle == nHandle) {
			imageFound = pRequest->Image;
			bFailedMemory = pRequest->OutOfMemory;
			bFailedException = pRequest->ExceptionError;
			// only mark as deleted
			pRequest->Deleted = true;
			break;
		}
	}
	return CImageData(imageFound, bFailedMemory, bFailedException);
}

CJPEGImage* CImageLoadThread::LoadPreview(LPCTSTR strFileName, const CProcessParams& processParams) {
	if (GetImageFormat(strFileName) != IF_JPEG) {
		return NULL;
	}
	HANDLE hFile = ::CreateFile(strFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return NULL;
	}
	CJPEGImage* pImage = NULL;
	try {
		long long nFileSize = Helpers::GetFileSize(hFile);
		std::unique_ptr<unsigned char[]> pBuffer((nFileSize <= 0 || nFileSize > MAX_JPEG_FILE_SIZE) ? NULL : new(std::nothrow) unsigned char[(size_t)nFileSize]);
		DWORD nNumBytesRead;
		if (pBuffer != NULL && ::ReadFile(hFile, pBuffer.get(), (DWORD)nFileSize, &nNumBytesRead, NULL) && nNumBytesRead == nFileSize) {
			int nWidth, nHeight, nFullWidth, nFullHeight;
			void* pPixelData = TurboJpeg::ReadReducedImage(nWidth, nHeight, nFullWidth, nFullHeight, processParams.TargetWidth, processParams.TargetHeight, pBuffer.get(), (int)nFileSize);
			if (pPixelData != NULL) {
				pImage = new CJPEGImage(nWidth, nHeight, pPixelData, Helpers::FindEXIFBlock(pBuffer.get(), (int)nFileSize), 3, 1, IF_JPEG, false, 0, 1, 0);
				CProcessParams params(processParams);
				pImage->SetFileDependentProcessParams(strFileName, &params);
				CRotationParams rotation(params.RotationParams, params.RotationParams.Rotation + params.UserRotation);
				if (pImage->VerifyRotation(rotation)) {
					bool bSwapped = rotation.Rotation % 180 != 0;
					pImage->SetPreviewOfSize(bSwapped ? CSize(nFullHeight, nFullWidth) : CSize(nFullWidth, nFullHeight));
				} else {
					delete pImage;
					pImage = NULL;
				}
			}
		}
	} catch (...) {
		delete pImage;
		pImage = NULL;
	}
	::CloseHandle(hFile);
	return pImage;
}

void CImageLoadThread::ReleaseFile(LPCTSTR strFileName) {
	CReleaseFileRequest* pRequest = new CReleaseFileRequest(strFileName);
	ProcessAndWait(pRequest);
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Protected
/////////////////////////////////////////////////////////////////////////////////////////////

// Called on the processing thread
void CImageLoadThread::ProcessRequest(CRequestBase& request) {
	if (request.Type == CReleaseFileRequest::ReleaseFileRequest) {
		CReleaseFileRequest& rq = (CReleaseFileRequest&)request;
		if (rq.FileName == m_sLastFileName) {
			DeleteCachedGDIBitmap();
		}
		if (rq.FileName == m_sLastWebpFileName) {
			DeleteCachedWebpDecoder();
		}
		if (rq.FileName == m_sLastPngFileName) {
			DeleteCachedPngDecoder();
		}
		if (rq.FileName == m_sLastJxlFileName) {
			DeleteCachedJxlDecoder();
		}
		if (rq.FileName == m_sLastAvifFileName) {
			DeleteCachedAvifDecoder();
		}
		return;
	}

	CRequest& rq = (CRequest&)request;
	double dStartTime = Helpers::GetExactTickCount(); 
	// Get image format and read the image
	switch (GetImageFormat(rq.FileName)) {
		case IF_JPEG :
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadJPEGRequest(&rq);
			break;
		case IF_WindowsBMP :
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadBMPRequest(&rq);
			break;
		case IF_WEBP:
			DeleteCachedGDIBitmap();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadWEBPRequest(&rq);
			break;
		case IF_PNG:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadPNGRequest(&rq);
			break;
		case IF_JXL:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadJXLRequest(&rq);
			break;
		case IF_AVIF:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			ProcessReadAVIFRequest(&rq);
			break;
		case IF_HEIF:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadHEIFRequest(&rq);
			break;
		case IF_PSD:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadPSDRequest(&rq);
			break;
		case IF_ICO:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			rq.Image = IcoReader::ReadImage(rq.FileName, rq.OutOfMemory);
			break;
		case IF_CameraRAW:
			DeleteCachedGDIBitmap();
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadRAWRequest(&rq);
			break;
		default:
			// try with GDI+
			DeleteCachedWebpDecoder();
			DeleteCachedPngDecoder();
			DeleteCachedJxlDecoder();
			DeleteCachedAvifDecoder();
			ProcessReadGDIPlusRequest(&rq);
			break;
	}
	// then process the image if read was successful
	if (rq.Image != NULL) {
		rq.Image->SetLoadTickCount(Helpers::GetExactTickCount() - dStartTime); 
		if (!ProcessImageAfterLoad(&rq)) {
			delete rq.Image;
			rq.Image = NULL;
			rq.OutOfMemory = true;
		}
	}
}

// Called on the processing thread
void CImageLoadThread::AfterFinishProcess(CRequestBase& request) {
	if (request.Type == CReleaseFileRequest::ReleaseFileRequest) {
		return;
	}

	CRequest& rq = (CRequest&)request;
	if (rq.TargetWnd != NULL) {
		// post message to window that request has been processed
		::PostMessage(rq.TargetWnd, WM_IMAGE_LOAD_COMPLETED, 0, rq.RequestHandle);
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// Private
/////////////////////////////////////////////////////////////////////////////////////////////

static void LimitOffsets(CPoint& offsets, CSize clippingSize, const CSize & imageSize) {
	int nMaxOffsetX = (imageSize.cx - clippingSize.cx)/2;
	nMaxOffsetX = max(0, nMaxOffsetX);
	int nMaxOffsetY = (imageSize.cy - clippingSize.cy)/2;
	nMaxOffsetY = max(0, nMaxOffsetY);
	offsets.x = max(-nMaxOffsetX, min(+nMaxOffsetX, offsets.x));
	offsets.y = max(-nMaxOffsetY, min(+nMaxOffsetY, offsets.y));
}

void CImageLoadThread::DeleteCachedGDIBitmap() {
	if (m_pLastBitmap != NULL) {
		delete m_pLastBitmap;
	}
	m_pLastBitmap = NULL;
	m_sLastFileName.Empty();
}

void CImageLoadThread::DeleteCachedWebpDecoder() {
	WebpReaderWriter::DeleteCache();
	m_sLastWebpFileName.Empty();
}

void CImageLoadThread::DeleteCachedPngDecoder() {
	PngReader::DeleteCache();
	m_sLastPngFileName.Empty();
}

void CImageLoadThread::DeleteCachedJxlDecoder() {
	JxlReader::DeleteCache();
	m_sLastJxlFileName.Empty();
}

void CImageLoadThread::DeleteCachedAvifDecoder() {
	// prevent crashing when libavif/dav1d fail or missing
	UINT nPrevErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
	try {
		AvifReader::DeleteCache();
	} catch (...) {}
	SetErrorMode(nPrevErrorMode);
	m_sLastAvifFileName.Empty();
}

void CImageLoadThread::ProcessReadJPEGRequest(CRequest * request) {
	HANDLE hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return;
	}

	HGLOBAL hFileBuffer = NULL;
	void* pBuffer = NULL;
	try {
		// Don't read too huge files
		long long nFileSize = Helpers::GetFileSize(hFile);
		if (nFileSize > MAX_JPEG_FILE_SIZE) {
			request->OutOfMemory = true;
			::CloseHandle(hFile);
			return;
		}
		hFileBuffer  = ::GlobalAlloc(GMEM_MOVEABLE, nFileSize);
		pBuffer = (hFileBuffer == NULL) ? NULL : ::GlobalLock(hFileBuffer);
		if (pBuffer == NULL) {
			if (hFileBuffer) ::GlobalFree(hFileBuffer);
			request->OutOfMemory = true;
			::CloseHandle(hFile);
			return;
		}
		unsigned int nNumBytesRead;
		if (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD) &nNumBytesRead, NULL) && nNumBytesRead == nFileSize) {
			int nWidth, nHeight, nBPP;
			TJSAMP eChromoSubSampling;
			bool bOutOfMemory;
			// int nTicks = ::GetTickCount();

			void* pPixelData = TurboJpeg::ReadImage(nWidth, nHeight, nBPP, eChromoSubSampling, bOutOfMemory, pBuffer, nFileSize);
			
			/*
			TCHAR buffer[20];
			_stprintf_s(buffer, 20, _T("%d"), ::GetTickCount() - nTicks);
			::MessageBox(NULL, CString(_T("Elapsed ticks: ")) + buffer, _T("Time"), MB_OK);
			*/

			// Color and b/w JPEG is supported
			if (pPixelData != NULL && (nBPP == 3 || nBPP == 1)) {
				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, 
					Helpers::FindEXIFBlock(pBuffer, nFileSize), nBPP, 
					Helpers::CalculateJPEGFileHash(pBuffer, nFileSize), IF_JPEG, false, 0, 1, 0);
				request->Image->SetJPEGComment(Helpers::GetJPEGComment(pBuffer, nFileSize));
				request->Image->SetJPEGChromoSampling(eChromoSubSampling);
				request->Image->ReadJPEGDensity(pBuffer, (int)nFileSize);
			} else if (bOutOfMemory) {
				int nFullWidth, nFullHeight;
				pPixelData = TurboJpeg::ReadTooLargeImage(nWidth, nHeight, nFullWidth, nFullHeight, pBuffer, (int)nFileSize);
				if (pPixelData != NULL) {
					request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, Helpers::FindEXIFBlock(pBuffer, nFileSize), 3,
						Helpers::CalculateJPEGFileHash(pBuffer, nFileSize), IF_JPEG, false, 0, 1, 0);
					request->Image->SetReducedFrom(CSize(nFullWidth, nFullHeight));
				} else {
					request->OutOfMemory = true;
				}
			} else {
				// failed, try GDI+
				delete[] pPixelData;
				ProcessReadGDIPlusRequest(request);
			}
		}
	} catch (...) {
		delete request->Image;
		request->Image = NULL;
		request->ExceptionError = true;
	}
	::CloseHandle(hFile);
	if (pBuffer) ::GlobalUnlock(hFileBuffer);
	if (hFileBuffer) ::GlobalFree(hFileBuffer);
}


void CImageLoadThread::ProcessReadBMPRequest(CRequest * request) {
	bool bOutOfMemory;
	request->Image = CReaderBMP::ReadBmpImage(request->FileName, bOutOfMemory);
	if (bOutOfMemory) {
		request->OutOfMemory = true;
	} else if (request->Image == NULL) {
		// probably one of the bitmap formats that can not be read directly, try with GDI+
		ProcessReadGDIPlusRequest(request);
	}
}

void CImageLoadThread::ProcessReadWEBPRequest(CRequest * request) {
	bool bUseCachedDecoder = false;
	const wchar_t* sFileName;
	sFileName = (const wchar_t*)request->FileName;
	if (sFileName != m_sLastWebpFileName) {
		DeleteCachedWebpDecoder();
	}
	else {
		bUseCachedDecoder = true;
	}

	HANDLE hFile;
	if (!bUseCachedDecoder) {
		hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return;
		}
	}
	char* pBuffer = NULL;
	try {
		long long nFileSize = 0;
		unsigned int nNumBytesRead;
		if (!bUseCachedDecoder) {
			// Don't read too huge files
			nFileSize = Helpers::GetFileSize(hFile);
			if (nFileSize > MAX_WEBP_FILE_SIZE) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				return;
			}

			pBuffer = new(std::nothrow) char[nFileSize];
			if (pBuffer == NULL) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				return;
			}
		}
		if (bUseCachedDecoder || (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD)&nNumBytesRead, NULL) && nNumBytesRead == nFileSize)) {
			int nWidth, nHeight;
			bool bHasAnimation = bUseCachedDecoder;
			int nFrameCount = 1;
			int nFrameTimeMs = 0;
			int nBPP;
			void* pEXIFData;
			uint8* pPixelData = (uint8*)WebpReaderWriter::ReadImage(nWidth, nHeight, nBPP, bHasAnimation, nFrameCount, nFrameTimeMs, pEXIFData, request->OutOfMemory, pBuffer, nFileSize);
			if (pPixelData && nBPP == 4) {
				bool bTransparent = CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixelData);

				if (bHasAnimation) {
					m_sLastWebpFileName = sFileName;
				}
				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, pEXIFData, nBPP, 0, IF_WEBP, bHasAnimation, request->FrameIndex, nFrameCount, nFrameTimeMs);
				request->Image->SetTransparent(bTransparent);
				free(pEXIFData);
			}
			else {
				delete[] pPixelData;
				free(pEXIFData);
				DeleteCachedWebpDecoder();
			}
		}
	} catch (...) {
		delete request->Image;
		request->Image = NULL;
	}
	if (!bUseCachedDecoder) {
		::CloseHandle(hFile);
		delete[] pBuffer;
	}
}

void CImageLoadThread::ProcessReadPNGRequest(CRequest* request) {
	bool bUseCachedDecoder = false;
	const wchar_t* sFileName;
	sFileName = (const wchar_t*)request->FileName;
	if (sFileName != m_sLastPngFileName) {
		DeleteCachedPngDecoder();
	}
	else {
		bUseCachedDecoder = true;
	}

	HANDLE hFile;
	if (!bUseCachedDecoder) {
		hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return;
		}
	}
	HGLOBAL hFileBuffer = NULL;
	void* pBuffer = NULL;
	try {
		long long nFileSize;
		unsigned int nNumBytesRead;
		if (!bUseCachedDecoder) {
			// Don't read too huge files
			nFileSize = Helpers::GetFileSize(hFile);
			if (nFileSize > MAX_PNG_FILE_SIZE) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				return;
			}
			hFileBuffer = ::GlobalAlloc(GMEM_MOVEABLE, nFileSize);
			pBuffer = (hFileBuffer == NULL) ? NULL : ::GlobalLock(hFileBuffer);
			if (pBuffer == NULL) {
				if (hFileBuffer) ::GlobalFree(hFileBuffer);
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				return;
			}
		} else {
			nFileSize = 0; // to avoid compiler warnings, not used
		}
		if (bUseCachedDecoder || (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD)&nNumBytesRead, NULL) && nNumBytesRead == nFileSize)) {
			int nWidth, nHeight, nBPP, nFrameCount, nFrameTimeMs;
			bool bHasAnimation;
			uint8* pPixelData = NULL;
			void* pEXIFData = NULL;

			pPixelData = (uint8*)PngReader::ReadImage(nWidth, nHeight, nBPP, bHasAnimation, nFrameCount, nFrameTimeMs, pEXIFData, request->OutOfMemory, pBuffer, nFileSize);

			if (pPixelData != NULL) {
				if (bHasAnimation)
					m_sLastPngFileName = sFileName;
				bool bTransparent = CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixelData);

				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, pEXIFData, 4, 0, IF_PNG, bHasAnimation, request->FrameIndex, nFrameCount, nFrameTimeMs);
				request->Image->SetTransparent(bTransparent);
			} else {
				DeleteCachedPngDecoder();
				
				IStream* pStream = NULL;
				if (::CreateStreamOnHGlobal(hFileBuffer, FALSE, &pStream) == S_OK) {
					Gdiplus::Bitmap* pBitmap = Gdiplus::Bitmap::FromStream(pStream);
					bool isOutOfMemory, isAnimatedGIF;
					pEXIFData = PngReader::GetEXIFBlock(pBuffer, nFileSize);
					request->Image = ConvertGDIPlusBitmapToJPEGImage(pBitmap, 0, pEXIFData, 0, isOutOfMemory, isAnimatedGIF);
					request->OutOfMemory = request->Image == NULL && isOutOfMemory;
					pStream->Release();
					delete pBitmap;
				} else {
					request->OutOfMemory = true;
				}
			}
			free(pEXIFData);
		}
	}
	catch (...) {
		delete request->Image;
		request->Image = NULL;
		request->ExceptionError = true;
	}
	if (!bUseCachedDecoder) {
		::CloseHandle(hFile);
		if (pBuffer) ::GlobalUnlock(hFileBuffer);
		if (hFileBuffer) ::GlobalFree(hFileBuffer);
	}
}

void CImageLoadThread::ProcessReadJXLRequest(CRequest* request) {
	bool bUseCachedDecoder = false;
	const wchar_t* sFileName;
	sFileName = (const wchar_t*)request->FileName;
	if (sFileName != m_sLastJxlFileName) {
		DeleteCachedJxlDecoder();
	} else {
		bUseCachedDecoder = true;
	}

	HANDLE hFile;
	if (!bUseCachedDecoder) {
		hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return;
		}
	}
	char* pBuffer = NULL;
	UINT nPrevErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
	try {
		long long nFileSize = 0;
		unsigned int nNumBytesRead;
		if (!bUseCachedDecoder) {
			// Don't read too huge files
			nFileSize = Helpers::GetFileSize(hFile);
			if (nFileSize > MAX_JXL_FILE_SIZE) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				SetErrorMode(nPrevErrorMode);
				return;
			}

			pBuffer = new(std::nothrow) char[nFileSize];
			if (pBuffer == NULL) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				SetErrorMode(nPrevErrorMode);
				return;
			}
		}
		if (bUseCachedDecoder || (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD)&nNumBytesRead, NULL) && nNumBytesRead == nFileSize)) {
			int nWidth, nHeight, nBPP, nFrameCount, nFrameTimeMs;
			bool bHasAnimation;
			void* pEXIFData;
			uint8* pPixelData = (uint8*)JxlReader::ReadImage(nWidth, nHeight, nBPP, bHasAnimation, nFrameCount, nFrameTimeMs, pEXIFData, request->OutOfMemory, pBuffer, nFileSize);
			if (pPixelData != NULL) {
				if (bHasAnimation)
					m_sLastJxlFileName = sFileName;
				bool bTransparent = CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixelData);

				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, pEXIFData, 4, 0, IF_JXL, bHasAnimation, request->FrameIndex, nFrameCount, nFrameTimeMs);
				request->Image->SetTransparent(bTransparent);
				free(pEXIFData);
			} else {
				DeleteCachedJxlDecoder();
			}
		}
	}
	catch (...) {
		delete request->Image;
		request->Image = NULL;
		request->ExceptionError = true;
	}
	SetErrorMode(nPrevErrorMode);
	if (!bUseCachedDecoder) {
		::CloseHandle(hFile);
		// delete[] pBuffer;
	}
}

void CImageLoadThread::ProcessReadAVIFRequest(CRequest* request) {
	bool bSuccess = false;
	bool bUseCachedDecoder = false;
	const wchar_t* sFileName;
	sFileName = (const wchar_t*)request->FileName;
	if (sFileName != m_sLastAvifFileName) {
		DeleteCachedAvifDecoder();
	} else {
		bUseCachedDecoder = true;
	}

	HANDLE hFile;
	if (!bUseCachedDecoder) {
		hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return;
		}
	}
	char* pBuffer = NULL;
	UINT nPrevErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
	try {
		long long nFileSize = 0;
		unsigned int nNumBytesRead;
		if (!bUseCachedDecoder) {
			// Don't read too huge files
			nFileSize = Helpers::GetFileSize(hFile);
			if (nFileSize > MAX_HEIF_FILE_SIZE) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				SetErrorMode(nPrevErrorMode);
				return;
			}

			pBuffer = new(std::nothrow) char[nFileSize];
			if (pBuffer == NULL) {
				request->OutOfMemory = true;
				::CloseHandle(hFile);
				SetErrorMode(nPrevErrorMode);
				return;
			}
		}
		if (bUseCachedDecoder || (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD)&nNumBytesRead, NULL) && nNumBytesRead == nFileSize)) {
			int nWidth, nHeight, nBPP, nFrameCount, nFrameTimeMs;
			bool bHasAnimation;
			void* pEXIFData;
			uint8* pPixelData = (uint8*)AvifReader::ReadImage(nWidth, nHeight, nBPP, bHasAnimation, request->FrameIndex, 
				nFrameCount, nFrameTimeMs, pEXIFData, request->OutOfMemory, pBuffer, nFileSize);
			if (pPixelData != NULL) {
				if (bHasAnimation)
					m_sLastAvifFileName = sFileName;
				bool bTransparent = CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixelData);

				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, pEXIFData, 4, 0, IF_AVIF, bHasAnimation, request->FrameIndex, nFrameCount, nFrameTimeMs);
				request->Image->SetTransparent(bTransparent);
				free(pEXIFData);
				bSuccess = true;
			} else {
				DeleteCachedAvifDecoder();
			}
		}
	}
	catch (...) {
		delete request->Image;
		request->Image = NULL;
		request->ExceptionError = true;
	}
	SetErrorMode(nPrevErrorMode);
	if (!bUseCachedDecoder) {
		::CloseHandle(hFile);
		delete[] pBuffer;
	}
	if (!bSuccess)
		return ProcessReadHEIFRequest(request);
}

void CImageLoadThread::ProcessReadHEIFRequest(CRequest* request) {
	HANDLE hFile;
	hFile = ::CreateFile(request->FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE) {
		return;
	}
	char* pBuffer = NULL;
	UINT nPrevErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS);
	try {
		unsigned int nNumBytesRead;
		// Don't read too huge files
		long long nFileSize = Helpers::GetFileSize(hFile);
		if (nFileSize > MAX_HEIF_FILE_SIZE) {
			request->OutOfMemory = true;
			::CloseHandle(hFile);
			SetErrorMode(nPrevErrorMode);
			return;
		}

		pBuffer = new(std::nothrow) char[nFileSize];
		if (pBuffer == NULL) {
			request->OutOfMemory = true;
			::CloseHandle(hFile);
			SetErrorMode(nPrevErrorMode);
			return;
		}
		if (::ReadFile(hFile, pBuffer, nFileSize, (LPDWORD)&nNumBytesRead, NULL) && nNumBytesRead == nFileSize) {
			int nWidth, nHeight, nBPP, nFrameCount, nFrameTimeMs;
			nFrameCount = 1;
			nFrameTimeMs = 0;
			void* pEXIFData;
			uint8* pPixelData = (uint8*)HeifReader::ReadImage(nWidth, nHeight, nBPP, nFrameCount, pEXIFData, request->OutOfMemory, request->FrameIndex, pBuffer, nFileSize);
			if (pPixelData != NULL) {
				bool bTransparent = CBasicProcessing::PremultiplyAlpha(nWidth, nHeight, pPixelData);

				request->Image = new CJPEGImage(nWidth, nHeight, pPixelData, pEXIFData, nBPP, 0, IF_HEIF, false, request->FrameIndex, nFrameCount, nFrameTimeMs);
				request->Image->SetTransparent(bTransparent);
				free(pEXIFData);
			}
		}
	} catch(heif::Error he) {
		// invalid image
		delete request->Image;
		request->Image = NULL;
	} catch (...) {
		delete request->Image;
		request->Image = NULL;
		request->ExceptionError = true;
	}
	SetErrorMode(nPrevErrorMode);
	::CloseHandle(hFile);
	delete[] pBuffer;
}

void CImageLoadThread::ProcessReadPSDRequest(CRequest* request) {
	request->Image = PsdReader::ReadImage(request->FileName, request->OutOfMemory);
	if (request->Image == NULL && !request->OutOfMemory) {
		request->Image = PsdReader::ReadThumb(request->FileName, request->OutOfMemory);
	}
}


void CImageLoadThread::ProcessReadRAWRequest(CRequest * request) {
	bool bOutOfMemory = false;
	try {
		// The preview in the file is much faster, develop the picture only if there is none
		request->Image = RawReader::ReadImage(request->FileName, bOutOfMemory, true, false);
		if (request->Image == NULL) {
			request->Image = RawReader::ReadImage(request->FileName, bOutOfMemory, false);
		}
		if (request->Image == NULL) {
			request->Image = RawReader::ReadImage(request->FileName, bOutOfMemory, true);
		}
	} catch (...) {
		delete request->Image;
		request->Image = NULL;
	}
	if (bOutOfMemory) {
		request->OutOfMemory = true;
	}
}

void CImageLoadThread::ProcessReadGDIPlusRequest(CRequest * request) {
	const wchar_t* sFileName;
	sFileName = (const wchar_t*)request->FileName;

	Gdiplus::Bitmap* pBitmap = NULL;
	if (sFileName == m_sLastFileName) {
		pBitmap = m_pLastBitmap;
	} else {
		DeleteCachedGDIBitmap();
		m_pLastBitmap = pBitmap = new Gdiplus::Bitmap(sFileName);
		m_sLastFileName = sFileName;
	}
	bool isOutOfMemory, isAnimatedGIF;
	request->Image = ConvertGDIPlusBitmapToJPEGImage(pBitmap, request->FrameIndex, NULL, 0, isOutOfMemory, isAnimatedGIF);
	EImageFormat eImageFormat = GetBitmapFormat(pBitmap);
	if (!isAnimatedGIF) {
		DeleteCachedGDIBitmap();
	}
	if (request->Image == NULL && isOutOfMemory) {
		request->Image = ReadTooLargeImage(request->FileName, request->FrameIndex, eImageFormat);
	}
	request->OutOfMemory = request->Image == NULL && isOutOfMemory;
}

bool CImageLoadThread::ProcessImageAfterLoad(CRequest * request) {
	// set process parameters depending on filename
	request->Image->SetFileDependentProcessParams(request->FileName, &(request->ProcessParams));

	// First do rotation, this maybe modifies the width and height
	if (!request->Image->VerifyRotation(CRotationParams(request->ProcessParams.RotationParams, request->ProcessParams.RotationParams.Rotation + request->ProcessParams.UserRotation))) {
		return false;
	}

	// Do nothing (except rotation) if processing after load turned off
	if (GetProcessingFlag(request->ProcessParams.ProcFlags, PFLAG_NoProcessingAfterLoad)) {
		return true;
	}

	int nWidth = request->Image->OrigWidth();
	int nHeight = request->Image->OrigHeight();

	double dZoom = request->ProcessParams.Zoom;
	CSize newSize;
	if (dZoom < 0.0) {
		newSize = Helpers::GetImageRect(nWidth, nHeight, 
			request->ProcessParams.TargetWidth, request->ProcessParams.TargetHeight, request->ProcessParams.AutoZoomMode, dZoom);
	} else {
		newSize = CSize((int)(nWidth*dZoom + 0.5), (int)(nHeight*dZoom + 0.5));
	}

	newSize.cx = max(1, min(65535, newSize.cx));
	newSize.cy = max(1, min(65535, newSize.cy)); // max size must not be bigger than this after zoom

	// clip to target rectangle
	CSize clippedSize(min(request->ProcessParams.TargetWidth, newSize.cx), 
		min(request->ProcessParams.TargetHeight, newSize.cy));

	LimitOffsets(request->ProcessParams.Offsets, CSize(request->ProcessParams.TargetWidth, request->ProcessParams.TargetHeight), newSize);

	// this will process the image and cache the processed DIB in the CJPEGImage instance
	CPoint offsetInImage = request->Image->ConvertOffset(newSize, clippedSize, request->ProcessParams.Offsets);
	return NULL != request->Image->GetDIB(newSize, clippedSize, offsetInImage,
		request->ProcessParams.ImageProcParams, request->ProcessParams.ProcFlags);
}
