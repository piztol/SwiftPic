#include "StdAfx.h"
#include "UITheme.h"
#include "HelpersGUI.h"
#include "SettingsProvider.h"
#include <math.h>
#include <uxtheme.h>
#include <vector>

namespace {

	// A quiet gray-green. The canvas around the image is dark and neutral, it must not influence how the colors of the image look.
	const UITheme::Palette LIGHT = {
		RGB(0xfa, 0xfb, 0xfa), RGB(0xda, 0xde, 0xdc), RGB(0xc9, 0xcf, 0xcc), RGB(0xff, 0xff, 0xff), RGB(0xee, 0xf1, 0xef),
		RGB(0xdf, 0xe4, 0xe2), RGB(0xe3, 0xe8, 0xe6), RGB(0xc9, 0xcf, 0xcc), RGB(0x26, 0x30, 0x2e), RGB(0x6b, 0x77, 0x73),
		RGB(0xae, 0xb6, 0xb3), RGB(0x1b, 0x25, 0x23), RGB(0x2f, 0x45, 0x42), RGB(0xfa, 0xfb, 0xfa)
	};

	const UITheme::Palette DARK = {
		RGB(0x26, 0x2b, 0x29), RGB(0x3a, 0x42, 0x3f), RGB(0x52, 0x5c, 0x58), RGB(0x30, 0x37, 0x35), RGB(0x35, 0x3c, 0x3a),
		RGB(0x1f, 0x24, 0x22), RGB(0x41, 0x4b, 0x47), RGB(0x56, 0x61, 0x5c), RGB(0xe9, 0xed, 0xeb), RGB(0xa6, 0xb0, 0xab),
		RGB(0x67, 0x70, 0x6c), RGB(0xff, 0xff, 0xff), RGB(0xcf, 0xe0, 0xd8), RGB(0x1f, 0x2a, 0x27)
	};

