// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBaseTestTarget : TargetRules
{
    public UiBaseTestTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;

        // The base runs everywhere, so its suite does too.
        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        // A console program on the web too: no page or canvas, and main() on the main thread, so Node runs it
        // (node UiBaseTest.js).
        WebAssemblySettings.HtmlShell = false;
        WebAssemblySettings.MainOnWorker = false;

        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        GenerateDebugInfo = true;

        ConfigureForConfiguration(BuildConfiguration.Release, () =>
        {
            UseIncrementalLinking = false;
        });
        ConfigureForConfiguration(BuildConfiguration.Shipping, () =>
        {
            UseIncrementalLinking = false;
        });

        // UiBase and its test runner only.
        TargetDependencies.Add("UiTest");
        TargetDependencies.Add("UiBase");

        ExtraModules.Add("UiBaseTestModule");
    }
}
