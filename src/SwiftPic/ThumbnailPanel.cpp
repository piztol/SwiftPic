#include "StdAfx.h"
#include "ThumbnailPanel.h"
#include "FileList.h"
#include "MessageDef.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include <iterator>

// All sizes are for a screen scaling of 100 %
static const int THUMB_WIDTH = 92;
static const int THUMB_HEIGHT = 64;
static const int ROW_HEIGHT = 78;
static const int COLUMN_WIDTH = 104;
static const int PADDING = 6; // above the first and below the last row
static const int SCROLL_BAR_WIDTH = 4;
static const int SCROLL_BAR_HIT_WIDTH = 12;
static const int MIN_SCROLL_THUMB_HEIGHT = 32;

CThumbnailPanel::CThumbnailPanel(HWND hWnd, INotifiyMouseCapture* pNotifyMouseCapture, FileSelectedHandler* pHandler, void* pContext)
	: CPanel(hWnd, pNotifyMouseCapture) {
	m_pLoader = NULL;
	m_pHandler = pHandler;
	m_pContext = pContext;
	m_pFileList = NULL;
	m_nCount = 0;
	m_nWantedColumns = m_nPlacedColumns = 1;
	m_nScrollPos = 0;
	m_nHover = -1;
	m_bDraggingScrollBar = false;
	m_nDragOffset = 0;
}

CThumbnailPanel::~CThumbnailPanel() {
	delete m_pLoader;
	m_pLoader = NULL;
}

int CThumbnailPanel::Scale(int nSize) {
	return HelpersGUI::ScaleToScreen(nSize);
}

int CThumbnailPanel::RowHeight() {
	return Scale(ROW_HEIGHT);
}

int CThumbnailPanel::Width(int nColumns) {
	return Scale(WIDTH) + (nColumns - 1) * Scale(COLUMN_WIDTH);
}

int CThumbnailPanel::MaxColumns() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	int nSpace = clientRect.Width() - Scale(MIN_IMAGE_WIDTH_COLUMNS) - Width(1);
	return max(1, min(MAX_COLUMNS, 1 + nSpace / Scale(COLUMN_WIDTH)));
}

int CThumbnailPanel::Columns() {
	return min(MaxColumns(), m_nWantedColumns);
}

void CThumbnailPanel::SetWantedColumns(int nColumns) {
	m_nWantedColumns = max(1, min(MAX_COLUMNS, nColumns));
}

int CThumbnailPanel::ColumnsForWidth(int nWidth) {
	int nColumn = Scale(COLUMN_WIDTH);
	return max(1, min(MaxColumns(), 1 + (max(0, nWidth - Width(1)) + nColumn / 2) / nColumn));
}

CRect CThumbnailPanel::CellRect(int nIndex) {
	int nColumns = Columns(), nColumn = Scale(COLUMN_WIDTH), nRow = RowHeight();
	int nLeft = (Width(1) - Scale(4) - nColumn) / 2; // the scroll bar is at the right side
	return CRect(CPoint(nLeft + (nIndex % nColumns) * nColumn, (nIndex / nColumns) * nRow + Scale(PADDING) - m_nScrollPos), CSize(nColumn, nRow));
}

CRect CThumbnailPanel::PanelRect() {
	CRect clientRect;
	::GetClientRect(m_hWnd, &clientRect);
	return CRect(0, 0, min((int)clientRect.right, Width()), clientRect.bottom);
}

int CThumbnailPanel::MaxScrollPos() {
	return max(0, NumRows() * RowHeight() + 2 * Scale(PADDING) - PanelRect().Height());
}

void CThumbnailPanel::SetScrollPos(int nPos) {
	nPos = max(0, min(MaxScrollPos(), nPos));
	if (nPos != m_nScrollPos) {
		m_nScrollPos = nPos;
		::InvalidateRect(m_hWnd, &PanelRect(), FALSE);
	}
}

