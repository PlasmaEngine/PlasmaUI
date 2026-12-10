// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendNull/UiBackendNull.h>

plUiBackendNull::plUiBackendNull() = default;
plUiBackendNull::~plUiBackendNull()
{
  Shutdown();
}

plUiResult plUiBackendNull::Initialize(bool bEnableDebugLayer)
{
  PLUI_IGNORE_UNUSED(bEnableDebugLayer);
  m_bInitialized = true;
  return PLUI_SUCCESS;
}

void plUiBackendNull::Shutdown()
{
  m_Textures.clear();
  m_SwapChains.clear();
  m_bInitialized = false;
}

plUiSwapChainId plUiBackendNull::CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync)
{
  PLUI_IGNORE_UNUSED(pNativeWindowHandle);
  PLUI_IGNORE_UNUSED(bVSync);

  if (!m_bInitialized || size.width == 0 || size.height == 0)
    return plUiInvalidSwapChainId;

  const plUiSwapChainId uiId = m_uiNextSwapChainId++;
  m_SwapChains.insert_or_assign(uiId, size);
  return uiId;
}

plUiResult plUiBackendNull::ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size)
{
  if (size.width == 0 || size.height == 0)
    return PLUI_FAILURE;

  plUiSizeU32* pSize = plUiFind(m_SwapChains, uiSwapChain);
  if (pSize == nullptr)
    return PLUI_FAILURE;

  *pSize = size;
  return PLUI_SUCCESS;
}

plUiSizeU32 plUiBackendNull::GetSwapChainSize(plUiSwapChainId uiSwapChain) const
{
  const plUiSizeU32* pSize = plUiFind(m_SwapChains, uiSwapChain);
  return pSize != nullptr ? *pSize : plUiSizeU32(0, 0);
}

void plUiBackendNull::DestroySwapChain(plUiSwapChainId uiSwapChain)
{
  m_SwapChains.erase(uiSwapChain);
}

plUiResult plUiBackendNull::BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor)
{
  PLUI_IGNORE_UNUSED(bClear);
  PLUI_IGNORE_UNUSED(clearColor);
  return m_SwapChains.contains(uiSwapChain) ? PLUI_SUCCESS : PLUI_FAILURE;
}

plUiResult plUiBackendNull::EndSwapChainAndPresent(plUiSwapChainId uiSwapChain)
{
  if (!m_SwapChains.contains(uiSwapChain))
    return PLUI_FAILURE;

  ++m_Stats.m_uiPresentedFrames;
  return PLUI_SUCCESS;
}

plUiTextureId plUiBackendNull::CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData)
{
  PLUI_IGNORE_UNUSED(initialData);

  if (!m_bInitialized || desc.m_uiWidth == 0 || desc.m_uiHeight == 0)
    return plUiInvalidTextureId;

  const plUiTextureId uiId = m_uiNextTextureId++;
  m_Textures.insert_or_assign(uiId, desc);
  return uiId;
}

void plUiBackendNull::UpdateTexture(plUiTextureId uiTexture, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch)
{
  PLUI_IGNORE_UNUSED(rect);
  PLUI_IGNORE_UNUSED(data);
  PLUI_IGNORE_UNUSED(uiRowPitch);

  if (m_Textures.contains(uiTexture))
    ++m_Stats.m_uiTextureUpdates;
}

void plUiBackendNull::DestroyTexture(plUiTextureId uiTexture)
{
  m_Textures.erase(uiTexture);
}

void plUiBackendNull::SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams)
{
  PLUI_IGNORE_UNUSED(viewParams);

  ++m_Stats.m_uiSubmittedCanvases;
  m_Stats.m_uiSubmittedBatches += drawData.m_Batches.size();
  m_Stats.m_uiSubmittedVertices += drawData.m_Vertices.size();
  m_Stats.m_uiSubmittedIndices += drawData.m_Indices.size();
}
