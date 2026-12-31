# Writes src\SwiftPic\res\Licenses.txt, the text that the program shows in About > Licenses.
# Run it after build-decoders.ps1 if a library or a license was changed, and update the versions below.
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$versions = [ordered]@{
	'brotli' = '1.2.1'; 'dav1d' = '1.5.5'; 'highway' = '1.4.0'; 'lcms' = '2.20'; 'libavif' = '1.4.2'; 'libde265' = '1.1.3'
	'libheif' = '1.23.7'; 'libjpeg-turbo' = '3.2.2'; 'libjxl' = '0.13.0'; 'libpng' = '1.6.59 with APNG'; 'libraw' = '0.22.3'
	'libspng' = '0.7.4'; 'libwebp' = '1.6.0'; 'libyuv' = '1989'; 'zlib' = '1.4'
}
$x3f = @'
LibRaw uses DCB demosaic code by Jaceck Gozdz distributed under BSD license:

Copyright (C) 2010, Jacek Gozdz (mailto:cuniek@kft.umcs.lublin.pl)

LibRaw uses Roland Karlsson's X3F tools source code, licensed under BSD license:

Copyright (c) 2010, Roland Karlsson (roland@proxel.se)

Copyright (c) 2010, Roland Karlsson (roland@proxel.se)
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:
    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright
      notice, this list of conditions and the following disclaimer in the
      documentation and/or other materials provided with the distribution.
    * Neither the name of the organization nor the
      names of its contributors may be used to endorse or promote products
      derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY ROLAND KARLSSON ''AS IS'' AND ANY
EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL ROLAND KARLSSON BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
'@
$text = New-Object Text.StringBuilder

function Add-Section($title, $content) {
	$line = '=' * 78
	[void]$text.Append("`n$line`n$title`n$line`n`n" + $content.Replace("`r`n", "`n").Trim("`n") + "`n")
}

[void]$text.Append([IO.File]::ReadAllText("$repo\LICENSE.txt").Replace("`r`n", "`n").Trim() + "`n`n")
[void]$text.Append("Source code, new versions and help: https://github.com/piztol/SwiftPic`n`n")
[void]$text.Append("SwiftPic contains the libraries listed below. Because libheif and`n")
[void]$text.Append("libde265 are under the GNU LGPL v3, the program as a whole can only be`n")
[void]$text.Append("passed on under the GNU GPL v3.`n`n")
[void]$text.Append("Contents:`n- GNU General Public License, version 2`n")
foreach ($name in $versions.Keys) { [void]$text.Append("- $name $($versions[$name])`n") }
[void]$text.Append("- X3F tools and DCB demosaic (part of libraw)`n")
[void]$text.Append("- Darumadrop One (font)`n")

Add-Section 'GNU General Public License, version 2' ([IO.File]::ReadAllText("$repo\COPYING.txt"))
foreach ($name in $versions.Keys) {
	$content = [IO.File]::ReadAllText("$repo\decoders\x64\licenses\$name.txt")
	$source = $content.IndexOf('spng.c:')
	if ($name -eq 'libspng' -and $source -gt 0) {
		# vcpkg adds the whole source file, only its copyright notices are needed
		$notices = [regex]::Matches($content.Substring($source), '(?s)/\*.*?\*/') | Where-Object { $_.Value -match 'Copyright' } | ForEach-Object { $_.Value }
		$content = $content.Substring(0, $source) + "Notices in spng.c:`n`n" + ($notices -join "`n`n")
	}
	Add-Section "$name $($versions[$name])" $content
}
Add-Section 'X3F tools and DCB demosaic (part of libraw)' $x3f
Add-Section 'Darumadrop One (font)' ([IO.File]::ReadAllText("$repo\src\SwiftPic\res\DarumadropOne-OFL.txt"))

$target = "$repo\src\SwiftPic\res\Licenses.txt"
[IO.File]::WriteAllText($target, $text.ToString().Replace("`n", "`r`n"), (New-Object Text.UTF8Encoding($false)))
"$target $((Get-Item $target).Length) bytes"
