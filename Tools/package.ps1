# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
  Packages a Plasma UI release: a Windows x64 SDK zip, a Linux x64 SDK archive and a zip of the WebAssembly showcase.

.DESCRIPTION
  The version comes from Code/Core/UiCore/UiCoreVersion.h. The script builds what it packages (skip with -NoBuild) and
  writes to Output/:

    PlasmaUI-<version>-Windows-x64-SDK.zip
      include/   headers of every Windows module, laid out as the sources include them (<UiCore/...>)
      lib/       import libraries
      bin/       DLLs and PDBs, FreeType, and UiShowcase.exe as a demo
      LICENSE, THIRD_PARTY_NOTICES.md, README.md (how to compile and link against the SDK, and where the changelog is)

    PlasmaUI-<version>-Linux-x64-SDK.tar.gz
      The same for Linux, built by Tools/package.sh inside WSL2 (skip with -SkipLinux).

    PlasmaUI-<version>-Showcase-Web.zip
      UiShowcase.html, .js, .wasm and .data, LICENSE and THIRD_PARTY_NOTICES.md. Serve the folder over HTTP and open
      UiShowcase.html in a browser with WebGPU.

.PARAMETER PlasmaBuild
  Path to plasmabuild.exe. By default PLASMA_BUILD_DIR, then PATH.

.PARAMETER Configuration
  Build configuration to package, Release by default.

.PARAMETER NoBuild
  Package what is already in Binaries/ without building.

.PARAMETER SkipWeb
  Don't build or package the WebAssembly showcase.

.PARAMETER SkipLinux
  Don't build or package the Linux SDK. Without -SkipLinux the script needs WSL2 with the Linux PlasmaBuild and the
  packages from "Building on Linux" in the README.

.PARAMETER Wrapper
  A script that runs the build for you, called as: <Wrapper> -Exe <plasmabuild> build <target> [options].
#>
param(
    [string]$PlasmaBuild,
    [string]$Configuration = 'Release',
    [switch]$NoBuild,
    [switch]$SkipWeb,
    [switch]$SkipLinux,
    [string]$Wrapper
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')

$version = Get-UiVersion
$outDir = Join-Path $RepoRoot 'Output'
New-Item -ItemType Directory -Force $outDir | Out-Null

# Headers of these modules go into the SDK, from the folder the module's include path points at.
$headerModules = [ordered]@{
    'UiBase'           = 'Code/Base/UiBase'
    'UiCore'           = 'Code/Core/UiCore'
    'UiWidgets'        = 'Code/Widgets/UiWidgets'
    'UiApp'            = 'Code/App/UiApp'
    'UiBackendDX12'    = 'Code/Backends/UiBackendDX12'
    'UiBackendNull'    = 'Code/Backends/UiBackendNull'
    'UiPlatformWin32'  = 'Code/Platform/UiPlatformWin32'
    'UiFontFreeType'   = 'Code/Font/UiFontFreeType'
}

function Invoke-Build([string]$target, [string]$platform) {
    $buildArgs = @('build', $target, '--configuration', $Configuration)
    if ($platform -ne 'Windows') { $buildArgs += @('--platform', $platform) }
    Write-Host "Building $target ($platform $Configuration)..."
    if ($Wrapper) { & powershell -NoProfile -File $Wrapper -Exe $script:plasmaBuildExe @buildArgs | Out-Null }
    else { & $script:plasmaBuildExe @buildArgs | Out-Null }
    if ($LASTEXITCODE -ne 0) { throw "Building $target for $platform failed (exit $LASTEXITCODE). Run the build by hand to see why." }
}

function Copy-ReleaseDocs([string]$destination) {
    foreach ($doc in 'LICENSE', 'THIRD_PARTY_NOTICES.md') {
        $path = Join-Path $RepoRoot $doc
        if (-not (Test-Path $path)) { throw "$doc is missing; a release must carry it." }
        Copy-Item $path $destination
    }
}

function New-Zip([string]$folder, [string]$zip) {
    # Compress-Archive in Windows PowerShell writes '\' into entry names, which unzip on Linux and macOS doesn't
    # treat as folders, so the entries are written here with '/'.
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    if (Test-Path $zip) { Remove-Item -Force $zip }
    $root = Split-Path -Parent $folder
    $archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in Get-ChildItem -Path $folder -Recurse -File) {
            $entry = $file.FullName.Substring($root.Length).TrimStart('\', '/') -replace '\\', '/'
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry, [System.IO.Compression.CompressionLevel]::Optimal)
        }
    }
    finally {
        $archive.Dispose()
    }
    $size = [math]::Round((Get-Item $zip).Length / 1MB, 1)
    Write-Host "Wrote $zip ($size MB)"
}

$targets = @(Get-WorkspaceTargets)
$windowsLibraries = @($targets | Where-Object { -not $_.IsTest -and -not $_.IsExecutable -and $_.Platforms -contains 'Windows' })

if (-not $NoBuild) {
    # The SDK ships DLLs, so the libraries are built shared (they are static by default).
    $env:PLASMAUI_SHARED_LIBRARIES = '1'
    $script:plasmaBuildExe = Find-PlasmaBuild $PlasmaBuild
    foreach ($t in $windowsLibraries) { Invoke-Build $t.Name 'Windows' }
    Invoke-Build 'UiShowcase' 'Windows'
    if (-not $SkipWeb) { Invoke-Build 'UiShowcase' 'WebAssembly' }
}

