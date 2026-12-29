#pragma once

#include "ProcessParams.h"

class CJPEGImage;

// Prints images with the photo printing window of Windows, it has a preview and several layouts.
// If it is not available, the print dialog is used. The image is then centered and as large as possible on the paper.
class CPrintImage
{
public:
	CPrintImage();
	~CPrintImage();

	// Waits until the photo printing windows are closed, they belong to this process. Call after the main window has been closed.
	static void WaitForPrintWindows();

	// Opens the photo printing window with the image as it is shown (a temporary file). Returns if this was possible.
	bool PrintWithPreview(HWND hWnd, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName);

	// Shows the print dialog and prints the image if the user confirms to print.
	// The selected printer and its settings are kept for the next image. Returns if the image was printed.
	bool Print(HWND hWnd, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName);

private:
	HGLOBAL m_hDevMode;
	HGLOBAL m_hDevNames;
	std::vector<CString> m_tempFiles; // used by the photo printing windows, deleted at the end

	static bool DoPrint(HDC hPrinterDC, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName);
};
