# Builds Rewraithed Editor, the level editor, as a folder to unzip into the
# game's folder:
#   rewraithed-editor.exe           starts it (port/editor/editor.c)
#   editor/rewraithed-editor.txt    what it is, its licences; the add-on finds
#                                   the game folder and its tools by it
#   editor/leveldump/               the editor's tools (editor/leveldump)
#   editor/viewer/                  the viewer's library (editor/viewer)
#   editor/blender/                 Blender, the official portable build,
#                                   unchanged, with:
#     portable/                     its settings, apart from any installed Blender's
#     portable/scripts/addons/      the Rewraithed add-ons (editor/blender)
#     <ver>/scripts/startup/bl_app_templates_system/rewraithed/
#                                   the application template it starts with
#                                   (editor/blender/app_template), and its
#                                   splash, made from art/Rewraithed_Editor.png
# Blender's zip is downloaded once into build/editor-cache and checked
# against the checksum blender.org publishes with it. The folder goes in
# build/editor, and its zip, rewraithedv<version>_editor-win64.zip, in
# build/release-v<version>.
#   powershell -File tools/make_editor.ps1
#   powershell -File tools/make_editor.ps1 -Config Debug -NoZip
#   powershell -File tools/make_editor.ps1 -BlenderZip path/to/blender-5.3.1-windows-x64.zip
param(
    [string]$BuildDir = "$PSScriptRoot/../build",
    [string]$Config = "Release",           # whose rewraithed-editor.exe
    [string]$BlenderVersion = "5.3.1",     # the Blender the editor is tested with
    [string]$BlenderZip = "",              # Blender's zip, already downloaded (still checked)
    [switch]$NoZip
)

$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot/.."
$BuildDir = Resolve-Path $BuildDir

$cmakeLists = Get-Content "$root/CMakeLists.txt" -Raw
if ($cmakeLists -notmatch 'set\(REWRAITHED_VERSION "([^"]+)"\)') {
    throw "CMakeLists.txt has no REWRAITHED_VERSION"
}
$version = $Matches[1]
$series = ($BlenderVersion -split '\.')[0..1] -join '.'      # 5.3: Blender's folder for its scripts

# --- Blender, from blender.org, checked ---------------------------------------
$cache = Join-Path $BuildDir "editor-cache"
New-Item -ItemType Directory -Force $cache | Out-Null
$zipName = "blender-$BlenderVersion-windows-x64.zip"
$blenderZip = if ($BlenderZip) { (Resolve-Path $BlenderZip).Path } else { Join-Path $cache $zipName }
$sumsFile = Join-Path $cache "blender-$BlenderVersion.sha256"
$base = "https://download.blender.org/release/Blender$series"

if (-not (Test-Path $sumsFile)) {
    Invoke-WebRequest "$base/blender-$BlenderVersion.sha256" -OutFile $sumsFile -UseBasicParsing
}
$expected = (Get-Content $sumsFile | Where-Object { $_ -match [regex]::Escape($zipName) } | Select-Object -First 1) -split '\s+' | Select-Object -First 1
if (-not $expected) { throw "blender-$BlenderVersion.sha256 has no $zipName" }

if (-not $BlenderZip -and -not (Test-Path $blenderZip) -or ((Get-FileHash $blenderZip -Algorithm SHA256).Hash -ne $expected.ToUpper())) {
    # Windows' own curl.exe, which carries on from where a dropped download stopped
    Write-Host "Downloading $zipName (about 400 MB)..."
    for ($try = 1; $try -le 6; $try++) {
        & curl.exe -sfL -C - --retry 3 -o $blenderZip "$base/$zipName"
        if ($LASTEXITCODE -eq 0) { break }
        Write-Host "  the download stopped (curl $LASTEXITCODE), carrying on..."
        Start-Sleep -Seconds 5
    }
}
if ((Get-FileHash $blenderZip -Algorithm SHA256).Hash -ne $expected.ToUpper()) {
    if (-not $BlenderZip) { Remove-Item $blenderZip }
    throw "$zipName doesn't match blender.org's checksum"
}

# --- the folder -----------------------------------------------------------------
$exe = Join-Path $BuildDir "$Config/rewraithed-editor.exe"
if (-not (Test-Path $exe)) { throw "$Config has no rewraithed-editor.exe; build it first" }

$out = Join-Path $BuildDir "editor"
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
$editor = Join-Path $out "editor"
New-Item -ItemType Directory -Force $editor | Out-Null

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
Write-Host "Unpacking Blender $BlenderVersion..."
$unpack = Join-Path $out "unpack"
[System.IO.Compression.ZipFile]::ExtractToDirectory($blenderZip, $unpack)
$inner = Get-ChildItem $unpack -Directory | Select-Object -First 1
Move-Item $inner.FullName (Join-Path $editor "blender")
Remove-Item -Recurse -Force $unpack
$blender = Join-Path $editor "blender"
if (-not (Test-Path (Join-Path $blender "blender.exe"))) { throw "$zipName has no blender.exe" }
if (-not (Test-Path (Join-Path $blender $series))) { throw "$zipName has no $series folder" }
# its debugging symbols (about 100 MB) aren't needed to run it
Get-ChildItem $blender -Filter "*.pdb" | Remove-Item

