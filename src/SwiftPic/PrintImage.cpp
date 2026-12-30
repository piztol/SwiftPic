#include "StdAfx.h"
#include "PrintImage.h"
#include "JPEGImage.h"
#include "Helpers.h"
#include "SaveImage.h"
#include "FolderPicker.h"

static const double MARGIN_INCH = 1.0 / 2.54; // 1 cm

CPrintImage::CPrintImage() {
	m_hDevMode = m_hDevNames = NULL;
}

CPrintImage::~CPrintImage() {
	if (m_hDevMode != NULL) ::GlobalFree(m_hDevMode);
	if (m_hDevNames != NULL) ::GlobalFree(m_hDevNames);
	WaitForPrintWindows();
	for (const CString& sFile : m_tempFiles) {
		::DeleteFile(sFile);
		::RemoveDirectory(sFile.Left(sFile.ReverseFind(_T('\\'))));
	}
}

static BOOL CALLBACK FindPrintWindow(HWND hWnd, LPARAM lParam) {
	DWORD nProcessId = 0;
	::GetWindowThreadProcessId(hWnd, &nProcessId);
	TCHAR sClass[64];
	if (nProcessId == ::GetCurrentProcessId() && ::IsWindowVisible(hWnd) && ::GetClassName(hWnd, sClass, _countof(sClass)) > 0 &&
		_tcscmp(sClass, _T("NativeHWNDHost")) == 0) {
		*(bool*)lParam = true;
		return FALSE;
	}
	return TRUE;
}

