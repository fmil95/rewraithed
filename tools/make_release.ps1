# Builds the release zips of the version CMakeLists.txt names
# (REWRAITHED_VERSION), as the GitHub release pages carry them:
#   rewraithedv<version>_win32.zip        the Release build
#   rewraithedv<version>_debug-win32.zip  the Debug build
# Each holds the three executables, their .lib/.exp files, the libraries'
# .lib files and the empty disc and proto folders, at the top of the zip
# (no .pdb files). The zips go in build/release-v<version>.
#   powershell -File tools/make_release.ps1
#   powershell -File tools/make_release.ps1 -NoBuild     (package the last build)
param(
    [string]$BuildDir = "$PSScriptRoot/../build",
    [switch]$NoBuild
)

$ErrorActionPreference = "Stop"
$root = Resolve-Path "$PSScriptRoot/.."

$cmakeLists = Get-Content "$root/CMakeLists.txt" -Raw
if ($cmakeLists -notmatch 'set\(REWRAITHED_VERSION "([^"]+)"\)') {
    throw "CMakeLists.txt has no REWRAITHED_VERSION"
}
$version = $Matches[1]

$tag = (& git -C $root describe --tags --exact-match HEAD 2>$null)
if ($tag -ne "v$version") {
    Write-Warning "HEAD is not tagged v$version (tag: $(if ($tag) { $tag } else { 'none' }))"
}
if (& git -C $root status --porcelain --untracked-files=no) {
    Write-Warning "the working tree has uncommitted changes"
}

if (-not $NoBuild) {
    & cmake -S $root -B $BuildDir -A Win32
    if ($LASTEXITCODE) { throw "configure failed" }
    foreach ($config in "Release", "Debug") {
        & cmake --build $BuildDir --config $config -- -m
        if ($LASTEXITCODE) { throw "$config build failed" }
    }
}
$BuildDir = Resolve-Path $BuildDir

$files = "psycross.lib", "rcheevos.lib",
         "rewraithed.exe", "rewraithed.exp", "rewraithed.lib",
         "rewraithed-jly14.exe", "rewraithed-jly14.exp", "rewraithed-jly14.lib",
         "rewraithed-launcher.exe"
$exes = "rewraithed.exe", "rewraithed-jly14.exe", "rewraithed-launcher.exe"

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$outDir = Join-Path $BuildDir "release-v$version"
New-Item -ItemType Directory -Force $outDir | Out-Null

foreach ($pair in @(@("Release", "rewraithedv${version}_win32.zip"), @("Debug", "rewraithedv${version}_debug-win32.zip"))) {
    $config, $name = $pair
    $src = Join-Path $BuildDir $config

    foreach ($f in $files) {
        if (-not (Test-Path (Join-Path $src $f))) { throw "$config has no $f; build it first" }
    }
    # every executable must carry this version (the launcher shows it)
    foreach ($e in $exes) {
        $bytes = [System.IO.File]::ReadAllBytes((Join-Path $src $e))
        $ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
        $wide = [System.Text.Encoding]::Unicode.GetString($bytes)
        if (-not ($ascii.Contains($version) -or $wide.Contains($version))) {
            throw "$config/$e is not version $version; rebuild it"
        }
    }

    $zipPath = Join-Path $outDir $name
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($d in "disc/", "proto/") {
            [void]$zip.CreateEntry($d)
        }
        foreach ($f in $files) {
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $zip, (Join-Path $src $f), $f, [System.IO.Compression.CompressionLevel]::Optimal)
        }
    }
    finally {
        $zip.Dispose()
    }
    "{0}  {1:N0} bytes" -f $zipPath, (Get-Item $zipPath).Length
}