	// Icons on a 24 x 24 grid in the syntax of SVG paths, drawn as thin lines with round ends. All icons are original work for this project.
	// No two commands with a different meaning share an icon.
	const char* const ICONS[UITheme::Icon_Count] = {
		"",
		"M18 5.5L11.5 12l6.5 6.5M6.5 5.5v13", // First
		"M14.5 5.5L8 12l6.5 6.5", // Previous
		"M9.5 5.5L16 12l-6.5 6.5", // Next
		"M6 5.5l6.5 6.5L6 18.5M17.5 5.5v13", // Last
		"M10.5 16.5a6 6 0 1 0 0-12 6 6 0 0 0 0 12zM15 15l5 5M8 10.5h5", // ZoomOut
		"M10.5 16.5a6 6 0 1 0 0-12 6 6 0 0 0 0 12zM15 15l5 5M10.5 8v5M8 10.5h5", // ZoomIn
		"M10.5 16.5a6 6 0 1 0 0-12 6 6 0 0 0 0 12zM15 15l5 5M10.5 8v5M8 10.5h5", // ZoomMode
		"M4 9V6a2 2 0 0 1 2-2h3M15 4h3a2 2 0 0 1 2 2v3M20 15v3a2 2 0 0 1-2 2h-3M9 20H6a2 2 0 0 1-2-2v-3M8.5 9.5h7v5h-7z", // Fit
		"M5 9l2.5-2v10M15.5 9L18 7v10M11.8 10v0.01M11.8 14.5v0.01", // ActualSize
		"M20 12a8 8 0 1 1-2.34-5.66L20 8.5M20 4v4.5h-4.5", // RotateCW
		"M4 12a8 8 0 1 0 2.34-5.66L4 8.5M4 4v4.5h4.5", // RotateCCW
		"M8 5.5h8L20.5 18.5h-17zM12 5.5v13", // Perspective
		"M4 8h8M17 8h3M4 16h3M12 16h8M14.5 10.5a2.5 2.5 0 1 0 0-5 2.5 2.5 0 0 0 0 5zM9.5 18.5a2.5 2.5 0 1 0 0-5 2.5 2.5 0 0 0 0 5z", // Adjust
		"M7 3v12a2 2 0 0 0 2 2h12M3 7h12a2 2 0 0 1 2 2v12", // Crop
		"M6.5 3.5H17.5a3 3 0 0 1 3 3V17.5a3 3 0 0 1-3 3H6.5a3 3 0 0 1-3-3V6.5a3 3 0 0 1 3-3zM8 16l8-8M10.5 8H16v5.5", // Annotate
		"M3 18.5l6-9 4 6 2.5-3.5 5.5 6.5zM16.5 8.3a1.8 1.8 0 1 0 0-3.6 1.8 1.8 0 0 0 0 3.6z", // Landscape
		"M12 20.5a8.5 8.5 0 1 0 0-17 8.5 8.5 0 0 0 0 17zM12 11v5.2M12 7.8v0.01", // Info
		"M4.5 7h15M9.5 7V4.5h5V7M6.5 7l0.8 11a2 2 0 0 0 2 2h5.4a2 2 0 0 0 2-2l0.8-11M10.2 11v5M13.8 11v5", // Delete
		"M14.5 4H20v5.5M20 4l-6 6M9.5 20H4v-5.5M4 20l6-6", // FullScreen
		"M14 4.5V10h5.5M14 10l6-6M10 19.5V14H4.5M10 14l-6 6", // ExitFullScreen
		"M5 12v0.01M12 12v0.01M19 12v0.01", // More
		"M6.5 6.5l11 11M17.5 6.5l-11 11", // Close
		"M5.5 8H14.5a1.5 1.5 0 0 1 1.5 1.5V18.5a1.5 1.5 0 0 1-1.5 1.5H5.5a1.5 1.5 0 0 1-1.5-1.5V9.5a1.5 1.5 0 0 1 1.5-1.5zM8 8V5.5A1.5 1.5 0 0 1 9.5 4h9A1.5 1.5 0 0 1 20 5.5v9a1.5 1.5 0 0 1-1.5 1.5H16", // Restore
		"M5.5 17h13", // Minimize
		"M6 4l13 7.2-5.8 1.600-2.7 5.7z", // Select
		"M5 19L19 5", // Line
		"M4.5 19.5L14 10M19.500 4.500L7.5 8.800L14 10L15.200 16.500z", // Arrow
		"M5.5 5.5H18.5a2 2 0 0 1 2 2V16.5a2 2 0 0 1-2 2H5.5a2 2 0 0 1-2-2V7.5a2 2 0 0 1 2-2z", // Rectangle
		"M12 20a8 8 0 1 0 0-16 8 8 0 0 0 0 16z", // Ellipse
		"M3 15c2-6 6-9 7.5-7.5c1.7 1.7-3.5 8-1 9c2.6 1 4.5-6.5 6.5-5.8c1.8 0.6-1 4.8 0.8 5.3c1.4 0.4 2.7-0.6 4.2-2", // Pen
		"M15.5 3l5.5 5.5-7.5 7.5-5.5-5.5zM8 10.5l-3.5 7h5.5l3.5-1.5M4 21h16", // Highlighter
		"M5.5 8V5.5h13V8M12 5.5v13M9.5 18.5h5", // Text
		"M5 4H9.5a1 1 0 0 1 1 1V9.5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1zM14.5 4H19a1 1 0 0 1 1 1V9.5a1 1 0 0 1-1 1H14.5a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1zM5 13.5H9.5a1 1 0 0 1 1 1V19a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V14.5a1 1 0 0 1 1-1zM14.5 13.5H19a1 1 0 0 1 1 1V19a1 1 0 0 1-1 1H14.5a1 1 0 0 1-1-1V14.5a1 1 0 0 1 1-1z", // Mosaic
		"M8.5 4.5L4.5 8.5l4 4M4.5 8.5H14a5.5 5.5 0 0 1 0 11h-4", // Undo
		"M15.5 4.5l4 4-4 4M19.5 8.5H10a5.5 5.5 0 0 0 0 11h4", // Redo
		"M6 4H18a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM4 9h16", // Dock
		"M6 4H18a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM4 9.3h16M4 14.7h16M9.3 4v16M14.7 4v16", // Grid
		"M7 3v12a2 2 0 0 0 2 2h12M3 7h12a2 2 0 0 1 2 2v12M10.5 13.5l3-3", // AutoCrop
		"M6 6H18a2 2 0 0 1 2 2V16a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2zM8 14v-4M16 10v4M12 10.5v0.01M12 13.5v0.01", // KeepAspect
		"M3 12h18M7 8v8M17 8v8M12 5v3M12 16v3", // Horizon
		"M7 10l5 5 5-5", // ChevronDown
		"M7 14l5-5 5 5", // ChevronUp
		"M5.5 12.5l4.5 4.5 8.5-9.5", // Check
		"M4 20h16M7 16.5v-3M10.3 16.5V8M13.7 16.5V5M17 16.5v-6", // Histogram
		"M12 3.2l7.6 4.4v8.8L12 20.8l-7.6-4.4V7.6zM12 15a3 3 0 1 0 0-6 3 3 0 0 0 0 6z", // Settings
		"M3 12c2.2-4 5.2-6 9-6c3.8 0 6.8 2 9 6c-2.2 4-5.2 6-9 6c-3.8 0-6.8-2-9-6zM12 14.8a2.8 2.8 0 1 0 0-5.6 2.8 2.8 0 0 0 0 5.6z", // Eye
		"M12 3.5H12a5 5 0 0 1 5 5V15.5a5 5 0 0 1-5 5H12a5 5 0 0 1-5-5V8.5a5 5 0 0 1 5-5zM12 7.5v3", // Mouse
		"M6 4h9.5L20 8.5V18a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM8 4v4.5h6V4M8 20v-6h8v6", // Save
		"M12 20.5a8.5 8.5 0 1 0 0-17 8.5 8.5 0 0 0 0 17zM9.5 9.8a2.5 2.5 0 1 1 3.700 2.200c-0.8 0.5-1.200 0.9-1.200 1.800M12 16.5v0.01", // Help
		"M11 5H6.5a2 2 0 0 0-2 2v10.5a2 2 0 0 0 2 2H17a2 2 0 0 0 2-2V13M14.5 4H20v5.5M20 4l-8.5 8.5", // OpenExternal
		"M6 5H18a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2zM7.5 9.5L10 12l-2.5 2.5M12.5 15h4", // Commands
		"M19 12H8M12.5 7.5L8 12l4.5 4.5M5 5.5v13", // Reset
		"M19.5 12h-15M10.5 6l-6 6 6 6", // Back
		"M12 3.5v17M8.5 7.5l-5 9h5zM15.5 7.5l5 9h-5z", // MirrorH
		"M3.5 12h17M7.5 8.5l9-5v5zM7.5 15.5l9 5v-5z", // MirrorV
		"M5.5 11.5H11a1.5 1.5 0 0 1 1.5 1.5V18.5a1.5 1.5 0 0 1-1.5 1.5H5.5a1.5 1.5 0 0 1-1.5-1.5V13a1.5 1.5 0 0 1 1.5-1.5zM4 8V6a2 2 0 0 1 2-2h12a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2h-2", // Resize
		"M10 8H18a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H10a2 2 0 0 1-2-2V10a2 2 0 0 1 2-2zM16 8V6a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v8a2 2 0 0 0 2 2h2", // Copy
		"M9 5H7a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V7a2 2 0 0 0-2-2h-2M9 3h6v4H9zM9 12h6M9 16h4", // Paste
		"M3.5 17V7a2 2 0 0 1 2-2H9l2.5 2.5h7a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2h-13a2 2 0 0 1-2-2z", // Folder
		"M7.5 9V4h9v5M7.5 17H6a2 2 0 0 1-2-2v-4a2 2 0 0 1 2-2h12a2 2 0 0 1 2 2v4a2 2 0 0 1-2 2h-1.5M7.5 14h9v6h-9z", // Print
		"M8 5l11 7-11 7z", // Play
		"M8 6.5H16a1.5 1.5 0 0 1 1.5 1.5V16a1.5 1.5 0 0 1-1.5 1.5H8a1.5 1.5 0 0 1-1.5-1.5V8a1.5 1.5 0 0 1 1.5-1.5z", // Stop
		"M8.5 6v12M15.5 6v12", // Pause
		"M7 5v14M3.5 15.5L7 19l3.5-3.5M14 6.5h6.5M14 12h4.5M14 17.5h2.5", // Sort
		"M5.5 5H18.5a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H5.5a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2zM3.5 16l4.5-4.5 4 4 3-3 5.5 5M15.5 10.2a1.2 1.2 0 1 0 0-2.4 1.2 1.2 0 0 0 0 2.4z", // Image
		"M19.7 10a8 8 0 0 0-14.2-2.6L4 9.5M4 5v4.5h4.5M4.3 14a8 8 0 0 0 14.2 2.6L20 14.5M20 19v-4.5h-4.5", // Reload
		"M8.5 7.5H5.5a2 2 0 0 0-2 2v5a2 2 0 0 0 2 2h3M15.5 7.5h3a2 2 0 0 1 2 2v5a2 2 0 0 1-2 2h-3M12 6.5v11M9.5 4.5a2.5 2 0 0 1 2.5 2a2.5 2 0 0 1 2.5-2M9.5 19.5a2.5 2 0 0 0 2.5-2a2.5 2 0 0 0 2.5 2", // Rename
		"M6 5.5H18a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V7.5a2 2 0 0 1 2-2zM4 10h16M8.5 3.5v4M15.5 3.5v4", // Calendar
		"M4 9.5a2 2 0 0 1 2-2h2l1.5-2.5h5L16 7.5h2a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2zM12 16.2a3.2 3.2 0 1 0 0-6.4 3.2 3.2 0 0 0 0 6.4z", // Camera
		"M12 20.5c-4.2-4.2-6.3-7.6-6.3-10.2a6.3 6.3 0 0 1 12.6 0c0 2.6-2.1 6-6.3 10.2zM12 12.4a2.2 2.2 0 1 0 0-4.4 2.2 2.2 0 0 0 0 4.4z", // Place
		"M5 4.5h3.500v4H5zM5 10h3.500v4H5zM5 15.500h3.500v4H5zM12 4.500H18a2 2 0 0 1 2 2V17.500a2 2 0 0 1-2 2H12z", // Thumbnails
		"M12 20a8 8 0 1 0 0-16 8 8 0 0 0 0 16zM10 9.800L12.300 8.300V15.700", // Number
		"M6.5 12h11", // Minus
		"M6.5 12h11M12 6.5v11", // Plus
	};

