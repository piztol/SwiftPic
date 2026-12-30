#include "stdafx.h"

#include "ICCProfileTransform.h"
#include "Helpers.h"
#include <thread>
#include <vector>
#include <system_error>


#include "lcms2.h"
#define TYPE_LabA_8 (COLORSPACE_SH(PT_Lab)|EXTRA_SH(1)|CHANNELS_SH(3)|BYTES_SH(1))


void* ICCProfileTransform::GetSRGBProfile()
{
	static cmsHPROFILE profile = cmsCreate_sRGBProfile(); // initialized only once, also with several threads
	return profile;
}

// Returns if the transform leaves the colors as they are, true for the many images that contain a sRGB profile
static bool IsIdentity(cmsHTRANSFORM transform, int nChannels, bool bSwapRedBlue)
{
	const int STEPS = 9;
	const int NUM_COLORS = STEPS * STEPS * STEPS;
	std::vector<uint8> input(NUM_COLORS * nChannels, 255), output(NUM_COLORS * nChannels, 255);
	for (int i = 0; i < NUM_COLORS; i++) {
		input[i * nChannels] = (uint8)(i % STEPS * 255 / (STEPS - 1));
		input[i * nChannels + 1] = (uint8)(i / STEPS % STEPS * 255 / (STEPS - 1));
		input[i * nChannels + 2] = (uint8)(i / (STEPS * STEPS) * 255 / (STEPS - 1));
	}
	cmsDoTransform(transform, input.data(), output.data(), NUM_COLORS);
	for (int i = 0; i < NUM_COLORS; i++) {
		for (int c = 0; c < 3; c++) {
			int nOut = output[i * nChannels + (bSwapRedBlue ? 2 - c : c)];
			if (abs(nOut - input[i * nChannels + c]) > 2) {
				return false;
			}
		}
	}
	return true;
}

void* ICCProfileTransform::CreateTransform(const void* profile, unsigned int size, PixelFormat format)
{
	if (profile == NULL || size == 0)
		return NULL; // No ICC Profile
	cmsUInt32Number inFormat, outFormat;
	switch (format) {
		case FORMAT_BGRA:
			inFormat = TYPE_BGRA_8;
			outFormat = TYPE_BGRA_8;
			break;
		case FORMAT_RGBA:
			inFormat = TYPE_RGBA_8;
			outFormat = TYPE_BGRA_8;
			break;
		case FORMAT_BGR:
			inFormat = TYPE_BGR_8;
			outFormat = TYPE_BGR_8;
			break;
		case FORMAT_RGB:
			inFormat = TYPE_RGB_8;
			outFormat = TYPE_BGR_8;
			break;
		case FORMAT_CMYK:
			inFormat = TYPE_CMYK_8;
			outFormat = TYPE_BGRA_8;
			break;
		case FORMAT_CMYK_INVERTED:
			inFormat = TYPE_CMYK_8_REV;
			outFormat = TYPE_BGR_8;
			break;
		default:
			return NULL;
	}
	bool bCMYK = format == FORMAT_CMYK || format == FORMAT_CMYK_INVERTED;
	if (GetSRGBProfile() == NULL)
		return NULL; // out of memory
	cmsHPROFILE hInProfile = cmsOpenProfileFromMem(profile, size);
	if (hInProfile == NULL)
		return NULL; // Invalid profile

	// Create transform from embedded profile to sRGB. The profile must match the pixels, profiles for grayscale are ignored.
	cmsHTRANSFORM transform = NULL;
	if (cmsGetColorSpace(hInProfile) == (bCMYK ? cmsSigCmykData : cmsSigRgbData)) {
		// CMYK: same conversion as in Windows, the colors do not depend on the program that shows the image
		transform = bCMYK ? cmsCreateTransform(hInProfile, inFormat, GetSRGBProfile(), outFormat, INTENT_PERCEPTUAL, 0) :
			cmsCreateTransform(hInProfile, inFormat, GetSRGBProfile(), outFormat, INTENT_RELATIVE_COLORIMETRIC,
				cmsFLAGS_BLACKPOINTCOMPENSATION | cmsFLAGS_COPY_ALPHA);
	}
	cmsCloseProfile(hInProfile);
	if (transform != NULL && !bCMYK && IsIdentity(transform, (format == FORMAT_BGRA || format == FORMAT_RGBA) ? 4 : 3, inFormat != outFormat)) {
		cmsDeleteTransform(transform);
		return NULL;
	}
	return transform;
}

