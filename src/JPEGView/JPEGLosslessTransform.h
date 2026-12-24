#pragma once

#include <vector>

// Class that performs lossless JPEG transformations using the TJPEG library
class CJPEGLosslessTransform
{
public:
	// Mirrors (horizontally) and then rotates (clockwise, by 0, 90, 180 or 270 degrees) the image without compressing it again.
	// All meta data is kept unchanged. Returns false if this is not possible without losing pixels at the border, the size of the
	// image must be a multiple of the block size.
	static bool Transform(const std::vector<unsigned char>& input, int nRotation, bool bMirror, std::vector<unsigned char>& output);
};
