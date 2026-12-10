// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiAppModule : ModuleRules
{
    public UiAppModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        bool web = context.Platform == TargetPlatform.WebAssembly;
        bool linux = context.Platform == TargetPlatform.Linux;
        if (!web && !linux && (context.Platform != TargetPlatform.Windows || context.Architecture == TargetArchitecture.X86))
        {
            Enabled = false;
            DisabledReason = "UiApp runs on Windows (Win32 and DirectX 12), Linux (X11 and Vulkan) and in the browser (WebAssembly and WebGPU).";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIAPP");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIAPP_LIB");

        // The application shell: window host, GPU backend, FreeType fonts and the widget layer. UiAppPlatform.h picks
        // the window and backend classes for the platform.
        PublicDependencies.Add("UiCoreModule");
        PublicDependencies.Add("UiWidgetsModule");
        PublicDependencies.Add(web ? "UiBackendWebGPUModule" : (linux ? "UiBackendVulkanModule" : "UiBackendDX12Module"));
        PublicDependencies.Add(web ? "UiPlatformWebModule" : (linux ? "UiPlatformLinuxModule" : "UiPlatformWin32Module"));
        PublicDependencies.Add("UiFontFreeTypeModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