void CThumbnailPanel::SetFileList(CFileList* pFileList) {
	m_pFileList = pFileList;
	m_nCount = (pFileList == NULL) ? 0 : pFileList->Size();
	int nColumns = Columns();
	if (nColumns != m_nPlacedColumns) {
		// the current file stays where it is if it is visible, else the first visible file
		int nIndex = (pFileList == NULL) ? -1 : pFileList->CurrentIndex(), nRow = RowHeight();
		int nTop = nIndex / m_nPlacedColumns * nRow - m_nScrollPos;
		if (nIndex < 0 || nTop <= -nRow || nTop >= PanelRect().Height()) {
			nIndex = m_nScrollPos / nRow * m_nPlacedColumns;
			nTop = 0;
		}
		m_nScrollPos = nIndex / nColumns * nRow - nTop;
		m_nPlacedColumns = nColumns;
		m_nHover = -1;
	}
	CString sCurrent((pFileList == NULL || pFileList->Current() == NULL) ? _T("") : pFileList->Current());
	if (sCurrent != m_sCurrent) {
		// scroll to the current file, also show a part of its neighbors
		int nIndex = (pFileList == NULL) ? -1 : pFileList->CurrentIndex();
		if (nIndex >= 0) {
			int nHeight = PanelRect().Height(), nRow = RowHeight();
			int nTop = nIndex / nColumns * nRow + Scale(PADDING);
			int nMargin = max(0, min(nRow, (nHeight - nRow) / 2));
			if (nTop + nRow <= m_nScrollPos - nRow || nTop >= m_nScrollPos + nHeight + nRow) {
				m_nScrollPos = nTop + (nRow - nHeight) / 2; // far away
			} else {
				m_nScrollPos = max(min(m_nScrollPos, nTop - nMargin), nTop + nRow + nMargin - nHeight);
			}
		}
		m_sCurrent = sCurrent;
	}
	m_nScrollPos = max(0, min(MaxScrollPos(), m_nScrollPos));
	RequestThumbnails();
}

CThumbnailLoader::File CThumbnailPanel::GetKey(const CFileDesc& file) {
	const FILETIME& time = file.GetLastModTime();
	return CThumbnailLoader::File{ (LPCTSTR)file.GetName(), ((ULONGLONG)time.dwHighDateTime << 32) + time.dwLowDateTime };
}

void CThumbnailPanel::RequestThumbnails() {
	if (m_nCount == 0) {
		return;
	}
	if (m_pLoader == NULL) {
		m_pLoader = new CThumbnailLoader(m_hWnd, WM_THUMBNAIL_LOADED);
	}
	// first the visible files, then the files below and above
	int nVisible = (PanelRect().Height() / RowHeight() + 2) * Columns();
	int nFirst = max(0, min(m_nCount - 1, m_nScrollPos / RowHeight() * Columns()));
	int nLast = min(m_nCount, nFirst + 2 * nVisible);
	int nStart = max(0, nFirst - nVisible);
	std::vector<CThumbnailLoader::File> files, filesAbove;
	std::list<CFileDesc>& list = m_pFileList->GetFileList();
	auto iter = std::next(list.begin(), nStart);
	for (int i = nStart; i < nLast; i++, ++iter) {
		((i < nFirst) ? filesAbove : files).push_back(GetKey(*iter));
	}
	files.insert(files.end(), filesAbove.rbegin(), filesAbove.rend());
	SIZE size = { Scale(THUMB_WIDTH), Scale(THUMB_HEIGHT) };
	m_pLoader->Request(files, size);
}

int CThumbnailPanel::HitTest(int nX, int nY) {
	CRect rect = PanelRect();
	if (!rect.PtInRect(CPoint(nX, nY))) {
		return -1;
	}
	int nPos = nY + m_nScrollPos - Scale(PADDING);
	int nColumn = (nX - CellRect(0).left) / Scale(COLUMN_WIDTH);
	int nIndex = nPos / RowHeight() * Columns() + max(0, min(Columns() - 1, nColumn));
	return (nPos >= 0 && nIndex < m_nCount) ? nIndex : -1;
}

