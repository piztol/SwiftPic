# SwiftPic

A small, fast image viewer for Windows, with the editing tools you need every day.
One program file, no installation.

![SwiftPic with the thumbnail strip](docs/main.jpg)

[**Download**](https://github.com/piztol/SwiftPic/releases/latest) · [Features](#features) · [Shortcuts](#shortcuts) · [Build](COMPILING.txt) · [中文](#中文)

## Features

**View**
- Opens JPEG, PNG, WebP, HEIC, AVIF, JPEG XL, GIF, TIFF, BMP, PSD and camera RAW files (CR2, CR3, NEF, ARW, RAF, ORF, RW2, DNG and more)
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

1. Download the zip file from the [latest release](https://github.com/piztol/SwiftPic/releases/latest) and unzip it anywhere.
2. Run `SwiftPic.exe`.
3. To open images with SwiftPic by default: Settings > General > Default image viewer.

Needs 64-bit Windows 10 or 11. The program is not code signed, so Windows may show a SmartScreen warning at the first start.
Settings are stored in the registry, in `HKEY_CURRENT_USER\Software\SwiftPic`.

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

SwiftPic by Luke.W is based on [JPEGView](https://github.com/sylikc/jpegview) 1.3.46 by David Kleiner and Kevin M (sylikc) and its contributors. Many thanks to them. SwiftPic is a separate project; please do not report its problems to the JPEGView authors.

The source code is licensed under the [GNU GPL, version 2 or later](LICENSE.txt). The program contains libraries under the LGPL v3 (libheif, libde265), so the compiled program as a whole can only be passed on under the GPL v3. The licenses of all libraries are in `THIRD-PARTY-LICENSES.txt` in the download.

The photos in the screenshots are from [raw.pixls.us](https://raw.pixls.us) (CC0).

## 中文

SwiftPic 是一个小巧、快速的 Windows 看图工具，带常用的编辑功能：调整、裁剪、标注、撤销和重做。
支持 JPEG、PNG、WebP、HEIC、AVIF、JPEG XL、GIF、TIFF、BMP、PSD 和相机 RAW 格式。

到[下载页](https://github.com/piztol/SwiftPic/releases/latest)下载 zip，解压后运行 `SwiftPic.exe`，不用安装。需要 64 位 Windows 10 或 11。
程序没有数字签名，第一次运行时 Windows 可能会显示 SmartScreen 提示。界面语言可在设置里改。

SwiftPic 由 Luke.W 基于 [JPEGView](https://github.com/sylikc/jpegview) 修改而成，原作者是 David Kleiner 和 Kevin M (sylikc)。
