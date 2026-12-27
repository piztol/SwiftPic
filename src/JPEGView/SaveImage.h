#pragma once

#include "ProcessParams.h"
#include "AnnotationModel.h"

class CJPEGImage;

// Class that enables to save a processed image to a one of the supported file formats
class CSaveImage
{
public:
	// Save processed image to file. Returns if saving was successful or not.
	// The file format is derived from the file ending of the specified file name.
	// If bFullSize is true, the image in its original size is processed and saved.
	// If bFullSize is false, the image section as shown in the window is saved.
	// Processing parameters and flags are ignored when bFullSize is false, the image is not reprocessed in this case.
	// If annotations are given, they are drawn onto the saved image (only supported when bFullSize is true). pImage is not changed.
	// sRotatedSourceFile: File from which the image was read if the image has been rotated or mirrored since then, else NULL. If there are
	// no other changes, a JPEG is not compressed again.
	// nQuality: Quality for JPEG and WebP, zero for the default quality. With another quality a JPEG is always compressed again.
	// eFormat: File format, IF_Unknown to derive it from the file ending. Used to keep the format of a file having a wrong ending.
	static bool SaveImage(LPCTSTR sFileName, CJPEGImage * pImage, const CImageProcessingParams& procParams,
		EProcessingFlags eFlags, bool bFullSize, bool bUseLosslessWEBP,
		const Annotations::AnnotationList* pAnnotations = NULL, LPCTSTR sRotatedSourceFile = NULL, int nQuality = 0,
		EImageFormat eFormat = IF_Unknown);

	// Returns if a rotated or mirrored JPEG with these parameters can probably be saved without compressing it again
	static bool CanSaveLossless(CJPEGImage* pImage, const CImageProcessingParams& procParams, EProcessingFlags eFlags, const Annotations::AnnotationList* pAnnotations);

	// Returns if transparent images stay transparent when saved in this format, else the background gets white
	static bool SupportsAlpha(EImageFormat eFormat);

	// bHasAlpha: 32 bpp DIB with alpha channel, else 24 bpp.
	// Compresses a DIB in memory and returns the size in bytes, zero in case of an error. Can be called by any thread.
	static __int64 GetCompressedSize(EImageFormat eFormat, void* pDIB, int nWidth, int nHeight, bool bHasAlpha, int nQuality, bool bUseLosslessWEBP);

private:
	CSaveImage(void);
};
