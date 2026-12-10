// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Replaceable font rasterizer / SDF baker modules. Swap with msdfgen, DirectWrite, CoreText, or pre-baked font descriptors.

public class UiFontFreeTypeTarget : TargetRules
{
    public UiFontFreeTypeTarget(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1 (never shared on WebAssembly).
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiFontFreeType";

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");

        ExtraModules.Add("UiFontFreeTypeModule");
    }
}
