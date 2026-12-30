#pragma once

#include "PanelController.h"
#include "EXIFDisplay.h"

struct CImageInfo;

// Implements functionality of the EXIF display panel
class CEXIFDisplayCtl : public CPanelController
{
public:
	CEXIFDisplayCtl(CMainDlg* pMainDlg);
	virtual ~CEXIFDisplayCtl();

	virtual float DimFactor() { return 0.5f; }

	virtual bool IsVisible();
	virtual bool IsActive() { return m_bVisible; }

	virtual void SetVisible(bool bVisible);
	virtual void SetActive(bool bActive);

	virtual void AfterNewImageLoaded();

	virtual void OnPrePaintMainDlg(HDC hPaintDC);

	// shutter, aperture, ISO and focal length, as far as known
	static std::vector<std::pair<CString, CString> > GetFigures(CJPEGImage* pImage);

private:
	bool m_bVisible;
	CEXIFDisplay* m_pEXIFDisplay;

	CImageInfo GetInfo();
	// copies the text
	static void OnTextClicked(void* pContext, CEXIFDisplay::EAction eAction, LPCTSTR sText);
};