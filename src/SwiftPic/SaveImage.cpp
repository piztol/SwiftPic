#include "StdAfx.h"
#include "SaveImage.h"
#include "JPEGImage.h"
#include "BasicProcessing.h"
#include "Helpers.h"
#include "SettingsProvider.h"
#include "EXIFReader.h"
#include "TJPEGWrapper.h"
#include "JPEGLosslessTransform.h"
#include "WEBPWrapper.h"
#include "AnnotationRenderer.h"
#include <gdiplus.h>
#include <vector>

//////////////////////////////////////////////////////////////////////////////////////////////
// Helpers
//////////////////////////////////////////////////////////////////////////////////////////////

// Writes a file without damaging an existing file with the same name if something goes wrong.
// The data is written to a temporary file in the same folder. The target file is only replaced after everything was written.
class CSafeFileReplacer {
public:
	CSafeFileReplacer(LPCTSTR sTargetFileName) : m_sTargetFileName(sTargetFileName), m_bCommitted(false) {
		m_bTargetExists = ::GetFileAttributes(sTargetFileName) != INVALID_FILE_ATTRIBUTES;
		int nIndex = m_sTargetFileName.ReverseFind(_T('\\'));
		CString sFolder = (nIndex >= 0) ? m_sTargetFileName.Left(nIndex + 1) : CString(_T(".\\"));
		TCHAR sTempFileName[MAX_PATH];
		if (sFolder.GetLength() < MAX_PATH - 14 && ::GetTempFileName(sFolder, _T("jpv"), 0, sTempFileName) != 0) {
			m_sTempFileName = sTempFileName;
		} else if (sFolder.GetLength() >= MAX_PATH - 14) {
			// GetTempFileName() does not support long paths
			CString sTempFile;
			sTempFile.Format(_T("%sjpv%08X.tmp"), (LPCTSTR)sFolder, ::GetTickCount() ^ ::GetCurrentProcessId());
			HANDLE hFile = ::CreateFile(sTempFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
			if (hFile != INVALID_HANDLE_VALUE) {
				::CloseHandle(hFile);
				m_sTempFileName = sTempFile;
			}
		} // else: no new files can be created in this folder, write directly to the target file
	}

	~CSafeFileReplacer() {
		if (!m_bCommitted) {
			if (!m_sTempFileName.IsEmpty()) {
				::DeleteFile(m_sTempFileName);
			} else if (!m_bTargetExists) {
				::DeleteFile(m_sTargetFileName); // partially written new file
			}
		}
	}

	// Name of the file to which the data must be written
	LPCTSTR FileNameForWriting() const { return m_sTempFileName.IsEmpty() ? m_sTargetFileName : m_sTempFileName; }

	// Call after the data has been written and the file was closed. Returns false if the target file could not be replaced.
	bool Commit() {
		if (m_sTempFileName.IsEmpty()) {
			m_bCommitted = true;
			return true;
		}
		if (m_bTargetExists) {
			// Links must stay links, therefore only replace the file if it is a real file
			bool bIsLink = (::GetFileAttributes(m_sTargetFileName) & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
			// This keeps creation date, attributes and access rights of the target file
			m_bCommitted = !bIsLink && ::ReplaceFile(m_sTargetFileName, m_sTempFileName, NULL,
				REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL);
			if (m_bCommitted) {
				return true;
			}
		}
		if (::GetFileAttributes(m_sTargetFileName) == INVALID_FILE_ATTRIBUTES) {
			m_bCommitted = ::MoveFileEx(m_sTempFileName, m_sTargetFileName, MOVEFILE_COPY_ALLOWED) != FALSE;
			if (!m_bCommitted && m_bTargetExists) {
				m_bCommitted = true; // the temporary file is the only copy of the image, do not delete it
				return false;
			}
			return m_bCommitted;
		}
		// Not all file systems support replacing files
		return ::CopyFile(m_sTempFileName, m_sTargetFileName, FALSE) != FALSE; // temporary file is deleted in destructor
	}

private:
	CString m_sTargetFileName;
	CString m_sTempFileName;
	bool m_bTargetExists;
	bool m_bCommitted;
};

// Writes the given data to the given file, returns if successful
static bool WriteToFile(LPCTSTR sFileName, const void* pData, size_t nSize) {
	if (pData == NULL || nSize == 0) {
		return false;
	}
	FILE* fptr = _tfopen(sFileName, _T("wb"));
	if (fptr == NULL) {
		return false;
	}
	bool bSuccess = fwrite(pData, 1, nSize, fptr) == nSize;
	// closing writes the buffered data, this can fail too, e.g. when the disk is full
	return fclose(fptr) == 0 && bSuccess;
}

// Removes an existing comment segment (if any) from the JPEG stream
static void RemoveExistingCommentSegment(std::vector<uint8>& stream) {
	uint8* pCommentSeg = (uint8*)Helpers::FindJPEGMarker(stream.data(), (int)stream.size(), 0xFE);
	if (pCommentSeg != NULL) {
		size_t nStart = pCommentSeg - stream.data();
		if (nStart + 4 <= stream.size()) {
			size_t nEnd = nStart + 2 + pCommentSeg[2] * 256 + pCommentSeg[3]; // +2: marker is not included in segment length
			if (nEnd <= stream.size()) {
				stream.erase(stream.begin() + nStart, stream.begin() + nEnd);
			}
		}
	}
}

// Inserts the specified string as a JPEG comment into the JPEG stream.
// The string is written as UTF-8
static void InsertCommentBlock(std::vector<uint8>& stream, LPCTSTR comment) {
	const int MAX_COMMENT_LEN = 4096;
	if (stream.size() < 6 || stream[0] != 0xFF || stream[1] != 0xD8 || stream[2] != 0xFF) {
		return; // not a JPEG
	}

	int numberOfCharsToConvert = min(MAX_COMMENT_LEN, (int)_tcslen(comment));
	int utf8Length = ::WideCharToMultiByte(CP_UTF8, 0, comment, numberOfCharsToConvert, NULL, 0, NULL, NULL);
	if (utf8Length == 0) {
		return;
	}

	// Comment segment: two bytes marker, two bytes segment length, text
	int nCommentSegLen = 2 + utf8Length;
	std::vector<uint8> segment(2 + nCommentSegLen);
	segment[0] = 0xFF;
	segment[1] = 0xFE;
	segment[2] = nCommentSegLen >> 8;
	segment[3] = nCommentSegLen & 0xFF;
	::WideCharToMultiByte(CP_UTF8, 0, comment, numberOfCharsToConvert, (char*)&(segment[4]), utf8Length, 0, 0);

	// Insert before the first marker, but the JFIF block must remain the first one
	size_t nPosition = 2;
	if (stream[3] == 0xE0) {
		nPosition += 2 + stream[4] * 256 + stream[5];
	}
	if (nPosition <= stream.size()) {
		stream.insert(stream.begin() + nPosition, segment.begin(), segment.end());
	}
}

// Gets the thumbnail as a 24 bpp BGR DIB, returns size of thumbnail in sizeThumb
static void* GetThumbnailDIB(CJPEGImage * pImage, CSize& sizeThumb) {
	EProcessingFlags eFlags = pImage->GetLastProcessFlags();
	eFlags = (EProcessingFlags)(eFlags | PFLAG_HighQualityResampling);
	eFlags = (EProcessingFlags)(eFlags & ~PFLAG_AutoContrastSection);
	eFlags = (EProcessingFlags)(eFlags & ~PFLAG_KeepParams);
	CImageProcessingParams params = pImage->GetLastProcessParams();
	params.Sharpen = 0.0;
	double dZoom;
	sizeThumb = Helpers::GetImageRect(pImage->OrigWidth(), pImage->OrigHeight(), 160, 160, Helpers::ZM_FitToScreenNoZoom, dZoom);
	void* pDIB32bpp = pImage->GetThumbnailDIB(sizeThumb, params, eFlags);
	if (pDIB32bpp == NULL) {
		return NULL;
	}
	uint32 nSizeLinePadded = Helpers::DoPadding(sizeThumb.cx*3, 4);
	uint32 nSizeBytes = nSizeLinePadded*sizeThumb.cy;
	char* pDIB = new char[nSizeBytes];
	CBasicProcessing::Convert32bppTo24bppDIB(sizeThumb.cx, sizeThumb.cy, pDIB, pDIB32bpp, false);
	return pDIB;
}

static int GetJFIFBlockLength(unsigned char* pJPEGStream) {
	int nJFIFLength = 0;
	if (pJPEGStream[2] == 0xFF && pJPEGStream[3] == 0xE0) {
		nJFIFLength = pJPEGStream[4]*256 + pJPEGStream[5] + 2;
	}
	return nJFIFLength;
}

// Gets the EXIF block of the image for the saved image: Not rotated and with a thumbnail showing the saved image
static void CreateEXIFBlock(CJPEGImage * pImage, bool bDeleteThumbnail, bool bAnnotated, std::vector<uint8>& exifBlock) {
	const int cnAdditionalThumbBytes = 32000;
	const int nEXIFLen = pImage->GetEXIFDataLength();
	bool bOutOfMemory;
	exifBlock.assign(nEXIFLen + cnAdditionalThumbBytes, 0);
	memcpy(exifBlock.data(), pImage->GetEXIFData(), nEXIFLen);
	int nEXIFBlockLenCorrection = 0;

	// Set image orientation back to normal orientation, we save the pixels as displayed
	CEXIFReader exifReader(exifBlock.data(), IF_JPEG);
	exifReader.WriteImageOrientation(1); // 1 means default orientation (unrotated)
	if (bAnnotated) {
		// Thumbnail and maker note (may contain a preview) show the image without annotations, i.e. also areas made unrecognizable
		bDeleteThumbnail = true;
		exifReader.ClearMakerNote();
	}
	if (!bDeleteThumbnail) {
		bDeleteThumbnail = true; // delete thumbnail if it cannot be updated, it would not show the saved image
		if (exifReader.HasJPEGCompressedThumbnail()) {
			// recreate EXIF thumbnail image
			CSize sizeThumb;
			char* pDIBThumb = (char*)GetThumbnailDIB(pImage, sizeThumb);
			if (pDIBThumb != NULL) {
				int nJPEGThumbStreamLen;
				unsigned char* pJPEGThumb = (unsigned char*) TurboJpeg::Compress(pDIBThumb, sizeThumb.cx, sizeThumb.cy, nJPEGThumbStreamLen, bOutOfMemory, 70);
				if (pJPEGThumb != NULL) {
					int nThumbJFIFLen = GetJFIFBlockLength(pJPEGThumb);
					bDeleteThumbnail = !exifReader.UpdateJPEGThumbnail(pJPEGThumb + 2 + nThumbJFIFLen, nJPEGThumbStreamLen - 2 - nThumbJFIFLen,
						cnAdditionalThumbBytes, nEXIFBlockLenCorrection);
					TurboJpeg::Free(pJPEGThumb);
				}
				delete[] pDIBThumb;
			}
		}
	}
	if (bDeleteThumbnail) {
		exifReader.DeleteThumbnail();
	}
	exifBlock.resize(nEXIFLen + nEXIFBlockLenCorrection);
}

// Compresses the 24 bpp DIB to a JPEG stream including the meta data of the original image. Returns false in case of error.
static bool CompressToJPEG(CJPEGImage * pImage, void* pData, int nWidth, int nHeight, int nQuality,
							 bool bDeleteThumbnail, bool bAnnotated, std::vector<uint8>& stream) {
	int nJPEGStreamLen;
	bool bOutOfMemory;
	unsigned char* pCompressed = (unsigned char*) TurboJpeg::Compress(pData, nWidth, nHeight,
		nJPEGStreamLen, bOutOfMemory, nQuality);
	if (pCompressed == NULL) {
		return false;
	}

	// Keep the print resolution
	int nJFIFLength = GetJFIFBlockLength(pCompressed);
	bool bHasDensity = pImage->GetDensityUnit() != 0 && nJFIFLength >= 16;
	if (bHasDensity) {
		CSize density = pImage->GetDensity();
		pCompressed[13] = (uint8)pImage->GetDensityUnit();
		pCompressed[14] = (uint8)(density.cx >> 8);
		pCompressed[15] = (uint8)density.cx;
		pCompressed[16] = (uint8)(density.cy >> 8);
		pCompressed[17] = (uint8)density.cy;
	}

	// If EXIF data is present, add it. The JFIF block is only needed for the print resolution.
	if (pImage->GetEXIFData() != NULL) {
		std::vector<uint8> exifBlock;
		CreateEXIFBlock(pImage, bDeleteThumbnail, bAnnotated, exifBlock);
		stream.assign(pCompressed, pCompressed + 2 + (bHasDensity ? nJFIFLength : 0)); // SOI
		stream.insert(stream.end(), exifBlock.begin(), exifBlock.end());
		stream.insert(stream.end(), pCompressed + 2 + nJFIFLength, pCompressed + nJPEGStreamLen);
	} else {
		stream.assign(pCompressed, pCompressed + nJPEGStreamLen);
	}
	TurboJpeg::Free(pCompressed);

	// Take over existing JPEG comment from the old image
	LPCTSTR sComment = pImage->GetJPEGComment();
	if (sComment != NULL && sComment[0] != 0) {
		RemoveExistingCommentSegment(stream);
		InsertCommentBlock(stream, sComment);
	}
	return true;
}

// pData must point to a 24 bit BGR DIB or to a 32 bit BGRA DIB if there is an alpha channel
static bool SaveWebP(LPCTSTR sFileName, void* pData, int nWidth, int nHeight, bool bHasAlpha, int nQuality, bool bUseLosslessWEBP) {
	size_t nSize = 0;
	void* pOutput = WebpReaderWriter::Compress(pData, nWidth, nHeight, nSize, (nQuality > 0) ? nQuality : CSettingsProvider::This().WEBPSaveQuality(), bHasAlpha, bUseLosslessWEBP);
	bool bSuccess = WriteToFile(sFileName, pOutput, nSize);
	if (pOutput != NULL) {
		WebpReaderWriter::FreeMemory(pOutput);
	}
	return bSuccess;
}

// Copied from MS sample
static int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
   UINT  num = 0;          // number of image encoders
   UINT  size = 0;         // size of the image encoder array in bytes

   Gdiplus::GetImageEncodersSize(&num, &size);
   if(size == 0)
	  return -1;  // Failure

   Gdiplus::ImageCodecInfo* pImageCodecInfo = (Gdiplus::ImageCodecInfo*)(malloc(size));

   Gdiplus::GetImageEncoders(num, size, pImageCodecInfo);

   for(UINT j = 0; j < num; ++j) {
	  if( wcscmp(pImageCodecInfo[j].MimeType, format) == 0 ) {
		 *pClsid = pImageCodecInfo[j].Clsid;
		 free(pImageCodecInfo);
		 return j;  // Success
	  }    
   }

   free(pImageCodecInfo);
   return -1;  // Failure
}

// Saves the given 24 bpp DIB data (32 bpp if there is an alpha channel) to the file name given using GDI+
static bool SaveGDIPlus(CJPEGImage * pImage, LPCTSTR sFileName, EImageFormat eFileFormat, void* pData, int nWidth, int nHeight, bool bHasAlpha) {
	Gdiplus::Bitmap* pBitmap = new Gdiplus::Bitmap(nWidth, nHeight, bHasAlpha ? nWidth*4 : Helpers::DoPadding(nWidth*3, 4),
		bHasAlpha ? PixelFormat32bppARGB : PixelFormat24bppRGB, (BYTE*)pData);
	if (pBitmap->GetLastStatus() != Gdiplus::Ok) {
		delete pBitmap;
		return false;
	}

	if (pImage->GetDensityUnit() != 0) {
		float fUnitsPerInch = (pImage->GetDensityUnit() == 2) ? 2.54f : 1.0f;
		pBitmap->SetResolution(pImage->GetDensity().cx * fUnitsPerInch, pImage->GetDensity().cy * fUnitsPerInch);
	}

	const wchar_t* sMIMEType = NULL;
	switch (eFileFormat) {
		case IF_WindowsBMP:
			sMIMEType = L"image/bmp";
			break;
		case IF_PNG:
			sMIMEType = L"image/png";
			break;
		case IF_TIFF:
			sMIMEType = L"image/tiff";
			break;
	}

	CLSID encoderClsid;
	int result = (sMIMEType == NULL) ? -1 : GetEncoderClsid(sMIMEType, &encoderClsid);
	if (result < 0) {
		delete pBitmap;
		return false;
	}

	const wchar_t* sFileNameUnicode;
	sFileNameUnicode = (const wchar_t*)sFileName;

	bool bOk = pBitmap->Save(sFileNameUnicode, &encoderClsid, NULL) == Gdiplus::Ok;

	delete pBitmap;
	return bOk;
}

// Reads a whole file, returns false if this fails
static bool ReadFromFile(LPCTSTR sFileName, std::vector<uint8>& data) {
	const __int64 MAX_JPEG_FILE_SIZE = 1024 * 1024 * 500;
	FILE* fptr = _tfopen(sFileName, _T("rb"));
	if (fptr == NULL) {
		return false;
	}
	_fseeki64(fptr, 0, SEEK_END);
	__int64 nSize = _ftelli64(fptr);
	bool bSuccess = nSize > 0 && nSize <= MAX_JPEG_FILE_SIZE;
	if (bSuccess) {
		_fseeki64(fptr, 0, SEEK_SET);
		data.resize((size_t)nSize);
		bSuccess = fread(data.data(), 1, data.size(), fptr) == data.size();
	}
	fclose(fptr);
	return bSuccess;
}

// Removes the index of further images in the file (e.g. previews), it is not valid anymore for a changed file
static void RemoveMultiPictureIndex(std::vector<uint8>& stream) {
	size_t nPos = 2;
	while (nPos + 8 <= stream.size() && stream[nPos] == 0xFF && stream[nPos + 1] >= 0xC0 && stream[nPos + 1] != 0xDA) {
		size_t nLength = 2 + stream[nPos + 2] * 256 + stream[nPos + 3];
		if (stream[nPos + 1] == 0xE2 && memcmp(&stream[nPos + 4], "MPF", 4) == 0 && nPos + nLength <= stream.size()) {
			stream.erase(stream.begin() + nPos, stream.begin() + nPos + nLength);
		} else {
			nPos += nLength;
		}
	}
}

// Returns if the image is saved with the colors of the original image
static bool HasOriginalColors(const CImageProcessingParams& params, EProcessingFlags eFlags) {
	auto IsEqual = [](double dValue, double dNeutral) { return fabs(dValue - dNeutral) < 1e-6; };
	return !GetProcessingFlag(eFlags, PFLAG_AutoContrast) && !GetProcessingFlag(eFlags, PFLAG_LDC) && 
		IsEqual(params.Contrast, 0) && IsEqual(params.Gamma, 1) && IsEqual(params.Saturation, 1) &&
		IsEqual(params.CyanRed, 0) && IsEqual(params.MagentaGreen, 0) && IsEqual(params.YellowBlue, 0) && IsEqual(params.UnsharpAmount, 0);
}

// A JPEG that has only been rotated by multiples of 90 degrees and mirrored is not compressed again if possible.
// Returns false if the image must be saved in the normal way.
static bool TransformJPEGLossless(CJPEGImage * pImage, LPCTSTR sSourceFile, std::vector<uint8>& stream) {
	int nRotation;
	bool bMirrored;
	std::vector<uint8> source;
	if (pImage->GetImageFormat() != IF_JPEG || pImage->IsClipboardImage() || !pImage->GetOrientationInFile(nRotation, bMirrored) ||
		!ReadFromFile(sSourceFile, source)) {
		return false;
	}
	// the file may have been changed since it was read
	if (pImage->GetPixelHash() == 0 || Helpers::CalculateJPEGFileHash(source.data(), (int)source.size()) != pImage->GetPixelHash() ||
		!CJPEGLosslessTransform::Transform(source, nRotation, bMirrored, stream)) {
		return false;
	}
	RemoveMultiPictureIndex(stream);
	uint8* pEXIF = (uint8*)Helpers::FindEXIFBlock(stream.data(), (int)stream.size());
	if (pImage->GetEXIFData() != NULL && pEXIF != NULL) {
		std::vector<uint8> exifBlock;
		CreateEXIFBlock(pImage, false, false, exifBlock);
		size_t nStart = pEXIF - stream.data(), nEnd = nStart + 2 + pEXIF[2] * 256 + pEXIF[3];
		stream.erase(stream.begin() + nStart, stream.begin() + nEnd);
		stream.insert(stream.begin() + nStart, exifBlock.begin(), exifBlock.end());
	}
	return true;
}

//////////////////////////////////////////////////////////////////////////////////////////////
// CSaveImage
//////////////////////////////////////////////////////////////////////////////////////////////

bool CSaveImage::SaveImage(LPCTSTR sFileName, CJPEGImage * pImage, const CImageProcessingParams& procParams,
			 EProcessingFlags eFlags, bool bFullSize, bool bUseLosslessWEBP,
			 const Annotations::AnnotationList* pAnnotations, LPCTSTR sRotatedSourceFile, int nQuality, EImageFormat eFormat) {
	pImage->EnableDimming(false);
	const EImageFormat eFileFormat = (eFormat == IF_Unknown) ? Helpers::GetImageFormat(sFileName) : eFormat;

	if (bFullSize && sRotatedSourceFile != NULL && nQuality <= 0 && eFileFormat == IF_JPEG && (pAnnotations == NULL || pAnnotations->empty()) &&
		HasOriginalColors(procParams, eFlags)) {
		bool bSaved = false;
		try {
			std::vector<uint8> stream;
			if (TransformJPEGLossless(pImage, sRotatedSourceFile, stream)) {
				CSafeFileReplacer targetFile(sFileName);
				bSaved = WriteToFile(targetFile.FileNameForWriting(), stream.data(), stream.size()) && targetFile.Commit();
			}
		} catch (...) {
			bSaved = false; // e.g. out of memory, try to save in the normal way
		}
		if (bSaved) {
			pImage->EnableDimming(true);
			return true;
		}
	}

	bool bKeepAlpha = pImage->IsTransparent() && SupportsAlpha(eFileFormat);
	CJPEGImage::CAlphaModeScope alphaMode(pImage, bKeepAlpha ? CJPEGImage::Alpha_Keep : CJPEGImage::Alpha_White);

	CSize imageSize;
	void* pDIB32bpp;

	if (bFullSize) {
		imageSize = pImage->OrigSize();
		pDIB32bpp = pImage->GetDIB(imageSize, imageSize, CPoint(0, 0), procParams, eFlags);
	} else {
		imageSize = CSize(pImage->DIBWidth(), pImage->DIBHeight());
		pDIB32bpp = pImage->DIBPixelsLastProcessed(true);
	}

	if (pDIB32bpp == NULL) {
		pImage->EnableDimming(true);
		return false;
	}

	size_t nSizeLinePadded = bKeepAlpha ? imageSize.cx*4 : Helpers::DoPadding(imageSize.cx*3, 4);
	char* pDIB = new(std::nothrow) char[nSizeLinePadded * imageSize.cy];
	if (pDIB == NULL) {
		pImage->EnableDimming(true);
		return false;
	}
	if (bKeepAlpha) {
		memcpy(pDIB, pDIB32bpp, nSizeLinePadded * imageSize.cy);
	} else {
		CBasicProcessing::Convert32bppTo24bppDIB(imageSize.cx, imageSize.cy, pDIB, pDIB32bpp, false);
	}
	bool bDrawAnnotations = pAnnotations != NULL && !pAnnotations->empty() && bFullSize;
	if (bDrawAnnotations) {
		CAnnotationRenderer::CTarget target(pDIB, imageSize, bKeepAlpha ? 4 : 3);
		target.HasAlpha = bKeepAlpha;
		CAnnotationRenderer::Render(target, *pAnnotations);
	}
	if (bKeepAlpha) {
		CBasicProcessing::UnpremultiplyAlpha(imageSize.cx, imageSize.cy, pDIB);
	}
	bool bAnnotated = bDrawAnnotations || pImage->IsAnnotated();

	bool bSuccess = false;
	try {
		CSafeFileReplacer targetFile(sFileName);
		LPCTSTR sFileToWrite = targetFile.FileNameForWriting();
		if (eFileFormat == IF_JPEG || eFileFormat == IF_JPEG_Embedded) {
			// Save JPEG not over GDI+ - we want to keep the meta-data if there is meta-data
			std::vector<uint8> stream;
			bSuccess = CompressToJPEG(pImage, pDIB, imageSize.cx, imageSize.cy, (nQuality > 0) ? nQuality : CSettingsProvider::This().JPEGSaveQuality(), !bFullSize, bAnnotated, stream) &&
				WriteToFile(sFileToWrite, stream.data(), stream.size());
		} else {
			if (eFileFormat == IF_WEBP) {
				bSuccess = SaveWebP(sFileToWrite, pDIB, imageSize.cx, imageSize.cy, bKeepAlpha, nQuality, bUseLosslessWEBP);
			} else {
				bSuccess = SaveGDIPlus(pImage, sFileToWrite, eFileFormat, pDIB, imageSize.cx, imageSize.cy, bKeepAlpha);
			}
		}
		bSuccess = bSuccess && targetFile.Commit();
	} catch (...) {
		bSuccess = false; // out of memory or failure in one of the image libraries
	}

	delete[] pDIB;
	pDIB = NULL;

	pImage->EnableDimming(true);

	return bSuccess;
}

bool CSaveImage::SupportsAlpha(EImageFormat eFormat) {
	return eFormat == IF_PNG || eFormat == IF_WEBP || eFormat == IF_TIFF;
}

bool CSaveImage::CanSaveLossless(CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, const Annotations::AnnotationList* pAnnotations) {
	int nRotation;
	bool bMirrored;
	return pImage->GetImageFormat() == IF_JPEG && pImage->GetOrientationInFile(nRotation, bMirrored) && (pAnnotations == NULL || pAnnotations->empty()) &&
		HasOriginalColors(procParams, eFlags) && pImage->OrigWidth() % 16 == 0 && pImage->OrigHeight() % 16 == 0;
}

__int64 CSaveImage::GetCompressedSize(EImageFormat eFormat, void* pDIB, int nWidth, int nHeight, bool bHasAlpha, int nQuality, bool bUseLosslessWEBP) {
	__int64 nResult = 0;
	if (eFormat == IF_JPEG) {
		int nSize = 0;
		bool bOutOfMemory;
		void* pOutput = TurboJpeg::Compress(pDIB, nWidth, nHeight, nSize, bOutOfMemory, nQuality);
		if (pOutput != NULL) {
			nResult = nSize;
			TurboJpeg::Free((unsigned char*)pOutput);
		}
	} else if (eFormat == IF_WEBP) {
		size_t nSize = 0;
		void* pOutput = WebpReaderWriter::Compress(pDIB, nWidth, nHeight, nSize, nQuality, bHasAlpha, bUseLosslessWEBP);
		if (pOutput != NULL) {
			nResult = nSize;
			WebpReaderWriter::FreeMemory(pOutput);
		}
	} else {
		CLSID encoderClsid;
		IStream* pStream = NULL;
		if (GetEncoderClsid((eFormat == IF_PNG) ? L"image/png" : (eFormat == IF_TIFF) ? L"image/tiff" : L"image/bmp", &encoderClsid) >= 0 &&
			SUCCEEDED(::CreateStreamOnHGlobal(NULL, TRUE, &pStream))) {
			{
				Gdiplus::Bitmap bitmap(nWidth, nHeight, bHasAlpha ? nWidth * 4 : Helpers::DoPadding(nWidth * 3, 4), bHasAlpha ? PixelFormat32bppARGB : PixelFormat24bppRGB, (BYTE*)pDIB);
				STATSTG stat = { 0 };
				if (bitmap.Save(pStream, &encoderClsid, NULL) == Gdiplus::Ok && SUCCEEDED(pStream->Stat(&stat, STATFLAG_NONAME))) {
					nResult = stat.cbSize.QuadPart;
				}
			}
			pStream->Release();
		}
	}
	return nResult;
}
