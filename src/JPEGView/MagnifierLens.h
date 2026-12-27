#pragma once

#include "ProcessParams.h"

class CJPEGImage;

// Round lens that follows the mouse and shows the image below it in original size.
// It is shown as long as the left mouse button or the key for the lens is pressed.
class CMagnifierLens {
public:
	enum ETrigger {
		Trigger_Mouse = 1,
		Trigger_Key = 2
	};

	CMagnifierLens() : m_nTriggers(0), m_center(0, 0), m_paintedRect(0, 0, 0, 0) {}

	void SetTrigger(ETrigger eTrigger, bool bPressed) { m_nTriggers = bPressed ? (m_nTriggers | eTrigger) : (m_nTriggers & ~eTrigger); }
	bool IsTriggered() const { return m_nTriggers != 0; }
	bool IsTriggeredBy(ETrigger eTrigger) const { return (m_nTriggers & eTrigger) != 0; }

	void SetCenter(CPoint center) { m_center = center; }
	CPoint Center() const { return m_center; }

	// Area covered by the lens and its label, empty if no lens has been painted
	CRect PaintedRect() const { return m_paintedRect; }
	void ClearPaintedRect() { m_paintedRect = CRect(0, 0, 0, 0); }
	// Area that will be covered with the current center
	CRect BoundingRect(const CRect& clipRect) const;

	// Paints the lens. imageRect is the position of the whole (virtual) image, it can be larger than clipRect.
	void Paint(CDC& dc, CJPEGImage& image, const CRect& clipRect, const CRect& imageRect,
		const CImageProcessingParams& params, EProcessingFlags eFlags, COLORREF backColor);

private:
	int m_nTriggers;
	CPoint m_center;
	CRect m_paintedRect;

	static int Radius(const CRect& clipRect);
	static int LabelHeight();
};
