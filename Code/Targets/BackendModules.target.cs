// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Replaceable renderer backends implementing plUiDrawBackend / plUiSwapChainBackend from UiCore.
// Engines integrating Plasma UI can replace these with their own renderer implementation.

public class UiBackendDX12Target : TargetRules
{
    public UiBackendDX12Target(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1.
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiBackendDX12";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);

        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiBackendDX12Module");
    }
}

public class UiBackendNullTarget : TargetRules
{
    public UiBackendNullTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1 (never shared on WebAssembly).
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiBackendNull";

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiBackendNullModule");
    }
}

public class UiBackendWebGPUTarget : TargetRules
{
    public UiBackendWebGPUTarget(BuildContext context) : base(context)
    {
        // WebAssembly programs link every module into one binary, so the browser backend is a static library.
        Type = TargetType.StaticLibrary;
        OutputName = "plUiBackendWebGPU";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiBackendWebGPUModule");
    }
}

public class UiBackendVulkanTarget : TargetRules
{
    public UiBackendVulkanTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1.
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiBackendVulkan";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Linux);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiBackendVulkanModule");
    }
}
