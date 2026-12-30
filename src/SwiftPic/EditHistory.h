#pragma once

#include "ProcessParams.h"
#include "JPEGImage.h"
#include <deque>
#include <memory>

// Undo and redo for all changes of the current image: adjustments (color, light, sharpness) and changes of the pixels.
// Annotations that are not yet drawn into the image have an own history, see AnnotationModel.h
class CEditHistory
{
public:
	// Settings of the panel to adjust the image
	struct Adjustments {
		CImageProcessingParams params;
		bool bAutoContrast;
		bool bLDC;

		Adjustments(const CImageProcessingParams& p, bool bAutoContrastOn, bool bLDCOn) : params(p), bAutoContrast(bAutoContrastOn), bLDC(bLDCOn) {}
		bool IsEqual(const Adjustments& other) const;
	};

	// Everything outside of the image that is restored
	struct State {
		Adjustments adjustments;
		int nRotation;
		int nUserRotation;
	};

	CEditHistory();

	// Forgets everything, call for each new image. The image can be NULL.
	void Reset(CJPEGImage* pImage, const State& state);

	// Creates a step if the adjustments have been changed since the last call. Returns if there was a change.
	bool CommitAdjustments(const State& state);

	// Rotates by 90 or 270 degrees or mirrors the image. These steps can be reversed without storing the pixels.
	bool Rotate(int nRotation, const State& stateAfter);
	bool Mirror(bool bHorizontally);

	// Must enclose all other changes of the pixels
	void BeginPixelEdit();
	void EndPixelEdit(bool bSuccess);

	bool CanUndo() const { return !m_undo.empty(); }
	bool CanRedo() const { return !m_redo.empty(); }

	// The changes of the adjustments must have been committed. The state is changed to the state to use.
	bool Undo(State& state) { return Step(m_undo, m_redo, true, state); }
	bool Redo(State& state) { return Step(m_redo, m_undo, false, state); }

private:
	enum EKind { Kind_Adjust, Kind_Rotate, Kind_MirrorH, Kind_MirrorV, Kind_Pixels };

	// Contains what is on the other side of the step, this is swapped with the current image
	struct Entry {
		EKind eKind;
		int nRotation;
		State state;
		std::unique_ptr<CJPEGImage::CEditState> pImageState;
	};
	typedef std::deque<Entry> EntryList;

	CJPEGImage* m_pImage;
	State m_state;
	EntryList m_undo;
	EntryList m_redo;
	std::unique_ptr<CJPEGImage::CEditState> m_pBefore; // during a change of the pixels

	void Push(EKind eKind, int nRotation, std::unique_ptr<CJPEGImage::CEditState> pImageState);
	bool Step(EntryList& from, EntryList& to, bool bUndo, State& state);
	void LimitMemory();
};
