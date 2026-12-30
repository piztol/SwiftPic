#pragma once

#include "FolderPicker.h"
#include "ProcessParams.h"
#include "AnnotationModel.h"
#include <map>
#include <thread>
#include <mutex>
#include <condition_variable>

class CJPEGImage;

// Options in the dialog to save an image: Quality and the size that the file will probably have.
// The size is measured by compressing the image (only some parts if it is large) in a background thread.
class CSaveOptions : public ISaveDialogOptions
{
public:
	// File types in the order in which they are shown in the dialog
	enum EType { Type_JPEG = 1, Type_BMP, Type_PNG, Type_TIFF, Type_WebP, Type_WebPLossless };

	// Must be called in the main thread. The image is not changed.
	// rect: Part of the image that will be saved
	// nLastQuality: Quality used the last time, zero for the default quality
	// nLosslessSize: Size of the file if a JPEG can be saved without compressing it again, else zero
	CSaveOptions(CJPEGImage* pImage, const CRect& rect, const CImageProcessingParams& params, EProcessingFlags eFlags,
		const Annotations::AnnotationList* pAnnotations, int nLastQuality, __int64 nLosslessSize);
	virtual ~CSaveOptions(); // waits for the background thread

	virtual bool HasQuality(UINT nType) { return nType == Type_JPEG || nType == Type_WebP; }
	virtual int DefaultQuality(UINT nType);
	virtual std::wstring GetSizeText(UINT nType, int nQuality);

private:
	typedef std::pair<int, int> Key; // type and quality

	std::vector<char> m_sample; // 24 bpp DIB
	std::vector<char> m_sampleAlpha; // 32 bpp DIB for formats that support transparency, empty if the image is not transparent
	int m_nBands; // the sample consists of this number of bands with equal height
	CSize m_sampleSize;
	CSize m_size;
	__int64 m_nLosslessSize;
	__int64 m_nMetaDataSize;

	std::map<Key, __int64> m_sizes; // zero if not possible
	Key m_requested;
	bool m_bRequested;
	bool m_bTerminate;
	std::mutex m_mutex;
	std::condition_variable m_wakeUp;
	std::thread m_thread;

	void CreateSample(CJPEGImage* pImage, const CRect& rect, const CImageProcessingParams& params, EProcessingFlags eFlags,
		const Annotations::AnnotationList* pAnnotations, int nBandHeight, bool bAlpha, std::vector<char>& sample);
	void ThreadProc();
	__int64 Measure(const Key& key);
};
