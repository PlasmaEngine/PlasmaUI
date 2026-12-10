# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
  Runs the headless frame-time benchmarks (UiShowcase --bench and UiBench) at each size and prints the slowest
  scenario of every page.

.DESCRIPTION
  Both programs must be built first, in the configuration given (Release by default: the optimised build with the
  Development build's asserts compiled the same way, so it matches what ships). Each program renders every page under
  the scripted scenarios of Code/Samples/BenchCommon/UiBenchHarness.h (idle, hover, scroll, drag, zoom, type) and
  writes a JSON report per size to Intermediate/Bench. The summary shows, per page and size, the worst scenario's
  median and p99 CPU frame time (the whole of plUiApp::RenderFrame: input, widgets, layout, text, the draw list,
  submission and the present calls) and its GPU time for the UI pass.

.PARAMETER Configuration
  Build configuration whose binaries are run. Release by default.

.PARAMETER Sizes
  Render target sizes with their DPI scale, as WIDTHxHEIGHT@SCALE.

.PARAMETER Frames
  Measured frames per scenario.

.PARAMETER Programs
  UiShowcase, UiBench or both.

.PARAMETER Pages
  Only these pages (showcase view names such as Windows, or UiBench scenes such as canvas). All pages by default.

.PARAMETER Repeat
  Runs everything this many times and keeps, per page and scenario, the fastest result of the runs. Other work on the
  machine only ever adds time, so the best of several runs is a far steadier number than one run.

.PARAMETER Check
  Compares the results with the budgets file and exits with code 1 when a page goes over a budget. The checked numbers
  are, for the slowest scenario of each page, the fastest frame (cpuMin), the median frame (cpuMedian) and the heap
  allocations per frame (allocs). A page or size without a budget is reported and not checked.

.PARAMETER Budgets
  The budgets file. Tools/bench-budgets.json by default. Budgets are milliseconds on the reference machine that the file
  names; on other hardware, scale them with -Tolerance.

.PARAMETER Tolerance
  A factor applied to every time budget before checking, for slower or faster hardware. 1 by default.

.PARAMETER WriteBudgets
  Writes the results as new budgets: times with the headroom of the existing file (or 25 % on cpuMedian and 15 % on
  cpuMin), allocations with 2 % and 2 to spare. Use it after a change that makes frames faster, so the budgets follow.

.EXAMPLE
  ./Tools/bench.ps1
.EXAMPLE
  ./Tools/bench.ps1 -Sizes 3840x2160@1 -Programs UiBench
.EXAMPLE
  ./Tools/bench.ps1 -Repeat 3 -Check
#>
param(
    [string]$Configuration = 'Release',
    [string[]]$Sizes = @('1920x1080@1', '3840x2160@1', '3840x2160@2'),
    [int]$Frames = 300,
    [ValidateSet('UiShowcase', 'UiBench')][string[]]$Programs = @('UiShowcase', 'UiBench'),
    [string[]]$Pages = @(),
    [ValidateRange(1, 20)][int]$Repeat = 1,
    [switch]$Check,
    [string]$Budgets = '',
    [double]$Tolerance = 1.0,
    [switch]$WriteBudgets
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')

$binaries = Join-Path $RepoRoot "Binaries/Windows_$Configuration"
$outDir = Join-Path $RepoRoot 'Intermediate/Bench'
New-Item -ItemType Directory -Force $outDir | Out-Null

if (-not $Budgets) { $Budgets = Join-Path $PSScriptRoot 'bench-budgets.json' }

# Every result of every run, keyed by program, size, page and scenario.
$results = @{}
for ($run = 1; $run -le $Repeat; ++$run) {
    foreach ($program in $Programs) {
        $exe = Join-Path $binaries "$program.exe"
        if (-not (Test-Path $exe)) { throw "$exe is missing. Build $program in $Configuration first." }

        foreach ($size in $Sizes) {
            if ($size -notmatch '^(\d+)x(\d+)@([\d.]+)$') { throw "Size '$size' is not WIDTHxHEIGHT@SCALE." }
            $json = Join-Path $outDir ("{0}_{1}x{2}@{3}.json" -f $program, $Matches[1], $Matches[2], $Matches[3])
            $benchArgs = @('--size', "$($Matches[1])x$($Matches[2])", '--dpi', $Matches[3], '--bench-frames', $Frames, '--bench-zones', 0, '--bench-json', $json)
            if ($Pages.Count -gt 0) { $benchArgs += @('--bench-page', ($Pages -join ',')) }
            if ($program -eq 'UiShowcase') { $benchArgs = @('--bench') + $benchArgs }

            $label = if ($Repeat -gt 1) { "$program $size (run $run of $Repeat)" } else { "$program $size" }
            Write-Host "$label ..." -NoNewline
            $log = Join-Path $outDir ("{0}_{1}.log" -f $program, ($size -replace '[^\w.]', '_'))
            & $exe @benchArgs *> $log
            if ($LASTEXITCODE -ne 0) { throw "$program failed with exit code $LASTEXITCODE (log: $log)." }
            Write-Host ' done'

            foreach ($r in (Get-Content $json -Raw | ConvertFrom-Json).results) {
                if ($r.skipped) { continue }
                $key = "$program|$size|$($r.page)|$($r.scenario)"
                if (-not $results.ContainsKey($key)) { $results[$key] = New-Object System.Collections.Generic.List[object] }
                $results[$key].Add($r)
            }
        }
    }
}

# Per page and scenario, the best of the runs; per page, the slowest scenario.
$scenarios = foreach ($key in $results.Keys) {
    $program, $size, $page, $scenario = $key -split '\|'
    $runs = $results[$key]
    [pscustomobject]@{
        Program   = $program
        Size      = $size
        Page      = $page
        Scenario  = $scenario
        CpuMin    = ($runs | ForEach-Object { $_.cpu.min } | Measure-Object -Minimum).Minimum
        CpuMedian = ($runs | ForEach-Object { $_.cpu.median } | Measure-Object -Minimum).Minimum
        CpuP99    = ($runs | ForEach-Object { $_.cpu.p99 } | Measure-Object -Minimum).Minimum
        GpuMedian = ($runs | ForEach-Object { $_.gpu.median } | Measure-Object -Minimum).Minimum
        Allocs    = ($runs | ForEach-Object { $_.allocationsPerFrame } | Measure-Object -Minimum).Minimum
        Verts     = $runs[0].vertices
    }
}

$rows = foreach ($g in ($scenarios | Group-Object Program, Size, Page)) {
    $worst = $g.Group | Sort-Object CpuMedian -Descending | Select-Object -First 1
    [pscustomobject]@{
        Program   = $worst.Program
        Page      = $worst.Page
        Size      = $worst.Size
        Scenario  = $worst.Scenario
        CpuMin    = [math]::Round(($g.Group | Measure-Object CpuMin -Maximum).Maximum, 3)
        CpuMedian = [math]::Round($worst.CpuMedian, 3)
        CpuP99    = [math]::Round(($g.Group | Measure-Object CpuP99 -Maximum).Maximum, 3)
        GpuMedian = [math]::Round(($g.Group | Measure-Object GpuMedian -Maximum).Maximum, 3)
        Allocs    = [math]::Round(($g.Group | Measure-Object Allocs -Maximum).Maximum, 0)
        Verts     = $worst.Verts
    }
}
$rows = $rows | Sort-Object Program, Size, Page
$rows | Format-Table -AutoSize | Out-String -Width 200 | Write-Host
Write-Host "Reports: $outDir"

if ($WriteBudgets) {
    $headroomMedian = 1.25
    $headroomMin = 1.15
    $machine = ''
    if (Test-Path $Budgets) {
        $existing = Get-Content $Budgets -Raw | ConvertFrom-Json
        if ($existing.headroom) { $headroomMedian = $existing.headroom.cpuMedian; $headroomMin = $existing.headroom.cpuMin }
        $machine = $existing.machine
    }

    $pagesOut = [ordered]@{}
    foreach ($row in $rows) {
        $pagesOut["$($row.Program)|$($row.Size)|$($row.Page)"] = [ordered]@{
            cpuMin    = [math]::Round($row.CpuMin * $headroomMin, 3)
            cpuMedian = [math]::Round($row.CpuMedian * $headroomMedian, 3)
            allocs    = [int][math]::Ceiling($row.Allocs * 1.02 + 2)
        }
    }
    $out = [ordered]@{
        machine  = $machine
        target   = 0.1
        headroom = [ordered]@{ cpuMedian = $headroomMedian; cpuMin = $headroomMin }
        pages    = $pagesOut
    }
    [System.IO.File]::WriteAllText($Budgets, ($out | ConvertTo-Json -Depth 5) + "`n", (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "Budgets written: $Budgets"
}

if ($Check) {
    if (-not (Test-Path $Budgets)) { throw "$Budgets is missing. Write it with -WriteBudgets." }
    $budget = Get-Content $Budgets -Raw | ConvertFrom-Json
    $target = $budget.target
    $failures = 0
    $report = foreach ($row in $rows) {
        $b = $budget.pages."$($row.Program)|$($row.Size)|$($row.Page)"
        if (-not $b) {
            [pscustomobject]@{ Page = "$($row.Program) $($row.Page) $($row.Size)"; Result = 'no budget'; Detail = '' }
            continue
        }
        $over = @()
        if ($row.CpuMin -gt $b.cpuMin * $Tolerance) { $over += "cpuMin $($row.CpuMin) > $([math]::Round($b.cpuMin * $Tolerance, 3))" }
        if ($row.CpuMedian -gt $b.cpuMedian * $Tolerance) { $over += "cpuMedian $($row.CpuMedian) > $([math]::Round($b.cpuMedian * $Tolerance, 3))" }
        if ($row.Allocs -gt $b.allocs) { $over += "allocs $($row.Allocs) > $($b.allocs)" }
        if ($over.Count -gt 0) { ++$failures }
        $toTarget = if ($target) { if ($row.CpuMedian -le $target) { 'under target' } else { "{0:N2}x target" -f ($row.CpuMedian / $target) } } else { '' }
        [pscustomobject]@{
            Page   = "$($row.Program) $($row.Page) $($row.Size)"
            Result = if ($over.Count -gt 0) { 'OVER' } else { 'ok' }
            Detail = (($over + $toTarget) | Where-Object { $_ }) -join '; '
        }
    }
    $report | Format-Table -AutoSize | Out-String -Width 200 | Write-Host
    if ($failures -gt 0) {
        Write-Host "$failures page(s) over budget." -ForegroundColor Red
        exit 1
    }
    Write-Host 'All pages within budget.' -ForegroundColor Green
}
