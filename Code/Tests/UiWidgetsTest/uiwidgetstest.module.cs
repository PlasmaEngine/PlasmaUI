// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiWidgetsTestModule : ModuleRules
{
    public UiWidgetsTestModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiWidgetsTestPCH.h";

        PublicIncludePaths.Add("..");

        // ShowcaseModelTest checks the header-only model of the UiShowcase sample (Code/Samples/UiShowcase).
        PrivateIncludePaths.Add("../../Samples");

        PrivateDependencies.Add("UiTestModule");
        PrivateDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("UiWidgetsModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