	bool s_bInitialized = false;
	bool s_bDark = false;
	bool s_bHighContrast = false;
	UITheme::Palette s_palette = LIGHT;

	struct PointD {
		double x, y;
	};
	// Curves are converted to lines, each figure is a sequence of points connected with lines
	typedef std::vector<PointD> Figure;
	typedef std::vector<Figure> Path;

	double Clamp01(double dValue) {
		return max(0.0, min(1.0, dValue));
	}

	// Bitmap with transparency for drawing shapes with smooth edges. The coverage of the pixels is calculated here and not by GDI+.
	// This gives the same result for all sizes and is fast enough for small shapes.
	class CAlphaBitmap {
	public:
		CAlphaBitmap(int nWidth, int nHeight) : m_nWidth(nWidth), m_nHeight(nHeight), m_pPixels(NULL) {
			BITMAPINFO bmInfo{ 0 };
			bmInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmInfo.bmiHeader.biWidth = nWidth;
			bmInfo.bmiHeader.biHeight = -nHeight;
			bmInfo.bmiHeader.biPlanes = 1;
			bmInfo.bmiHeader.biBitCount = 32;
			bmInfo.bmiHeader.biCompression = BI_RGB;
			void* pBits = NULL;
			m_hBitmap = ::CreateDIBSection(NULL, &bmInfo, DIB_RGB_COLORS, &pBits, NULL, 0);
			if (m_hBitmap != NULL) {
				m_pPixels = (BYTE*)pBits;
				memset(m_pPixels, 0, 4 * (size_t)nWidth * nHeight);
			}
		}

		~CAlphaBitmap() {
			if (m_hBitmap != NULL) ::DeleteObject(m_hBitmap);
		}

		bool IsValid() const { return m_pPixels != NULL; }

