// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// UiBase: the types and helpers every Plasma UI module builds on, over the C++ standard library. An engine replaces
// any of them with its own through a config header (see UiBase/UiConfig.h).
public class UiBaseModule : ModuleRules
{
    public UiBaseModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);

        PublicIncludePaths.Add("..");

        // The PLUI_*_API export macros key off this; static unless PLASMAUI_SHARED_LIBRARIES=1.
        if (PlasmaUIRules.UseSharedLibraries(context))
        {
            PublicDefinitions.Add("PLUI_SHARED_LIBS");
        }
        PrivateDefinitions.Add("PLUI_BUILDING_BASE");

        ConfigureForPlatform(TargetPlatform.Windows, () =>
        {
            // The Windows headers' A/W aliases (and IDC_ARROW and friends) resolve to the wide versions everywhere.
            PublicDefinitions.Add("UNICODE");
            PublicDefinitions.Add("_UNICODE");

            // UiFile: SHGetKnownFolderPath and CoTaskMemFree.
            PublicSystemLibraries.Add("Shell32");
            PublicSystemLibraries.Add("Ole32");
        });

        ConfigureForConfiguration(BuildConfiguration.Debug, () =>
        {
            PublicDefinitions.Add("PLUI_DEBUG");
        });

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
