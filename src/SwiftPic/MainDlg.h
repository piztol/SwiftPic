// Main dialog of SwiftPic
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <vector>
#include "MessageDef.h"
#include "ProcessParams.h"
#include "Helpers.h"
#include "CropCtl.h"
#include "AnnotationModel.h"
#include "MagnifierLens.h"
#include "EditHistory.h"

class CFileList;
class CJPEGProvider;
class CJPEGImage;
class CButtonCtrl;
class CTextCtrl;
class CPanel;
class CPanelMgr;
class CEXIFDisplayCtl;
class CBottomAnchorPanel;
class CAdjustPanelCtl;
class CNavigationPanelCtl;
class CSlideshowPanelCtl;
class CSideArrowCtl;
class COpenWith;
class CThumbnailPanelCtl;
class CTiltCorrectionPanelCtl;
class CAnnotationPanelCtl;
class CCropPanelCtl;
class CModeBarCtl;
class CWndButtonPanelCtl;
class CInfoButtonPanelCtl;
class CZoomNavigatorCtl;
class CCropCtl;
class CKeyMap;
class CDirectoryWatcher;
class CMenuPainter;
class CPrintImage;

enum EMouseEvent;

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0 // sent since Windows 8.1
#endif

// The main dialog is a full screen modal dialog with no border and no window title.
// This dialog is the main window of the SwiftPic application.
class CMainDlg : public CDialogImpl<CMainDlg>
{
public:
	enum { IDD = IDD_MAINDLG };

	// Used in GotoImage() call
	enum EImagePosition {
		POS_First,
		POS_Last,
		POS_Next,
		POS_NextSlideShow,
		POS_NextAnimation,
		POS_Previous,
		POS_Current,
		POS_Clipboard,
		POS_AwayFromCurrent,
		POS_File // see GotoFile()
	};

	CMainDlg(bool bForceFullScreen);
	~CMainDlg();

	BEGIN_MSG_MAP(CMainDlg)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_NCCALCSIZE, OnNCCalcSize)
		MESSAGE_HANDLER(WM_GETMINMAXINFO, OnGetMinMaxInfo)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_NCHITTEST, OnNCHitTest)
		MESSAGE_HANDLER(WM_NCLBUTTONDOWN, OnNCLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDblClk)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnRButtonDown)
		MESSAGE_HANDLER(WM_RBUTTONUP, OnRButtonUp)
		MESSAGE_HANDLER(WM_MBUTTONDOWN, OnMButtonDown)
		MESSAGE_HANDLER(WM_MBUTTONUP, OnMButtonUp)
		MESSAGE_HANDLER(WM_XBUTTONDOWN, OnXButtonDown)
		MESSAGE_HANDLER(WM_XBUTTONDBLCLK, OnXButtonDown)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnCtlColorEdit)
		MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
		MESSAGE_HANDLER(WM_KEYUP, OnKeyUp)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_ENTERMENULOOP, OnEnterMenuLoop)
		MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
		MESSAGE_HANDLER(WM_SYSKEYDOWN, OnSysKeyDown)
		MESSAGE_HANDLER(WM_GETDLGCODE, OnGetDlgCode)
		MESSAGE_HANDLER(WM_TIMER, OnTimer)
		MESSAGE_HANDLER(WM_CONTEXTMENU, OnContextMenu)
		MESSAGE_HANDLER(WM_MEASUREITEM, OnMeasureItem)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_ENTERIDLE, OnEnterIdle)
		MESSAGE_HANDLER(WM_SETTINGCHANGE, OnSystemColorsChanged)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDPIChanged)
		MESSAGE_HANDLER(WM_SYSCOLORCHANGE, OnSystemColorsChanged)
		MESSAGE_HANDLER(WM_THEMECHANGED, OnSystemColorsChanged)
		MESSAGE_HANDLER(WM_IMAGE_LOAD_COMPLETED, OnImageLoadCompleted)
		MESSAGE_HANDLER(WM_DISPLAYED_FILE_CHANGED_ON_DISK, OnDisplayedFileChangedOnDisk)
		MESSAGE_HANDLER(WM_ACTIVE_DIRECTORY_FILELIST_CHANGED, OnActiveDirectoryFilelistChanged)
		MESSAGE_HANDLER(WM_DROPFILES, OnDropFiles)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_THUMBNAIL_LOADED, OnThumbnailLoaded)
		MESSAGE_HANDLER(WM_FILE_LIST_LOADED, OnFileListLoaded)
		MESSAGE_HANDLER(WM_LOAD_FILE_ASYNCH, OnLoadFileAsynch)
		MESSAGE_HANDLER(WM_UPDATE_CHECKED, OnUpdateChecked)
		MESSAGE_HANDLER(WM_UPDATE_DOWNLOAD, OnUpdateDownload)
		MESSAGE_HANDLER(WM_SHOW_UPDATE, OnShowUpdate)
		MESSAGE_HANDLER(WM_COPYDATA, OnAnotherInstanceStarted) 
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	END_MSG_MAP()