		// Draws a pixel over the existing pixel, dAlpha is in [0, 1]
		void Blend(int x, int y, COLORREF color, double dAlpha) {
			if (dAlpha <= 0) return;
			BYTE* pPixel = m_pPixels + 4 * ((size_t)y * m_nWidth + x);
			const BYTE source[4] = { GetBValue(color), GetGValue(color), GetRValue(color), 255 };
			for (int i = 0; i < 4; i++) {
				pPixel[i] = (BYTE)(source[i] * dAlpha + pPixel[i] * (1 - dAlpha) + 0.5); // premultiplied alpha
			}
		}

		void Draw(HDC hDC, int nX, int nY) {
			HDC hMemDC = ::CreateCompatibleDC(hDC);
			if (hMemDC == NULL) return;
			HGDIOBJ hOldBitmap = ::SelectObject(hMemDC, m_hBitmap);
			BLENDFUNCTION blendFunction = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
			::GdiFlush();
			::AlphaBlend(hDC, nX, nY, m_nWidth, m_nHeight, hMemDC, 0, 0, m_nWidth, m_nHeight, blendFunction);
			::SelectObject(hMemDC, hOldBitmap);
			::DeleteDC(hMemDC);
		}

	private:
		int m_nWidth, m_nHeight;
		HBITMAP m_hBitmap;
		BYTE* m_pPixels;

		CAlphaBitmap(const CAlphaBitmap&) = delete;
		CAlphaBitmap& operator=(const CAlphaBitmap&) = delete;
	};

	double DistanceToLine(const PointD& p, const PointD& a, const PointD& b) {
		double dx = b.x - a.x, dy = b.y - a.y;
		double dLengthSquare = dx * dx + dy * dy;
		double t = (dLengthSquare < 1e-12) ? 0 : Clamp01(((p.x - a.x) * dx + (p.y - a.y) * dy) / dLengthSquare);
		double ex = p.x - a.x - t * dx, ey = p.y - a.y - t * dy;
		return sqrt(ex * ex + ey * ey);
	}

	double DistanceToPath(const PointD& p, const Path& path) {
		double dDistance = 1e9;
		for (const Figure& figure : path) {
			for (size_t i = 0; i < figure.size(); i++) {
				dDistance = min(dDistance, DistanceToLine(p, figure[(i == 0) ? 0 : i - 1], figure[i]));
			}
		}
		return dDistance;
	}

