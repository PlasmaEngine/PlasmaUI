// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Fuzz harnesses for the text edit, path tessellation and font baking. A short pass with a fixed seed runs with the
// other suites; PLASMAUI_FUZZ_SECONDS sets a time budget per harness for long runs and PLASMAUI_FUZZ_SEED replays one.
public class UiFuzzTestTarget : TargetRules
{
    public UiFuzzTestTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;

        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        GenerateDebugInfo = true;

        ConfigureForConfiguration(BuildConfiguration.Release, () =>
        {
            UseIncrementalLinking = false;
        });
        ConfigureForConfiguration(BuildConfiguration.Shipping, () =>
        {
            UseIncrementalLinking = false;
        });

        TargetDependencies.Add("UiTest");
        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");
        TargetDependencies.Add("UiFontFreeType");

        ExtraModules.Add("UiFuzzTestModule");
    }
}
