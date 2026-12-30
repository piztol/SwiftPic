#include "stdafx.h"

#include "RAWWrapper.h"
#include "libraw/libraw.h"
#include "Helpers.h"
#include "ICCProfileTransform.h"
#include "TJPEGWrapper.h"
#include "RawMetadata.h"
#include "MaxImageDef.h"

CJPEGImage* RawReader::ReadImage(LPCTSTR strFileName, bool& bOutOfMemory, bool bGetThumb, bool bAcceptSmallThumb)
{
	unsigned char* pPixelData = NULL;

	LibRaw RawProcessor;
	if (RawProcessor.open_file(strFileName) != LIBRAW_SUCCESS) {
		return NULL;
	}
	int width, height, colors, bps;
	
	CJPEGImage* Image = NULL;
	if (!bGetThumb) {
		RawProcessor.imgdata.params.output_bps = 8;
		RawProcessor.imgdata.params.user_qual = 2; // PPG, much faster than the default AHD with nearly the same result

		// Must unpack and process first to get accurate info
		if (RawProcessor.unpack() != LIBRAW_SUCCESS || RawProcessor.dcraw_process() != LIBRAW_SUCCESS) {
			return NULL;
		}

		RawProcessor.get_mem_image_format(&width, &height, &colors, &bps);

		if (width > MAX_IMAGE_DIMENSION || height > MAX_IMAGE_DIMENSION) {
			return NULL;
		}

		if ((double)width * height > MAX_IMAGE_PIXELS) {
			bOutOfMemory = true;
			return NULL;
		}

		int stride = Helpers::DoPadding(width * colors, 4);
		
		pPixelData = new(std::nothrow) unsigned char[stride * height];
		if (pPixelData == NULL) {
			bOutOfMemory = true;
			return NULL;
		}
		if (RawProcessor.copy_mem_image(pPixelData, stride, 1) != LIBRAW_SUCCESS) {
			delete[] pPixelData;
			return NULL;
		}

		void* transform = ICCProfileTransform::CreateTransform(RawProcessor.imgdata.color.profile, RawProcessor.imgdata.color.profile_length, ICCProfileTransform::FORMAT_BGR);
		ICCProfileTransform::DoTransform(transform, pPixelData, pPixelData, width, height, stride);
		ICCProfileTransform::DeleteTransform(transform);

		CRawMetadata* metadata = new CRawMetadata(RawProcessor.imgdata.idata.make, RawProcessor.imgdata.idata.model, RawProcessor.imgdata.other.timestamp,
			((int)RawProcessor.imgdata.color.flash_used & 1) != 0 /* EXIF flags */, RawProcessor.imgdata.other.iso_speed, RawProcessor.imgdata.other.shutter,
			RawProcessor.imgdata.other.focal_len, RawProcessor.imgdata.other.aperture, RawProcessor.imgdata.sizes.flip, width, height,
			RawProcessor.imgdata.other.parsed_gps.latitude, RawProcessor.imgdata.other.parsed_gps.latref, RawProcessor.imgdata.other.parsed_gps.longitude,
			RawProcessor.imgdata.other.parsed_gps.longref, RawProcessor.imgdata.other.parsed_gps.altitude, RawProcessor.imgdata.other.parsed_gps.altref);
		metadata->SetLens(RawProcessor.imgdata.lens.Lens);

		if (pPixelData)
			Image = new CJPEGImage(width, height, pPixelData, NULL, colors, 0, IF_CameraRAW, false, 0, 1, 0, NULL, false, metadata);
	} else if (RawProcessor.unpack_thumb() == LIBRAW_SUCCESS) {
		// the type of some previews (Sigma) is only known after unpacking
		TJSAMP eChromoSubSampling;
		// Old cameras store tiny previews. Pictures without color filter (film scanners) are not developed well, keep their preview.
		const libraw_data_t& data = RawProcessor.imgdata;
		int nPreview = max((int)data.thumbnail.twidth, (int)data.thumbnail.theight);
		if (!bAcceptSmallThumb && data.idata.filters != 0 && nPreview < 1000 && nPreview * 2 < max((int)data.sizes.width, (int)data.sizes.height)) {
			return NULL;
		}
		libraw_processed_image_t* thumb = RawProcessor.dcraw_make_mem_thumb();
		if (thumb == NULL) {
			return NULL;
		}
		if (thumb->type == LIBRAW_IMAGE_BITMAP) {
			// uncompressed preview, RGB without padding
			if (thumb->bits == 8 && thumb->colors == 3 && (size_t)thumb->width * thumb->height * 3 <= thumb->data_size) {
				int nStride = Helpers::DoPadding(thumb->width * 3, 4);
				unsigned char* pBGR = new(std::nothrow) unsigned char[nStride * thumb->height];
				if (pBGR != NULL) {
					for (int y = 0; y < thumb->height; y++) {
						const unsigned char* pSource = thumb->data + (size_t)y * thumb->width * 3;
						unsigned char* pTarget = pBGR + (size_t)y * nStride;
						for (int x = 0; x < thumb->width; x++, pSource += 3, pTarget += 3) {
							pTarget[0] = pSource[2]; pTarget[1] = pSource[1]; pTarget[2] = pSource[0];
						}
					}
					Image = new CJPEGImage(thumb->width, thumb->height, pBGR, NULL, 3, 0, IF_CameraRAW, false, 0, 1, 0, NULL, false, NULL);
				}
			}
			RawProcessor.dcraw_clear_mem(thumb);
			return Image;
		}
		pPixelData = (unsigned char*)TurboJpeg::ReadImage(width, height, colors, eChromoSubSampling, bOutOfMemory, thumb->data, thumb->data_size);
		if (pPixelData != NULL && (colors == 3 || colors == 1))
		{
			CRawMetadata* metadata = new CRawMetadata(RawProcessor.imgdata.idata.make, RawProcessor.imgdata.idata.model, RawProcessor.imgdata.other.timestamp,
				((int)RawProcessor.imgdata.color.flash_used & 1) != 0 /* EXIF flags */, RawProcessor.imgdata.other.iso_speed, RawProcessor.imgdata.other.shutter,
				RawProcessor.imgdata.other.focal_len, RawProcessor.imgdata.other.aperture, RawProcessor.imgdata.sizes.flip, width, height,
				RawProcessor.imgdata.other.parsed_gps.latitude, RawProcessor.imgdata.other.parsed_gps.latref, RawProcessor.imgdata.other.parsed_gps.longitude,
				RawProcessor.imgdata.other.parsed_gps.longref, RawProcessor.imgdata.other.parsed_gps.altitude, RawProcessor.imgdata.other.parsed_gps.altref);
			metadata->SetLens(RawProcessor.imgdata.lens.Lens);

			Image = new CJPEGImage(width, height, pPixelData, NULL /* Helpers::FindEXIFBlock(thumb->data, thumb->data_size) */, colors,
				Helpers::CalculateJPEGFileHash(thumb->data, thumb->data_size), IF_JPEG_Embedded, false, 0, 1, 0, NULL, false, metadata);

			Image->SetJPEGComment(Helpers::GetJPEGComment(thumb->data, thumb->data_size));
			Image->SetJPEGChromoSampling(eChromoSubSampling);
		}
		RawProcessor.dcraw_clear_mem(thumb);
	}
	// RawProcessor.recycle();

	return Image;
}
