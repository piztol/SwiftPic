// Does not use the precompiled header because the shell interfaces need a newer Windows version than the rest of the program
#ifdef _WIN32_WINNT
#undef _WIN32_WINNT
#endif
#ifdef WINVER
#undef WINVER
#endif
#define _WIN32_WINNT 0x0600
#define WINVER 0x0600
#include "ThumbnailLoader.h"
#include <shobjidl.h>
#include <shlobj.h>
#include <algorithm>

static const size_t MAX_THUMBNAILS = 1200; // must be more than CThumbnailPanel requests at once

CThumbnailLoader::CThumbnailLoader(HWND hWnd, UINT nMessage) {
	m_hWnd = hWnd;
	m_nMessage = nMessage;
	m_maxSize.cx = m_maxSize.cy = 0;
	m_nCounter = 0;
	m_bTerminate = false;
	m_thread = std::thread(&CThumbnailLoader::ThreadProc, this);
}

CThumbnailLoader::~CThumbnailLoader() {
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_bTerminate = true;
	}
	m_wakeUp.notify_one();
	m_thread.join();
	Clear();
}

void CThumbnailLoader::Clear() {
	for (auto& entry : m_thumbnails) {
		if (entry.second.hBitmap != NULL) ::DeleteObject(entry.second.hBitmap);
	}
	m_thumbnails.clear();
}

void CThumbnailLoader::Request(const std::vector<File>& files, SIZE maxSize) {
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (maxSize.cx != m_maxSize.cx || maxSize.cy != m_maxSize.cy) {
			Clear(); // screen scaling has been changed
			m_maxSize = maxSize;
		}
		LimitSize(MAX_THUMBNAILS);
		m_queue.clear();
		for (auto iter = files.rbegin(); iter != files.rend(); ++iter) {
			if (m_thumbnails.find(*iter) == m_thumbnails.end()) {
				m_queue.push_back(*iter);
			}
		}
	}
	m_wakeUp.notify_one();
}

void CThumbnailLoader::LimitSize(size_t nMaxCount) {
	if (m_thumbnails.size() <= nMaxCount) {
		return;
	}
	std::vector<unsigned int> ages;
	for (const auto& entry : m_thumbnails) {
		ages.push_back(entry.second.nLastUsed);
	}
	// remove the older half
	std::nth_element(ages.begin(), ages.begin() + ages.size() / 2, ages.end());
	unsigned int nLimit = ages[ages.size() / 2];
	for (auto iter = m_thumbnails.begin(); iter != m_thumbnails.end(); ) {
		if (iter->second.nLastUsed < nLimit) {
			if (iter->second.hBitmap != NULL) ::DeleteObject(iter->second.hBitmap);
			iter = m_thumbnails.erase(iter);
		} else {
			++iter;
		}
	}
}

const CThumbnailLoader::Thumbnail* CThumbnailLoader::Get(const File& file) {
	std::lock_guard<std::mutex> lock(m_mutex);
	auto iter = m_thumbnails.find(file);
	if (iter == m_thumbnails.end()) {
		return NULL;
	}
	iter->second.nLastUsed = ++m_nCounter;
	return &iter->second; // elements of a map do not move when others are inserted
}

void CThumbnailLoader::ThreadProc() {
	::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
	HRESULT hResult = ::CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	{
		std::unique_lock<std::mutex> lock(m_mutex);
		while (true) {
			m_wakeUp.wait(lock, [this] { return m_bTerminate || !m_queue.empty(); });
			if (m_bTerminate) {
				break;
			}
			File file = m_queue.back();
			m_queue.pop_back();
			SIZE maxSize = m_maxSize;
			lock.unlock();
			Thumbnail thumbnail = Load(file.sPath, maxSize);
			lock.lock();
			bool bUse = maxSize.cx == m_maxSize.cx && maxSize.cy == m_maxSize.cy && m_thumbnails.find(file) == m_thumbnails.end();
			if (bUse) {
				thumbnail.nLastUsed = ++m_nCounter;
				m_thumbnails[file] = thumbnail;
				::PostMessage(m_hWnd, m_nMessage, 0, 0);
			} else if (thumbnail.hBitmap != NULL) {
				::DeleteObject(thumbnail.hBitmap);
			}
		}
	}
	if (SUCCEEDED(hResult)) {
		::CoUninitialize();
	}
}

CThumbnailLoader::Thumbnail CThumbnailLoader::Load(const std::wstring& sPath, SIZE maxSize) {
	Thumbnail thumbnail = { 0 };
	IShellItemImageFactory* pFactory = NULL;
	if (FAILED(::SHCreateItemFromParsingName(sPath.c_str(), NULL, IID_PPV_ARGS(&pFactory)))) {
		return thumbnail;
	}
	HBITMAP hBitmap = NULL;
	if (SUCCEEDED(pFactory->GetImage(maxSize, SIIGBF_THUMBNAILONLY, &hBitmap)) && hBitmap != NULL) {
		BITMAP info;
		if (::GetObject(hBitmap, sizeof(info), &info) != 0) {
			thumbnail.hBitmap = hBitmap;
			thumbnail.size.cx = info.bmWidth;
			thumbnail.size.cy = info.bmHeight;
			if (info.bmBitsPixel == 32 && info.bmBits != NULL) {
				// transparent if there are different alpha values, some formats set all of them to zero
				DWORD* pPixels = (DWORD*)info.bmBits;
				bool bOpaque = true, bAllZero = true, bMultiplied = true;
				for (LONG i = 0; i < info.bmWidth * info.bmHeight; i++) {
					BYTE nAlpha = (BYTE)(pPixels[i] >> 24);
					bOpaque = bOpaque && nAlpha == 255;
					bAllZero = bAllZero && nAlpha == 0;
					bMultiplied = bMultiplied && (pPixels[i] & 0xFF) <= nAlpha && ((pPixels[i] >> 8) & 0xFF) <= nAlpha && ((pPixels[i] >> 16) & 0xFF) <= nAlpha;
				}
				thumbnail.bHasAlpha = !bOpaque && !bAllZero;
				if (thumbnail.bHasAlpha && !bMultiplied) {
					// AlphaBlend() expects colors that are multiplied with the alpha value
					for (LONG i = 0; i < info.bmWidth * info.bmHeight; i++) {
						DWORD nPixel = pPixels[i], nAlpha = nPixel >> 24;
						pPixels[i] = (nAlpha << 24) | ((((nPixel >> 16) & 0xFF) * nAlpha + 127) / 255 << 16) |
							((((nPixel >> 8) & 0xFF) * nAlpha + 127) / 255 << 8) | (((nPixel & 0xFF) * nAlpha + 127) / 255);
					}
				}
			}
		} else {
			::DeleteObject(hBitmap);
		}
	}
	pFactory->Release();
	return thumbnail;
}
