#include "StdAfx.h"
#include "SaveOptions.h"
#include "SaveImage.h"
#include "JPEGImage.h"
#include "BasicProcessing.h"
#include "AnnotationRenderer.h"
#include "SettingsProvider.h"
#include "Helpers.h"
#include "NLS.h"
#include <shlwapi.h>

static const int MAX_SAMPLE_PIXELS = 6000000;
static const int NUM_BANDS = 6;
static const int SLOW_FACTOR = 4; // slow formats only use this part of a large sample

CSaveOptions::CSaveOptions(CJPEGImage* pImage, const CRect& rect, const CImageProcessingParams& params, EProcessingFlags eFlags,
	const Annotations::AnnotationList* pAnnotations, int nLastQuality, __int64 nLosslessSize) {
	QualityLabel = CNLS::GetString(_T("Quality:"));
	SizeLabel = CNLS::GetString(_T("Estimated size:"));
	DefaultText = CNLS::GetString(_T("default"));
	Quality = nLastQuality;
	m_bRequested = m_bTerminate = false;
	m_nLosslessSize = nLosslessSize;
	m_nMetaDataSize = (pImage->GetEXIFData() == NULL) ? 0 : pImage->GetEXIFDataLength();
	m_size = rect.Size();
	m_nBands = 1;
	int nBandHeight = m_size.cy;
	if ((__int64)m_size.cx * m_size.cy > MAX_SAMPLE_PIXELS) {
		nBandHeight = max(16, MAX_SAMPLE_PIXELS / m_size.cx / NUM_BANDS / 16 * 16);
		m_nBands = NUM_BANDS;
		if (nBandHeight * NUM_BANDS >= m_size.cy) { // extremely wide image
			nBandHeight = m_size.cy;
			m_nBands = 1;
		}
	}
	m_sampleSize = CSize(m_size.cx, nBandHeight * m_nBands);

	pImage->EnableDimming(false);
	try {
		CreateSample(pImage, rect, params, eFlags, pAnnotations, nBandHeight, false, m_sample);
		if (pImage->IsTransparent()) {
			CreateSample(pImage, rect, params, eFlags, pAnnotations, nBandHeight, true, m_sampleAlpha);
		}
	} catch (...) {
		m_sample.clear(); // not enough memory, no size is shown
		m_sampleAlpha.clear();
	}
	pImage->EnableDimming(true);
	if (!m_sample.empty()) {
		m_thread = std::thread(&CSaveOptions::ThreadProc, this);
	}
}

void CSaveOptions::CreateSample(CJPEGImage* pImage, const CRect& rect, const CImageProcessingParams& params, EProcessingFlags eFlags,
	const Annotations::AnnotationList* pAnnotations, int nBandHeight, bool bAlpha, std::vector<char>& sample) {
	CJPEGImage::CAlphaModeScope alphaMode(pImage, bAlpha ? CJPEGImage::Alpha_Keep : CJPEGImage::Alpha_White);
	size_t nBandBytes = (size_t)Helpers::DoPadding(m_size.cx * (bAlpha ? 4 : 3), 4) * nBandHeight;
	sample.resize(nBandBytes * m_nBands);
	for (int i = 0; i < m_nBands; i++) {
		int nTop = rect.top + ((m_nBands == 1) ? 0 : (int)((__int64)(m_size.cy - nBandHeight) * i / (m_nBands - 1)));
		CSize bandSize(m_size.cx, nBandHeight);
		void* pDIB = pImage->GetDIB(pImage->OrigSize(), bandSize, CPoint(rect.left, nTop), params, eFlags);
		if (pDIB == NULL) {
			sample.clear();
			break;
		}
		char* pBand = sample.data() + nBandBytes * i;
		if (bAlpha) {
			memcpy(pBand, pDIB, nBandBytes);
		} else {
			CBasicProcessing::Convert32bppTo24bppDIB(bandSize.cx, bandSize.cy, pBand, pDIB, false);
		}
		if (pAnnotations != NULL && !pAnnotations->empty()) {
			CAnnotationRenderer::CTarget target(pBand, bandSize, bAlpha ? 4 : 3);
			target.HasAlpha = bAlpha;
			target.OriginX = -rect.left;
			target.OriginY = -nTop;
			CAnnotationRenderer::Render(target, *pAnnotations);
		}
		if (bAlpha) {
			CBasicProcessing::UnpremultiplyAlpha(bandSize.cx, bandSize.cy, pBand);
		}
	}
}