// Handler prototypes (uncomment arguments if needed):
//	LRESULT MessageHandler(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
//	LRESULT CommandHandler(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
//	LRESULT NotifyHandler(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/)


	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnOK(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnCancel(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/);
	LRESULT OnEraseBackground(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnSize(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnNCCalcSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnGetMinMaxInfo(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnNCLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnNCHitTest(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnRButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnRButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnLButtonDblClk(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnMButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnMButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnXButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnMouseMove(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnMouseWheel(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnKeyDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnKeyUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnActivate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnEnterMenuLoop(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnSetCursor(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnSysKeyDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnGetDlgCode(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnTimer(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnMeasureItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDrawItem(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnEnterIdle(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnDPIChanged(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnContextMenu(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnSystemColorsChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled);
	LRESULT OnFileListLoaded(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnCtlColorEdit(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnThumbnailLoaded(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
	LRESULT OnImageLoadCompleted(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnDisplayedFileChangedOnDisk(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnActiveDirectoryFilelistChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnDropFiles(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnUpdateChecked(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnUpdateDownload(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnShowUpdate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnAnotherInstanceStarted(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnLoadFileAsynch(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);
	LRESULT OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/);

	// Called by main()
	void SetStartupFile(LPCTSTR sStartupFile) { m_sStartupFile = sStartupFile; }

	// Called by the different controller classes
	HWND GetHWND() { return m_hWnd; }
	bool IsInMovieMode() { return m_bMovieMode; }
	bool IsSlideShowPaused() { return m_bMovieMode && m_nCurrentTimeout == 0; }
	void PauseSlideShow(bool bPause);
	// Time for which each image of the running slideshow is shown. A new time is also used for the next slideshow.
	int GetSecondsPerImage() { return m_nSlideshowSeconds; }
	void SetSecondsPerImage(int nSeconds);
	bool IsPlayingAnimation() { return m_bIsAnimationPlaying; }
	// Returns if the current image is animated and can be played. Not after changing it, the next frame would replace the changes.
	bool CanPlayAnimation();
	bool IsFullScreenMode() { return m_bFullScreenMode; }
	bool IsLandscapeMode() { return m_bLandscapeMode; }
	bool IsHQResampling() { return m_bHQResampling; }
	bool IsAutoContrast() { return m_bAutoContrast; }
	bool IsAutoContrastSection() { return m_bAutoContrastSection; }
	bool IsLDC() { return m_bLDC; }
	// Shows the image without adjustments for comparison
	void SetShowOriginal(bool bShow) { m_bShowOriginal = bShow; Invalidate(FALSE); }
	// Returns if colors, contrast or sharpness of the image have been changed since it was loaded
	bool AreAdjustmentsChanged();

	// Undo and redo of changes to the image, without the annotations that are not drawn into the image yet
	bool CanUndoEdit(bool bRedo);
	bool UndoEdit(bool bRedo);
	// Must be called before and after changing the pixels of the current image
	void BeginPixelEdit();
	void EndPixelEdit(bool bSuccess);
	bool IsKeepParams() { return m_bKeepParams; }
	bool IsCropping() { return m_pCropCtl->IsCropping(); }
	bool IsDoCropping() { return m_pCropCtl->IsDoCropping(); }
	bool IsDoDragging() { return m_bDoDragging; }
	bool IsInZooming() { return m_bInZooming; }
	bool IsShowZoomFactor() { return m_bShowZoomFactor; }
	// Shows a short message over the image that disappears by itself
	void OnDisplayedFileMissing(); // the file has been deleted or renamed by another program
	void ShowToast(LPCTSTR sText);
	// Tells if copying an image to the clipboard has worked. Pass ::GetClipboardSequenceNumber() from before copying.
	bool ShowCopyToast(DWORD nSequenceNumberBefore, bool bSelection);
	bool IsPanMouseCursorSet() { return m_bPanMouseCursorSet; }
	bool IsMouseOn() { return m_bMouseOn; }
	bool IsAlwaysOnTop() { return m_bAlwaysOnTop; }

	CPoint GetMousePos() { return CPoint(m_nMouseX, m_nMouseY); }
	double GetZoom() { return m_dZoom; }
	int GetRotation() { return m_nRotation; }
	int GetUserRotation() { return m_nUserRotation; } // without rotation given by EXIF data
	CJPEGImage* GetCurrentImage() { return m_pCurrentImage; }
	// True if the image would be saved different from how it has been loaded
	bool IsImageEdited();
	// Same as IsImageEdited() but false if the image has been saved after the last change
	bool HasUnsavedEdits();
	// Asks to save the changes if the image has unsaved changes. Returns false if the user wants to stay at the image.
	bool QueryUnsavedChanges();
	// Text on the button for a new version, empty if it is not shown
	CString GetUpdateText();
	CPanelMgr* GetPanelMgr() { return m_pPanelMgr; }
	LPCTSTR CurrentFileName(bool bFileTitle);
	CFileList* GetFileList() { return m_pFileList; }
	CNavigationPanelCtl* GetNavPanelCtl() { return m_pNavPanelCtl; }
	CEXIFDisplayCtl* GetEXIFDisplayCtl() { return m_pEXIFDisplayCtl; }
	CAdjustPanelCtl* GetAdjustPanelCtl() { return m_pAdjustPanelCtl; }
	CTiltCorrectionPanelCtl* GetTiltCorrectionPanelCtl() { return m_pTiltCorrectionPanelCtl; }
	CAnnotationPanelCtl* GetAnnotationPanelCtl() { return m_pAnnotationPanelCtl; }
	CCropPanelCtl* GetCropPanelCtl() { return m_pCropPanelCtl; }
	CModeBarCtl* GetModeBarCtl() { return m_pModeBarCtl; }
	CZoomNavigatorCtl* GetZoomNavigatorCtl() { return m_pZoomNavigatorCtl; }
	CWndButtonPanelCtl* GetWndButtonPanelCtl() { return m_pWndButtonPanelCtl; }
	CInfoButtonPanelCtl* GetInfoButtonPanelCtl() { return m_pInfoButtonPanelCtl; }
	CCropCtl* GetCropCtl() { return m_pCropCtl; }
	// Client area of the window without docked panels, the image is shown in this area
	const CRect& ClientRect() { return m_clientRect; }
	// Text color that is visible on the background around the image
	COLORREF GetErrorTextColor();
	// No image was opened yet, the window shows buttons to do this
	bool IsStartPage();
	const CRect& WindowRectOnClose() { return m_windowRectOnClose; } // only valid after having closed the window
	const CRect& MonitorRect() { return m_monitorRect; }
	const CSize& VirtualImageSize() { return m_virtualImageSize; }
	CJPEGProvider* GetJPEGProvider() { return m_pJPEGProvider; }
	CKeyMap* GetKeyMap() { return m_pKeyMap; }
	// Must be called when the keymap file has been changed
	CPoint GetDIBOffset() { return m_DIBOffsets; }
	double GetZoomMultiplier(CJPEGImage* pImage, const CRect& clientRect);
	void HoldAnimation(bool bPressed);
	Helpers::EAutoZoomMode GetAutoZoomMode();
	CPoint GetOffsets() { return m_offsets; }
	CImageProcessingParams* GetImageProcessingParams() { return m_pImageProcParams; }
	EProcessingFlags CreateDefaultProcessingFlags(bool bKeepParams = false);
	void DisplayErrors(CJPEGImage* pCurrentImage, const CRect& clientRect, CDC& dc);
	void BlendBlackRect(CDC & targetDC, CPanel& panel, float fBlendFactor);

	void UpdateWindowTitle();
	CSize m_titleImageSize; // size of the image shown in the title
	void MouseOff();
	void MouseOn();
	void GotoImage(EImagePosition ePos);
	void ReloadImage(bool keepParameters, bool updateWindow = true);
	void ResetZoomTo100Percents(bool bZoomToMouse);
	void ResetZoomToFitScreen(bool bAllowEnlarge, bool bAdjustWindowSize);
	void ShowWithDefaultZoom();
	bool PerformPan(int dx, int dy, bool bAbsolute);
	void StartDragging(int nX, int nY, bool bDragWithZoomNavigator);
	void DoDragging();
	void EndDragging();
	void SetCursorForMoveSection();
	bool ScreenToImage(float & fX, float & fY); 
	bool ImageToScreen(float & fX, float & fY);
	void ExecuteCommand(int nCommand);
	// Resets all image processing parameters of the current image to the default values, does not touch zoom and rotation
	void ResetAdjustments();
	// Must be called when a docked panel has been opened or closed. The size of the window is never changed,
	// the image is scaled to make room for the panel.
	// The thumbnails at the left side have been opened or closed: Changes the width of the window instead of the size of the image
	void AfterThumbnailsToggled(bool bOpen, bool bWasVisible, int nPanelWidth);
	// List of the transitions of the slideshow, above the given button (client coordinates)
	void ShowTransitionMenu(const CRect& buttonRect);
	void AfterDockedPanelToggled();
	void GotoFile(LPCTSTR sFileName); // shows another image of the current folder
	// True if one of the modes with a panel at the right side is active (adjust, crop, annotate)
	bool IsEditLayout();
	// Keeps the layout while one edit mode is left and another one is entered, the image must not move
	void SetKeepEditLayout(bool bKeep) { m_bKeepEditLayout = bKeep; }
	// Suppresses adjusting the window to the image
	bool SaveImageNoPrompt(LPCTSTR sFileName, const Annotations::AnnotationList* pAnnotations = NULL, int nQuality = 0, EImageFormat eFormat = IF_Unknown);
	void SetKeepWindowSize(bool bKeep) { m_bKeepWindowSize = bKeep; }
	void UpdateLayout(); // must be called when the area for the image has been changed
	// Applies changed settings to the running application, pass the names of the changed settings
	void ApplyChangedSettings(const std::vector<LPCTSTR>& keys);
	// Gets the window rectangle when not in full screen mode, empty if not known
	CRect GetNormalWindowRect();
	void RenameCurrentFile(LPCTSTR sNewFileTitle);
	// Shows the file save dialog and saves the current image, including the annotations if there are any.
	// Returns false if not saved. The name of the saved file is returned in pSavedFileName if not NULL.
	bool SaveImage(const Annotations::AnnotationList* pAnnotations = NULL, CString* pSavedFileName = NULL);
	bool PrepareForModalPanel(); // returns if navigation panel was enabled, turns it off
	// If pExcludeRect is not NULL, the menu is placed above or below this rectangle (in screen coordinates)
	int TrackPopupMenu(CPoint pos, HMENU hMenu, const CRect* pExcludeRect = NULL, UINT nAlignFlags = TPM_LEFTALIGN, bool bAllowShortcuts = false);
	double GetRealizedZoom() { return m_dRealizedZoom; }
	void AdjustWindowToImage(bool bAfterStartup);
	bool IsAdjustWindowToImage();
	bool IsImageExactlyFittingWindow();
	Helpers::ETransitionEffect GetTransitionEffect() { return m_eTransitionEffect; }
	bool IsInSlideShowWithTransition() { return m_bMovieMode && UseSlideShowTransitionEffect(); }

	// Called by button clicked handlers - must be static
	// pContext is a pointer to the main dialog
	static void OnExecuteCommand(void* pContext, int nParameter, CButtonCtrl & sender);
	static bool IsCurrentImageFitToScreen(void* pContext);

private:

	// Keeps the processing parameters for the following images, used while playing animations
	void SetKeepParams(bool bKeep);

	CString m_sStartupFile; // file passed on command line
	CFileList* m_pFileList; // used for navigation
	CDirectoryWatcher* m_pDirectoryWatcher; // notifies the main window when the current file changed or a file in the current directory was added or deleted
	CJPEGProvider * m_pJPEGProvider; // reads image (of any format, not only JPEGs) files, using read ahead
	CJPEGImage * m_pCurrentImage; // currently displayed image
	bool m_bOutOfMemoryLastImage; // true if the last image could not be requested because not enough memory
	bool m_bExceptionErrorLastImage; // true if the last image could not be requested because of an unhandled exception
	int m_nLastLoadError; // one of HelpersGUI::EFileLoadError
	bool m_bEditLayout; // the layout with the panel at the right side is applied
	bool m_bKeepEditLayout; // switching between two edit modes
	bool m_bKeepWindowSize;
	double m_dEditZoom; // zoom factor set when entering the edit layout
	double m_dViewZoom; // zoom, offsets and image size before entering the edit layout, restored when leaving it
	CPoint m_viewOffsets;
	bool m_bViewUserZoom;
	CSize m_viewImageSize;
	// Gets the rectangle of the image on screen if the whole image is visible, else an empty rectangle
	CRect GetWholeImageRect();
	// Scales the image from one rectangle to the other in some steps
	
	// State after loading the image, used to detect changes
	CImageProcessingParams* m_pImageProcParamsLoaded;
	EProcessingFlags m_eProcessingFlagsLoaded;
	int m_nRotationLoaded;
	CThumbnailPanelCtl* m_pThumbnailPanelCtl;
	int m_nThumbnailsAddedWidth; // by which the window got wider when the thumbnails were opened, -1 if not known
	int m_nThumbnailsAddedLeft; // part of this width that was added at the left side
	int m_nThumbnailsOpenedWidth; // width of the panel at that time
	bool m_bBufferPaint; // paint the window in one step
	bool m_bKeepRightSide; // while the left side of the window is moved
	// Starts to load the current file. For big images that are not yet loaded, a preview is painted until the image has been requested.
	static void OnWaitForImage(void* pContext, HANDLE hFinished);
	void WaitForImage(HANDLE hFinished);
	void PaintLoadingHint(CDC& dc, bool bBackground);
	void ShowPreviewWhileLoading(const CProcessParams& processParams, bool bAtStartup = false);
	void SetDefaultWindowPos();
	CMagnifierLens m_lens;
	bool CanShowLens(); // not while editing, in animations and in slideshows
	CRect GetImageRectOnScreen(); // position of the whole image, also of the parts that are not visible
	void PressLens(CMagnifierLens::ETrigger eTrigger, bool bPressed);
	void ReleaseLens(); // when releasing the button or the key is not noticed, for example because another window gets active
	void UpdateLens(); // moves the lens to the mouse or hides it
	void PaintLens(CDC& dc);
	CString m_sFileToGoto;
	CString m_sSavedEdits; // edits contained in the last saved file, see GetEditSignature()
	CString GetEditSignature();
	CEditHistory* m_pEditHistory;
	CEditHistory::State GetEditState();
	bool CommitAdjustments(); // makes the last changes of the adjustments an own step to undo

	// Current parameter set
	int m_nRotation; // this can only be 0, 90, 180 or 270
	int m_nUserRotation; // Rotation delta from user, can only be 0, 90, 180 or 270
	bool m_bUserZoom;
	bool m_bUserPan; // user has zoomed and panned away from default values
	bool m_bResizeForNewImage;
	double m_dZoom, m_dRealizedZoom;
	double m_dStartZoom; // zoom when start zoomin in zoom mode
	double m_dZoomAtResizeStart; // zoom factor when user started resizing SwiftPic main window
	double m_dZoomMult;
	bool m_bZoomMode;
	bool m_isUserFitToScreen;
	bool m_bFitNewImages; // a small image has been fitted, the next images are also enlarged until the user zooms
	bool m_bLoading; // the window is waiting for an image
	bool m_bShownWhileLoading; // the window was shown before the first image was ready
	bool m_bSlowMotion; // while the button to pause an animation is held down

	CImageProcessingParams* m_pImageProcParams;
	bool m_bHQResampling;
	bool m_bAutoContrast;
	bool m_bAutoContrastSection;
	bool m_bLDC;
	bool m_bShowOriginal; // see SetShowOriginal()
	bool m_bHoldOriginal; // the original image is shown while the mouse button is pressed on the image
	bool m_bLandscapeMode;
	bool m_bKeepParams;

	// used to enable switch between two sets of parameters with CTRL-A
	CImageProcessingParams* m_pImageProcParams2;
	EProcessingFlags m_eProcessingFlags2;

	// set of parameters used when m_bKeepParams is true
	CImageProcessingParams* m_pImageProcParamsKept;
	EProcessingFlags m_eProcessingFlagsKept;
	double m_dZoomKept;
	CPoint m_offsetKept;
	bool m_bCurrentImageIsSpecialProcessing;
	double m_dCurrentInitialLightenShadows;

	bool m_bDragging;
	bool m_bDoDragging;
	bool m_bMovieMode;
	int m_nSlideshowSeconds; // for the running and the next slideshow
	EProcessingFlags m_eProcFlagsBeforeAnimation;
	bool m_bInTrackPopupMenu;
	CMenuPainter* m_pMenuPainter; // draws the open popup menu, NULL if there is none
	bool m_bClickOnImage; // left mouse button was pressed on an image that cannot be dragged

	enum EMenu { Menu_Main, Menu_Zoom, Menu_Browse };
	void ShowMenu(EMenu eMenu, CPoint pos, const CRect* pExcludeRect = NULL);
	void ShowToolbarMenu(EMenu eMenu, int nButtonID);
	void ToggleNavPanelTemporary();
	CPoint m_offsets; // Note: These offsets are center of image based
	CPoint m_DIBOffsets;
	int m_nCapturedX, m_nCapturedY;
	int m_nMouseX, m_nMouseY;
	bool m_bFullScreenMode;
	bool m_bAutoFitWndToImage;
	bool m_bLockPaint;
	int m_nCurrentTimeout;
	POINT m_startMouse;
	CSize m_virtualImageSize;
	bool m_bInZooming;
	bool m_bTemporaryLowQ;
	bool m_bShowZoomFactor;
	CString m_sToast; // short message over the image, empty if none is shown
	bool m_bPanMouseCursorSet;
	bool m_bMouseOn;
	bool m_bKeepParametersBeforeAnimation;
	bool m_bIsAnimationPlaying;
	int m_nLastAnimationOffset;
	int m_nExpectedNextAnimationTickCount;
	int m_nMonitor;
	WINDOWPLACEMENT m_storedWindowPlacement; // before full screen, if the window was maximized
	bool m_bMaximizedBeforeFullScreen;
	CRect m_monitorRect;
	CRect m_clientRect;
	CRect m_windowRectOnClose;
	CString m_sSaveDirectory;
	CString m_sSaveExtension;
	CCropCtl* m_pCropCtl;
	CZoomNavigatorCtl* m_pZoomNavigatorCtl;
	CBottomAnchorPanel* m_pBottomAnchor;
	CAdjustPanelCtl* m_pAdjustPanelCtl;
	CNavigationPanelCtl* m_pNavPanelCtl;
	CSlideshowPanelCtl* m_pSlideshowPanelCtl;
	CSideArrowCtl* m_pPreviousArrowCtl;
	CSideArrowCtl* m_pNextArrowCtl;
	COpenWith* m_pOpenWith;
	bool m_bAdjustingByWheel; // the mouse wheel changes a slider
	CEXIFDisplayCtl* m_pEXIFDisplayCtl;
	CWndButtonPanelCtl* m_pWndButtonPanelCtl;
	CInfoButtonPanelCtl* m_pInfoButtonPanelCtl;
	CTiltCorrectionPanelCtl* m_pTiltCorrectionPanelCtl;
	CAnnotationPanelCtl* m_pAnnotationPanelCtl;
	CCropPanelCtl* m_pCropPanelCtl;
	CModeBarCtl* m_pModeBarCtl;
	CPanelMgr* m_pPanelMgr;
	CKeyMap* m_pKeyMap;
	CPrintImage* m_pPrintImage;
	Helpers::ETransitionEffect m_eTransitionEffect;
	DWORD m_nLastSlideShowImageTickCount;
	bool m_bUseLosslessWEBP;
	int m_nNewVersion; // see UpdateCheck, 0 if there is none
	static const int UPDATE_READY = 100;
	int m_nUpdateProgress; // in percent, -1 before the download, UPDATE_READY afterwards
	int m_nSaveQuality; // last selected quality when saving with a dialog, zero for the default
	bool IsPixelsRotated();
	double m_dLastImageDisplayTime;
	bool m_bAlwaysOnTop;
	bool m_bSelectZoom;  // keeps track of select-to-zoom mode when CTRL+SHIFT+LMouse

	void ExploreFile();
	bool CanOpenWith();
	void LoadOpenWith(); // finds the programs for the current file
	int GetLastOpenWith(); // index of the last used program, -1 if it does not support the current file
	void OpenWithOtherProgram(int nCommand);
	void EndAdjustingByWheel();
	bool OpenFileWithDialog(bool bFullScreen, bool bAfterStartup);
	void OpenFile(LPCTSTR sFileName, bool bAfterStartup);
	// (SaveImageNoPrompt is public, see above)
	void GotoImage(EImagePosition ePos, int nFlags);
	bool PerformZoom(double dValue, bool bExponent, bool bZoomToMouse, bool bAdjustWindowToImage);
	void ZoomToSelection();
	double GetZoomFactorForFitToScreen(bool bAllowEnlarge);
	CProcessParams CreateProcessParams(bool bNoProcessingAfterLoad);
	void ResetParamsToDefault();
	void StartSlideShowTimer(int nMilliSeconds);
	void StopSlideShowTimer(void);
	void StartMovieMode();
	void StopMovieMode();
	void StartLowQTimer(int nTimeout);
	bool IsBottomBarShown(); // the toolbar is docked to the bottom of the window
	CRect GetDockedInsets(); // space used by panels at the borders of the window
	CRect GetAreaWithoutDockedPanels();
	bool IsPointInDockedPanel(CPoint pt);
	void UpdateClientRect();
	// Updates zoom and panels after the size of the window or of the docked panels has changed
	bool IsAdjustPanelOpen();
	bool IsEditing(); // adjusting, cropping or annotating. It is not possible to browse to another image then.
	void ToggleAdjustPanel();
	void RenameCurrentFileWithDialog();

	void InitParametersForNewImage();
	void AfterNewImageLoaded(bool bSynchronize, bool bAfterStartup, bool noAdjustWindow);
	CRect ScreenToDIB(const CSize& sizeDIB, const CRect& rect);
	CRect GetZoomTextRect();
	void PaintToast(CDC& dc);
	bool IsInfoLineShown();
	void PaintInfoLine(CDC& dc);
	void ShowSettings(int nPage); // SettingsItems::EPage
	int GetLoadErrorAfterOpenFile();
	void PrefetchDIB(const CRect& clientRect);
	bool UseSlideShowTransitionEffect();
	void PaintToDC(CDC& dc);
	void AnimateTransition();
	bool CleanupAndTerminate(); // false if the user has cancelled
	// New versions, see UpdateCheck
	void LookForNewVersion();
	void ShowNewVersion(int nVersion);
	void RepaintToolbar();
	void AskToUpdate(int nVersion);
	void InstallUpdate();
	void ShowUpdateError();
	// this is for animated GIFs
	void StartAnimation();
	void AdjustAnimationFrameTime();
	void StopAnimation();
	void ToggleAnimation();
	void ShowFrameNumber();
	void ToggleAlwaysOnTop();
};
