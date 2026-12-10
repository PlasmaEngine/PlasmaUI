// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Rendering/UiRenderBackend.h>

/// \file
/// The renderer conformance cases every plUiSwapChainBackend must pass. Each case takes an initialised backend and
/// checks the pixels it reads back; UiBackendDX12Test.cpp and UiBackendVulkanTest.cpp run them against their backend.

namespace plUiBackendConformance
{
  void DarkThemeSrgbRoundTrip(plUiSwapChainBackend& ref_backend);
  void SdfRoundedBoxBorderAndShadow(plUiSwapChainBackend& ref_backend);
  void ProceduralDotGrid(plUiSwapChainBackend& ref_backend);
  void TextureCreateAndUpdateSubRect(plUiSwapChainBackend& ref_backend);
  void TextureUpdateBetweenCanvases(plUiSwapChainBackend& ref_backend);
  void TextureFormatsAndMips(plUiSwapChainBackend& ref_backend);
  void SdfTextRendering(plUiSwapChainBackend& ref_backend);
  void VectorPathDonut(plUiSwapChainBackend& ref_backend);
  void ViewportAndScissorClipping(plUiSwapChainBackend& ref_backend);
  void WorldSpaceProjectionAndClip(plUiSwapChainBackend& ref_backend);
  void BufferGrowthAndDrawListReplay(plUiSwapChainBackend& ref_backend);
  void ManyFramesAndClearOnly(plUiSwapChainBackend& ref_backend);

  /// Draws into a window swap chain, reads it back mid-frame, resizes it and draws again. resizeWindow is called
  /// before ResizeSwapChain() for hosts whose swap chain follows the window's own size.
  void WindowSwapChainLifecycle(plUiSwapChainBackend& ref_backend, void* pNativeWindow, plUiFunction<void(plUiSizeU32)> resizeWindow);
} // namespace plUiBackendConformance

/// Defines a test in group that initialises a BackendType, runs plUiBackendConformance::name on it and shuts it down.
/// check(backend) runs before the shutdown, for backend-specific checks such as validation errors.
#define PLUI_BACKEND_CONFORMANCE_TEST(group, BackendType, bDebugLayer, check, name) \
  PLUI_CREATE_SIMPLE_TEST(group, name)                                               \
  {                                                                                \
    BackendType backend;                                                           \
    if (!PLUI_TEST_BOOL(backend.Initialize(bDebugLayer).Succeeded()))                \
      return;                                                                      \
    plUiBackendConformance::name(backend);                                         \
    check(backend);                                                                \
    backend.Shutdown();                                                            \
  }
