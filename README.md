# SwiftPic

A small, fast image viewer for Windows, with the editing tools you need every day.
One program file, with or without installation.

![Browse, adjust and crop in the light theme, annotate and undo in the dark theme](docs/demo.gif)

[**Download**](https://github.com/piztol/SwiftPic/releases/latest) · [Features](#features) · [Performance](#performance) · [Coming from JPEGView?](#coming-from-jpegview) · [Shortcuts](#shortcuts) · [Build](COMPILING.txt)

## Features

**View**
- Opens JPEG, PNG, WebP, HEIC (also HIF), AVIF, JPEG XL, GIF, TIFF, BMP, PSD, ICO and camera RAW files (CR2, CR3, NEF, ARW, RAF, ORF, RW2, DNG and more)
- Plays and pauses animated GIF, PNG, WebP, AVIF and JPEG XL, with slow motion to find the right frame
- Magnifier lens: hold the mouse button or `Z` to see one spot in original size
- Uses embedded color profiles, for example Display P3 from phones and CMYK from print files
- Thumbnail strip with one or more columns, slideshow, full screen with the file name and the shooting data on request (`I`)
- Opens JPEG and TIFF files that are too large to edit (more than 537 megapixels, TIFF also wider or higher than 65535 pixels) at a reduced size, for viewing only
- Shows the real format of a file, also if a PNG is named `.jpg`, and corrects the name with one click
- Opens the file with another app from the context menu
- Shows transparent images on a checkerboard

**Edit**, in one panel at the side
- Adjust: brightness, contrast, highlights, shadows, saturation, temperature, tint, sharpness
- Crop: fixed ratios, straighten, rotate, flip, correct perspective, resize
- Annotate: arrows and dimension arrows with a label, solid, dashed or dotted lines, shapes, pen, highlighter, text, numbered steps, mosaic
- Undo and redo for every step

**Save**
- JPEG, PNG, WebP, TIFF and BMP; quality and estimated file size are shown before saving
- Rotates and flips JPEG files without loss of quality where possible
- Keeps transparency in PNG, WebP and TIFF

Light and dark theme. [Nine languages](#languages).

| Adjust | Annotate |
|---|---|
| ![Adjust panel](docs/adjust.jpg) | ![Annotate panel](docs/annotate.jpg) |

## Performance

Measured on one PC with Windows Photos 2608.1401 and SwiftPic: the size with version 1.13.0, times and memory with version 1.4.1.

| | SwiftPic | Windows Photos |
|---|---|---|
| Size on disk | **9.7 MB**, 1 file | 527 MB, 479 files |
| Time to open a 12-megapixel JPEG | **0.32 s** | 1.72 s (0.87 s if still in the background) |
| Time to open a 24-megapixel JPEG | **0.42 s** | 1.72 s (0.86 s if still in the background) |
| Memory with the 12-megapixel JPEG | **126 MB** | 231 MB |
| Memory with the 24-megapixel JPEG | **104 MB** | 260 MB |
| Memory after closing the window | **0**, nothing keeps running | 72 MB, a process stays in the background |

<details>
<summary>How it was measured</summary>

- PC: Intel Core i7-1165G7, 16 GB memory, Windows 11, on mains power, December 2026.
- Time: from the start of the program until the picture is visible in its window, median of 10 rounds, the programs took turns. Memory: private working set of all processes of the program, about 3 seconds after opening, median of 3 rounds. The memory after closing was read a few seconds later.
- Two generated JPEG files that were already in the disk cache. The first start after a reboot takes longer and was not measured.
- In the first half hour after SwiftPic 1.4.1 was built, Windows held back every start, and the same test gave 0.57 s and 0.71 s. The delay then disappeared by itself; the table shows the times without it. A version that you have just downloaded may also start more slowly at first.
- SwiftPic was started directly with the file, Windows Photos through its file type registration, like a double-click.
- The size of Windows Photos does not include components that it shares with other apps.

Other PCs and pictures give other numbers.
</details>

## Install

From the [latest release](https://github.com/piztol/SwiftPic/releases/latest), take one of these:

- **Installer** (`-setup.exe`): adds SwiftPic to the Start menu. Started normally, it installs for the current user and needs no administrator rights. Started with "Run as administrator", it installs for all users.
- **Portable** (`.zip`): contains only `SwiftPic.exe`; unzip it anywhere and run it. To take your settings with you, for example on a USB stick, turn on Settings > General > "Portable mode".
- **[Scoop](https://scoop.sh)**: `scoop bucket add swiftpic https://github.com/piztol/SwiftPic`, then `scoop install swiftpic/swiftpic`

To open images with SwiftPic by default: Settings > File types.

Needs 64-bit Windows 10 or 11. The program is not code signed, so Windows may show a SmartScreen warning at the first start.
New versions: once a day, SwiftPic asks GitHub for the number of the newest version and shows a small button if there is one. It only downloads and installs it when you click, and checks the file first. GitHub sees your IP address, as with any website; SwiftPic sends nothing about you or your pictures. You can turn this off in Settings > About > "Check automatically".

Settings are stored in the registry, in `HKEY_CURRENT_USER\Software\SwiftPic`, or in `SwiftPic.ini` in the program folder if you choose this for the portable version.

## Coming from JPEGView?

SwiftPic is based on JPEGView 1.3.46, but it is not a drop-in replacement. It trades some of the configurability for a simpler, modern interface.

**New in SwiftPic**
- One side panel to adjust, crop and annotate, instead of the bar at the bottom of the window
- Annotations, and undo and redo for every edit
- Transparent images on a checkerboard; they stay transparent when you crop, rotate or save them as PNG, WebP or TIFF
- Light and dark theme that can follow Windows
- Thumbnail strip, quality and file size shown in "Save as"
- Icon files (ICO), and RAW files without a large preview
- A settings window instead of INI files

**Not in SwiftPic**

| JPEGView | SwiftPic |
|---|---|
| Own shortcuts in `KeyMap.txt` | A fixed, short set of shortcuts |
| Many options in `JPEGView.ini` | Only the common ones, in the settings window |
| User commands | Removed |
| Batch rename and copy, set as wallpaper | Removed |
| Movie mode, loop through subfolders | Slideshow of the current folder |
| Remembered settings for each image | Removed |
| 32-bit version, Windows 7 and 8 | 64-bit Windows 10 or 11 |
| TGA, JPEG XR and other formats through Windows codecs | Removed |
| 29 languages | 9 languages: English, Chinese (simplified and traditional), French, German, Japanese, Portuguese (Brazil), Russian, Spanish |

If you depend on one of these, JPEGView is still the better choice for you. You can keep both: SwiftPic has its own settings and does not change those of JPEGView. At its first start it takes over the settings that exist in both programs, if JPEGView stored them in `%APPDATA%\JPEGView`.

## Languages

English, Chinese (simplified and traditional), French, German, Japanese, Portuguese (Brazil), Russian and Spanish. SwiftPic uses the language of Windows; you can choose another one in the settings.

Most translations were made with AI and not checked by native speakers. If something sounds wrong, please open an [issue](https://github.com/piztol/SwiftPic/issues) or correct the file in [src/SwiftPic/Languages](src/SwiftPic/Languages).

## Shortcuts

| Key | |
|---|---|
| Left or Up, Right or Down | Previous, next image |
| Up, Down with several columns of thumbnails | Image above or below |
| Home, End | First, last image |
| Mouse wheel, + and - | Zoom |
| Hold the left mouse button | Magnifier lens, while the whole image is visible |
| Hold Z | Magnifier lens, also when zoomed in |
| Hold the left mouse button in Adjust | Original image |
| Ctrl+C, Ctrl+V in Annotate | Duplicate the selected annotation |
| Shift with the highlighter | Straight line |
| Arrow keys in Annotate | Move the selected annotation, with Shift in larger steps |
| Mouse wheel in Annotate | Line width or text size of the selected annotation, with Ctrl zoom |
| Mouse wheel on a slider | Change the value in steps of 3, with Shift in steps of 10 |
| Space | Switch between fit and 100 % |
| F11 | Full screen |
| I, double-click | Image information, in full screen as a line over the image |
| E | Open with the last used app |
| W | Show the file in its folder |
| X | Crop |
| D | Annotate |
| Ctrl+R | Resize |
| F2 | Rename the file |
| F5 | Refresh the image and the folder |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+S, Ctrl+Alt+S | Save, save as |
| Ctrl+O, Ctrl+C, Ctrl+V, Ctrl+P | Open, copy, paste, print |
| Del | Delete the file |
| F1 | Help with all shortcuts |

## Build

See [COMPILING.txt](COMPILING.txt). You need Visual Studio 2022 or its Build Tools, and Git.

## Credits and license

SwiftPic by Luke W is based on [JPEGView](https://github.com/sylikc/jpegview) 1.3.46 by David Kleiner and Kevin M (sylikc) and its contributors. Many thanks to them. SwiftPic is a separate project; please do not report its problems to the JPEGView authors.

The source code is licensed under the [GNU GPL, version 2 or later](LICENSE.txt). The program contains libraries under the LGPL v3 (libheif, libde265), so the compiled program as a whole can only be passed on under the GPL v3. The licenses of all libraries are in the program, under "About SwiftPic" > "Licenses", and in [Licenses.txt](src/SwiftPic/res/Licenses.txt).

Photos in the screenshots: cat in the flowers by Maiken Ingvordsen ([Unsplash](https://unsplash.com/photos/xPjL34cxtk8)), two cats on a blanket by JOGphotos ([Unsplash](https://unsplash.com/photos/C7NUfm0SY14)), the ginger cat is our own, the nature photos are from [raw.pixls.us](https://raw.pixls.us) (CC0).
