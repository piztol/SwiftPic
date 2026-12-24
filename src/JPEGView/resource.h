//{{NO_DEPENDENCIES}}
// Microsoft Visual C++ generated include file.
// Used by JPEGView.RC
//

// The version of the program, only set here
#define SWIFTPIC_VERSION_NUMBER 1,0,9,0
#define SWIFTPIC_VERSION "1.0.9"
// title for main window and msgbox so it can be change via actions
#define JPEGVIEW_TITLE "SwiftPic"


#define IDD_ABOUTBOX				100
#define IDR_MAINFRAME				128
//#define IDR_JPEGVIEWTYPE	129
#define IDD_MAINDLG  				129
#define IDD_SLIDESHOWDLG            130
// Must be higher than IDR_MAINFRAME, Windows shows the icon with the lowest number for the program
#define IDI_IMAGEFILE               131


#define IDD_SETFILEEXTENSIONS 1500
#define IDC_FILEEXTENSIONS 1001
#define IDC_HINT_FILE_EXT 1002
#define IDC_FE_CANCEL 1003
#define IDC_FE_OK 1004

#define IDD_SETTINGS                    7050
#define IDC_SETTINGS_SEARCH             7051
#define IDC_SETTINGS_PAGES              7052

#ifndef IDC_STATIC
#define IDC_STATIC -1
#endif
#define IDD_MESSAGE 7100
#define IDD_COLORPICKER 7110
#define IDC_CP_HEX 7111
#define IDC_CP_RED 7112
#define IDC_CP_GREEN 7113
#define IDC_CP_BLUE 7114
#define IDC_CP_AREA 7115
#define IDC_CP_HUE 7116
#define IDC_CP_PREVIEW 7117
#define IDC_CP_SWATCHES 7118

#define IDD_ABOUT 2000
#define IDC_CLOSE 1001
#define IDC_JPEGVIEW 1002
#define IDC_COPYRIGHT 1003
#define IDC_ICONJPEGVIEW 1004
#define IDC_LICENSE 1005
#define IDC_SIMDMODE 1006
#define IDC_NUMCORES 1007

#define IDD_SET_CROP_SIZE 3000
#define IDC_EDT_X 1001
#define IDC_EDT_Y 1002
#define IDC_RB_SCREEN 1003
#define IDC_RB_IMAGE 1004
#define IDC_BTN_CLOSE 1005
#define IDC_LBL_X 1006
#define IDC_LBL_Y 1007
#define IDC_LBL_PIXEL 1008
#define IDC_LBL_PIXEL2 1009

#define IDD_RENAME 3020
#define IDC_LBL_RENAME 3021
#define IDC_EDT_RENAME 3022


#define IDD_RESIZE                      5000
#define IDD_DEFAULT_VIEWER 7001
#define IDC_RS_LABEL_NEW_PERCENTS       2001
#define IDC_RS_LABEL_NEW_HEIGHT         2003
#define IDC_RS_LABEL_NEW__WIDTH         2004
#define IDC_RS_ED_PERCENTS              2005
#define IDC_RS_ED_HEIGHT                2006
#define IDC_RS_ED_WIDTH                 2007
#define IDC_RS_LABEL_PERCENTS           2008
#define IDC_RS_PIXELS                   2009
#define IDC_RS_PIXELS2                  2010


// this is not used anywhere in code, but defined in KeyMap as an "invalid command", so make sure the defined number doesn't match anything!
#define IDM_DONOTHING		1			// do nothing (can be used to disable a standard command for a mouse button)

