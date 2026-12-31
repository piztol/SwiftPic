// MainDlg.cpp : implementation of the CMainDlg class
//
/////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include <memory>
#include "MessageDlg.h"
#include "resource.h"
#include <vector>
#include <math.h>
#include <limits.h>

#include "MainDlg.h"
#include "BottomAnchorPanel.h"
#include "FolderPicker.h"
#include "FileList.h"
#include "JPEGProvider.h"
#include "ImageLoadThread.h"
#include "JPEGImage.h"
#include "SettingsProvider.h"
#include "BasicProcessing.h"
#include "MultiMonitorSupport.h"
#include "HistogramCorr.h"
#include "Clipboard.h"
#include "SaveImage.h"
#include "SaveOptions.h"
#include "EditHistory.h"
#include "ThumbnailPanelCtl.h"
#include "NLS.h"
#include "HelpersGUI.h"
#include "TimerEventIDs.h"
#include "FileExtensionsRegistry.h"
#include "ResizeDlg.h"
#include "ResizeFilter.h"
#include "EXIFReader.h"
#include "WEBPWrapper.h"
#include "UpdateCheck.h"
#include "RawMetadata.h"
#include "ProcessingThreadPool.h"
#include "PaintMemDCMgr.h"
#include "PanelMgr.h"
#include "ZoomNavigatorCtl.h"
#include "AdjustPanelCtl.h"
#include "RenameDlg.h"
#include "WndButtonPanelCtl.h"
#include "InfoButtonPanelCtl.h"
#include "TiltCorrectionPanelCtl.h"
#include "AnnotationPanelCtl.h"
#include "CropPanelCtl.h"
#include "ModeBarCtl.h"
#include "EXIFDisplayCtl.h"
#include "NavigationPanelCtl.h"
#include "SlideshowPanelCtl.h"
#include "StartPanelCtl.h"
#include "SideArrowCtl.h"
#include "OpenWith.h"
#include "ContextMenus.h"
#include "MenuPainter.h"
#include "UITheme.h"
#include "NavigationPanel.h"
#include "KeyMap.h"
#include "JPEGLosslessTransform.h"
#include "DirectoryWatcher.h"
#include "PrintImage.h"
#include "SettingsDlg.h"

//////////////////////////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////////////////////////

static const int MIN_WND_WIDTH = 320;
static const int MIN_WND_HEIGHT = 240;
// The window is enlarged when opening the adjust panel if less width remains for the image, for a screen scaling of 100 %
static const int MIN_IMAGE_WIDTH_WITH_PANEL = 120; // else the side panel is shown over the image
static const int MIN_IMAGE_HEIGHT_WITH_PANEL = 80;

static const int NUM_THREADS = 1; // number of readahead threads to use
static const int READ_AHEAD_BUFFERS = 2; // number of readahead buffers to use (NUM_THREADS+1 is a good choice)
static const int ZOOM_TIMEOUT = 200; // refinement done after this many milliseconds
static const int WHEEL_ADJUST_TIMEOUT = 700; // changes of a slider with the mouse wheel are one step to undo until there is a pause of this many milliseconds
static const int ZOOM_TEXT_TIMEOUT = 1000; // zoom label disappears after this many milliseconds
static const int FILE_MISSING_TIMEOUT = 700; // time to wait if a missing file appears again
static const int LENS_TIMEOUT = 200; // the magnifier lens is shown when the mouse button is pressed for this many milliseconds
static const WPARAM KEY_LENS = 'Z'; // shows the magnifier lens while it is pressed
static const int LOADING_STEP_MS = 400; // the dots after "Loading" change
static const int SLOW_MOTION_DELAY = 300; // time in milliseconds the button must be pressed
static const int SLOW_MOTION_FRAME_TIME = 250; // in milliseconds
static const int TOAST_TIMEOUT = 2200; // short messages disappear after this many milliseconds


static const int ZOOM_TEXT_RECT_WIDTH = 76; // zoom label width
static const int ZOOM_TEXT_RECT_HEIGHT = 34; // zoom label height

static const bool SHOW_TIMING_INFO = false; // Set to true for debugging

static const int NO_REQUEST = 1; // used in GotoImage() method
static const int NO_REMOVE_KEY_MSG = 2; // used in GotoImage() method
static const int KEEP_PARAMETERS = 4; // used in GotoImage() method
static const int NO_UPDATE_WINDOW = 8; // used in GotoImage() method

static const CSize HUGE_SIZE = CSize(99999999, 99999999);

//////////////////////////////////////////////////////////////////////////////////////////////
// Helpers
//////////////////////////////////////////////////////////////////////////////////////////////

// Gets default image processing parameters as set in INI file
static CImageProcessingParams GetDefaultProcessingParams() {
	CSettingsProvider& sp = CSettingsProvider::This();
	return CImageProcessingParams(
		sp.Contrast(),
		sp.Gamma(),
		sp.Saturation(),
		sp.Sharpen(),
		0.0, 0.5,
		sp.BrightenShadows(),
		sp.DarkenHighlights(),
		sp.BrightenShadowsSteepness(),
		sp.CyanRed(),
		sp.MagentaGreen(),
		sp.YellowBlue());
}

// Gets hardcoded processing parameters, turning off all processing except sharpening according to INI
static CImageProcessingParams GetNoProcessingParams() {
	return CImageProcessingParams(0.0, 1.0, 1.0, CSettingsProvider::This().Sharpen(), 0.0, 0.5, 0.5, 0.25, 0.5, 0.0, 0.0, 0.0); 
}

// Gets default image processing flags as set in INI file
static EProcessingFlags GetDefaultProcessingFlags(bool bLandscapeMode) {
	CSettingsProvider& sp = CSettingsProvider::This();
	EProcessingFlags eProcFlags = PFLAG_None;
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_HighQualityResampling, sp.HighQualityResampling());
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_AutoContrast, sp.AutoContrastCorrection());
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_LDC, sp.LocalDensityCorrection());
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_LandscapeMode, bLandscapeMode);
	return eProcFlags;
}

// Create processing flags from literal boolean values
static EProcessingFlags CreateProcessingFlags(bool bHQResampling, bool bAutoContrast, 
											  bool bAutoContrastSection, bool bLDC, bool bKeepParams,
											  bool bLandscapeMode) {
	EProcessingFlags eProcFlags = PFLAG_None;
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_HighQualityResampling, bHQResampling);
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_AutoContrast, bAutoContrast);
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_AutoContrastSection, bAutoContrastSection);
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_LDC, bLDC);
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_KeepParams, bKeepParams);
	eProcFlags = SetProcessingFlag(eProcFlags, PFLAG_LandscapeMode, bLandscapeMode);
	return eProcFlags;
}

// Initialize boolean processing values from flag bitfield
static void InitFromProcessingFlags(EProcessingFlags eFlags, bool& bHQResampling, bool& bAutoContrast, 
									bool& bAutoContrastSection, bool& bLDC, bool& bLandscapeMode) {
	bHQResampling = GetProcessingFlag(eFlags, PFLAG_HighQualityResampling);
	bAutoContrast = GetProcessingFlag(eFlags, PFLAG_AutoContrast);
	bAutoContrastSection = GetProcessingFlag(eFlags, PFLAG_AutoContrastSection);
	bLDC = GetProcessingFlag(eFlags, PFLAG_LDC);
	bLandscapeMode = GetProcessingFlag(eFlags, PFLAG_LandscapeMode);
}

// Sets the parameters according to the landscape enhancement mode
static CImageProcessingParams _SetLandscapeModeParams(bool bLandscapeMode, const CImageProcessingParams& params) {
	if (bLandscapeMode) {
		return CSettingsProvider::This().LandscapeModeParams(params);
	} else {
		return params;
	}
}

// Sets the processing flags according to the landscape enhancement mode
static EProcessingFlags _SetLandscapeModeFlags(EProcessingFlags eFlags) {
	if (GetProcessingFlag(eFlags, PFLAG_LandscapeMode)) {
		eFlags = SetProcessingFlag(eFlags, PFLAG_AutoContrast, true);
		eFlags = SetProcessingFlag(eFlags, PFLAG_LDC, true);
		return eFlags;
	} else {
		return eFlags;
	}
}

//////////////////////////////////////////////////////////////////////////////////////////////
// Public
//////////////////////////////////////////////////////////////////////////////////////////////

CMainDlg::CMainDlg(bool bForceFullScreen) {
	CSettingsProvider& sp = CSettingsProvider::This();

	CResizeFilterCache::This(); // Access before multiple threads are created

	// Read the string table for the requested language if one is present
	CNLS::ReadStringTable(sp.Language());

	m_bLandscapeMode = sp.LandscapeMode();
	m_pImageProcParams = new CImageProcessingParams(GetDefaultProcessingParams());
	InitFromProcessingFlags(GetDefaultProcessingFlags(m_bLandscapeMode), m_bHQResampling, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, m_bLandscapeMode);

	// Initialize second parameter set using hard coded values, turning off all corrections except sharpening
	m_pImageProcParams2 = new CImageProcessingParams(GetNoProcessingParams()); 
	m_eProcessingFlags2 = PFLAG_HighQualityResampling;

	m_pImageProcParamsKept = new CImageProcessingParams();
	m_eProcessingFlagsKept = PFLAG_HighQualityResampling;
	m_dZoomKept = -1;
	m_offsetKept = CPoint(0, 0);
	m_bCurrentImageIsSpecialProcessing = false;
	m_dCurrentInitialLightenShadows = -1;

	m_bKeepParams = false;
	m_bShowOriginal = false;
	m_bHoldOriginal = false;

	m_eTransitionEffect = sp.SlideShowTransitionEffect();

	CHistogramCorr::SetContrastCorrectionStrength((float)sp.AutoContrastAmount());
	CHistogramCorr::SetBrightnessCorrectionStrength((float)sp.AutoBrightnessAmount());

	m_pFileList = NULL;
	m_pThumbnailPanelCtl = NULL;
	m_nThumbnailsAddedWidth = -1;
	m_nThumbnailsAddedLeft = 0;
	m_nThumbnailsOpenedWidth = 0;
	m_bKeepRightSide = false;
	m_bBufferPaint = false;
	m_pEditHistory = NULL;
	m_pJPEGProvider = NULL;
	m_pCurrentImage = NULL;
	m_bOutOfMemoryLastImage = false;
	m_bExceptionErrorLastImage = false;
	m_nLastLoadError = HelpersGUI::FileLoad_Ok;

	m_nSlideshowSeconds = sp.SlideshowSeconds();
	m_nSaveQuality = 0;
	m_nNewVersion = 0;
	m_nUpdateProgress = -1;

	m_eProcFlagsBeforeAnimation = PFLAG_None;
	m_nRotation = 0;
	m_nUserRotation = 0;
	m_pImageProcParamsLoaded = new CImageProcessingParams();
	m_eProcessingFlagsLoaded = PFLAG_None;
	m_nRotationLoaded = 0;
	m_dZoomAtResizeStart = 1.0;
	m_bZoomMode = false;
	m_bUserZoom = false;
	m_bUserPan = false;
	m_bMovieMode = false;
	m_bInTrackPopupMenu = false;
	m_pMenuPainter = NULL;
	m_bClickOnImage = false;
	m_bResizeForNewImage = false;
	m_dZoom = -1.0;
	m_dRealizedZoom = -1.0;
	m_dZoomMult = -1.0;
	m_bDragging = false;
	m_bDoDragging = false;
	m_offsets = CPoint(0, 0);
	m_DIBOffsets = CPoint(0, 0);
	m_nCapturedX = m_nCapturedY = 0;
	m_nMouseX = m_nMouseY = 0;
	m_bAutoFitWndToImage = sp.DefaultWndToImage();
	m_bFullScreenMode = bForceFullScreen || (sp.ShowFullScreen());
	m_bLockPaint = true;
	m_nCurrentTimeout = 0;
	m_startMouse.x = m_startMouse.y = -1;
	m_virtualImageSize = CSize(-1, -1);
	m_bInZooming = false;
	m_bTemporaryLowQ = false;
	m_bShowZoomFactor = false;
	m_bPanMouseCursorSet = false;
	m_storedWindowPlacement.length = sizeof(WINDOWPLACEMENT);
	m_bMaximizedBeforeFullScreen = false;
	m_nMonitor = 0;
	m_monitorRect = CRect(0, 0, 0, 0);
	m_windowRectOnClose = CRect(0, 0, 0, 0);
	m_titleImageSize = CSize(0, 0);
	m_bMouseOn = false;
	m_bKeepParametersBeforeAnimation = false;
	m_bIsAnimationPlaying = false;
	m_nLastAnimationOffset = 0;
	m_nExpectedNextAnimationTickCount = 0;
	m_bUseLosslessWEBP = false;
	m_dLastImageDisplayTime = 0.0;
	m_isUserFitToScreen = false;
	m_bFitNewImages = false;
	m_bLoading = false;
	m_bShownWhileLoading = false;
	m_bSlowMotion = false;
	m_bAlwaysOnTop = false;  // default normal window.  this will be set to true when AlwaysOnTop is toggled if set to startup in INI
	m_bSelectZoom = false;  // this value is set when LButtonDown happens, to be read by LButtonUp

	m_pPanelMgr = new CPanelMgr();
	m_pZoomNavigatorCtl = NULL;
	m_pEXIFDisplayCtl = NULL;
	m_pWndButtonPanelCtl = NULL;
	m_pInfoButtonPanelCtl = NULL;
	m_pTiltCorrectionPanelCtl = NULL;
	m_pAnnotationPanelCtl = NULL;
	m_pCropPanelCtl = NULL;
	m_pModeBarCtl = NULL;
	m_pBottomAnchor = NULL;
	m_pAdjustPanelCtl = NULL;
	m_bEditLayout = false;
	m_bKeepEditLayout = false;
	m_bKeepWindowSize = false;
	m_dEditZoom = m_dViewZoom = -1;
	m_viewOffsets = CPoint(0, 0);
	m_bViewUserZoom = false;
	m_viewImageSize = CSize(0, 0);
	m_pNavPanelCtl = NULL;
	m_pCropCtl = new CCropCtl(this);
	m_pPreviousArrowCtl = m_pNextArrowCtl = NULL;
	m_pOpenWith = new COpenWith();
	m_bAdjustingByWheel = false;
	m_pKeyMap = new CKeyMap(); // routine to load the keymap, it's not as simple as just loading one file anymore, but all logic handled by CKeyMap
	m_pEditHistory = new CEditHistory();
	m_pPrintImage = new CPrintImage();
}

CMainDlg::~CMainDlg() {
	delete m_pDirectoryWatcher;
	delete m_pFileList;
	if (m_pJPEGProvider != NULL) delete m_pJPEGProvider;
	delete m_pImageProcParams;
	delete m_pImageProcParamsKept;
	delete m_pZoomNavigatorCtl;
	delete m_pCropCtl;
	delete m_pOpenWith;
	delete m_pEditHistory;
	delete m_pPanelMgr; // this will delete all panel controllers and all panels
	delete m_pBottomAnchor;
	delete m_pKeyMap;
	delete m_pPrintImage;
}

LRESULT CMainDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	::SetProp(m_hWnd, CString(Helpers::SettingsName()) + _T("Instance"), (HANDLE)1); // found by the next start, see EnumWindowsProc	
	UITheme::ApplyToTitleBar(m_hWnd);
	UpdateWindowTitle();

	// set the scaling of the screen (DPI) compared to 96 DPI (design value)
	HelpersGUI::DisableDialogScaling(m_hWnd);
	HelpersGUI::SetScreenScaling(HelpersGUI::GetScalingOfWindow(m_hWnd));

	::SetClassLongPtr(m_hWnd, GCLP_HCURSOR, NULL);

	m_pDirectoryWatcher = new CDirectoryWatcher(m_hWnd);

	// determine the monitor rectangle and client rectangle
	CSettingsProvider& sp = CSettingsProvider::This();
	m_nMonitor = sp.DisplayMonitor();
	m_monitorRect = CMultiMonitorSupport::GetMonitorRect(m_nMonitor);
	// move to correct monitor - but no redraw as Windows does not like that this early
	::SetWindowPos(m_hWnd, HWND_TOP, m_monitorRect.left, m_monitorRect.top, m_monitorRect.Width(), m_monitorRect.Height(),
		SWP_NOZORDER | SWP_NOCOPYBITS | SWP_NOACTIVATE | SWP_NOREDRAW);
	HelpersGUI::SetScreenScaling(HelpersGUI::GetScalingOfWindow(m_hWnd)); // the monitor can have another scaling than the main monitor
	m_clientRect = m_bFullScreenMode ? m_monitorRect : CMultiMonitorSupport::GetDefaultClientRectInWindowMode();

	// Create the bar at the top of the window that is shown when editing the image. Must be the first panel to get mouse clicks before the modal panels.
	m_pThumbnailPanelCtl = new CThumbnailPanelCtl(this);
	m_pPanelMgr->AddPanelController(m_pThumbnailPanelCtl);
	m_pModeBarCtl = new CModeBarCtl(this);
	m_pPanelMgr->AddPanelController(m_pModeBarCtl);
	m_pPanelMgr->AddPanelController(m_pModeBarCtl->GetFooterCtl());

	// The toolbar and other panels are positioned relative to the bottom of the window
	m_pBottomAnchor = new CBottomAnchorPanel(m_hWnd);

	// Create the panel to adjust the image at the right side of the window
	m_pAdjustPanelCtl = new CAdjustPanelCtl(this, m_pImageProcParams, &m_bLDC, &m_bAutoContrast);
	m_pPanelMgr->AddPanelController(m_pAdjustPanelCtl);

	// Create EXIF display panel
	m_pEXIFDisplayCtl = new CEXIFDisplayCtl(this);
	m_pPanelMgr->AddPanelController(m_pEXIFDisplayCtl);


	// Create rotation panel

	// Create perspective correction panel
	m_pTiltCorrectionPanelCtl = new CTiltCorrectionPanelCtl(this);
	m_pPanelMgr->AddPanelController(m_pTiltCorrectionPanelCtl);

	// Create annotation panel
	m_pAnnotationPanelCtl = new CAnnotationPanelCtl(this, m_pBottomAnchor);
	m_pPanelMgr->AddPanelController(m_pAnnotationPanelCtl);

	// Create panel to crop, straighten and rotate the image
	m_pCropPanelCtl = new CCropPanelCtl(this);
	m_pPanelMgr->AddPanelController(m_pCropPanelCtl);

	// Create navigation panel
	HelpersGUI::DisableInputMethod(m_hWnd); // there is no text input in this window but letters can be shortcuts
	m_pSlideshowPanelCtl = new CSlideshowPanelCtl(this, m_pBottomAnchor);
	m_pPanelMgr->AddPanelController(m_pSlideshowPanelCtl);
	m_pPanelMgr->AddPanelController(new CStartSettingsPanelCtl(this)); // before the start panel, which uses all double clicks
	m_pPanelMgr->AddPanelController(new CStartPanelCtl(this));
	m_pPreviousArrowCtl = new CSideArrowCtl(this, false);
	m_pPanelMgr->AddPanelController(m_pPreviousArrowCtl);
	m_pNextArrowCtl = new CSideArrowCtl(this, true);
	m_pPanelMgr->AddPanelController(m_pNextArrowCtl);

	m_pNavPanelCtl = new CNavigationPanelCtl(this, m_pBottomAnchor, &m_bFullScreenMode);
	m_pPanelMgr->AddPanelController(m_pNavPanelCtl);

	// Create window button panel (on top, right)
	m_pWndButtonPanelCtl = new CWndButtonPanelCtl(this, m_pBottomAnchor);
	m_pPanelMgr->AddPanelController(m_pWndButtonPanelCtl);

	// Create info button panel (on top, left)
	m_pInfoButtonPanelCtl = new CInfoButtonPanelCtl(this, m_pBottomAnchor);
	m_pPanelMgr->AddPanelController(m_pInfoButtonPanelCtl);

	// Create zoom navigator
	m_pZoomNavigatorCtl = new CZoomNavigatorCtl(this, m_pBottomAnchor, m_pNavPanelCtl->GetPanel());

	// set icons (for toolbar)
	HICON hIcon = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), 
		IMAGE_ICON, ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED);
	SetIcon(hIcon, TRUE);
	HICON hIconSmall = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), 
		IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED);
	SetIcon(hIconSmall, FALSE);

	// turn on/off mouse coursor
	m_bMouseOn = !m_bFullScreenMode;
	::ShowCursor(m_bMouseOn);

	// intitialize list of files to show with startup file (and folder)
	m_pFileList = new CFileList(m_sStartupFile, *m_pDirectoryWatcher,
		sp.Sorting(), sp.IsSortedAscending(), m_hWnd);

	// create thread pool for processing requests on multiple CPU cores
	CProcessingThreadPool::This().CreateThreadPoolThreads();

	// create JPEG provider and request first image - do no processing yet if not in fullscreen mode (as we do not know the size yet)
	m_pJPEGProvider = new CJPEGProvider(m_hWnd, NUM_THREADS, READ_AHEAD_BUFFERS);	
	m_pJPEGProvider->SetWaitHandler(&OnWaitForImage, this);
	CProcessParams startupParams = CreateProcessParams(!m_bFullScreenMode);
	ShowPreviewWhileLoading(startupParams, true);
	m_pCurrentImage = m_pJPEGProvider->RequestImage(m_pFileList, CJPEGProvider::FORWARD,
		m_pFileList->Current(), 0, startupParams, m_bOutOfMemoryLastImage, m_bExceptionErrorLastImage);
	if (m_pCurrentImage != NULL && m_pCurrentImage->IsAnimation()) {
		StartAnimation();
	}
	m_nLastLoadError = GetLoadErrorAfterOpenFile();
	AfterNewImageLoaded(true, true, false); // synchronize to per image parameters

	if (!m_bFullScreenMode) {
		// Window mode, set correct window size
		if (!IsWindowVisible()) {
			SetDefaultWindowPos();
		} else if (m_bShownWhileLoading) {
			AdjustWindowToImage(false);
		}
	} else {
		PrefetchDIB(m_monitorRect);
		SetWindowLong(GWL_STYLE, WS_VISIBLE);
		SetWindowPos(HWND_TOP, &m_monitorRect, SWP_NOZORDER);
		SetWindowPos(NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOCOPYBITS | SWP_FRAMECHANGED);
	}

	if (CSettingsProvider::This().WindowAlwaysOnTopOnStartup()) {
		// if set by default for startup ... it is false by default, toggle = true
		ToggleAlwaysOnTop();
	}

	m_bLockPaint = false;

	this->Invalidate(FALSE);

	this->DragAcceptFiles();

	::SetTimer(m_hWnd, UPDATE_TIMER_EVENT_ID, 3000, NULL); // does not delay the first image

	return TRUE;
}

void CMainDlg::SetDefaultWindowPos() {
	this->SetWindowLongW(GWL_STYLE, this->GetWindowLongW(GWL_STYLE) | WS_OVERLAPPEDWINDOW | WS_VISIBLE);
	if (!IsAdjustWindowToImage()) {
		CRect windowRect = CMultiMonitorSupport::GetDefaultWindowRect();
		this->SetWindowPos(HWND_TOP, windowRect.left, windowRect.top, windowRect.Width(), windowRect.Height(), SWP_NOZORDER | SWP_NOCOPYBITS);
	} else {
		AdjustWindowToImage(true);
	}
	if (CSettingsProvider::This().DefaultMaximized()) {
		this->ShowWindow(SW_MAXIMIZE);
	}
}

// Loading takes longer than usual: shows this and keeps the window alive. No commands are executed while waiting.
void CMainDlg::OnWaitForImage(void* pContext, HANDLE hFinished) {
	((CMainDlg*)pContext)->WaitForImage(hFinished);
}

void CMainDlg::WaitForImage(HANDLE hFinished) {
	bool bShowHint = !m_bIsAnimationPlaying && !m_bMovieMode && !IsIconic();
	bool bAtStartup = !IsWindowVisible();
	bool bOldLockPaint = m_bLockPaint;
	m_bLoading = true;
	if (bShowHint) {
		if (bAtStartup) {
			m_bShownWhileLoading = true;
			if (m_bFullScreenMode) {
				SetWindowLong(GWL_STYLE, WS_VISIBLE);
				SetWindowPos(HWND_TOP, &m_monitorRect, SWP_NOZORDER | SWP_NOCOPYBITS | SWP_FRAMECHANGED);
			} else {
				SetDefaultWindowPos();
			}
			this->Invalidate(FALSE);
		}
		LPCTSTR sFileName = CurrentFileName(true);
		if (sFileName != NULL) this->SetWindowText(CString(sFileName) + _T(" - ") + SWIFTPIC_TITLE);
		m_bLockPaint = false;
		if (bAtStartup) {
			this->UpdateWindow(); // also paints the hint
		} else {
			CClientDC dc(m_hWnd);
			PaintLoadingHint(dc, true);
		}
	}
	const int WAIT_MS = 50;
	for (int nTime = WAIT_MS; ::WaitForSingleObject(hFinished, WAIT_MS) == WAIT_TIMEOUT; nTime += WAIT_MS) {
		// Handles the messages sent by Windows, else it shows the window as not responding. Clicks and keys remain in the queue.
		MSG msg;
		::PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE);
		if (!bShowHint) continue;
		// The previous image or the preview stays visible, only paint when nothing is left of it
		CRect clientRect, updateRect;
		this->GetClientRect(&clientRect);
		if (this->GetUpdateRect(&updateRect, FALSE) && updateRect == clientRect) {
			this->UpdateWindow();
		} else if (nTime % (LOADING_STEP_MS / 2) == 0) {
			CClientDC dc(m_hWnd);
			PaintLoadingHint(dc, false);
		}
	}
	m_bLoading = false;
	m_bLockPaint = bOldLockPaint;
	if (bShowHint) this->Invalidate(FALSE);
}

