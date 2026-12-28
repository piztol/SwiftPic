#pragma once

#include <memory>
#include <string>
#include <vector>

// Platform independent model of the annotations (lines, arrows, text, mosaic, ...) placed on an image.
// All coordinates and widths are in pixels of the original (unzoomed) image, thus zooming and panning do not affect the annotations.
// This header must not depend on Windows headers - it is compiled and unit tested on other platforms too.
namespace Annotations {

	struct Point {
		double x, y;
		Point() : x(0), y(0) {}
		Point(double dX, double dY) : x(dX), y(dY) {}
	};

	// Rectangle, normalized means left <= right and top <= bottom
	struct Rect {
		double left, top, right, bottom;
		Rect() : left(0), top(0), right(0), bottom(0) {}
		Rect(double l, double t, double r, double b) : left(l), top(t), right(r), bottom(b) {}
		static Rect FromPoints(const Point& p1, const Point& p2);
		double Width() const { return right - left; }
		double Height() const { return bottom - top; }
		bool Contains(const Point& p, double dTolerance) const;
		void Inflate(double d) { left -= d; top -= d; right += d; bottom += d; }
		void Union(const Point& p);
		void Union(const Rect& r);
	};

	enum EType {
		TYPE_Pen,
		TYPE_Highlighter,
		TYPE_Line,
		TYPE_Arrow,
		TYPE_Rectangle,
		TYPE_Ellipse,
		TYPE_Text,
		TYPE_Mosaic,
		TYPE_Number // number in a filled circle
	};

	struct Annotation {
		EType type;
		std::vector<Point> points; // Pen and highlighter: all points, text: top left corner, number: center, all others: start and end point of drag operation
		unsigned int color;        // 0x00RRGGBB
		double width;              // line width, block size for mosaic, font size for text, diameter for number
		double cornerRadius;       // for rectangle only, smaller for small rectangles
		bool filled;               // for rectangle, ellipse and text (the text then has a background)
		std::wstring text;         // for text and number only
		std::wstring fontName;     // for text only
		double textWidth;          // for text only: measured size of text
		double textHeight;

		Annotation() : type(TYPE_Line), color(0xFF0000), width(1), cornerRadius(0), filled(false), textWidth(0), textHeight(0) {}

		// Gets if start and end point define the shape
		bool IsTwoPointShape() const { return type != TYPE_Pen && type != TYPE_Highlighter && type != TYPE_Text && type != TYPE_Number; }
		// Gets if the annotation is large enough to be useful. Avoids invisible annotations created by accidental clicks.
		bool IsValid(double dMinSize) const;
		// Gets the bounding rectangle of all pixels touched by this annotation
		Rect GetBounds() const;
		// Gets if the point is on the annotation, considering the tolerance
		bool HitTest(const Point& p, double dTolerance) const;
		void Move(double dX, double dY);
		// Handles are the points that can be dragged with the mouse to change the shape
		std::vector<Point> GetHandles() const;
		// Returns -1 if no handle is hit
		int HitTestHandle(const Point& p, double dTolerance) const;
		void MoveHandle(int nHandle, const Point& p, bool bConstrain);
	};

	typedef std::shared_ptr<const Annotation> AnnotationPtr;
	typedef std::vector<AnnotationPtr> AnnotationList;

	// Restricts the end point: 45 degree steps for lines and arrows, equal width and height for all other shapes
	Point ConstrainPoint(EType type, const Point& start, const Point& end);

	// Geometry of an arrow: The shaft is a line from start to shaftEnd, the head is a filled triangle
	struct ArrowGeometry {
		Point shaftEnd;
		Point head[3];
	};
	ArrowGeometry GetArrowGeometry(const Point& start, const Point& end, double dLineWidth);

	// List of annotations with undo and redo. The annotations are immutable and shared between the undo steps.
	class Model {
	public:
		Model();

		// Removes all annotations and the undo history
		void Reset();

		const AnnotationList& GetAnnotations() const { return m_current.list; }
		bool IsEmpty() const { return m_current.list.empty(); }
		int Count() const { return (int)m_current.list.size(); }

		// Below methods create one undo step each
		int Add(const Annotation& annotation); // returns index of added annotation
		void Replace(int nIndex, const Annotation& annotation, bool bSameStep = false); // bSameStep: is undone together with the last change
		void Remove(int nIndex);

		// Gets the number following the highest number used, thus undoing or deleting the last number makes it available again
		int GetNextNumber() const;

		// Gets the topmost annotation at the given point, -1 if none
		int HitTest(const Point& p, double dTolerance) const;

		// Identifies the current state, different after each change
		int GetStateId() const { return m_current.id; }

		bool CanUndo() const { return !m_undo.empty(); }
		bool CanRedo() const { return !m_redo.empty(); }
		bool Undo();
		bool Redo();

		// Tracks if there are annotations that are not saved. An empty model never has unsaved annotations.
		void SetSaved() { m_nSavedId = m_current.id; }
		bool HasUnsavedAnnotations() const { return !IsEmpty() && m_current.id != m_nSavedId; }

	private:
		struct State {
			AnnotationList list;
			int id;
		};

		State m_current;
		std::vector<State> m_undo;
		std::vector<State> m_redo;
		int m_nNextId;
		int m_nSavedId;

		void BeginChange();
	};

	// Pixelates a rectangle of a 24 bpp or 32 bpp image in place.
	// The blocks are aligned to the given origin so that the result does not depend on the visible section of the image.
	// rect: Area to pixelate in pixels, clipped to the image size. The right and bottom border are exclusive.
	void Pixelate(unsigned char* pPixels, int nWidth, int nHeight, int nStride, int nChannels,
		int nLeft, int nTop, int nRight, int nBottom, double dBlockSizeX, double dBlockSizeY, double dOriginX, double dOriginY);
}
