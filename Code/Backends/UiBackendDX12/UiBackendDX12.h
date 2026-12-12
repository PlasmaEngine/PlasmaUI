// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <memory>
#include <UiBackendDX12/UiBackendDX12DLL.h>
#include <UiCore/Rendering/UiRenderBackend.h>

/// \brief Standalone Direct3D 12 implementation of plUiSwapChainBackend with no renderer dependencies.
///
/// Uses only UiCore and Windows system libraries (d3d12, dxgi, d3dcompiler).
/// Renders Plasma UI's SDF rounded-box/border/shadow and 4-tap SDF glyph/outline/shadow
/// shaders in both 2D screen space and 3D world space, supports windowed HWND flip-model swapchains and
/// offscreen GPU render targets (pNativeWindowHandle == nullptr), and falls back to WARP when no hardware
/// D3D12 adapter is available.
class PLUI_BACKEND_DX12_API plUiBackendDX12 final : public plUiSwapChainBackend
{
public:
  plUiBackendDX12();
  ~plUiBackendDX12() override;

  plUiResult Initialize(bool bEnableDebugLayer = false) override;
  void Shutdown() override;
  bool IsInitialized() const override;

  /// Returns true if the backend fell back to the Microsoft Basic Render Driver (WARP).
  bool IsUsingWarpAdapter() const;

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

  /// GPU time in milliseconds of the most recent swap chain pass (BeginSwapChain to EndSwapChainAndPresent, clear
  /// included) that the GPU has finished, from timestamp queries. It trails the CPU by up to three frames. Negative until
  /// a pass has finished, or when the device has no timestamp support.
  float GetLastGpuFrameMs() const;

private:
  struct Impl;
  std::unique_ptr<Impl> m_pImpl;
};
