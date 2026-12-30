#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <condition_variable>

// Loads small pictures of image files in a background thread. Windows creates them and keeps them for later use,
// this is a lot faster than loading the images.
class CThumbnailLoader
{
public:
	struct File {
		std::wstring sPath;
		ULONGLONG nModificationTime;
		bool operator<(const File& other) const {
			return (nModificationTime != other.nModificationTime) ? nModificationTime < other.nModificationTime : sPath < other.sPath;
		}
	};

	struct Thumbnail {
		HBITMAP hBitmap; // 32 bpp, NULL if there is no picture for this file
		SIZE size;
		bool bHasAlpha; // the colors are premultiplied then
		unsigned int nLastUsed;
	};

	// The message is posted to the window after a picture has been loaded
	CThumbnailLoader(HWND hWnd, UINT nMessage);
	~CThumbnailLoader();

	// Sets the files to load, the first ones are loaded first. Replaces the files of the last call that are not yet loaded.
	// The size of the pictures is limited to the given size.
	void Request(const std::vector<File>& files, SIZE maxSize);

	// Returns NULL if the picture is not yet loaded. The pointer is valid until the next call of Request().
	const Thumbnail* Get(const File& file);

private:
	HWND m_hWnd;
	UINT m_nMessage;
	SIZE m_maxSize;
	unsigned int m_nCounter;
	bool m_bTerminate;
	std::vector<File> m_queue; // last element is loaded next
	std::map<File, Thumbnail> m_thumbnails;
	std::mutex m_mutex;
	std::condition_variable m_wakeUp;
	std::thread m_thread;

	void ThreadProc();
	void Clear();
	void LimitSize(size_t nMaxCount);
	static Thumbnail Load(const std::wstring& sPath, SIZE maxSize);
};
