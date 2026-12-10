// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiCoreTestTarget : TargetRules
{
    public UiCoreTestTarget(BuildContext context) : base(context)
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

        // Intentionally links ONLY UiCore + UiTest to enforce the
        // zero-engine-dependency boundary at compile and link time.
        TargetDependencies.Add("UiTest");
        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiCoreTestModule");
    }
}
