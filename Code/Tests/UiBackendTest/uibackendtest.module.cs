// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendTestModule : ModuleRules
{
    public UiBackendTestModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiBackendTestPCH.h";

        // The renderer conformance cases in UiBackendConformance.cpp run against DirectX 12 on Windows and Vulkan on Linux.
        bool bWindows = context.Platform == TargetPlatform.Windows && context.Architecture != TargetArchitecture.X86;
        bool bLinux = context.Platform == TargetPlatform.Linux;
        if (!bWindows && !bLinux)
        {
            Enabled = false;
            DisabledReason = "UiBackendTest exercises the DirectX 12 (Windows) and Vulkan (Linux) UI backends.";
            return;
        }

        PublicIncludePaths.Add("..");

        PrivateDependencies.Add("UiTestModule");
        PrivateDependencies.Add("UiCoreModule");

        if (bWindows)
        {
            PrivateDependencies.Add("UiBackendDX12Module");
            PrivateLibraries.Add("User32.lib");
        }
        else
        {
            PrivateDependencies.Add("UiBackendVulkanModule");
            PublicSystemLibraries.Add("xcb");
        }

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