#define IDM_DEFAULT_ESC		255
#define IDM_STOP_MOVIE		1000
#define IDM_MINIMIZE		1010		// minimize window
#define IDM_OPEN			1100		// open file
#define IDM_EXPLORE			1101		// open and select file in Explorer
#define IDM_SAVE			1500		// save to file in original size, don't allow overwrite without prompt
#define IDM_SAVE_ALLOW_NO_PROMPT	1502		// save to file in original size, allow overwrite without prompt when option 'OverwriteOriginalFileWithoutSaveDialog=true' is enabled in INI
#define IDM_UNDO			1590		// undo the last change of the image
#define IDM_REDO			1591
#define IDM_THUMBNAILS		1592		// show or hide the images of the folder at the left side
#define IDM_RELOAD			1600		// reload image
#define IDM_PRINT			1700		// print image
#define IDM_COPY			2000		// copy image to clipboard in screen size
#define IDM_COPY_FULL		2500		// copy image to clipboard in original size
#define IDM_PASTE			2550		// paste image from clipboard
#define IDM_RENAME			2610		// rename current file, on the bottom panel if it can be shown, else with a dialog
#define IDM_MOVE_TO_RECYCLE_BIN 2620		// delete the current file on disk - no confirmation (by moving it to the recycle bin)
#define IDM_MOVE_TO_RECYCLE_BIN_CONFIRM 2621		// delete the current file on disk - with user confirmation (by moving it to the recycle bin)
#define IDM_MOVE_TO_RECYCLE_BIN_CONFIRM_PERMANENT_DELETE 2622		// delete the current file on disk - confirmation when no recycle bin for this drive
#define IDM_DELETE_PERMANENTLY 2623		// delete the current file on disk without using the recycle bin - with user confirmation
#define IDM_SHOW_FILEINFO   2800		// toggle show file and EXIF info box in top, left corner
#define IDM_SHOW_FILENAME	3000		// toggle show file name on top of screen
#define IDM_SHOW_NAVPANEL   3100		// toggle show navigation panel
#define IDM_NEXT			4000		// go to next image
#define IDM_PREV			5000		// go to previous image
#define IDM_FIRST			5100		// go to first image
#define IDM_LAST			5200		// go to last image
#define IDM_LOOP_FOLDER		6000		// set navigation mode loop through folder
#define IDM_LOOP_RECURSIVELY 6010		// set navigation mode loop through folder and subfolders
#define IDM_LOOP_SIBLINGS	6020		// set navigation mode loop through folders on same level
#define IDM_SORT_MOD_DATE	7000		// sorting order by modification date
#define IDM_SORT_NAME		7020		// sorting order by name
#define IDM_SORT_RANDOM		7030		// sorting order random
#define IDM_SORT_SIZE		7040		// sorting order file size in bytes
#define IDM_SORT_ASCENDING	7100		// sort ascending (increasing in value, e.g. A->Z, 0->9)
#define IDM_SORT_DESCENDING 7110		// sort descending (decreasing in value, e.g. Z->A, 9->0)
#define IDM_SLIDESHOW_RESUME 7399		// resume slide show (after stop)
#define IDM_SLIDESHOW_START 7400
#define IDM_SLIDESHOW_1		7401
#define IDM_SLIDESHOW_2		7402
#define IDM_SLIDESHOW_3		7403
#define IDM_SLIDESHOW_4		7404
#define IDM_SLIDESHOW_5		7405
#define IDM_SLIDESHOW_7		7407
#define IDM_SLIDESHOW_10	7410
#define IDM_SLIDESHOW_20	7420
#define IDM_EFFECT_NONE     7450
#define IDM_EFFECT_BLEND    7451
#define IDM_EFFECT_SLIDE    7452
#define IDM_ROTATE_90		8000		// rotate image 90 deg
#define IDM_ROTATE_270		9000		// rotate image 270 deg
#define IDM_CHANGESIZE      9120		// show dialog to change size of image
#define IDM_PERSPECTIVE     9150		// show perpective correction dialog
#define IDM_ANNOTATE        9170		// annotate image (lines, arrows, shapes, text, mosaic)
#define IDM_MIRROR_H        9200		// mirror image horizontally
#define IDM_MIRROR_V        9300		// mirror image vertically
#define IDM_AUTO_CORRECTION	10000		// toggle auto color and contrast correction
#define IDM_AUTO_CORRECTION_SECTION	10100		// auto contrast correction on visible section only
#define IDM_LDC				10500		// toggle local density correction (lighten shadows, darken highlights)
#define IDM_LANDSCAPE_MODE	10700		// toogle landscape picture enhancement mode
#define IDM_FIT_TO_SCREEN	12000		// fit image to screen
#define IDM_FIT_TO_SCREEN_NO_ENLARGE 12002
#define IDM_FIT_WINDOW_TO_IMAGE 12005		// toggle fit window automatically to image, avoiding black borders
#define IDM_SPAN_SCREENS	12010		// span over all screens
#define IDM_TOGGLE_MONITOR	14900		// move to other monitor
#define IDM_FULL_SCREEN_MODE 12011		// toggle full screen mode
#define IDM_HIDE_TITLE_BAR  12012		// toggle hiding window title bar.  Note: in this mode, the window can't be manually resized
#define IDM_ALWAYS_ON_TOP   12013		// toggle window mode to always on top
#define IDM_ZOOM_400        12020		// zoom to 400 %
#define IDM_ZOOM_200		12030		// zoom to 200 %
#define IDM_ZOOM_100		12040		// zoom to 100 %
#define IDM_ZOOM_50			12050		// zoom to 50 %
#define IDM_ZOOM_25			12060		// zoom to 25 %
#define IDM_ZOOM_INC		12100		// zoom in
#define IDM_ZOOM_DEC		12200		// zoom out
#define IDM_ZOOM_MODE		12300
#define IDM_AUTO_ZOOM_FIT_NO_ZOOM	12500		// set auto zoom mode fit to screen, never zoom
#define IDM_AUTO_ZOOM_FIT	12510		// set auto zoom mode fit to screen
#define IDM_SET_AS_DEFAULT_VIEWER 12615
#define IDM_ABOUT			12900		// show about box
#define IDM_EXIT			13000		// exit JPEGView application
#define IDM_HELP			14000
#define IDM_TOGGLE			14100		// toggle between marked image and current image
#define IDM_MARK_FOR_TOGGLE			14101		// mark current image for toggling
#define IDM_COLOR_CORRECTION_INC	14200		// increase color correction amount
#define IDM_COLOR_CORRECTION_DEC	14201		// decrease color correction amount
#define IDM_CONTRAST_CORRECTION_INC	14300		// increase contrast correction amount
#define IDM_CONTRAST_CORRECTION_DEC	14301		// decrease contrast correction amount
#define IDM_CONTRAST_INC	14400		// increase contrast
#define IDM_CONTRAST_DEC	14401		// decrease contrast
#define IDM_GAMMA_INC		14500		// increase gamma (brightness)
#define IDM_GAMMA_DEC		14501		// decrease gamma (brightness)
#define IDM_LDC_SHADOWS_INC		14600		// increase lighting shadows
#define IDM_LDC_SHADOWS_DEC		14601		// decrease lighting shadows
#define IDM_LDC_HIGHLIGHTS_INC		14700		// increase darken highlights
#define IDM_LDC_HIGHLIGHTS_DEC		14701		// decrease darken highlights
#define IDM_SHARPEN_INC		15300		// increase sharpness
#define IDM_SHARPEN_DEC		15301		// decrease sharpness
#define IDM_TOGGLE_RESAMPLING_QUALITY	14800		// toggle resampling quality (between point sampling and filtering)
#define IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS	15000		// toggle between fit to screen and 100 % zoom
#define IDM_EXCHANGE_PROC_PARAMS	15100		// toggle between two sets of image processing parameters
#define IDM_PAN_UP	15200		// pan up
#define IDM_PAN_DOWN	15201		// pan down
#define IDM_PAN_RIGHT	15202		// pan right
#define IDM_PAN_LEFT	15203		// pan left
#define IDM_CONTEXT_MENU	16000		// display context menu

