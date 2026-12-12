// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiString.h>
#include <memory>
#include <UiBackendVulkan/UiBackendVulkanDLL.h>
#include <UiCore/Rendering/UiRenderBackend.h>

/// \brief Vulkan implementation of plUiSwapChainBackend, the renderer of Linux builds.
///
/// Uses only UiCore and the system Vulkan loader (Vulkan 1.1). It draws with the same SDF shape and SDF
/// text shaders as plUiBackendDX12, compiled to SPIR-V, in 2D screen space and 3D world space, blends in linear light
/// on sRGB targets and clips batches with scissor rects.
///
/// CreateSwapChain() takes a pointer to a plUiNativeWindow (an X11 window through XCB) as the native handle. A null
/// handle creates an offscreen render target, which ReadbackSwapChain() can read at any time; a window's image can
/// be read back while its frame is open, before EndSwapChainAndPresent().
///
/// The device is the first discrete GPU, then integrated, virtual and software (lavapipe) ones, and any driver that
/// reports Vulkan conformance comes before those that do not (Dozen in WSL2 falls back behind lavapipe). The environment
/// variable PLUI_VULKAN_DEVICE picks the first device whose name contains its value instead, for example
/// "llvmpipe" to test on the software rasteriser. Initialize(true) enables the Khronos validation layer when it is
/// installed and logs its messages.
class PLUI_BACKEND_VULKAN_API plUiBackendVulkan final : public plUiSwapChainBackend
{
public:
  plUiBackendVulkan();
  ~plUiBackendVulkan() override;

  plUiResult Initialize(bool bEnableDebugLayer = false) override;
  void Shutdown() override;
  bool IsInitialized() const override;

  /// The device name and driver, such as "AMD Radeon RX 7800 XT (RADV)" or "llvmpipe (LLVM 18.1.3, 256 bits)".
  /// Empty before Initialize().
  const plUiString& GetAdapterDescription() const;

  /// Whether the device is a CPU rasteriser such as lavapipe.
  bool IsUsingSoftwareAdapter() const;

  /// How many errors the validation layer reported since Initialize(). Always 0 without Initialize(true) or when the
  /// layer is not installed.
  std::uint32_t GetValidationErrorCount() const;

  /// Whether Initialize(true) found and enabled the validation layer.
  bool IsValidationEnabled() const;

  plUiTextureId CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData = {}) override;
  void UpdateTexture(plUiTextureId uiTextureId, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch) override;
  void DestroyTexture(plUiTextureId uiTextureId) override;

  plUiSwapChainId CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync = true) override;
  plUiResult ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size) override;
  plUiSizeU32 GetSwapChainSize(plUiSwapChainId uiSwapChain) const override;
  void DestroySwapChain(plUiSwapChainId uiSwapChain) override;

  plUiResult BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor = plUiColor::Black()) override;
  void SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams) override;
  plUiResult EndSwapChainAndPresent(plUiSwapChainId uiSwapChain) override;

  plUiResult ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image) override;
  void WaitIdle() override;

  struct Impl;

private:
  std::unique_ptr<Impl> m_pImpl;
};
