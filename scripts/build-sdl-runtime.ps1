# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
param(
    [Parameter(Mandatory)] [string] $ToolsRoot,
    [Parameter(Mandatory)] [string] $BuildRoot,
    [Parameter(Mandatory)] [string] $DependencyCache,
    [switch] $Offline
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$ToolsRoot = (Resolve-Path -LiteralPath $ToolsRoot).Path
$BuildRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildRoot)
$DependencyCache = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($DependencyCache)
$cmake = Join-Path $ToolsRoot 'cmake/cmake-3.31.8-windows-x86_64/bin/cmake.exe'
$ninja = Join-Path $ToolsRoot 'ninja/ninja.exe'
$llvm = Join-Path $ToolsRoot 'llvm/llvm-mingw-20261202-ucrt-x86_64'
$selected = Join-Path $DependencyCache 'SDL3-3.4.22-Windows-source.tar.gz'
$full = Join-Path $ToolsRoot 'SDL3-3.4.22.tar.gz'
$expectedFull = '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427'
if (Test-Path -LiteralPath $selected) {
    $archive = $selected
    $expected = 'bf0f862bc5b00287b6a8c13bab27c5e7cd35c0cea0adecf31c1eba9e63c22b90'
} else {
    if (!(Test-Path -LiteralPath $full)) {
        if ($Offline) { throw "Missing SDL source. Supply the corresponding-source Dependency-Source directory." }
        $download = "$full.$([guid]::NewGuid()).tmp"
        try {
            & curl.exe --fail --location --silent --show-error --retry 2 --output $download 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz'
            if ($LASTEXITCODE -or (Get-FileHash -LiteralPath $download).Hash -ne $expectedFull) { throw 'SDL upstream source download failed validation.' }
            Move-Item -LiteralPath $download -Destination $full -ErrorAction Stop
        } finally {
            if (Test-Path -LiteralPath $download) { Remove-Item -LiteralPath $download }
        }
    }
    $archive = $full
    $expected = $expectedFull
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $expected) { throw "Unexpected SDL source: $archive" }
$inputRoot = Join-Path $BuildRoot "source-$($expected.Substring(0,12))"
$src = Join-Path $inputRoot 'SDL3-3.4.22'
$tree = Join-Path $BuildRoot 'build'
$trace = Join-Path $BuildRoot 'trace'
[IO.Directory]::CreateDirectory($trace) | Out-Null
if (!(Test-Path -LiteralPath (Join-Path $inputRoot '.complete'))) {
    [IO.Directory]::CreateDirectory($inputRoot) | Out-Null
    & tar.exe -xzf $archive -C $inputRoot
    if ($LASTEXITCODE) { throw 'SDL source extraction failed.' }
    [IO.File]::WriteAllText((Join-Path $inputRoot '.complete'), $expected)
}
# Stable paths prevent __FILE__ and assertions from depending on the local checkout.
$prefixFlags = @(@($src, '/SDL'), @($tree, '/build'), @($llvm, '/toolchain')) | ForEach-Object {
    '"-ffile-prefix-map=' + ($_[0] -replace '\\','/') + '=' + $_[1] + '"'
}
$argsConfigure = @('-S',$src,'-B',$tree,'-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$ninja",
    "-DCMAKE_TOOLCHAIN_FILE=$repo/cmake/llvm-mingw-i686.cmake","-DDC_LLVM_ROOT=$llvm",
    "-DCMAKE_C_FLAGS=$($prefixFlags -join ' ')", "-DCMAKE_CXX_FLAGS=$($prefixFlags -join ' ')",
    '-DCMAKE_SHARED_LINKER_FLAGS=-static-libgcc -static-libstdc++ -Wl,--no-insert-timestamp,--verbose,-Map,SDL3.map',
    '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON','-DCMAKE_BUILD_TYPE=Release','-DSDL_SHARED=ON','-DSDL_STATIC=OFF',
    '-DSDL_TEST_LIBRARY=OFF','-DSDL_TESTS=OFF','-DSDL_EXAMPLES=OFF','-DSDL_INSTALL=OFF','-DSDL_INSTALL_DOCS=OFF')
& $cmake @argsConfigure *> (Join-Path $trace 'configure.log')
if ($LASTEXITCODE) { throw "SDL configuration failed. See $trace/configure.log" }
$nextLog = Join-Path $trace 'latest-build.log'
$linkLog = Join-Path $trace 'build.log'
& $ninja -C $tree -j 6 -v SDL3-shared *> $nextLog
if ($LASTEXITCODE) { throw "SDL build failed. See $nextLog" }
if (!(Test-Path -LiteralPath $linkLog) -or (Select-String -LiteralPath $nextLog -SimpleMatch 'ld.lld: Reading' -Quiet)) {
    Copy-Item -LiteralPath $nextLog -Destination $linkLog
}
& $ninja -C $tree -t deps *> (Join-Path $trace 'compiler-dependencies.txt')
if ($LASTEXITCODE) { throw 'Failed to record SDL compiler dependencies.' }
$built = Join-Path $tree 'SDL3.dll'
if (!(Test-Path -LiteralPath $built)) { throw "Missing SDL3.dll under $tree." }
if ((Get-FileHash -LiteralPath $built -Algorithm SHA256).Hash -ne '60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de') {
    throw 'The source-built SDL3.dll differs from the verified release digest.'
}
Write-Output $built
