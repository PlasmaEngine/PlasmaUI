<#
.SYNOPSIS
  Adds or checks the MIT licence header on Plasma UI's own source files.

.DESCRIPTION
  Our sources are the tracked .h, .cpp, .cs, .js and .html files under Code/, plus the standalone build's
  workspace rules. Standalone/Code/ThirdParty is not ours (see THIRD_PARTY_NOTICES.md) and is left alone, as are
  PlasmaBuild's helper rules in Standalone/Code/BuildSystem.

  Without -Check it adds the header to files that lack it and keeps each file's line endings and byte order mark.
  With -Check it changes nothing, lists the files that lack the header and exits with 1 if there are any.

.PARAMETER Check
  Report files without the header instead of adding it.

.PARAMETER ExcludeFile
  A text file of repository-relative paths to skip, one per line, for example the files an open pull request rewrites.
#>
param(
    [switch]$Check,
    [string]$ExcludeFile
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$Exclude = @()
if ($ExcludeFile) { $Exclude = @(Get-Content $ExcludeFile | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }

$headerLines = @('Copyright (c) 2026 Plasma Technology', 'SPDX-License-Identifier: MIT')
$marker = 'SPDX-License-Identifier: MIT'

function Get-OwnedFiles {
    $files = & git -C $root ls-files -- 'Code' 'Standalone/PlasmaUI.workspace.cs'
    if ($LASTEXITCODE -ne 0) { throw 'git ls-files failed' }
    $files | Where-Object { $_ -match '\.(h|cpp|cs|js|html)$' }
}

function Get-Header([string]$path, [string]$newline) {
    if ($path -like '*.html') {
        return '<!-- ' + ($headerLines -join ' | ') + ' -->' + $newline
    }
    return (($headerLines | ForEach-Object { "// $_" }) -join $newline) + $newline + $newline
}

$missing = @()
foreach ($rel in Get-OwnedFiles) {
    if ($Exclude -contains $rel) { continue }
    $path = Join-Path $root $rel
    $bytes = [System.IO.File]::ReadAllBytes($path)
    $hasBom = $bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF
    $text = [System.Text.Encoding]::UTF8.GetString($bytes, $(if ($hasBom) { 3 } else { 0 }), $bytes.Length - $(if ($hasBom) { 3 } else { 0 }))

    # Only the top of the file counts, so a header quoted further down doesn't hide a missing one.
    $top = ($text -split "`n" | Select-Object -First 4) -join "`n"
    if ($top.Contains($marker)) { continue }

    $missing += $rel
    if ($Check) { continue }

    $newline = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }
    $header = Get-Header $rel $newline
    if ($rel -like '*.html' -and $text -match '^(<!doctype[^>]*>\r?\n)') {
        # The doctype stays first so browsers never fall back to quirks mode.
        $text = $Matches[1] + $header + $text.Substring($Matches[1].Length)
    }
    else {
        $text = $header + $text
    }

    $out = [System.Text.UTF8Encoding]::new($hasBom).GetBytes($text)
    if ($hasBom) { $out = [byte[]](0xEF, 0xBB, 0xBF) + $out }
    [System.IO.File]::WriteAllBytes($path, $out)
}

if ($Check) {
    if ($missing.Count -gt 0) {
        Write-Host "$($missing.Count) source files have no licence header:"
        $missing | ForEach-Object { Write-Host "  $_" }
        Write-Host 'Run Tools/licence-headers.ps1 to add it.'
        exit 1
    }
    Write-Host 'Every source file has the licence header.'
    exit 0
}

Write-Host "Added the licence header to $($missing.Count) files."
