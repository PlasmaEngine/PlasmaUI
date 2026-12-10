// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendTestTarget : TargetRules
{
    public UiBackendTestTarget(BuildContext context) : base(context)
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

        // Intentionally links ONLY UiTest + UiCore + the platform's GPU backend (DirectX 12 on Windows,
        // Vulkan on Linux) to prove the backend needs nothing else: no widgets, no app shell and no other renderer.
        TargetDependencies.Add("UiTest");
        TargetDependencies.Add("UiCore");
        TargetDependencies.Add(context.Platform == TargetPlatform.Linux ? "UiBackendVulkan" : "UiBackendDX12");

        ExtraModules.Add("UiBackendTestModule");
    }
}