#define IDM_MORE_MENU	16010		// display menu with less often used commands
#define IDM_CROP_MENU	16011		// display menu to crop, rotate and mirror the image
#define IDM_ZOOM_MENU	16012		// display menu with zoom factors and zoom modes
#define IDM_ADJUST_PANEL	16013		// show or hide the panel to adjust brightness, contrast and color
#define IDM_SETTINGS	16015		// open window to change the settings
#define IDM_OVERWRITE	16017		// overwrite the original file with the edited image, does nothing if the image has not been changed
#define IDM_CROP_MODE	16016		// open or close the mode to crop, straighten and rotate the image
#define IDM_COPY_SEL		20100
#define IDM_BROWSE_MENU		16021		// menu of the image counter in the toolbar
#define IDM_ZOOM_SEL		20200

// all crop menu IDs must be between IDM_CROPMODE_FREE and IDM_CROPMODE_USER,
// because the actual numbers are used for arithmetic comparison in CCropCtl::ShowCropContextMenu()
#define IDM_CROPMODE_FREE          20300
#define IDM_CROPMODE_FIXED_SIZE    20400
#define IDM_CROPMODE_5_4           20450
#define IDM_CROPMODE_4_3           20500
#define IDM_CROPMODE_7_5           20550
#define IDM_CROPMODE_3_2           20600
#define IDM_CROPMODE_16_9          20700
#define IDM_CROPMODE_16_10         20800
#define IDM_CROPMODE_1_1           20801
#define IDM_CROPMODE_IMAGE         20899
#define IDM_CROPMODE_USER          20900



// in the main menu
// these position must be changed if menu items are inserted

// in the crop menu

// Next default values for new objects
// 
#ifdef APSTUDIO_INVOKED
#ifndef APSTUDIO_READONLY_SYMBOLS
#define _APS_NEXT_RESOURCE_VALUE	2000
#define _APS_NEXT_CONTROL_VALUE		2000
#define _APS_NEXT_SYMED_VALUE		101
#define _APS_NEXT_COMMAND_VALUE		32772
#endif
#endif
