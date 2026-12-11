# Copyright (c) 2026 Dungeon Craft continuation contributors.
# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param(
    [string] $ToolsRoot = (Join-Path $PSScriptRoot '../bld/foss-tools'),
    [string] $BuildRoot = (Join-Path $PSScriptRoot '../bld/foss'),
    [switch] $PrepareOnly,
    [switch] $Offline,
    [string] $DependencyCache = (Join-Path $PSScriptRoot '../../Dependency-Source'),
    [switch] $LinkTrace
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$ToolsRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ToolsRoot)
$BuildRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildRoot)

# A completed extraction is renamed into place. A failed run can be retried.
# Checksums refer to the upstream release assets (not generated zip archives).
function Install-PinnedTool($name, $url, $digest, $paths) {
    $target = Join-Path $ToolsRoot $name
    $marker = Join-Path $target '.source-sha256'
    if ((Test-Path -LiteralPath $marker) -and ((Get-Content -Raw -LiteralPath $marker).Trim() -eq $digest)) {
        return
    }
    if (Test-Path -LiteralPath $target) { throw "Unexpected existing tool directory: $target" }
    if ($Offline) { throw "Missing prepared $name tool. Run once without -Offline." }
    $tmp = Join-Path $ToolsRoot ('.fetch-' + [guid]::NewGuid())
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        $archive = Join-Path $tmp 'package.zip'
        $tree = Join-Path $tmp 'tree'
        New-Item -ItemType Directory -Path $tree | Out-Null
        & curl.exe --fail --location --silent --show-error --retry 2 --output $archive $url
        if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $digest) {
            throw "Download or checksum failed for $name."
        }
        & tar.exe -xf $archive -C $tree @paths
        if ($LASTEXITCODE) { throw "Extraction failed for $name." }
        Set-Content -LiteralPath (Join-Path $tree '.source-sha256') -Value $digest
        Move-Item -LiteralPath $tree -Destination $target -ErrorAction Stop
    } finally {
        $resolved = (Resolve-Path -LiteralPath $tmp).Path
        if ((Split-Path -Parent $resolved) -eq (Resolve-Path -LiteralPath $ToolsRoot).Path -and
            (Split-Path -Leaf $resolved) -match '^\.fetch-[a-fA-F0-9-]{36}$') {
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}
New-Item -ItemType Directory -Force -Path $ToolsRoot | Out-Null
$llvm = 'llvm-mingw-20261202-ucrt-x86_64'
$cmake = 'cmake-3.31.8-windows-x86_64'
$sdl = 'SDL3-3.4.22'
Install-PinnedTool 'llvm' "https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/$llvm.zip" '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158' @("$llvm/bin","$llvm/lib/clang","$llvm/i686-w64-mingw32","$llvm/include","$llvm/LICENSE.TXT")
Install-PinnedTool 'cmake' "https://github.com/Kitware/CMake/releases/download/v3.31.8/$cmake.zip" '81aa9964dbabd71fe02e7ec50472fd3ad56138c49944515ece9001efbff8d719' @("$cmake/bin/cmake.exe","$cmake/bin/ctest.exe","$cmake/share")
Install-PinnedTool 'ninja' 'https://github.com/ninja-build/ninja/releases/download/v1.13.1/ninja-win.zip' '26a40fa8595694dec2fad4911e62d29e10525d2133c9a4230b66397774ae25bf' @('ninja.exe')
Install-PinnedTool 'sdl' 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.zip' '18ae5d4d6fd5ee3d2f1b1333d317f849a3e0ac4dc1c607e2d8adc20a652ad24f' @("$sdl/i686-w64-mingw32")
if ($PrepareOnly) { return }
# The SDK supplies the API/import library. The runtime is built from the reviewed sources.
$sdlRuntime = & (Join-Path $PSScriptRoot 'build-sdl-runtime.ps1') -ToolsRoot $ToolsRoot -BuildRoot (Join-Path $BuildRoot 'sdl-runtime') -DependencyCache $DependencyCache -Offline:$Offline
if (!(Test-Path -LiteralPath $sdlRuntime -PathType Leaf)) { throw 'Missing locally built SDL runtime.' }
$builder = Join-Path $ToolsRoot "cmake/$cmake/bin/cmake.exe"
$llvmRoot = Join-Path $ToolsRoot "llvm/$llvm"
$ninja = Join-Path $ToolsRoot 'ninja/ninja.exe'
$sdlRoot = Join-Path $ToolsRoot "sdl/$sdl/i686-w64-mingw32"
$traceEnabled = if ($LinkTrace) { 'ON' } else { 'OFF' }
$offlineBuild = if ($Offline) { 'ON' } else { 'OFF' }
& $builder -S $repo -B $BuildRoot -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_TOOLCHAIN_FILE=$repo/cmake/llvm-mingw-i686.cmake" "-DDC_LLVM_ROOT=$llvmRoot" "-DCMAKE_PREFIX_PATH=$sdlRoot" "-DDC_SDL_RUNTIME_FILE=$sdlRuntime" -DCMAKE_BUILD_TYPE=Release "-DDC_OPEN_LINK_TRACE=$traceEnabled" "-DDC_BUILD_OPEN_EDITOR=ON" "-DDC_DEPENDENCY_CACHE=$DependencyCache" "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON" "-DDC_EDITOR_OFFLINE=$offlineBuild"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $builder --build $BuildRoot --target DungeonCraftOpen DungeonCraftEditorOpen --parallel 8
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$runtimeCopy = Join-Path $BuildRoot 'bin/SDL3.dll'
if (!(Test-Path -LiteralPath $runtimeCopy) -or (Get-FileHash -LiteralPath $runtimeCopy).Hash -ne (Get-FileHash -LiteralPath $sdlRuntime).Hash) {
    Copy-Item -LiteralPath $sdlRuntime -Destination $runtimeCopy -Force
}
