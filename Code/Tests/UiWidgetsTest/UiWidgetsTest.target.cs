// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Headless widget tests: scripted plUiInputState in, plUiDrawOutput and widget state out. No window, no GPU.
public class UiWidgetsTestTarget : TargetRules
{
    public UiWidgetsTestTarget(BuildContext context) : base(context)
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

        ExtraModules.Add("UiWidgetsTestModule");
    }
}
