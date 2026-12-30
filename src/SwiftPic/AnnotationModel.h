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

	// Thickness of the outline around the letters, relative to the font size
	static const double TEXT_OUTLINE = 0.05;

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

	enum ELineStyle {
		LINE_Solid,
		LINE_Dashed,
		LINE_Dotted
	};

	enum EArrowKind {
		ARROW_OneHead,
		ARROW_TwoHeads,
		ARROW_Dimension // two heads between two bars, with a label
	};

	struct Annotation {
		EType type;
		std::vector<Point> points; // Freehand: all points, text: top left corner, number: center, all others: start and end point of drag operation
		unsigned int color;        // 0x00RRGGBB
		double width;              // line width, block size for mosaic, font size for text, diameter for number
		double cornerRadius;       // for rectangle only, smaller for small rectangles
		bool filled;               // for rectangle, ellipse, text (the text then has a background) and highlighter (a box instead of a freehand line)
		ELineStyle lineStyle;      // for pen, line, arrow, rectangle and ellipse
		EArrowKind arrowKind;      // for arrow only
		double labelSize;          // for arrows only: font size of the label
		std::wstring text;         // for text, number and the label of an arrow
		std::wstring fontName;     // for text and the label of an arrow
		double textWidth;          // for text and label only: measured size of text
		double textHeight;

		Annotation() : type(TYPE_Line), color(0xFF0000), width(1), cornerRadius(0), filled(false), lineStyle(LINE_Solid), arrowKind(ARROW_OneHead), labelSize(0), textWidth(0), textHeight(0) {}

		bool IsHighlighterBox() const { return type == TYPE_Highlighter && filled; }
		bool IsFreehand() const { return type == TYPE_Pen || (type == TYPE_Highlighter && !filled); }
		bool IsDimension() const { return type == TYPE_Arrow && arrowKind == ARROW_Dimension; }
		bool HasLineStyle() const { return type == TYPE_Pen || type == TYPE_Line || type == TYPE_Arrow || type == TYPE_Rectangle || type == TYPE_Ellipse; }
		double FontSize() const { return (type == TYPE_Arrow) ? labelSize : width; }
		// Gets if start and end point define the shape
		bool IsTwoPointShape() const { return !IsFreehand() && type != TYPE_Text && type != TYPE_Number; }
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
		// Gets a point at the top right of the visible part
		Point GetTopRightPoint() const;

	private:
		void Scale(int nCorner, const Point& p);
	};

	typedef std::shared_ptr<const Annotation> AnnotationPtr;
	typedef std::vector<AnnotationPtr> AnnotationList;

	// Restricts the end point: 45 degree steps for lines and arrows, equal width and height for all other shapes
	Point ConstrainPoint(EType type, const Point& start, const Point& end);

	// Outline of an arrow: The shaft has a flat start, the sides of the head are swept back. Short arrows are drawn smaller.
	std::vector<Point> GetArrowOutline(const Point& start, const Point& end, double dLineWidth);

	// Closed outline of the head only, the tip is at the given point. dUnit is the line width.
	std::vector<Point> GetArrowHead(const Point& tip, double dDirectionX, double dDirectionY, double dUnit);

	// Position of the parts of an arrow. Distances are measured along the arrow, from its start.
	struct ArrowLayout {
		double length, unit; // unit: line width, smaller for short arrows
		double directionX, directionY;
		double tipDistance; // of the tips from the end points
		bool labelInGap; // else beside the line
		double gapStart, gapEnd; // only if labelInGap
		Point labelCenter;
		double labelAngle; // in degrees, the text is never upside down

		ArrowLayout(const Annotation& annotation);
		double BarHeight() const { return 6.4 * unit; }
		Point At(const Annotation& annotation, double dAlong, double dAcross) const {
			return Point(annotation.points[0].x + dAlong * directionX - dAcross * directionY, annotation.points[0].y + dAlong * directionY + dAcross * directionX);
		}
	};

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
		void RemoveAll();

		// Gets the number following the highest number used, thus undoing or deleting the last number makes it available again
		int GetNextNumber() const;

		// Gets the topmost annotation at the given point, -1 if none
		int HitTest(const Point& p, double dTolerance, bool bSkipFreehand = false) const;

		// Identifies the current state, different after each change
		int GetStateId() const { return m_current.id; }

		bool CanUndo() const { return !m_undo.empty(); }
		bool CanRedo() const { return !m_redo.empty(); }
		bool Undo();
		bool Redo();
		// Undoes the last change without being able to redo it
		void TakeBack() { if (Undo()) m_redo.pop_back(); }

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
