#pragma once

#include "AnnotationModel.h"

// Draws annotations onto the pixels of an image, using GDI+.
// The same code is used for the screen, for saving and for the clipboard, thus the result looks identical.
class CAnnotationRenderer
{
public:
	// Name of the font that is part of the program. It has no Cyrillic and no Chinese characters.
	static constexpr LPCWSTR EMBEDDED_FONT = L"Darumadrop One";

	// Describes the image to draw on.
	// Position of annotation in this image = Origin + position in original image * Scale
	struct CTarget {
		void* Pixels;	// 24 bpp or 32 bpp top-down DIB, color order BGR
		CSize Size;
		int Stride;		// must be a multiple of 4
		int Channels;	// 3 or 4
		bool HasAlpha;	// 4 channels, colors multiplied with the alpha value. Default is false.
		double OriginX, OriginY;
		double ScaleX, ScaleY;

		// Creates a target for an image in original size, padding of rows is as in any Windows DIB
		CTarget(void* pPixels, CSize size, int nChannels);
	};

	// Draws all annotations in the given order, except the one with index nIndexToSkip
	static void Render(const CTarget& target, const Annotations::AnnotationList& annotations, int nIndexToSkip = -1);

	// Draws one single annotation
	static void Render(const CTarget& target, const Annotations::Annotation& annotation);

	// Draws a selection frame around the annotation, including the handles. The handle size is in target pixels.
	static void RenderSelection(const CTarget& target, const Annotations::Annotation& annotation, int nHandleSize);

	// Draws the small round button to delete an annotation, position and radius in target pixels
	static void RenderDeleteButton(const CTarget& target, CPoint center, int nRadius, bool bHighlight);

	// Calculates the size of the text of a text annotation or of the label of a dimension arrow
	static void MeasureText(Annotations::Annotation& annotation);

	// For editing a text: gets the line before the character with the given index, in coordinates of the image
	static Annotations::Rect GetTextCaret(const Annotations::Annotation& annotation, int nIndex);

	// For editing a text: gets the index of the character that starts closest to the given point
	static int GetTextIndex(const Annotations::Annotation& annotation, const Annotations::Point& p);

	// Marks a part of a text as selected or as not yet confirmed by the input method (underlined)
	static void RenderTextRange(const CTarget& target, const Annotations::Annotation& annotation, int nStart, int nEnd, bool bUnderline);

private:
	CAnnotationRenderer();
};
