#include "StdAfx.h"
#include "resource.h"
#include "MainDlg.h"
#include "JPEGImage.h"
#include "EXIFDisplayCtl.h"
#include "EXIFDisplay.h"
#include "RawMetadata.h"
#include "SettingsProvider.h"
#include "HelpersGUI.h"
#include "NLS.h"
#include "Clipboard.h"
#include <shlwapi.h>
#include <math.h>

static double ToDegrees(GPSCoordinate* coordinate, LPCTSTR sNegativeReference) {
	double dDegrees = coordinate->Degrees + coordinate->Minutes / 60 + coordinate->Seconds / (60 * 60);
	return (_tcsicmp(coordinate->GetReference(), sNegativeReference) == 0) ? -dDegrees : dDegrees;
}

static CString CreateGPSString(GPSCoordinate* latitude, GPSCoordinate* longitude) {
	CString sText;
	sText.Format(_T("%.4f\x00B0 %s, %.4f\x00B0 %s"), fabs(ToDegrees(latitude, _T("S"))), latitude->GetReference(), fabs(ToDegrees(longitude, _T("W"))), longitude->GetReference());
	return sText;
}

static CString CreateGPSURL(GPSCoordinate* latitude, GPSCoordinate* longitude) {
	double lng = ToDegrees(longitude, _T("W"));
	double lat = ToDegrees(latitude, _T("S"));

	CString mapProvider = CSettingsProvider::This().GPSMapProvider();

	const int BUFF_SIZE = 32;
	TCHAR buffLat[BUFF_SIZE];
	TCHAR buffLng[BUFF_SIZE];
	_stprintf_s(buffLat, BUFF_SIZE, _T("%.5f"), lat);
	_stprintf_s(buffLng, BUFF_SIZE, _T("%.5f"), lng);

	mapProvider.Replace(_T("{lat}"), buffLat);
	mapProvider.Replace(_T("{lng}"), buffLng);

	return mapProvider;
}

CEXIFDisplayCtl::CEXIFDisplayCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_bVisible = false;
	m_pPanel = m_pEXIFDisplay = new CEXIFDisplay(pMainDlg->m_hWnd, this, &OnTextClicked, this);
}

CEXIFDisplayCtl::~CEXIFDisplayCtl() {
	delete m_pEXIFDisplay;
	m_pEXIFDisplay = NULL;
}

bool CEXIFDisplayCtl::IsVisible() { 
	return CurrentImage() != NULL && m_bVisible; 
}

void CEXIFDisplayCtl::SetVisible(bool bVisible) {
	if (m_bVisible != bVisible) {
		m_bVisible = bVisible;
		InvalidateMainDlg();
	}
}

void CEXIFDisplayCtl::SetActive(bool bActive) {
	SetVisible(bActive);
}

void CEXIFDisplayCtl::AfterNewImageLoaded() {
	m_pEXIFDisplay->SetHistogram(NULL);
}

void CEXIFDisplayCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	if (CurrentImage() != NULL) {
		m_pEXIFDisplay->SetInfo(GetInfo());
		m_pEXIFDisplay->SetHistogram(CurrentImage()->GetProcessedHistogram());
	}
}

// Dates use the format selected in Windows if the user interface has the same language as Windows, else the usual format of the language
static LCID GetDateLocale() {
	static const struct { LPCTSTR Code; LCID Locale; } LOCALES[] = {
		{ _T("en"), 0x0409 }, { _T("zh"), 0x0804 }, { _T("zh-tw"), 0x0404 }, { _T("de"), 0x0407 }, { _T("fr"), 0x040C }, { _T("es"), 0x0C0A },
		{ _T("it"), 0x0410 }, { _T("ja"), 0x0411 }, { _T("ko"), 0x0412 }, { _T("pt"), 0x0816 }, { _T("pt-br"), 0x0416 }, { _T("ru"), 0x0419 }
	};
	CString sLanguage(CSettingsProvider::This().Language());
	sLanguage.MakeLower();
	for (const auto& locale : LOCALES) {
		if (sLanguage == locale.Code) {
			return (PRIMARYLANGID(LANGIDFROMLCID(::GetUserDefaultLCID())) == PRIMARYLANGID(LANGIDFROMLCID(locale.Locale))) ? LOCALE_USER_DEFAULT : locale.Locale;
		}
	}
	return LOCALE_USER_DEFAULT;
}

