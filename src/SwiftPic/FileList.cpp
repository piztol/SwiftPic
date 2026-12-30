#include "StdAfx.h"
#include "FileList.h"
#include "SettingsProvider.h"
#include "Helpers.h"
#include "DirectoryWatcher.h"
#include "Shlwapi.h"
#include "MessageDef.h"
#include <system_error>
#include <set>

///////////////////////////////////////////////////////////////////////////////////
// Helpers
///////////////////////////////////////////////////////////////////////////////////

// static initializers
Helpers::ESorting CFileDesc::sm_eSorting = Helpers::FS_LastModTime;
bool CFileDesc::sm_bSortAscending = true;

// Helper to add a file to the list if it exists
static void AddToFileList(std::list<CFileDesc> & fileList, const CString& sPath) {
	WIN32_FIND_DATA data;
	HANDLE hFind = ::FindFirstFile(sPath, &data);
	if (hFind == INVALID_HANDLE_VALUE) {
		return;
	}
	::FindClose(hFind);
	if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
		fileList.push_back(CFileDesc(sPath.Left(sPath.ReverseFind(_T('\\')) + 1) + data.cFileName, &data.ftLastWriteTime,
			((__int64)data.nFileSizeHigh << 32) + data.nFileSizeLow));
	}
}

static bool s_bUseLogicalStringCompare = true;
static bool s_bUseLogicalStringCompareValid = false;

// Used by method below
static bool IsNoLogicalStrCmpSetInRegistryHive(HKEY hKeyRoot) {
	HKEY key;
	if (RegOpenKeyEx(hKeyRoot, _T("Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer"), 0, KEY_READ, &key) == ERROR_SUCCESS) {
		DWORD value;
		DWORD size = sizeof(DWORD);
		DWORD type;
		if (RegQueryValueEx(key, _T("NoStrCmpLogical"), NULL, &type, (LPBYTE)&value, &size) == ERROR_SUCCESS) {
			if (type == REG_DWORD) {
				RegCloseKey(key);
				return value == 1;
			}
		}
		RegCloseKey(key);
	}
	return false;
}

// Queries the registry if logical string comparing (file9.txt before file10.txt) shall be used.
// This is default in Windows XP and later.
static bool UseLogicalStringCompare() {
	if (!s_bUseLogicalStringCompareValid) {
		s_bUseLogicalStringCompareValid = true;
		s_bUseLogicalStringCompare = !(IsNoLogicalStrCmpSetInRegistryHive(HKEY_LOCAL_MACHINE) || 
			IsNoLogicalStrCmpSetInRegistryHive(HKEY_CURRENT_USER));
	}
	return s_bUseLogicalStringCompare;
}

///////////////////////////////////////////////////////////////////////////////////
// CFileDesc
///////////////////////////////////////////////////////////////////////////////////

CFileDesc::CFileDesc(const CString & sName, const FILETIME* lastModTime, __int64 fileSize) {
	m_sName = sName;
	m_sTitle = (LPCTSTR)m_sName + sName.ReverseFind(_T('\\')) + 1;
	memcpy(&m_lastModTime, lastModTime, sizeof(FILETIME));
	m_nRandomOrderNumber = rand();
	m_fileSize = fileSize;
}

bool CFileDesc::SortAscending(const CFileDesc& other) const {
	if (sm_eSorting == Helpers::FS_LastModTime) {
		return ::CompareFileTime(&m_lastModTime, &other.m_lastModTime) < 0;
	} else if (sm_eSorting == Helpers::FS_Random) {
		return m_nRandomOrderNumber < other.m_nRandomOrderNumber;
	} else if (sm_eSorting == Helpers::FS_FileSize) {
		return m_fileSize < other.m_fileSize;
	} else {
		if (UseLogicalStringCompare()) {
			// If the filename contains numbers, we want to sort the files
			// according to the numbers to place 'File9' before 'File10'
			return StrCmpLogicalW(m_sTitle, other.m_sTitle) < 0;
		} else {
			return _tcsicoll(m_sTitle, other.m_sTitle) < 0;
		}
	}
}

bool CFileDesc::operator < (const CFileDesc& other) const {
	return SortAscending(other) ^ (!sm_bSortAscending);
}


