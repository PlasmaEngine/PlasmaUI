// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// The base every Plasma UI module builds on, and the test runner of the suites.

public class UiBaseTarget : TargetRules
{
    public UiBaseTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1 (never shared on WebAssembly).
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiBase";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;

        ExtraModules.Add("UiBaseModule");
    }
}

public class UiTestTarget : TargetRules
{
    public UiTestTarget(BuildContext context) : base(context)
    {
        // Linked into each suite's executable.
        Type = TargetType.StaticLibrary;
        OutputName = "plUiTest";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;

        TargetDependencies.Add("UiBase");

        ExtraModules.Add("UiTestModule");
    }
}