// Date (without the day of the week) and time in the format selected in Windows, the second line contains the day of the week
static void SetDate(CImageInfo& info, const SYSTEMTIME& time, LPCTSTR sDescription) {
	const LCID locale = GetDateLocale();
	TCHAR format[80], date[128], hour[64], day[80];
	if (::GetLocaleInfo(locale, LOCALE_SLONGDATE, format, _countof(format)) == 0) {
		return;
	}
	CString sFormat(format);
	sFormat.Replace(_T("dddd"), _T(""));
	sFormat.Trim(_T(" ,\xFF0C\x060C'"));
	if (::GetDateFormat(locale, 0, &time, sFormat, date, _countof(date)) == 0 ||
		::GetTimeFormat(locale, TIME_NOSECONDS, &time, NULL, hour, _countof(hour)) == 0 ||
		::GetDateFormat(locale, 0, &time, _T("dddd"), day, _countof(day)) == 0) {
		return;
	}
	info.Date = CString(date) + _T("  ") + hour;
	info.DateDetails = CString(day) + _T(" \x00B7 ") + sDescription;
}

static void SetFileDate(CImageInfo& info, const FILETIME* pFileTime) {
	SYSTEMTIME systemTime, localTime;
	if (pFileTime != NULL && ::FileTimeToSystemTime(pFileTime, &systemTime) && ::SystemTimeToTzSpecificLocalTime(NULL, &systemTime, &localTime)) {
		SetDate(info, localTime, CNLS::GetString(_T("Date modified")));
	}
}

static CString ExposureTimeToString(const Rational& number) {
	CString sText;
	double dSeconds = (double)number.Numerator / number.Denominator;
	if (number.Numerator == 0) {
		return sText;
	} else if (dSeconds < 0.4) {
		sText.Format(_T("1/%d s"), Helpers::RoundToInt(1.0 / dSeconds));
	} else {
		sText.Format((fabs(dSeconds - Helpers::RoundToInt(dSeconds)) < 0.05) ? _T("%.0f s") : _T("%.1f s"), dSeconds);
	}
	return sText;
}

static void AddFigure(std::vector<std::pair<CString, CString> >& figures, LPCTSTR sFormat, double dValue, LPCTSTR sName) {
	CString sValue;
	sValue.Format(sFormat, dValue);
	figures.push_back(std::make_pair(sValue, CString(CNLS::GetString(sName))));
}

static bool IsBlank(LPCTSTR sText) {
	return sText == NULL || CString(sText).Trim().IsEmpty();
}

// Some cameras write a placeholder if the lens is unknown
static CString GetLensName(LPCTSTR sText) {
	CString sLens(sText);
	sLens.Trim();
	bool bHasLetter = false;
	for (int i = 0; i < sLens.GetLength(); i++) bHasLetter = bHasLetter || _istalpha(sLens[i]);
	return (bHasLetter && sLens.CompareNoCase(_T("unknown")) != 0 && sLens.CompareNoCase(_T("n/a")) != 0) ? sLens : CString();
}

static void SetCameraDetails(CImageInfo& info, LPCTSTR sLens, LPCTSTR sFlash) {
	info.CameraDetails = GetLensName(sLens);
	if (sFlash != NULL) {
		if (!info.CameraDetails.IsEmpty()) info.CameraDetails += _T(" \x00B7 ");
		info.CameraDetails += CNLS::GetString(sFlash);
	}
}