void CFileDesc::SetName(LPCTSTR sNewName) {
	m_sName = sNewName;
	m_sTitle = (LPCTSTR)m_sName + m_sName.ReverseFind(_T('\\')) + 1;
}

///////////////////////////////////////////////////////////////////////////////////
// Public interface
///////////////////////////////////////////////////////////////////////////////////

// image file types supported internally, the endings of RAW files are added
static const int cnNumEndingsInternal = 17;
static const TCHAR* csFileEndingsInternal[cnNumEndingsInternal] = {_T("jpg"), _T("jpeg"), _T("jfif"), _T("bmp"), _T("png"),
	_T("tif"), _T("tiff"), _T("gif"), _T("webp"), _T("jxl"), _T("avif"), _T("heif"), _T("heic"), _T("hif"), _T("psd"), _T("psb"), _T("ico") };
// supported camera RAW formats
static const TCHAR* csFileEndingsRAW = _T("*.pef;*.dng;*.crw;*.nef;*.cr2;*.mrw;*.rw2;*.orf;*.x3f;*.arw;*.kdc;*.nrw;*.dcr;*.sr2;*.raf");


static const int MAX_ENDINGS = 48;
static int nNumEndings;
static LPCTSTR* sFileEndings;

// Parses a semicolon separated list of file endings of the form "*.nef;*.cr2;*.dng"
static void ParseAndAddFileEndings(LPCTSTR sEndings) {
	if (_tcslen(sEndings) > 2) {
		LPTSTR buffer = new TCHAR[_tcslen(sEndings) + 1]; // this buffer will not be freed deliberately!
		_tcscpy(buffer, sEndings);
		LPTSTR sStart = buffer, sCurrent = buffer;
		while (*sCurrent != 0 && nNumEndings < MAX_ENDINGS) {
			while (*sCurrent != 0 && *sCurrent != _T(';')) {
				sCurrent++;
			}
			if (*sCurrent == _T(';')) {
				*sCurrent = 0;
				sCurrent++;
			}
			if (_tcslen(sStart) > 2) {
				sFileEndings[nNumEndings++] = sStart + 2;
			}
			sStart = sCurrent;
		}
	}
}

// Gets all supported file endings.
// The length of the returned list is nNumEndings
static LPCTSTR* GetSupportedFileEndingList() {
	if (sFileEndings == NULL) {
		sFileEndings = new LPCTSTR[MAX_ENDINGS];
		for (nNumEndings = 0; nNumEndings < cnNumEndingsInternal; nNumEndings++) {
			sFileEndings[nNumEndings] = csFileEndingsInternal[nNumEndings];
		}

		ParseAndAddFileEndings(CSettingsProvider::This().FileEndingsRAW());
	}
	return sFileEndings;
}

CFileList::CFileList(const CString & sInitialFile, CDirectoryWatcher & directoryWatcher, 
	Helpers::ESorting eInitialSorting, bool isSortedAscending, HWND hNotifyWnd)
	: m_directoryWatcher(directoryWatcher) {

	CFileDesc::SetSorting(eInitialSorting, isSortedAscending);
	m_sInitialFile = sInitialFile;
	int nPos = sInitialFile.ReverseFind(_T('\\'));
	m_sDirectory = (nPos > 0) ? sInitialFile.Left(nPos) : _T(""); // the backslash is stripped away!
	nPos = sInitialFile.ReverseFind(_T('.'));
	bool bIsDirectory = (::GetFileAttributes(sInitialFile) & FILE_ATTRIBUTE_DIRECTORY) != 0;
	CString sExtensionInitialFile = (nPos > 0) ? sInitialFile.Right(sInitialFile.GetLength()-nPos-1) : _T("");
	sExtensionInitialFile.MakeLower();
	bool bImageFile = !bIsDirectory && IsImageFile(sExtensionInitialFile);
	if (!bIsDirectory && !bImageFile && !sExtensionInitialFile.IsEmpty() && _tcsstr(csFileEndingsRAW, _T("*.") + sExtensionInitialFile) != NULL) {
		// initial file is a supported camera raw file but was excluded in INI file - add temporarily to file ending list
		ParseAndAddFileEndings(_T("*.") + sExtensionInitialFile);
		CSettingsProvider::This().AddTemporaryRAWFileEnding(sExtensionInitialFile);
		bImageFile = true;
	}
	m_bIsSlideShowList = !bIsDirectory && !bImageFile && TryReadingSlideShowList(sInitialFile);

	m_directoryWatcher.SetCurrentDirectory(m_sDirectory);

	if (!m_bIsSlideShowList) {
		if (bImageFile && StartLoading(hNotifyWnd)) {
			// only the initial file so far
		} else if (bImageFile || bIsDirectory) {
			FindFiles();
			m_iter = FindFile(sInitialFile);
		} else {
			// neither image file nor directory nor list of file names - try to read anyway but normally will fail
			AddToFileList(m_fileList, sInitialFile);
			m_iter = m_fileList.begin();
		}
	} else {
		m_iter = m_fileList.begin();
	}
}

