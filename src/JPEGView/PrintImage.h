#pragma once

#include "ProcessParams.h"

class CJPEGImage;

// Prints images with the print dialog of Windows. The image is centered and as large as possible on the paper.
class CPrintImage
{
public:
	CPrintImage();
	~CPrintImage();

	// Shows the print dialog and prints the image if the user confirms to print.
	// The selected printer and its settings are kept for the next image. Returns if the image was printed.
	bool Print(HWND hWnd, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName);

private:
	HGLOBAL m_hDevMode;
	HGLOBAL m_hDevNames;

	static bool DoPrint(HDC hPrinterDC, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName);
};
