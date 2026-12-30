
#include "stdafx.h"
#include "TJPEGWrapper.h"
#include "turbojpeg.h"
#include "MaxImageDef.h"
#include "ICCProfileTransform.h"
#include "Helpers.h"
#include <memory>

// Converts the colors of the embedded profile to sRGB
static void ConvertToSRGB(tjhandle hDecoder, unsigned char* pPixelData, int nWidth, int nHeight) {
	unsigned char* pProfile = NULL;
	size_t nProfileSize = 0;
	if (tj3GetICCProfile(hDecoder, &pProfile, &nProfileSize) == 0 && pProfile != NULL) {
		void* transform = ICCProfileTransform::CreateTransform(pProfile, (unsigned int)nProfileSize, ICCProfileTransform::FORMAT_BGR);
		ICCProfileTransform::DoTransform(transform, pPixelData, pPixelData, nWidth, nHeight, TJPAD(nWidth * 3));
		ICCProfileTransform::DeleteTransform(transform);
	}
	tj3Free(pProfile);
}

// CMYK images of Adobe programs contain inverted values, they are marked with an APP14 segment
static bool HasAdobeMarker(const unsigned char* pBuffer, int nSize) {
	const unsigned char* pMarker = (const unsigned char*)Helpers::FindJPEGMarker((void*)pBuffer, nSize, 0xEE);
	return pMarker != NULL && pMarker + 9 <= pBuffer + nSize && memcmp(pMarker + 4, "Adobe", 5) == 0;
}

// Converts a CMYK image to BGR with the embedded profile. Returns NULL if there is no usable profile.
static unsigned char* ReadCMYKImage(tjhandle hDecoder, const unsigned char* pBuffer, int nSize, int nWidth, int nHeight, bool& bOutOfMemory) {
	unsigned char* pProfile = NULL;
	size_t nProfileSize = 0;
	void* transform = NULL;
	if (HasAdobeMarker(pBuffer, nSize) && tj3GetICCProfile(hDecoder, &pProfile, &nProfileSize) == 0 && pProfile != NULL) {
		transform = ICCProfileTransform::CreateTransform(pProfile, (unsigned int)nProfileSize, ICCProfileTransform::FORMAT_CMYK_INVERTED);
	}
	tj3Free(pProfile);
	if (transform == NULL) {
		return NULL;
	}
	std::unique_ptr<unsigned char[]> pCMYK(new(std::nothrow) unsigned char[(size_t)nWidth * 4 * nHeight]);
	unsigned char* pPixelData = new(std::nothrow) unsigned char[(size_t)TJPAD(nWidth * 3) * nHeight];
	bOutOfMemory = pCMYK == NULL || pPixelData == NULL;
	if (bOutOfMemory || tj3Decompress8(hDecoder, pBuffer, nSize, pCMYK.get(), nWidth * 4, TJPF_CMYK) != 0 ||
		!ICCProfileTransform::DoTransform(transform, pCMYK.get(), pPixelData, nWidth, nHeight)) {
		delete[] pPixelData;
		pPixelData = NULL;
	}
	ICCProfileTransform::DeleteTransform(transform);
	return pPixelData;
}

void * TurboJpeg::ReadImage(int &width,
					   int &height,
					   int &nchannels,
					   TJSAMP &chromoSubsampling,
					   bool &outOfMemory,
					   const void *buffer,
					   int sizebytes)
{
	outOfMemory = false;
	width = height = 0;
	nchannels = 3;
	chromoSubsampling = TJSAMP_420;

	tjhandle hDecoder = tj3Init(TJINIT_DECOMPRESS);
	if (hDecoder == NULL) {
		return NULL;
	}

	unsigned char* pPixelData = NULL;
	int nResult = tj3DecompressHeader(hDecoder, (unsigned char*)buffer, sizebytes);
	if (nResult == 0) {
		width = tj3Get(hDecoder, TJPARAM_JPEGWIDTH);
		height = tj3Get(hDecoder, TJPARAM_JPEGHEIGHT);
		chromoSubsampling = (TJSAMP)tj3Get(hDecoder, TJPARAM_SUBSAMP);
		if (abs((double)width * height) > MAX_IMAGE_PIXELS) {
			outOfMemory = true;
		} else if (tj3Get(hDecoder, TJPARAM_COLORSPACE) == TJCS_CMYK || tj3Get(hDecoder, TJPARAM_COLORSPACE) == TJCS_YCCK) {
			if (width <= MAX_IMAGE_DIMENSION && height <= MAX_IMAGE_DIMENSION) pPixelData = ReadCMYKImage(hDecoder, (const unsigned char*)buffer, sizebytes, width, height, outOfMemory);
		} else if (width <= MAX_IMAGE_DIMENSION && height <= MAX_IMAGE_DIMENSION && chromoSubsampling != TJSAMP_UNKNOWN) {
			pPixelData = new(std::nothrow) unsigned char[TJPAD(width * 3) * height];
			if (pPixelData != NULL) {
				nResult = tj3Decompress8(hDecoder, (unsigned char*)buffer, sizebytes, pPixelData, TJPAD(width * 3), TJPF_BGR);
				if (nResult != 0) {
					delete[] pPixelData;
					pPixelData = NULL;
				} else {
					ConvertToSRGB(hDecoder, pPixelData, width, height);
				}
			} else {
				outOfMemory = true;
			}
		}
	}

	tj3Destroy(hDecoder);

	return pPixelData;
}

