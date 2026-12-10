// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiAppTestModule : ModuleRules
{
    public UiAppTestModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiAppTestPCH.h";

        bool bWindows = context.Platform == TargetPlatform.Windows;
        bool bLinux = context.Platform == TargetPlatform.Linux;
        if (!(bWindows || bLinux) || context.Architecture == TargetArchitecture.X86)
        {
            Enabled = false;
            DisabledReason = "UiAppTest tests the UiApp module, which runs on Windows and Linux.";
            return;
        }

        PublicIncludePaths.Add("..");

        PrivateDependencies.Add("UiTestModule");
        PrivateDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("UiWidgetsModule");
        PrivateDependencies.Add(bWindows ? "UiPlatformWin32Module" : "UiPlatformLinuxModule");
        PrivateDependencies.Add("UiAppModule");

        // The UI Automation provider test calls the COM interfaces directly.
        if (bWindows)
        {
            PrivateLibraries.Add("OleAut32.lib");
        }

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;

        if (bLinux)
        {
            // The host test talks to the X server as a second client.
            PublicSystemLibraries.Add("xcb");
        }
    }
}
