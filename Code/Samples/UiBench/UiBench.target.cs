// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Headless stress benchmark: a 1000-node canvas, a 100k-row table, a 100k-line log, a long wrapped document and a
// large form, each under scripted input, with per-phase frame timings. Tools/bench.ps1 runs it next to UiShowcase --bench.
public class UiBenchTarget : TargetRules
{
    public UiBenchTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;
        GenerateDebugInfo = true;

        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");
        bool linux = context.Platform == TargetPlatform.Linux;
        TargetDependencies.Add(linux ? "UiBackendVulkan" : "UiBackendDX12");
        TargetDependencies.Add(linux ? "UiPlatformLinux" : "UiPlatformWin32");
        TargetDependencies.Add("UiFontFreeType");
        TargetDependencies.Add("UiApp");

        ExtraModules.Add("UiBenchModule");
    }
}
