# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

# Helpers that the scripts in Tools dot-source.

$script:RepoRoot = Split-Path -Parent $PSScriptRoot

# The PlasmaBuild executable: -PlasmaBuild, then PLASMA_BUILD_DIR, then PATH.
function Find-PlasmaBuild([string]$explicit) {
    if ($explicit) {
        if (Test-Path $explicit) { return (Resolve-Path $explicit).Path }
        throw "PlasmaBuild was not found at '$explicit'."
    }
    if ($env:PLASMA_BUILD_DIR) {
        foreach ($name in 'plasmabuild.exe', 'plasmabuild') {
            $candidate = Join-Path $env:PLASMA_BUILD_DIR $name
            if (Test-Path $candidate) { return $candidate }
        }
    }
    $command = Get-Command plasmabuild -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    throw 'PlasmaBuild was not found. Run Tools/bootstrap.ps1, or set PLASMA_BUILD_DIR, or put plasmabuild on PATH.'
}

# The version in Code/Core/UiCore/UiCoreVersion.h, such as "0.5.0".
function Get-UiVersion {
    $header = Get-Content (Join-Path $script:RepoRoot 'Code/Core/UiCore/UiCoreVersion.h') -Raw
    if ($header -notmatch '#define\s+PLASMAUI_VERSION_STRING\s+"([^"]+)"') {
        throw 'PLASMAUI_VERSION_STRING is missing from UiCoreVersion.h.'
    }
    return $Matches[1]
}

# The workspace's targets, in order, with the platforms each one supports. A target that doesn't restrict its
# platforms (no SupportedPlatforms.Clear()) counts as a desktop target; the web build checks only the targets that
# name WebAssembly, and the libraries they pull in.
function Get-WorkspaceTargets {
    $workspace = Get-Content (Join-Path $script:RepoRoot 'Standalone/PlasmaUI.workspace.cs') -Raw
    $names = [regex]::Matches($workspace, 'TargetNames\.Add\("([^"]+)"\)') | ForEach-Object { $_.Groups[1].Value }

    $rules = @{}
    $ruleFiles = Get-ChildItem -Path (Join-Path $script:RepoRoot 'Code'), (Join-Path $script:RepoRoot 'Standalone') -Recurse -Filter '*.target.cs'
    foreach ($file in $ruleFiles) {
        $text = Get-Content $file.FullName -Raw
        $classes = [regex]::Matches($text, 'public\s+class\s+(\w+)Target\b')
        for ($i = 0; $i -lt $classes.Count; $i++) {
            $start = $classes[$i].Index
            $end = if ($i + 1 -lt $classes.Count) { $classes[$i + 1].Index } else { $text.Length }
            $rules[$classes[$i].Groups[1].Value] = $text.Substring($start, $end - $start)
        }
    }

    foreach ($name in $names) {
        $platforms = @('Windows', 'Linux')
        $body = $rules[$name]
        if ($body -and $body -match 'SupportedPlatforms\.Clear\(\)') {
            $platforms = @([regex]::Matches($body, 'SupportedPlatforms\.Add\(TargetPlatform\.(\w+)\)') | ForEach-Object { $_.Groups[1].Value })
        }
        $outputName = $name
        if ($body -and $body -match 'OutputName\s*=\s*"([^"]+)"') { $outputName = $Matches[1] }
        [pscustomobject]@{ Name = $name; OutputName = $outputName; Platforms = $platforms; IsTest = $name -like '*Test'; IsExecutable = [bool]($body -and $body -match 'TargetType\.Executable') }
    }
}
