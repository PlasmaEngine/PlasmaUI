// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiPlatformWin32Module : ModuleRules
{
    public UiPlatformWin32Module(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        if (context.Platform != TargetPlatform.Windows)
        {
            Enabled = false;
            DisabledReason = "UiPlatformWin32 is Windows only.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIPLATFORMWIN32");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIPLATFORMWIN32_LIB");

        // UiWidgets supplies the input contract (plUiInputState, plUiKey, plUiCursor) the host fills.
        PublicDependencies.Add("UiCoreModule");
        PublicDependencies.Add("UiWidgetsModule");

        PublicSystemLibraries.Add("User32");
        PublicSystemLibraries.Add("Gdi32");
        PublicSystemLibraries.Add("Imm32");
        PublicSystemLibraries.Add("Ole32");
        PublicSystemLibraries.Add("Shell32");
        PublicSystemLibraries.Add("Advapi32");
        PublicSystemLibraries.Add("OleAut32");
        PublicSystemLibraries.Add("UIAutomationCore");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