$stage = Join-Path ([System.IO.Path]::GetTempPath()) ("plasmaui-package-" + [guid]::NewGuid().ToString('N'))
try {
    # Windows x64 SDK
    $sdkName = "PlasmaUI-$version-Windows-x64"
    $sdk = Join-Path $stage $sdkName
    $binaries = Join-Path $RepoRoot "Binaries/Windows_$Configuration"
    foreach ($sub in 'include', 'lib', 'bin') { New-Item -ItemType Directory -Force (Join-Path $sdk $sub) | Out-Null }

    foreach ($module in $headerModules.Keys) {
        $source = Join-Path $RepoRoot $headerModules[$module]
        Get-ChildItem -Path $source -Recurse -File -Include '*.h', '*.hpp', '*.inl' | ForEach-Object {
            $relative = $_.FullName.Substring($source.Length).TrimStart('\', '/')
            $target = Join-Path (Join-Path $sdk "include/$module") $relative
            New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
            Copy-Item $_.FullName $target
        }
    }

    $libraries = @($windowsLibraries | ForEach-Object { $_.OutputName })
    foreach ($library in $libraries) {
        foreach ($ext in 'dll', 'pdb') {
            $file = Join-Path $binaries "$library.$ext"
            if (-not (Test-Path $file)) { throw "$file is missing. Build first, or drop -NoBuild." }
            Copy-Item $file (Join-Path $sdk 'bin')
        }
        Copy-Item (Join-Path $binaries "$library.lib") (Join-Path $sdk 'lib')
    }
    foreach ($extra in 'freetype.dll', 'UiShowcase.exe', 'UiShowcase.pdb') {
        Copy-Item (Join-Path $binaries $extra) (Join-Path $sdk 'bin')
    }

    Copy-ReleaseDocs $sdk
    @"
# Plasma UI $version SDK for Windows x64

Built in the $Configuration configuration with MSVC (C++20). Plasma UI is MIT licensed; see LICENSE and, for the
third-party code inside, THIRD_PARTY_NOTICES.md.

## Compiling against it

- Add ``include`` to the include path. Headers are included as ``<UiCore/...>``, ``<UiWidgets/...>``, ``<UiApp/...>``
  and so on, and they build on ``<UiBase/...>`` and the C++ standard library.
- Compile as C++20 with these definitions, which must match the libraries:

  ``````
  PLUI_SHARED_LIBS
  BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES
  UNICODE
  _UNICODE
  ``````

- Link the import libraries in ``lib`` that you use; ``plUiBase.lib`` and ``plUiCore.lib`` always.
- Put the DLLs from ``bin`` next to your executable. ``freetype.dll`` is needed with ``plUiFontFreeType``.

``bin/UiShowcase.exe`` is the showcase app; run it to see every widget. ``PLASMAUI_VERSION_STRING`` in
``include/UiCore/UiCoreVersion.h`` is the version these files were built from.

Plasma UI is built with PlasmaBuild (https://plasmabuild.com/). The documentation is at https://plasmagui.com/docs.html;
to embed Plasma UI from source instead, see https://plasmagui.com/docs-setup.html#embedding. What changed in each
version is at https://plasmagui.com/docs-changelog.html.
"@ | Set-Content -Encoding utf8 (Join-Path $sdk 'README.md')

    New-Zip $sdk (Join-Path $outDir "$sdkName-SDK.zip")

    # WebAssembly showcase
    if (-not $SkipWeb) {
        $webName = "PlasmaUI-$version-Showcase-Web"
        $web = Join-Path $stage $webName
        New-Item -ItemType Directory -Force $web | Out-Null
        $webBinaries = Join-Path $RepoRoot "Binaries/WebAssembly_$Configuration"
        foreach ($ext in 'html', 'js', 'wasm', 'data') {
            $file = Join-Path $webBinaries "UiShowcase.$ext"
            if (-not (Test-Path $file)) { throw "$file is missing. Build UiShowcase for WebAssembly first, or drop -NoBuild." }
            Copy-Item $file $web
        }
        Copy-ReleaseDocs $web
        New-Zip $web (Join-Path $outDir "$webName.zip")
    }
}
finally {
    Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
}

# Linux x64 SDK, built and packaged by Tools/package.sh inside WSL2.
if (-not $SkipLinux) {
    $wsl = Get-Command wsl.exe -ErrorAction SilentlyContinue
    if (-not $wsl) { throw 'WSL2 is needed to package the Linux SDK. Install it, or pass -SkipLinux.' }
    $linuxArgs = @('--configuration', $Configuration)
    if ($NoBuild) { $linuxArgs += '--no-build' }
    Write-Host "Packaging the Linux SDK in WSL ($Configuration)..."
    & $wsl.Source --cd $RepoRoot --exec bash -lc 'exec bash Tools/package.sh "$@"' package.sh @linuxArgs
    if ($LASTEXITCODE -ne 0) { throw "Packaging the Linux SDK failed (exit $LASTEXITCODE)." }
}
