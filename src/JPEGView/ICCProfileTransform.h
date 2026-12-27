#pragma once

class ICCProfileTransform
{
public:
	enum PixelFormat {
		FORMAT_BGRA,
		FORMAT_RGBA,
		FORMAT_BGR,
		FORMAT_RGB,
		FORMAT_Lab,
		FORMAT_LabA,
		FORMAT_CMYK, // 0 is no ink, converted to BGRA, the alpha values of the output are not changed
		FORMAT_CMYK_INVERTED, // 255 is no ink as in the JPEG files of Adobe, converted to BGR
	};

	// Create a transform from given ICC Profile to standard sRGB color space.
	// Returns NULL if there is nothing to convert, for example because the profile is sRGB.
	static void* CreateTransform(
		const void* profile, // pointer to ICC profile
		unsigned int size, // size of ICC profile in bytes
		PixelFormat format // format of input pixels
	);

	// Apply color transform to image. Returns true on success, false otherwise.
	static bool DoTransform(
		void* transform, // ICCP transform
		const void* inputBuffer, // input, depending on transform pixel format
		void* outputBuffer, // BGR or BGRA output, the rows are padded to 4 bytes
		unsigned int width, // width of image in pixels
		unsigned int height, // height of image in pixels
		unsigned int stride=0 // number of bytes per row of pixels in the input, only needed if not equal to width * 4
	);

	// Free memory associated with the given transform
	static void DeleteTransform(void* transform);

	static void* CreateLabTransform(PixelFormat format);

private:
	static void* GetSRGBProfile();
};
