// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// UiTest: the small test runner of the Plasma UI test suites.
public class UiTestModule : ModuleRules
{
    public UiTestModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);

        PublicIncludePaths.Add("..");
        PublicDependencies.Add("UiBaseModule");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
