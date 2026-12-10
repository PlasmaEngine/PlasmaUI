// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiBaseDLL.h>

/// \file
/// The window host, renderer and shell plUiApp uses on the platform being built. Apps written against these names
/// build for Windows, Linux and the web from the same source:
///
/// | | Windows | Linux | WebAssembly |
/// |---|---|---|---|
/// | plUiAppWindow | plUiPlatformWin32Window | plUiPlatformLinuxWindow (X11) | plUiPlatformWebCanvas |
/// | plUiAppBackend | plUiBackendDX12 | plUiBackendVulkan | plUiBackendWebGPU |
/// | plUiPlatformShell | native dialogs and Explorer | desktop portal dialogs, xdg-open | browser dialogs, new tabs |

#if PLUI_PLATFORM_WEB
#  include <UiBackendWebGPU/UiBackendWebGPU.h>
#  include <UiPlatformWeb/UiPlatformShell.h>
#  include <UiPlatformWeb/UiPlatformWebCanvas.h>

using plUiAppWindow = plUiPlatformWebCanvas;
using plUiAppBackend = plUiBackendWebGPU;
#elif PLUI_PLATFORM_LINUX
#  include <UiBackendVulkan/UiBackendVulkan.h>
#  include <UiPlatformLinux/UiPlatformShell.h>
#  include <UiPlatformLinux/UiPlatformWindow.h>

using plUiAppWindow = plUiPlatformLinuxWindow;
using plUiAppBackend = plUiBackendVulkan;
#else
#  include <UiBackendDX12/UiBackendDX12.h>
#  include <UiPlatformWin32/UiPlatformShell.h>
#  include <UiPlatformWin32/UiPlatformWindow.h>

using plUiAppWindow = plUiPlatformWin32Window;
using plUiAppBackend = plUiBackendDX12;
#endif
