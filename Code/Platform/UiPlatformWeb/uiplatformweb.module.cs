// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiPlatformWebModule : ModuleRules
{
    /// <summary>
    /// Where the fonts the web host bundles appear in the program's virtual file system. UiFontFreeType reads
    /// "system fonts" from this folder on the web, so a program adds <see cref="FontsFolder"/> to its
    /// WebAssemblySettings.PreloadFiles at this path.
    /// </summary>
    public const string FontsMountPath = "/Fonts";

    /// <summary>The bundled fonts and their licences, relative to the folder of this rule file.</summary>
    public const string FontsFolder = "Fonts";

    public UiPlatformWebModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        if (context.Platform != TargetPlatform.WebAssembly)
        {
            Enabled = false;
            DisabledReason = "UiPlatformWeb hosts the UI in a browser canvas and builds for WebAssembly only.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIPLATFORMWEB");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIPLATFORMWEB_LIB");

        // UiWidgets supplies the input contract (plUiInputState, plUiKey, plUiCursor) the host fills.
        PublicDependencies.Add("UiCoreModule");
        PublicDependencies.Add("UiWidgetsModule");

        // DOM events, cursor, clipboard, frame scheduling and the browser's dialogs.
        WebAssemblySettings.JsLibraries.Add("Implementation/UiPlatformWeb.lib.js");
        WebAssemblySettings.ExportedFunctions.AddRange(new[]
        {
            "plUiWeb_OnMouseMove", "plUiWeb_OnMouseButton", "plUiWeb_OnMouseLeave", "plUiWeb_OnWheel", "plUiWeb_OnKey",
            "plUiWeb_OnChar", "plUiWeb_OnComposition", "plUiWeb_OnFocus", "plUiWeb_OnResize", "plUiWeb_OnPaste", "plUiWeb_OnFrame",
        });

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
