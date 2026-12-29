# Builds the image decoding libraries of the 64-bit release build with vcpkg and
# puts the headers and static libraries into <repository>\decoders\x64.
#
# Needs Visual Studio 2022 (or its Build Tools) with C++, Git and an internet connection.
# Everything is downloaded and built below $VcpkgDir, which needs a few GB.
#
#   powershell -ExecutionPolicy Bypass -File extras\scripts\build-decoders.ps1 [-VcpkgDir <folder>] [-CopyOnly]
#
# To update the libraries set $Commit to a newer commit of https://github.com/microsoft/vcpkg
# The folder vcpkg-ports contains lcms (newer version than in this commit, delete it when it is outdated)
# and libraw (with support for Sigma cameras, compare it with the original when updating).

param(
    [string]$VcpkgDir = (Join-Path $PSScriptRoot '..\..\..\vcpkg'),
    [switch]$CopyOnly
)

$ErrorActionPreference = 'Stop'
$Commit = 'f9a174387693b140061a05e94d9f6592745c19d0'
$Triplet = 'x64-swiftpic'
$Packages = @(
    'libheif[core,libde265]', 'libavif[core,dav1d]', 'libjxl[core]', 'libwebp[core,libwebpmux,simd,nearlossless]',
    'libpng[core,apng]', 'libraw[core]', 'lcms[core]', 'libjpeg-turbo[core,turbojpeg]'
)

$VcpkgDir = [IO.Path]::GetFullPath($VcpkgDir)
# a new folder for each version, vcpkg does not replace libraries that are already installed
$root = "$VcpkgDir\swiftpic-$($Commit.Substring(0, 8))"
$target = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\decoders\x64'))

if (-not $CopyOnly) {
    if (-not (Test-Path "$VcpkgDir\.git")) {
        git init -q $VcpkgDir
        if ($LASTEXITCODE -ne 0) { throw 'git init failed' }
        git -C $VcpkgDir remote add origin https://github.com/microsoft/vcpkg.git
    }
    git -C $VcpkgDir fetch -q --depth 1 origin $Commit
    if ($LASTEXITCODE -ne 0) { throw 'git fetch failed' }
    git -C $VcpkgDir checkout -q $Commit
    if ($LASTEXITCODE -ne 0) { throw 'git checkout failed' }
    & "$VcpkgDir\bootstrap-vcpkg.bat" -disableMetrics
    if ($LASTEXITCODE -ne 0) { throw 'bootstrapping vcpkg failed' }
    # The libraries contain the names of source files for error messages, remove the folder of this computer from them
    $triplets = "$VcpkgDir\swiftpic-triplets"
    New-Item -ItemType Directory -Force $triplets | Out-Null
    $text = [IO.File]::ReadAllText("$PSScriptRoot\vcpkg-triplets\$Triplet.cmake").TrimEnd()
    $flag = '/d1trimfile:' + $VcpkgDir.TrimEnd('\').Replace('\', '/') + '/' # with slashes, not all build scripts can handle backslashes
    $text += "`nset(VCPKG_C_FLAGS `"$flag`")`nset(VCPKG_CXX_FLAGS `"$flag`")`n"
    [IO.File]::WriteAllText("$triplets\$Triplet.cmake", $text)
    & "$VcpkgDir\vcpkg.exe" install @Packages --recurse "--triplet=$Triplet" "--overlay-triplets=$triplets" "--overlay-ports=$PSScriptRoot\vcpkg-ports" "--x-install-root=$root" --disable-metrics
    if ($LASTEXITCODE -ne 0) { throw 'building the libraries failed' }
}

$installed = "$root\$Triplet"
if (-not (Test-Path "$installed\lib")) { throw "No libraries in $installed" }
foreach ($folder in 'include', 'lib', 'licenses') {
    New-Item -ItemType Directory -Force "$target\$folder" | Out-Null
}
# only the headers the program includes
foreach ($header in 'avif', 'jxl', 'libheif', 'libraw', 'webp', 'lcms2*.h', 'png*.h', 'turbojpeg.h', 'zlib.h', 'zconf.h') {
    Copy-Item "$installed\include\$header" "$target\include" -Recurse -Force
}
Copy-Item "$installed\lib\*.lib" "$target\lib" -Force
foreach ($file in Get-ChildItem "$installed\share\*\copyright") {
    Copy-Item $file.FullName "$target\licenses\$($file.Directory.Name).txt" -Force
}
"Libraries copied to $target"
