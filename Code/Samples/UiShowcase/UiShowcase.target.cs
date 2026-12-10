// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiShowcaseTarget : TargetRules
{
    public UiShowcaseTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);
        SupportedPlatforms.Add(TargetPlatform.Linux);
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;
        GenerateDebugInfo = true;

        // Essential core + replaceable backend, platform, font baker, and reusable widget layer.
        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");
        bool web = context.Platform == TargetPlatform.WebAssembly;
        bool linux = context.Platform == TargetPlatform.Linux;
        TargetDependencies.Add(web ? "UiBackendWebGPU" : linux ? "UiBackendVulkan" : "UiBackendDX12");
        TargetDependencies.Add(web ? "UiPlatformWeb" : linux ? "UiPlatformLinux" : "UiPlatformWin32");
        TargetDependencies.Add("UiFontFreeType");
        TargetDependencies.Add("UiApp");

        ExtraModules.Add("UiShowcaseModule");

        if (web)
        {
            // One program on the page's main thread: WebGPU and the DOM are there, and the app draws from
            // requestAnimationFrame. The bundled fonts are preloaded where UiFontFreeType looks for system fonts.
            LinkType = LinkType.Monolithic;
            WebAssemblySettings.Threads = false;
            WebAssemblySettings.MainOnWorker = false;
            WebAssemblySettings.WebGpu = true;
            WebAssemblySettings.Allocator = WebAssemblyAllocator.DlMalloc;
            WebAssemblySettings.AllowMemoryGrowth = true;
            WebAssemblySettings.ShellFile = "Code/Samples/UiShowcase/Web/shell.html";
            WebAssemblySettings.PreloadFiles.Add(new WebAssemblyFile("Code/Platform/UiPlatformWeb/Fonts", "/Fonts"));
        }
    }
}
