#include "StdAfx.h"
#include "JPEGLosslessTransform.h"
#include "turbojpeg.h"

bool CJPEGLosslessTransform::Transform(const std::vector<unsigned char>& input, int nRotation, bool bMirror, std::vector<unsigned char>& output) {
	static const int OPERATIONS[2][4] = {
		{ TJXOP_NONE, TJXOP_ROT90, TJXOP_ROT180, TJXOP_ROT270 },
		{ TJXOP_HFLIP, TJXOP_TRANSVERSE, TJXOP_VFLIP, TJXOP_TRANSPOSE }
	};
	tjhandle hTransform = tj3Init(TJINIT_TRANSFORM);
	if (hTransform == NULL) {
		return false;
	}
	bool bSuccess = false;
	if (tj3DecompressHeader(hTransform, input.data(), input.size()) == 0) {
		tjtransform transform{ 0 };
		transform.op = OPERATIONS[bMirror ? 1 : 0][(nRotation / 90) & 3];
		transform.options = TJXOPT_PERFECT | ((tj3Get(hTransform, TJPARAM_PROGRESSIVE) == 1) ? TJXOPT_PROGRESSIVE : TJXOPT_OPTIMIZE);
		unsigned char* pOutput = NULL;
		size_t nOutputSize = 0;
		if (tj3Transform(hTransform, input.data(), input.size(), 1, &pOutput, &nOutputSize, &transform) == 0 && pOutput != NULL) {
			output.assign(pOutput, pOutput + nOutputSize);
			bSuccess = true;
		}
		tj3Free(pOutput);
	}
	tj3Destroy(hTransform);
	return bSuccess;
}
