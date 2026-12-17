# SPDX-License-Identifier: GPL-3.0-only
# First-run worker for Windows: makes sure the build tools are on this machine, puts them on PATH and
# runs build_game.py with their Python. Arguments are passed on to build_game.py as they are.
#
# The tools are one pinned pack, cmake-clang-v1 of retcomm-toolchains (clang, CMake, Ninja, Python, SDL 3
# and zlib; about 200 MB to download, 800 MB unpacked). It is looked for, in this order:
#   1. RETCOMM_TOOLCHAIN_DIR                    a pack you name yourself (any version: your own business);
#                                               passed over, with a line saying so, if no pack is there
#   2. the tool cache                           VOCT_TOOL_CACHE, else %LOCALAPPDATA%\Virtual On Cyber Troopers Recomp\Tools
#   3. the cache other recomp projects share    %LOCALAPPDATA%\retcomm\toolchains\cmake-clang-v1 and
#                                               %USERPROFILE%\.local\share\retcomm\toolchains\cmake-clang-v1,
#                                               a pack there of exactly the pinned version
#   4. downloaded from its publisher, checked against the pinned SHA-256 and unpacked into the tool cache
#      (VOCT_TOOL_ARCHIVES names a folder that already has the zip: it is taken from there, and checked the same)
# The build that follows needs the network too, a little: the toolkit's build fetches the sources of libchdr and
# Switchres (about 1 MB, each pinned by its SHA-256) every time it is set up.
$ErrorActionPreference = 'Stop'
# A parent PowerShell 7 process may pass a module path without the Windows PowerShell modules.
$env:PSModulePath = "$PSHOME\Modules;$env:PSModulePath"
$ProgressPreference = 'SilentlyContinue'
$pack = 'cmake-clang-v1'
$version = '1.0.14'
$name = "$pack-windows-x64.zip"
$digest = '28da9742385e7ff875b3d9311e8ed89dbdc84f27b6ecba2bc0d0acc11f6d2b4d'
$url = "https://github.com/TechnicallyComputers/retcomm-toolchains/releases/download/v$version/$name"
$managed = $args -contains '--managed'
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)

# (written straight to the output: what a function writes to the pipeline would become part of its result)
function Say([string]$text) { [Console]::Out.WriteLine($text) }

function Test-Pack([string]$root, [bool]$pinned) {
    if (!$root -or !(Test-Path -LiteralPath (Join-Path $root 'bin\cmake.exe') -PathType Leaf) -or
        !(Test-Path -LiteralPath (Join-Path $root 'python\python.exe') -PathType Leaf)) { return $false }
    if (!$pinned) { return $true }
    $about = Join-Path $root 'retcomm-toolchain.json'
    if (!(Test-Path -LiteralPath $about -PathType Leaf)) { return $false }
    try { return (Get-Content -LiteralPath $about -Raw | ConvertFrom-Json).version -eq $version } catch { return $false }
}

function Find-Pack([string]$cache) {
    if ($env:RETCOMM_TOOLCHAIN_DIR) {
        if (Test-Pack $env:RETCOMM_TOOLCHAIN_DIR $false) { return [IO.Path]::GetFullPath($env:RETCOMM_TOOLCHAIN_DIR) }
        Say "RETCOMM_TOOLCHAIN_DIR ($env:RETCOMM_TOOLCHAIN_DIR) holds no $pack pack: passed over."
    }
    $own = Join-Path $cache $digest.Substring(0, 16)
    if (Test-Pack $own $true) { return $own }
    $shared = @()
    if ($env:LOCALAPPDATA) { $shared += Join-Path $env:LOCALAPPDATA "retcomm\toolchains\$pack" }
    if ($env:USERPROFILE) { $shared += Join-Path $env:USERPROFILE ".local\share\retcomm\toolchains\$pack" }
    foreach ($base in $shared) {
        if (!(Test-Path -LiteralPath $base -PathType Container)) { continue }
        foreach ($child in @(Get-ChildItem -LiteralPath $base -Directory)) {
            if (Test-Pack $child.FullName $true) { return $child.FullName }
        }
    }
    return $null
}

