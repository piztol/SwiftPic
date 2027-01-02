# Builds the package for the Microsoft Store from the compiled program. It is not signed, the Store does that.
# Name, Publisher and PublisherName are given by Partner Center, "Product identity".
param([Parameter(Mandatory)][string]$Out, [string]$Name='LukeW.SwiftPic', [string]$Publisher='CN=9E8E8198-3D10-459F-9152-5B50999C0C3E', [string]$PublisherName='Luke W')
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$src=(Resolve-Path "$PSScriptRoot\..\..\src\SwiftPic").Path; $exe="$src\bin\x64\Release\SwiftPic.exe"
$version=(Get-Item $exe).VersionInfo.ProductVersion
$kit=Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1 -ExpandProperty DirectoryName
if(-not $kit){ throw 'The Windows SDK is missing' }
$app="$Out\app"; if(Test-Path $app){ throw "$app already exists" }
New-Item -ItemType Directory "$app\Assets" | Out-Null
Copy-Item $exe $app

# Same file types as the program
$types=@([regex]::Match([IO.File]::ReadAllText("$src\FileList.cpp"),'csFileEndingsInternal\[\w+\] = \{([^}]+)\}').Groups[1].Value | Select-String '"(\w+)"' -AllMatches | ForEach-Object { $_.Matches } | ForEach-Object { $_.Groups[1].Value })
$types+=[regex]::Match([IO.File]::ReadAllText("$src\SettingsProvider.cpp"),'m_sFileEndingsRAW = _T\("([^"]+)"\)').Groups[1].Value.Split(';').Replace('*.','')
if($types.Count -lt 30){ throw 'The list of the file types was not found' }
$values=@{ NAME=$Name; PUBLISHER=$Publisher; VERSION=$version; PUBLISHERNAME=$PublisherName }
$xml=[IO.File]::ReadAllText("$PSScriptRoot\AppxManifest.xml")
foreach($k in $values.Keys){ $xml=$xml.Replace("@$k@",[Security.SecurityElement]::Escape($values[$k])) }
$xml=$xml.Replace('@FILETYPES@',(($types | ForEach-Object { "              <uap:FileType>.$_</uap:FileType>" }) -join "`r`n"))
[IO.File]::WriteAllText("$app\AppxManifest.xml",$xml)

# The pictures are made from the icons of the program. $part is the share of the width used by the icon.
function Save-Picture([string]$icon,[string]$file,[int]$size,[double]$part=1){
	$n=[int]($size*$part); $b=[IO.File]::ReadAllBytes("$src\res\$icon.ico"); $best=$null
	for($i=0;$i -lt [BitConverter]::ToUInt16($b,4);$i++){ $w=[int]$b[6+16*$i]; if($w -eq 0){ $w=256 }; if($w -ge $n -and (-not $best -or $w -lt $best.W)){ $best=@{W=$w;Size=[BitConverter]::ToInt32($b,14+16*$i);Pos=[BitConverter]::ToInt32($b,18+16*$i)} } }
	if($b[$best.Pos] -eq 0x89){ $image=New-Object Drawing.Bitmap (New-Object IO.MemoryStream (,[byte[]]$b[$best.Pos..($best.Pos+$best.Size-1)])) }
	else { $image=(New-Object Drawing.Icon "$src\res\$icon.ico",$best.W,$best.W).ToBitmap() }
	$bmp=New-Object Drawing.Bitmap $size,$size; $g=[Drawing.Graphics]::FromImage($bmp)
	$g.InterpolationMode='HighQualityBicubic'; $g.PixelOffsetMode='HighQuality'; $p=[int](($size-$n)/2)
	$g.DrawImage($image,(New-Object Drawing.Rectangle $p,$p,$n,$n)); $g.Dispose()
	$bmp.Save("$app\Assets\$file.png"); $bmp.Dispose(); $image.Dispose()
}
foreach($s in 100,125,150,200){
	Save-Picture SwiftPic "Square44x44Logo.scale-$s" (44*$s/100)
	Save-Picture SwiftPic "Square150x150Logo.scale-$s" ([math]::Ceiling(150*$s/100)) 0.5
	Save-Picture SwiftPic "StoreLogo.scale-$s" ([math]::Ceiling(50*$s/100))
}
foreach($s in 16,20,24,32,40,48,64,256){
	foreach($v in '','_altform-unplated','_altform-lightunplated'){ Save-Picture SwiftPic "Square44x44Logo.targetsize-$s$v" $s }
	Save-Picture ImageFile "ImageFile.targetsize-$s" $s
}

Push-Location $app
try {
	& "$kit\makepri.exe" createconfig /cf "$Out\priconfig.xml" /dq en-US /o | Out-Null
	if($LASTEXITCODE){ throw 'makepri createconfig failed' }
	# one package for all sizes instead of separate resource packages
	[xml]$config=Get-Content "$Out\priconfig.xml"; $split=$config.SelectSingleNode('//packaging'); if($split){ [void]$split.ParentNode.RemoveChild($split) }; $config.Save("$Out\priconfig.xml")
	& "$kit\makepri.exe" new /pr $app /cf "$Out\priconfig.xml" /of "$app\resources.pri" /o | Out-Null
	if($LASTEXITCODE){ throw 'makepri new failed' }
} finally { Pop-Location }
$msix="$Out\SwiftPic-$version-x64.msix"
& "$kit\makeappx.exe" pack /d $app /p $msix /o | Select-Object -Last 3
if($LASTEXITCODE){ throw 'makeappx failed' }
"$msix $((Get-Item $msix).Length) bytes, $($types.Count) file types"