CRect CThumbnailPanel::ScrollThumbRect() {
	int nMax = MaxScrollPos();
	CRect rect = PanelRect();
	if (nMax <= 0) {
		return CRect(0, 0, 0, 0);
	}
	int nMargin = Scale(3);
	int nTrack = rect.Height() - 2 * nMargin;
	int nHeight = min(nTrack, max(Scale(MIN_SCROLL_THUMB_HEIGHT), ::MulDiv(nTrack, rect.Height(), nMax + rect.Height())));
	int nTop = nMargin + ::MulDiv(nTrack - nHeight, m_nScrollPos, nMax);
	int nRight = rect.right - Scale(3);
	return CRect(nRight - Scale(SCROLL_BAR_WIDTH), nTop, nRight, nTop + nHeight);
}

bool CThumbnailPanel::OnMouseLButton(EMouseEvent eMouseEvent, int nX, int nY) {
	if (eMouseEvent == MouseEvent_BtnUp) {
		bool bWasDragging = m_bDraggingScrollBar;
		m_bDraggingScrollBar = false;
		if (bWasDragging) ::InvalidateRect(m_hWnd, &PanelRect(), FALSE);
		return bWasDragging || PanelRect().PtInRect(CPoint(nX, nY));
	}
	if (!PanelRect().PtInRect(CPoint(nX, nY))) {
		return false;
	}
	CRect scrollThumb = ScrollThumbRect();
	if (!scrollThumb.IsRectEmpty() && nX >= PanelRect().right - Scale(SCROLL_BAR_HIT_WIDTH)) {
		if (nY >= scrollThumb.top && nY < scrollThumb.bottom) {
			m_bDraggingScrollBar = true;
			m_nDragOffset = nY - scrollThumb.top;
		} else {
			SetScrollPos(m_nScrollPos + ((nY < scrollThumb.top) ? -1 : 1) * PanelRect().Height());
		}
		return true;
	}
	int nIndex = HitTest(nX, nY);
	if (eMouseEvent == MouseEvent_BtnDown && nIndex >= 0 && m_pFileList != NULL && nIndex < m_pFileList->Size()) {
		CString sFileName = std::next(m_pFileList->GetFileList().begin(), nIndex)->GetName();
		m_pHandler(m_pContext, sFileName);
	}
	return true;
}

bool CThumbnailPanel::OnMouseMove(int nX, int nY) {
	if (m_bDraggingScrollBar) {
		CRect scrollThumb = ScrollThumbRect();
		int nMargin = Scale(3), nSpace = PanelRect().Height() - 2 * nMargin - scrollThumb.Height();
		if (nSpace > 0) {
			SetScrollPos(::MulDiv(max(0, min(nSpace, nY - m_nDragOffset - nMargin)), MaxScrollPos(), nSpace));
		}
		return true;
	}
	int nHover = HitTest(nX, nY);
	if (nHover != m_nHover) {
		m_nHover = nHover;
		::InvalidateRect(m_hWnd, &PanelRect(), FALSE);
	}
	return PanelRect().PtInRect(CPoint(nX, nY)) != FALSE;
}

void CThumbnailPanel::OnMouseWheel(int nDelta) {
	SetScrollPos(m_nScrollPos - ::MulDiv(2 * RowHeight(), nDelta, WHEEL_DELTA));
}