function Install-Pack([string]$cache) {
    $home16 = Join-Path $cache $digest.Substring(0, 16)
    $stage = Join-Path $cache ('pack-' + [Guid]::NewGuid().ToString('N'))
    [void][IO.Directory]::CreateDirectory($stage)
    try {
        $archive = Join-Path $stage $name
        if ($env:VOCT_TOOL_ARCHIVES) {
            [IO.File]::Copy((Join-Path $env:VOCT_TOOL_ARCHIVES $name), $archive)
        } else {
            Say "Downloading the build tools ($name, about 200 MB) from their publisher"
            $curl = Join-Path $env:SystemRoot 'System32\curl.exe'
            if (Test-Path -LiteralPath $curl -PathType Leaf) {
                # (HTTP/1.1: release downloads are now and then refused part-way under HTTP/2)
                & $curl -fsSL --http1.1 --retry 4 --retry-delay 3 -o $archive $url | Out-Null
                if ($LASTEXITCODE -ne 0) { throw "The download of $name failed (curl exit $LASTEXITCODE). Check the network and run the setup again." }
            } else {
                [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
                Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $archive -TimeoutSec 1800
            }
        }
        if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $digest) {
            throw "SHA-256 mismatch for $name. Run the setup again for a fresh copy."
        }
        if ($managed) { Say 'progress 0.008 Unpacking the build tools' } else { Say 'Unpacking the build tools ...' }
        $tree = Join-Path $stage 'files'
        [void][IO.Directory]::CreateDirectory($tree)
        $tar = Join-Path $env:SystemRoot 'System32\tar.exe'
        if (Test-Path -LiteralPath $tar -PathType Leaf) {
            # (Windows' own tar reads zips and has no trouble with the pack's long paths)
            & $tar -xf $archive -C $tree | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Unpacking $name failed (tar exit $LASTEXITCODE)." }
        } else {
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            [IO.Compression.ZipFile]::ExtractToDirectory($archive, $tree)
        }
        # (the pack's files are at the zip's top, or in one folder there)
        $root = $tree
        if (!(Test-Pack $root $true)) {
            $inner = @(Get-ChildItem -LiteralPath $tree -Directory | Where-Object { Test-Pack $_.FullName $true })
            if ($inner.Count -ne 1) { throw "$name is not the $pack pack, version $version." }
            $root = $inner[0].FullName
        }
        if (Test-Path -LiteralPath $home16) { Remove-Item -LiteralPath $home16 -Recurse -Force }
        [IO.Directory]::Move($root, $home16)
        return $home16
    } finally {
        if ((Test-Path -LiteralPath $stage) -and
            [IO.Path]::GetDirectoryName((Resolve-Path -LiteralPath $stage).ProviderPath) -eq $cache) {
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
}

$result = 1
try {
    $cache = $env:VOCT_TOOL_CACHE
    if (!$cache) { $cache = Join-Path $env:LOCALAPPDATA 'Virtual On Cyber Troopers Recomp\Tools' }
    $cache = [IO.Path]::GetFullPath($cache).TrimEnd('\')
    [void][IO.Directory]::CreateDirectory($cache)
    if ($managed) { Say 'progress 0.002 Looking for the build tools' }
    # (one setup at a time looks for the tools or fetches them; another that is only looking is done in a moment)
    $lock = $null
    for ($try = 0; !$lock; $try++) {
        try {
            $lock = [IO.File]::Open((Join-Path $cache 'tools.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
        } catch [IO.IOException] {
            if ($try -ge 20) { throw 'Another setup is getting the build tools. Wait for it to finish.' }
            Start-Sleep -Milliseconds 250
        }
    }
    try {
        $tools = Find-Pack $cache
        if (!$tools) {
            if ($managed) { Say 'progress 0.004 Downloading the build tools (about 200 MB)' }
            $tools = Install-Pack $cache
        }
    } finally {
        $lock.Dispose()
    }
    Say "Build tools: $tools"

    # As the pack's own env.bat sets them. deps\ alone goes to CMake: the pack's root must stay off the
    # compile line.
    $env:PATH = (Join-Path $tools 'bin') + ';' + (Join-Path $tools 'python') + ';' + $env:PATH
    $env:CC = Join-Path $tools 'bin\clang.exe'
    $env:CXX = Join-Path $tools 'bin\clang++.exe'
    $env:AR = Join-Path $tools 'bin\llvm-ar.exe'
    $env:RANLIB = Join-Path $tools 'bin\llvm-ranlib.exe'
    $env:RETCOMM_TOOLCHAIN_DIR = $tools
    $env:ZLIB_ROOT = Join-Path $tools 'deps'
    $env:SDL3_DIR = Join-Path $tools 'deps\lib\cmake\SDL3'
    Remove-Item Env:PYTHONHOME, Env:PYTHONPATH -ErrorAction SilentlyContinue
    $env:PYTHONNOUSERSITE = '1'

    & (Join-Path $tools 'python\python.exe') -I -X utf8 -B -u (Join-Path $PSScriptRoot 'build_game.py') @args
    $result = $LASTEXITCODE
} catch {
    Say ("Setup: " + $_.Exception.Message)
}
exit $result
