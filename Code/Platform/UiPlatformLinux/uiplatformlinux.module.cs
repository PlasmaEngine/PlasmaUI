// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiPlatformLinuxModule : ModuleRules
{
    public UiPlatformLinuxModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        if (context.Platform != TargetPlatform.Linux)
        {
            Enabled = false;
            DisabledReason = "UiPlatformLinux is Linux only.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIPLATFORMLINUX");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIPLATFORMLINUX_LIB");

        // UiWidgets supplies the input contract (plUiInputState, plUiKey, plUiCursor) the host fills, UiCore the
        // plUiNativeWindow handed to the Vulkan backend.
        PublicDependencies.Add("UiCoreModule");
        PublicDependencies.Add("UiWidgetsModule");

        // X11 through XCB with the XKB and RandR extensions, and xkbcommon for keyboard layouts and compose sequences.
        // Themed cursors come from libxcb-cursor when it is installed; it is loaded at run time (dl).
        PublicSystemLibraries.Add("xcb");
        PublicSystemLibraries.Add("xcb-xkb");
        PublicSystemLibraries.Add("xcb-randr");
        PublicSystemLibraries.Add("xkbcommon");
        PublicSystemLibraries.Add("xkbcommon-x11");
        PublicSystemLibraries.Add("dl");

        AdditionalCompilerFlags.Add("-Wno-missing-field-initializers");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
