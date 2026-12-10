// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiFontFreeTypeModule : ModuleRules
{
    public UiFontFreeTypeModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIFONTFREETYPE");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIFONTFREETYPE_LIB");

        PublicDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("FreeTypeModule");

        // Linux finds system fonts through fontconfig.
        if (context.Platform == TargetPlatform.Linux)
            PublicSystemLibraries.Add("fontconfig");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
