// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendVulkanModule : ModuleRules
{
    public UiBackendVulkanModule(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.NoPCHs;

        if (context.Platform != TargetPlatform.Linux)
        {
            Enabled = false;
            DisabledReason = "The Vulkan UI backend is the Linux renderer; Windows uses DirectX 12 and the browser WebGPU.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIBACKENDVULKAN");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIBACKENDVULKAN_LIB");

        // Depends only on the essential core modules and the system Vulkan loader (libvulkan-dev). Window surfaces
        // come from XCB (libxcb1-dev); the shaders are precompiled SPIR-V (Implementation/Shaders).
        PublicDependencies.Add("UiCoreModule");

        PrivateDefinitions.Add("VK_USE_PLATFORM_XCB_KHR");
        PublicSystemLibraries.Add("vulkan");
        PublicSystemLibraries.Add("xcb");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        // Vulkan structs are zero-initialised with "= {sType}", which names only their first field.
        AdditionalCompilerFlags.Add("-Wno-missing-field-initializers");
        TreatWarningsAsErrors = false;
    }
}
