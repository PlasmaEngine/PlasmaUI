// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Reusable layout & widget layer built strictly on top of UiCore.

public class UiWidgetsTarget : TargetRules
{
    public UiWidgetsTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1 (never shared on WebAssembly).
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiWidgets";

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiWidgetsModule");
    }
}
