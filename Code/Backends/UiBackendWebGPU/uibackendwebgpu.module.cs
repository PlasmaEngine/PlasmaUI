// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendWebGPUModule : ModuleRules
{
    public UiBackendWebGPUModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        if (context.Platform != TargetPlatform.WebAssembly)
        {
            Enabled = false;
            DisabledReason = "The WebGPU UI backend runs in the browser and builds for WebAssembly only.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIBACKENDWEBGPU");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIBACKENDWEBGPU_LIB");

        // Depends only on the essential core modules. The WebGPU bindings (webgpu/webgpu.h) come from the program's
        // WebAssemblySettings.WebGpu, which is on by default.
        PublicDependencies.Add("UiCoreModule");

        // Requests the adapter and device before main() runs, so Initialize() can take the device synchronously.
        WebAssemblySettings.PreJs.Add("Implementation/UiBackendWebGPU.pre.js");
        // Canvas format, GPU waits for readback (with Asyncify or JSPI) and the reason WebGPU is unavailable.
        WebAssemblySettings.JsLibraries.Add("Implementation/UiBackendWebGPU.lib.js");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