void CThumbnailPanel::OnPaint(CDC & dc, const CPoint& offset) {
	PaintBackground(dc, offset);
	if (m_pFileList == NULL || m_nCount == 0) {
		return;
	}
	CRect rect = PanelRect();
	int nCurrent = m_pFileList->CurrentIndex();
	int nRow = RowHeight();
	int nFirst = max(0, min(m_nCount - 1, (m_nScrollPos - Scale(PADDING)) / nRow * Columns()));
	auto iter = std::next(m_pFileList->GetFileList().begin(), nFirst);
	for (int i = nFirst; i < m_nCount; i++, ++iter) {
		CRect cellRect = CellRect(i);
		if (cellRect.top >= rect.bottom) {
			break;
		}
		cellRect.OffsetRect(offset);
		PaintFile(dc, cellRect, *iter, i == nCurrent, i == m_nHover);
	}
	CRect scrollThumb = ScrollThumbRect();
	if (!scrollThumb.IsRectEmpty()) {
		scrollThumb.OffsetRect(offset);
		COLORREF color = m_bDraggingScrollBar ? UITheme::Colors().TextDim : UITheme::Colors().Control;
		UITheme::FillRoundRect(dc, scrollThumb, scrollThumb.Width() / 2.0f, color, color);
	}
}

void CThumbnailPanel::PaintFile(CDC& dc, const CRect& cellRect, const CFileDesc& file, bool bCurrent, bool bHover) {
	const UITheme::Palette& colors = UITheme::Colors();
	const CThumbnailLoader::Thumbnail* pThumbnail = m_pLoader->Get(GetKey(file));
	bool bHasPicture = pThumbnail != NULL && pThumbnail->hBitmap != NULL;
	CSize size(Scale(THUMB_WIDTH), Scale(THUMB_HEIGHT));
	if (bHasPicture) {
		size = CSize(min(size.cx, pThumbnail->size.cx), min(size.cy, pThumbnail->size.cy));
	}
	CRect picture(CPoint((cellRect.left + cellRect.right) / 2 - size.cx / 2, cellRect.top + (cellRect.Height() - size.cy) / 2), size);

	if (bCurrent || bHover) {
		CRect frame(picture);
		frame.InflateRect(Scale(4), Scale(4));
		COLORREF color = bCurrent ? colors.Accent : colors.Selected;
		UITheme::FillRoundRect(dc, frame, (float)Scale(6), color, color);
		frame.DeflateRect(Scale(2), Scale(2));
		UITheme::FillRoundRect(dc, frame, (float)Scale(4), colors.Panel, colors.Panel);
	}
	if (!bHasPicture) {
		UITheme::FillRoundRect(dc, picture, (float)Scale(4), colors.Hover, colors.Hover);
		if (pThumbnail != NULL) {
			// Windows cannot show this type of image
			CString sText(file.GetTitle());
			sText = sText.Mid(sText.ReverseFind(_T('.')) + 1);
			sText.MakeUpper();
			HelpersGUI::SelectDefaultGUIFont(dc);
			dc.SetBkMode(TRANSPARENT);
			dc.SetTextColor(colors.TextDim);
			dc.DrawText(sText, sText.GetLength(), &picture, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		}
		return;
	}
	CDC memDC;
	memDC.CreateCompatibleDC(dc);
	HBITMAP hOldBitmap = memDC.SelectBitmap(pThumbnail->hBitmap);
	if (pThumbnail->bHasAlpha) {
		// same background as behind the large image
		const int nCellSize = Scale(5);
		for (int y = 0; y < size.cy; y += nCellSize) {
			for (int x = 0; x < size.cx; x += nCellSize) {
				CRect cell(CPoint(picture.left + x, picture.top + y), CSize(min(nCellSize, size.cx - x), min(nCellSize, size.cy - y)));
				uint32 nColor = Helpers::CheckerboardColor(((x / nCellSize + y / nCellSize) & 1) != 0);
				dc.FillSolidRect(&cell, RGB((nColor >> 16) & 0xFF, (nColor >> 8) & 0xFF, nColor & 0xFF));
			}
		}
		BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
		dc.AlphaBlend(picture.left, picture.top, size.cx, size.cy, memDC, 0, 0, size.cx, size.cy, blend);
	} else {
		dc.BitBlt(picture.left, picture.top, size.cx, size.cy, memDC, 0, 0, SRCCOPY);
	}
	memDC.SelectBitmap(hOldBitmap);
}