void CMainDlg::PaintLoadingHint(CDC& dc, bool bBackground) {
	const UITheme::Palette& colors = UITheme::Colors();
	CString sText(CNLS::GetString(_T("Loading")));
	int nDots = (::GetTickCount() / LOADING_STEP_MS) % 4;
	int nSavedDC = dc.SaveDC();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CRect textRect(0, 0, 0, 0);
	dc.DrawText(sText + _T("..."), -1, &textRect, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
	CPoint ptCenter = m_clientRect.CenterPoint();
	textRect.OffsetRect(ptCenter.x - textRect.Width() / 2, ptCenter.y - textRect.Height() / 2);
	if (bBackground) {
		CRect rect(textRect);
		rect.InflateRect(HelpersGUI::ScaleToScreen(18), HelpersGUI::ScaleToScreen(10));
		UITheme::FillRoundRect(dc, rect, rect.Height() * 0.5f, colors.Panel, colors.Border);
	}
	dc.SetTextColor(colors.Text);
	dc.SetBkColor(colors.Panel);
	dc.ExtTextOut(textRect.left, textRect.top, ETO_OPAQUE | ETO_CLIPPED, &textRect, sText + CString(_T('.'), nDots), sText.GetLength() + nDots, NULL);
	dc.RestoreDC(nSavedDC);
}

void CMainDlg::ShowPreviewWhileLoading(const CProcessParams& processParams, bool bAtStartup) {
	if (m_bMovieMode || m_bIsAnimationPlaying || m_bKeepParams || IsEditLayout() || m_dZoom > 0 || m_pCurrentImage != NULL ||
		(bAtStartup && m_bFullScreenMode) || !m_pJPEGProvider->StartLoading(m_pFileList->Current(), processParams)) {
		return;
	}
	CProcessParams previewParams(processParams);
	if (IsAdjustWindowToImage()) {
		CSize maxClientSize = Helpers::GetMaxClientSize(m_hWnd);
		previewParams.TargetWidth = maxClientSize.cx;
		previewParams.TargetHeight = maxClientSize.cy;
	}
	CJPEGImage* pPreview = CImageLoadThread::LoadPreview(m_pFileList->Current(), previewParams);
	if (pPreview == NULL) {
		return;
	}
	// No messages are processed while the preview is the current image, therefore nothing else than painting can use it
	bool bOldLockPaint = m_bLockPaint;
	int nOldRotation = m_nRotation;
	int nOldRotationLoaded = m_nRotationLoaded;
	double dOldZoom = m_dZoom;
	m_pCurrentImage = pPreview;
	m_nRotation = m_nRotationLoaded = pPreview->GetInitialRotation();
	if (bAtStartup) {
		SetDefaultWindowPos();
	} else {
		AdjustWindowToImage(false);
	}
	m_bLockPaint = false;
	UpdateWindowTitle();
	this->Invalidate(FALSE);
	this->UpdateWindow();
	m_pCurrentImage = NULL;
	m_nRotation = nOldRotation;
	m_nRotationLoaded = nOldRotationLoaded;
	m_dZoom = dOldZoom; // set when painting
	m_bLockPaint = bOldLockPaint;
	delete pPreview;
}

namespace {
	// Paints to memory and copies the result to the screen when destroyed, or paints directly to the screen if not enabled
	class CBackBuffer {
	public:
		CBackBuffer(CPaintDC& paintDC, HWND hWnd, bool bEnabled) : m_paintDC(paintDC), m_hOldBitmap(NULL) {
			CRect rect;
			::GetClientRect(hWnd, &rect);
			if (bEnabled && !rect.IsRectEmpty() && m_bitmap.CreateCompatibleBitmap(paintDC, rect.Width(), rect.Height()) != NULL) {
				m_memDC.CreateCompatibleDC(paintDC);
				m_hOldBitmap = m_memDC.SelectBitmap(m_bitmap);
			}
		}
		~CBackBuffer() {
			if (m_hOldBitmap != NULL) {
				CRect rect(m_paintDC.m_ps.rcPaint);
				m_memDC.SelectClipRgn(NULL);
				m_paintDC.BitBlt(rect.left, rect.top, rect.Width(), rect.Height(), m_memDC, rect.left, rect.top, SRCCOPY);
				m_memDC.SelectBitmap(m_hOldBitmap);
			}
		}
		CDC& GetDC() { return (m_hOldBitmap != NULL) ? m_memDC : m_paintDC; }
	private:
		CPaintDC& m_paintDC;
		CBitmap m_bitmap; // deleted after the DC
		CDC m_memDC;
		HBITMAP m_hOldBitmap;
	};
}

LRESULT CMainDlg::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
{
	if (m_bLockPaint) {
		return 0;
	}

	// Docked panels are hidden and shown again with the modal panels, slideshows and images that cannot be loaded
	if (GetAreaWithoutDockedPanels() != m_clientRect) {
		UpdateLayout();
	}

	CPaintDC paintDC(m_hWnd);
	// Tooltips and messages lie over the image, they would flash with each frame of an animation when painting directly to the screen
	CBackBuffer backBuffer(paintDC, m_hWnd, m_bIsAnimationPlaying || m_lens.IsTriggered() || m_bInZooming || m_bShowZoomFactor || m_bBufferPaint || IsInfoLineShown());
	CDC& dc = backBuffer.GetDC();
	m_dRealizedZoom = 1.0;

	UpdateClientRect();
	CRect stripRect; // bar at the bottom of the window, empty while editing
	this->GetClientRect(&stripRect);
	stripRect.right = m_clientRect.right;
	stripRect.top = m_clientRect.bottom;
	CRect imageProcessingArea = m_pBottomAnchor->PanelRect();
	CRectF visRectZoomNavigator(0.0f, 0.0f, 1.0f, 1.0f);
	CBackgroundImage backgroundZoomNavigator;
	CBrush backBrush;
	backBrush.CreateSolidBrush(CSettingsProvider::This().ColorBackground());

#ifdef DEBUG
	CString a; a.Format(_T("client rect w/h pix: %d %d = %d\n"), m_clientRect.Width(), m_clientRect.Height(), m_clientRect.Width() * m_clientRect.Height());
	//::OutputDebugString(a);
#endif

	std::list<CRect> excludedClippingRects;

	// Panels are handled over memory DCs to eliminate flickering
	CPaintMemDCMgr memDCMgr(dc, CRect(paintDC.m_ps.rcPaint));

	if (m_pCurrentImage == NULL) {
		m_pPanelMgr->OnPrePaint(dc);
		m_pPanelMgr->PrepareMemDCMgr(memDCMgr, excludedClippingRects, false);
		memDCMgr.ExcludeFromClippingRegion(dc, excludedClippingRects);
		if (!stripRect.IsRectEmpty()) UITheme::DrawPanelBackground(dc, stripRect, UITheme::Shape_DockedBottom);
		dc.FillRect(&m_clientRect, backBrush);
	} else {
		// do this as very first - may changes size of image
		m_pCurrentImage->VerifyRotation(CRotationParams(m_pCurrentImage->GetRotationParams(), m_nRotation));

		// Find out zoom multiplier if not yet known
		if (m_dZoomMult < 0.0) {
			m_dZoomMult = GetZoomMultiplier(m_pCurrentImage, m_clientRect);
		}

		// find out the new vitual image size and the size of the bitmap to request
		CSize newSize = Helpers::GetVirtualImageSize(m_pCurrentImage->FullSize(),
			m_clientRect.Size(), IsAdjustWindowToImage() ? Helpers::ZM_FitToScreenNoZoom : 
			   (m_isUserFitToScreen ? Helpers::ZM_FitToScreen : GetAutoZoomMode()), m_dZoom);
		m_virtualImageSize = newSize;
		m_dRealizedZoom = (double)newSize.cx / m_pCurrentImage->FullSize().cx;
		CPoint unlimitedOffsets = m_offsets;
		m_offsets = Helpers::LimitOffsets(m_offsets, m_clientRect.Size(), newSize);
		m_DIBOffsets = m_bZoomMode ? (unlimitedOffsets - m_offsets) : CPoint(0, 0);

		// Clip to client rectangle and request the DIB
		CSize clippedSize(min(m_clientRect.Width(), newSize.cx), min(m_clientRect.Height(), newSize.cy));
		CPoint offsetsInImage = m_pCurrentImage->ConvertOffset(newSize, clippedSize, m_offsets);

		// a setting and no edit, also for images that were loaded before it was changed
		m_pImageProcParams->Sharpen = CSettingsProvider::This().Sharpen();

		void* pDIBData;
		if (m_pTiltCorrectionPanelCtl->IsVisible()) {
			pDIBData = m_pTiltCorrectionPanelCtl->GetDIBForPreview(newSize, clippedSize, offsetsInImage, 
				*m_pImageProcParams, CreateProcessingFlags(false, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, false, m_bLandscapeMode));
		} else {
			if (m_pCropPanelCtl->NeedsRotatedDIB()) {
				pDIBData = m_pCurrentImage->GetDIBRotated(newSize, clippedSize, offsetsInImage, *m_pImageProcParams,
					CreateProcessingFlags(false, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, false, m_bLandscapeMode), m_pCropPanelCtl->GetAngleInRad(), false);
			} else {
				if (m_bShowOriginal) {
					// while the button to compare is pressed
					pDIBData = m_pCurrentImage->GetDIB(newSize, clippedSize, offsetsInImage, GetNoProcessingParams(), CreateProcessingFlags(m_bHQResampling, false, false, false, false, false));
				} else pDIBData = m_pCurrentImage->GetDIB(newSize, clippedSize, offsetsInImage, 
					*m_pImageProcParams, 
					CreateProcessingFlags(m_bHQResampling && !m_bTemporaryLowQ && !m_bZoomMode, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, false, m_bLandscapeMode));
			}
			if (m_pAnnotationPanelCtl->IsVisible() || m_pCropPanelCtl->IsVisible()) {
				CPoint dibStart(m_clientRect.left + (m_clientRect.Width() - clippedSize.cx) / 2 + m_DIBOffsets.x, m_clientRect.top + (m_clientRect.Height() - clippedSize.cy) / 2 + m_DIBOffsets.y);
				if (m_pCropPanelCtl->IsVisible()) {
					pDIBData = m_pCropPanelCtl->GetDIBWithFrame(pDIBData, newSize, clippedSize, offsetsInImage, dibStart);
				} else {
					pDIBData = m_pAnnotationPanelCtl->GetDIBWithAnnotations(pDIBData, newSize, clippedSize, offsetsInImage, dibStart);
				}
			}
		}

		// Zoom navigator - check if visible and create exclusion rectangle
		if (m_pZoomNavigatorCtl->IsVisible()) {
			visRectZoomNavigator = m_pZoomNavigatorCtl->GetVisibleRect(newSize, clippedSize, offsetsInImage);
			excludedClippingRects.push_back(m_pZoomNavigatorCtl->PanelRect());
		}

		m_pPanelMgr->OnPrePaint(dc);
		m_pPanelMgr->PrepareMemDCMgr(memDCMgr, excludedClippingRects);
		memDCMgr.ExcludeFromClippingRegion(dc, excludedClippingRects);
		if (!stripRect.IsRectEmpty()) UITheme::DrawPanelBackground(dc, stripRect, UITheme::Shape_DockedBottom);

		// Paint the DIB
		if (pDIBData != NULL) {
			BITMAPINFO bmInfo{ 0 };
			CPoint ptDIBStart = HelpersGUI::DrawDIB32bppWithBlackBorders(dc, bmInfo, pDIBData, backBrush, m_clientRect, clippedSize, m_DIBOffsets);
			backgroundZoomNavigator.pDIB = pDIBData;
			backgroundZoomNavigator.Info = bmInfo;
			backgroundZoomNavigator.Size = clippedSize;
			backgroundZoomNavigator.Start = ptDIBStart;
			// The DIB is also blitted into the memory DCs of the panels
			memDCMgr.BlitImageToMemDC(pDIBData, &bmInfo, ptDIBStart, m_pNavPanelCtl->CurrentBlendingFactor());
		}
		if (m_bZoomMode) m_offsets = unlimitedOffsets;
	}

	// Restore the old clipping region by adding the excluded rectangles again
	memDCMgr.IncludeIntoClippingRegion(dc, excludedClippingRects);

	// paint zoom navigator
	CTrapezoid trapezoid = m_pTiltCorrectionPanelCtl->IsVisible() ? m_pTiltCorrectionPanelCtl->GetCurrentTrapezoid(CZoomNavigator::GetNavigatorRect(m_pCurrentImage, m_pBottomAnchor->PanelRect(), m_pNavPanelCtl->PanelRect()).Size()) : CTrapezoid();
	m_pZoomNavigatorCtl->OnPaint(dc, visRectZoomNavigator, m_pImageProcParams,
		CreateProcessingFlags(!m_pTiltCorrectionPanelCtl->IsVisible(), m_bAutoContrast, false, m_bLDC, false, m_bLandscapeMode), 
		0.0, 
		m_pTiltCorrectionPanelCtl->IsVisible() ? &trapezoid : NULL, backgroundZoomNavigator, backBrush);

	dc.SetBkMode(TRANSPARENT);

	// Display errors and warnings
	DisplayErrors(m_pCurrentImage, m_clientRect, dc);

	// Now blit the memory DCs of the panels to the screen
	memDCMgr.PaintMemDCToScreen();

	// Show timing info if requested
	if (SHOW_TIMING_INFO && m_pCurrentImage != NULL) {
		TCHAR buff[256];
		_stprintf_s(buff, 256, _T("Loading: %.2f ms, Last op: %.2f ms, Last resize: %s, Last sharpen: %.2f ms"), m_pCurrentImage->GetLoadTickCount(), 
			m_pCurrentImage->LastOpTickCount(), CBasicProcessing::TimingInfo(), m_pCurrentImage->GetUnsharpMaskTickCount());
		dc.SetTextColor(RGB(255, 255, 255));
		dc.SetBkMode(OPAQUE);
		dc.TextOut(5, 5, buff);
		dc.SetBkMode(TRANSPARENT);
	}

	// Show current zoom factor
	if (m_bInZooming || m_bShowZoomFactor) {
		TCHAR buff[32];
		_stprintf_s(buff, 32, _T("%d %%"), int(m_dZoom*100 + 0.5));
		// a label with round ends in the colors of the bar, its size and place are always the same
		const UITheme::Palette& colors = UITheme::Colors();
		CRect zoomRect = GetZoomTextRect();
		UITheme::FillRoundRect(dc, zoomRect, zoomRect.Height() * 0.5f, colors.Panel, colors.Border);
		int nSavedZoomDC = dc.SaveDC();
		HelpersGUI::SelectDefaultGUIFont(dc);
		LOGFONT logFont;
		CFontHandle(dc.GetCurrentFont()).GetLogFont(&logFont);
		logFont.lfWeight = FW_SEMIBOLD;
		CFont zoomFont;
		zoomFont.CreateFontIndirect(&logFont);
		dc.SelectFont(zoomFont);
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(colors.Text);
		dc.DrawText(buff, -1, &zoomRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		dc.RestoreDC(nSavedZoomDC);
	}

	// let crop controller and panels paint its stuff, the selection can be larger than the area showing the image
	int nSavedDC = dc.SaveDC();
	dc.IntersectClipRect(&m_clientRect);
	m_pCropCtl->OnPaint(dc);
	dc.RestoreDC(nSavedDC);
	m_pPanelMgr->OnPostPaint(dc);
	PaintLens(dc);
	m_pAnnotationPanelCtl->PaintCaret(dc);
	PaintInfoLine(dc);
	PaintToast(dc);
	if (m_bLoading) PaintLoadingHint(dc, true);

	SetCursorForMoveSection();

	if (m_pCurrentImage != NULL && m_pCurrentImage->FullSize() != m_titleImageSize) {
		UpdateWindowTitle(); // cropped, resized or rotated
	}
	return 0;
}

bool CMainDlg::CanShowLens() {
	return m_pCurrentImage != NULL && !m_bMovieMode && !m_bIsAnimationPlaying && !m_pCurrentImage->IsAnimation() &&
		m_pCurrentImage->FullSize() == m_pCurrentImage->OrigSize() && !m_bZoomMode && !m_bDragging && !m_bShowOriginal && !m_bInTrackPopupMenu && !m_pCropCtl->IsCropping() && !m_pPanelMgr->IsModalPanelShown() &&
		!m_pCropPanelCtl->IsStarted() && !m_pAnnotationPanelCtl->IsVisible() && !m_pAdjustPanelCtl->IsOpen();
}

CRect CMainDlg::GetImageRectOnScreen() {
	if (m_pCurrentImage == NULL || m_virtualImageSize.cx <= 0 || m_virtualImageSize.cy <= 0) {
		return CRect(0, 0, 0, 0);
	}
	CSize clippedSize(min(m_clientRect.Width(), m_virtualImageSize.cx), min(m_clientRect.Height(), m_virtualImageSize.cy));
	CPoint offsetsInImage = CJPEGImage::ConvertOffset(m_virtualImageSize, clippedSize, m_offsets);
	return CRect(CPoint(m_clientRect.left + (m_clientRect.Width() - clippedSize.cx) / 2 - offsetsInImage.x,
		m_clientRect.top + (m_clientRect.Height() - clippedSize.cy) / 2 - offsetsInImage.y), m_virtualImageSize);
}

void CMainDlg::PressLens(CMagnifierLens::ETrigger eTrigger, bool bPressed) {
	if (m_lens.IsTriggeredBy(eTrigger) == bPressed) {
		return; // also when a pressed key is repeated
	}
	if (bPressed) {
		if (!CanShowLens()) {
			return;
		}
		if (eTrigger == CMagnifierLens::Trigger_Key) {
			CPoint mousePos;
			::GetCursorPos(&mousePos);
			this->ScreenToClient(&mousePos);
			m_nMouseX = mousePos.x;
			m_nMouseY = mousePos.y;
		}
	}
	m_lens.SetTrigger(eTrigger, bPressed);
	UpdateLens();
	if (!m_lens.IsTriggered()) {
		::SetCursor(::LoadCursor(NULL, IDC_ARROW));
	}
}

void CMainDlg::ReleaseLens() {
	::KillTimer(m_hWnd, LENS_TIMER_EVENT_ID);
	m_bClickOnImage = false;
	PressLens(CMagnifierLens::Trigger_Mouse, false);
	PressLens(CMagnifierLens::Trigger_Key, false);
}

void CMainDlg::UpdateLens() {
	CRect dirtyRect = m_lens.PaintedRect();
	if (m_lens.IsTriggered()) {
		m_lens.SetCenter(CPoint(m_nMouseX, m_nMouseY));
		dirtyRect.UnionRect(CRect(dirtyRect), m_lens.BoundingRect(m_clientRect));
	}
	if (!dirtyRect.IsRectEmpty()) {
		this->InvalidateRect(&dirtyRect, FALSE);
	}
}

void CMainDlg::PaintLens(CDC& dc) {
	m_lens.ClearPaintedRect();
	if (!m_lens.IsTriggered() || !CanShowLens()) {
		return;
	}
	CRect imageRect = GetImageRectOnScreen();
	CRect visibleRect;
	visibleRect.IntersectRect(imageRect, m_clientRect);
	if (!visibleRect.PtInRect(m_lens.Center())) {
		return; // the mouse is beside the image or on a panel
	}
	m_lens.Paint(dc, *m_pCurrentImage, m_clientRect, imageRect, *m_pImageProcParams,
		CreateProcessingFlags(m_bHQResampling && !m_bTemporaryLowQ && !m_bZoomMode, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, false, m_bLandscapeMode),
		CSettingsProvider::This().ColorBackground());
}

void CMainDlg::ShowToast(LPCTSTR sText) {
	m_sToast = sText;
	::KillTimer(this->m_hWnd, TOAST_TIMER_EVENT_ID);
	::SetTimer(this->m_hWnd, TOAST_TIMER_EVENT_ID, TOAST_TIMEOUT, NULL);
	this->Invalidate(FALSE);
}

bool CMainDlg::ShowCopyToast(DWORD nSequenceNumberBefore, bool bSelection) {
	bool bCopied = ::GetClipboardSequenceNumber() != nSequenceNumberBefore && ::IsClipboardFormatAvailable(CF_DIB);
	ShowToast(!bCopied ? CNLS::GetString(_T("The image could not be copied to the clipboard")) :
		bSelection ? CNLS::GetString(_T("The selected area was copied to the clipboard as shown")) :
		CNLS::GetString(_T("The image was copied to the clipboard as shown")));
	return bCopied;
}

void CMainDlg::PaintToast(CDC& dc) {
	if (m_sToast.IsEmpty()) {
		return;
	}
	const UITheme::Palette& colors = UITheme::Colors();
	int nPaddingX = HelpersGUI::ScaleToScreen(16), nPaddingY = HelpersGUI::ScaleToScreen(9), nMargin = HelpersGUI::ScaleToScreen(8);
	int nSavedDC = dc.SaveDC();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CRect textRect(0, 0, max(1, m_clientRect.Width() - 2 * (nPaddingX + nMargin)), 0);
	dc.DrawText(m_sToast, -1, &textRect, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
	// above the place of the tool bar
	int nWidth = textRect.Width() + 2 * nPaddingX, nHeight = textRect.Height() + 2 * nPaddingY;
	int nLeft = m_clientRect.left + (m_clientRect.Width() - nWidth) / 2;
	int nTop = max(m_clientRect.top + nMargin, m_clientRect.bottom - HelpersGUI::ScaleToScreen(IsBottomBarShown() ? 20 : 84) - nHeight);
	CRect rect(nLeft, nTop, nLeft + nWidth, nTop + nHeight);
	UITheme::FillRoundRect(dc, rect, (float)HelpersGUI::ScaleToScreen(8), colors.Text, colors.Text);
	rect.DeflateRect(nPaddingX, nPaddingY);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(colors.Panel);
	dc.DrawText(m_sToast, -1, &rect, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
	dc.RestoreDC(nSavedDC);
}

bool CMainDlg::IsInfoLineShown() {
	return m_bFullScreenMode && m_pCurrentImage != NULL && CSettingsProvider::This().ShowInfoLine() && !IsEditLayout();
}

// Position in the folder, file name and shooting data in the upper left corner. Only the name is shortened if there is not enough space.
void CMainDlg::PaintInfoLine(CDC& dc) {
	LPCTSTR sFileName = CurrentFileName(true);
	if (!IsInfoLineShown() || sFileName == NULL) {
		return;
	}
	CString sPosition, sName(sFileName), sFigures;
	if (!m_pCurrentImage->IsClipboardImage()) {
		sPosition.Format(_T("%d / %d  \x00B7  "), m_pFileList->CurrentIndex() + 1, m_pFileList->Size());
		sName += Helpers::GetMultiframeIndex(m_pCurrentImage);
		CString sISO(CNLS::GetString(_T("ISO")));
		for (const auto& figure : CEXIFDisplayCtl::GetFigures(m_pCurrentImage)) {
			sFigures += _T("  \x00B7  ") + ((figure.second == sISO) ? _T("ISO ") + figure.first : figure.first);
		}
	}
	int nPadding = HelpersGUI::ScaleToScreen(11), nMargin = HelpersGUI::ScaleToScreen(14);
	int nSavedDC = dc.SaveDC();
	HelpersGUI::SelectDefaultGUIFont(dc);
	CSize position(0, 0), name(0, 0), figures(0, 0);
	dc.GetTextExtent(sPosition, sPosition.GetLength(), &position);
	dc.GetTextExtent(sName, sName.GetLength(), &name);
	dc.GetTextExtent(sFigures, sFigures.GetLength(), &figures);
	int nNameWidth = max(0, min((int)name.cx, m_clientRect.Width() - 2 * (nMargin + nPadding) - (int)(position.cx + figures.cx)));
	CRect rect(CPoint(m_clientRect.left + nMargin, m_clientRect.top + nMargin), CSize(position.cx + nNameWidth + figures.cx + 2 * nPadding, name.cy + HelpersGUI::ScaleToScreen(12)));
	// the same colors in both themes, readable over all images
	UITheme::FillRoundRect(dc, rect, (float)HelpersGUI::ScaleToScreen(7), RGB(31, 36, 34), RGB(31, 36, 34), 0.75);
	const UINT FLAGS = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
	dc.SetBkMode(TRANSPARENT);
	rect.left += nPadding;
	dc.SetTextColor(RGB(200, 208, 204));
	dc.DrawText(sPosition, -1, &rect, FLAGS | DT_NOCLIP);
	rect.left += position.cx;
	CRect nameRect(rect.left, rect.top, rect.left + nNameWidth, rect.bottom);
	dc.SetTextColor(RGB(238, 242, 240));
	dc.DrawText(sName, -1, &nameRect, FLAGS | DT_END_ELLIPSIS);
	rect.left += nNameWidth;
	dc.SetTextColor(RGB(200, 208, 204));
	dc.DrawText(sFigures, -1, &rect, FLAGS | DT_NOCLIP);
	dc.RestoreDC(nSavedDC);
}

void CMainDlg::PaintToDC(CDC& dc) {
	COLORREF backColor = CSettingsProvider::This().ColorBackground();
	if (backColor == 0)
		backColor = RGB(0, 0, 1); // these f**ing nVidia drivers have a bug when blending pure black
	CBrush backBrush;
	backBrush.CreateSolidBrush(backColor);
	m_dRealizedZoom = 1.0;

	CJPEGImage* pCurrentImage = GetCurrentImage();
	if (pCurrentImage == NULL) {
		dc.FillRect(&m_clientRect, backBrush);
	} else {
		// do this as very first - may changes size of image
		pCurrentImage->VerifyRotation(CRotationParams(pCurrentImage->GetRotationParams(), GetRotation()));

		// find out the new virtual image size and the size of the bitmap to request
		double dZoom = m_dZoom;
		CSize newSize = Helpers::GetVirtualImageSize(pCurrentImage->OrigSize(), m_clientRect.Size(), GetAutoZoomMode(), dZoom);
		CPoint offsets = Helpers::LimitOffsets(GetOffsets(), m_clientRect.Size(), newSize);
		m_dRealizedZoom = (double)newSize.cx / m_pCurrentImage->OrigSize().cx;

		// Clip to client rectangle and request the DIB
		CSize clippedSize(min(m_clientRect.Width(), newSize.cx), min(m_clientRect.Height(), newSize.cy));
		CPoint offsetsInImage = pCurrentImage->ConvertOffset(newSize, clippedSize, offsets);

		void* pDIBData = pCurrentImage->GetDIB(newSize, clippedSize, offsetsInImage, 
				*GetImageProcessingParams(),
				CreateDefaultProcessingFlags());
		if (pDIBData != NULL) {
			BITMAPINFO bmInfo{ 0 };
			CPoint ptDIBStart = HelpersGUI::DrawDIB32bppWithBlackBorders(dc, bmInfo, pDIBData, backBrush, m_clientRect, clippedSize, CPoint(0, 0));
		}

		CRect imageProcessingArea = m_pBottomAnchor->PanelRect();

		if (m_pEXIFDisplayCtl->IsVisible()) {
			m_pEXIFDisplayCtl->OnPrePaintMainDlg(dc);
			m_pEXIFDisplayCtl->OnPaintPanel(dc, CPoint(0, 0));
		}

		dc.SetBkMode(TRANSPARENT);
		DisplayErrors(pCurrentImage, m_clientRect, dc);
	}
}

void CMainDlg::BlendBlackRect(CDC & targetDC, CPanel& panel, float fBlendFactor) {
	int nW = panel.PanelRect().Width(), nH = panel.PanelRect().Height();
	CDC memDCPanel;
	memDCPanel.CreateCompatibleDC(targetDC);
	CBitmap bitmapPanel;
	bitmapPanel.CreateCompatibleBitmap(targetDC, nW, nH);
	memDCPanel.SelectBitmap(bitmapPanel);
	memDCPanel.FillSolidRect(0, 0, nW, nH, RGB(0, 0, 1)); // nVidia workaround: blending pure black has a bug
	
	BLENDFUNCTION blendFunc{ 0 };
	blendFunc.BlendOp = AC_SRC_OVER;
	blendFunc.SourceConstantAlpha = (unsigned char)(fBlendFactor*255 + 0.5f);
	blendFunc.AlphaFormat = 0;
	targetDC.AlphaBlend(panel.PanelRect().left, panel.PanelRect().top, nW, nH, memDCPanel, 0, 0, nW, nH, blendFunc);
}

void CMainDlg::DisplayErrors(CJPEGImage* pCurrentImage, const CRect& clientRect, CDC& dc) {
	dc.SetTextColor(GetErrorTextColor());
	HelpersGUI::SelectDefaultGUIFont(dc);
	if (IsStartPage()) {
		// at the height of the button for the settings
		LOGFONT logFont;
		CFontHandle(dc.GetCurrentFont()).GetLogFont(&logFont);
		logFont.lfHeight = logFont.lfHeight * 5 / 6;
		CFont font;
		font.CreateFontIndirect(&logFont);
		HFONT hOldFont = dc.SelectFont(font);
		COLORREF backColor = CSettingsProvider::This().ColorBackground(), textColor = GetErrorTextColor();
		dc.SetTextColor(RGB((GetRValue(backColor) + 2 * GetRValue(textColor)) / 3, (GetGValue(backColor) + 2 * GetGValue(textColor)) / 3, (GetBValue(backColor) + 2 * GetBValue(textColor)) / 3));
		dc.SetBkMode(TRANSPARENT);
		CRect rectText(clientRect.left + HelpersGUI::ScaleToScreen(20), clientRect.bottom - HelpersGUI::ScaleToScreen(48), clientRect.right, clientRect.bottom - HelpersGUI::ScaleToScreen(12));
		dc.DrawText(_T("SwiftPic ") _T(SWIFTPIC_VERSION), -1, &rectText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		dc.SelectFont(hOldFont);
	} else if (pCurrentImage == NULL && !m_bLoading) {
		HelpersGUI::DrawImageLoadErrorText(dc, clientRect,
			(m_nLastLoadError == HelpersGUI::FileLoad_SlideShowListInvalid) ? m_sStartupFile :
			(m_nLastLoadError == HelpersGUI::FileLoad_NoFilesInDirectory) ? m_pFileList->CurrentDirectory() : CurrentFileName(false),
			m_nLastLoadError,
			(m_bOutOfMemoryLastImage ? HelpersGUI::FileLoad_OutOfMemory : 0) | (m_bExceptionErrorLastImage ? HelpersGUI::FileLoad_ExceptionError : 0));
	}
}

COLORREF CMainDlg::GetErrorTextColor() {
	// The background color can be set independent of the theme
	COLORREF backColor = CSettingsProvider::This().ColorBackground();
	int nLuminance = (GetRValue(backColor) * 299 + GetGValue(backColor) * 587 + GetBValue(backColor) * 114) / 1000;
	return (nLuminance > 128) ? RGB(32, 32, 32) : RGB(235, 235, 235);
}

LRESULT CMainDlg::OnSize(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	UpdateLayout();
	m_nMouseX = m_nMouseY = -1;
	return 0;
}

bool CMainDlg::IsEditLayout() {
	if (m_pCropPanelCtl == NULL || m_pAnnotationPanelCtl == NULL || m_pAdjustPanelCtl == NULL || m_pModeBarCtl == NULL) {
		return false; // not yet initialized
	}
	return m_bKeepEditLayout || m_pCropPanelCtl->IsStarted() || (m_pAnnotationPanelCtl->IsVisible()) ||
		(m_pAdjustPanelCtl->IsOpen() && !m_bMovieMode) || (m_pEXIFDisplayCtl != NULL && m_pEXIFDisplayCtl->IsActive());
}

bool CMainDlg::IsBottomBarShown() {
	return m_pNavPanelCtl != NULL && !m_bFullScreenMode && !m_bMovieMode && !IsStartPage();
}

bool CMainDlg::IsStartPage() {
	return m_pCurrentImage == NULL && m_sStartupFile.IsEmpty() && (m_pFileList == NULL || m_pFileList->Current() == NULL);
}

CRect CMainDlg::GetDockedInsets() {
	CRect insets(0, 0, 0, 0);
	if (IsBottomBarShown()) {
		insets.bottom = m_pNavPanelCtl->GetNavPanel()->GetBarHeight(); // also reserved while editing, the image does not move
	}
	if (!IsEditLayout()) {
		if (m_pThumbnailPanelCtl != NULL && m_pThumbnailPanelCtl->IsVisible()) {
			insets.left = m_pThumbnailPanelCtl->Width();
		}
		return insets;
	}
	// The same area is reserved in all edit modes, the image does not move when switching between them
	CRect rect;
	this->GetClientRect(&rect);
	int nPanelWidth = HelpersGUI::ScaleToScreen(SIDE_PANEL_WIDTH);
	if (rect.Width() >= nPanelWidth + HelpersGUI::ScaleToScreen(MIN_IMAGE_WIDTH_WITH_PANEL)) {
		insets.right = nPanelWidth;
	}
	return insets;
}
CRect CMainDlg::GetAreaWithoutDockedPanels() {
	CRect rect, insets = GetDockedInsets();
	this->GetClientRect(&rect);
	rect.left = min(rect.right, insets.left);
	rect.right -= insets.right;
	rect.top = min(rect.bottom, insets.top);
	rect.bottom -= insets.bottom;
	return rect;
}

bool CMainDlg::IsPointInDockedPanel(CPoint pt) {
	if (IsBottomBarShown() && pt.y >= m_clientRect.bottom && pt.x < m_clientRect.right) {
		return true;
	}
	return m_pThumbnailPanelCtl->IsPointInPanel(pt) || m_pAdjustPanelCtl->IsPointInPanel(pt) || m_pModeBarCtl->IsPointInPanel(pt) || m_pCropPanelCtl->IsPointInPanel(pt) ||
		(m_pAnnotationPanelCtl->IsPointInPanel(pt)) ||
		(m_pEXIFDisplayCtl->IsActive() && m_pEXIFDisplayCtl->PanelRect().PtInRect(pt));
}

void CMainDlg::UpdateClientRect() {
	if (m_pAdjustPanelCtl != NULL) {
		CRect insets = GetDockedInsets();
		HelpersGUI::SetDockedInsets(insets, CSize(insets.left + insets.right, insets.top + insets.bottom));
	}
	m_clientRect = GetAreaWithoutDockedPanels();
	if (m_pNavPanelCtl != NULL) {
		m_pNavPanelCtl->SetDocked(IsBottomBarShown());
		m_pNavPanelCtl->AdjustMaximalWidth(IsBottomBarShown() ? m_clientRect.Width() : m_clientRect.Width() - HelpersGUI::ScaleToScreen(16));
	}
}

// The window was moved to a monitor with another scaling or the scaling of the monitor was changed
LRESULT CMainDlg::OnDPIChanged(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	HelpersGUI::SetScreenScaling(HIWORD(wParam) / 96.0f);
	if (m_pInfoButtonPanelCtl == NULL) {
		return 0; // panels are not yet created
	}
	m_pPanelMgr->OnScreenScalingChanged();
	if (m_bLockPaint) {
		return 0; // the window is just being created and gets its size later
	}
	const RECT* pNewRect = (const RECT*)lParam;
	if (!m_bFullScreenMode && pNewRect != NULL) {
		SetWindowPos(NULL, pNewRect->left, pNewRect->top, pNewRect->right - pNewRect->left, pNewRect->bottom - pNewRect->top, SWP_NOZORDER | SWP_NOACTIVATE);
	}
	UpdateLayout();
	return 0;
}

void CMainDlg::UpdateLayout() {
	bool bKeepFitToScreen = !m_bResizeForNewImage && fabs(m_dZoom - GetZoomFactorForFitToScreen(false)) < 0.01;
	// a small image that has been enlarged to the size of the window
	bool bKeepEnlarged = !m_bResizeForNewImage && m_dZoom > 1.001 && (m_isUserFitToScreen || GetAutoZoomMode() == Helpers::ZM_FitToScreen) &&
		!IsAdjustWindowToImage() && fabs(m_dZoom - GetZoomFactorForFitToScreen(true)) < 0.01;
	UpdateClientRect();
	this->Invalidate(FALSE);

	// keep fit to screen
	if (bKeepEnlarged) {
		bool bFitNewImages = m_bFitNewImages;
		ResetZoomToFitScreen(true, false);
		m_bFitNewImages = bFitNewImages;
	} else if (bKeepFitToScreen) {
		if (fabs(m_dZoom - GetZoomFactorForFitToScreen(false)) >= 0.00001) {
			StartLowQTimer(ZOOM_TIMEOUT);
		}
		ResetZoomToFitScreen(false, false);
	}
}

// Waits for the next frame of the screen, there is then enough time to move and paint the window without flashing
static void WaitForNextFrame() {
	typedef HRESULT(WINAPI* DwmFlushProc)();
	static HMODULE hModule = ::LoadLibraryEx(_T("dwmapi.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	static DwmFlushProc pFlush = (hModule == NULL) ? NULL : (DwmFlushProc)(void*)::GetProcAddress(hModule, "DwmFlush");
	if (pFlush != NULL) pFlush();
}

// Shows what is on the screen while the left side of the window is moved. Without this, Windows displays the old content of
// the window at the wrong place for a moment. nNewLeft and nOldLeft are the left sides of the visible window.
class CStillImage {
public:
	CStillImage(HWND hWnd, const CRect& oldRect, int nOldLeft, int nNewLeft, int nTitleHeight) : m_hCover(NULL) {
		CRect rect(nNewLeft, oldRect.top, oldRect.right, oldRect.bottom);
		CWindowDC screenDC(NULL);
		CDC memDC;
		if (memDC.CreateCompatibleDC(screenDC) == NULL || m_bitmap.CreateCompatibleBitmap(screenDC, rect.Width(), rect.Height()) == NULL) {
			return;
		}
		HBITMAP hOldBitmap = memDC.SelectBitmap(m_bitmap);
		int nAdded = max(0, nOldLeft - nNewLeft);
		memDC.BitBlt(nAdded, 0, rect.Width() - nAdded, rect.Height(), screenDC, rect.left + nAdded, rect.top, SRCCOPY);
		if (nAdded > 0) {
			// place of the thumbnails
			memDC.StretchBlt(0, 0, nAdded, nTitleHeight, screenDC, nOldLeft + 3, rect.top, 1, nTitleHeight, SRCCOPY);
			memDC.FillSolidRect(0, nTitleHeight, nAdded, rect.Height() - nTitleHeight, UITheme::Colors().Panel);
		}
		memDC.SelectBitmap(hOldBitmap);
		m_hCover = ::CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, _T("STATIC"), NULL, WS_POPUP | SS_BITMAP, rect.left, rect.top, rect.Width(), rect.Height(),
			hWnd, NULL, _Module.GetModuleInstance(), NULL);
		if (m_hCover != NULL) {
			::SendMessage(m_hCover, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)(HBITMAP)m_bitmap);
			::SetWindowPos(m_hCover, HWND_TOP, rect.left, rect.top, rect.Width(), rect.Height(), SWP_NOACTIVATE | SWP_SHOWWINDOW);
			::UpdateWindow(m_hCover);
			WaitForNextFrame();
			WaitForNextFrame();
		}
	}
	~CStillImage() {
		if (m_hCover != NULL) {
			WaitForNextFrame();
			WaitForNextFrame();
			::DestroyWindow(m_hCover);
		}
	}
private:
	HWND m_hCover;
	CBitmap m_bitmap;
};

void CMainDlg::AfterThumbnailsToggled(bool bOpen, bool bWasVisible, int nPanelWidth) {
	m_bBufferPaint = true; // the whole window is painted in one step, without flashing
	std::unique_ptr<CStillImage> pStillImage;
	if (m_pCurrentImage != NULL && !m_bFullScreenMode && !IsZoomed() && !IsIconic() && !IsAdjustWindowToImage() && (bOpen || bWasVisible)) {
		// The window gets wider or narrower at its left side, the image keeps its size and its place on the screen
		CRect rect;
		GetWindowRect(&rect);
		const CRect oldRect(rect);
		if (bOpen) {
			MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
			::GetMonitorInfo(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo);
			rect.left = max(rect.left - nPanelWidth, min(rect.left, monitorInfo.rcWork.left));
			// at the right side only if there is no space at the left side
			int nMissing = nPanelWidth - (oldRect.left - rect.left);
			rect.right = min(rect.right + nMissing, max(rect.right, monitorInfo.rcWork.right));
			m_nThumbnailsAddedWidth = rect.Width() - oldRect.Width();
			m_nThumbnailsOpenedWidth = nPanelWidth;
			m_nThumbnailsAddedLeft = oldRect.left - rect.left;
		} else {
			bool bKnown = m_nThumbnailsAddedWidth >= 0 && nPanelWidth == m_nThumbnailsOpenedWidth; // the user may have changed the columns
			int nAdded = bKnown ? m_nThumbnailsAddedWidth : nPanelWidth;
			nAdded = max(0, min(nAdded, rect.Width() - (int)CSettingsProvider::This().MinimalWindowSize().cx));
			int nAddedLeft = bKnown ? min(nAdded, m_nThumbnailsAddedLeft) : nAdded;
			rect.left += nAddedLeft;
			rect.right -= nAdded - nAddedLeft;
			m_nThumbnailsAddedWidth = -1;
		}
		m_bKeepRightSide = rect.right == oldRect.right;
		if (m_bKeepRightSide && rect.left != oldRect.left) {
			CPoint client(0, 0);
			ClientToScreen(&client);
			int nBorder = client.x - oldRect.left;
			pStillImage.reset(new CStillImage(m_hWnd, oldRect, client.x, rect.left + nBorder, client.y - oldRect.top));
		}
		SetWindowPos(NULL, &rect, SWP_NOZORDER | SWP_NOACTIVATE);
		m_bKeepRightSide = false;
	}
	UpdateLayout();
	UpdateWindow();
	m_bBufferPaint = false;
}

LRESULT CMainDlg::OnNCCalcSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	if (!m_bKeepRightSide || !wParam) {
		bHandled = FALSE;
		return 0;
	}
	// Windows keeps the pixels at the left side of a window when its size changes, here the image at the right side does not move
	NCCALCSIZE_PARAMS* pParams = (NCCALCSIZE_PARAMS*)lParam;
	CRect source(pParams->rgrc[2]); // old client area
	::DefWindowProc(m_hWnd, uMsg, wParam, lParam);
	CRect target(pParams->rgrc[0]);
	int nWidth = min(source.Width(), target.Width());
	source.left = source.right - nWidth;
	target.left = target.right - nWidth;
	pParams->rgrc[1] = target;
	pParams->rgrc[2] = source;
	return WVR_VALIDRECTS;
}

void CMainDlg::AfterDockedPanelToggled() {
	bool bEdit = IsEditLayout();
	if (bEdit == m_bEditLayout || m_pCurrentImage == NULL || IsIconic()) {
		m_bEditLayout = bEdit;
		UpdateLayout();
		return;
	}
	m_bEditLayout = bEdit;

	CRect fromRect = GetWholeImageRect();
	double dShownZoom = m_dRealizedZoom;
	CSize imageSize = m_pCurrentImage->OrigSize();
	UpdateClientRect();

	if (bEdit) {
		m_dViewZoom = m_dZoom;
		m_viewOffsets = m_offsets;
		m_bViewUserZoom = m_bUserZoom;
		m_viewImageSize = imageSize;
		// keep the size of the image if it fits into the smaller area, else make it smaller
		m_dZoom = dShownZoom;
		if (!fromRect.IsRectEmpty() && (fromRect.Width() > m_clientRect.Width() || fromRect.Height() > m_clientRect.Height())) {
			m_dZoom = min(dShownZoom, GetZoomFactorForFitToScreen(false));
			m_offsets = CPoint(0, 0);
		}
		m_dEditZoom = m_dZoom;
	} else if (imageSize != m_viewImageSize) {
		// the image has been cropped, rotated or replaced, show it completely
		m_dZoom = -1;
		m_offsets = CPoint(0, 0);
		m_bUserZoom = m_bUserPan = false;
	} else if (fabs(m_dZoom - m_dEditZoom) < 0.0001) {
		// the user has not zoomed, show exactly the same view as before
		m_dZoom = m_dViewZoom;
		m_offsets = m_viewOffsets;
		m_bUserZoom = m_bViewUserZoom;
	}

	// the virtual image size is needed before the next painting
	double dZoom = m_dZoom;
	m_virtualImageSize = Helpers::GetVirtualImageSize(m_pCurrentImage->OrigSize(), m_clientRect.Size(),
		IsAdjustWindowToImage() ? Helpers::ZM_FitToScreenNoZoom : (m_isUserFitToScreen ? Helpers::ZM_FitToScreen : GetAutoZoomMode()), dZoom);
	m_dRealizedZoom = (double)m_virtualImageSize.cx / m_pCurrentImage->OrigSize().cx;
	if (bEdit) {
		m_dZoom = m_dEditZoom = dZoom;
	}

	this->Invalidate(FALSE);
}

CRect CMainDlg::GetWholeImageRect() {
	CSize size = m_virtualImageSize;
	if (m_pCurrentImage == NULL || size.cx <= 0 || size.cy <= 0 || size.cx > m_clientRect.Width() || size.cy > m_clientRect.Height()) {
		return CRect(0, 0, 0, 0);
	}
	return CRect(CPoint(m_clientRect.left + (m_clientRect.Width() - size.cx) / 2, m_clientRect.top + (m_clientRect.Height() - size.cy) / 2), size);
}

bool CMainDlg::IsEditing() {
	return !m_bMovieMode && (IsAdjustPanelOpen() || m_pPanelMgr->IsModalPanelShown());
}

bool CMainDlg::IsAdjustPanelOpen() {
	return m_pAdjustPanelCtl->IsOpen();
}

void CMainDlg::ToggleAdjustPanel() {
	if (m_pModeBarCtl->GetMode() == CModeBarCtl::Mode_Info) {
		m_pModeBarCtl->SwitchTo(CModeBarCtl::Mode_Adjust);
	} else if (!m_pAdjustPanelCtl->IsOpen() && !m_pModeBarCtl->IsEditingAllowed()) {
		m_pModeBarCtl->ShowEditingNotAllowed();
	} else if (m_pCurrentImage != NULL || m_pAdjustPanelCtl->IsOpen()) {
		m_pAdjustPanelCtl->SetOpen(!m_pAdjustPanelCtl->IsOpen());
	}
}

LRESULT CMainDlg::OnGetMinMaxInfo(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (m_pJPEGProvider != NULL) {
		MINMAXINFO* pMinMaxInfo = (MINMAXINFO*) lParam;
		CSize minimalSize = CSettingsProvider::This().MinimalWindowSize();
		pMinMaxInfo->ptMinTrackSize = CPoint(max(0, minimalSize.cx), max(0, minimalSize.cy));
		return 1;
	} else {
		return 0;
	}
}

LRESULT CMainDlg::OnAnotherInstanceStarted(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	bHandled = FALSE;
	COPYDATASTRUCT* pData = (COPYDATASTRUCT*)lParam;
	if (pData != NULL && pData->dwData == KEY_MAGIC && pData->cbData >= sizeof(TCHAR) &&
		((m_bFullScreenMode && CSettingsProvider::This().SingleFullScreenInstance()) || CSettingsProvider::This().SingleInstance())) {
		m_sStartupFile = CString((LPCTSTR)pData->lpData, pData->cbData / sizeof(TCHAR) - 1); // -1: zero terminator
		::PostMessage(m_hWnd, WM_LOAD_FILE_ASYNCH, 0, KEY_MAGIC);
		bHandled = TRUE;
		return KEY_MAGIC;
	}
	return 0;
}

LRESULT CMainDlg::OnLoadFileAsynch(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	bHandled = lParam == KEY_MAGIC;
	if (lParam == KEY_MAGIC && ::IsWindowEnabled(m_hWnd)) {
		if (!m_pAnnotationPanelCtl->QueryLeave()) {
			return 0; // user wants to continue annotating the current image
		}
		m_pPanelMgr->CancelModalPanel();
		GetNavPanelCtl()->HideNavPanelTemporary(true);
		StopMovieMode();
		StopAnimation();
		MouseOn();
		if (m_sStartupFile.IsEmpty()) {
			OpenFile(false, false);
		} else {
			OpenFile(m_sStartupFile, false);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	GetWindowRect(m_windowRectOnClose);
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	this->SetCapture();
	bool isCropping = m_pCropCtl->IsCropping();
	CPoint pointClicked(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	bool bEatenByPanel = isCropping ? false : m_pPanelMgr->OnMouseLButton(MouseEvent_BtnDown, pointClicked.x, pointClicked.y);

	if (!bEatenByPanel) {
		bool bCtrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
		bool bShift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;

		bool bDraggingRequired = m_virtualImageSize.cx > m_clientRect.Width() || m_virtualImageSize.cy > m_clientRect.Height();
		bool bHandleByCropping = isCropping || m_pCropCtl->HitHandle(pointClicked.x, pointClicked.y) != CCropCtl::HH_None;
		bool bTransformPanelShown = m_pTiltCorrectionPanelCtl->IsVisible();
		if (bHandleByCropping || !m_pZoomNavigatorCtl->OnMouseLButton(MouseEvent_BtnDown, pointClicked.x, pointClicked.y)) {
			if (m_pAnnotationPanelCtl->IsVisible() || m_pCropPanelCtl->IsVisible()) {
				// Only panning is supported while annotating or cropping
				if (bDraggingRequired) {
					StartDragging(pointClicked.x, pointClicked.y, false);
				}
				SetCursorForMoveSection();
				return 0;
			}
			bool bZoomMode = bShift && !bCtrl && !bTransformPanelShown && !bHandleByCropping;
			if (bZoomMode) {
				m_bZoomMode = true;
				m_dStartZoom = m_dZoom;
				m_nCapturedX = m_nMouseX; m_nCapturedY = m_nMouseY;
			} else if ((bCtrl || bHandleByCropping) && !bTransformPanelShown) {
				// select an area to copy it or to zoom into it, cropping is only possible in the edit mode
				m_bSelectZoom = bShift;  // if shift, go into select-to-zoom mode (no popup menu)
				m_pCropCtl->StartCropping(pointClicked.x, pointClicked.y);
			} else if (bDraggingRequired && !bTransformPanelShown) {
				StartDragging(pointClicked.x, pointClicked.y, false);
			} else if (IsAdjustPanelOpen()) {
				// compare with the original image while the button is pressed
				m_bHoldOriginal = true;
				SetShowOriginal(true);
			} else if (!bTransformPanelShown) {
				// the whole image is visible: a click shows or hides the toolbar, holding the button shows the lens
				m_bClickOnImage = true;
				m_nCapturedX = pointClicked.x; m_nCapturedY = pointClicked.y;
				::SetTimer(m_hWnd, LENS_TIMER_EVENT_ID, LENS_TIMEOUT, NULL);
			}
		}
		SetCursorForMoveSection();
	}

	m_pCropCtl->ResetStartCropOnNextClick();
	return 0;
}

LRESULT CMainDlg::OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	::KillTimer(m_hWnd, LENS_TIMER_EVENT_ID);
	if (m_lens.IsTriggeredBy(CMagnifierLens::Trigger_Mouse)) {
		PressLens(CMagnifierLens::Trigger_Mouse, false);
	} else if (m_bHoldOriginal) {
		m_bHoldOriginal = false;
		SetShowOriginal(false);
	} else if (m_bZoomMode) {
		m_bZoomMode = false;
		AdjustWindowToImage(false);
		Invalidate(FALSE);
	} else if (m_bDragging) {
		EndDragging();
	} else if (m_pCropCtl->IsCropping()) {
		m_pCropCtl->EndCropping(!m_bSelectZoom);
		if (m_bSelectZoom) {
			// select to zoom
			m_bSelectZoom = false;
			ZoomToSelection();
			m_pCropCtl->AbortCropping();
		}
	} else if (m_bClickOnImage) {
		if (abs(GET_X_LPARAM(lParam) - m_nCapturedX) + abs(GET_Y_LPARAM(lParam) - m_nCapturedY) <= HelpersGUI::ScaleToScreen(4)) {
			ToggleNavPanelTemporary();
		}
	} else {
		m_pPanelMgr->OnMouseLButton(MouseEvent_BtnUp, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	}
	m_bClickOnImage = false;
	::ReleaseCapture();
	if (IsAdjustPanelOpen()) {
		m_pModeBarCtl->InvalidateButtons(); // a change of a slider can be undone now
	}
	return 0;
}


// based on https://www.codeproject.com/Articles/18400/How-to-move-a-dialog-which-does-not-have-a-caption
// https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-nchittest
LRESULT CMainDlg::OnNCHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	bool bAlt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
	bool bLButton = ::GetAsyncKeyState(MK_LBUTTON) < 0;

	// only move when alt is held down, double click causes this to expand as well
	if (!m_bFullScreenMode && bAlt && ::DefWindowProc(m_hWnd, uMsg, wParam, lParam) == HTCLIENT && bLButton) {
		// don't allow intercepting if we're in full screen mode
		// (which is really just the window repositioned so the titlebar falls off the screen)
		return HTCAPTION;
	}

	bHandled = FALSE;  // if not moving window, considered unhandled, or else all the mouse button code stops working
	return 0;
}

LRESULT CMainDlg::OnNCLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	m_dZoomAtResizeStart = m_dZoom;
	bHandled = FALSE; // do not handle message, this would block correct processing by OS
	return 0;
}

LRESULT CMainDlg::OnRButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnRButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnMButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (IsPointInDockedPanel(CPoint(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)))) {
		return 0;
	}
	this->SetCapture();
	StartDragging(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false);
	return 0;
}

LRESULT CMainDlg::OnMButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	EndDragging();
	::ReleaseCapture();
	return 0;
}

LRESULT CMainDlg::OnLButtonDblClk(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (!m_bDragging && !m_pCropCtl->IsCropping()) {
		if (m_pPanelMgr->OnMouseLButton(MouseEvent_BtnDblClk, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam))) {
			return 0;
		}
	}
	if (!IsEditing()) {
		ExecuteCommand(IDM_TOGGLE_INFO);
	} else if (!m_pCropCtl->IsCropping() && m_pCurrentImage != NULL) {
		double dZoom = -1.0;
		CSize sizeAutoZoom = Helpers::GetVirtualImageSize(m_pCurrentImage->OrigSize(),
			m_clientRect.Size(), IsAdjustWindowToImage() ? Helpers::ZM_FitToScreenNoZoom : Helpers::ZM_FitToScreen, dZoom);
		if (sizeAutoZoom != m_virtualImageSize) {
			if (IsAdjustWindowToImage()) {
				ShowWithDefaultZoom();
			} else {
				ResetZoomToFitScreen(true, true);
			}
		} else {
			ResetZoomTo100Percents(true);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnXButtonDown(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (!IsEditing() && !m_pPanelMgr->IsModalPanelShown()) {
		bool bExchangeXButtons = CSettingsProvider::This().ExchangeXButtons();
		if (GET_XBUTTON_WPARAM(wParam) == XBUTTON1) {
			GotoImage(bExchangeXButtons ? POS_Next : POS_Previous);
		} else {
			GotoImage(bExchangeXButtons ? POS_Previous : POS_Next);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	// Turn mouse pointer on when mouse has moved some distance
	int nOldMouseY = m_nMouseY;
	int nOldMouseX = m_nMouseX;
	m_nMouseX = GET_X_LPARAM(lParam);
	m_nMouseY = GET_Y_LPARAM(lParam);
	if (!m_bDragging) {
		if (m_startMouse.x == -1 && m_startMouse.y == -1) {
			m_startMouse.x = m_nMouseX;
			m_startMouse.y = m_nMouseY;
		} else {
			if (abs(m_nMouseX - m_startMouse.x) + abs(m_nMouseY - m_startMouse.y) > 50) {
				MouseOn();
			}
		}
	}

	if (m_bHoldOriginal && (::GetKeyState(VK_LBUTTON) & 0x8000) == 0) {
		m_bHoldOriginal = false; // the button was released while another window had the mouse capture
		SetShowOriginal(false);
	}

	// Do dragging or cropping when needed, else pass event to panel manager and zoom navigator
	bool bMouseCursorSet = false;
	if (m_bZoomMode) {
		int nDX = m_nMouseX - m_nCapturedX;
		double dFactor = 1 + pow(nDX * nDX, 0.8) / 1500;
		if (nDX < 0) dFactor = 1.0/dFactor;
		PerformZoom(m_dStartZoom * dFactor, false, true, false);
	} else if (m_bDragging) {
		DoDragging();
	} else if (m_pCropCtl->IsCropping()) {
		bMouseCursorSet = m_pCropCtl->DoCropping(m_nMouseX, m_nMouseY);
	} else if (m_bClickOnImage && !m_lens.IsTriggered()) {
		// moving with pressed button shows the lens at once
		if (abs(m_nMouseX - m_nCapturedX) + abs(m_nMouseY - m_nCapturedY) > HelpersGUI::ScaleToScreen(4)) {
			::KillTimer(m_hWnd, LENS_TIMER_EVENT_ID);
			PressLens(CMagnifierLens::Trigger_Mouse, true);
		}
	} else if (m_lens.IsTriggered() && CanShowLens() && !IsPointInDockedPanel(CPoint(m_nMouseX, m_nMouseY))) {
		UpdateLens();
	} else if (!m_pPanelMgr->OnMouseMove(m_nMouseX, m_nMouseY)) {
		m_pZoomNavigatorCtl->OnMouseMove(nOldMouseX, nOldMouseY);
	}
	if (!m_lens.PaintedRect().IsRectEmpty()) {
		if (!GetImageRectOnScreen().PtInRect(CPoint(m_nMouseX, m_nMouseY)) || !m_clientRect.PtInRect(CPoint(m_nMouseX, m_nMouseY))) {
			UpdateLens(); // the mouse has left the image
		} else {
			::SetCursor(NULL); // the lens is the cursor
			bMouseCursorSet = true;
		}
	}
	if (!m_bPanMouseCursorSet && !bMouseCursorSet) {
		if (!m_pPanelMgr->MouseCursorCaptured()) {
			::SetCursor(::LoadCursor(NULL, IDC_ARROW));
		}
	}

	return 0;
}

LRESULT CMainDlg::OnMouseWheel(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	bool bCtrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
	int nDelta = GET_WHEEL_DELTA_WPARAM(wParam);
	CPoint mousePos(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
	this->ScreenToClient(&mousePos);
	if (m_pAdjustPanelCtl->IsPointInPanel(mousePos)) {
		if (m_pAdjustPanelCtl->OnMouseWheel(nDelta, mousePos, (::GetKeyState(VK_SHIFT) & 0x8000) != 0)) {
			// all steps of the wheel until the user pauses are undone together
			m_bAdjustingByWheel = true;
			::SetTimer(m_hWnd, WHEEL_ADJUST_TIMER_EVENT_ID, WHEEL_ADJUST_TIMEOUT, NULL);
		}
		return 0;
	}
	if (m_pThumbnailPanelCtl->IsPointInPanel(mousePos)) {
		m_pThumbnailPanelCtl->OnMouseWheel(nDelta);
		return 0;
	}
	if (IsPointInDockedPanel(mousePos)) {
		if (m_pCropPanelCtl->IsPointInPanel(mousePos)) m_pCropPanelCtl->OnMouseWheel(nDelta);
		return 0;
	}
	if (!bCtrl && m_pAnnotationPanelCtl->OnMouseWheel(nDelta)) {
		return 0;
	}
	if (!bCtrl && CSettingsProvider::This().NavigateWithMouseWheel() && !IsEditing() && !m_pPanelMgr->IsModalPanelShown()) {
		if (nDelta < 0) {
			GotoImage(POS_Next);
		} else if (nDelta > 0) {
			GotoImage(POS_Previous);
		}
	} else if (m_dZoom > 0) {
		PerformZoom(CSettingsProvider::This().MouseWheelZoomSpeed() * double(nDelta) / WHEEL_DELTA, true, m_bMouseOn, true);
	}
	return 0;
}

LRESULT CMainDlg::OnKeyDown(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	bool bCtrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
	bool bShift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
	bool bAlt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
	if (m_pPanelMgr->OnKeyDown((unsigned int)wParam, bShift, bAlt, bCtrl)) {
		return 1; // a panel has handled the key
	}
	if (wParam == KEY_LENS && !bShift && !bAlt && !bCtrl) {
		PressLens(CMagnifierLens::Trigger_Key, true);
		return 1;
	}
	bool bHandled = false;
	if (wParam == VK_ESCAPE && m_pCropCtl->IsCropping()) {
		bHandled = true;
		m_pCropCtl->AbortCropping();
	} else if (wParam == VK_ESCAPE && IsAdjustPanelOpen() && !m_bMovieMode) {
		bHandled = true;
		ExecuteCommand(IDM_ADJUST_PANEL);
	} else if (wParam == VK_ESCAPE && !m_bMovieMode && m_pModeBarCtl->GetMode() == CModeBarCtl::Mode_Info) {
		bHandled = true;
		m_pModeBarCtl->SwitchToView();
	} else if (wParam == VK_F1) {
		bHandled = true;
		ExecuteCommand(IDM_HELP);
	} else if ((wParam == VK_UP || wParam == VK_DOWN) && !bAlt && !bCtrl && !bShift && m_pThumbnailPanelCtl->GotoRow(wParam == VK_DOWN)) {
		bHandled = true;
	} else {
		int nCommand = m_pKeyMap->GetCommandIdForKey((int)wParam, bAlt, bCtrl, bShift);
		if (nCommand > 0) {
			bHandled = true;
			ExecuteCommand(nCommand);
		}
	}

	return 1;
}

LRESULT CMainDlg::OnKeyUp(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (wParam == KEY_LENS) {
		PressLens(CMagnifierLens::Trigger_Key, false);
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnActivate(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	if (LOWORD(wParam) == WA_INACTIVE) {
		ReleaseLens();
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnEnterMenuLoop(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	ReleaseLens();
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnSetCursor(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	if (LOWORD(lParam) == HTCLIENT && !m_lens.PaintedRect().IsRectEmpty()) {
		::SetCursor(NULL);
		return TRUE;
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnSysKeyDown(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_pPanelMgr->IsModalPanelShown() && !(wParam == VK_F4 && (m_pAnnotationPanelCtl->IsVisible() || m_pCropPanelCtl->IsVisible()))) {
		return 1;
	}
	bool bShift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
	bool bCtrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
	bool bAlt = (::GetKeyState(VK_MENU) & 0x8000) != 0; // not pressed for the F10 key
	if (wParam == VK_F4) {
		CleanupAndTerminate();
	} else {
		int nCommand = m_pKeyMap->GetCommandIdForKey((int)wParam, bAlt, bCtrl, bShift);
		if (nCommand > 0) {
			ExecuteCommand(nCommand);
		}
	}
	return 1;
}


LRESULT CMainDlg::OnGetDlgCode(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	// need to request key messages, else the dialog proc eats them all up
	return DLGC_WANTALLKEYS;
}

LRESULT CMainDlg::OnCtlColorEdit(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	HBRUSH hBrush = (m_pAnnotationPanelCtl == NULL) ? NULL : m_pAnnotationPanelCtl->OnCtlColorEdit((HDC)wParam, (HWND)lParam);
	bHandled = hBrush != NULL;
	return (LRESULT)hBrush;
}

LRESULT CMainDlg::OnThumbnailLoaded(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_pThumbnailPanelCtl != NULL) m_pThumbnailPanelCtl->OnThumbnailLoaded();
	return 0;
}

LRESULT CMainDlg::OnFileListLoaded(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_pFileList != NULL && m_pFileList->OnListLoaded()) {
		if (m_pJPEGProvider != NULL && m_pCurrentImage != NULL && !m_pCurrentImage->IsClipboardImage()) {
			m_pJPEGProvider->ReadAhead(m_pFileList, CreateProcessParams(false));
		}
		this->Invalidate(FALSE); // number of images and thumbnails
	}
	return 0;
}

LRESULT CMainDlg::OnImageLoadCompleted(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	// route to JPEG provider
	m_pJPEGProvider->OnImageLoadCompleted((int)lParam);
	return 0;
}

LRESULT CMainDlg::OnDisplayedFileChangedOnDisk(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (CSettingsProvider::This().ReloadWhenDisplayedImageChanged() && m_pCurrentImage != NULL && !m_pCurrentImage->IsClipboardImage() &&
		m_pFileList != NULL && m_pFileList->CanOpenCurrentFileForReading()) {
		if (m_pAnnotationPanelCtl->IsVisible()) {
			m_pAnnotationPanelCtl->OnFileChangedOnDisk(); // reloading now would discard the annotations
		} else {
			ReloadImage(false);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnActiveDirectoryFilelistChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (m_pFileList != NULL && m_pFileList->CurrentFileExists()) {
		m_pFileList->Reload();
		Invalidate(FALSE);
	} else if (m_pFileList != NULL && m_pFileList->Current() != NULL) {
		// some programs save by replacing the file, wait if it appears again
		::SetTimer(this->m_hWnd, FILE_MISSING_TIMER_EVENT_ID, FILE_MISSING_TIMEOUT, NULL);
	}
	return 0;
}

void CMainDlg::OnDisplayedFileMissing() {
	if (!::IsWindowEnabled(m_hWnd) || m_bInTrackPopupMenu) {
		return; // a dialog is shown, the timer is still running
	}
	::KillTimer(this->m_hWnd, FILE_MISSING_TIMER_EVENT_ID);
	if (m_pFileList == NULL || m_pFileList->Current() == NULL) {
		return;
	}
	if (m_pFileList->CurrentFileExists()) {
		m_pFileList->Reload();
		Invalidate(FALSE);
		return;
	}
	bool bFolderExists = m_pFileList->CurrentDirectory() != NULL && ::GetFileAttributes(m_pFileList->CurrentDirectory()) != INVALID_FILE_ATTRIBUTES;
	if (!bFolderExists || m_bMovieMode || m_pCurrentImage == NULL || m_pCurrentImage->IsClipboardImage() || m_pModeBarCtl->HasUnsavedChanges()) {
		return; // keep the image, e.g. to be able to save it
	}
	CString sOldFileName(m_pFileList->Current());
	if (m_pFileList->Reload()) {
		m_pJPEGProvider->FileHasRenamed(sOldFileName, m_pFileList->Current());
		m_pDirectoryWatcher->SetCurrentFile(CurrentFileName(false));
		UpdateWindowTitle();
		Invalidate(FALSE);
	} else {
		ReloadImage(false);
	}
}

// Empty if there is no file, folders end with a backslash
static CString GetFirstFile(HDROP hDrop) {
	CString sFileName;
	UINT nLength = (hDrop == NULL) ? 0 : ::DragQueryFile(hDrop, 0, NULL, 0);
	if (nLength > 0) {
		::DragQueryFile(hDrop, 0, sFileName.GetBuffer(nLength + 1), nLength + 1);
		sFileName.ReleaseBuffer();
		DWORD nAttributes = ::GetFileAttributes(sFileName);
		if (nAttributes != INVALID_FILE_ATTRIBUTES && (nAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
			sFileName += _T('\\');
		}
	}
	return sFileName;
}

LRESULT CMainDlg::OnDropFiles(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	HDROP hDrop = (HDROP) wParam;
	if (hDrop != NULL) {
		CString sFileName;
		if (!m_pPanelMgr->IsModalPanelShown()) {
			sFileName = GetFirstFile(hDrop);
		}
		::DragFinish(hDrop);
		if (!sFileName.IsEmpty()) {
			OpenFile(sFileName, false);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnTimer(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	if (wParam == ANIMATION_TIMER_EVENT_ID || (wParam == SLIDESHOW_TIMER_EVENT_ID && m_nCurrentTimeout > 0)) {
		// Remove all timer messages for slideshow and animation events that accumulated in the queue
		MSG msg;
		while (::PeekMessage(&msg, this->m_hWnd, WM_TIMER, WM_TIMER, PM_REMOVE)) {
			if (msg.wParam != SLIDESHOW_TIMER_EVENT_ID && msg.wParam != ANIMATION_TIMER_EVENT_ID) {
				BOOL bNotUsed;
				OnTimer(WM_TIMER, msg.wParam, msg.lParam, bNotUsed);
			}
			if (msg.wParam == SLIDESHOW_TIMER_EVENT_ID && wParam == ANIMATION_TIMER_EVENT_ID) {
				// if there are queued slideshow timer events and we process an animation event, the slideshow event has preceedence
				wParam = SLIDESHOW_TIMER_EVENT_ID;
			}
		}
		// Goto next image if no other messages to process are pending
		if (!::PeekMessage(&msg, this->m_hWnd, 0, 0, PM_NOREMOVE)) {
			int nRealDisplayTimeMs = ::GetTickCount() - m_nLastSlideShowImageTickCount;
			if (m_nCurrentTimeout > 250 && wParam == SLIDESHOW_TIMER_EVENT_ID) {
				if (m_nCurrentTimeout - nRealDisplayTimeMs > 100) {
					// restart timer
					::Sleep(m_nCurrentTimeout - nRealDisplayTimeMs);
					::KillTimer(this->m_hWnd, SLIDESHOW_TIMER_EVENT_ID);
					::SetTimer(this->m_hWnd, SLIDESHOW_TIMER_EVENT_ID, m_nCurrentTimeout, NULL);
				}
			}
			GotoImage((wParam == ANIMATION_TIMER_EVENT_ID) ? POS_NextAnimation : POS_NextSlideShow, NO_REMOVE_KEY_MSG);
			if (wParam == SLIDESHOW_TIMER_EVENT_ID && UseSlideShowTransitionEffect()) {
				AnimateTransition();
			}
			if (wParam != ANIMATION_TIMER_EVENT_ID) {
				m_nLastSlideShowImageTickCount = ::GetTickCount();
			}
		}
	} else if (wParam == ZOOM_TIMER_EVENT_ID) {
		::KillTimer(this->m_hWnd, ZOOM_TIMER_EVENT_ID);
		if (m_bTemporaryLowQ || m_bInZooming) {
			::SetTimer(this->m_hWnd, ZOOM_TEXT_TIMER_EVENT_ID, ZOOM_TEXT_TIMEOUT, NULL);
			if (m_bInZooming) m_bShowZoomFactor = true;
			m_bTemporaryLowQ = false;
			m_bInZooming = false;
			if (m_bHQResampling && m_pCurrentImage != NULL) {
				this->Invalidate(FALSE);
			}
		}
	} else if (wParam == TOAST_TIMER_EVENT_ID) {
		::KillTimer(this->m_hWnd, TOAST_TIMER_EVENT_ID);
		m_sToast.Empty();
		this->Invalidate(FALSE);
	} else if (wParam == SLOW_MOTION_TIMER_EVENT_ID) {
		::KillTimer(m_hWnd, SLOW_MOTION_TIMER_EVENT_ID);
		if (CanPlayAnimation()) {
			m_bSlowMotion = true;
			StartAnimation(); // if paused
			AdjustAnimationFrameTime();
		}
	} else if (wParam == LENS_TIMER_EVENT_ID) {
		::KillTimer(m_hWnd, LENS_TIMER_EVENT_ID);
		if (m_bClickOnImage) {
			PressLens(CMagnifierLens::Trigger_Mouse, true);
		}
	} else if (wParam == WHEEL_ADJUST_TIMER_EVENT_ID) {
		EndAdjustingByWheel();
	} else if (wParam == UPDATE_TIMER_EVENT_ID) {
		::KillTimer(m_hWnd, UPDATE_TIMER_EVENT_ID);
		LookForNewVersion();
	} else if (wParam == FILE_MISSING_TIMER_EVENT_ID) {
		OnDisplayedFileMissing();
	} else if (wParam == ZOOM_TEXT_TIMER_EVENT_ID) {
		m_bShowZoomFactor = false;
		::KillTimer(this->m_hWnd, ZOOM_TEXT_TIMER_EVENT_ID);
		m_pZoomNavigatorCtl->InvalidateZoomNavigatorRect();
		this->InvalidateRect(GetZoomTextRect(), FALSE);
	} else {
		if (!m_pCropCtl->OnTimer((int)wParam)) {
			m_pPanelMgr->OnTimer((int)wParam);
		}
	}
	return 0;
}

LRESULT CMainDlg::OnContextMenu(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (m_pPanelMgr->IsModalPanelShown()) {
		return 1;
	}
	int nX = GET_X_LPARAM(lParam);
	int nY = GET_Y_LPARAM(lParam);

	MouseOn();

	CPoint clientPos(nX, nY);
	this->ScreenToClient(&clientPos);
	if (IsPointInDockedPanel(clientPos)) {
		return 1;
	}

	if (m_pCropCtl->IsCropping()) {
		m_pCropCtl->ShowCropContextMenu();
		return 1;
	}

	if (nX == -1 && nY == -1) {
		// opened with the menu key of the keyboard
		CPoint ptCenter = m_clientRect.CenterPoint();
		this->ClientToScreen(&ptCenter);
		nX = ptCenter.x;
		nY = ptCenter.y;
	}

	ShowMenu(Menu_Main, CPoint(nX, nY));
	return 1;
}

void CMainDlg::ShowToolbarMenu(EMenu eMenu, int nButtonID) {
	if (m_pPanelMgr->IsModalPanelShown() || m_pCropCtl->IsCropping()) {
		return;
	}
	CUICtrl* pButton = m_pNavPanelCtl->GetNavPanel()->GetControl(nButtonID);
	if (pButton != NULL && pButton->IsShown() && m_pNavPanelCtl->IsVisible() && m_pNavPanelCtl->CurrentBlendingFactor() > 0) {
		CRect rectButton = pButton->GetPosition();
		rectButton.InflateRect(0, HelpersGUI::ScaleToScreen(6));
		this->ClientToScreen(&rectButton);
		ShowMenu(eMenu, CPoint(rectButton.left, rectButton.top), &rectButton);
	} else {
		CPoint pos(m_nMouseX, m_nMouseY);
		if (!m_clientRect.PtInRect(pos)) {
			pos = m_clientRect.CenterPoint();
		}
		this->ClientToScreen(&pos);
		ShowMenu(eMenu, pos);
	}
}


void CMainDlg::ShowTransitionMenu(const CRect& buttonRect) {
	static const struct { int nCommand; LPCTSTR sText; } ITEMS[] = { { IDM_EFFECT_NONE, _T("None") }, { IDM_EFFECT_BLEND, _T("Blend") }, { IDM_EFFECT_SLIDE, _T("Slide") } };
	HMENU hMenu = ::CreatePopupMenu();
	for (const auto& item : ITEMS) {
		::AppendMenu(hMenu, MF_STRING | ((item.nCommand == IDM_EFFECT_NONE + m_eTransitionEffect) ? MF_CHECKED : 0), item.nCommand, CNLS::GetString(item.sText));
	}
	CRect rect(buttonRect);
	rect.InflateRect(0, HelpersGUI::ScaleToScreen(6));
	this->ClientToScreen(&rect);
	int nCommand = TrackPopupMenu(rect.TopLeft(), hMenu, &rect, TPM_LEFTALIGN, false);
	::DestroyMenu(hMenu);
	if (nCommand > 0) ExecuteCommand(nCommand);
}

void CMainDlg::ShowMenu(EMenu eMenu, CPoint pos, const CRect* pExcludeRect) {
	HMENU hMenu = ::LoadMenu(_Module.m_hInst, _T("PopupMenu"));
	if (hMenu == NULL) return;

	HMENU hMenuTrackPopup = ::GetSubMenu(hMenu, 0);
	HelpersGUI::TranslateMenuStrings(hMenuTrackPopup, m_pKeyMap);
	CContextMenus menus(hMenuTrackPopup, m_pKeyMap); // must be created before menu entries are deleted
	
	HMENU hMenuOrdering = menus.DisplayOrder;
	::CheckMenuItem(hMenuOrdering,  
		(m_pFileList->GetSorting() == Helpers::FS_LastModTime) ? IDM_SORT_MOD_DATE :
		(m_pFileList->GetSorting() == Helpers::FS_FileName) ? IDM_SORT_NAME :
		(m_pFileList->GetSorting() == Helpers::FS_Random) ? IDM_SORT_RANDOM : IDM_SORT_SIZE
		, MF_CHECKED);
	::CheckMenuItem(hMenuOrdering, m_pFileList->IsSortedAscending() ? IDM_SORT_ASCENDING : IDM_SORT_DESCENDING, MF_CHECKED);
	if (m_pFileList->GetSorting() == Helpers::FS_Random) {
		::EnableMenuItem(hMenuOrdering, IDM_SORT_ASCENDING, MF_BYCOMMAND | MF_GRAYED);
		::EnableMenuItem(hMenuOrdering, IDM_SORT_DESCENDING, MF_BYCOMMAND | MF_GRAYED);
	}
	if (m_bAlwaysOnTop) ::CheckMenuItem(hMenuTrackPopup, IDM_ALWAYS_ON_TOP, MF_CHECKED);
	if (CSettingsProvider::This().AutoZoomMode() == Helpers::ZM_FitToScreen) ::CheckMenuItem(hMenuTrackPopup, IDM_ENLARGE_SMALL_IMAGES, MF_CHECKED);

	if (!CClipboard::CanPaste()) ::EnableMenuItem(hMenuTrackPopup, IDM_PASTE, MF_BYCOMMAND | MF_GRAYED);

	if (m_pCurrentImage == NULL) {
		::EnableMenuItem(hMenuTrackPopup, IDM_SAVE, MF_BYCOMMAND | MF_GRAYED);
		::EnableMenuItem(hMenuTrackPopup, IDM_RELOAD, MF_BYCOMMAND | MF_GRAYED);
		LPCTSTR sFile = CurrentFileName(false);
		if (sFile == NULL || ::GetFileAttributes(sFile) == INVALID_FILE_ATTRIBUTES) {
			::EnableMenuItem(hMenuTrackPopup, IDM_EXPLORE, MF_BYCOMMAND | MF_GRAYED); // but enabled for a file that could not be loaded
		}
		::EnableMenuItem(hMenuTrackPopup, IDM_PRINT, MF_BYCOMMAND | MF_GRAYED);
		::EnableMenuItem(hMenuTrackPopup, IDM_COPY, MF_BYCOMMAND | MF_GRAYED);
	} else {
		if (m_pCurrentImage->IsClipboardImage()) {
			::EnableMenuItem(hMenuTrackPopup, IDM_EXPLORE, MF_BYCOMMAND | MF_GRAYED);  // cannot explore clipboard image
		}
	}
	if (m_pCurrentImage != NULL && m_pCurrentImage->IsReduced()) {
		::EnableMenuItem(hMenuTrackPopup, IDM_SAVE, MF_BYCOMMAND | MF_GRAYED);
	}
	if (m_bMovieMode) {
		::EnableMenuItem(hMenuTrackPopup, IDM_SAVE, MF_BYCOMMAND | MF_GRAYED);
		::EnableMenuItem(hMenuTrackPopup, IDM_RELOAD, MF_BYCOMMAND | MF_GRAYED);
		::EnableMenuItem(hMenuTrackPopup, IDM_PRINT, MF_BYCOMMAND | MF_GRAYED);
	} else {
		::DeleteMenu(hMenuTrackPopup, IDM_STOP_MOVIE, MF_BYCOMMAND);
	}

	HMENU hMenuShown = NULL;
	if (eMenu == Menu_Zoom) {
		hMenuShown = menus.CreateZoomMenu();
	} else if (eMenu == Menu_Browse) {
		hMenuShown = menus.CreateBrowseMenu();
	} else {
		HMENU hMenuOpenWith = ::CreatePopupMenu();
		bool bCanOpen = CanOpenWith();
		if (bCanOpen) {
			LoadOpenWith();
			m_pOpenWith->FillMenu(hMenuOpenWith, GetLastOpenWith(), m_pKeyMap->GetKeyStringForCommand(IDM_OPEN_WITH), CNLS::GetString(_T("Choose another app...")));
		}
		hMenuShown = menus.CreateMainMenu(hMenuOpenWith, bCanOpen);
	}

	if (::GetMenuItemCount(hMenuShown) > 0) {
		int nMenuCmd = TrackPopupMenu(pos, hMenuShown, pExcludeRect, TPM_LEFTALIGN, true);
		ExecuteCommand(nMenuCmd);
	}

	::DestroyMenu(hMenu);
}

LRESULT CMainDlg::OnMeasureItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	bHandled = m_pMenuPainter != NULL && m_pMenuPainter->OnMeasureItem(m_hWnd, (MEASUREITEMSTRUCT*)lParam);
	return bHandled;
}

LRESULT CMainDlg::OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled) {
	bHandled = m_pMenuPainter != NULL && m_pMenuPainter->OnDrawItem((DRAWITEMSTRUCT*)lParam);
	return bHandled;
}

LRESULT CMainDlg::OnEnterIdle(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
	if (wParam == MSGF_MENU && m_pMenuPainter != NULL) m_pMenuPainter->OnMenuShown((HWND)lParam);
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnSystemColorsChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled) {
	if (UITheme::Refresh()) {
		UITheme::ApplyToTitleBar(m_hWnd);
		this->Invalidate(FALSE);
	}
	bHandled = FALSE;
	return 0;
}

LRESULT CMainDlg::OnEraseBackground(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled) {
	// prevent erasing background
	bHandled = TRUE;
	return TRUE;
}

LRESULT CMainDlg::OnOK(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	// NOP
	return 0;
}

LRESULT CMainDlg::OnCancel(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	CleanupAndTerminate();
	return 0;
}

///////////////////////////////////////////////////////////////////////////////////
// Static helpers for being called from UI controls
///////////////////////////////////////////////////////////////////////////////////

void CMainDlg::OnExecuteCommand(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CMainDlg*)pContext)->ExecuteCommand(nParameter);
}

bool CMainDlg::IsCurrentImageFitToScreen(void* pContext) {
	CMainDlg* pThis = (CMainDlg*)pContext;
	return fabs(pThis->m_dZoom - pThis->GetZoomFactorForFitToScreen(true)) <= 0.01;
}

///////////////////////////////////////////////////////////////////////////////////
// Private
///////////////////////////////////////////////////////////////////////////////////

void CMainDlg::ExecuteCommand(int nCommand) {
	bool bReduced = m_pCurrentImage != NULL && m_pCurrentImage->IsReduced(); // saving would replace the image by a smaller one
	if (((nCommand == IDM_CHANGESIZE || nCommand == IDM_MIRROR_H || nCommand == IDM_MIRROR_V || nCommand == IDM_PERSPECTIVE) &&
		!m_pModeBarCtl->IsEditingAllowed()) ||
		(bReduced && (nCommand == IDM_SAVE || nCommand == IDM_SAVE_ALLOW_NO_PROMPT || nCommand == IDM_OVERWRITE || nCommand == IDM_ROTATE_90 || nCommand == IDM_ROTATE_270))) {
		m_pModeBarCtl->ShowEditingNotAllowed();
		return;
	}
	if (nCommand == IDM_OPEN_WITH || nCommand == IDM_OPEN_WITH_CHOOSE || (nCommand >= IDM_OPEN_WITH_FIRST && nCommand <= IDM_OPEN_WITH_LAST)) {
		OpenWithOtherProgram(nCommand);
		return;
	}
	CSettingsProvider& sp = CSettingsProvider::This();
	switch (nCommand) {
		case IDM_HELP:
			ShowSettings(SettingsItems::Page_Help);
			break;
		case IDM_MINIMIZE:
			this->ShowWindow(SW_MINIMIZE);
			break;
		case IDM_OPEN:
			OpenFileWithDialog(false, false);
			break;
		case IDM_EXPLORE:
			if (m_pCurrentImage != NULL && m_pCurrentImage->IsClipboardImage()) {
				// don't try to "Explore" path if clipboard image
				break;
			}
			// otherwise, allowed even for invalid file loads
			ExploreFile();
			break;
		case IDM_SAVE:
		case IDM_SAVE_ALLOW_NO_PROMPT:
			if (m_pCurrentImage != NULL) {
				if (nCommand == IDM_SAVE_ALLOW_NO_PROMPT && sp.SaveWithoutPrompt() && !m_pCurrentImage->IsClipboardImage() && !m_pCurrentImage->IsAnnotated()) {
					SaveImageNoPrompt(CurrentFileName(false), NULL, 0, m_pCurrentImage->GetImageFormat());
				} else {
					SaveImage();
				}
			}
			break;
		case IDM_OVERWRITE:
			if (m_pCurrentImage != NULL && !m_bMovieMode) {
				m_pModeBarCtl->Overwrite();
			}
			break;
		case IDM_RELOAD:
			if (m_pCurrentImage != NULL && m_pModeBarCtl->HasUnsavedChanges()) {
				MouseOn();
				if (IDOK != CMessageDlg::ShowButtons(m_hWnd, CNLS::GetString(_T("Reload the image?")), CNLS::GetString(_T("Your unsaved changes will be lost.")), _T(SWIFTPIC_TITLE), MB_ICONWARNING,
					{ { IDOK, CNLS::GetString(_T("Reload")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDOK, IDCANCEL)) {
					break;
				}
			}
			if (m_pFileList != NULL && !m_bMovieMode) {
				m_pFileList->Reload();
				m_pJPEGProvider->ClearUnusedRequests(); // the other files can have been changed, too
				ReloadImage(false);
			}
			break;
		case IDM_PRINT:
			if (m_pCurrentImage != NULL) {
				StopAnimation(); // stop any running animation
				if (!m_pPrintImage->PrintWithPreview(this->m_hWnd, m_pCurrentImage, *m_pImageProcParams, CreateDefaultProcessingFlags(), m_pFileList->Current())) {
					m_pPrintImage->Print(this->m_hWnd, m_pCurrentImage, *m_pImageProcParams, CreateDefaultProcessingFlags(), m_pFileList->Current());
				}
				this->Invalidate(FALSE); // the pixels processed for the screen have been replaced
			}
			break;
		case IDM_COPY: // in original size, not in the size on the screen
		case IDM_COPY_FULL:
			if (m_pCurrentImage != NULL) {
				DWORD nSequenceNumber = ::GetClipboardSequenceNumber();
				CClipboard::CopyFullImageToClipboard(this->m_hWnd, m_pCurrentImage, *m_pImageProcParams, CreateDefaultProcessingFlags(),
					m_pCurrentImage->IsAnnotated() ? NULL : m_pFileList->Current());
				ShowCopyToast(nSequenceNumber, false);
				this->Invalidate(FALSE); // the pixels processed for the screen have been replaced
			}
			break;
		case IDM_PASTE:
			if (::IsClipboardFormatAvailable(CF_DIB)) {
				GotoImage(POS_Clipboard);
			} else if (::IsClipboardFormatAvailable(CF_HDROP) && ::OpenClipboard(m_hWnd)) {
				CString sFile = GetFirstFile((HDROP)::GetClipboardData(CF_HDROP));
				::CloseClipboard();
				if (!sFile.IsEmpty()) OpenFile(sFile, false);
			}
			break;
		case IDM_RENAME:
			RenameCurrentFileWithDialog();
			break;
		case IDM_TOGGLE_ANIMATION:
			ToggleAnimation();
			break;
		case IDM_MOVE_TO_RECYCLE_BIN:
		case IDM_MOVE_TO_RECYCLE_BIN_CONFIRM:
		case IDM_MOVE_TO_RECYCLE_BIN_CONFIRM_PERMANENT_DELETE:
			MouseOn();
			if (m_pCurrentImage != NULL && m_pFileList != NULL && !m_pCurrentImage->IsClipboardImage() && sp.AllowFileDeletion()) {
				LPCTSTR currentFileName = CurrentFileName(false);
				bool hasRecycleBin = CFileList::DriveHasRecycleBin(currentFileName);
				bool noConfirmation = hasRecycleBin && nCommand != IDM_MOVE_TO_RECYCLE_BIN_CONFIRM;
				CString sDetails(currentFileName);
				if (!hasRecycleBin) {
					sDetails += CString(_T("\n\n")) + CNLS::GetString(_T("The file will be deleted permanently, not moved to the Recycle Bin."));
				}
				if (noConfirmation ||
					IDYES == CMessageDlg::ShowButtons(m_hWnd, CNLS::GetString(_T("Delete this file?")), sDetails, _T(SWIFTPIC_TITLE), MB_ICONWARNING,
						{ { IDYES, CNLS::GetString(_T("Delete")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, hasRecycleBin ? IDYES : IDCANCEL, IDCANCEL)) {
					GotoImage(POS_AwayFromCurrent, NO_REQUEST);
					if (m_pFileList->DeleteFile(currentFileName)) {
						m_pFileList->Reload();
						Invalidate();
						GotoImage(POS_Current);
					} else {
						Invalidate();
						if (m_pFileList->Current() == NULL) GotoImage(POS_First);
						else GotoImage(POS_Previous);
					}
				}
			}
			break;
		case IDM_TOGGLE_INFO:
			if (m_pCurrentImage == NULL) {
				break;
			}
			if (m_bFullScreenMode && !IsEditLayout()) {
				CSettingsProvider::This().SaveShowInfoLine(!sp.ShowInfoLine());
				this->Invalidate(FALSE);
				break;
			}
			if (m_bMovieMode) {
				break;
			}
			// in a window: the same as the button in the toolbar
		case IDM_SHOW_FILEINFO:
			// a tab of the side panel
			if (m_pModeBarCtl->GetMode() == CModeBarCtl::Mode_Info) {
				m_pModeBarCtl->SwitchToView();
			} else {
				m_pModeBarCtl->SwitchTo(CModeBarCtl::Mode_Info);
			}
			break;
		case IDM_NEXT:
			if (!IsEditing()) GotoImage(POS_Next);
			break;
		case IDM_PREV:
			if (!IsEditing()) GotoImage(POS_Previous);
			break;
		case IDM_FIRST:
			if (!IsEditing()) GotoImage(POS_First);
			break;
		case IDM_LAST:
			if (!IsEditing()) GotoImage(POS_Last);
			break;
		case IDM_SORT_MOD_DATE:
		case IDM_SORT_NAME:
		case IDM_SORT_RANDOM:
		case IDM_SORT_SIZE:
			m_pFileList->SetSorting(
				(nCommand == IDM_SORT_MOD_DATE) ? Helpers::FS_LastModTime : 
				(nCommand == IDM_SORT_RANDOM) ? Helpers::FS_Random : 
				(nCommand == IDM_SORT_SIZE) ? Helpers::FS_FileSize : Helpers::FS_FileName, m_pFileList->IsSortedAscending());
			sp.SaveSorting(m_pFileList->GetSorting(), m_pFileList->IsSortedAscending());
			if (m_pEXIFDisplayCtl->IsActive()) {
				this->Invalidate(FALSE);
			}
			break;
		case IDM_SORT_ASCENDING:
		case IDM_SORT_DESCENDING:
			m_pFileList->SetSorting(m_pFileList->GetSorting(), nCommand == IDM_SORT_ASCENDING);
			sp.SaveSorting(m_pFileList->GetSorting(), m_pFileList->IsSortedAscending());
			if (m_pEXIFDisplayCtl->IsActive()) {
				this->Invalidate(FALSE);
			}
			break;
		case IDM_STOP_MOVIE:
			StopMovieMode();
			break;
		case IDM_SLIDESHOW_START:
			StartMovieMode();
			break;
		case IDM_EFFECT_NONE:
		case IDM_EFFECT_BLEND:
		case IDM_EFFECT_SLIDE:
			m_eTransitionEffect = (Helpers::ETransitionEffect)(nCommand - IDM_EFFECT_NONE);
			sp.SaveSlideShowTransitionEffect(m_eTransitionEffect);
			break;
		case IDM_ROTATE_90:
		case IDM_ROTATE_270:
			if (m_pCurrentImage != NULL) {
				uint32 nRotationDelta = (nCommand == IDM_ROTATE_90) ? 90 : 270;
				CommitAdjustments();
				m_nRotation = (m_nRotation + nRotationDelta) % 360;
				m_nUserRotation = (m_nUserRotation + nRotationDelta) % 360;
				m_pEditHistory->Rotate(nRotationDelta, GetEditState());
				if (!IsAdjustWindowToImage()) m_dZoom = -1;
				m_bUserZoom = false;
				m_bUserPan = false;
				AdjustWindowToImage(false);
				this->Invalidate(FALSE);
			}
			break;
		case IDM_CHANGESIZE:
			if (m_pCurrentImage != NULL && !m_bMovieMode) { // the slideshow would change the image while the window is shown
				MouseOn();
				CResizeDlg dlgResize(m_pCurrentImage->OrigSize());
				if (dlgResize.DoModal(m_hWnd) == IDOK) {
					HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
					BeginPixelEdit();
					EndPixelEdit(m_pCurrentImage->ResizeOriginalPixels(Resize_SharpenLow, dlgResize.GetNewSize()));
					::SetCursor(hOldCursor);
					this->Invalidate(FALSE);
				}
			}
			break;
		case IDM_THUMBNAILS:
			if (!m_bFullScreenMode && !IsEditLayout()) {
				m_pThumbnailPanelCtl->SetOpen(!m_pThumbnailPanelCtl->IsOpen());
			}
			break;
		case IDM_UNDO:
		case IDM_REDO:
			m_pModeBarCtl->Undo(nCommand == IDM_REDO);
			break;
		case IDM_PERSPECTIVE:
			m_pCropCtl->AbortCropping();
			// uses the place of the crop panel
			if (m_pModeBarCtl->SwitchTo(CModeBarCtl::Mode_Crop) && m_pCropPanelCtl->IsStarted()) {
				GetTiltCorrectionPanelCtl()->SetVisible(true);
			}
			break;
		case IDM_ANNOTATE:
			m_pCropCtl->AbortCropping();
			m_pModeBarCtl->SwitchTo(CModeBarCtl::Mode_Annotate);
			break;
		case IDM_MIRROR_H:
		case IDM_MIRROR_V:
			if (m_pCurrentImage != NULL) {
				CommitAdjustments();
				m_pEditHistory->Mirror(nCommand == IDM_MIRROR_H);
				this->Invalidate(FALSE);
			}
			break;
		case IDM_AUTO_CORRECTION:
			if (m_pCurrentImage != NULL) {
				CommitAdjustments();
				if (!m_pCurrentImage->GetAutoAdjustments(*m_pImageProcParams)) {
					ShowToast(CNLS::GetString(_T("This image needs no correction")));
				}
				CommitAdjustments();
				this->Invalidate(FALSE);
			}
			break;
		case IDM_FIT_TO_SCREEN:
		case IDM_FIT_TO_SCREEN_NO_ENLARGE:
			ResetZoomToFitScreen(nCommand == IDM_FIT_TO_SCREEN, true);
			break;
		case IDM_TOGGLE_FIT_TO_SCREEN_100_PERCENTS:
			if (fabs(m_dZoom - 1) < 0.01) {
				ResetZoomToFitScreen(true, true);
			} else {
				ResetZoomTo100Percents(m_bMouseOn);
			}
			break;
		case IDM_FULL_SCREEN_MODE:
			m_bFullScreenMode = !m_bFullScreenMode;
			m_dZoomAtResizeStart = 1.0;
			UpdateClientRect(); // the panels around the image are different
			if (!m_bFullScreenMode) {
				CRect windowRect;

				this->SetWindowLongW(GWL_STYLE, this->GetWindowLongW(GWL_STYLE) | WS_OVERLAPPEDWINDOW | WS_VISIBLE);

				HICON hIconSmall = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_MAINFRAME), 
					IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
				SetIcon(hIconSmall, FALSE);
				CRect defaultWindowRect = CMultiMonitorSupport::GetDefaultWindowRect();
				double dZoom = -1;
				windowRect = (sp.ExplicitWindowRect() || !m_bAutoFitWndToImage) ?
					defaultWindowRect :
					Helpers::GetWindowRectMatchingImageSize(
						m_hWnd,
						CSize(MIN_WND_WIDTH, MIN_WND_HEIGHT),
						defaultWindowRect.Size(),
						dZoom, m_pCurrentImage, false, true);
				if (m_bMaximizedBeforeFullScreen) {
					m_storedWindowPlacement.showCmd = SW_SHOWMAXIMIZED;
					this->SetWindowPlacement(&m_storedWindowPlacement);
				} else {
					this->SetWindowPos(HWND_TOP, windowRect.left, windowRect.top, windowRect.Width(), windowRect.Height(), SWP_NOZORDER | SWP_NOCOPYBITS);
				}
				this->MouseOn();
			} else {
				m_bMaximizedBeforeFullScreen = IsZoomed() && GetWindowPlacement(&m_storedWindowPlacement);
				if (!IsZoomed() && (sp.ExplicitWindowRect() || !m_bAutoFitWndToImage)) {
					// Save the old window rect to be able to restore it
					CRect rect;
					GetWindowRect(&rect);
					CMultiMonitorSupport::SetDefaultWindowRect(rect);
				}
				HMONITOR hMonitor = ::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST);
				MONITORINFO monitorInfo;
				monitorInfo.cbSize = sizeof(MONITORINFO);
				if (::GetMonitorInfo(hMonitor, &monitorInfo)) {
					CRect monitorRect(&(monitorInfo.rcMonitor));
					this->SetWindowLongW(GWL_STYLE, WS_VISIBLE);
					this->SetWindowPos(HWND_TOP, monitorRect.left, monitorRect.top, monitorRect.Width(), monitorRect.Height(), SWP_NOZORDER | SWP_NOCOPYBITS);
				}
				this->MouseOn();
			}
			m_dZoom = -1;
			StartLowQTimer(ZOOM_TIMEOUT);
			this->SetWindowPos(NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOCOPYBITS | SWP_FRAMECHANGED);
			break;
		case IDM_ALWAYS_ON_TOP:
			ToggleAlwaysOnTop();

			break;
		case IDM_ZOOM_400:
			PerformZoom(4.0, false, m_bMouseOn, true);
			break;
		case IDM_ZOOM_200:
			PerformZoom(2.0, false, m_bMouseOn, true);
			break;
		case IDM_ZOOM_100:
			ResetZoomTo100Percents(m_bMouseOn);
			break;
		case IDM_ZOOM_50:
			PerformZoom(0.5, false, m_bMouseOn, true);
			break;
		case IDM_ZOOM_25:
			PerformZoom(0.25, false, m_bMouseOn, true);
			break;
		case IDM_ZOOM_INC:
		case IDM_ZOOM_DEC:
			PerformZoom((nCommand == IDM_ZOOM_INC) ? 1 : -1, true, m_bMouseOn, true);
			break;
		case IDM_ENLARGE_SMALL_IMAGES:
			sp.SaveAutoZoomMode((sp.AutoZoomMode() == Helpers::ZM_FitToScreen) ? Helpers::ZM_FitToScreenNoZoom : Helpers::ZM_FitToScreen);
			ShowWithDefaultZoom();
			break;
		case IDM_ABOUT:
			ShowSettings(SettingsItems::Page_About);
			break;
		case IDM_EXIT:
			CleanupAndTerminate();
			break;
		case IDM_DEFAULT_ESC:
			if (m_bMovieMode) {
				StopMovieMode(); // stop any running slideshow
			} else if (m_bIsAnimationPlaying) {
				StopAnimation(); // stop any running animation
			} else {
				CleanupAndTerminate();
			}
			break;
		case IDM_ZOOM_SEL:
			ZoomToSelection();
			break;
		case IDM_COPY_SEL:
			if (m_pCurrentImage != NULL) {
				DWORD nSequenceNumber = ::GetClipboardSequenceNumber();
				CClipboard::CopyFullImageToClipboard(this->m_hWnd, m_pCurrentImage, *m_pImageProcParams, 
					CreateDefaultProcessingFlags(),
					m_pCropCtl->GetImageCropRect(), NULL);
				ShowCopyToast(nSequenceNumber, true);
				this->Invalidate(FALSE);
			}
			break;
		case IDM_CROPMODE_FREE:
			m_pCropCtl->SetCropMode(CCropCtl::CM_Free);

			break;
		case IDM_CROPMODE_5_4:
			m_pCropCtl->SetCropRectAR(CSize(5, 4)); // 1.25
			break;
		case IDM_CROPMODE_4_3:
			m_pCropCtl->SetCropRectAR(CSize(4, 3)); // 1.333333333333333333
			break;
		case IDM_CROPMODE_3_2:
			m_pCropCtl->SetCropRectAR(CSize(3, 2)); // 1.5
			break;
		case IDM_CROPMODE_16_9:
			m_pCropCtl->SetCropRectAR(CSize(16, 9)); // 1.777777777777777778
			break;
		case IDM_CROPMODE_2_1:
			m_pCropCtl->SetCropRectAR(CSize(2, 1));
			break;
		case IDM_CROPMODE_1_1:
			m_pCropCtl->SetCropRectAR(CSize(1, 1));
			break;
		case IDM_CROPMODE_IMAGE:
			m_pCropCtl->SetCropMode(CCropCtl::CM_FixedAspectRatioImage);
			break;
		case IDM_MORE_MENU:
			ShowToolbarMenu(Menu_Main, CNavigationPanel::ID_btnMore);
			break;
		case IDM_CROP_MODE:
			m_pModeBarCtl->SwitchTo(CModeBarCtl::Mode_Crop);
			break;
		case IDM_ZOOM_MENU:
			ShowToolbarMenu(Menu_Zoom, CNavigationPanel::ID_btnZoomValue);
			break;
		case IDM_UPDATE:
			if (m_nUpdateProgress == UPDATE_READY) {
				InstallUpdate();
			} else if (m_nUpdateProgress < 0) {
				AskToUpdate(m_nNewVersion);
			}
			break;
		case IDM_BROWSE_MENU:
			ShowToolbarMenu(Menu_Browse, CNavigationPanel::ID_btnCounter);
			break;
		case IDM_ADJUST_PANEL:
			ToggleAdjustPanel();
			break;
		case IDM_SETTINGS:
			ShowSettings(SettingsItems::Page_General);
			break;
	}
	if (m_pAdjustPanelCtl != NULL && ::IsWindow(m_hWnd) && m_pAdjustPanelCtl->IsVisible()) {
		// the command may have changed a state that is shown in the panel
		this->InvalidateRect(m_pAdjustPanelCtl->PanelRect(), FALSE);
	}
}

bool CMainDlg::CanOpenWith() {
	// also possible for files that SwiftPic cannot read
	return !m_bMovieMode && CurrentFileName(false) != NULL && !(m_pCurrentImage != NULL && m_pCurrentImage->IsClipboardImage()) &&
		::GetFileAttributes(CurrentFileName(false)) != INVALID_FILE_ATTRIBUTES;
}

void CMainDlg::LoadOpenWith() {
	m_pOpenWith->Load(CurrentFileName(false), HelpersGUI::ScaleToScreen(CMenuPainter::ICON_SIZE));
}

int CMainDlg::GetLastOpenWith() {
	return m_pOpenWith->Find(CSettingsProvider::This().GetOpenWithProgram());
}

void CMainDlg::OpenWithOtherProgram(int nCommand) {
	if (!CanOpenWith()) {
		return;
	}
	if (nCommand == IDM_OPEN_WITH) {
		LoadOpenWith();
		int nLastUsed = GetLastOpenWith();
		if (nLastUsed >= 0) {
			nCommand = IDM_OPEN_WITH_FIRST + nLastUsed;
		} else {
			// let the user select the program
			MouseOn();
			HMENU hMenu = ::CreatePopupMenu();
			m_pOpenWith->FillMenu(hMenu, -1, _T(""), CNLS::GetString(_T("Choose another app...")));
			CPoint pos(m_nMouseX, m_nMouseY);
			if (!m_clientRect.PtInRect(pos)) {
				pos = m_clientRect.CenterPoint();
			}
			this->ClientToScreen(&pos);
			nCommand = TrackPopupMenu(pos, hMenu);
			::DestroyMenu(hMenu);
		}
	}
	// the other program only gets the file, without the changes that are not saved
	if (nCommand == 0 || !QueryUnsavedChanges()) {
		return;
	}
	CString sFileName(CurrentFileName(false));
	if (nCommand == IDM_OPEN_WITH_CHOOSE) {
		COpenWith::ChooseProgram(m_hWnd, sFileName);
	} else if (m_pOpenWith->Open(nCommand - IDM_OPEN_WITH_FIRST, sFileName)) {
		CSettingsProvider::This().SaveOpenWithProgram(m_pOpenWith->GetId(nCommand - IDM_OPEN_WITH_FIRST));
	} else {
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("The app could not be started.")), _T(SWIFTPIC_TITLE), MB_OK | MB_ICONERROR);
	}
}

void CMainDlg::ExploreFile() {
	if (CurrentFileName(false) == NULL) {
		return;
	}
	ITEMIDLIST* pidl = ILCreateFromPath(CurrentFileName(false));
	if (pidl) {
		// https://docs.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shopenfolderandselectitems
		SHOpenFolderAndSelectItems(pidl, 0, 0, 0);
		ILFree(pidl);
	}
}

static const int MAX_LONG_PATH = 32768; // including the terminating zero

bool CMainDlg::OpenFileWithDialog(bool bFullScreen, bool bAfterStartup) {
	StopMovieMode();
	StopAnimation();
	MouseOn();
	CString sFilter = CString(CNLS::GetString(_T("Images"))) + _T("|") + CFileList::GetSupportedFileEndings() + _T("|") + CNLS::GetString(_T("All Files")) + _T("|*.*|");
	std::vector<TCHAR> fileName(MAX_LONG_PATH);
	if (OpenFileDialog(m_hWnd, m_pFileList->Current(), sFilter, fileName.data(), fileName.size())) {
		OpenFile(fileName.data(), bAfterStartup);
		return true;
	}
	return false;
}

void CMainDlg::OpenFile(LPCTSTR sFileName, bool bAfterStartup) {
	if (!QueryUnsavedChanges()) {
		return;
	}
	StopMovieMode();
	StopAnimation();
	// recreate file list based on image opened
	Helpers::ESorting eOldSorting = m_pFileList->GetSorting();
	bool oOldAscending = m_pFileList->IsSortedAscending();
	delete m_pFileList;
	m_sStartupFile = sFileName;
	m_pFileList = new CFileList(m_sStartupFile, *m_pDirectoryWatcher, eOldSorting, oOldAscending, m_hWnd);
	// free current image and all read ahead images
	InitParametersForNewImage();
	m_pJPEGProvider->NotifyNotUsed(m_pCurrentImage);
	m_pJPEGProvider->ClearAllRequests();
	m_pCurrentImage = NULL;
	CProcessParams processParams = CreateProcessParams(!m_bFullScreenMode && (bAfterStartup || IsAdjustWindowToImage()));
	if (!bAfterStartup) ShowPreviewWhileLoading(processParams);
	m_pCurrentImage = m_pJPEGProvider->RequestImage(m_pFileList, CJPEGProvider::FORWARD,
		m_pFileList->Current(), 0, processParams,
		m_bOutOfMemoryLastImage, m_bExceptionErrorLastImage);
	m_nLastLoadError = GetLoadErrorAfterOpenFile();
	AfterNewImageLoaded(true, false, false);
	if (m_pCurrentImage != NULL && m_pCurrentImage->IsAnimation()) {
		StartAnimation();
	}
	m_startMouse.x = m_startMouse.y = -1;
	m_sSaveDirectory = _T("");
	MouseOff();
	this->Invalidate(FALSE);
}

bool CMainDlg::SaveImage(const Annotations::AnnotationList* pAnnotations, CString* pSavedFileName) {
	if (m_bMovieMode) {
		return false;
	}

	MouseOn();

	if (m_pCropPanelCtl->IsVisible() && m_pCropPanelCtl->HasPendingChanges() && !m_pModeBarCtl->IsAskingToSave()) {
		int nResult = CMessageDlg::ShowButtons(m_hWnd, CNLS::GetString(_T("Apply the crop before saving?")), _T(""), CNLS::GetString(_T("Crop")), MB_ICONQUESTION,
			{ { IDYES, CNLS::GetString(_T("Apply")) }, { IDNO, CNLS::GetString(_T("Discard")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDYES, IDCANCEL);
		if (nResult == IDYES) {
			if (!m_pCropPanelCtl->ApplyPending()) return false;
		} else if (nResult == IDNO) {
			m_pCropPanelCtl->Reset(); // only the frame and the angle
		} else {
			return false;
		}
	}

	CString sCurrentFile;
	if (m_sSaveDirectory.GetLength() == 0) {
		sCurrentFile = CurrentFileName(false);
	} else {
		sCurrentFile = m_sSaveDirectory + CurrentFileName(true);
	}
	int nIndexPoint = sCurrentFile.ReverseFind(_T('.'));
	if (nIndexPoint > 0) {
		sCurrentFile = sCurrentFile.Left(nIndexPoint);
		sCurrentFile += (pAnnotations != NULL || m_pCurrentImage->IsAnnotated()) ? _T("_annotated") : _T("_proc");
	}

	CString sExtension = m_sSaveExtension;
	if (sExtension.IsEmpty()) {
		sExtension = CSettingsProvider::This().DefaultSaveFormat();
	}
	CString sProposedExtension;
	if (m_pCurrentImage->IsTransparent() && !CSaveImage::SupportsAlpha(Helpers::GetImageFormat(_T("x.") + sExtension))) {
		sExtension = sProposedExtension = _T("png"); // keeps the transparency
	}
	CString sFilter = CString(_T("JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|BMP (*.bmp)|*.bmp|PNG (*.png)|*.png|TIFF (*.tiff;*.tif)|*.tiff;*.tif|WEBP (*.webp)|*.webp|WEBP lossless (*.webp)|*.webp|")) +
		CNLS::GetString(_T("All Files")) + _T("|*.*|");
	UINT nFilterIndex = 1;
	if (sExtension.CompareNoCase(_T("bmp")) == 0) {
		nFilterIndex = 2;
	} else if (sExtension.CompareNoCase(_T("png")) == 0) {
		nFilterIndex = 3;
	} else if (sExtension.CompareNoCase(_T("tiff")) == 0 || sExtension.CompareNoCase(_T("tif")) == 0) {
		nFilterIndex = 4;
	} else if (sExtension.CompareNoCase(_T("webp")) == 0) {
		nFilterIndex = m_bUseLosslessWEBP ? 6 : 5;
	}
	std::vector<TCHAR> newFileName(MAX_LONG_PATH);
	TCHAR* sNewFileName = newFileName.data();
	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	EProcessingFlags eFlags = CreateDefaultProcessingFlags();
	__int64 nLosslessSize = 0;
	WIN32_FILE_ATTRIBUTE_DATA fileData;
	CRect savedRect = m_pCropPanelCtl->IsVisible() ? m_pCropPanelCtl->GetPixelRect() : CRect(CPoint(0, 0), m_pCurrentImage->OrigSize());
	if (IsPixelsRotated() && savedRect.Size() == m_pCurrentImage->OrigSize() && CSaveImage::CanSaveLossless(m_pCurrentImage, *m_pImageProcParams, eFlags, pAnnotations) &&
		::GetFileAttributesEx(m_pFileList->Current(), GetFileExInfoStandard, &fileData)) {
		nLosslessSize = ((__int64)fileData.nFileSizeHigh << 32) + fileData.nFileSizeLow;
	}
	CSaveOptions options(m_pCurrentImage, savedRect, *m_pImageProcParams, eFlags, pAnnotations, m_nSaveQuality, nLosslessSize);
	this->Invalidate(FALSE); // the samples have replaced the pixels processed for the screen, they are used to fade the toolbar
	::SetCursor(hOldCursor);
	if (SaveFileDialog(m_hWnd, NULL, sCurrentFile, sExtension, sFilter, nFilterIndex, sNewFileName, newFileName.size(), &options)) {
		m_nSaveQuality = options.Quality;
		m_sSaveDirectory = sNewFileName;
		m_bUseLosslessWEBP = nFilterIndex == 6;
		CString sChosenExtension = m_sSaveDirectory.Right(m_sSaveDirectory.GetLength() - m_sSaveDirectory.ReverseFind(_T('.')) - 1);
		if (sProposedExtension.IsEmpty() || sChosenExtension.CompareNoCase(sProposedExtension) != 0) {
			m_sSaveExtension = sChosenExtension; // else this is only useful for transparent images
		}
		m_sSaveDirectory = m_sSaveDirectory.Left(m_sSaveDirectory.ReverseFind(_T('\\')) + 1);
		if (pSavedFileName != NULL) {
			*pSavedFileName = sNewFileName;
		}
		if (m_pCropPanelCtl->IsVisible() && !m_pCropPanelCtl->ApplyPending()) {
			return false;
		}
		return SaveImageNoPrompt(sNewFileName, pAnnotations, m_nSaveQuality);
	}
	return false;
}

// The pixels are not in the same order as in the file
bool CMainDlg::IsPixelsRotated() {
	return !m_pCurrentImage->IsClipboardImage() && (m_pCurrentImage->IsDestructivelyProcessed() || m_nRotation % 360 != m_nRotationLoaded % 360);
}

bool CMainDlg::SaveImageNoPrompt(LPCTSTR sFileName, const Annotations::AnnotationList* pAnnotations, int nQuality, EImageFormat eFormat) {
	if (m_bMovieMode) {
		return false;
	}

	MouseOn();

	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));	

	// a file that is overwritten keeps its kind of compression
	bool bLosslessWEBP = (eFormat == IF_WEBP) ? WebpReaderWriter::IsLosslessFile(sFileName) : m_bUseLosslessWEBP;
	if (CSaveImage::SaveImage(sFileName, m_pCurrentImage, *m_pImageProcParams, 
		CreateDefaultProcessingFlags(), true, bLosslessWEBP, pAnnotations, IsPixelsRotated() ? m_pFileList->Current() : NULL, nQuality, eFormat)) {
		m_sSavedEdits = GetEditSignature();
		m_pFileList->Reload(); // maybe image is stored to current directory - needs reload
		::SetCursor(hOldCursor);
		Invalidate();
		return true;
	} else {
		::SetCursor(hOldCursor);
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("Error saving file")), 
			CNLS::GetString(_T("Error writing file to disk!")), MB_ICONSTOP | MB_OK);
		return false;
	}
}


void CMainDlg::StartDragging(int nX, int nY, bool bDragWithZoomNavigator) {
	m_startMouse.x = m_startMouse.y = -1;
	m_bDragging = true;
	if (bDragWithZoomNavigator) {
		m_pZoomNavigatorCtl->StartDragging(nX, nY);
	}
	m_nCapturedX = nX;
	m_nCapturedY = nY;
	SetCursorForMoveSection();
	m_pNavPanelCtl->StartNavPanelAnimation(true, true);
}

void CMainDlg::DoDragging() {
	if (m_bDragging && m_pCurrentImage != NULL) {
		int nXDelta = m_nMouseX - m_nCapturedX;
		int nYDelta = m_nMouseY - m_nCapturedY;
		if (!m_bDoDragging && (nXDelta != 0 || nYDelta != 0)) {
			m_bDoDragging = true;
		}
		if (m_pZoomNavigatorCtl->IsDragging()) {
			m_pZoomNavigatorCtl->DoDragging(nXDelta, nYDelta);
		} else {
			if (PerformPan(nXDelta, nYDelta, false)) {
				m_nCapturedX = m_nMouseX;
				m_nCapturedY = m_nMouseY;
			}
		}
	}
}

void CMainDlg::ToggleNavPanelTemporary() {
	if (!GetNavPanelCtl()->IsVisible()) {
		MouseOn();
		GetNavPanelCtl()->ShowNavPanelTemporary();
	} else {
		GetNavPanelCtl()->HideNavPanelTemporary();
	}
}

void CMainDlg::EndDragging() {
	if (!m_bDoDragging && !m_pZoomNavigatorCtl->IsPointInZoomNavigatorThumbnail(CPoint(m_nMouseX, m_nMouseY))) {
		ToggleNavPanelTemporary();
	}
	m_bDragging = false;
	m_bDoDragging = false;
	m_pZoomNavigatorCtl->EndDragging();
	if (m_pCurrentImage != NULL) {
		m_pCurrentImage->VerifyDIBPixelsCreated();
	}
	if (m_DIBOffsets != CPoint(0, 0)) {
		Invalidate(FALSE);
	} else {
		this->InvalidateRect(m_pNavPanelCtl->PanelRect(), FALSE);
	}
	SetCursorForMoveSection();
}

void CMainDlg::GotoImage(EImagePosition ePos) {
	GotoImage(ePos, 0);
}

void CMainDlg::GotoImage(EImagePosition ePos, int nFlags) {
	// not when reloading or after deleting the image
	if ((ePos == POS_First || ePos == POS_Last || ePos == POS_Next || ePos == POS_Previous || ePos == POS_Clipboard || ePos == POS_File) &&
		!QueryUnsavedChanges()) {
		return;
	}

	// Timer handling for slideshows
	if (ePos == POS_Next || ePos == POS_NextSlideShow || (ePos == POS_Previous && m_bMovieMode)) {
		if (m_nCurrentTimeout > 0) {
			StartSlideShowTimer(m_nCurrentTimeout);
		}
		StopAnimation();
	} else if (ePos != POS_NextAnimation) {
		StopMovieMode();
		StopAnimation();
	}

	m_pCropCtl->CancelCropping(); // cancel any running crop

	int nFrameIndex = 0;
	bool bCheckIfSameImage = true;
	m_pFileList->SetCheckpoint();
	int nOldFrameIndex = (m_pCurrentImage == NULL) ? 0 : m_pCurrentImage->FrameIndex();
	CJPEGProvider::EReadAheadDirection eDirection = CJPEGProvider::FORWARD;
	switch (ePos) {
		case POS_First:
			m_pFileList->First();
			break;
		case POS_Last:
			m_pFileList->Last();
			break;
		case POS_File:
			m_pFileList->GotoFile(m_sFileToGoto);
			break;
		case POS_Next:
		case POS_NextAnimation:
			{
				bool bGotoNextImage = true;
				nFrameIndex = Helpers::GetFrameIndex(m_pCurrentImage, true, ePos == POS_NextAnimation, bGotoNextImage);
				if (bGotoNextImage) m_pFileList->Next();
				break;
			}
		case POS_NextSlideShow:
			m_pFileList->Next();
			break;
		case POS_Previous:
			{
				bool bGotoPrevImage;
				nFrameIndex = Helpers::GetFrameIndex(m_pCurrentImage, false, false, bGotoPrevImage);
				if (bGotoPrevImage) m_pFileList->Prev();
				eDirection = CJPEGProvider::BACKWARD;
				break;
			}
		case POS_Current:
		case POS_Clipboard:
			bCheckIfSameImage = false; // do something even when not moving iterator on filelist
			break;
		case POS_AwayFromCurrent:
			m_pFileList->AwayFromCurrent();
			break;
	}

	if (bCheckIfSameImage && nOldFrameIndex == nFrameIndex && !m_pFileList->ChangedSinceCheckpoint()) {
		if (CSettingsProvider::This().FlashWindowAlert()) {
			// Flash window to notify user
			FlashWindow(TRUE);  // https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-flashwindow
		}

		if (CSettingsProvider::This().BeepSoundAlert()) {
			// Use the system's default beep sound
			MessageBeep(0xFFFFFFFF);  // https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messagebeep
		}

		return; // not placed on a new image, don't do anything
	}

	if (ePos != POS_Current && ePos != POS_NextAnimation && ePos != POS_Clipboard && ePos != POS_AwayFromCurrent && ePos != POS_File) {
		MouseOff();
	}

	if (nFlags & KEEP_PARAMETERS) {
		if (!(m_bUserZoom || IsAdjustWindowToImage())) {
			m_dZoom = -1;
		}
	} else {
		InitParametersForNewImage();
	}
	m_pJPEGProvider->NotifyNotUsed(m_pCurrentImage);
	if (ePos == POS_Current || ePos == POS_AwayFromCurrent) {
		m_pJPEGProvider->ClearRequest(m_pCurrentImage, ePos == POS_AwayFromCurrent);
	}
	m_pCurrentImage = NULL;

	// do not perform a new image request if flagged
	if (nFlags & NO_REQUEST) {
		return;
	}

	CProcessParams procParams = CreateProcessParams(false);
	if (nFlags & KEEP_PARAMETERS) {
		procParams.ProcFlags = SetProcessingFlag(procParams.ProcFlags, PFLAG_KeepParams, true);
	}
	if (ePos == POS_Clipboard) {
		m_pCurrentImage = CClipboard::PasteImageFromClipboard(m_hWnd, procParams.ImageProcParams, procParams.ProcFlags);
		if (m_pCurrentImage != NULL) {
			m_pCurrentImage->SetFileDependentProcessParams(_T("_cbrd_"), &procParams);
			m_nLastLoadError = HelpersGUI::FileLoad_Ok;
		} else {
			m_nLastLoadError = HelpersGUI::FileLoad_PasteFromClipboardFailed;
		}
	} else {
		if (nFlags == 0 && nFrameIndex == 0 && ePos != POS_Current && ePos != POS_AwayFromCurrent && ePos != POS_NextSlideShow) {
			ShowPreviewWhileLoading(procParams);
		}
		m_pCurrentImage = m_pJPEGProvider->RequestImage(m_pFileList, (ePos == POS_AwayFromCurrent) ? CJPEGProvider::NONE : eDirection,  
			m_pFileList->Current(), nFrameIndex, procParams,
			m_bOutOfMemoryLastImage, m_bExceptionErrorLastImage);
		m_nLastLoadError = (m_pCurrentImage == NULL) ? ((m_pFileList->Current() == NULL) ? HelpersGUI::FileLoad_NoFilesInDirectory : HelpersGUI::FileLoad_LoadError) : HelpersGUI::FileLoad_Ok;
	}
	double minimalDisplayTime = CSettingsProvider::This().MinimalDisplayTime();
	bool bSynchronize = (nFlags & KEEP_PARAMETERS) == 0;
	AfterNewImageLoaded(bSynchronize, false, minimalDisplayTime > 0);

	// if it is an animation (currently only animated GIF) start movie automatically
	if (m_pCurrentImage != NULL && m_pCurrentImage->IsAnimation()) {
		if (m_bIsAnimationPlaying) {
			AdjustAnimationFrameTime();
		} else {
			StartAnimation();
		}
	}

	// Sleep if a minimal display time is defined
	double currentTime = Helpers::GetExactTickCount();
	if (ePos == POS_Next || ePos == POS_Previous) {
		double imageTime = currentTime - m_dLastImageDisplayTime;
		if (minimalDisplayTime > 0 && (imageTime < minimalDisplayTime)) ::Sleep((int)(minimalDisplayTime - imageTime));
	}
	m_dLastImageDisplayTime = Helpers::GetExactTickCount();

	// Do that now when using a minimal display time, as it has been skipped in AfterNewImageLoaded() to avoid wrong display during the ::Sleep()
	if (minimalDisplayTime > 0 && bSynchronize && !m_bIsAnimationPlaying) {
		AdjustWindowToImage(false);
	}

	if (((nFlags & NO_UPDATE_WINDOW) == 0) && !(ePos == POS_NextSlideShow && UseSlideShowTransitionEffect())) {
		this->Invalidate(FALSE);
		// this will force to wait until really redrawn, preventing to process images but do not show them
		this->UpdateWindow();
	}

	// Remove the messages of a key that is held down, to stop as soon as it is released. A key that was pressed again is not lost.
	if (!(nFlags & NO_REMOVE_KEY_MSG)) {
		const LPARAM KEY_WAS_DOWN = 1 << 30;
		MSG msg;
		while (::PeekMessage(&msg, this->m_hWnd, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE)) {
			if ((msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) && (msg.lParam & KEY_WAS_DOWN) == 0) {
				break;
			}
			::PeekMessage(&msg, this->m_hWnd, msg.message, msg.message, PM_REMOVE);
		}
	}
}

void CMainDlg::GotoFile(LPCTSTR sFileName) {
	bool bShown = m_pCurrentImage != NULL && !m_pCurrentImage->IsClipboardImage();
	if (bShown && m_pFileList->Current() != NULL && _tcsicmp(m_pFileList->Current(), sFileName) == 0) {
		return;
	}
	m_sFileToGoto = sFileName;
	GotoImage(POS_File);
}

void CMainDlg::ReloadImage(bool keepParameters, bool updateWindow) {
	int flags = keepParameters ? KEEP_PARAMETERS : 0;
	GotoImage(CMainDlg::POS_Current, updateWindow ? flags : flags | NO_UPDATE_WINDOW);
}

// returns true on success, false if nothing was done
bool CMainDlg::PerformZoom(double dValue, bool bExponent, bool bZoomToMouse, bool bAdjustWindowToImage) {
	double dOldZoom = m_dZoom;
	m_bUserZoom = true;
	m_isUserFitToScreen = false;
	m_bFitNewImages = false;
	if (bExponent) {
		m_dZoom = m_dZoom * pow(m_dZoomMult, dValue);
	} else {
		m_dZoom = dValue;
	}

	if (m_pCurrentImage == NULL) {
		m_dZoom = max(Helpers::ZoomMin, min(Helpers::ZoomMax, m_dZoom));
		return true;
	}

	double dZoomMin = max(0.0001, min(Helpers::ZoomMin, GetZoomFactorForFitToScreen(false) * 0.5));
	m_dZoom = max(dZoomMin, min(Helpers::ZoomMax, m_dZoom));

	// always try to snap to 100%... aka if within 1% of 100%, snap exactly to it
	if (abs(m_dZoom - 1.0) < 0.01) {
		m_dZoom = 1.0;
	}

	// only pause on some percent if enabled
	double pauseAtZoom = CSettingsProvider::This().ZoomPauseFactor();
	if (pauseAtZoom != 0) {
		// snap to zoom factor... aka if within 1% of the set zoom factor, snap exactly to it
		// skip it if the zoom factor is 100% since it's already checked above - save one expensive calculation of abs()
		if (pauseAtZoom != 1 && abs(m_dZoom - pauseAtZoom) < 0.01) {
			m_dZoom = pauseAtZoom;
		}

		if ((dOldZoom - pauseAtZoom) * (m_dZoom - pauseAtZoom) <= 0 && m_bInZooming && !m_bZoomMode) {
			// make a stop at 100 % (or whatever % is configured)
			m_dZoom = pauseAtZoom;
		}
	}

	// Never create images more than 65535 pixels wide or high - the basic processing cannot handle it
	int nOldXSize = (int)(m_pCurrentImage->OrigWidth() * dOldZoom + 0.5);
	int nOldYSize = (int)(m_pCurrentImage->OrigHeight() * dOldZoom + 0.5);
	int nNewXSize = (int)(m_pCurrentImage->OrigWidth() * m_dZoom + 0.5);
	int nNewYSize = (int)(m_pCurrentImage->OrigHeight() * m_dZoom + 0.5);
	if (nNewXSize > 65535 || nNewYSize > 65535) {
		double dFac = 65535.0/max(nNewXSize, nNewYSize);
		m_dZoom = m_dZoom*dFac;
		nNewXSize = (int)(m_pCurrentImage->OrigWidth() * m_dZoom + 0.5);
		nNewYSize = (int)(m_pCurrentImage->OrigHeight() * m_dZoom + 0.5);
	}

#ifdef DEBUG
	CString a; a.Format(_T("dZoom dOldZoom: %f %f\n"), m_dZoom, dOldZoom);
	::OutputDebugString(a);
#endif

	// because we've increased/decreased to the maximum zoom allowed,
	// only actually perform the zoom if the old and new dimensions differ
	// the float arithmetic doesn't always come up with the same answer, but the new sizes can be directly compared
	if (nNewXSize == nOldXSize && nNewYSize == nOldYSize) {
		// because there's rounding errors, it is possible to get stuck zooming out from fractional zoom,
		// due to the new/old size being the same, but the zoom factor still changing
		// hence, only reset the zoom value IF when zooming out (aka, it is getting smaller)
		//
		// when zooming in, do not set the old zoom value so that it can "escape" the initial few steps where
		// the zoom ratio has changed, but the size is still the same, due to rounding errors
		if (bExponent && dValue < 0) {
			// zooming out
			// NOTE: this gets triggered on pauseAtZoom
			m_dZoom = dOldZoom;  // restore previous zoom value
		}
		// zooming in does not require restoring the previous zoom value
		// because the code which checks the 65535 will re-scale the zoom factor to ensure it never exceeds 65535

		return false; // then do nothing
	}


	if (bZoomToMouse) {
		// zoom to mouse
		int nCenterX = (m_bZoomMode ? m_nCapturedX : m_nMouseX) - m_clientRect.left;
		int nCenterY = (m_bZoomMode ? m_nCapturedY : m_nMouseY) - m_clientRect.top;
		int nOldX = nOldXSize/2 - m_clientRect.Width()/2 + nCenterX - m_offsets.x;
		int nOldY = nOldYSize/2 - m_clientRect.Height()/2 + nCenterY - m_offsets.y;
		double dFac = m_dZoom/dOldZoom;
		m_offsets.x = Helpers::RoundToInt(nNewXSize/2 - m_clientRect.Width()/2 + nCenterX - nOldX*dFac);
		m_offsets.y = Helpers::RoundToInt(nNewYSize/2 - m_clientRect.Height()/2 + nCenterY - nOldY*dFac);
	} else {
		// zoom to center
		m_offsets.x = (int) (m_offsets.x*m_dZoom/dOldZoom);
		m_offsets.y = (int) (m_offsets.y*m_dZoom/dOldZoom);
	}

	m_bInZooming = true;
	StartLowQTimer(ZOOM_TIMEOUT);
	if (fabs(dOldZoom - m_dZoom) > 0.0001 || m_bZoomMode) {
		this->Invalidate(FALSE);
		if (bAdjustWindowToImage) {
			AdjustWindowToImage(false);
		}
	}

	return true;
}

bool CMainDlg::PerformPan(int dx, int dy, bool bAbsolute) {
	if ((m_virtualImageSize.cx > 0 && m_virtualImageSize.cx > m_clientRect.Width()) ||
		(m_virtualImageSize.cy > 0 && m_virtualImageSize.cy > m_clientRect.Height())) {
		if (bAbsolute) {
			m_offsets = CPoint(dx, dy);
		} else {
			m_offsets = CPoint(m_offsets.x + dx, m_offsets.y + dy);
		}
		m_bUserPan = true;

		this->Invalidate(FALSE);
		return true;
	}
	return false;
}

void CMainDlg::ZoomToSelection() {
	CRect zoomRect(m_pCropCtl->GetImageCropRect());
	if (zoomRect.Width() > 0 && zoomRect.Height() > 0 && m_pCurrentImage != NULL) {
		float fZoom;
		CPoint offsets;
		Helpers::GetZoomParameters(fZoom, offsets, m_pCurrentImage->OrigSize(), m_clientRect.Size(), zoomRect);
		if (fZoom > 0) {
			// if PerformZoom returns false, the zoom rect was invalid, don't move the offsets
			if (PerformZoom(fZoom, false, m_bMouseOn, false)) {
				m_offsets = offsets;
				m_bUserPan = true;
			}
		}
	}
}

double CMainDlg::GetZoomFactorForFitToScreen(bool bAllowEnlarge) {
	if (m_pCurrentImage != NULL) {
		double dZoom;
		Helpers::GetImageRect(m_pCurrentImage->FullSize().cx, m_pCurrentImage->FullSize().cy, 
			m_clientRect.Width(), m_clientRect.Height(), true, dZoom);
		double dZoomMax = bAllowEnlarge ? Helpers::ZoomMax : max(1.0, m_dZoomAtResizeStart);
		return max(0.0001, min(dZoomMax, dZoom));
	} else {
		return 1.0;
	}
}

void CMainDlg::ResetZoomToFitScreen(bool bAllowEnlarge, bool bAdjustWindowSize) {
	m_isUserFitToScreen = false;
	if (m_pCurrentImage != NULL) {
		if (bAdjustWindowSize && !m_bFullScreenMode && !IsZoomed() && m_bAutoFitWndToImage && !IsEditLayout()) {
			m_dZoom = bAllowEnlarge ? Helpers::ZoomMax : 1;
			CRect wndRect = Helpers::GetWindowRectMatchingImageSize(m_hWnd, CSize(MIN_WND_WIDTH, MIN_WND_HEIGHT), HUGE_SIZE, m_dZoom, m_pCurrentImage, false, true);
			if (m_dZoom <= 1) {
				m_dZoom = -1;
			}
			m_bResizeForNewImage = true;
			this->SetWindowPos(HWND_TOP, wndRect.left, wndRect.top, wndRect.Width(), wndRect.Height(), SWP_NOZORDER | SWP_NOCOPYBITS);
			UpdateClientRect();
			m_bResizeForNewImage = false;
			this->Invalidate(FALSE);
		} else {
			double dOldZoom = m_dZoom;
			m_dZoom = GetZoomFactorForFitToScreen(bAllowEnlarge);
			if (bAllowEnlarge && !IsAdjustWindowToImage()) {
				m_isUserFitToScreen = true;
				if (m_dZoom > 1.001) m_bFitNewImages = true; // large images are always fitted
				m_dZoom = -1;
			}
			m_bUserZoom = m_dZoom > 1.0;
			m_bUserPan = false;
			if (fabs(dOldZoom - m_dZoom) > 0.01) {
				this->Invalidate(FALSE);
			}
		}
	}
}

Helpers::EAutoZoomMode CMainDlg::GetAutoZoomMode() {
	return m_bFitNewImages ? Helpers::ZM_FitToScreen : CSettingsProvider::This().AutoZoomMode();
}

// The zoom that a new image has
void CMainDlg::ShowWithDefaultZoom() {
	m_isUserFitToScreen = false;
	m_bFitNewImages = false;
	m_bUserZoom = false;
	m_dZoom = -1.0;
	m_offsets = CPoint(0, 0);
	this->Invalidate(FALSE);
	AdjustWindowToImage(false);
}

void CMainDlg::ResetZoomTo100Percents(bool bZoomToMouse) {
	m_bFitNewImages = false;
	if (m_pCurrentImage != NULL && fabs(m_dZoom - 1) > 0.01) {
		// the current design (unless changed) cursor always shows in windowed mode, so always zoom to cursor when not fullscreen
		PerformZoom(1.0, false, bZoomToMouse || !m_bFullScreenMode, true);
	}
}

CProcessParams CMainDlg::CreateProcessParams(bool bNoProcessingAfterLoad) {
	int nClientWidth = m_clientRect.Width();
	int nClientHeight = m_clientRect.Height();
	if (nClientWidth == 0 && nClientHeight == 0) {
		CRect rect = CMultiMonitorSupport::GetMonitorRect(m_hWnd);
		nClientWidth = rect.Width();
		nClientHeight = rect.Height();
	}
	Helpers::EAutoZoomMode eAutoZoomMode = GetAutoZoomMode();
	if (IsAdjustWindowToImage() && !bNoProcessingAfterLoad) {
		CSize maxClientSize = Helpers::GetMaxClientSize(m_hWnd);
		nClientWidth = maxClientSize.cx;
		nClientHeight = maxClientSize.cy;
		eAutoZoomMode = Helpers::ZM_FitToScreenNoZoom;
	}
	if (m_bKeepParams) {
		double dOldLightenShadows = m_pImageProcParamsKept->LightenShadows;
		*m_pImageProcParamsKept = *m_pImageProcParams;
		// when last image was detected as sunset or nightshot, do not take this value for next image
		if (m_bCurrentImageIsSpecialProcessing && m_pImageProcParams->LightenShadows == m_dCurrentInitialLightenShadows) {
			m_pImageProcParamsKept->LightenShadows = dOldLightenShadows;
		}
		m_eProcessingFlagsKept = CreateProcessingFlags(m_bHQResampling, m_bAutoContrast, false, m_bLDC, m_bKeepParams, m_bLandscapeMode);
		m_dZoomKept = (m_bUserZoom || IsAdjustWindowToImage()) ? m_dZoom : -1;
		m_offsetKept = m_bUserPan ? m_offsets : CPoint(0, 0);
		if (m_isUserFitToScreen && !IsAdjustWindowToImage()) { eAutoZoomMode = Helpers::ZM_FitToScreen; }

		return CProcessParams(nClientWidth, nClientHeight,
			CMultiMonitorSupport::GetMonitorRect(m_hWnd).Size(),
			CRotationParams(0),
			m_nUserRotation,
			m_dZoomKept,
			eAutoZoomMode,
			m_offsetKept,
			_SetLandscapeModeParams(m_bLandscapeMode, *m_pImageProcParamsKept), 
			SetProcessingFlag(_SetLandscapeModeFlags(m_eProcessingFlagsKept), PFLAG_NoProcessingAfterLoad, bNoProcessingAfterLoad));
	} else {
		m_isUserFitToScreen = false;
		CSettingsProvider& sp = CSettingsProvider::This();
		return CProcessParams(nClientWidth, nClientHeight, 
			CMultiMonitorSupport::GetMonitorRect(m_hWnd).Size(),
			CRotationParams(0), 0, -1, eAutoZoomMode, CPoint(0, 0),
			_SetLandscapeModeParams(m_bLandscapeMode, GetDefaultProcessingParams()),
			SetProcessingFlag(_SetLandscapeModeFlags(GetDefaultProcessingFlags(m_bLandscapeMode)), PFLAG_NoProcessingAfterLoad, bNoProcessingAfterLoad));
	}
}

void CMainDlg::ResetParamsToDefault() {
	CSettingsProvider& sp = CSettingsProvider::This();
	m_nRotation = 0;
	m_nUserRotation = 0;
	m_dZoom = m_dZoomMult = -1.0;
	m_offsets = CPoint(0, 0);
	m_bUserZoom = false;
	m_bUserPan = false;
	*m_pImageProcParams = GetDefaultProcessingParams();
	InitFromProcessingFlags(GetDefaultProcessingFlags(m_bLandscapeMode), m_bHQResampling, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, m_bLandscapeMode);
}

void CMainDlg::ResetAdjustments() {
	if (m_pCurrentImage == NULL) {
		return;
	}
	m_bLandscapeMode = false;
	EProcessingFlags eProcFlags = GetDefaultProcessingFlags(false);
	CImageProcessingParams params = GetDefaultProcessingParams();
	if (m_pFileList->Current() != NULL) {
		m_pCurrentImage->GetFileParams(m_pFileList->Current(), eProcFlags, params);
	}
	m_bLDC = GetProcessingFlag(eProcFlags, PFLAG_LDC);
	m_bAutoContrast = GetProcessingFlag(eProcFlags, PFLAG_AutoContrast);
	m_bAutoContrastSection = false;
	*m_pImageProcParams = params;
	this->Invalidate(FALSE);
}

void CMainDlg::RenameCurrentFileWithDialog() {
	if (m_pCurrentImage == NULL || m_pCurrentImage->IsClipboardImage() || m_bMovieMode || m_pPanelMgr->IsModalPanelShown() ||
		m_pFileList->CurrentFileTitle() == NULL || m_pFileList->IsSlideShowList()) {
		return;
	}
	MouseOn();
	CString sFileTitle(m_pFileList->CurrentFileTitle());
	CRenameDlg dlgRename(sFileTitle);
	if (dlgRename.DoModal(m_hWnd) == IDOK && !dlgRename.GetNewFileTitle().IsEmpty() && dlgRename.GetNewFileTitle() != sFileTitle) {
		RenameCurrentFile(dlgRename.GetNewFileTitle());
		this->Invalidate(FALSE);
	}
}

void CMainDlg::RenameCurrentFile(LPCTSTR sNewFileTitle) {
	LPCTSTR sCurrentFileName = m_pFileList->Current();
	if (sCurrentFileName == NULL) {
		return;
	}

	DWORD nAttributes = ::GetFileAttributes(sCurrentFileName);
	if (nAttributes & FILE_ATTRIBUTE_READONLY) {
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("The file is read-only!")), CNLS::GetString(_T("Can't rename file")), MB_OK | MB_ICONSTOP);
		return;
	}
	if (_tcschr(sNewFileTitle, _T('\\')) != NULL) {
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("New name contains backslash character!")), CNLS::GetString(_T("Can't rename file")), MB_OK | MB_ICONSTOP);
		return;
	}

	CString sNewFileName = sNewFileTitle;
	if (_tcschr(sNewFileTitle, _T('.')) == NULL) {
		// no ending given, take the one from original file
		LPCTSTR sEndingOld = _tcsrchr(sCurrentFileName, _T('.'));
		if (sEndingOld != NULL) {
			sNewFileName += sEndingOld;
		}
	}
	LPCTSTR sPosOld = _tcsrchr(sCurrentFileName, _T('\\'));
	int nNumChrDir = (sPosOld == NULL) ? 0 : (int)(sPosOld - sCurrentFileName);
	sNewFileName = CString(sCurrentFileName, nNumChrDir) + _T('\\') + sNewFileName;

	// Rename the file
	if (!::MoveFileEx(sCurrentFileName, sNewFileName, 0)) {
		CString sError(CNLS::GetString(_T("Renaming file failed!")));
		DWORD lastError = ::GetLastError();
		LPTSTR lpMsgBuf = NULL;
		::FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM, NULL, lastError,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR) &lpMsgBuf, 0, NULL);
		sError += _T("\n");
		sError += CNLS::GetString(_T("Reason:")); sError += _T(" ");
		sError += lpMsgBuf;
		LocalFree(lpMsgBuf);
		CMessageDlg::Show(m_hWnd, sError, CNLS::GetString(_T("Can't rename file")), MB_OK | MB_ICONSTOP);
		return;
	}

	// Tell that file was renamed to JPEG Provider and file list
	CString sCurFileName(sCurrentFileName); // copy, ptr will be replaced
	m_pFileList->FileHasRenamed(sCurFileName, sNewFileName);
	m_pJPEGProvider->FileHasRenamed(sCurFileName, sNewFileName);

	// Needs to update filename
	if (m_pEXIFDisplayCtl->IsActive()) {
		Invalidate(FALSE);
	}
	UpdateWindowTitle();
}

void CMainDlg::StartSlideShowTimer(int nMilliSeconds) {
	m_nCurrentTimeout = nMilliSeconds;
	::SetTimer(this->m_hWnd, SLIDESHOW_TIMER_EVENT_ID, nMilliSeconds, NULL);
	m_pNavPanelCtl->EndNavPanelAnimation();
	m_nLastSlideShowImageTickCount = ::GetTickCount();
}

void CMainDlg::StopSlideShowTimer(void) {
	if (m_nCurrentTimeout > 0) {
		m_nCurrentTimeout = 0;
		::KillTimer(this->m_hWnd, SLIDESHOW_TIMER_EVENT_ID);
	}
}

void CMainDlg::SetSecondsPerImage(int nSeconds) {
	if (!m_bMovieMode) {
		return;
	}
	m_nSlideshowSeconds = nSeconds;
	CSettingsProvider::This().SaveSlideshowSeconds(nSeconds);
	if (!IsSlideShowPaused()) {
		StartSlideShowTimer(1000 * nSeconds); // the current image is shown for the new time from now on
	}
}

void CMainDlg::PauseSlideShow(bool bPause) {
	if (m_bMovieMode) {
		if (bPause) {
			StopSlideShowTimer();
		} else {
			StartSlideShowTimer(1000 * m_nSlideshowSeconds);
		}
	}
}

void CMainDlg::StartMovieMode() {
	if (!QueryUnsavedChanges()) {
		return;
	}
	m_bMovieMode = true;
	StartSlideShowTimer(1000 * m_nSlideshowSeconds);
	AfterNewImageLoaded(false, false, false);
	Invalidate(FALSE);
}

void CMainDlg::SetKeepParams(bool bKeep) {
	if (bKeep == m_bKeepParams) {
		return;
	}
	m_bKeepParams = bKeep;
	if (m_bKeepParams) {
		*m_pImageProcParamsKept = *m_pImageProcParams;
		m_eProcessingFlagsKept = CreateProcessingFlags(m_bHQResampling, m_bAutoContrast, false, m_bLDC, m_bKeepParams, m_bLandscapeMode);
		m_dZoomKept = (m_bUserZoom || IsAdjustWindowToImage()) ? m_dZoom : -1;
		m_offsetKept = m_bUserPan ? m_offsets : CPoint(0, 0);
	}
}

void CMainDlg::StopMovieMode() {
	if (m_bMovieMode) {
		m_bMovieMode = false;
		StopSlideShowTimer();
		AfterNewImageLoaded(false, false, false);
		this->Invalidate(FALSE);
	}
}

void CMainDlg::StartLowQTimer(int nTimeout) {
	m_bTemporaryLowQ = true;
	::KillTimer(this->m_hWnd, ZOOM_TIMER_EVENT_ID);
	::SetTimer(this->m_hWnd, ZOOM_TIMER_EVENT_ID, nTimeout, NULL);
}

void CMainDlg::MouseOff() {
	if (m_bMouseOn) {
		if (m_nMouseY < m_clientRect.bottom - m_pBottomAnchor->PanelRect().Height() && 
			!IsPointInDockedPanel(CPoint(m_nMouseX, m_nMouseY)) &&
			!m_bInTrackPopupMenu && !m_pSlideshowPanelCtl->IsVisible() &&
			!m_pPreviousArrowCtl->IsMouseOnArrow() && !m_pNextArrowCtl->IsMouseOnArrow() && !m_pNavPanelCtl->PanelRect().PtInRect(CPoint(m_nMouseX, m_nMouseY))) {
			if (m_bFullScreenMode) {
				// cursor only hides when in full screen mode
				while (::ShowCursor(FALSE) >= 0);
			}
			m_startMouse.x = m_startMouse.y = -1;
			m_bMouseOn = false;
		}
		this->InvalidateRect(m_pNavPanelCtl->PanelRect(), FALSE);
	}
}

void CMainDlg::MouseOn() {
	if (!m_bMouseOn) {
		::ShowCursor(TRUE);
		m_bMouseOn = true;
		if (m_pNavPanelCtl != NULL) { // can be called very early
			this->InvalidateRect(m_pNavPanelCtl->PanelRect(), FALSE);
		}
	}
}

void CMainDlg::InitParametersForNewImage() {
	if (!m_bKeepParams) {
		ResetParamsToDefault();
	} else if (!(m_bUserZoom || IsAdjustWindowToImage())) {
		m_dZoom = -1;
	}

	m_bAutoContrastSection = false;
	*m_pImageProcParams2 = GetNoProcessingParams();
	m_eProcessingFlags2 = PFLAG_HighQualityResampling;

	if (!m_bIsAnimationPlaying) {
		m_bInZooming = m_bTemporaryLowQ = m_bShowZoomFactor = false;
	}
}

void CMainDlg::AfterNewImageLoaded(bool bSynchronize, bool bAfterStartup, bool noAdjustWindow) {
	UpdateClientRect(); // there is no bottom bar on the start page
	UpdateWindowTitle();
	m_pDirectoryWatcher->SetCurrentFile(CurrentFileName(false));
	if (!m_bIsAnimationPlaying) m_pNavPanelCtl->HideNavPanelTemporary();
	m_pPanelMgr->AfterNewImageLoaded();
	m_pModeBarCtl->AfterImageChanged();
	m_pCropCtl->AbortCropping();
	m_sSavedEdits.Empty();
	if (bSynchronize) {
		// after loading an image, the per image processing parameters must be synchronized with
		// the current processing parameters
		bool bLastWasSpecialProcessing = m_bCurrentImageIsSpecialProcessing;
		m_bCurrentImageIsSpecialProcessing = false;
		if (m_pCurrentImage != NULL) {
			m_dCurrentInitialLightenShadows = m_pCurrentImage->GetInitialProcessParams().LightenShadows;
			m_bCurrentImageIsSpecialProcessing = m_pCurrentImage->GetLightenShadowFactor() != 1.0f;
			if (!m_bKeepParams) {
				m_bHQResampling = GetProcessingFlag(m_pCurrentImage->GetInitialProcessFlags(), PFLAG_HighQualityResampling);
				m_bAutoContrast = GetProcessingFlag(m_pCurrentImage->GetInitialProcessFlags(), PFLAG_AutoContrast);
				m_bLDC = GetProcessingFlag(m_pCurrentImage->GetInitialProcessFlags(), PFLAG_LDC);

				m_nRotation = m_pCurrentImage->GetInitialRotation();
				m_dZoom = m_pCurrentImage->GetInititialZoom();
				m_offsets = m_pCurrentImage->GetInitialOffsets();

				*m_pImageProcParams = m_pCurrentImage->GetInitialProcessParams();
			} else if (m_bCurrentImageIsSpecialProcessing && m_bKeepParams) {
				// set this factor, no matter if we keep parameters
				m_pImageProcParams->LightenShadows = m_pCurrentImage->GetInitialProcessParams().LightenShadows;
			} else if (bLastWasSpecialProcessing && m_bKeepParams) {
				// take kept value when last was special processing as the special processing value is not usable
				m_pImageProcParams->LightenShadows = m_pImageProcParamsKept->LightenShadows;
			}
			if (m_bKeepParams) {
				m_nRotation = m_pCurrentImage->GetInitialRotation() + m_nUserRotation;
			}
			*m_pImageProcParamsLoaded = *m_pImageProcParams;
			m_eProcessingFlagsLoaded = CreateDefaultProcessingFlags();
			m_nRotationLoaded = m_nRotation;
		}
	}
	if (m_pEditHistory != NULL) m_pEditHistory->Reset(m_pCurrentImage, GetEditState());
	if (bSynchronize && !bAfterStartup && !m_bIsAnimationPlaying && !noAdjustWindow) {
		AdjustWindowToImage(false);
	}
}

bool CMainDlg::IsImageEdited() {
	if (m_pCurrentImage == NULL) {
		return false;
	}
	// crop, mirror, resize and annotations change the pixels
	if (m_pCurrentImage->IsDestructivelyProcessed() || m_pCurrentImage->IsAnnotated() || m_nRotation % 360 != m_nRotationLoaded % 360) {
		return true;
	}
	return AreAdjustmentsChanged();
}

bool CMainDlg::AreAdjustmentsChanged() {
	if (m_pCurrentImage == NULL) {
		return false;
	}
	const EProcessingFlags eSavedFlags = (EProcessingFlags)(PFLAG_AutoContrast | PFLAG_LDC);
	if ((CreateDefaultProcessingFlags() & eSavedFlags) != (m_eProcessingFlagsLoaded & eSavedFlags)) {
		return true;
	}
	const CImageProcessingParams& a = *m_pImageProcParams;
	const CImageProcessingParams& b = *m_pImageProcParamsLoaded;
	const double values[][2] = { { a.Contrast, b.Contrast }, { a.Gamma, b.Gamma }, { a.Saturation, b.Saturation },
		{ a.ColorCorrectionFactor, b.ColorCorrectionFactor }, { a.ContrastCorrectionFactor, b.ContrastCorrectionFactor },
		// not used without this flag
		{ m_bLDC ? a.LightenShadows : 0, m_bLDC ? b.LightenShadows : 0 }, { m_bLDC ? a.DarkenHighlights : 0, m_bLDC ? b.DarkenHighlights : 0 },
		{ a.UnsharpAmount, b.UnsharpAmount }, { (a.UnsharpAmount > 0) ? a.UnsharpRadius : 0, (b.UnsharpAmount > 0) ? b.UnsharpRadius : 0 },
		{ (a.UnsharpAmount > 0) ? a.UnsharpThreshold : 0, (b.UnsharpAmount > 0) ? b.UnsharpThreshold : 0 },
		{ a.CyanRed, b.CyanRed }, { a.MagentaGreen, b.MagentaGreen }, { a.YellowBlue, b.YellowBlue } };
	for (const auto& value : values) {
		if (fabs(value[0] - value[1]) > 1e-6) {
			return true;
		}
	}
	return false;
}

CString CMainDlg::GetEditSignature() {
	const CImageProcessingParams& p = *m_pImageProcParams;
	CString sSignature;
	sSignature.Format(_T("%p %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f"), (void*)m_pCurrentImage,
		(m_pCurrentImage == NULL) ? 0 : m_pCurrentImage->GetEditId(), m_nRotation % 360,
		(int)(CreateDefaultProcessingFlags() & (PFLAG_AutoContrast | PFLAG_LDC)),
		p.Contrast, p.Gamma, p.Saturation, p.ColorCorrectionFactor, p.ContrastCorrectionFactor,
		p.LightenShadows, p.DarkenHighlights, p.LightenShadowSteepness, p.CyanRed, p.MagentaGreen, p.YellowBlue,
		p.UnsharpAmount, p.UnsharpRadius, p.UnsharpThreshold);
	return sSignature;
}

CEditHistory::State CMainDlg::GetEditState() {
	return CEditHistory::State{ CEditHistory::Adjustments(*m_pImageProcParams, m_bAutoContrast, m_bLDC), m_nRotation, m_nUserRotation };
}

bool CMainDlg::CommitAdjustments() {
	// playing an animation changes the processing flags
	return m_pCurrentImage != NULL && !m_bMovieMode && !m_bIsAnimationPlaying && m_pEditHistory->CommitAdjustments(GetEditState());
}

void CMainDlg::BeginPixelEdit() {
	CommitAdjustments();
	m_pEditHistory->BeginPixelEdit();
}

void CMainDlg::EndPixelEdit(bool bSuccess) {
	m_pEditHistory->EndPixelEdit(bSuccess);
}

bool CMainDlg::CanUndoEdit(bool bRedo) {
	if (m_pCurrentImage == NULL || m_bMovieMode) {
		return false;
	}
	if (::GetKeyState(VK_LBUTTON) >= 0 && !m_bAdjustingByWheel) {
		CommitAdjustments(); // not while a slider is dragged
	}
	return bRedo ? m_pEditHistory->CanRedo() : m_pEditHistory->CanUndo();
}

void CMainDlg::EndAdjustingByWheel() {
	::KillTimer(m_hWnd, WHEEL_ADJUST_TIMER_EVENT_ID);
	if (m_bAdjustingByWheel) {
		m_bAdjustingByWheel = false;
		if (IsAdjustPanelOpen()) {
			m_pModeBarCtl->InvalidateButtons(); // the change can be undone now
		}
	}
}

bool CMainDlg::UndoEdit(bool bRedo) {
	EndAdjustingByWheel();
	if (::GetKeyState(VK_LBUTTON) < 0 || !CanUndoEdit(bRedo)) {
		return false;
	}
	CEditHistory::State state = GetEditState();
	CSize oldSize = m_pCurrentImage->OrigSize();
	HCURSOR hOldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
	bool bOk = bRedo ? m_pEditHistory->Redo(state) : m_pEditHistory->Undo(state);
	::SetCursor(hOldCursor);
	if (!bOk) {
		return false;
	}
	*m_pImageProcParams = state.adjustments.params;
	m_bAutoContrast = state.adjustments.bAutoContrast;
	m_bLDC = state.adjustments.bLDC;
	m_nRotation = state.nRotation;
	m_nUserRotation = state.nUserRotation;
	if (m_pCurrentImage->OrigSize() != oldSize) {
		m_pCropCtl->AbortCropping();
		if (!IsAdjustWindowToImage()) m_dZoom = -1;
		m_bUserZoom = false;
		m_bUserPan = false;
		AdjustWindowToImage(false);
	}
	this->Invalidate(FALSE);
	return true;
}

bool CMainDlg::HasUnsavedEdits() {
	if (m_pCurrentImage == NULL || m_bMovieMode) {
		return false;
	}
	if (m_pCurrentImage->IsAnimation() && !m_pCurrentImage->IsDestructivelyProcessed()) {
		return false; // playing an animation changes the processing flags
	}
	// a pasted image does not exist as a file before it is saved
	return (IsImageEdited() || m_pCurrentImage->IsClipboardImage()) && GetEditSignature() != m_sSavedEdits;
}

bool CMainDlg::QueryUnsavedChanges() {
	return m_pModeBarCtl == NULL || m_pCurrentImage == NULL || m_bMovieMode || m_pModeBarCtl->QueryUnsavedChanges();
}

bool CMainDlg::IsAdjustWindowToImage() {
	return !m_bFullScreenMode && !::IsZoomed(m_hWnd) && m_bAutoFitWndToImage;
}

bool CMainDlg::IsImageExactlyFittingWindow() {
	return (m_pCurrentImage != NULL) && m_pCurrentImage->DIBWidth() == m_clientRect.Width() && m_pCurrentImage->DIBHeight() == m_clientRect.Height();
}

void CMainDlg::AdjustWindowToImage(bool bAfterStartup) {
	if (IsAdjustWindowToImage() && (m_pCurrentImage != NULL || bAfterStartup) && !IsEditLayout() && !m_bKeepWindowSize) {
		// window size shall be adjusted to image size (at least keep aspect ratio)
		double dZoom = m_dZoom;
		UpdateClientRect(); // the size of the docked panels is needed
		CRect windowRect = Helpers::GetWindowRectMatchingImageSize(m_hWnd, CSize(MIN_WND_WIDTH, MIN_WND_HEIGHT), HUGE_SIZE, dZoom, m_pCurrentImage, bAfterStartup, dZoom < 0);
		CRect defaultRect = CMultiMonitorSupport::GetDefaultWindowRect();
		if (bAfterStartup && CSettingsProvider::This().ExplicitWindowRect()) {
			windowRect = CRect(defaultRect.TopLeft(), windowRect.Size());
		}
		m_bResizeForNewImage = true;
		this->Invalidate(FALSE);
		this->SetWindowPos(HWND_TOP, windowRect.left, windowRect.top, windowRect.Width(), windowRect.Height(), SWP_NOZORDER | SWP_NOCOPYBITS);
		UpdateClientRect();
		m_bResizeForNewImage = false;
	}
}

CRect CMainDlg::ScreenToDIB(const CSize& sizeDIB, const CRect& rect) {
	int nOffsetX = (sizeDIB.cx - m_clientRect.Width())/2 - m_clientRect.left;
	int nOffsetY = (sizeDIB.cy - m_clientRect.Height())/2 - m_clientRect.top;

	CRect rectDIB = CRect(rect.left + nOffsetX, rect.top + nOffsetY, rect.right + nOffsetX, rect.bottom + nOffsetY);
	
	CRect rectClipped;
	rectClipped.IntersectRect(rectDIB, CRect(0, 0, sizeDIB.cx, sizeDIB.cy));
	return rectClipped;
}

bool CMainDlg::ScreenToImage(float & fX, float & fY) {
	if (m_pCurrentImage == NULL) {
		return false;
	}
	int nOffsetX = (m_pCurrentImage->DIBWidth() - m_clientRect.Width())/2 - m_clientRect.left;
	int nOffsetY = (m_pCurrentImage->DIBHeight() - m_clientRect.Height())/2 - m_clientRect.top;

	fX += nOffsetX;
	fY += nOffsetY;

	m_pCurrentImage->DIBToOrig(fX, fY);

	return true;
}

bool CMainDlg::ImageToScreen(float & fX, float & fY) {
	if (m_pCurrentImage == NULL) {
		return false;
	}
	m_pCurrentImage->OrigToDIB(fX, fY);

	int nOffsetX = (m_pCurrentImage->DIBWidth() - m_clientRect.Width())/2 - m_clientRect.left;
	int nOffsetY = (m_pCurrentImage->DIBHeight() - m_clientRect.Height())/2 - m_clientRect.top;

	fX -= nOffsetX;
	fY -= nOffsetY;

	return true;
}

/// <summary>
/// Get current filename/filepath
/// </summary>
/// <param name="bFileTitle">If true, returns only the filename part.  If false, returns complete filepath</param>
/// <returns>Returns the filename either just the title or full filepath</returns>
LPCTSTR CMainDlg::CurrentFileName(bool bFileTitle) {
	if (m_pCurrentImage != NULL && m_pCurrentImage->IsClipboardImage()) {
		return CNLS::GetString(_T("Clipboard Image"));
	}

	if (m_pFileList != NULL) {
		return bFileTitle ? m_pFileList->CurrentFileTitle() : m_pFileList->Current();
	} else {
		return NULL;
	}
}

void CMainDlg::SetCursorForMoveSection() {
	if (!m_pCropCtl->IsCropping()) {
		if (m_pZoomNavigatorCtl->IsPointInZoomNavigatorThumbnail(CPoint(m_nMouseX, m_nMouseY)) || m_bDragging) {
			::SetCursor(::LoadCursor(NULL, IDC_SIZEALL));
			m_bPanMouseCursorSet = true;
		} else if (m_bPanMouseCursorSet) {
			::SetCursor(::LoadCursor(NULL, IDC_ARROW));
			m_bPanMouseCursorSet = false;
		}
	}
}

CRect CMainDlg::GetZoomTextRect() {
	CSize size(HelpersGUI::ScaleToScreen(ZOOM_TEXT_RECT_WIDTH), HelpersGUI::ScaleToScreen(ZOOM_TEXT_RECT_HEIGHT));
	int nBottom = m_clientRect.bottom - HelpersGUI::ScaleToScreen(IsBottomBarShown() ? 20 : 84); // above the place of the tool bar
	return CRect(CPoint((m_clientRect.left + m_clientRect.right - size.cx) / 2, nBottom - size.cy), size);
}

void CMainDlg::ShowSettings(int nPage) {
	if (m_bMovieMode) {
		StopMovieMode();
	}
	MouseOn();
	CSettingsDlg dlgSettings(this, nPage);
	dlgSettings.DoModal(m_hWnd);
}

CRect CMainDlg::GetNormalWindowRect() {
	CRect rect(0, 0, 0, 0);
	if (!m_bFullScreenMode && !IsZoomed() && !IsIconic()) {
		GetWindowRect(&rect);
	}
	return rect;
}

void CMainDlg::ApplyChangedSettings(const std::vector<LPCTSTR>& keys) {
	CSettingsProvider& sp = CSettingsProvider::This();
	bool bZoomModeChanged = false;
	for (size_t i = 0; i < keys.size(); i++) {
		CString sKey(keys[i]);
		if (sKey == _T("UITheme")) {
			UITheme::Refresh();
			UITheme::ApplyToTitleBar(m_hWnd);
		} else if (sKey == _T("FileDisplayOrder") || sKey == _T("FileSortAscending")) {
			m_pFileList->SetSorting(sp.Sorting(), sp.IsSortedAscending());
		} else if (sKey == _T("AutoZoomMode")) {
			m_bFitNewImages = false;
			bZoomModeChanged = true;
		}
	}
	if (bZoomModeChanged && m_pCurrentImage != NULL && !m_bUserZoom) {
		m_dZoom = -1.0;
		m_offsets = CPoint(0, 0);
		AdjustWindowToImage(false);
	}
	this->Invalidate(FALSE);
}

void CMainDlg::UpdateWindowTitle() {
	bool bShowFullPathInTitle  = CSettingsProvider::This().ShowFullPathInTitle();
	LPCTSTR sCurrentFileName = CurrentFileName(!bShowFullPathInTitle);

	if (sCurrentFileName == NULL || m_pCurrentImage == NULL) {
		this->SetWindowText(_T(SWIFTPIC_TITLE));
	} else {
		CString sWindowText =  sCurrentFileName;
		sWindowText += Helpers::GetMultiframeIndex(m_pCurrentImage);
		// the real format, the size of the image as shown and the size of the file on the disk
		m_titleImageSize = m_pCurrentImage->FullSize();
		CString sSize;
		sSize.Format(_T("%d \x00D7 %d"), m_pCurrentImage->FileImageSize().cx, m_pCurrentImage->FileImageSize().cy);
		if (m_pCurrentImage->IsClipboardImage()) {
			sWindowText += _T("  ") + sSize;
		} else {
			CString sFormat = Helpers::GetFormatName(m_pCurrentImage->GetImageFormat(), CurrentFileName(false));
			sWindowText += _T("  ") + (sFormat.IsEmpty() ? sSize : sFormat + _T(" \x00B7 ") + sSize);
			CString sFileSize = Helpers::GetFileSizeText(CurrentFileName(false));
			if (!sFileSize.IsEmpty()) sWindowText += _T(" \x00B7 ") + sFileSize;
		}
		if (CSettingsProvider::This().ShowEXIFDateInTitle()) {
			CEXIFReader* pEXIF = m_pCurrentImage->GetEXIFReader();
			CRawMetadata* pRawMetadata = m_pCurrentImage->GetRawMetadata();
			if (pEXIF != NULL && pEXIF->GetAcquisitionTime().wYear > 1600) {
				sWindowText += " - " + Helpers::SystemTimeToString(pEXIF->GetAcquisitionTime());
			} else if (pRawMetadata != NULL && pRawMetadata->GetAcquisitionTime().wYear > 1985) {
				sWindowText += " - " + Helpers::SystemTimeToString(pRawMetadata->GetAcquisitionTime());
			}
		}
		sWindowText += " - " + CString(SWIFTPIC_TITLE);
		this->SetWindowText(sWindowText);
	}
}

bool CMainDlg::PrepareForModalPanel() {
	bool bOldShowNavPanel = m_pNavPanelCtl->IsActive();
	m_pNavPanelCtl->SetActive(false);
	StopSlideShowTimer();
	StopMovieMode();
	StopAnimation();
	return bOldShowNavPanel;
}

// Shortcuts pressed while a menu is shown: the menu is closed and the key is sent to the main window afterwards.
// All other characters are ignored. Windows would run the item that starts with the character, but the user does not see that.
static const CKeyMap* s_pMenuKeyMap = NULL;
static MSG s_menuShortcut;

static bool IsShortcutInMenu(int nKey) {
	switch (nKey) {
		case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_HOME: case VK_END: case VK_PAGE_UP: case VK_PAGE_DOWN:
		case VK_RETURN: case VK_ESCAPE: case VK_SPACE:
			return false; // used by the menu
		case VK_F1:
			return true;
	}
	return s_pMenuKeyMap->GetCommandIdForKey(nKey, (::GetKeyState(VK_MENU) & 0x8000) != 0,
		(::GetKeyState(VK_CONTROL) & 0x8000) != 0, (::GetKeyState(VK_SHIFT) & 0x8000) != 0) > 0;
}

static LRESULT CALLBACK MenuMessageProc(int nCode, WPARAM wParam, LPARAM lParam) {
	const MSG* pMsg = (const MSG*)lParam;
	if (nCode == MSGF_MENU && (pMsg->message == WM_CHAR || pMsg->message == WM_SYSCHAR) && pMsg->wParam >= _T(' ')) {
		return 1;
	}
	if (nCode == MSGF_MENU && s_pMenuKeyMap != NULL && (pMsg->message == WM_KEYDOWN || pMsg->message == WM_SYSKEYDOWN)) {
		if (s_menuShortcut.message != 0) return 1; // the menu is closing
		if (IsShortcutInMenu((int)pMsg->wParam)) {
			s_menuShortcut = *pMsg;
			::EndMenu();
			return 1;
		}
	}
	return ::CallNextHookEx(NULL, nCode, wParam, lParam);
}

int CMainDlg::TrackPopupMenu(CPoint pos, HMENU hMenu, const CRect* pExcludeRect, UINT nAlignFlags, bool bAllowShortcuts) {
	m_bInTrackPopupMenu = true;
	CMenuPainter menuPainter(hMenu);
	m_pMenuPainter = &menuPainter;
	TPMPARAMS params;
	params.cbSize = sizeof(params);
	if (pExcludeRect != NULL) params.rcExclude = *pExcludeRect;
	UINT nFlags = nAlignFlags | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_RETURNCMD;
	if (pExcludeRect != NULL) nFlags |= TPM_BOTTOMALIGN | TPM_VERTICAL;
	::ZeroMemory(&s_menuShortcut, sizeof(s_menuShortcut));
	s_pMenuKeyMap = bAllowShortcuts ? m_pKeyMap : NULL;
	HHOOK hHook = ::SetWindowsHookEx(WH_MSGFILTER, MenuMessageProc, NULL, ::GetCurrentThreadId());
	int nMenuCmd = ::TrackPopupMenuEx(hMenu, nFlags, pos.x, pos.y, this->m_hWnd, (pExcludeRect != NULL) ? &params : NULL);
	if (hHook != NULL) ::UnhookWindowsHookEx(hHook);
	s_pMenuKeyMap = NULL;
	if (s_menuShortcut.message != 0) {
		nMenuCmd = 0;
		PostMessage(s_menuShortcut.message, s_menuShortcut.wParam, s_menuShortcut.lParam);
	}
	m_bInTrackPopupMenu = false;
	m_pMenuPainter = NULL;
	return nMenuCmd;
}

int CMainDlg::GetLoadErrorAfterOpenFile() {
	if (m_pCurrentImage == NULL) {
		if (CurrentFileName(false) == NULL) {
			if (m_pFileList->IsSlideShowList()) {
				return HelpersGUI::FileLoad_SlideShowListInvalid;
			}
			return HelpersGUI::FileLoad_NoFilesInDirectory;
		}
		return HelpersGUI::FileLoad_LoadError;
	}
	return HelpersGUI::FileLoad_Ok;
}

void CMainDlg::PrefetchDIB(const CRect& clientRect) {
	if (m_pCurrentImage == NULL) return;

	CSize newSize = Helpers::GetVirtualImageSize(m_pCurrentImage->OrigSize(), clientRect.Size(), GetAutoZoomMode(), m_dZoom);
	CSize clippedSize(min(clientRect.Width(), newSize.cx), min(clientRect.Height(), newSize.cy));
	CPoint offsetsInImage = m_pCurrentImage->ConvertOffset(newSize, clippedSize, Helpers::LimitOffsets(m_offsets, clientRect.Size(), newSize));
	m_pCurrentImage->GetDIB(newSize, clippedSize, offsetsInImage, *m_pImageProcParams, CreateDefaultProcessingFlags());
}

double CMainDlg::GetZoomMultiplier(CJPEGImage* pImage, const CRect& clientRect) {
	double dZoomToFit;
	CSize fittedSize = Helpers::GetImageRect(pImage->FullSize().cx, pImage->FullSize().cy, 
		clientRect.Width(), clientRect.Height(), true, dZoomToFit);
	// Zoom multiplier (zoom step) should be around 1.1 but reach the value 1.0 after an integral number
	// of zooming steps
	int n = Helpers::RoundToInt(log(1/dZoomToFit)/log(1.1));
	return (n == 0) ? 1.1 : exp(log(1/dZoomToFit)/n);
}

EProcessingFlags CMainDlg::CreateDefaultProcessingFlags(bool bKeepParams) {
	return CreateProcessingFlags(m_bHQResampling, m_bAutoContrast, m_bAutoContrastSection, m_bLDC, bKeepParams, m_bLandscapeMode);
}

bool CMainDlg::UseSlideShowTransitionEffect() {
	return !IsAdjustWindowToImage() && m_nCurrentTimeout >= 1000 && m_eTransitionEffect != Helpers::TE_None &&
		m_pCurrentImage != NULL;
}

void CMainDlg::AnimateTransition() {

	const int FRAME_TIME = 10, TRANSITION_TIME = 350; // in milliseconds

	// paint to memory DC
	int nW = m_clientRect.Width(), nH = m_clientRect.Height();
	CClientDC paintDC(m_hWnd);
	CDC memDC;
	memDC.CreateCompatibleDC(paintDC);
	CBitmap memDCBitmap;
	memDCBitmap.CreateCompatibleBitmap(paintDC, nW, nH);
	memDC.SelectBitmap(memDCBitmap);
	PaintToDC(memDC);
	if (m_pSlideshowPanelCtl->IsVisible()) {
		// do not paint over the bar
		CRect barRect = m_pSlideshowPanelCtl->PanelRect();
		int nDiameter = 2 * (int)min(HelpersGUI::ScaleToScreen(12), min(barRect.Width(), barRect.Height()) / 3);
		CRgn barRegion;
		barRegion.CreateRoundRectRgn(barRect.left, barRect.top, barRect.right + 1, barRect.bottom + 1, nDiameter, nDiameter);
		::ExtSelectClipRgn(paintDC, barRegion, RGN_DIFF);
	}

	int nSteps = TRANSITION_TIME / FRAME_TIME;

	BLENDFUNCTION blendFunc{ 0 };
	blendFunc.BlendOp = AC_SRC_OVER;
	blendFunc.AlphaFormat = 0;
	float fAlphaStep = 255.0f / nSteps;

	DWORD lastTime = ::GetTickCount();
	for (int i = 0; i <= nSteps; i++) {
		float fFactor = (float)i / nSteps;
		if (i == nSteps) {
			paintDC.BitBlt(0, 0, nW, nH, memDC, 0, 0, SRCCOPY);
		} else if (m_eTransitionEffect == Helpers::TE_Blend) {
			blendFunc.SourceConstantAlpha = min(255, (int)((fFactor * fFactor * i + 1) * fAlphaStep + 0.5f));
			paintDC.AlphaBlend(0, 0, nW, nH, memDC, 0, 0, nW, nH, blendFunc);
		} else {
			// slides in from the right, getting slower at the end
			int nVisible = (int)(nW * (1 - (1 - fFactor) * (1 - fFactor)) + 0.5f);
			paintDC.BitBlt(nW - nVisible, 0, nVisible, nH, memDC, 0, 0, SRCCOPY);
		}
		DWORD time = ::GetTickCount();
		if (time - lastTime < FRAME_TIME) {
			::Sleep(FRAME_TIME - (time - lastTime));
		}
		lastTime = time;
		
		// terminate if a key is pressed or context menu shall be shown
		MSG msg;
		if (::PeekMessage(&msg, m_hWnd, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE)) break;
		if (::PeekMessage(&msg, m_hWnd, WM_CONTEXTMENU, WM_CONTEXTMENU, PM_NOREMOVE)) break;
	}
}

CString CMainDlg::GetUpdateText() {
	CString sText;
	if (m_bFullScreenMode || m_bMovieMode) {
		return sText;
	}
	if (m_nUpdateProgress == UPDATE_READY) {
		sText = CNLS::GetString(_T("Restart to update"));
	} else if (m_nUpdateProgress >= 0) {
		sText.Format(CNLS::GetString(_T("Downloading %d %%")), m_nUpdateProgress);
	} else if (m_nNewVersion > 0) {
		sText.Format(CNLS::GetString(_T("New version %s")), (LPCTSTR)UpdateCheck::VersionText(m_nNewVersion));
	}
	return sText;
}

static CString Today() {
	SYSTEMTIME time;
	::GetLocalTime(&time);
	CString sDate;
	sDate.Format(_T("%04d-%02d-%02d"), time.wYear, time.wMonth, time.wDay);
	return sDate;
}

void CMainDlg::LookForNewVersion() {
	UpdateCheck::RemoveOldFiles();
	CSettingsProvider& sp = CSettingsProvider::This();
	if (sp.CheckUpdates()) {
		ShowNewVersion(sp.GetLatestVersion());
		if (sp.GetLastUpdateCheck() != Today()) {
			UpdateCheck::Start(m_hWnd, WM_UPDATE_CHECKED);
		}
	}
}

void CMainDlg::ShowNewVersion(int nVersion) {
	if (nVersion > UpdateCheck::CurrentVersion() && nVersion != CSettingsProvider::This().GetSkippedVersion() && m_nUpdateProgress < 0) {
		m_nNewVersion = nVersion;
	}
	RepaintToolbar();
}

void CMainDlg::RepaintToolbar() {
	m_pNavPanelCtl->GetPanel()->RequestRepositioning();
	CRect rect = m_pNavPanelCtl->PanelRect();
	this->InvalidateRect(&rect, FALSE);
}

LRESULT CMainDlg::OnUpdateChecked(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (lParam > 0) { // else tried again with the next start
		CSettingsProvider::This().SaveUpdateCheck(Today(), (int)lParam);
		ShowNewVersion((int)lParam);
	}
	return 0;
}

LRESULT CMainDlg::OnShowUpdate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/) {
	if (m_nUpdateProgress == UPDATE_READY) {
		InstallUpdate();
	} else if (m_nUpdateProgress < 0) {
		AskToUpdate((int)lParam);
	}
	return 0;
}

void CMainDlg::AskToUpdate(int nVersion) {
	const int ID_UPDATE = 100, ID_NOTES = 101, ID_SKIP = 102;
	MouseOn();
	UpdateCheck::EKind eKind = UpdateCheck::GetKind();
	CString sHeading, sText;
	sHeading.Format(CNLS::GetString(_T("SwiftPic %s is available")), (LPCTSTR)UpdateCheck::VersionText(nVersion));
	sText.Format(CNLS::GetString(_T("You have version %s. Your settings are kept.")), _T(SWIFTPIC_VERSION));
	if (eKind == UpdateCheck::Kind_Scoop) {
		sText += CString(_T("\n")) + CNLS::GetString(_T("Update it with this command:")) + _T(" scoop update swiftpic");
	} else if (eKind == UpdateCheck::Kind_AllUsers) {
		sText += CString(_T("\n")) + CNLS::GetString(_T("Windows will ask for administrator rights."));
	}
	std::vector<CMessageDlg::Button> buttons;
	if (eKind == UpdateCheck::Kind_Unknown) {
		buttons.push_back({ ID_UPDATE, CNLS::GetString(_T("Download page")) });
	} else if (eKind != UpdateCheck::Kind_Scoop) {
		buttons.push_back({ ID_UPDATE, CNLS::GetString(_T("Update now")) });
	}
	buttons.push_back({ ID_NOTES, CNLS::GetString(_T("What's new")) });
	buttons.push_back({ ID_SKIP, CNLS::GetString(_T("Skip this version")) });
	buttons.push_back({ IDCANCEL, CNLS::GetString(_T("Later")) });
	switch (CMessageDlg::ShowButtons(m_hWnd, sHeading, sText, _T(SWIFTPIC_TITLE), 0, buttons, buttons[0].nID, IDCANCEL)) {
	case ID_UPDATE:
		if (eKind == UpdateCheck::Kind_Unknown) {
			::ShellExecute(m_hWnd, _T("open"), UpdateCheck::DOWNLOAD_URL, NULL, NULL, SW_SHOWNORMAL);
		} else {
			m_nNewVersion = nVersion;
			m_nUpdateProgress = 0;
			UpdateCheck::Download(m_hWnd, WM_UPDATE_DOWNLOAD, nVersion);
		}
		break;
	case ID_NOTES:
		::ShellExecute(m_hWnd, _T("open"), UpdateCheck::ReleaseUrl(nVersion), NULL, NULL, SW_SHOWNORMAL);
		break;
	case ID_SKIP:
		CSettingsProvider::This().SaveSkippedVersion(nVersion);
		m_nNewVersion = 0;
		break;
	}
	RepaintToolbar();
}

LRESULT CMainDlg::OnUpdateDownload(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& /*bHandled*/) {
	if (wParam != UpdateCheck::DOWNLOAD_END) {
		m_nUpdateProgress = min(99, (int)wParam);
	} else if (lParam == 0) {
		m_nUpdateProgress = -1;
		RepaintToolbar();
		ShowUpdateError();
	} else {
		m_nUpdateProgress = UPDATE_READY;
		// Do not disturb while editing or while a dialog is shown, the button in the toolbar continues
		if (::IsWindowEnabled(m_hWnd) && !m_bInTrackPopupMenu && !IsEditLayout() && !m_bFullScreenMode && !m_bMovieMode && !m_pModeBarCtl->HasUnsavedChanges()) {
			InstallUpdate();
		}
	}
	RepaintToolbar();
	return 0;
}

void CMainDlg::ShowUpdateError() {
	MouseOn();
	if (IDOK == CMessageDlg::ShowButtons(m_hWnd, CNLS::GetString(_T("The update could not be installed")), CNLS::GetString(_T("You can download it from the website instead.")),
		_T(SWIFTPIC_TITLE), MB_ICONWARNING, { { IDOK, CNLS::GetString(_T("Download page")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDOK, IDCANCEL)) {
		::ShellExecute(m_hWnd, _T("open"), UpdateCheck::DOWNLOAD_URL, NULL, NULL, SW_SHOWNORMAL);
	}
}

void CMainDlg::InstallUpdate() {
	if (UpdateCheck::AreOtherWindowsOpen()) {
		CMessageDlg::Show(m_hWnd, CNLS::GetString(_T("Close the other SwiftPic windows first.")), _T(SWIFTPIC_TITLE), MB_OK | MB_ICONINFORMATION);
		return;
	}
	if (!UpdateCheck::Prepare()) {
		m_nUpdateProgress = -1;
		RepaintToolbar();
		ShowUpdateError();
		return;
	}
	bool bHasFile = m_pCurrentImage != NULL && !m_pCurrentImage->IsClipboardImage() && CurrentFileName(false) != NULL;
	CString sFile = bHasFile ? CurrentFileName(false) : _T("");
	if (CleanupAndTerminate()) {
		UpdateCheck::SetRestart(sFile);
	}
}

bool CMainDlg::CleanupAndTerminate() {
	if (!QueryUnsavedChanges()) {
		return false; // user has cancelled
	}
	StopMovieMode();
	StopAnimation();
	delete m_pJPEGProvider; // delete this early to properly shut down the loading threads
	m_pJPEGProvider = NULL;
	GetWindowRect(m_windowRectOnClose); // also when closed with a key
	EndDialog(0);
	return true;
}
	
void CMainDlg::StartAnimation() {
	if (m_bIsAnimationPlaying) {
		return;
	}
	m_eProcFlagsBeforeAnimation = CreateDefaultProcessingFlags(m_bKeepParams);
	m_bKeepParametersBeforeAnimation = IsKeepParams();
	SetKeepParams(true);
	m_bAutoContrastSection = false;
	m_bAutoContrast = false;
	m_bLDC = false;
	m_bLandscapeMode = false;
	m_bIsAnimationPlaying = true;
	int nNewFrameTime = max(10, m_pCurrentImage->FrameTimeMs());
	::SetTimer(this->m_hWnd, ANIMATION_TIMER_EVENT_ID, nNewFrameTime, NULL);
	m_pNavPanelCtl->EndNavPanelAnimation();
	m_nLastSlideShowImageTickCount = ::GetTickCount();
	m_nLastAnimationOffset = 0;
	m_nExpectedNextAnimationTickCount = ::GetTickCount() + nNewFrameTime;
}

// The button to pause is pressed or released: Holding it plays slowly and releasing it pauses at the frame shown
void CMainDlg::HoldAnimation(bool bPressed) {
	::KillTimer(m_hWnd, SLOW_MOTION_TIMER_EVENT_ID);
	if (bPressed) {
		::SetTimer(m_hWnd, SLOW_MOTION_TIMER_EVENT_ID, SLOW_MOTION_DELAY, NULL);
	} else if (m_bSlowMotion) {
		ShowFrameNumber();
		StopAnimation();
		this->Invalidate(FALSE);
	}
}

void CMainDlg::ShowFrameNumber() {
	if (m_pCurrentImage == NULL || m_pCurrentImage->GetImageFormat() == IF_JXL) return; // the frames are not counted by this decoder
	CString sText;
	sText.Format(_T("%d / %d"), m_pCurrentImage->FrameIndex() + 1, m_pCurrentImage->NumberOfFrames());
	ShowToast(sText);
}

void CMainDlg::AdjustAnimationFrameTime() {
	if (m_bSlowMotion) {
		m_nLastAnimationOffset = 0;
		int nSlowFrameTime = max(SLOW_MOTION_FRAME_TIME, m_pCurrentImage->FrameTimeMs());
		m_nExpectedNextAnimationTickCount = ::GetTickCount() + nSlowFrameTime;
		::SetTimer(this->m_hWnd, ANIMATION_TIMER_EVENT_ID, nSlowFrameTime, NULL);
		ShowFrameNumber();
		return;
	}
	// restart timer with new frame time
	::KillTimer(this->m_hWnd, ANIMATION_TIMER_EVENT_ID);
	m_nLastAnimationOffset += ::GetTickCount() - m_nExpectedNextAnimationTickCount;
	m_nLastAnimationOffset = min(m_nLastAnimationOffset, max(100, m_pCurrentImage->FrameTimeMs())); // prevent offset from getting too big
	int nNewFrameTime = max(10, m_pCurrentImage->FrameTimeMs() - max(0, m_nLastAnimationOffset));
	m_nExpectedNextAnimationTickCount = ::GetTickCount() + max(10, m_pCurrentImage->FrameTimeMs());
	::SetTimer(this->m_hWnd, ANIMATION_TIMER_EVENT_ID, nNewFrameTime, NULL);
}

void CMainDlg::StopAnimation() {
	if (!m_bIsAnimationPlaying) {
		return;
	}
	SetKeepParams(m_bKeepParametersBeforeAnimation);
	if (GetProcessingFlag(m_eProcFlagsBeforeAnimation, PFLAG_AutoContrast)) {
		m_bAutoContrast = true;
	}
	if (GetProcessingFlag(m_eProcFlagsBeforeAnimation, PFLAG_LDC)) {
		m_bLDC = true;
	}
	if (GetProcessingFlag(m_eProcFlagsBeforeAnimation, PFLAG_LandscapeMode)) {
		m_bLandscapeMode = true;
	}
	::KillTimer(this->m_hWnd, ANIMATION_TIMER_EVENT_ID);
	m_bIsAnimationPlaying = false;
	m_bSlowMotion = false;
}

bool CMainDlg::CanPlayAnimation() {
	return m_pCurrentImage != NULL && m_pCurrentImage->IsAnimation() && !m_pCurrentImage->IsClipboardImage() && !m_bMovieMode &&
		!m_pCurrentImage->IsDestructivelyProcessed() && !m_pCurrentImage->IsAnnotated();
}

void CMainDlg::ToggleAnimation() {
	if (m_bMovieMode || m_bSlowMotion) {
		return;
	}
	if (m_bIsAnimationPlaying) {
		StopAnimation();
	} else if (CanPlayAnimation()) {
		StartAnimation();
	}
	this->Invalidate(FALSE);
}

void CMainDlg::ToggleAlwaysOnTop() {
	// toggle the member variable and call the SetWindowPos to set
	m_bAlwaysOnTop = !m_bAlwaysOnTop;

	// SetWindowPos - https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos
	this->SetWindowPos(
		m_bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
		0, 0, 0, 0,
		SWP_NOMOVE | SWP_NOSIZE  // causes SetWindowPos to ignore the parameters for top/left/width/height
	);

}
