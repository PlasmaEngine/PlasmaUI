// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBackendNull/UiBackendNullDLL.h>
#include <UiCore/Rendering/UiRenderBackend.h>

/// \brief Zero-GPU reference implementation of plUiSwapChainBackend.
///
/// Serves both as a headless recording backend for automated tests and as a minimal
/// starting template for plugging Plasma UI into a custom engine renderer.
class PLUI_BACKEND_NULL_API plUiBackendNull final : public plUiSwapChainBackend
{
public:
  struct Stats
  {
    std::uint32_t m_uiSubmittedCanvases = 0;
    std::uint32_t m_uiSubmittedBatches = 0;
    std::uint32_t m_uiSubmittedVertices = 0;
    std::uint32_t m_uiSubmittedIndices = 0;
    std::uint32_t m_uiTextureUpdates = 0;
    std::uint32_t m_uiPresentedFrames = 0;
  };

  plUiBackendNull();
  ~plUiBackendNull() override;

  // plUiSwapChainBackend
  plUiResult Initialize(bool bEnableDebugLayer = false) override;
  void Shutdown() override;
  bool IsInitialized() const override { return m_bInitialized; }

  plUiSwapChainId CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync = true) override;
  plUiResult ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size) override;
  plUiSizeU32 GetSwapChainSize(plUiSwapChainId uiSwapChain) const override;
  void DestroySwapChain(plUiSwapChainId uiSwapChain) override;

  plUiResult BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor = plUiColor::Black()) override;
  plUiResult EndSwapChainAndPresent(plUiSwapChainId uiSwapChain) override;
  void WaitIdle() override {}

  // plUiDrawBackend
  plUiTextureId CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData = {}) override;
  void UpdateTexture(plUiTextureId uiTextureId, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch) override;
  void DestroyTexture(plUiTextureId uiTextureId) override;
  void SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams) override;

  const Stats& GetStats() const { return m_Stats; }
  void ResetStats() { m_Stats = {}; }
  std::uint32_t GetLiveTextureCount() const { return m_Textures.size(); }
  std::uint32_t GetLiveSwapChainCount() const { return m_SwapChains.size(); }

private:
  bool m_bInitialized = false;
  plUiTextureId m_uiNextTextureId = 1;
  plUiSwapChainId m_uiNextSwapChainId = 1;
  plUiHashMap<plUiTextureId, plUiTextureDesc> m_Textures;
  plUiHashMap<plUiSwapChainId, plUiSizeU32> m_SwapChains;
  Stats m_Stats;
};