void CPrintImage::WaitForPrintWindows() {
	while (true) {
		bool bFound = false;
		::EnumWindows(&FindPrintWindow, (LPARAM)&bFound);
		if (!bFound) {
			return;
		}
		::MsgWaitForMultipleObjects(0, NULL, FALSE, 200, QS_ALLINPUT);
		MSG msg;
		while (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
	}
}

bool CPrintImage::PrintWithPreview(HWND hWnd, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName) {
	TCHAR sTemp[MAX_PATH];
	DWORD nLen = ::GetTempPath(MAX_PATH, sTemp);
	if (pImage == NULL || nLen == 0 || nLen >= MAX_PATH) {
		return false;
	}
	CString sFolder;
	sFolder.Format(_T("%sSwiftPicPrint%u_%u"), sTemp, ::GetCurrentProcessId(), (UINT)m_tempFiles.size());
	CString sName(sFileName == NULL ? _T("") : sFileName); // the name is shown by Windows
	sName = sName.Mid(sName.ReverseFind(_T('\\')) + 1);
	if (sName.ReverseFind(_T('.')) > 0) sName = sName.Left(sName.ReverseFind(_T('.')));
	if (sName.IsEmpty()) sName = _T("SwiftPic");
	CString sFile = sFolder + _T("\\") + sName + _T(".jpg");
	if (sFile.GetLength() >= MAX_PATH || (!::CreateDirectory(sFolder, NULL) && ::GetLastError() != ERROR_ALREADY_EXISTS)) {
		return false;
	}
	m_tempFiles.push_back(sFile);
	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	bool bStarted = CSaveImage::SaveImage(sFile, pImage, procParams, eFlags, true, false, NULL, NULL, 97, IF_JPEG) && OpenPhotoPrintWindow(sFile);
	::SetCursor(hOldCursor);
	return bStarted;
}

bool CPrintImage::Print(HWND hWnd, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName) {
	if (pImage == NULL) {
		return false;
	}

	PRINTDLGEX printDlg{ 0 };
	printDlg.lStructSize = sizeof(PRINTDLGEX);
	printDlg.hwndOwner = hWnd;
	printDlg.nStartPage = START_PAGE_GENERAL;
	if (m_hDevMode == NULL) {
		// Get the settings of the default printer. If there is none, the dialog allows to add a printer.
		::SetCursor(::LoadCursor(NULL, IDC_WAIT));
		printDlg.Flags = PD_RETURNDEFAULT;
		if (::PrintDlgEx(&printDlg) == S_OK) {
			m_hDevMode = printDlg.hDevMode;
			m_hDevNames = printDlg.hDevNames;
		}
	}

	// Select the paper orientation that is best for the image, it can be changed in the dialog
	if (m_hDevMode != NULL) {
		DEVMODE* pDevMode = (DEVMODE*)::GlobalLock(m_hDevMode);
		if (pDevMode != NULL) {
			if (pDevMode->dmFields & DM_ORIENTATION) {
				pDevMode->dmOrientation = (pImage->OrigWidth() > pImage->OrigHeight()) ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
			}
			::GlobalUnlock(m_hDevMode);
		}
	}

	printDlg.hDevMode = m_hDevMode;
	printDlg.hDevNames = m_hDevNames;
	printDlg.Flags = PD_RETURNDC | PD_ALLPAGES | PD_NOPAGENUMS | PD_NOSELECTION | PD_NOCURRENTPAGE | PD_USEDEVMODECOPIESANDCOLLATE;
	HRESULT hResult = ::PrintDlgEx(&printDlg);
	m_hDevMode = printDlg.hDevMode;
	m_hDevNames = printDlg.hDevNames;

	bool bPrinted = false;
	if (printDlg.hDC != NULL) {
		if (hResult == S_OK && printDlg.dwResultAction == PD_RESULT_PRINT) {
			bPrinted = DoPrint(printDlg.hDC, pImage, procParams, eFlags, sFileName);
		}
		::DeleteDC(printDlg.hDC);
	}
	return bPrinted;
}

bool CPrintImage::DoPrint(HDC hPrinterDC, CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, LPCTSTR sFileName) {
	DOCINFO docInfo{ 0 };
	docInfo.cbSize = sizeof(DOCINFO);
	docInfo.lpszDocName = (sFileName == NULL) ? _T("SwiftPic") : sFileName;
	if (::StartDoc(hPrinterDC, &docInfo) <= 0) {
		return false;
	}

	::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	bool bSuccess = false;
	if (::StartPage(hPrinterDC) > 0) {
		int nDpiX = ::GetDeviceCaps(hPrinterDC, LOGPIXELSX), nDpiY = ::GetDeviceCaps(hPrinterDC, LOGPIXELSY);
		// The coordinates start at the printable area, the margin is measured from the border of the paper
		CRect paper(CPoint(-::GetDeviceCaps(hPrinterDC, PHYSICALOFFSETX), -::GetDeviceCaps(hPrinterDC, PHYSICALOFFSETY)),
			CSize(::GetDeviceCaps(hPrinterDC, PHYSICALWIDTH), ::GetDeviceCaps(hPrinterDC, PHYSICALHEIGHT)));
		paper.DeflateRect(Helpers::RoundToInt(MARGIN_INCH * nDpiX), Helpers::RoundToInt(MARGIN_INCH * nDpiY));
		CRect printable(0, 0, ::GetDeviceCaps(hPrinterDC, HORZRES), ::GetDeviceCaps(hPrinterDC, VERTRES));
		CRect area;
		if (!area.IntersectRect(&paper, &printable)) {
			area = printable;
		}

		CSize imageSize = pImage->OrigSize();
		double dPixelRatio = (double)nDpiY / nDpiX;
		double dScale = min((double)area.Width() / imageSize.cx, area.Height() / (imageSize.cy * dPixelRatio));
		CSize printSize(max(1, (int)(imageSize.cx * dScale)), max(1, (int)(imageSize.cy * dPixelRatio * dScale)));
		CRect target(CPoint(area.left + (area.Width() - printSize.cx) / 2, area.top + (area.Height() - printSize.cy) / 2), printSize);

		CJPEGImage::CAlphaModeScope alphaMode(pImage, CJPEGImage::Alpha_White);
		pImage->EnableDimming(false);
		void* pDIBData = pImage->GetDIB(imageSize, imageSize, CPoint(0, 0), procParams, eFlags);
		pImage->EnableDimming(true);
		if (pDIBData != NULL) {
			BITMAPINFO bmInfo{ 0 };
			bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmInfo.bmiHeader.biWidth = imageSize.cx;
			bmInfo.bmiHeader.biHeight = -imageSize.cy;
			bmInfo.bmiHeader.biPlanes = 1;
			bmInfo.bmiHeader.biBitCount = 32;
			bmInfo.bmiHeader.biCompression = BI_RGB;
			::SetStretchBltMode(hPrinterDC, HALFTONE);
			::SetBrushOrgEx(hPrinterDC, 0, 0, NULL);
			bSuccess = ::StretchDIBits(hPrinterDC, target.left, target.top, target.Width(), target.Height(),
				0, 0, imageSize.cx, imageSize.cy, pDIBData, &bmInfo, DIB_RGB_COLORS, SRCCOPY) > 0;
		}
		bSuccess = ::EndPage(hPrinterDC) > 0 && bSuccess;
	}
	if (bSuccess) {
		::EndDoc(hPrinterDC);
	} else {
		::AbortDoc(hPrinterDC);
	}
	return bSuccess;
}
