#pragma once

#include "Panel.h"
#include <vector>

class CHistogram;

// Texts shown on the information panel. Empty texts are not shown.
struct CImageInfo {
	CString Title; // file name
	CString Folder;
	CString WrongEnding, CorrectEnding; // only if the file has the ending of another format
	CString Size, SizeDetails;
	CString Date, DateDetails;
	CString Camera, CameraDetails;
	CString Place, PlaceDetails;
	CString MapURL;
	std::vector<std::pair<CString, CString> > Figures; // value and name, e.g. of the aperture
	std::vector<CString> Remarks; // details that are rarely needed

	bool operator==(const CImageInfo& other) const {
		return Title == other.Title && Folder == other.Folder && WrongEnding == other.WrongEnding && CorrectEnding == other.CorrectEnding && Size == other.Size && SizeDetails == other.SizeDetails &&
			Date == other.Date && DateDetails == other.DateDetails && Camera == other.Camera && CameraDetails == other.CameraDetails &&
			Place == other.Place && PlaceDetails == other.PlaceDetails && MapURL == other.MapURL && Figures == other.Figures && Remarks == other.Remarks;
	}
};

// Side panel with the information about the image (used when F2 is pressed)
class CEXIFDisplay : public CPanel
{
public:
	enum {
		ID_btnMap,
		ID_btnCorrectEnding,
		ID_btnSettings
	};
	// What a click on a text does
	enum EAction {
		Action_Copy,
		Action_OpenFolder,
		Action_Resize,
		Action_Map,
		Action_CorrectEnding, // the text is the new ending
		Action_Settings
	};
	typedef void TextClickedHandler(void* pContext, EAction eAction, LPCTSTR sText);

	// The handler is called when the user clicks on a text of the panel
	CEXIFDisplay(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, TextClickedHandler* pTextClickedHandler, void* pContext);
	~CEXIFDisplay();

	void SetInfo(const CImageInfo& info);
	void OpenMap();
	// The histogram is owned by the image
	void SetHistogram(const CHistogram* pHistogram) { m_pHistogram = pHistogram; }

	virtual CRect PanelRect();
	virtual bool OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY);
	virtual bool OnMouseMove(int nX, int nY);
	virtual void RequestRepositioning() {}
	virtual void OnPaint(CDC & dc, const CPoint& offset);

protected:
	virtual void RepositionAll() {} // done when painting
	virtual void OnDPIScaleChanged();
	virtual UITheme::EPanelShape GetShape() { return UITheme::Shape_DockedRight; }

private:
	// Text that can be clicked
	struct CTextItem {
		CRect Rect; // client coordinates of the window
		CString Text;
		EAction Action;
	};

	CImageInfo m_info;
	const CHistogram* m_pHistogram;
	HFONT m_hTitleFont;
	HFONT m_hSmallFont;
	HFONT m_hVersionFont;
	std::vector<CTextItem> m_items;
	int m_nHoveredItem; // -1 if none
	int m_nPressedItem;
	TextClickedHandler* m_pTextClickedHandler;
	void* m_pContext;

	int FindItem(CPoint pt);
	void PaintHistogram(CDC & dc, const CRect& rect);
	static void OnCorrectEnding(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnMap(void* pContext, int nParameter, CButtonCtrl & sender);
	static void OnSettings(void* pContext, int nParameter, CButtonCtrl & sender);
	static void PaintSettingsBtn(void* pContext, const CRect& rect, CDC& dc);
	static void PaintMapBtn(void* pContext, const CRect& rect, CDC& dc);
};
