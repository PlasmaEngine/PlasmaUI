// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiShowcaseModule : ModuleRules
{
    public UiShowcaseModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        bool web = context.Platform == TargetPlatform.WebAssembly;
        bool linux = context.Platform == TargetPlatform.Linux;
        if (!web && ((context.Platform != TargetPlatform.Windows && !linux) || context.Architecture == TargetArchitecture.X86))
        {
            Enabled = false;
            DisabledReason = "UiShowcase runs on Windows (DirectX 12), Linux (Vulkan) and in the browser (WebGPU).";
            return;
        }

        PublicIncludePaths.Add("..");

        PrivateDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("UiWidgetsModule");
        PrivateDependencies.Add(web ? "UiBackendWebGPUModule" : linux ? "UiBackendVulkanModule" : "UiBackendDX12Module");
        PrivateDependencies.Add(web ? "UiPlatformWebModule" : linux ? "UiPlatformLinuxModule" : "UiPlatformWin32Module");
        PrivateDependencies.Add("UiFontFreeTypeModule");
        PrivateDependencies.Add("UiAppModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
