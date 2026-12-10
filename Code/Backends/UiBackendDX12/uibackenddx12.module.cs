// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class UiBackendDX12Module : ModuleRules
{
    public UiBackendDX12Module(BuildContext context) : base(context)
    {
        Type = ModuleType.Runtime;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        PCHUsage = PCHUsage.UseExplicitOrShared;
        SharedPCHHeaderFile = "UiBackendDX12PCH.h";

        if (context.Platform != TargetPlatform.Windows || context.Architecture == TargetArchitecture.X86)
        {
            Enabled = false;
            DisabledReason = "The standalone DirectX 12 UI backend is Windows x64/ARM64 only.";
            return;
        }

        PublicIncludePaths.Add("..");

        PublicDefinitions.Add("BUILDSYSTEM_HAS_UIBACKENDDX12");
        PrivateDefinitions.Add("BUILDSYSTEM_BUILDING_UIBACKENDDX12_LIB");

        // Standalone D3D12 backend depends only on UiCore and Windows SDK system libraries.
        PublicDependencies.Add("UiCoreModule");

        PublicSystemLibraries.Add("d3d12");
        PublicSystemLibraries.Add("dxgi");
        PublicSystemLibraries.Add("d3dcompiler");

        CStandard = CStandard.C17;
        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
