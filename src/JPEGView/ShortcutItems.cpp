#include "StdAfx.h"
#include "ShortcutItems.h"
#include "resource.h"

// All texts are translated with CNLS::GetString() when they are displayed.

namespace ShortcutItems {

static const Item ITEMS[] = {
	{ _T("Browse"), IDM_NEXT, NULL, _T("Next image") },
	{ NULL, IDM_PREV, NULL, _T("Previous image") },
	{ NULL, IDM_FIRST, NULL, _T("First image") },
	{ NULL, IDM_LAST, NULL, _T("Last image") },
	{ NULL, 0, _T("1 ... 9"), _T("Start slideshow, seconds per image") },
	{ NULL, IDM_TOGGLE_ANIMATION, NULL, _T("Pause or play an animated image") },
	{ _T("View and window"), IDM_ZOOM_INC, NULL, _T("Zoom in") },
	{ NULL, IDM_ZOOM_DEC, NULL, _T("Zoom out") },
	{ NULL, IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS, NULL, _T("Switch between fit to window and 100%") },
	{ NULL, IDM_FIT_TO_SCREEN, NULL, _T("Fit to window") },
	{ NULL, IDM_FULL_SCREEN_MODE, NULL, _T("Full screen or window") },
	{ NULL, 0, _T("Z"), _T("Magnifier lens, while the key is pressed") },
	{ _T("File"), IDM_OPEN, NULL, _T("Open image") },
	{ NULL, IDM_OVERWRITE, NULL, _T("Save") },
	{ NULL, IDM_SAVE, NULL, _T("Save as...") },
	{ NULL, IDM_COPY, NULL, _T("Copy image") },
	{ NULL, IDM_PASTE, NULL, _T("Paste image") },
	{ NULL, IDM_PRINT, NULL, _T("Print image") },
	{ NULL, IDM_RELOAD, NULL, _T("Refresh image and folder") },
	{ NULL, IDM_RENAME, NULL, _T("Rename file") },
	{ NULL, IDM_OPEN_WITH, NULL, _T("Open with the last used app") },
	{ NULL, IDM_MOVE_TO_RECYCLE_BIN_CONFIRM, NULL, _T("Delete file") },
	{ NULL, IDM_DELETE_PERMANENTLY, NULL, _T("Delete file permanently") },
	{ _T("Edit"), IDM_UNDO, NULL, _T("Undo") },
	{ NULL, IDM_REDO, NULL, _T("Redo") },
	{ NULL, IDM_ADJUST_PANEL, NULL, _T("Adjust") },
	{ NULL, IDM_CROP_MODE, NULL, _T("Crop") },
	{ NULL, IDM_ANNOTATE, NULL, _T("Annotate") },
	{ NULL, 0, _T("Arrow keys"), _T("Move the selected annotation, with Shift in larger steps") },
	{ NULL, IDM_SHOW_FILEINFO, NULL, _T("Image information") },
	{ NULL, IDM_ROTATE_90, NULL, _T("Rotate right") },
	{ NULL, IDM_ROTATE_270, NULL, _T("Rotate left") },
	{ _T("Mouse"), 0, _T("Click"), _T("Show or hide toolbar") },
	{ NULL, 0, _T("Hold the button"), _T("Magnifier lens, while the whole image is visible") },
	{ NULL, 0, _T("Hold the button"), _T("Original image, while adjusting") },
	{ NULL, 0, _T("Double-click"), _T("Switch between fit to window and 100%") },
	{ NULL, 0, _T("Wheel"), _T("Zoom") },
	{ NULL, 0, _T("Wheel on a slider"), _T("Change the value in steps of 3, with Shift in steps of 10") },
	{ NULL, 0, _T("Drag"), _T("Move the enlarged image") },
	{ NULL, 0, _T("Ctrl+Drag"), _T("Select an area to copy it or to zoom into it") },
	{ _T("Program"), IDM_SETTINGS, NULL, _T("Open settings") },
	{ NULL, 0, _T("F1"), _T("Show this list") },
	{ NULL, IDM_DEFAULT_ESC, NULL, _T("Close panel, stop slideshow or exit") },
};

const int NUM_ITEMS = sizeof(ITEMS) / sizeof(ITEMS[0]);

const Item& GetItem(int nIndex) {
	return ITEMS[nIndex];
}

}
