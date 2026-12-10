// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBenchModule : ModuleRules
{
    public UiBenchModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        bool linux = context.Platform == TargetPlatform.Linux;
        if ((context.Platform != TargetPlatform.Windows && !linux) || context.Architecture == TargetArchitecture.X86)
        {
            Enabled = false;
            DisabledReason = "UiBench runs on Windows (DirectX 12) and Linux (Vulkan).";
            return;
        }

        // Code/Samples, for BenchCommon/UiBenchHarness.h.
        PublicIncludePaths.Add("..");

        PrivateDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("UiWidgetsModule");
        PrivateDependencies.Add(linux ? "UiBackendVulkanModule" : "UiBackendDX12Module");
        PrivateDependencies.Add(linux ? "UiPlatformLinuxModule" : "UiPlatformWin32Module");
        PrivateDependencies.Add("UiFontFreeTypeModule");
        PrivateDependencies.Add("UiAppModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
