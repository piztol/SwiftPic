#pragma once

#include "Helpers.h"
#include "FileList.h"
#include "ProcessParams.h"
#include "HashCompareLPCTSTR.h"
#include <hash_map>

// Settings of the application
// The settings that can be changed in the settings window are stored in the registry, in HKEY_CURRENT_USER\Software\SwiftPic\Settings.
// The user can choose to store them in a file beside the EXE instead (portable). All others are constants, defined here.
class CSettingsProvider
{
public:
	// Singleton instance
	static CSettingsProvider& This();

	// ---- Settings that can be changed in the settings window ----

	LPCTSTR Language() { return m_sLanguage; }
	bool ShowFullScreen() { return m_bShowFullScreen; }
	CRect DefaultWindowRect() { return m_defaultWindowRect; }
	CRect StickyWindowRect() { return m_stickyWindowRect; }
	bool StickyWindowSize() { return m_bStickyWindowSize; }
	bool DefaultWndToImage() { return m_bDefaultWndToImage; }
	bool DefaultMaximized() { return m_bDefaultMaximized; }
	bool ExplicitWindowRect() { return m_bExplicitWindowRect; }
	bool SingleInstance() { return m_bSingleInstance; }
	int SlideshowSeconds() { return m_nSlideshowSeconds; }
	bool ShowThumbnails() { return m_bShowThumbnails; }
	int ThumbnailColumns() { return m_nThumbnailColumns; }
	bool ShowInfoLine() { return m_bShowInfoLine; } // over the image in full screen
	int JPEGSaveQuality() { return 92; }
	LPCTSTR UITheme() { return m_sUITheme; }
	// Color of the window around the image
	COLORREF ColorBackground() { return m_colorBackground; }
	// Color used to fill new areas in the image itself, e.g. the corners after a rotation. Black if the background was not changed.
	COLORREF ColorImageBackground();
	Helpers::ESorting Sorting() { return m_eSorting; }
	bool IsSortedAscending() { return m_bIsSortedAscending; }
	bool NavigateWithMouseWheel() { return m_bNavigateMouseWheel; }
	Helpers::EAutoZoomMode AutoZoomMode() { return m_eAutoZoomMode; }

	// ---- Constants ----

	// Image processing
	double Contrast() { return 0.0; }
	double Gamma() { return 1.0; }
	double Saturation() { return 1.0; }
	double Sharpen() { return m_dSharpen; } // of images shown at a reduced size
	double CyanRed() { return 0.0; }
	double MagentaGreen() { return 0.0; }
	double YellowBlue() { return 0.0; }
	bool HighQualityResampling() { return true; }
	EFilterType DownsamplingFilter() { return Filter_Downsampling_Best_Quality; }
	bool AutoContrastCorrection() { return false; }
	double AutoContrastAmount() { return 0.5; }
	double AutoBrightnessAmount() { return 0.2; }
	float* ColorCorrectionAmounts();
	bool LocalDensityCorrection() { return false; }
	double BrightenShadows() { return 0.5; }
	double DarkenHighlights() { return 0.25; }
	double BrightenShadowsSteepness() { return 0.5; }
	bool LandscapeMode() { return false; }
	CImageProcessingParams LandscapeModeParams(const CImageProcessingParams& templParams);
	// Patterns for files with or without automatic corrections
	LPCTSTR ACCExclude() { return _T(""); }
	LPCTSTR ACCInclude() { return _T(""); }
	LPCTSTR LDCExclude() { return _T(""); }
	LPCTSTR LDCInclude() { return _T(""); }

	// Editing and saving
	bool RTShowGridLines() { return true; }
	bool RTAutoCrop() { return true; }
	bool RTPreserveAspectRatio() { return true; }
	int WEBPSaveQuality() { return 85; }
	LPCTSTR DefaultSaveFormat() { return _T("jpg"); }
	bool SaveWithoutPrompt() { return false; }
	Helpers::EDeleteConfirmation DeleteConfirmation() { return Helpers::DC_Always; }
	bool AllowFileDeletion() { return true; }

	// Reading images
	bool AutoRotateEXIF() { return true; }
	LPCTSTR FileEndingsRAW() { return m_sFileEndingsRAW; }
	void AddTemporaryRAWFileEnding(LPCTSTR sEnding) { m_sFileEndingsRAW += CString(_T(";*.")) + sEnding; }
	bool ReloadWhenDisplayedImageChanged() { return true; }
	Helpers::CPUType AlgorithmImplementation() { return m_eCPUAlgorithm; }
	int NumberOfCoresToUse() { return m_nNumCores; }

