#include "StdAfx.h"
#include "EditHistory.h"

// For the stored pixels. The last step can always be reverted.
static const size_t MAX_MEMORY = (sizeof(void*) == 8) ? (size_t)1024 * 1024 * 1024 : (size_t)256 * 1024 * 1024;
static const size_t MAX_STEPS = 200;

bool CEditHistory::Adjustments::IsEqual(const Adjustments& other) const {
	const CImageProcessingParams& a = params;
	const CImageProcessingParams& b = other.params;
	const double values[][2] = { { a.Contrast, b.Contrast }, { a.Gamma, b.Gamma }, { a.Saturation, b.Saturation }, { a.Sharpen, b.Sharpen },
		{ a.ColorCorrectionFactor, b.ColorCorrectionFactor }, { a.ContrastCorrectionFactor, b.ContrastCorrectionFactor },
		{ a.LightenShadows, b.LightenShadows }, { a.DarkenHighlights, b.DarkenHighlights },
		{ a.UnsharpAmount, b.UnsharpAmount },
		{ a.CyanRed, b.CyanRed }, { a.MagentaGreen, b.MagentaGreen }, { a.YellowBlue, b.YellowBlue } };
	for (const auto& value : values) {
		if (fabs(value[0] - value[1]) > 1e-6) {
			return false;
		}
	}
	return bAutoContrast == other.bAutoContrast && bLDC == other.bLDC;
}

CEditHistory::CEditHistory() : m_state{ Adjustments(CImageProcessingParams(), false, false), 0, 0 } {
	m_pImage = NULL;
}

void CEditHistory::Reset(CJPEGImage* pImage, const State& state) {
	m_pImage = pImage;
	m_state = state;
	m_undo.clear();
	m_redo.clear();
	m_pBefore.reset();
}

bool CEditHistory::CommitAdjustments(const State& state) {
	if (m_pImage == NULL || state.adjustments.IsEqual(m_state.adjustments)) {
		return false;
	}
	Push(Kind_Adjust, 0, NULL);
	m_state.adjustments = state.adjustments;
	return true;
}

bool CEditHistory::Rotate(int nRotation, const State& stateAfter) {
	std::unique_ptr<CJPEGImage::CEditState> pBefore = m_pImage->CreateEditState(false);
	if (!m_pImage->Rotate(nRotation)) {
		return false;
	}
	Push(Kind_Rotate, nRotation, std::move(pBefore));
	m_state = stateAfter;
	return true;
}

bool CEditHistory::Mirror(bool bHorizontally) {
	std::unique_ptr<CJPEGImage::CEditState> pBefore = m_pImage->CreateEditState(false);
	if (!m_pImage->Mirror(bHorizontally)) {
		return false;
	}
	Push(bHorizontally ? Kind_MirrorH : Kind_MirrorV, 0, std::move(pBefore));
	return true;
}

void CEditHistory::BeginPixelEdit() {
	m_pBefore = m_pImage->CreateEditState(true);
}

void CEditHistory::EndPixelEdit(bool bSuccess) {
	if (m_pBefore == NULL) {
		// not enough memory to store the old pixels, older steps do not fit to the new pixels
		m_undo.clear();
		m_redo.clear();
	} else if (bSuccess && !m_pImage->IsEditState(*m_pBefore)) {
		Push(Kind_Pixels, 0, std::move(m_pBefore));
	} else if (!bSuccess) {
		m_pImage->SwapEditState(*m_pBefore); // may have been changed partially
	}
	m_pBefore.reset();
}

void CEditHistory::Push(EKind eKind, int nRotation, std::unique_ptr<CJPEGImage::CEditState> pImageState) {
	m_redo.clear();
	m_undo.push_back(Entry{ eKind, nRotation, m_state, std::move(pImageState) });
	LimitMemory();
}

void CEditHistory::LimitMemory() {
	size_t nTotal = 0;
	size_t nKeep = 0;
	for (auto iter = m_undo.rbegin(); iter != m_undo.rend(); ++iter) {
		nTotal += (iter->pImageState == NULL) ? 0 : iter->pImageState->MemorySize();
		if (nKeep > 0 && (nTotal > MAX_MEMORY || nKeep >= MAX_STEPS)) {
			break;
		}
		nKeep++;
	}
	while (m_undo.size() > nKeep) {
		m_undo.pop_front();
	}
}

bool CEditHistory::Step(EntryList& from, EntryList& to, bool bUndo, State& state) {
	if (m_pImage == NULL || from.empty()) {
		return false;
	}
	Entry entry = std::move(from.back());
	from.pop_back();
	bool bOk = true;
	if (entry.eKind == Kind_Pixels) {
		m_pImage->SwapEditState(*entry.pImageState);
	} else if (entry.eKind != Kind_Adjust) {
		std::unique_ptr<CJPEGImage::CEditState> pCurrent = m_pImage->CreateEditState(false);
		bOk = (entry.eKind == Kind_Rotate) ? m_pImage->Rotate(bUndo ? 360 - entry.nRotation : entry.nRotation) :
			m_pImage->Mirror(entry.eKind == Kind_MirrorH);
		if (bOk) {
			m_pImage->SwapEditState(*entry.pImageState);
			entry.pImageState = std::move(pCurrent);
		}
	}
	if (!bOk) {
		from.push_back(std::move(entry)); // not enough memory, nothing has been changed
		return false;
	}
	std::swap(m_state, entry.state);
	state = m_state;
	to.push_back(std::move(entry));
	return true;
}
