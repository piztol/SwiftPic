#pragma once

#include "Helpers.h"

class CDirectoryWatcher;

// Entry in the file list, allowing sorting by different sort criteria
class CFileDesc 
{
public:
	CFileDesc(const CString & sName, const FILETIME* lastModTime, __int64 fileSize);

	// STL sort only needs this operator to order CFileDesc objects
	bool operator < (const CFileDesc& other) const;
	bool SortAscending(const CFileDesc& other) const;

	// Get and set the sorting method - the sorting method is global
	static Helpers::ESorting GetSorting() { return sm_eSorting; }
	static bool IsSortedAscending() { return sm_bSortAscending; }
	static void SetSorting(Helpers::ESorting eSorting, bool bAscending) { sm_eSorting = eSorting; sm_bSortAscending = bAscending; }

	// Full name of file
	const CString& GetName() const { return m_sName; }

	// Only use after a rename of a file
	void SetName(LPCTSTR sNewName);

	// File title (without path)
	LPCTSTR GetTitle() const { return m_sTitle; }

	// Gets last modification time
	const FILETIME& GetLastModTime() const { return m_lastModTime; }


	// Gets file size in bytes
	__int64 GetFileSize() const { return m_fileSize; } 

private:
	static Helpers::ESorting sm_eSorting;
	static bool sm_bSortAscending;

	CString m_sName;
	LPCTSTR m_sTitle;
	FILETIME m_lastModTime;
	int m_nRandomOrderNumber;
	__int64 m_fileSize;
};


// Manages list of files to display and navigation between image files
class CFileList
{
public:
	// sInitialFile is the initial file to show with path. It can either be an image file, a directory
	// (must end with backslash in this case) or a text file containing file names to display.
	// Supported text file encodings are ANSI, Unicode or UTF-8.
	CFileList(const CString & sInitialFile, CDirectoryWatcher & directoryWatcher, 
		Helpers::ESorting eInitialSorting, bool isSortedAscending);
	~CFileList();

	// Gets a list of all supported file endings, separated by semicolon
	static CString GetSupportedFileEndings();

	// Reads the folder again, stays at the current file
	void Reload();

	// Tells the file list that a file has been renamed externally
	void FileHasRenamed(LPCTSTR sOldFileName, LPCTSTR sNewFileName);

	// Move to the next or previous file, the first file follows on the last one
	void Next();
	void Prev();
	// Move to first file in current folder (according to sort order)
	void First();
	// Move to last file in current folder (according to sort order)
	void Last();
	// Move to the given file (with path) in the current folder. Returns false if it is not in the list.
	bool GotoFile(LPCTSTR sFileName);
	// Move away from the current image, to no image if there is no other one
	void AwayFromCurrent();
	// Filename (with path) of the current item in the list, NULL if none
	LPCTSTR Current() const;
	// File title of the current item in the list, NULL if none
	LPCTSTR CurrentFileTitle() const;
	// Current directory without file name, NULL if none
	LPCTSTR CurrentDirectory() const;
	// Modification time of current file
	const FILETIME* CurrentModificationTime() const;
	// Get the n-next file, does not change the internal state
	LPCTSTR PeekNextPrev(int nIndex, bool bForward);
	// Number of files in file list (for current directory)
	int Size() const { return (int)m_fileList.size(); }
	// Index of current file in file list (zero based)
	int CurrentIndex() const;

	// Sets the sorting of the file list and resorts the list
	void SetSorting(Helpers::ESorting eSorting, bool sortAscending);
	// Gets the sorting mode
	Helpers::ESorting GetSorting() const;
	bool IsSortedAscending() const;

	// Sets a checkpoint on the current image
	void SetCheckpoint() { m_iterCheckPoint = m_iter; }
	// Check if we are now on another image since the last checkpoint was set
	bool ChangedSinceCheckpoint() { return m_iterCheckPoint != m_iter; }

	// Returns if the current file list is based on a slide show text file
	bool IsSlideShowList() const { return m_bIsSlideShowList; }

	// Returns if the current file exists
	bool CurrentFileExists() const;

	// Returns if the file in the given path can be moved to recycle bin (e.g. not possible for memory sticks or remote drives)
	static bool DriveHasRecycleBin(LPCTSTR filePath);

	// Deletes the file (to recycle bin)
	bool DeleteFile(LPCTSTR fileNameWithPath, bool permanently = false) const;

	// Returns if the current file exists and can be opened for reading
	bool CanOpenCurrentFileForReading() const;

	// Returns the raw file list of the current folder
	std::list<CFileDesc> & GetFileList() { return m_fileList; }

private:

	bool m_bIsSlideShowList;
	CString m_sInitialFile;
	CString m_sDirectory;
	std::list<CFileDesc> m_fileList;
	std::list<CFileDesc>::iterator m_iter; // current position in m_fileList
	std::list<CFileDesc>::iterator m_iterCheckPoint;


	CDirectoryWatcher & m_directoryWatcher;

	std::list<CFileDesc>::iterator FindFile(const CString& sName);
	void FindFiles();
	void VerifyFiles();
	bool IsImageFile(const CString & sEnding);
	bool TryReadingSlideShowList(const CString & sSlideShowFile);
};
