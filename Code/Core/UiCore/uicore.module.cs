// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiCoreModule : ModuleRules
{
    public UiCoreModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiCorePCH.h";

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UICORE");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UICORE_LIB");

        // Every module on top of UiCore sees whether PlasmaUI is built as shared libraries (the PL_UI*_DLL macros).
        if (PlasmaUIRules.UseSharedLibraries(context))
        {
            PublicDefinitions.Add(PlasmaUIRules.SharedLibrariesDefinition);
        }

        // UiCore is engine-agnostic: it depends only on UiBase.
        PublicDependencies.Add("UiBaseModule");

        PlasmaBuildAndroid.ConfigureAndroidModule(this, context);

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
