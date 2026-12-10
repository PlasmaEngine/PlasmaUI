// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendTest/UiBackendTestPCH.h>
#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_LINUX

#  include <UiBackendTest/UiBackendConformance.h>
#  include <UiBackendVulkan/UiBackendVulkan.h>
#  include <UiBase/UiLog.h>

#  include <cstdlib>
#  include <xcb/xcb.h>

namespace
{
  /// The Vulkan cases run with the Khronos validation layer when it is installed, and fail on any message it reports.
  void CheckNoValidationErrors(plUiBackendVulkan& ref_backend)
  {
    if (ref_backend.IsValidationEnabled())
    {
      PLUI_TEST_INT(ref_backend.GetValidationErrorCount(), 0);
    }
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST_GROUP(UiBackendVulkan);

PLUI_CREATE_SIMPLE_TEST(UiBackendVulkan, Device)
{
  plUiBackendVulkan backend;
  if (!PLUI_TEST_BOOL(backend.Initialize(true).Succeeded()))
    return;

  PLUI_TEST_BOOL(backend.IsInitialized());
  PLUI_TEST_BOOL(!backend.GetAdapterDescription().empty());
  plUiLog::Success("Vulkan device: {0}{1}, validation {2}", backend.GetAdapterDescription(), backend.IsUsingSoftwareAdapter() ? " (software)" : "", backend.IsValidationEnabled() ? "on" : "not installed");

  backend.Shutdown();
  PLUI_TEST_BOOL(!backend.IsInitialized());
}

#  define PLUI_VULKAN_TEST(name) PLUI_BACKEND_CONFORMANCE_TEST(UiBackendVulkan, plUiBackendVulkan, true, CheckNoValidationErrors, name)

PLUI_VULKAN_TEST(DarkThemeSrgbRoundTrip)
PLUI_VULKAN_TEST(SdfRoundedBoxBorderAndShadow)
PLUI_VULKAN_TEST(ProceduralDotGrid)
PLUI_VULKAN_TEST(TextureCreateAndUpdateSubRect)
PLUI_VULKAN_TEST(TextureUpdateBetweenCanvases)
PLUI_VULKAN_TEST(TextureFormatsAndMips)
PLUI_VULKAN_TEST(SdfTextRendering)
PLUI_VULKAN_TEST(VectorPathDonut)
PLUI_VULKAN_TEST(ViewportAndScissorClipping)
PLUI_VULKAN_TEST(WorldSpaceProjectionAndClip)
PLUI_VULKAN_TEST(BufferGrowthAndDrawListReplay)
PLUI_VULKAN_TEST(ManyFramesAndClearOnly)

PLUI_CREATE_SIMPLE_TEST(UiBackendVulkan, XcbWindowSwapChainLifecycle)
{
  const char* szDisplay = std::getenv("DISPLAY");
  if (szDisplay == nullptr || szDisplay[0] == '\0')
  {
    plUiLog::Warning("DISPLAY is not set: skipping the X11 swap chain test.");
    return;
  }

  int iScreen = 0;
  xcb_connection_t* pConnection = xcb_connect(nullptr, &iScreen);
  if (!PLUI_TEST_BOOL(xcb_connection_has_error(pConnection) == 0))
  {
    xcb_disconnect(pConnection);
    return;
  }

  xcb_screen_iterator_t screenIt = xcb_setup_roots_iterator(xcb_get_setup(pConnection));
  for (int i = 0; i < iScreen; ++i)
    xcb_screen_next(&screenIt);

  const xcb_window_t window = xcb_generate_id(pConnection);
  // Override-redirect keeps the window manager out of the way, so the X server applies resizes straight away.
  const std::uint32_t windowValues[2] = {1, XCB_EVENT_MASK_STRUCTURE_NOTIFY};
  xcb_create_window(pConnection, XCB_COPY_FROM_PARENT, window, screenIt.data->root, 0, 0, 160, 120, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
    screenIt.data->root_visual, XCB_CW_OVERRIDE_REDIRECT | XCB_CW_EVENT_MASK, windowValues);
  xcb_map_window(pConnection, window);
  xcb_flush(pConnection);

  // A geometry round trip makes sure the server has applied the new size before Vulkan queries the surface.
  auto resizeWindow = [&](plUiSizeU32 size)
  {
    const std::uint32_t values[2] = {size.width, size.height};
    xcb_configure_window(pConnection, window, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, values);
    free(xcb_get_geometry_reply(pConnection, xcb_get_geometry(pConnection, window), nullptr));
  };
  resizeWindow(plUiSizeU32(160, 120));

  plUiNativeWindow nativeWindow;
  nativeWindow.m_Kind = plUiNativeWindow::Kind::Xcb;
  nativeWindow.m_pDisplay = pConnection;
  nativeWindow.m_uiWindow = window;

  plUiBackendVulkan backend;
  if (PLUI_TEST_BOOL(backend.Initialize(true).Succeeded()))
  {
    plUiBackendConformance::WindowSwapChainLifecycle(backend, &nativeWindow, resizeWindow);
    CheckNoValidationErrors(backend);
    backend.Shutdown();
  }

  xcb_destroy_window(pConnection, window);
  xcb_disconnect(pConnection);
}

#endif
