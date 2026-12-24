#pragma once

#include "JPEGImage.h"

// Windows icons (.ico). A file contains the same icon in several sizes, the largest one is shown.
class IcoReader
{
public:
	// Returns the largest image in the file, NULL if the file cannot be read
	static CJPEGImage* ReadImage(LPCTSTR strFileName, bool& bOutOfMemory);
};