// Progressive images need memory for all coefficients and are not read faster with reduced size
static bool CanReadReduced(tjhandle hDecoder) {
	int nColorSpace = tj3Get(hDecoder, TJPARAM_COLORSPACE);
	return tj3Get(hDecoder, TJPARAM_PROGRESSIVE) == 0 && tj3Get(hDecoder, TJPARAM_PRECISION) == 8 && tj3Get(hDecoder, TJPARAM_LOSSLESS) == 0 &&
		nColorSpace != TJCS_CMYK && nColorSpace != TJCS_YCCK && tj3Get(hDecoder, TJPARAM_SUBSAMP) != TJSAMP_UNKNOWN;
}

// Reads the image with 1/2, 1/4 or 1/8 of its width and height
static unsigned char* DecodeReduced(tjhandle hDecoder, const void* pBuffer, int nSize, int nDenominator, int& width, int& height) {
	tjscalingfactor factor = { 1, nDenominator };
	if (tj3SetScalingFactor(hDecoder, factor) != 0) return NULL;
	width = TJSCALED(tj3Get(hDecoder, TJPARAM_JPEGWIDTH), factor);
	height = TJSCALED(tj3Get(hDecoder, TJPARAM_JPEGHEIGHT), factor);
	unsigned char* pPixelData = new(std::nothrow) unsigned char[(size_t)TJPAD(width * 3) * height];
	if (pPixelData != NULL && tj3Decompress8(hDecoder, (const unsigned char*)pBuffer, nSize, pPixelData, TJPAD(width * 3), TJPF_BGR) != 0) {
		delete[] pPixelData;
		pPixelData = NULL;
	}
	if (pPixelData != NULL) ConvertToSRGB(hDecoder, pPixelData, width, height);
	return pPixelData;
}

void * TurboJpeg::ReadTooLargeImage(int &width, int &height, int &fullWidth, int &fullHeight, const void *buffer, int sizebytes) {
	const double MAX_REDUCED_PIXELS = 150e6;
	void* pPixelData = NULL;
	tjhandle hDecoder = tj3Init(TJINIT_DECOMPRESS);
	if (hDecoder != NULL && tj3DecompressHeader(hDecoder, (const unsigned char*)buffer, sizebytes) == 0) {
		fullWidth = tj3Get(hDecoder, TJPARAM_JPEGWIDTH);
		fullHeight = tj3Get(hDecoder, TJPARAM_JPEGHEIGHT);
		double dPixels = (double)fullWidth * fullHeight;
		if (dPixels > MAX_IMAGE_PIXELS && CanReadReduced(hDecoder)) {
			int nDenominator = 2;
			while (nDenominator < 8 && dPixels / (nDenominator * nDenominator) > MAX_REDUCED_PIXELS) nDenominator *= 2;
			pPixelData = DecodeReduced(hDecoder, buffer, sizebytes, nDenominator, width, height);
		}
	}
	if (hDecoder != NULL) tj3Destroy(hDecoder);
	return pPixelData;
}

void * TurboJpeg::ReadReducedImage(int &width, int &height, int &fullWidth, int &fullHeight,
								  int minWidth, int minHeight, const void *buffer, int sizebytes) {
	const double MIN_PIXELS = 16e6; // for smaller images, painting twice takes longer than what is gained
	void* pPixelData = NULL;
	tjhandle hDecoder = tj3Init(TJINIT_DECOMPRESS);
	if (hDecoder != NULL && tj3DecompressHeader(hDecoder, (const unsigned char*)buffer, sizebytes) == 0) {
		fullWidth = tj3Get(hDecoder, TJPARAM_JPEGWIDTH);
		fullHeight = tj3Get(hDecoder, TJPARAM_JPEGHEIGHT);
		if ((double)fullWidth * fullHeight >= MIN_PIXELS && (double)fullWidth * fullHeight <= MAX_IMAGE_PIXELS &&
			fullWidth <= MAX_IMAGE_DIMENSION && fullHeight <= MAX_IMAGE_DIMENSION && CanReadReduced(hDecoder)) {
			// The image can be rotated by 90 degrees, use a size that is sufficient for both orientations
			double dFit = max(min((double)minWidth / fullWidth, (double)minHeight / fullHeight), min((double)minWidth / fullHeight, (double)minHeight / fullWidth));
			int nDenominator = 8;
			while (nDenominator > 1 && 1.0 / nDenominator < dFit) nDenominator /= 2;
			if (nDenominator > 1) pPixelData = DecodeReduced(hDecoder, buffer, sizebytes, nDenominator, width, height);
		}
	}
	if (hDecoder != NULL) tj3Destroy(hDecoder);
	return pPixelData;
}

void * TurboJpeg::Compress(const void *source,
					  int width,
					  int height,
					  int &len,
					  bool &outOfMemory,
					  int quality)
{
	outOfMemory = false;
	len = 0;
	tjhandle hEncoder = tj3Init(TJINIT_COMPRESS);
	if (hEncoder == NULL) {
		return NULL;
	}

	unsigned char* pJPEGCompressed = NULL;
	size_t nCompressedLen = 0;
	tj3Set(hEncoder, TJPARAM_SUBSAMP, TJSAMP_420);
	tj3Set(hEncoder, TJPARAM_QUALITY, quality);
	int nResult = tj3Compress8(hEncoder, (unsigned char*)source, width, TJPAD(width * 3), height, TJPF_BGR,
		&pJPEGCompressed, &nCompressedLen);
	if (nResult != 0 || nCompressedLen > INT_MAX) {
		if (pJPEGCompressed == NULL) {
			outOfMemory = true;
		}
		Free(pJPEGCompressed);
		pJPEGCompressed = NULL;
	}

	len = nCompressedLen;

	tj3Destroy(hEncoder);

	return pJPEGCompressed;
}

void TurboJpeg::Free(void* buffer) {
	tj3Free(buffer);
}
