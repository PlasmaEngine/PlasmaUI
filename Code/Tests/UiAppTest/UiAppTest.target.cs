// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Headless tests of the application shell: settings, task queue, child processes, directory watching, the frame
// scheduler and the host input translation. On Linux, a hidden-then-mapped X11 window is used when DISPLAY is set.
public class UiAppTestTarget : TargetRules
{
    public UiAppTestTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);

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
        if (context.Platform == TargetPlatform.Linux)
        {
            TargetDependencies.Add("UiBackendVulkan");
            TargetDependencies.Add("UiPlatformLinux");
        }
        else
        {
            TargetDependencies.Add("UiBackendDX12");
            TargetDependencies.Add("UiPlatformWin32");
        }
        TargetDependencies.Add("UiFontFreeType");
        TargetDependencies.Add("UiApp");

        ExtraModules.Add("UiAppTestModule");
    }
}
