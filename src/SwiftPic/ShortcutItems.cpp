#include "StdAfx.h"
#include "ShortcutItems.h"
#include "resource.h"

// All texts are translated with CNLS::GetString() when they are displayed.

namespace ShortcutItems {

static const Item ITEMS[] = {
	{ _T("Keyboard"), IDM_PREV, IDM_NEXT, NULL, _T("Previous or next image") },
	{ NULL, IDM_FIRST, IDM_LAST, NULL, _T("First or last image") },
	{ NULL, IDM_ZOOM_DEC, IDM_ZOOM_INC, NULL, _T("Zoom out or in") },
	{ NULL, IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS, 0, NULL, _T("Switch between fit to window and 100%") },
	{ NULL, IDM_FULL_SCREEN_MODE, 0, NULL, _T("Full screen or window") },
	{ NULL, IDM_TOGGLE_INFO, 0, NULL, _T("Image information, in full screen as a line over the image") },
	{ NULL, 0, 0, _T("Z"), _T("Magnifier lens, while the key is pressed") },
	{ NULL, IDM_OPEN, 0, NULL, _T("Open image") },
	{ NULL, IDM_OVERWRITE, 0, NULL, _T("Save") },
	{ NULL, IDM_SAVE, 0, NULL, _T("Save as...") },
	{ NULL, IDM_COPY, 0, NULL, _T("Copy image") },
	{ NULL, IDM_PASTE, 0, NULL, _T("Paste image") },
	{ NULL, IDM_PRINT, 0, NULL, _T("Print image") },
	{ NULL, IDM_RELOAD, 0, NULL, _T("Refresh image and folder") },
	{ NULL, IDM_OPEN_WITH, 0, NULL, _T("Open with the last used app") },
	{ NULL, IDM_EXPLORE, 0, NULL, _T("Show in folder") },
	{ NULL, IDM_RENAME, 0, NULL, _T("Rename file") },
	{ NULL, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM, 0, NULL, _T("Delete file") },
	{ NULL, IDM_CROP_MODE, 0, NULL, _T("Crop") },
	{ NULL, IDM_ANNOTATE, 0, NULL, _T("Annotate") },
	{ NULL, IDM_CHANGESIZE, 0, NULL, _T("Resize Image") },
	{ NULL, IDM_UNDO, IDM_REDO, NULL, _T("Undo or redo") },
	{ NULL, 0, 0, _T("Arrow keys"), _T("Move the selected annotation, with Shift in larger steps") },
	{ NULL, IDM_COPY, IDM_PASTE, NULL, _T("Copy and paste the selected annotation") },
	{ NULL, IDM_SETTINGS, 0, NULL, _T("Open settings") },
	{ NULL, 0, 0, _T("F1"), _T("Help") },
	{ NULL, IDM_DEFAULT_ESC, 0, NULL, _T("Close panel, stop slideshow or exit") },
	{ _T("Mouse"), 0, 0, _T("Wheel"), _T("Zoom") },
	{ NULL, 0, 0, _T("Double-click"), _T("Image information, in full screen as a line over the image") },
	{ NULL, 0, 0, _T("Hold the button"), _T("Magnifier lens, while the whole image is visible") },
	{ NULL, 0, 0, _T("Hold the button"), _T("Original image, while adjusting") },
	{ NULL, 0, 0, _T("Hold the pause button"), _T("Slow motion, release to stop at this frame") },
	{ NULL, 0, 0, _T("Drag"), _T("Move the enlarged image") },
	{ NULL, 0, 0, _T("Ctrl+Drag"), _T("Select an area to copy it or to zoom into it") },
	{ NULL, 0, 0, _T("Wheel on a slider"), _T("Change the value in steps of 3, with Shift in steps of 10") },
	{ NULL, 0, 0, _T("Wheel"), _T("Thicker or thinner, while an annotation is selected") },
	{ NULL, 0, 0, _T("Ctrl+Draw"), _T("Draw on top of an annotation instead of moving it") },
	{ NULL, 0, 0, _T("Drag the edge of the thumbnails"), _T("More columns, double-click for one column") },
	{ NULL, 0, 0, _T("Click"), _T("Show or hide the toolbar in full screen") },
};

const int NUM_ITEMS = sizeof(ITEMS) / sizeof(ITEMS[0]);

const Item& GetItem(int nIndex) {
	return ITEMS[nIndex];
}

}