CFileList::~CFileList() {
	if (m_pLoader != NULL) {
		m_pLoader->bCancel = true;
		m_pLoader->thread.join();
	}
	m_fileList.clear();
}

CString CFileList::GetSupportedFileEndings() {
	LPCTSTR* allFileEndings = GetSupportedFileEndingList();
	CString sList;
	for (int i = 0; i < nNumEndings; i++) {
		sList += _T("*.");
		sList += allFileEndings[i];
		if (i+1 < nNumEndings) sList += _T(";");
	}
	return sList;
}

bool CFileList::Reload() {
	CompleteList();
	if (Current() == NULL) {
		if (m_bIsSlideShowList) {
			m_fileList.clear();
		} else {
			FindFiles(); // there can be files now
		}
		m_iter = m_fileList.begin();
		return false;
	}

	CFileDesc current = *m_iter;
	if (m_bIsSlideShowList) {
		VerifyFiles(); // maybe some of the files got deleted or moved
		m_iter = FindFile(current.GetName());
		return false;
	}

	std::list<CFileDesc> oldList;
	oldList.swap(m_fileList);
	FindFiles();
	m_iter = FindFile(current.GetName()); // go again to current file
	if (m_iter == m_fileList.end() || _tcsicmp(m_iter->GetTitle(), current.GetTitle()) == 0) {
		return false;
	}

	// Renamed by another program: a new name, but the same size and modification time
	std::set<CString> oldNames;
	std::list<CFileDesc>::iterator iter;
	for (iter = oldList.begin(); iter != oldList.end(); iter++) {
		oldNames.insert(CString(iter->GetTitle()).MakeLower());
	}
	for (iter = m_fileList.begin(); iter != m_fileList.end(); iter++) {
		if (iter->GetFileSize() == current.GetFileSize() && ::CompareFileTime(&iter->GetLastModTime(), &current.GetLastModTime()) == 0 &&
			oldNames.count(CString(iter->GetTitle()).MakeLower()) == 0) {
			m_iter = iter;
			return true;
		}
	}

	// Deleted: use the file that followed, or the last one
	m_iter = m_fileList.begin();
	while (std::next(m_iter) != m_fileList.end() && !(current < *m_iter)) {
		m_iter++;
	}
	return false;
}

bool CFileList::CurrentFileExists() const {
	if (Current() != NULL) {
		return ::GetFileAttributes(Current()) != INVALID_FILE_ATTRIBUTES;
	}
	return false;
}

bool CFileList::DriveHasRecycleBin(LPCTSTR filePath) {
	TCHAR driveLetter[3];
	if (_tcslen(filePath) < 3) return false;
	if (_tcslen(filePath) >= MAX_PATH) return false; // not supported by the recycle bin, Windows deletes the file permanently
	driveLetter[0] = filePath[0];
	driveLetter[1] = filePath[1];
	driveLetter[2] = 0;

	if (driveLetter[0] == _T('\\') && driveLetter[1] == _T('\\')) return false; // remote drive, no recycle bin

	CString recycleBin = CString((LPCTSTR(driveLetter))) + _T("\\$Recycle.Bin\\");

	DWORD attributes = ::GetFileAttributes(recycleBin);
	if (attributes == INVALID_FILE_ATTRIBUTES) return false;
	if (attributes & FILE_ATTRIBUTE_DIRECTORY) return true; // this is a directory!

	return false; // this is not a directory!
}