CSaveOptions::~CSaveOptions() {
	if (m_thread.joinable()) {
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			m_bTerminate = true;
		}
		m_wakeUp.notify_one();
		m_thread.join();
	}
}

int CSaveOptions::DefaultQuality(UINT nType) {
	return (nType == Type_WebP) ? CSettingsProvider::This().WEBPSaveQuality() : CSettingsProvider::This().JPEGSaveQuality();
}

std::wstring CSaveOptions::GetSizeText(UINT nType, int nQuality) {
	__int64 nSize = 0;
	if (nType == Type_BMP) {
		nSize = 54 + (__int64)Helpers::DoPadding(m_size.cx * 3, 4) * m_size.cy;
	} else if (nType == Type_JPEG && m_nLosslessSize > 0 && nQuality == DefaultQuality(nType)) {
		nSize = m_nLosslessSize;
	} else if (!m_sample.empty() && nType >= Type_JPEG && nType <= Type_WebPLossless) {
		Key key((int)nType, HasQuality(nType) ? nQuality : 0);
		std::lock_guard<std::mutex> lock(m_mutex);
		auto iter = m_sizes.find(key);
		if (iter == m_sizes.end()) {
			if (!m_bRequested || m_requested != key) {
				m_requested = key;
				m_bRequested = true;
				m_wakeUp.notify_one();
			}
			return CNLS::GetString(_T("Calculating..."));
		}
		nSize = iter->second;
	}
	if (nSize <= 0) {
		return L"-";
	}
	WCHAR sSize[64];
	::StrFormatByteSizeW(nSize, sSize, _countof(sSize));
	return sSize;
}

void CSaveOptions::ThreadProc() {
	std::unique_lock<std::mutex> lock(m_mutex);
	while (true) {
		m_wakeUp.wait(lock, [this] { return m_bTerminate || m_bRequested; });
		if (m_bTerminate) {
			return;
		}
		Key key = m_requested;
		lock.unlock();
		__int64 nSize = Measure(key);
		lock.lock();
		m_sizes[key] = nSize;
		if (m_requested == key) {
			m_bRequested = false;
		}
	}
}

__int64 CSaveOptions::Measure(const Key& key) {
	EImageFormat eFormat = (key.first == Type_JPEG) ? IF_JPEG : (key.first == Type_PNG) ? IF_PNG : (key.first == Type_TIFF) ? IF_TIFF : IF_WEBP;
	bool bLossless = key.first == Type_WebPLossless;
	__int64 nMetaDataSize = (eFormat == IF_JPEG) ? m_nMetaDataSize : 0;
	try {
		bool bAlpha = !m_sampleAlpha.empty() && CSaveImage::SupportsAlpha(eFormat);
		char* pSample = bAlpha ? m_sampleAlpha.data() : m_sample.data();
		int nHeight = m_sampleSize.cy;
		std::vector<char> part;
		if (bLossless && m_nBands > 1) {
			size_t nLine = Helpers::DoPadding(m_size.cx * (bAlpha ? 4 : 3), 4);
			int nBandHeight = m_sampleSize.cy / m_nBands, nPartHeight = max(1, nBandHeight / SLOW_FACTOR);
			for (int i = 0; i < m_nBands; i++) {
				part.insert(part.end(), pSample + nLine * nBandHeight * i, pSample + nLine * (nBandHeight * i + nPartHeight));
			}
			pSample = part.data();
			nHeight = nPartHeight * m_nBands;
		}
		__int64 nSize = CSaveImage::GetCompressedSize(eFormat, pSample, m_sampleSize.cx, nHeight, bAlpha, key.second, bLossless);
		return (nSize <= 0) ? 0 : (__int64)((double)nSize * m_size.cy / nHeight) + nMetaDataSize;
	} catch (...) {
		return 0;
	}
}
