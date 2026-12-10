# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
  Builds every Plasma UI target, runs every test suite and prints one pass/fail summary. Run it before a pull request.

.DESCRIPTION
  The targets come from Standalone/PlasmaUI.workspace.cs, so a new target or suite is picked up without editing this
  script. On Windows it:
    1. builds each target that supports Windows,
    2. runs each *Test target headless (-noGui -noSave -run -close),
    3. builds each target that names WebAssembly with --platform WebAssembly (skip with -SkipWeb), and runs each *Test
       target built there without an HTML page under Node,
    4. checks the licence headers when Tools/licence-headers.ps1 is present.
  Build and test output goes to Intermediate/Verify/<step>.log; a failed step prints the end of its log.
  The script exits with 0 when every step passed and 1 otherwise.

.PARAMETER PlasmaBuild
  Path to plasmabuild.exe. By default PLASMA_BUILD_DIR, then PATH.

.PARAMETER Configuration
  Build configuration, Development by default.

.PARAMETER SkipWeb
  Don't build the WebAssembly targets, for machines without the Emscripten toolchain.

.PARAMETER Only
  Verify only these targets (and run only these suites).

.PARAMETER Wrapper
  A script that runs the build for you, called as: <Wrapper> -Exe <plasmabuild> build <target> [options]. For example a
  wrapper that serialises builds on a shared machine.

.EXAMPLE
  ./Tools/verify.ps1
.EXAMPLE
  ./Tools/verify.ps1 -SkipWeb -Only UiCore,UiCoreTest
#>
param(
    [string]$PlasmaBuild,
    [string]$Configuration = 'Development',
    [switch]$SkipWeb,
    [string[]]$Only,
    [string]$Wrapper
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')

$plasmaBuildExe = Find-PlasmaBuild $PlasmaBuild
$logDir = Join-Path $RepoRoot 'Intermediate/Verify'
New-Item -ItemType Directory -Force $logDir | Out-Null

$results = New-Object System.Collections.Generic.List[object]

function Invoke-Step([string]$name, [scriptblock]$action) {
    $log = Join-Path $logDir (($name -replace '[^\w.-]+', '_') + '.log')
    Write-Host ("{0,-44}" -f $name) -NoNewline
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $exitCode = 1
    try {
        # Windows PowerShell turns a native program's stderr into error records; with 'Stop' the first one would end
        # the step, so the exit code decides instead.
        $ErrorActionPreference = 'Continue'
        $global:LASTEXITCODE = 0
        & $action *> $log
        $exitCode = $LASTEXITCODE
    }
    catch {
        $_ | Out-File -Append $log
        $exitCode = 1
    }
    $watch.Stop()
    $passed = ($exitCode -eq 0)
    $seconds = [math]::Round($watch.Elapsed.TotalSeconds, 1)
    if ($passed) { Write-Host "PASS  ${seconds}s" -ForegroundColor Green }
    else {
        Write-Host "FAIL  ${seconds}s  (exit $exitCode, log: $log)" -ForegroundColor Red
        Get-Content $log -Tail 15 | ForEach-Object { Write-Host "    $_" }
    }
    $results.Add([pscustomobject]@{ Step = $name; Result = $(if ($passed) { 'PASS' } else { 'FAIL' }); Seconds = $seconds })
}

function Invoke-Build([string]$target, [string]$platform) {
    $buildArgs = @('build', $target, '--configuration', $Configuration, '--no-color')
    if ($platform -ne 'Windows') { $buildArgs += @('--platform', $platform) }
    if ($Wrapper) { & powershell -NoProfile -File $Wrapper -Exe $plasmaBuildExe @buildArgs }
    else { & $plasmaBuildExe @buildArgs }
}

Push-Location $RepoRoot
try {
    $version = Get-UiVersion
    Write-Host "Plasma UI $version  |  $plasmaBuildExe  |  $Configuration"
    Write-Host ''

    $targets = @(Get-WorkspaceTargets)
    if ($Only) { $targets = @($targets | Where-Object { $Only -contains $_.Name }) }

    foreach ($t in $targets | Where-Object { $_.Platforms -contains 'Windows' }) {
        Invoke-Step "build $($t.Name)" { Invoke-Build $t.Name 'Windows' }
    }

    $binaries = Join-Path $RepoRoot "Binaries/Windows_$Configuration"
    foreach ($t in $targets | Where-Object { $_.IsTest -and $_.Platforms -contains 'Windows' }) {
        $built = $results | Where-Object { $_.Step -eq "build $($t.Name)" -and $_.Result -eq 'PASS' }
        if (-not $built) { continue }
        $exe = Join-Path $binaries "$($t.Name).exe"
        Invoke-Step "test  $($t.Name)" { & $exe -noGui -noSave -run -close -nocolor }
    }

    if (-not $SkipWeb) {
        foreach ($t in $targets | Where-Object { $_.Platforms -contains 'WebAssembly' }) {
            Invoke-Step "build $($t.Name) (WebAssembly)" { Invoke-Build $t.Name 'WebAssembly' }
        }

        # Suites built as console programs (no HTML page) run under Node.
        $webBinaries = Join-Path $RepoRoot "Binaries/WebAssembly_$Configuration"
        $node = Get-Command node -ErrorAction SilentlyContinue
        foreach ($t in $targets | Where-Object { $_.IsTest -and $_.Platforms -contains 'WebAssembly' }) {
            $built = $results | Where-Object { $_.Step -eq "build $($t.Name) (WebAssembly)" -and $_.Result -eq 'PASS' }
            $js = Join-Path $webBinaries "$($t.Name).js"
            $html = Join-Path $webBinaries "$($t.Name).html"
            if (-not $built -or -not (Test-Path $js) -or (Test-Path $html)) { continue }
            if (-not $node) { Write-Host "skip  $($t.Name) (WebAssembly): node is not on PATH" -ForegroundColor Yellow; continue }
            Invoke-Step "test  $($t.Name) (WebAssembly)" { Push-Location $webBinaries; try { & $node.Source $js -nocolor } finally { Pop-Location } }
        }
    }

    $headers = Join-Path $PSScriptRoot 'licence-headers.ps1'
    if (-not $Only -and (Test-Path $headers)) {
        Invoke-Step 'licence headers' { & powershell -NoProfile -File $headers -Check }
    }
}
finally {
    Pop-Location
}

$failed = @($results | Where-Object { $_.Result -eq 'FAIL' })
$total = [math]::Round(($results | Measure-Object -Property Seconds -Sum).Sum, 1)
Write-Host ''
if ($failed.Count -eq 0) {
    Write-Host "VERIFY PASSED: $($results.Count) steps in ${total}s" -ForegroundColor Green
    exit 0
}
Write-Host "VERIFY FAILED: $($failed.Count) of $($results.Count) steps failed" -ForegroundColor Red
$failed | ForEach-Object { Write-Host "  $($_.Step)" -ForegroundColor Red }
exit 1
