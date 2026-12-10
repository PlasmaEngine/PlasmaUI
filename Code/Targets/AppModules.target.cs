// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Application shell on top of a window host, a GPU backend, FreeType fonts and the widget layer: Win32 and DX12 on
// Windows, X11 and Vulkan on Linux, a browser canvas and WebGPU on WebAssembly.

public class UiAppTarget : TargetRules
{
    public UiAppTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1 (never shared on WebAssembly).
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiApp";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");
        bool web = context.Platform == TargetPlatform.WebAssembly;
        bool linux = context.Platform == TargetPlatform.Linux;
        TargetDependencies.Add(web ? "UiBackendWebGPU" : (linux ? "UiBackendVulkan" : "UiBackendDX12"));
        TargetDependencies.Add(web ? "UiPlatformWeb" : (linux ? "UiPlatformLinux" : "UiPlatformWin32"));
        TargetDependencies.Add("UiFontFreeType");

        ExtraModules.Add("UiAppModule");
    }
}