bool CFileList::DeleteFile(LPCTSTR fileNameWithPath) const {
	if (fileNameWithPath != NULL) {
		// append a double null character, the path can be longer than MAX_PATH
		std::vector<TCHAR> fileName(fileNameWithPath, fileNameWithPath + _tcslen(fileNameWithPath));
		fileName.resize(fileName.size() + 2, 0);

		SHFILEOPSTRUCT fileOp{ 0 };
		fileOp.hwnd = NULL;
		fileOp.wFunc = FO_DELETE;
		fileOp.pFrom = fileName.data();
		fileOp.pTo = NULL;
		fileOp.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION;
		fileOp.hNameMappings = NULL;
		if (::SHFileOperation(&fileOp) == 0 && !fileOp.fAnyOperationsAborted) {
			return true;
		}
	}
	return false;
}

void CFileList::FileHasRenamed(LPCTSTR sOldFileName, LPCTSTR sNewFileName) {
	CompleteList();
	if (_tcsicmp(sOldFileName, m_sInitialFile) == 0) {
		m_sInitialFile = sNewFileName;
	}
	std::list<CFileDesc>::iterator iter;
	for (iter = m_fileList.begin( ); iter != m_fileList.end( ); iter++ ) {
		if (_tcsicmp(sOldFileName, iter->GetName()) == 0) {
			iter->SetName(sNewFileName);
		}
	}
}

void CFileList::Next() {
	CompleteList();
	if (m_iter != m_fileList.end()) {
		m_iter++;
		if (m_iter == m_fileList.end()) {
			m_iter = m_fileList.begin();
		}
	}
}

void CFileList::Prev() {
	CompleteList();
	if (m_iter != m_fileList.end()) {
		if (m_iter == m_fileList.begin()) {
			m_iter = m_fileList.end();
		}
		m_iter--;
	}
}

void CFileList::First() {
	CompleteList();
	m_iter = m_fileList.begin();
}

void CFileList::Last() {
	CompleteList();
	m_iter = m_fileList.end();
	if (!m_fileList.empty()) {
		m_iter--;
	}
}

void CFileList::AwayFromCurrent() {
	CompleteList();
	if (m_fileList.size() > 1) {
		Next();
	} else {
		m_iter = m_fileList.end(); // there is no other image
	}
}

LPCTSTR CFileList::Current() const {
	if (m_iter != m_fileList.end()) {
		return m_iter->GetName();
	} else {
		return NULL;
	}
}

LPCTSTR CFileList::CurrentFileTitle() const {
	LPCTSTR sCurrent = Current();
	if (sCurrent != NULL) {
		LPCTSTR sTitle = _tcsrchr(sCurrent, _T('\\'));
		if (sTitle == NULL) sTitle = sCurrent; else sTitle++;
		return sTitle;
	} else {
		return NULL;
	}
}

LPCTSTR CFileList::CurrentDirectory() const {
	if (m_sDirectory.GetLength() > 0) {
		return m_sDirectory;
	} else {
		return NULL;
	}
}

bool CFileList::GotoFile(LPCTSTR sFileName) {
	CompleteList();
	for (std::list<CFileDesc>::iterator iter = m_fileList.begin(); iter != m_fileList.end(); iter++) {
		if (iter->GetName().CompareNoCase(sFileName) == 0) {
			m_iter = iter;
			return true;
		}
	}
	return false;
}

int CFileList::CurrentIndex() const {
	int i = 0;
	std::list<CFileDesc>::const_iterator iter;
	for (iter = m_fileList.begin( ); iter != m_fileList.end( ); iter++ ) {
		if (iter == m_iter) {
			return i;
		}
		i++;
	}
	return -1;
}

const FILETIME* CFileList::CurrentModificationTime() const {
	if (m_iter != m_fileList.end()) {
		return &(m_iter->GetLastModTime());
	} else {
		return NULL;
	}
}

LPCTSTR CFileList::PeekNextPrev(int nIndex, bool bForward) {
	if (nIndex > 0 && IsLoading()) {
		return NULL;
	}
	std::list<CFileDesc>::iterator thisIter = m_iter;
	for (int i = 0; i < nIndex; i++) {
		if (bForward) Next(); else Prev();
	}
	LPCTSTR sFileName = Current();
	m_iter = thisIter;
	return sFileName;
}

