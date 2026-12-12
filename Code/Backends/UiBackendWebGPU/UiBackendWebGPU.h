// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiString.h>
#include <memory>
#include <UiBackendWebGPU/UiBackendWebGPUDLL.h>
#include <UiCore/Rendering/UiRenderBackend.h>

/// \brief WebGPU implementation of plUiSwapChainBackend for programs that run in the browser.
///
/// Uses only UiCore and the browser's WebGPU through webgpu.h (Dawn's emdawnwebgpu bindings). It draws with
/// the same SDF shape and SDF text shaders as plUiBackendDX12, ported to WGSL, in 2D screen space and 3D world space,
/// blends in linear light on an sRGB view of the target and clips batches with scissor rects.
///
/// The browser creates WebGPU devices asynchronously, so the module's pre-JS requests the adapter and device before
/// main() runs; Initialize() then takes that device and fails when the browser has no WebGPU.
///
/// CreateSwapChain() takes the CSS selector of a canvas as the native handle, for example "#canvas", and presents to
/// it whenever the program returns to the browser. A null handle creates an offscreen render target.
///
/// ReadbackSwapChain() and WaitIdle() wait for the GPU, which the browser only allows when the program is linked with
/// Asyncify or JSPI (WebAssemblySettings.Async). Without it they return at once and readback fails.
class PLUI_BACKEND_WEBGPU_API plUiBackendWebGPU final : public plUiSwapChainBackend
{
public:
  plUiBackendWebGPU();
  ~plUiBackendWebGPU() override;

  plUiResult Initialize(bool bEnableDebugLayer = false) override;
  void Shutdown() override;
  bool IsInitialized() const override;

  /// The adapter the browser picked, such as "NVIDIA, ampere" or "Google, SwiftShader". Empty before Initialize().
  const plUiString& GetAdapterDescription() const;

  /// Whether the browser hands out a software adapter (SwiftShader or WARP).
  bool IsUsingSoftwareAdapter() const;

  /// Whether this program can wait for the GPU, so ReadbackSwapChain() and WaitIdle() work.
  static bool CanWaitForGpu();

  /// Why the browser gave no device, when Initialize() failed for that reason. Empty otherwise.
  static plUiString GetUnavailableReason();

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

private:
  struct Impl;
  std::unique_ptr<Impl> m_pImpl;
};
