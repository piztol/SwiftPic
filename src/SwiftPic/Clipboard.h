#pragma once

#include "ProcessParams.h"
#include "AnnotationModel.h"

class CJPEGImage;

// Allows to copy an image or text to the clipboard and to paste an image from the clipboard
class CClipboard {
public:
	// Copy processed full size image as a 24 bpp DIB to the clipboard, i.e. in original resolution.
	// If annotations are given, they are drawn onto the copied image. pImage is not changed.
	static void CopyFullImageToClipboard(HWND hWnd, CJPEGImage * pImage, const CImageProcessingParams& procParams,
		EProcessingFlags eFlags, LPCTSTR fileName, const Annotations::AnnotationList* pAnnotations = NULL);

	// Copy section of full size image as a 24 bpp DIB to the clipboard, i.e. in original resolution.
	static void CopyFullImageToClipboard(HWND hWnd, CJPEGImage * pImage, const CImageProcessingParams& procParams,
		EProcessingFlags eFlags, CRect clipRect, LPCTSTR fileName);

	// Returns false if the text could not be copied
	static bool CopyText(HWND hWnd, LPCTSTR sText);

	// An image or a file, e.g. copied in the Explorer
	static bool CanPaste() { return ::IsClipboardFormatAvailable(CF_DIB) || ::IsClipboardFormatAvailable(CF_HDROP); }

	// Paste image from clipboard. Returns NULL if paste failed. The caller gets ownership of the returned image.
	static CJPEGImage* PasteImageFromClipboard(HWND hWnd, const CImageProcessingParams& procParams, EProcessingFlags eFlags);

private:
	CClipboard(void);

	static void DoCopy(HWND hWnd, int nWidth, int nHeight, const void* pSourceImageDIB32, LPCTSTR fileName);
};