void CFileList::SetSorting(Helpers::ESorting eSorting, bool sortAscending) {
	CompleteList();
	if (eSorting != CFileDesc::GetSorting() || sortAscending != CFileDesc::IsSortedAscending()) {
		CString sThisFile = (m_iter != m_fileList.end()) ? m_iter->GetName() : "";
		CFileDesc::SetSorting(eSorting, sortAscending);
		m_fileList.sort();
		m_iter = FindFile(sThisFile);
	}
}

Helpers::ESorting CFileList::GetSorting() const {
	return CFileDesc::GetSorting();
}

bool CFileList::IsSortedAscending() const {
	return CFileDesc::IsSortedAscending();
}

bool CFileList::CanOpenCurrentFileForReading() const
{
	LPCTSTR sCurrentFile = Current();
	if (sCurrentFile != NULL && sCurrentFile[0] != 0) {
		HANDLE hFile = ::CreateFile(Current(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (hFile != NULL) {
			::CloseHandle(hFile);
			return true;
		}
	}
	return false;
}

///////////////////////////////////////////////////////////////////////////////////
// Private
///////////////////////////////////////////////////////////////////////////////////

std::list<CFileDesc>::iterator CFileList::FindFile(const CString& sName) {
	int nStart = sName.ReverseFind(_T('\\')) + 1;
	if (nStart == sName.GetLength()) {
		return m_fileList.begin();
	}
	std::list<CFileDesc>::iterator iter;
	for (iter = m_fileList.begin( ); iter != m_fileList.end( ); iter++ ) {
		if (_tcsicmp((LPCTSTR)sName + nStart, iter->GetTitle()) == 0) {
			return iter;
		}
	}
	return m_fileList.begin(); // in case the file was not found
}

static std::vector<CString> GetFileEndings() {
	LPCTSTR* allFileEndings = GetSupportedFileEndingList();
	return std::vector<CString>(allFileEndings, allFileEndings + nNumEndings);
}

// Reads the names of all image files in the folder with a single query, this is important for network drives
void CFileList::ReadFolder(const CString& sDirectory, const std::vector<CString>& endings, const std::atomic<bool>* pCancel, std::list<CFileDesc>& files) {
	WIN32_FIND_DATA data;
	HANDLE hFind = ::FindFirstFileEx(sDirectory + _T("\\*"), FindExInfoBasic, &data, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
	if (hFind == INVALID_HANDLE_VALUE) {
		return;
	}
	do {
		LPCTSTR sEnding = _tcsrchr(data.cFileName, _T('.'));
		if (sEnding == NULL || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
			continue;
		}
		for (const CString& sSupported : endings) {
			if (sSupported.CompareNoCase(sEnding + 1) == 0) {
				files.push_back(CFileDesc(sDirectory + _T('\\') + data.cFileName, &data.ftLastWriteTime, ((__int64)data.nFileSizeHigh << 32) + data.nFileSizeLow));
				break;
			}
		}
	} while ((pCancel == NULL || !*pCancel) && ::FindNextFile(hFind, &data));
	::FindClose(hFind);
}

void CFileList::FindFiles() {
	m_fileList.clear();
	if (!m_sDirectory.IsEmpty()) {
		ReadFolder(m_sDirectory, GetFileEndings(), NULL, m_fileList);
	}
	m_fileList.sort();
}

// Puts the initial file to the list and starts to read the other files. Returns false if the file does not exist.
bool CFileList::StartLoading(HWND hNotifyWnd) {
	WIN32_FIND_DATA data;
	HANDLE hFind = m_sDirectory.IsEmpty() ? INVALID_HANDLE_VALUE : ::FindFirstFile(m_sInitialFile, &data);
	if (hFind == INVALID_HANDLE_VALUE) {
		return false;
	}
	::FindClose(hFind);
	if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
		return false;
	}
	m_fileList.push_back(CFileDesc(m_sDirectory + _T('\\') + data.cFileName, &data.ftLastWriteTime, ((__int64)data.nFileSizeHigh << 32) + data.nFileSizeLow));
	m_iter = m_fileList.begin();

	m_pLoader.reset(new CLoader());
	CLoader* pLoader = m_pLoader.get();
	CString sDirectory((LPCTSTR)m_sDirectory); // not sharing the buffer
	std::vector<CString> endings = GetFileEndings();
	unsigned int nRandomSeed = (unsigned int)rand(); // each thread has its own random numbers
	try {
		pLoader->thread = std::thread([=]() {
			srand(nRandomSeed);
			ReadFolder(sDirectory, endings, &pLoader->bCancel, pLoader->files);
			if (!pLoader->bCancel) {
				pLoader->files.sort();
				pLoader->bFinished = true;
				::PostMessage(hNotifyWnd, WM_FILE_LIST_LOADED, 0, 0);
			}
		});
	} catch (const std::system_error&) {
		m_pLoader.reset();
		m_fileList.clear();
		return false;
	}
	return true;
}

void CFileList::CompleteList() {
	if (m_pLoader == NULL) {
		return;
	}
	m_pLoader->thread.join();
	std::list<CFileDesc>& files = m_pLoader->files;
	// The entry of the initial file is kept as there are iterators and pointers to it, all others are added around it
	std::list<CFileDesc>::iterator iter;
	for (iter = files.begin(); iter != files.end(); iter++) {
		if (_tcsicmp(iter->GetTitle(), m_iter->GetTitle()) == 0) {
			iter = files.erase(iter);
			break;
		}
	}
	m_fileList.splice(m_fileList.end(), files, iter, files.end());
	m_fileList.splice(m_fileList.begin(), files);
	m_pLoader.reset();
}

bool CFileList::OnListLoaded() {
	if (m_pLoader == NULL || !m_pLoader->bFinished) {
		return false; // already completed, or a message of the previous list
	}
	CompleteList();
	return true;
}

void CFileList::VerifyFiles() {
	std::list<CFileDesc>::iterator iter;
	for (iter = m_fileList.begin( ); iter != m_fileList.end( ); iter++ ) {
		if (::GetFileAttributes(iter->GetName()) == INVALID_FILE_ATTRIBUTES) {
			iter = m_fileList.erase(iter);
			if (iter == m_fileList.end()) {
				break;
			}
		}
	}
}

bool CFileList::IsImageFile(const CString & sEnding) {
	CString sEndingLC = sEnding;
	sEndingLC.MakeLower();
	LPCTSTR* allFileEndings = GetSupportedFileEndingList();
	for (int i = 0; i < nNumEndings; i++) {
		if (allFileEndings[i] == sEndingLC) {
			return true;
		}
	}
	return false;
}

bool CFileList::TryReadingSlideShowList(const CString & sSlideShowFile) {
	FILE *fptr;
	if ((fptr = _tfopen(sSlideShowFile,_T("rb"))) == NULL) {
		return false;
	}
	// Try to detect if this is a UTF16 Unicode text file or a ANSI or UTF-8 coded file
	const int NUMPROBE = 64;
	uint8 buff[NUMPROBE];
	bool bUnicode;
	bool bUTF8Marker = false;
	int nSeekPos = 0;
	int nRealProbe = (int)fread(buff, 1, NUMPROBE, fptr);
	if (nRealProbe < 16) {
		// file is too short for a good guess
		bUnicode = false;
	} else {
		if (buff[0] == 0xFF && buff[1] == 0xFE) {
			// Unicode byte order marker, only supporting little endian unicode files
			bUnicode = true;
			nSeekPos = 2;
		} else if (buff[0] == 0xEF && buff[1] == 0xBB && buff[2] == 0xBF) {
			// UTF-8 encoded text file
			bUTF8Marker = true;
		} else {
			// Use a heuristic in case the BOM is missing
			int nGood = 0;
			for (int i = 0; i < nRealProbe; i++) {
				if (i & 1) {
					if (buff[i] == 0) nGood++;
				} else {
					if (buff[i] != 0) nGood++;
				}
			}
			bUnicode = nGood > nRealProbe*2/3;
		}
	}

	bool bIsUTF8EncodedXML = strstr((char*)buff, "encoding=\"utf-8\"") != NULL;
	if (bUTF8Marker || bIsUTF8EncodedXML) {
		// UTF-8 encoded text file, open the file in UTF-8 mode, it will be read as Unicode
		fclose(fptr);
		if ((fptr = _tfopen(sSlideShowFile,_T("r, ccs=UTF-8"))) == NULL) {
			return false;
		}
		nSeekPos = bIsUTF8EncodedXML ? max(0, (int)(strchr((char*)buff, '<') - (char*)buff)) : 3;
		bUnicode = true;
	}

	int FILE_BUFFER_SIZE = CSettingsProvider::This().MaxSlideShowFileListSize() * 1024;
	char* fileBuff = new char[FILE_BUFFER_SIZE];
	char* fileBuffOrig = fileBuff;
	wchar_t* wideFileBuff = (wchar_t*)fileBuff; // same buffer interpreted as Unicode
	fseek(fptr, nSeekPos, SEEK_SET);
	int nRealFileSizeChars = (int)fread(fileBuff, 1, FILE_BUFFER_SIZE, fptr);
	if (bUnicode) nRealFileSizeChars = nRealFileSizeChars/2;

	const int LINE_BUFF_SIZE = 512;
	TCHAR lineBuff[LINE_BUFF_SIZE + 1];
	bool bValid = true;
	int nTotalChars = 0;

	do {
		int nNumChars = 0;
		if (bUnicode) {
			wchar_t* pRunning = wideFileBuff;
			bool bIsNull = false;
			while (*pRunning != L'\n' && nNumChars < LINE_BUFF_SIZE && nTotalChars < nRealFileSizeChars) {
				if (*pRunning == 0) {
					bIsNull = true;
				}
				pRunning++; nNumChars++; nTotalChars++;
			}
			bValid = nNumChars < 512 && !bIsNull;
			if (bValid) {
				memcpy(lineBuff, wideFileBuff, (pRunning - wideFileBuff)*sizeof(TCHAR));
			}
			wideFileBuff = pRunning+1;
			nTotalChars++;
		} else {
			char* pRunning = fileBuff;
			bool bIsNull = false;
			while (*pRunning != '\n' && nNumChars < LINE_BUFF_SIZE && nTotalChars < nRealFileSizeChars) {
				if (*pRunning == 0) {
					bIsNull = true;
				}
				pRunning++; nNumChars++; nTotalChars++;
			}
			bValid = nNumChars < LINE_BUFF_SIZE && !bIsNull;
			if (bValid) {
				size_t nDummy;
				mbstowcs_s(&nDummy, lineBuff, LINE_BUFF_SIZE, fileBuff, pRunning - fileBuff);
			}
			fileBuff = pRunning+1;
			nTotalChars++;
		}
		if (!bValid) {
			// the file contains very long lines or null characters, it is most likely not a text file
			fclose(fptr);
			delete[] fileBuffOrig;
			return false;
		}
		// one line in lineBuff, check if there is a valid file name
		bool bRelativePath = false;
		lineBuff[nNumChars] = _T('\n'); // force end
		lineBuff[nNumChars + 1] = 0; // terminate line string
		TCHAR* pStart = _tcsstr(lineBuff, _T("\\\\"));
		if (pStart == NULL) {
			pStart = _tcsstr(lineBuff+1, _T(":\\"));
			if (pStart != NULL) {
				pStart--;
			} else {
				// try to find file name with relative path
				LPCTSTR* allFileEndings = GetSupportedFileEndingList();
				for (int i = 0; i < nNumEndings; i++) {
					pStart = Helpers::stristr(lineBuff, (LPCTSTR)(CString(_T(".")) + allFileEndings[i]));
					if (pStart != NULL) {
						while (pStart >= lineBuff && *pStart != _T('"') && *pStart != _T('>')) pStart--;
						pStart++;
						bRelativePath = true;
						break;
					}
				}
			}
			
		}
		if (pStart != NULL) {
			// extract file name and add to list of files to show
			TCHAR* pEnd = pStart;
			while (*pEnd != _T('\r') && *pEnd != _T('\n') && *pEnd != _T('"') && *pEnd != _T('<')) {
				pEnd++;
			}
			*pEnd = 0;
			AddToFileList(m_fileList, bRelativePath ? (m_sDirectory + _T('\\') + pStart) : pStart);
		}
	} while (nTotalChars < nRealFileSizeChars);

	fclose(fptr);
	delete[] fileBuffOrig;
	return true;
}