std::vector<std::pair<CString, CString> > CEXIFDisplayCtl::GetFigures(CJPEGImage* pImage) {
	std::vector<std::pair<CString, CString> > figures;
	CEXIFReader* pEXIF = pImage->GetEXIFReader();
	CRawMetadata* pRaw = pImage->GetRawMetadata();
	CString sTime;
	double dAperture = 0, dISO = 0, dFocalLength = 0;
	if (pEXIF != NULL) {
		if (pEXIF->GetExposureTimePresent()) sTime = ExposureTimeToString(pEXIF->GetExposureTime());
		if (pEXIF->GetFNumberPresent()) dAperture = pEXIF->GetFNumber();
		if (pEXIF->GetISOSpeedPresent()) dISO = pEXIF->GetISOSpeed();
		if (pEXIF->GetFocalLengthPresent()) dFocalLength = pEXIF->GetFocalLength();
	} else if (pRaw != NULL) {
		double dTime = pRaw->GetExposureTime();
		if (dTime > 0.0) sTime = ExposureTimeToString((dTime < 1.0) ? Rational(1, Helpers::RoundToInt(1.0 / dTime)) : Rational(Helpers::RoundToInt(dTime * 10), 10));
		dAperture = pRaw->GetAperture();
		dISO = pRaw->GetIsoSpeed();
		dFocalLength = pRaw->GetFocalLength();
	}
	if (!sTime.IsEmpty()) figures.push_back(std::make_pair(sTime, CString(CNLS::GetString(_T("Shutter")))));
	if (dAperture > 0.0) AddFigure(figures, _T("f/%.1f"), dAperture, _T("Aperture"));
	if (dISO > 0.0) AddFigure(figures, _T("%.0f"), dISO, _T("ISO"));
	if (dFocalLength > 0.0) AddFigure(figures, (dFocalLength < 10) ? _T("%.1f mm") : _T("%.0f mm"), dFocalLength, _T("Focal length"));
	return figures;
}

CImageInfo CEXIFDisplayCtl::GetInfo() {
	CImageInfo info;
	CJPEGImage* pImage = CurrentImage();
	const CFileList* pFileList = m_pMainDlg->GetFileList();
	LPCTSTR sFileName = m_pMainDlg->CurrentFileName(true);
	bool bIsFile = !pImage->IsClipboardImage() && pFileList->Current() != NULL;
	if (sFileName != NULL) {
		info.Title = sFileName;
	}
	if (bIsFile) {
		info.Title += Helpers::GetMultiframeIndex(pImage);
		CString sPath(pFileList->Current());
		int nEnd = sPath.ReverseFind(_T('\\'));
		if (nEnd > 0) info.Folder = sPath.Left((nEnd == 2) ? 3 : nEnd); // keep the backslash of "C:\"
	}

	info.Size.Format(_T("%d \x00D7 %d"), pImage->FileImageSize().cx, pImage->FileImageSize().cy);
	// Chinese does not count in millions but in units of ten thousand
	CString sFormat(CNLS::GetString(_T("%.1f megapixels")));
	bool bTenThousands = sFormat.Find(_T('\x4E07')) >= 0 || sFormat.Find(_T('\x842C')) >= 0;
	info.SizeDetails.Format(sFormat, (double)pImage->FileImageSize().cx * pImage->FileImageSize().cy / (bTenThousands ? 1e4 : 1e6));
	if (!bIsFile) {
		return info;
	}
	CString sFileSize = Helpers::GetFileSizeText(pFileList->Current());
	if (!sFileSize.IsEmpty()) {
		info.SizeDetails += _T(" \x00B7 ") + sFileSize;
	}
	CString sFormatName = Helpers::GetFormatName(pImage->GetImageFormat(), pFileList->Current());
	if (!sFormatName.IsEmpty()) {
		info.SizeDetails += _T(" \x00B7 ") + sFormatName;
	}
	info.CorrectEnding = Helpers::GetCorrectEnding(pImage->GetImageFormat(), pFileList->Current());
	if (!info.CorrectEnding.IsEmpty()) {
		info.WrongEnding.Format(CNLS::GetString(_T("This is a %s file named .%s")), (LPCTSTR)sFormatName, _tcsrchr(pFileList->Current(), _T('.')) + 1);
	}

	if (pImage->IsReduced()) {
		info.Remarks.push_back(CNLS::GetString(_T("Shown at a reduced size, for viewing only")));
	}
	info.Figures = GetFigures(pImage);

	LPCTSTR sComment = NULL;
	CEXIFReader* pEXIF = pImage->GetEXIFReader();
	CRawMetadata* pRaw = pImage->GetRawMetadata();
	CString sText;
	if (pEXIF != NULL) {
		sComment = IsBlank(pEXIF->GetUserComment()) ? pEXIF->GetImageDescription() : pEXIF->GetUserComment();
		if (pEXIF->GetAcquisitionTimePresent()) {
			SetDate(info, pEXIF->GetAcquisitionTime(), CNLS::GetString(_T("Date taken")));
		} else if (pEXIF->GetDateTimePresent()) {
			SetDate(info, pEXIF->GetDateTime(), CNLS::GetString(_T("Date modified")));
		}
		if (pEXIF->IsGPSInformationPresent()) {
			info.Place = CreateGPSString(pEXIF->GetGPSLatitude(), pEXIF->GetGPSLongitude());
			info.MapURL = CreateGPSURL(pEXIF->GetGPSLatitude(), pEXIF->GetGPSLongitude());
			if (pEXIF->IsGPSAltitudePresent()) {
				info.PlaceDetails.Format(CNLS::GetString(_T("Altitude %.0f m")), pEXIF->GetGPSAltitude());
			}
		}
		if (pEXIF->GetCameraModelPresent()) {
			info.Camera = pEXIF->GetCameraModel();
		}
		SetCameraDetails(info, pEXIF->GetLens(), !pEXIF->GetFlashFiredPresent() ? NULL : pEXIF->GetFlashFired() ? _T("With flash") : _T("Without flash"));
		if (pEXIF->GetExposureBiasPresent() && fabs(pEXIF->GetExposureBias()) > 0.005) {
			sText.Format(CNLS::GetString(_T("Exposure bias %+.2f EV")), pEXIF->GetExposureBias());
			info.Remarks.push_back(sText);
		}
		if (pEXIF->GetSoftwarePresent()) {
			info.Remarks.push_back(CString(CNLS::GetString(_T("Software:"))) + _T(" ") + pEXIF->GetSoftware());
		}
	} else if (pRaw != NULL) {
		if (pRaw->GetAcquisitionTime().wYear > 1985) {
			SetDate(info, pRaw->GetAcquisitionTime(), CNLS::GetString(_T("Date taken")));
		}
		if (pRaw->IsGPSInformationPresent()) {
			info.Place = CreateGPSString(pRaw->GetGPSLatitude(), pRaw->GetGPSLongitude());
			info.MapURL = CreateGPSURL(pRaw->GetGPSLatitude(), pRaw->GetGPSLongitude());
			if (pRaw->IsGPSAltitudePresent()) {
				info.PlaceDetails.Format(CNLS::GetString(_T("Altitude %.0f m")), pRaw->GetGPSAltitude());
			}
		}
		if (pRaw->GetManufacturer()[0] != 0) {
			info.Camera = CString(pRaw->GetManufacturer()) + _T(" ") + pRaw->GetModel();
		}
		SetCameraDetails(info, pRaw->GetLens(), pRaw->IsFlashFired() ? _T("With flash") : NULL);
	}
	if (info.Date.IsEmpty()) {
		SetFileDate(info, pFileList->CurrentModificationTime());
	}
	if (IsBlank(sComment)) {
		sComment = pImage->GetJPEGComment();
	}
	if (CSettingsProvider::This().ShowJPEGComments() && !IsBlank(sComment)) {
		info.Remarks.push_back(CString(sComment).Trim());
	}
	return info;
}

