# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
  Downloads PlasmaBuild, the build tool Plasma UI uses, and checks the other prerequisites.

.DESCRIPTION
  Fetches the latest Windows x64 build of PlasmaBuild from its GitHub releases
  (https://github.com/PlasmaEngine/PlasmaBuild/releases), checks it against the published SHA256SUMS.txt, unpacks it
  and sets PLASMA_BUILD_DIR for your user so Tools/verify.ps1 and Tools/package.ps1 find it. It also reports whether
  the .NET 10 SDK and the Visual Studio 2022 C++ tools that PlasmaBuild needs are installed; it doesn't install those.

.PARAMETER Destination
  Where to unpack PlasmaBuild. %LOCALAPPDATA%\Programs\PlasmaBuild by default.

.PARAMETER NoEnvironment
  Don't set PLASMA_BUILD_DIR for the user.
#>
param(
    [string]$Destination = (Join-Path $env:LOCALAPPDATA 'Programs\PlasmaBuild'),
    [switch]$NoEnvironment
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$base = 'https://github.com/PlasmaEngine/PlasmaBuild/releases/latest/download'

$work = Join-Path ([System.IO.Path]::GetTempPath()) ("plasmabuild-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $work | Out-Null
try {
    # SHA256SUMS.txt names the versioned file, such as PlasmaBuild-1.0.0-Windows-x64.zip.
    $sums = (Invoke-WebRequest -UseBasicParsing -Uri "$base/SHA256SUMS.txt").Content
    if ($sums -is [byte[]]) { $sums = [System.Text.Encoding]::UTF8.GetString($sums) }
    $line = ($sums -split "`n" | Where-Object { $_ -match '\sPlasmaBuild-\S+-Windows-x64\.zip\s*$' } | Select-Object -First 1)
    if (-not $line) { throw 'SHA256SUMS.txt has no entry for the Windows x64 zip.' }
    $expected = ($line.Trim() -split '\s+')[0].ToLowerInvariant()
    $package = ($line.Trim() -split '\s+')[1].TrimStart('*')
    $version = $package -replace '^PlasmaBuild-', '' -replace '-Windows-x64\.zip$', ''

    Write-Host "Downloading $package from the PlasmaBuild GitHub releases..."
    $zip = Join-Path $work $package
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$package" -OutFile $zip
    $actual = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLowerInvariant()
    if ($actual -ne $expected) { throw "Checksum mismatch for $package (expected $expected, got $actual)." }
    Write-Host "Checksum OK, PlasmaBuild $version"

    if (Test-Path $Destination) { Remove-Item -Recurse -Force $Destination }
    New-Item -ItemType Directory -Force $Destination | Out-Null
    Expand-Archive -Path $zip -DestinationPath $Destination

    # Some archives keep everything in one top-level folder; use the folder that holds the executable.
    $exe = Get-ChildItem -Path $Destination -Recurse -Filter 'plasmabuild.exe' | Select-Object -First 1
    if (-not $exe) { throw "plasmabuild.exe is not in $package." }
    $dir = $exe.DirectoryName
    Write-Host "Installed to $dir"
}
finally {
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}

if (-not $NoEnvironment) {
    [Environment]::SetEnvironmentVariable('PLASMA_BUILD_DIR', $dir, 'User')
    $env:PLASMA_BUILD_DIR = $dir
    Write-Host 'Set PLASMA_BUILD_DIR for your user. Open a new terminal to pick it up elsewhere.'
}

Write-Host ''
Write-Host 'Prerequisites:'
$dotnet = Get-Command dotnet -ErrorAction SilentlyContinue
$hasDotnet10 = $false
if ($dotnet) { $hasDotnet10 = [bool](& dotnet --list-sdks 2>$null | Where-Object { $_ -match '^10\.' }) }
Write-Host ("  .NET 10 SDK           " + $(if ($hasDotnet10) { 'found' } else { 'MISSING: https://dotnet.microsoft.com/download/dotnet/10.0' }))

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$hasVc = $false
if (Test-Path $vswhere) {
    $hasVc = [bool](& $vswhere -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
}
Write-Host ("  Visual Studio 2022 C++ " + $(if ($hasVc) { 'found' } else { 'MISSING: install the "Desktop development with C++" workload' }))

Write-Host ''
Write-Host 'Next: ./Tools/verify.ps1 builds every target and runs every suite.'
