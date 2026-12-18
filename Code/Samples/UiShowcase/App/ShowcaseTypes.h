// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiBaseDLL.h>

// Names shared by the app and the pages: the tabs, the snapshot overlays, stable widget IDs and the window layout.

/// Names the showcase shows for the modules it runs on, so the labels match the platform.
namespace ShowcasePlatform
{
#if PLUI_PLATFORM_WEB
  constexpr const char* kGraphicsApi = "WebGPU";
  constexpr const char* kBackendBadge = "WEBGPU READY";
  constexpr const char* kBackendModule = "UiBackendWebGPU";
  constexpr const char* kPlatformModule = "UiPlatformWeb";
  constexpr const char* kTagline = "Essential UiCore + swappable WebGPU backend, browser host & FreeType baker.";
  constexpr const char* kHardwareOption = "WebGPU (Hardware)";
  constexpr const char* kSoftwareOption = "WebGPU (Fallback Adapter)";
#elif PLUI_PLATFORM_LINUX
  constexpr const char* kGraphicsApi = "Vulkan";
  constexpr const char* kBackendBadge = "VULKAN READY";
  constexpr const char* kBackendModule = "UiBackendVulkan";
  constexpr const char* kPlatformModule = "UiPlatformLinux";
  constexpr const char* kTagline = "Essential UiCore + swappable Vulkan backend, X11 host & FreeType baker.";
  constexpr const char* kHardwareOption = "Vulkan (Hardware)";
  constexpr const char* kSoftwareOption = "Vulkan (lavapipe Software)";
#else
  constexpr const char* kGraphicsApi = "Direct3D 12";
  constexpr const char* kBackendBadge = "DX12 READY";
  constexpr const char* kBackendModule = "UiBackendDX12";
  constexpr const char* kPlatformModule = "UiPlatformWin32";
  constexpr const char* kTagline = "Essential UiCore + swappable DX12 backend, Win32 host & FreeType baker.";
  constexpr const char* kHardwareOption = "Direct3D 12 (Hardware)";
  constexpr const char* kSoftwareOption = "Direct3D 12 (WARP Software)";
#endif
} // namespace ShowcasePlatform

/// The showcase views in tab order. Keys 1-9 then 0, or --tab with a zero-based index.
enum ShowcaseTab : std::uint32_t
{
  TabStage = 0,
  TabType,
  TabSurface,
  TabMotion,
  TabControls,
  TabData,
  TabText,
  TabWindows,
  TabTools,
  TabStudio,
  TabCount
};

/// Overlays the snapshot mode opens on the Windows page (Sheet and Palette on the Tools page) before it reads the frame back.
enum class ShowcaseOverlay : std::uint8_t
{
  None,
  Menu,
  Context,
  Modal,
  Message,
  Input,
  Confirm,
  Tooltip,
  Sheet,
  Palette,
  Popover, ///< the Controls page's badge details, anchored under a badge
};

/// Stable IDs for widgets that capture the mouse while dragged or hold keyboard focus.
enum ShowcaseWidgetId : std::uint32_t
{
  WidgetNone = 0,
  WidgetDisplaySize = 1,
  WidgetRadius = 2,
  WidgetBorder = 3,
  WidgetShadow = 4,
  WidgetColorField = 5,
  WidgetScrub = 6,
  WidgetEaseP1 = 7,
  WidgetEaseP2 = 8,
  WidgetCtrlOpacity = 9,
  WidgetTouchStick = 10,
  WidgetInputName = 100,
  WidgetInputSearch = 101,
  WidgetInputFormTitle = 102,
};

/// Window-level layout shared by the chrome and every view.
namespace ShowcaseLayout
{
  inline constexpr float kTopBarHeight = 48.0f;
  inline constexpr float kBottomBarHeight = 36.0f;
  inline constexpr float kPageMargin = 56.0f; ///< left and right inset of view content
  inline constexpr std::uint32_t kDefaultWidth = 1280;
  inline constexpr std::uint32_t kDefaultHeight = 800;
} // namespace ShowcaseLayout
