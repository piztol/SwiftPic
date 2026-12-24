# SwiftPic

A small, fast image viewer for Windows, with the editing tools you need every day.
One program file, with or without installation.

![Browse, adjust, annotate and undo in SwiftPic](docs/demo.gif)

[**Download**](https://github.com/piztol/SwiftPic/releases/latest) · [Features](#features) · [Coming from JPEGView?](#coming-from-jpegview) · [Shortcuts](#shortcuts) · [Build](COMPILING.txt) · [中文](#中文)

## Features

**View**
- Opens JPEG, PNG, WebP, HEIC, AVIF, JPEG XL, GIF, TIFF, BMP, PSD, ICO and camera RAW files (CR2, CR3, NEF, ARW, RAF, ORF, RW2, DNG and more)
- Plays animated GIF, PNG, WebP, AVIF and JPEG XL
- Thumbnail strip, slideshow, full screen
- Shows transparent images on a checkerboard

**Edit**, in one panel at the side
- Adjust: brightness, contrast, highlights, shadows, saturation, temperature, tint, sharpness
- Crop: fixed ratios, straighten, rotate, flip, correct perspective, resize
- Annotate: arrows, lines, shapes, pen, highlighter, text, mosaic
- Undo and redo for every step

**Save**
- JPEG, PNG, WebP, TIFF and BMP; quality and estimated file size are shown before saving
- Rotates and flips JPEG files without loss of quality where possible
- Keeps transparency in PNG, WebP and TIFF

Light and dark theme. English, 简体中文 and 繁體中文.

| Adjust | Annotate |
|---|---|
| ![Adjust panel](docs/adjust.jpg) | ![Annotate panel](docs/annotate.jpg) |

## Install

From the [latest release](https://github.com/piztol/SwiftPic/releases/latest), take one of these:

- **Installer** (`-setup.exe`): adds SwiftPic to the Start menu. Installs for the current user, no administrator rights needed.
- **Portable** (`.zip`): unzip it anywhere and run `SwiftPic.exe`.
- **[Scoop](https://scoop.sh)**: `scoop bucket add swiftpic https://github.com/piztol/SwiftPic`, then `scoop install swiftpic/swiftpic`

To open images with SwiftPic by default: Settings > General > Default image viewer.

Needs 64-bit Windows 10 or 11. The program is not code signed, so Windows may show a SmartScreen warning at the first start.
Settings are stored in the registry, in `HKEY_CURRENT_USER\Software\SwiftPic`.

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
| User commands, "Open with" menu | Removed |
| Batch rename and copy, set as wallpaper | Removed |
| Movie mode, loop through subfolders | Slideshow of the current folder |
| Remembered settings for each image | Removed |
| 32-bit version, Windows 7 and 8 | 64-bit Windows 10 or 11 |
| TGA, JPEG XR and other formats through Windows codecs | Removed |
| 29 languages | 9 languages: English, Chinese (simplified and traditional), French, German, Japanese, Portuguese (Brazil), Russian, Spanish |

If you depend on one of these, JPEGView is still the better choice for you. You can keep both: SwiftPic has its own settings and does not change those of JPEGView. At its first start it takes over the settings that exist in both programs, if JPEGView stored them in `%APPDATA%\JPEGView`.

## Languages

English, Chinese (simplified and traditional), French, German, Japanese, Portuguese (Brazil), Russian and Spanish. SwiftPic uses the language of Windows; you can choose another one in the settings.

Most translations were made with AI and not checked by native speakers. If something sounds wrong, please open an [issue](https://github.com/piztol/SwiftPic/issues) or correct the file in [src/JPEGView/Languages](src/JPEGView/Languages).

## Shortcuts

| Key | |
|---|---|
| Left, Right, Home, End | Previous, next, first, last image |
| Mouse wheel, + and - | Zoom |
| Space | Switch between fit and 100 % |
| F11 | Full screen |
| A, X, Ctrl+Shift+A, F2 | Adjust, crop, annotate, information |
| R, T | Rotate right, left |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+S, Ctrl+Alt+S | Save, save as |
| F1 | All shortcuts |

## Build

See [COMPILING.txt](COMPILING.txt). You need Visual Studio 2022 or its Build Tools, and Git.

## Credits and license

SwiftPic by Luke W is based on [JPEGView](https://github.com/sylikc/jpegview) 1.3.46 by David Kleiner and Kevin M (sylikc) and its contributors. Many thanks to them. SwiftPic is a separate project; please do not report its problems to the JPEGView authors.

The source code is licensed under the [GNU GPL, version 2 or later](LICENSE.txt). The program contains libraries under the LGPL v3 (libheif, libde265), so the compiled program as a whole can only be passed on under the GPL v3. The licenses of all libraries are in `THIRD-PARTY-LICENSES.txt` in the download.

The photos in the screenshots are from [raw.pixls.us](https://raw.pixls.us) (CC0).

## 中文

SwiftPic 是一个小巧、快速的 Windows 看图工具，带常用的编辑功能：调整、裁剪、标注、撤销和重做。
支持 JPEG、PNG、WebP、HEIC、AVIF、JPEG XL、GIF、TIFF、BMP、PSD、ICO 和相机 RAW 格式。

到[下载页](https://github.com/piztol/SwiftPic/releases/latest)下载安装版（`-setup.exe`，不需要管理员权限），或者下载免安装的 zip，解压后运行 `SwiftPic.exe`。需要 64 位 Windows 10 或 11。
程序没有数字签名，第一次运行时 Windows 可能会显示 SmartScreen 提示。界面有简体中文、繁体中文、英语、法语、德语、日语、葡萄牙语（巴西）、俄语和西班牙语，默认跟随 Windows，可在设置里改。

从 JPEGView 换过来的用户请注意：SwiftPic 增加了侧边编辑面板、标注、撤销和重做、透明棋盘格和深色主题，但去掉了自定义快捷键、INI 设置、用户命令和批量改名等功能，[完整对比见上文](#coming-from-jpegview)。

SwiftPic 由 Luke W 基于 [JPEGView](https://github.com/sylikc/jpegview) 修改而成，原作者是 David Kleiner 和 Kevin M (sylikc)。