	bool IsInsidePath(const PointD& p, const Path& path) {
		bool bInside = false;
		for (const Figure& figure : path) {
			for (size_t i = 0, j = figure.size() - 1; i < figure.size(); j = i++) {
				const PointD& a = figure[i];
				const PointD& b = figure[j];
				if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) bInside = !bInside;
			}
		}
		return bInside;
	}

	// Part of the pixel at (x, y) covered by the rounded rectangle [0, dWidth] x [0, dHeight], inset by dInset on all sides
	double RoundRectCoverage(int x, int y, double dWidth, double dHeight, double dRadius, double dInset) {
		double dHalfWidth = dWidth / 2 - dInset, dHalfHeight = dHeight / 2 - dInset;
		if (dHalfWidth <= 0 || dHalfHeight <= 0) return 0;
		dRadius = max(0.0, min(dRadius - dInset, min(dHalfWidth, dHalfHeight)));
		double qx = fabs(x + 0.5 - dWidth / 2) - dHalfWidth + dRadius;
		double qy = fabs(y + 0.5 - dHeight / 2) - dHalfHeight + dRadius;
		double dOutside = sqrt(max(qx, 0.0) * max(qx, 0.0) + max(qy, 0.0) * max(qy, 0.0));
		double dDistance = dOutside + min(max(qx, qy), 0.0) - dRadius;
		return Clamp01(0.5 - dDistance);
	}

	// Minimal parser for SVG path data, supports the commands used by the icons above: M L H V C S A Z in absolute and relative form.
	class CPathParser {
	public:
		CPathParser(const char* sPath, Path& path) : m_p(sPath), m_path(path) {}

		void Parse() {
			char command = 0;
			for (;;) {
				SkipSeparators();
				if (*m_p == 0) return;
				if ((*m_p >= 'a' && *m_p <= 'z') || (*m_p >= 'A' && *m_p <= 'Z')) {
					command = *m_p++;
				} else if (command == 0 || command == 'z' || command == 'Z') {
					return; // not a valid path
				}
				Execute(command);
				// further coordinates after a move command are lines
				if (command == 'm') command = 'l';
				if (command == 'M') command = 'L';
			}
		}

	private:
		const char* m_p;
		Path& m_path;
		double m_x = 0, m_y = 0;           // current point
		double m_startX = 0, m_startY = 0; // start of the current figure
		double m_controlX = 0, m_controlY = 0; // last control point of a curve

		void SkipSeparators() {
			while (*m_p == ' ' || *m_p == ',') m_p++;
		}

		double Number() {
			SkipSeparators();
			double dSign = 1;
			if (*m_p == '-') { dSign = -1; m_p++; }
			double dValue = 0;
			while (*m_p >= '0' && *m_p <= '9') dValue = dValue * 10 + (*m_p++ - '0');
			if (*m_p == '.') {
				m_p++;
				double dFactor = 0.1;
				while (*m_p >= '0' && *m_p <= '9') { dValue += dFactor * (*m_p++ - '0'); dFactor *= 0.1; }
			}
			return dSign * dValue;
		}

		void AddPoint(double x, double y) {
			if (m_path.empty()) m_path.push_back(Figure());
			PointD point = { x, y };
			m_path.back().push_back(point);
		}

		void LineTo(double x, double y) {
			AddPoint(x, y);
			m_x = m_controlX = x;
			m_y = m_controlY = y;
		}

		void CurveTo(double x1, double y1, double x2, double y2, double x, double y) {
			const int STEPS = 10;
			for (int i = 1; i <= STEPS; i++) {
				double t = (double)i / STEPS, u = 1 - t;
				double b0 = u * u * u, b1 = 3 * u * u * t, b2 = 3 * u * t * t, b3 = t * t * t;
				AddPoint(b0 * m_x + b1 * x1 + b2 * x2 + b3 * x, b0 * m_y + b1 * y1 + b2 * y2 + b3 * y);
			}
			m_controlX = x2;
			m_controlY = y2;
			m_x = x;
			m_y = y;
		}

		// Only circular arcs without rotation are used by the icons
		void ArcTo(double dRadius, bool bLarge, bool bSweep, double x, double y) {
			double dx = (m_x - x) / 2, dy = (m_y - y) / 2;
			double dHalfChord = sqrt(dx * dx + dy * dy);
			if (dHalfChord < 1e-6) return;
			dRadius = max(dRadius, dHalfChord);
			double dDistance = sqrt(max(0.0, dRadius * dRadius - dHalfChord * dHalfChord)) / dHalfChord;
			if (bLarge == bSweep) dDistance = -dDistance;
			double centerX = (m_x + x) / 2 + dDistance * dy;
			double centerY = (m_y + y) / 2 - dDistance * dx;
			const double PI = 3.14159265358979;
			double dStart = atan2(m_y - centerY, m_x - centerX);
			double dSweep = atan2(y - centerY, x - centerX) - dStart;
			if (bSweep && dSweep < 0) dSweep += 2 * PI;
			if (!bSweep && dSweep > 0) dSweep -= 2 * PI;
			int nSteps = max(2, (int)(fabs(dSweep) / (PI / 16) + 1));
			for (int i = 1; i <= nSteps; i++) {
				double dAngle = dStart + dSweep * i / nSteps;
				AddPoint(centerX + dRadius * cos(dAngle), centerY + dRadius * sin(dAngle));
			}
			m_x = m_controlX = x;
			m_y = m_controlY = y;
		}

		void Execute(char command) {
			bool bRelative = command >= 'a';
			double dBaseX = bRelative ? m_x : 0, dBaseY = bRelative ? m_y : 0;
			switch (command) {
			case 'm': case 'M':
				m_path.push_back(Figure());
				m_x = m_startX = m_controlX = dBaseX + Number();
				m_y = m_startY = m_controlY = dBaseY + Number();
				AddPoint(m_x, m_y);
				break;
			case 'l': case 'L': {
				double x = dBaseX + Number(), y = dBaseY + Number();
				LineTo(x, y);
				break;
			}
			case 'h': case 'H':
				LineTo(dBaseX + Number(), m_y);
				break;
			case 'v': case 'V':
				LineTo(m_x, dBaseY + Number());
				break;
			case 'c': case 'C': {
				double x1 = dBaseX + Number(), y1 = dBaseY + Number();
				double x2 = dBaseX + Number(), y2 = dBaseY + Number();
				double x = dBaseX + Number(), y = dBaseY + Number();
				CurveTo(x1, y1, x2, y2, x, y);
				break;
			}
			case 's': case 'S': {
				double x1 = 2 * m_x - m_controlX, y1 = 2 * m_y - m_controlY;
				double x2 = dBaseX + Number(), y2 = dBaseY + Number();
				double x = dBaseX + Number(), y = dBaseY + Number();
				CurveTo(x1, y1, x2, y2, x, y);
				break;
			}
			case 'a': case 'A': {
				double dRadius = Number();
				Number(); // same radius for both axes
				Number(); // no rotation
				bool bLarge = Number() != 0;
				bool bSweep = Number() != 0;
				double x = dBaseX + Number(), y = dBaseY + Number();
				ArcTo(dRadius, bLarge, bSweep, x, y);
				break;
			}
			case 'z': case 'Z':
				AddPoint(m_startX, m_startY);
				m_x = m_controlX = m_startX;
				m_y = m_controlY = m_startY;
				break;
			default:
				// unknown command: skip the rest of the path
				while (*m_p != 0) m_p++;
			}
		}
	};

	bool IsWindowsInDarkMode() {
		DWORD nValue = 1, nSize = sizeof(nValue), nType = 0;
		HKEY hKey;
		if (::RegOpenKeyEx(HKEY_CURRENT_USER, _T("Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
			if (::RegQueryValueEx(hKey, _T("AppsUseLightTheme"), NULL, &nType, (LPBYTE)&nValue, &nSize) != ERROR_SUCCESS || nType != REG_DWORD) {
				nValue = 1;
			}
			::RegCloseKey(hKey);
		}
		return nValue == 0;
	}

	bool ReadHighContrast() {
		HIGHCONTRAST highContrast{ 0 };
		highContrast.cbSize = sizeof(highContrast);
		return ::SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0) && (highContrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
	}

	UITheme::Palette HighContrastPalette() {
		UITheme::Palette p;
		p.Panel = p.Field = ::GetSysColor(COLOR_WINDOW);
		p.Border = p.Control = p.Track = p.Text = p.TextDim = ::GetSysColor(COLOR_WINDOWTEXT);
		p.Hover = p.Pressed = ::GetSysColor(COLOR_BTNFACE);
		p.Selected = p.Accent = ::GetSysColor(COLOR_HIGHLIGHT);
		p.TextSelected = p.TextOnAccent = ::GetSysColor(COLOR_HIGHLIGHTTEXT);
		p.TextDisabled = ::GetSysColor(COLOR_GRAYTEXT);
		return p;
	}

	void ReadTheme() {
		s_bHighContrast = ReadHighContrast();
		LPCTSTR sTheme = CSettingsProvider::This().UITheme();
		if (s_bHighContrast) {
			s_palette = HighContrastPalette();
			COLORREF back = s_palette.Panel;
			s_bDark = GetRValue(back) + GetGValue(back) + GetBValue(back) < 3 * 128;
		} else {
			s_bDark = (_tcsicmp(sTheme, _T("dark")) == 0) || (_tcsicmp(sTheme, _T("light")) != 0 && IsWindowsInDarkMode());
			s_palette = s_bDark ? DARK : LIGHT;
		}
	}

	void EnsureInitialized() {
		if (!s_bInitialized) {
			s_bInitialized = true;
			ReadTheme();
		}
	}
}

namespace UITheme {

bool IsDark() {
	EnsureInitialized();
	return s_bDark;
}

bool IsHighContrast() {
	EnsureInitialized();
	return s_bHighContrast;
}

const Palette& Colors() {
	EnsureInitialized();
	return s_palette;
}

bool Refresh() {
	EnsureInitialized();
	Palette oldPalette = s_palette;
	ReadTheme();
	return memcmp(&oldPalette, &s_palette, sizeof(Palette)) != 0;
}

static HRESULT SetDwmAttribute(HWND hWnd, DWORD nAttribute, DWORD nValue) {
	typedef HRESULT(WINAPI* DwmSetWindowAttributeProc)(HWND, DWORD, LPCVOID, DWORD);
	static HMODULE hModule = ::LoadLibraryEx(_T("dwmapi.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	static DwmSetWindowAttributeProc pSetAttribute = (hModule == NULL) ? NULL : (DwmSetWindowAttributeProc)(void*)::GetProcAddress(hModule, "DwmSetWindowAttribute");
	return (pSetAttribute == NULL) ? E_NOTIMPL : pSetAttribute(hWnd, nAttribute, &nValue, sizeof(nValue));
}

void ApplyToTitleBar(HWND hWnd) {
	if (s_bHighContrast) return;
	const DWORD USE_IMMERSIVE_DARK_MODE = 20, USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 = 19;
	if (FAILED(SetDwmAttribute(hWnd, USE_IMMERSIVE_DARK_MODE, IsDark()))) {
		SetDwmAttribute(hWnd, USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, IsDark());
	}
}

void Cloak(HWND hWnd, bool bCloak) {
	const DWORD CLOAK = 13;
	SetDwmAttribute(hWnd, CLOAK, bCloak);
}

bool RoundCorners(HWND hWnd) {
	const DWORD WINDOW_CORNER_PREFERENCE = 33, ROUND = 2; // 3 is the small radius of standard menus
	if (FAILED(SetDwmAttribute(hWnd, WINDOW_CORNER_PREFERENCE, ROUND))) return false;
	// Windows 11 gives round windows a soft shadow, the old one has a sharp corner
	::SetClassLongPtr(hWnd, GCL_STYLE, ::GetClassLongPtr(hWnd, GCL_STYLE) & ~CS_DROPSHADOW);
	return true;
}

static BOOL CALLBACK ApplyToControl(HWND hWnd, LPARAM /*lParam*/) {
	TCHAR sClass[64] = { 0 };
	::GetClassName(hWnd, sClass, _countof(sClass));
	bool bCombo = _tcsicmp(sClass, WC_COMBOBOX) == 0;
	bool bField = bCombo || _tcsicmp(sClass, WC_EDIT) == 0;
	bool bDark = IsDark() && !IsHighContrast();
	::SetWindowTheme(hWnd, !bDark ? NULL : bField ? L"DarkMode_CFD" : L"DarkMode_Explorer", NULL);
	COMBOBOXINFO info{ 0 };
	info.cbSize = sizeof(info);
	if (bCombo && ::GetComboBoxInfo(hWnd, &info)) {
		::SetWindowTheme(info.hwndList, bDark ? L"DarkMode_Explorer" : NULL, NULL);
	}
	return TRUE;
}

void ApplyToControls(HWND hWnd) {
	::EnumChildWindows(hWnd, ApplyToControl, 0);
}

void FillRoundRect(HDC hDC, const CRect& rect, float fRadius, COLORREF fillColor, COLORREF borderColor, double dOpacity) {
	int nWidth = rect.Width(), nHeight = rect.Height();
	if (nWidth < 2 || nHeight < 2) return;
	CAlphaBitmap bitmap(nWidth, nHeight);
	if (!bitmap.IsValid()) return;
	double dBorder = (fillColor == borderColor) ? 0 : max(1.0f, floorf(HelpersGUI::ScreenScaling));
	for (int y = 0; y < nHeight; y++) {
		for (int x = 0; x < nWidth; x++) {
			double dOuter = RoundRectCoverage(x, y, nWidth, nHeight, fRadius, 0);
			double dInner = (dBorder == 0) ? dOuter : RoundRectCoverage(x, y, nWidth, nHeight, fRadius, dBorder);
			if (dInner < 1 && dBorder > 0) bitmap.Blend(x, y, borderColor, dOuter * dOpacity);
			bitmap.Blend(x, y, fillColor, dInner * dOpacity);
		}
	}
	bitmap.Draw(hDC, rect.left, rect.top);
}

void FrameRoundRect(HDC hDC, const CRect& rect, float fRadius, COLORREF borderColor, float fWidth) {
	int nWidth = rect.Width(), nHeight = rect.Height();
	if (nWidth < 2 || nHeight < 2) return;
	CAlphaBitmap bitmap(nWidth, nHeight);
	if (!bitmap.IsValid()) return;
	for (int y = 0; y < nHeight; y++) {
		for (int x = 0; x < nWidth; x++) {
			bitmap.Blend(x, y, borderColor, RoundRectCoverage(x, y, nWidth, nHeight, fRadius, 0) -
				RoundRectCoverage(x, y, nWidth, nHeight, fRadius, fWidth));
		}
	}
	bitmap.Draw(hDC, rect.left, rect.top);
}

void DrawColorRing(HDC hDC, float fCenterX, float fCenterY, float fOuterRadius, float fInnerRadius) {
	int nLeft = (int)floor(fCenterX - fOuterRadius) - 1, nTop = (int)floor(fCenterY - fOuterRadius) - 1;
	int nSize = (int)ceil(2 * fOuterRadius) + 3;
	CAlphaBitmap bitmap(nSize, nSize);
	if (!bitmap.IsValid()) return;
	for (int y = 0; y < nSize; y++) {
		for (int x = 0; x < nSize; x++) {
			double dX = nLeft + x + 0.5 - fCenterX, dY = nTop + y + 0.5 - fCenterY;
			double dDistance = sqrt(dX * dX + dY * dY);
			double dAlpha = min(Clamp01(fOuterRadius - dDistance + 0.5), Clamp01(dDistance - fInnerRadius + 0.5));
			if (dAlpha > 0) {
				double dHue = (atan2(dY, dX) / 3.14159265358979 + 1) * 3; // 0 to 6
				auto Channel = [&](double dOffset) {
					double dPos = fmod(dHue + dOffset, 6.0);
					return (int)(40 + 205 * Clamp01(fabs(dPos - 3) - 1) + 0.5);
				};
				bitmap.Blend(x, y, RGB(Channel(0), Channel(4), Channel(2)), dAlpha);
			}
		}
	}
	bitmap.Draw(hDC, nLeft, nTop);
}

void FillCircle(HDC hDC, float fCenterX, float fCenterY, float fRadius, COLORREF color) {
	int nLeft = (int)floorf(fCenterX - fRadius) - 1, nTop = (int)floorf(fCenterY - fRadius) - 1;
	int nSize = (int)ceilf(2 * fRadius) + 3;
	CAlphaBitmap bitmap(nSize, nSize);
	if (!bitmap.IsValid()) return;
	for (int y = 0; y < nSize; y++) {
		for (int x = 0; x < nSize; x++) {
			double dx = nLeft + x + 0.5 - fCenterX, dy = nTop + y + 0.5 - fCenterY;
			bitmap.Blend(x, y, color, Clamp01(fRadius - sqrt(dx * dx + dy * dy) + 0.5));
		}
	}
	bitmap.Draw(hDC, nLeft, nTop);
}

COLORREF MixColors(COLORREF first, COLORREF second, double dSecond) {
	auto Mix = [&](int nFirst, int nSecond) { return (int)(nFirst + (nSecond - nFirst) * dSecond + 0.5); };
	return RGB(Mix(GetRValue(first), GetRValue(second)), Mix(GetGValue(first), GetGValue(second)), Mix(GetBValue(first), GetBValue(second)));
}

void DrawSlider(HDC hDC, float fLeft, float fRight, float fCenterY, float fPos, float fOrigin, bool bEnabled, bool bHighlight) {
	const Palette& colors = Colors();
	double dScale = HelpersGUI::ScreenScaling;
	double dThumb = 8.5 * dScale, dHalfTrack = 4 * dScale, dGap = dThumb + 3.5 * dScale;
	int nX = (int)floor(fLeft - dGap) - 1, nY = (int)floor(fCenterY - dGap) - 1;
	int nWidth = (int)ceil(fRight + dGap) + 1 - nX, nHeight = (int)ceil(fCenterY + dGap) + 1 - nY;
	CAlphaBitmap bitmap(nWidth, nHeight);
	if (!bitmap.IsValid()) return;
	if (bHighlight) dThumb += dScale;
	double dStart = fLeft - dThumb, dEnd = fRight + dThumb; // ends of the track
	double dFrom = min(fPos, fOrigin), dTo = max(fPos, fOrigin);
	if (dFrom <= fLeft) dFrom = dStart; // no gray rest at the end of the track
	if (dTo >= fRight) dTo = dEnd;
	COLORREF trackColor = MixColors(colors.Panel, colors.Track, 0.6);
	for (int y = 0; y < nHeight; y++) {
		for (int x = 0; x < nWidth; x++) {
			double dX = nX + x + 0.5, dY = nY + y + 0.5 - fCenterY;
			double dNearest = max(dStart + dHalfTrack, min(dEnd - dHalfTrack, dX));
			double dTrack = Clamp01(dHalfTrack - sqrt((dX - dNearest) * (dX - dNearest) + dY * dY) + 0.5);
			double dDistance = sqrt((dX - fPos) * (dX - fPos) + dY * dY);
			if (bEnabled) dTrack *= 1 - Clamp01(dGap - dDistance + 0.5);
			bool bAccent = bEnabled && fPos != fOrigin && dX >= dFrom && dX <= dTo;
			bitmap.Blend(x, y, bAccent ? colors.Accent : trackColor, dTrack);
			if (bEnabled) bitmap.Blend(x, y, colors.Accent, Clamp01(dThumb - dDistance + 0.5));
		}
	}
	bitmap.Draw(hDC, nX, nY);
}

void FillFramedCircle(HDC hDC, const CRect& rect, COLORREF fillColor, COLORREF borderColor, double dOpacity) {
	int nSize = min(rect.Width(), rect.Height());
	if (nSize < 2) return;
	CAlphaBitmap bitmap(nSize, nSize);
	if (!bitmap.IsValid()) return;
	double dRadius = nSize * 0.5, dBorder = max(1.0f, floorf(HelpersGUI::ScreenScaling));
	for (int y = 0; y < nSize; y++) {
		for (int x = 0; x < nSize; x++) {
			double dx = x + 0.5 - dRadius, dy = y + 0.5 - dRadius;
			double dDistance = dRadius - sqrt(dx * dx + dy * dy) + 0.5;
			double dInner = Clamp01(dDistance - dBorder);
			auto Mix = [&](int nFill, int nBorder) { return (int)(nFill * dInner + nBorder * (1 - dInner) + 0.5); };
			bitmap.Blend(x, y, RGB(Mix(GetRValue(fillColor), GetRValue(borderColor)), Mix(GetGValue(fillColor), GetGValue(borderColor)),
				Mix(GetBValue(fillColor), GetBValue(borderColor))), Clamp01(dDistance) * dOpacity);
		}
	}
	bitmap.Draw(hDC, rect.left, rect.top);
}

void DrawPanelBackground(HDC hDC, const CRect& rect, EPanelShape shape) {
	if (shape == Shape_None) return;
	const Palette& colors = Colors();
	if (shape == Shape_Floating) {
		FillRoundRect(hDC, rect, (float)min(HelpersGUI::ScaleToScreen(12), min(rect.Width(), rect.Height()) / 3), colors.Panel, colors.Border);
		return;
	}
	HBRUSH hBrush = ::CreateSolidBrush(colors.Panel);
	::FillRect(hDC, &rect, hBrush);
	::DeleteObject(hBrush);
	int nWidth = max(1, (int)HelpersGUI::ScreenScaling);
	CRect line(rect);
	if (shape == Shape_DockedTop) line.top = line.bottom - nWidth;
	else if (shape == Shape_DockedRight) line.right = line.left + nWidth;
	else if (shape == Shape_DockedLeft) line.left = line.right - nWidth;
	else line.bottom = line.top + nWidth;
	hBrush = ::CreateSolidBrush(colors.Border);
	::FillRect(hDC, &line, hBrush);
	::DeleteObject(hBrush);
}

void DrawCheckBoxWithText(CDC& dc, const CRect& rect, LPCTSTR sText, bool bChecked, bool bEnabled, bool bHighlight) {
	int nSize = HelpersGUI::ScaleToScreen(16);
	int nTop = (rect.top + rect.bottom - nSize) / 2;
	int nLeft = rect.left + HelpersGUI::ScaleToScreen(4);
	DrawCheckBox(dc, CRect(nLeft, nTop, nLeft + nSize, nTop + nSize), bChecked, bEnabled && bHighlight);
	CRect textRect(nLeft + nSize + HelpersGUI::ScaleToScreen(6), rect.top, rect.right, rect.bottom);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(bEnabled ? Colors().Text : Colors().TextDisabled);
	dc.DrawText(sText, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

void DrawCheckBox(HDC hDC, const CRect& rect, bool bChecked, bool bHighlight) {
	const Palette& colors = Colors();
	float fRadius = rect.Width() * 0.22f;
	if (bChecked) {
		FillRoundRect(hDC, rect, fRadius, colors.Accent, colors.Accent);
		DrawIconInSquare(hDC, Icon_Check, rect, colors.TextOnAccent);
	} else {
		FillRoundRect(hDC, rect, fRadius, bHighlight ? colors.Hover : colors.Field, bHighlight ? colors.Accent : colors.Control);
	}
}

void DrawIcon(HDC hDC, EIcon icon, const CRect& rect, COLORREF color) {
	int nSize = (int)(min(rect.Width(), rect.Height()) * 0.58f + 0.5f);
	// keep the center on the same pixel raster for even and odd sizes
	if (((nSize ^ rect.Width()) & 1) != 0) nSize++;
	CPoint topLeft(rect.left + (rect.Width() - nSize) / 2, rect.top + (rect.Height() - nSize) / 2);
	DrawIconInSquare(hDC, icon, CRect(topLeft, CSize(nSize, nSize)), color);
}

void DrawIconInSquare(HDC hDC, EIcon icon, const CRect& rect, COLORREF color) {
	if (icon <= Icon_None || icon >= Icon_Count || rect.Width() < 2) return;
	const int MARGIN = 1; // line ends can be slightly outside of the icon
	const int nSize = rect.Width() + 2 * MARGIN;
	CAlphaBitmap bitmap(nSize, nSize);
	if (!bitmap.IsValid()) return;

	const double dScale = rect.Width() / 24.0;
	Path stroke;
	CPathParser(ICONS[icon], stroke).Parse();
	double dLineWidth = (icon == Icon_More) ? 4.0 : (icon == Icon_Check) ? 2.4 : 1.5;
	double dHalfWidth = max(dLineWidth * dScale, 1.25) / 2; // lines must not get thinner than about one pixel

	for (int y = 0; y < nSize; y++) {
		for (int x = 0; x < nSize; x++) {
			PointD center = { (x - MARGIN + 0.5) / dScale, (y - MARGIN + 0.5) / dScale };
			bitmap.Blend(x, y, color, Clamp01(dHalfWidth - DistanceToPath(center, stroke) * dScale + 0.5));
		}
	}
	bitmap.Draw(hDC, rect.left - MARGIN, rect.top - MARGIN);
}

}
