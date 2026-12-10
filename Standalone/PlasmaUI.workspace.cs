// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class PlasmaUIWorkspace : WorkspaceRules
{
    public PlasmaUIWorkspace(BuildContext context) : base(context)
    {
        // Essential core + reusable widgets + replaceable backends/platform/font + showcase + test suites
        TargetNames.Add("UiBase");
        TargetNames.Add("UiCore");
        TargetNames.Add("UiWidgets");
        TargetNames.Add("UiBackendDX12");
        TargetNames.Add("UiBackendNull");
        TargetNames.Add("UiBackendWebGPU");
        TargetNames.Add("UiBackendVulkan");
        TargetNames.Add("UiPlatformWin32");
        TargetNames.Add("UiPlatformWeb");
        TargetNames.Add("UiPlatformLinux");
        TargetNames.Add("UiFontFreeType");
        TargetNames.Add("UiApp");
        TargetNames.Add("UiShowcase");
        TargetNames.Add("UiBench");
        TargetNames.Add("UiBaseTest");
        TargetNames.Add("UiCoreTest");
        TargetNames.Add("UiBackendTest");
        TargetNames.Add("UiWidgetsTest");
        TargetNames.Add("UiFuzzTest");
        TargetNames.Add("UiAppTest");
    }
}