void CEXIFDisplayCtl::OnTextClicked(void* pContext, CEXIFDisplay::EAction eAction, LPCTSTR sText) {
	CEXIFDisplayCtl* pThis = (CEXIFDisplayCtl*)pContext;
	switch (eAction) {
	case CEXIFDisplay::Action_OpenFolder:
		pThis->m_pMainDlg->ExecuteCommand(IDM_EXPLORE);
		return;
	case CEXIFDisplay::Action_Resize:
		pThis->m_pMainDlg->ExecuteCommand(IDM_CHANGESIZE);
		return;
	case CEXIFDisplay::Action_Settings:
		pThis->m_pMainDlg->ExecuteCommand(IDM_SETTINGS);
		return;
	case CEXIFDisplay::Action_CorrectEnding: {
			CString sNewName(pThis->m_pMainDlg->GetFileList()->CurrentFileTitle());
			sNewName = sNewName.Left(sNewName.ReverseFind(_T('.')) + 1) + sText;
			pThis->m_pMainDlg->RenameCurrentFile(sNewName);
			pThis->InvalidateMainDlg();
		}
		return;
	case CEXIFDisplay::Action_Map:
		pThis->m_pEXIFDisplay->OpenMap();
		return;
	}
	if (CClipboard::CopyText(pThis->m_pMainDlg->GetHWND(), sText)) {
		CString sMessage;
		sMessage.Format(CNLS::GetString(_T("Copied: %s")), sText);
		if (sMessage.GetLength() > 80) sMessage = sMessage.Left(80) + _T("\x2026");
		pThis->m_pMainDlg->ShowToast(sMessage);
	}
}