	// Window and display
	int DisplayMonitor() { return -1; } // the primary monitor
	CSize MinimalWindowSize() { return CSize(320, 240); }
	bool SingleFullScreenInstance() { return true; }
	bool WindowAlwaysOnTopOnStartup() { return false; }
	bool ShowNavPanel() { return true; }
	float ScaleFactorNavPanel() { return 1.0f; }
	bool ShowEXIFDateInTitle() { return true; }
	bool ShowFullPathInTitle() { return false; }
	bool ShowJPEGComments() { return true; }
	LPCTSTR GPSMapProvider() { return _T("https://www.google.com/maps/search/?api=1&query={lat},{lng}"); }
	COLORREF ColorGUI() { return RGB(243, 242, 231); }
	LPCTSTR DefaultGUIFont() { return _T("Default"); }
	LPCTSTR FileNameFont() { return _T("Default"); }

	// Browsing and slide show
	double MouseWheelZoomSpeed() { return 1.0; }
	double ZoomPauseFactor() { return 1.0; } // zooming stops for a moment at 100 %
	bool ExchangeXButtons() { return true; }
	int MinimalDisplayTime() { return 0; }
	bool FlashWindowAlert() { return true; }
	bool BeepSoundAlert() { return false; }
	int MaxSlideShowFileListSize() { return 200; } // KB
	Helpers::ETransitionEffect SlideShowTransitionEffect() { return m_eTransitionEffect; }


	// ---- Access to the stored settings by name, used by the settings window ----

	// Gets the text of a setting or the default value if the user has not changed it
	CString GetSetting(LPCTSTR sKey, LPCTSTR sDefault) { return GetString(sKey, sDefault); }
	// Changes a setting, NULL removes it. ReloadSettings() must be called afterwards. Returns false if the setting cannot be stored.
	bool ChangeSetting(LPCTSTR sKey, LPCTSTR sValue);
	// Reads the stored settings again
	void ReloadSettings() { ReadSettings(); }

	// If the settings are stored in a file beside the EXE
	bool IsPortable() { return m_bPortable; }
	// Not for an installed program, its folder is write-protected or replaced with each update
	bool CanBePortable();
	// Moves the settings to the file or back to the registry. Returns false if this is not possible, nothing is changed then.
	bool SetPortable(bool bPortable);

	// Saves the size and position of the window for the next start
	void SaveStickyWindowRect(CRect rect);
	void SaveSlideshowSeconds(int nSeconds);
	void SaveShowThumbnails(bool bShow);
	void SaveThumbnailColumns(int nColumns);
	void SaveShowInfoLine(bool bShow);
	CString GetOpenWithProgram() { return GetString(_T("OpenWithProgram"), _T("")); }
	void SaveOpenWithProgram(LPCTSTR sProgram) { ChangeSetting(_T("OpenWithProgram"), sProgram); }
	// The random order is only used until the program is closed
	void SaveSorting(Helpers::ESorting eSorting, bool bAscending);
	void SaveAutoZoomMode(Helpers::EAutoZoomMode eMode);

	// Search for new versions
	bool CheckUpdates() { return GetBool(_T("CheckUpdates"), true); }
	CString GetLastUpdateCheck() { return GetString(_T("LastUpdateCheck"), _T("")); }
	int GetLatestVersion() { return _ttoi(GetString(_T("LatestVersion"), _T("0"))); }
	int GetSkippedVersion() { return _ttoi(GetString(_T("SkippedVersion"), _T("0"))); }
	void SaveUpdateCheck(LPCTSTR sDate, int nLatestVersion);
	void SaveSkippedVersion(int nVersion);

	// Program that was used last to open a file with another program, empty if none
	void SaveSlideShowTransitionEffect(Helpers::ETransitionEffect eEffect);

	// Gets the path where the EXE is located, including a trailing backslash
	LPCTSTR GetEXEPath() { return m_sEXEPath; }

private:
	static CSettingsProvider* sm_instance;
	CString m_sEXEPath;
	CString m_sRegistryKey;
	CString m_sPortableFile;
	bool m_bPortable;

	CString m_sLanguage;
	CString m_sUITheme;
	bool m_bShowFullScreen;
	CRect m_defaultWindowRect;
	CRect m_stickyWindowRect;
	bool m_bDefaultMaximized;
	bool m_bDefaultWndToImage;
	bool m_bStickyWindowSize;
	bool m_bExplicitWindowRect;
	bool m_bSingleInstance;
	int m_nSlideshowSeconds;
	Helpers::ETransitionEffect m_eTransitionEffect;
	bool m_bShowThumbnails;
	int m_nThumbnailColumns;
	bool m_bShowInfoLine;
	double m_dSharpen;
	COLORREF m_colorBackground;
	Helpers::ESorting m_eSorting;
	bool m_bIsSortedAscending;
	bool m_bNavigateMouseWheel;
	Helpers::EAutoZoomMode m_eAutoZoomMode;

	Helpers::CPUType m_eCPUAlgorithm;
	int m_nNumCores;
	CString m_sFileEndingsRAW;

	void ReadSettings();
	bool HasPortableFile();
	void ImportOldSettings();

	CString GetString(LPCTSTR sKey, LPCTSTR sDefault);
	bool GetBool(LPCTSTR sKey, bool bDefault);
	CRect GetRect(LPCTSTR sKey);

	CSettingsProvider(void);
};