bool ICCProfileTransform::DoTransform(void* transform, const void* inputBuffer, void* outputBuffer, unsigned int width, unsigned int height, unsigned int stride)
{
	if (transform == NULL || inputBuffer == NULL || outputBuffer == NULL || width == 0 || height == 0)
		return false;
	cmsUInt32Number inFormat = cmsGetTransformInputFormat(transform);
	int nchannels;
	switch (inFormat) {
		case TYPE_BGRA_8:
		case TYPE_RGBA_8:
		case TYPE_LabA_8:
		case TYPE_CMYK_8:
		case TYPE_CMYK_8_REV:
			nchannels = 4;
			break;
		case TYPE_BGR_8:
		case TYPE_RGB_8:
		case TYPE_Lab_8:
			nchannels = 3;
			break;
		default:
			return false;
	}
	if (stride == 0)
		stride = width * nchannels;
	cmsUInt32Number outFormat = cmsGetTransformOutputFormat(transform);
	unsigned int outStride = Helpers::DoPadding(width * (T_CHANNELS(outFormat) + T_EXTRA(outFormat)), 4);

	// Large images are converted in several horizontal strips at the same time, a transform can be used by several threads
	auto transformStrip = [=](unsigned int firstRow, unsigned int numRows) {
		cmsDoTransformLineStride(transform, (const uint8*)inputBuffer + (size_t)firstRow * stride, (uint8*)outputBuffer + (size_t)firstRow * outStride,
			width, numRows, stride, outStride, 0, 0);
	};
	const unsigned int PIXELS_PER_THREAD = 500000;
	unsigned int numThreads = (unsigned int)min((unsigned long long)min(8u, max(1u, std::thread::hardware_concurrency())),
		(unsigned long long)width * height / PIXELS_PER_THREAD + 1);
	numThreads = min(numThreads, height);
	std::vector<std::thread> threads;
	unsigned int firstRow = 0;
	for (unsigned int i = 1; i < numThreads; i++) {
		unsigned int endRow = (unsigned int)((unsigned long long)height * i / numThreads);
		try {
			threads.emplace_back(transformStrip, firstRow, endRow - firstRow);
		} catch (const std::system_error&) {
			break; // no more threads available, the rest is done below
		}
		firstRow = endRow;
	}
	transformStrip(firstRow, height - firstRow);
	for (std::thread& thread : threads) {
		thread.join();
	}
	return true;
}

void ICCProfileTransform::DeleteTransform(void* transform)
{
	if (transform != NULL)
		cmsDeleteTransform(transform);
}

void* ICCProfileTransform::CreateLabTransform(PixelFormat format) {
	cmsHTRANSFORM transform = NULL;
	cmsHPROFILE hLabProfile = NULL;
	try {
		hLabProfile = cmsCreateLab4Profile(cmsD50_xyY());
	} catch (...) {}

	if (hLabProfile == NULL || GetSRGBProfile() == NULL)
		return NULL; // Could not create profile

	// Create transform from CIELAB D50 (Photoshop "Lab mode") to sRGB
	cmsUInt32Number flags = cmsFLAGS_BLACKPOINTCOMPENSATION | cmsFLAGS_COPY_ALPHA;
	cmsUInt32Number inFormat, outFormat;
	switch (format) {
		case FORMAT_Lab:
			inFormat = TYPE_Lab_8;
			outFormat = TYPE_BGR_8;
			break;
		case FORMAT_LabA:
			inFormat = TYPE_LabA_8;
			outFormat = TYPE_BGRA_8;
			break;
		default:
			cmsCloseProfile(hLabProfile);
			return NULL;
	}
	transform = cmsCreateTransform(hLabProfile, inFormat, GetSRGBProfile(), outFormat, INTENT_RELATIVE_COLORIMETRIC, flags);
	cmsCloseProfile(hLabProfile);
	return transform;
}
