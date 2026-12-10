// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using System;
using System.IO;
using System.Runtime.CompilerServices;
using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// <summary>
/// Paths for PlasmaUI's module rules that hold both in the standalone checkout and when a host engine embeds PlasmaUI
/// in a subfolder, such as a git submodule.
/// </summary>
public static class PlasmaUIRules
{
    /// <summary>
    /// The folder of the calling rule file, relative to the project root (forward slashes), for
    /// <c>ModuleRules.SourceDirectory</c>. PlasmaBuild compiles each rule file under its absolute path, so the caller's
    /// path names the folder the module sits in wherever the PlasmaUI checkout is.
    /// </summary>
    public static string ModuleDirectory(BuildContext context, [CallerFilePath] string ruleFile = "")
    {
        var directory = Path.GetDirectoryName(ruleFile) ?? string.Empty;
        return Path.GetRelativePath(context.ProjectRoot, directory).Replace('\\', '/');
    }

    /// <summary>
    /// The environment variable that builds PlasmaUI's libraries as shared libraries (DLLs) when set to 1. Unset, they
    /// are static libraries. See https://plasmagui.com/docs-setup.html#linking.
    /// </summary>
    public const string SharedLibrariesVariable = "PLASMAUI_SHARED_LIBRARIES";

    /// <summary>
    /// Defined for every module that uses UiCore while PlasmaUI builds as shared libraries. The <c>PLUI_*_API</c> export
    /// macros key off it, so they stay empty in a static build even when the host engine is built as shared libraries.
    /// </summary>
    public const string SharedLibrariesDefinition = "BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES";

    /// <summary>
    /// Whether PlasmaUI's libraries are shared libraries in this build: only when <see cref="SharedLibrariesVariable"/>
    /// is 1 and the platform loads shared libraries (never on WebAssembly).
    /// </summary>
    public static bool UseSharedLibraries(BuildContext context)
    {
        return context.Platform != TargetPlatform.WebAssembly && Environment.GetEnvironmentVariable(SharedLibrariesVariable) == "1";
    }

    /// <summary>The target type of a PlasmaUI library: static unless <see cref="UseSharedLibraries"/>.</summary>
    public static TargetType LibraryType(BuildContext context)
    {
        return UseSharedLibraries(context) ? TargetType.SharedLibrary : TargetType.StaticLibrary;
    }
}
