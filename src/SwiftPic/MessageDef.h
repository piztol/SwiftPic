#pragma once

// Message posted when image (of any format, not only JPEG) has finished loading.
// LPARAM is the request handle to retrieve the image
#define WM_IMAGE_LOAD_COMPLETED (WM_APP + 6)

// Posted by CThumbnailLoader after a picture for the list of thumbnails has been loaded
#define WM_THUMBNAIL_LOADED (WM_APP + 9)

// Posted by CFileList after the files of the folder have been read in the background
#define WM_FILE_LIST_LOADED (WM_APP + 10)

// Message posted when the currently shown imae has been changed on disk and needs to be reloaded
#define WM_DISPLAYED_FILE_CHANGED_ON_DISK (WM_APP + 7)

// Message posted when the files in the current directory have been added or removed and thus the
// list of images in the directory needs to be reloaded
#define WM_ACTIVE_DIRECTORY_FILELIST_CHANGED (WM_APP + 8)

// Posted to main dialog for asynchronously loading the image with file name CMainDlg::m_sStartupFile
#define WM_LOAD_FILE_ASYNCH (WM_APP + 24)

// The newest version has been read. LPARAM: see UpdateCheck::Start()
#define WM_UPDATE_CHECKED (WM_APP + 25)

// Progress and result of downloading a new version, see UpdateCheck::Download()
#define WM_UPDATE_DOWNLOAD (WM_APP + 26)

// Shows the question about the new version. LPARAM: version
#define WM_SHOW_UPDATE (WM_APP + 27)

#define KEY_MAGIC 2978465