# portable: Blender keeps its settings in blender/portable
$addons = Join-Path $blender "portable/scripts/addons"
New-Item -ItemType Directory -Force $addons | Out-Null
Copy-Item "$root/editor/blender/rewraithed_*.py" $addons

$template = Join-Path $blender "$series/scripts/startup/bl_app_templates_system/rewraithed"
New-Item -ItemType Directory -Force $template | Out-Null
Copy-Item "$root/editor/blender/app_template/rewraithed/*.py" $template

# the splash: the editor's art on the right, its name on the left
Add-Type -AssemblyName System.Drawing
$art = [System.Drawing.Image]::FromFile("$root/art/Rewraithed_Editor.png")
try {
    foreach ($scale in 2, 1) {
        $w = 501 * $scale; $h = 250 * $scale
        $bmp = New-Object System.Drawing.Bitmap $w, $h
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.SmoothingMode = "AntiAlias"; $g.InterpolationMode = "HighQualityBicubic"; $g.TextRenderingHint = "AntiAliasGridFit"
        $bg = [System.Drawing.Color]::FromArgb(255, 14, 18, 14)
        $g.Clear($bg)
        $g.DrawImage($art, $w - $h, 0, $h, $h)
        $fade = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle ($w - $h), 0, ($h / 2), $h), $bg, ([System.Drawing.Color]::FromArgb(0, 14, 18, 14)), 0.0
        $g.FillRectangle($fade, $w - $h, 0, $h / 2, $h)
        $title = New-Object System.Drawing.Font "Segoe UI", (21 * $scale), ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
        $small = New-Object System.Drawing.Font "Segoe UI", (11 * $scale), ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)
        $green = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 130, 235, 140))
        $grey = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 170, 178, 170))
        $g.DrawString("Rewraithed Editor", $title, $green, 18 * $scale, 150 * $scale)
        $g.DrawString("The level editor of Rewraithed $version", $small, $grey, 20 * $scale, 182 * $scale)
        $g.DrawString("Built on Blender $BlenderVersion", $small, $grey, 20 * $scale, 200 * $scale)
        $bmp.Save((Join-Path $template $(if ($scale -eq 2) { "splash_2x.png" } else { "splash.png" })), [System.Drawing.Imaging.ImageFormat]::Png)
        $g.Dispose(); $bmp.Dispose()
    }
} finally {
    $art.Dispose()
}

# the tools
foreach ($tools in "leveldump", "viewer") {
    Copy-Item -Recurse "$root/editor/$tools" (Join-Path $editor $tools)
}
Get-ChildItem "$editor/leveldump", "$editor/viewer" -Recurse -Directory -Filter "__pycache__" | Remove-Item -Recurse -Force

Set-Content -Encoding UTF8 (Join-Path $editor "rewraithed-editor.txt") @"
Rewraithed Editor ${version}: the level editor of Rewraithed
https://github.com/fmil95/rewraithed

Start it with rewraithed-editor.exe (or the launcher's Level Editor row), from
the game's folder: this editor folder must sit next to rewraithed.exe. It
edits the units of the game's disc and puts the edited ones in the game's mods
folder; the disc is never changed.

blender\     Blender $BlenderVersion, the official build from blender.org, unchanged,
             with the Rewraithed add-ons and the "rewraithed" application
             template added (and its debugging symbols, blender.pdb, left out). Blender is free software under the GNU General
             Public License (blender\license\, blender\copyright.txt); its
             source code is at https://download.blender.org/source/ and
             https://projects.blender.org/blender/blender (tag v$BlenderVersion).
             Its settings stay in blender\portable.
leveldump\   the editor's tools.
viewer\      the viewer's library.

The add-ons, the application template and the tools are part of the
Rewraithed editor (the rewraithed repository's editor folder), under the GNU
General Public License, version 3.
"@

Copy-Item $exe $out

Write-Host "Rewraithed Editor: $out"

if (-not $NoZip) {
    $zipOut = Join-Path $BuildDir "release-v$version"
    New-Item -ItemType Directory -Force $zipOut | Out-Null
    $zipPath = Join-Path $zipOut "rewraithedv${version}_editor-win64.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    Write-Host "Zipping..."
    # entry by entry: ZipFile.CreateFromDirectory writes "\" in the paths,
    # which unzip tools other than Windows' own misread
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        $full = (Resolve-Path $out).Path.TrimEnd('\') + '\'
        foreach ($f in Get-ChildItem $out -Recurse -File) {
            $name = $f.FullName.Substring($full.Length).Replace('\', '/')
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $zip, $f.FullName, $name, [System.IO.Compression.CompressionLevel]::Optimal)
        }
    } finally {
        $zip.Dispose()
    }
    Write-Host ("{0} ({1:N0} bytes)" -f $zipPath, (Get-Item $zipPath).Length)
}
