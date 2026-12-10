// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiFuzzTestModule : ModuleRules
{
    public UiFuzzTestModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiFuzzTestPCH.h";

        // ".." is Code/Tests, so the headless widget harness of UiWidgetsTest is reachable as <UiWidgetsTest/...>.
        PublicIncludePaths.Add("..");

        PrivateDependencies.Add("UiTestModule");
        PrivateDependencies.Add("UiCoreModule");
        PrivateDependencies.Add("UiWidgetsModule");
        PrivateDependencies.Add("UiFontFreeTypeModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
