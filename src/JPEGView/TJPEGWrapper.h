
#pragma once

enum TJSAMP;

class TurboJpeg
{
public:
	// Returns data in the form BGRBGR**********BGR000 where the zeros are padding to 4 byte boundary
	static void * ReadImage(int &width,   // width of the image loaded.
						 int &height,  // height of the image loaded.
						 int &bpp,     // BYTES (not bits) PER PIXEL.
						 TJSAMP &chromoSubsampling, // chromo subsampling of image
						 bool &outOfMemory, // set to true when no memory to read image
						 const void *buffer, // memory address containing jpeg compressed data.
						 int sizebytes); // size of jpeg compressed data.

	// Reads a JPEG with more than MAX_IMAGE_PIXELS at a reduced size, 3 channels. NULL if the image is not too large or cannot be reduced while reading.
	static void * ReadTooLargeImage(int &width, int &height, int &fullWidth, int &fullHeight, const void *buffer, int sizebytes);

	// Reads the image with reduced size, which is much faster. The size is a fraction of the size of the image but at least
	// the size at which the image, rotated or not, fits into the given minimal size. Returns NULL if this is not faster or not possible.
	static void * ReadReducedImage(int &width, int &height, // size of the returned image, 3 channels
						 int &fullWidth, int &fullHeight, // size of the image in the file
						 int minWidth, int minHeight, const void *buffer, int sizebytes);

	// Compress image data into JPEG stream, returns compressed data.
	// The returned buffer must be freed with Free()!
	static void * Compress(const void *buffer, // address of image in memory, format must be 3 bytes per pixel BRGBGR with padding to 4 byte boundary
						 int width, // width of image in pixels
						 int height, // height of image in pixels.
						 int &len, // returns length of compressed data
						 bool &outOfMemory, // returns if out of memory
						 int quality=75); // image quality as a percentage

	// Free buffer allocated by Compress
	static void Free(void* buffer);
};
