// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendNullModule : ModuleRules
{
    public UiBackendNullModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIBACKENDNULL");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIBACKENDNULL_LIB");

        // Depends only on UiCore.
        PublicDependencies.Add("UiCoreModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
