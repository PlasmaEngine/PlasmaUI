// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiWidgetsModule : ModuleRules
{
    public UiWidgetsModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIWIDGETS");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIWIDGETS_LIB");

        // Strictly depends ONLY on essential core modules (zero backend, zero platform, zero FreeType).
        PublicDependencies.Add("UiCoreModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
