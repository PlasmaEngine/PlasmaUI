// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

// Replaceable platform window/input modules. Swap with GLFW, SDL, a native Wayland or macOS host, or your own windowing.

public class UiPlatformWin32Target : TargetRules
{
    public UiPlatformWin32Target(BuildContext context) : base(context)
    {
        // Static unless PLASMAUI_SHARED_LIBRARIES=1.
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiPlatformWin32";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Windows);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;

        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");

        ExtraModules.Add("UiPlatformWin32Module");
    }
}

public class UiPlatformLinuxTarget : TargetRules
{
    public UiPlatformLinuxTarget(BuildContext context) : base(context)
    {
        // The Linux desktop host: an X11 window through XCB, keyboard layouts through xkbcommon, cursors, clipboard
        // and an event-driven wait.
        // Static unless PLASMAUI_SHARED_LIBRARIES=1.
        Type = PlasmaUIRules.LibraryType(context);
        OutputName = "plUiPlatformLinux";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.Linux);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;

        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");

        ExtraModules.Add("UiPlatformLinuxModule");
    }
}

public class UiPlatformWebTarget : TargetRules
{
    public UiPlatformWebTarget(BuildContext context) : base(context)
    {
        // The browser host: a canvas, DOM input, clipboard and frame scheduling. A static library, since WebAssembly
        // programs link every module into one binary.
        Type = TargetType.StaticLibrary;
        OutputName = "plUiPlatformWeb";

        SupportedPlatforms.Clear();
        SupportedPlatforms.Add(TargetPlatform.WebAssembly);

        UsePCHFiles = false;
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;

        TargetDependencies.Add("UiCore");
        TargetDependencies.Add("UiWidgets");

        ExtraModules.Add("UiPlatformWebModule");
    }
}
