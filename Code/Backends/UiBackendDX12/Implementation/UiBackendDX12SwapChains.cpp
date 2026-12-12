// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>

#include <UiBase/UiMath.h>

using namespace plUiDX12;

plUiResult plUiBackendDX12::Impl::PopulateSwapChainBuffers(SwapChainEntry& entry)
{
  D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = {};
  rtvDesc.Format = kRenderTargetViewFormat;
  rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
  rtvDesc.Texture2D.MipSlice = 0;

  if (entry.m_bOffscreen)
  {
    // The resource is UNORM so it can be read back as raw bytes; the RTV is sRGB so blending is linear.
    const D3D12_HEAP_PROPERTIES defaultHeap = MakeHeapProperties(D3D12_HEAP_TYPE_DEFAULT);
    const D3D12_RESOURCE_DESC texDesc = MakeTexture2DDesc(entry.m_Size.width, entry.m_Size.height, 1, kSwapChainFormat, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);

    D3D12_CLEAR_VALUE clearVal = {};
    clearVal.Format = kRenderTargetViewFormat;

    if (FAILED(m_pDevice->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &texDesc, D3D12_RESOURCE_STATE_COMMON, &clearVal, IID_PPV_ARGS(&entry.m_pBuffers[0]))))
      return PLUI_FAILURE;

    entry.m_BufferStates[0] = D3D12_RESOURCE_STATE_COMMON;
    m_pDevice->CreateRenderTargetView(entry.m_pBuffers[0], &rtvDesc, GetRtvCpuHandle(entry.m_uiRtvIndices[0]));
    entry.m_uiCurrentBufferIndex = 0;
    entry.m_uiLastRenderedBufferIndex = 0;
    return PLUI_SUCCESS;
  }

  for (std::uint32_t i = 0; i < entry.m_uiBufferCount; ++i)
  {
    if (FAILED(entry.m_pDxgiSwapChain->GetBuffer(i, IID_PPV_ARGS(&entry.m_pBuffers[i]))))
      return PLUI_FAILURE;

    entry.m_BufferStates[i] = D3D12_RESOURCE_STATE_PRESENT;
    m_pDevice->CreateRenderTargetView(entry.m_pBuffers[i], &rtvDesc, GetRtvCpuHandle(entry.m_uiRtvIndices[i]));
  }

  entry.m_uiCurrentBufferIndex = entry.m_pDxgiSwapChain->GetCurrentBackBufferIndex();
  entry.m_uiLastRenderedBufferIndex = entry.m_uiCurrentBufferIndex;
  return PLUI_SUCCESS;
}

void plUiBackendDX12::Impl::ReleaseSwapChainBuffers(SwapChainEntry& entry)
{
  for (std::uint32_t i = 0; i < entry.m_uiBufferCount; ++i)
  {
    SafeRelease(entry.m_pBuffers[i]);
  }
}

void plUiBackendDX12::Impl::FreeSwapChainRtvs(SwapChainEntry& entry)
{
  for (std::uint32_t i = 0; i < entry.m_uiBufferCount; ++i)
  {
    FreeRtvIndex(entry.m_uiRtvIndices[i]);
    entry.m_uiRtvIndices[i] = plUiInvalidIndex;
  }
}

plUiSwapChainId plUiBackendDX12::CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync)
{
  if (!m_pImpl->m_bInitialized)
    return plUiInvalidSwapChainId;

  size.width = plUiMath::Max(size.width, 1u);
  size.height = plUiMath::Max(size.height, 1u);

  SwapChainEntry entry;
  entry.m_hWnd = static_cast<HWND>(pNativeWindowHandle);
  entry.m_Size = size;
  entry.m_bVSync = bVSync;
  entry.m_bOffscreen = (pNativeWindowHandle == nullptr);
  entry.m_uiBufferCount = entry.m_bOffscreen ? 1u : kSwapChainBufferCount;

  for (std::uint32_t i = 0; i < entry.m_uiBufferCount; ++i)
  {
    entry.m_uiRtvIndices[i] = m_pImpl->AllocateRtvIndex();
    if (entry.m_uiRtvIndices[i] == plUiInvalidIndex)
    {
      plUiLog::Error("UiBackendDX12: Exhausted RTV descriptor heap ({} slots).", kMaxRtvDescriptors);
      m_pImpl->FreeSwapChainRtvs(entry);
      return plUiInvalidSwapChainId;
    }
  }

  if (!entry.m_bOffscreen)
  {
    DXGI_SWAP_CHAIN_DESC1 scDesc = {};
    scDesc.Width = size.width;
    scDesc.Height = size.height;
    scDesc.Format = kSwapChainFormat;
    scDesc.SampleDesc.Count = 1;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = kSwapChainBufferCount;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

    IDXGISwapChain1* pSc1 = nullptr;
    const HRESULT hr = m_pImpl->m_pFactory->CreateSwapChainForHwnd(m_pImpl->m_pCommandQueue, entry.m_hWnd, &scDesc, nullptr, nullptr, &pSc1);
    if (FAILED(hr))
    {
      plUiLog::Error("UiBackendDX12: CreateSwapChainForHwnd failed (hr=0x{:08X}).", HResultArg(hr));
      m_pImpl->FreeSwapChainRtvs(entry);
      return plUiInvalidSwapChainId;
    }

    // The host owns full-screen handling.
    m_pImpl->m_pFactory->MakeWindowAssociation(entry.m_hWnd, DXGI_MWA_NO_ALT_ENTER);

    const HRESULT hrQuery = pSc1->QueryInterface(IID_PPV_ARGS(&entry.m_pDxgiSwapChain));
    pSc1->Release();
    if (FAILED(hrQuery))
    {
      m_pImpl->FreeSwapChainRtvs(entry);
      return plUiInvalidSwapChainId;
    }
  }

  if (m_pImpl->PopulateSwapChainBuffers(entry).Failed())
  {
    m_pImpl->ReleaseSwapChainBuffers(entry);
    SafeRelease(entry.m_pDxgiSwapChain);
    m_pImpl->FreeSwapChainRtvs(entry);
    return plUiInvalidSwapChainId;
  }

  const plUiSwapChainId uiId = m_pImpl->m_uiNextSwapChainId++;
  m_pImpl->m_SwapChains.insert_or_assign(uiId, entry);
  return uiId;
}

plUiResult plUiBackendDX12::ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size)
{
  if (!m_pImpl->m_bInitialized || m_pImpl->m_uiActiveSwapChain == uiSwapChain)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  size.width = plUiMath::Max(size.width, 1u);
  size.height = plUiMath::Max(size.height, 1u);

  if (pEntry->m_Size == size)
    return PLUI_SUCCESS;

  // Every buffer reference must be gone before DXGI can resize.
  m_pImpl->WaitIdle();
  m_pImpl->ReleaseSwapChainBuffers(*pEntry);

  pEntry->m_Size = size;

  if (!pEntry->m_bOffscreen)
  {
    const HRESULT hr = pEntry->m_pDxgiSwapChain->ResizeBuffers(pEntry->m_uiBufferCount, size.width, size.height, kSwapChainFormat, 0);
    if (FAILED(hr))
    {
      // The entry is left without buffers; BeginSwapChain refuses it until a later resize succeeds.
      plUiLog::Error("UiBackendDX12: ResizeBuffers failed (hr=0x{:08X}).", HResultArg(hr));
      return PLUI_FAILURE;
    }
  }

  return m_pImpl->PopulateSwapChainBuffers(*pEntry);
}

plUiSizeU32 plUiBackendDX12::GetSwapChainSize(plUiSwapChainId uiSwapChain) const
{
  if (!m_pImpl->m_bInitialized)
    return plUiSizeU32(0, 0);

  const SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) != nullptr)
    return pEntry->m_Size;

  return plUiSizeU32(0, 0);
}

void plUiBackendDX12::DestroySwapChain(plUiSwapChainId uiSwapChain)
{
  if (!m_pImpl->m_bInitialized || uiSwapChain == plUiInvalidSwapChainId)
    return;

  if (m_pImpl->m_uiActiveSwapChain == uiSwapChain)
    return;

  SwapChainEntry entry;
  if (!plUiTake(m_pImpl->m_SwapChains, uiSwapChain, entry))
    return;

  m_pImpl->WaitIdle();
  m_pImpl->ReleaseSwapChainBuffers(entry);
  SafeRelease(entry.m_pDxgiSwapChain);
  m_pImpl->FreeSwapChainRtvs(entry);
}

plUiResult plUiBackendDX12::BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor)
{
  if (!m_pImpl->m_bInitialized || m_pImpl->m_uiActiveSwapChain != plUiInvalidSwapChainId)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  const std::uint32_t uiBufIdx = pEntry->m_bOffscreen ? 0 : pEntry->m_pDxgiSwapChain->GetCurrentBackBufferIndex();
  if (pEntry->m_pBuffers[uiBufIdx] == nullptr)
    return PLUI_FAILURE;

  // Advance to the next frame context and wait until the GPU has finished with it.
  m_pImpl->m_uiFrameIndex = (m_pImpl->m_uiFrameIndex + 1) % kFrameCount;
  FrameContext& frame = m_pImpl->m_Frames[m_pImpl->m_uiFrameIndex];
  m_pImpl->WaitForFence(frame.m_uiFenceValue);
  m_pImpl->CollectGarbage();

  // The frame context's last use has finished on the GPU, so its timestamps are readable.
  const std::uint32_t uiQuery = m_pImpl->m_uiFrameIndex * 2;
  if (frame.m_bTimestampsPending && m_pImpl->m_pTimestampMapped != nullptr)
  {
    const std::uint64_t uiBegin = m_pImpl->m_pTimestampMapped[uiQuery];
    const std::uint64_t uiEnd = m_pImpl->m_pTimestampMapped[uiQuery + 1];
    if (uiEnd >= uiBegin)
      m_pImpl->m_fLastGpuFrameMs = static_cast<float>(static_cast<double>(uiEnd - uiBegin) * 1000.0 / static_cast<double>(m_pImpl->m_uiTimestampFrequency));
  }
  frame.m_bTimestampsPending = false;

  frame.m_uiVertexOffset = 0;
  frame.m_uiIndexOffset = 0;

  if (FAILED(frame.m_pAllocator->Reset()))
    return PLUI_FAILURE;

  if (FAILED(m_pImpl->m_pCommandList->Reset(frame.m_pAllocator, nullptr)))
    return PLUI_FAILURE;

  pEntry->m_uiCurrentBufferIndex = uiBufIdx;
  const bool bRecordTimestamps = m_pImpl->m_pTimestampHeap != nullptr && ((m_pImpl->m_uiTimestampFrameCounter++ & (kTimestampSampleStride - 1)) == 0);
  frame.m_bTimestampsActive = bRecordTimestamps;
  if (bRecordTimestamps)
    m_pImpl->m_pCommandList->EndQuery(m_pImpl->m_pTimestampHeap, D3D12_QUERY_TYPE_TIMESTAMP, uiQuery);

  m_pImpl->TransitionResource(m_pImpl->m_pCommandList, pEntry->m_pBuffers[uiBufIdx], pEntry->m_BufferStates[uiBufIdx], D3D12_RESOURCE_STATE_RENDER_TARGET);

  const D3D12_CPU_DESCRIPTOR_HANDLE rtv = m_pImpl->GetRtvCpuHandle(pEntry->m_uiRtvIndices[uiBufIdx]);
  m_pImpl->m_pCommandList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);

  if (bClear)
  {
    const float rgba[4] = {clearColor.r, clearColor.g, clearColor.b, clearColor.a};
    m_pImpl->m_pCommandList->ClearRenderTargetView(rtv, rgba, 0, nullptr);
  }

  m_pImpl->m_uiActiveSwapChain = uiSwapChain;
  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::EndSwapChainAndPresent(plUiSwapChainId uiSwapChain)
{
  if (!m_pImpl->m_bInitialized || m_pImpl->m_uiActiveSwapChain != uiSwapChain)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  const std::uint32_t uiBufIdx = pEntry->m_uiCurrentBufferIndex;
  const D3D12_RESOURCE_STATES endState = pEntry->m_bOffscreen ? D3D12_RESOURCE_STATE_COMMON : D3D12_RESOURCE_STATE_PRESENT;
  m_pImpl->TransitionResource(m_pImpl->m_pCommandList, pEntry->m_pBuffers[uiBufIdx], pEntry->m_BufferStates[uiBufIdx], endState);

  FrameContext& timedFrame = m_pImpl->m_Frames[m_pImpl->m_uiFrameIndex];
  if (timedFrame.m_bTimestampsActive)
  {
    const std::uint32_t uiQuery = m_pImpl->m_uiFrameIndex * 2;
    m_pImpl->m_pCommandList->EndQuery(m_pImpl->m_pTimestampHeap, D3D12_QUERY_TYPE_TIMESTAMP, uiQuery + 1);
    m_pImpl->m_pCommandList->ResolveQueryData(m_pImpl->m_pTimestampHeap, D3D12_QUERY_TYPE_TIMESTAMP, uiQuery, 2, m_pImpl->m_pTimestampReadback, uiQuery * sizeof(std::uint64_t));
    timedFrame.m_bTimestampsActive = false;
    timedFrame.m_bTimestampsPending = true;
  }

  if (FAILED(m_pImpl->m_pCommandList->Close()))
  {
    m_pImpl->m_uiActiveSwapChain = plUiInvalidSwapChainId;
    return PLUI_FAILURE;
  }

  ID3D12CommandList* lists[] = {m_pImpl->m_pCommandList};
  m_pImpl->m_pCommandQueue->ExecuteCommandLists(1, lists);

  pEntry->m_uiLastRenderedBufferIndex = uiBufIdx;
  m_pImpl->m_uiActiveSwapChain = plUiInvalidSwapChainId;

  HRESULT hrPresent = S_OK;
  if (!pEntry->m_bOffscreen)
  {
    hrPresent = pEntry->m_pDxgiSwapChain->Present(pEntry->m_bVSync ? 1 : 0, 0);
  }

  FrameContext& frame = m_pImpl->m_Frames[m_pImpl->m_uiFrameIndex];
  frame.m_uiFenceValue = m_pImpl->SignalQueue();

  return SUCCEEDED(hrPresent) ? PLUI_SUCCESS : PLUI_FAILURE;
}

plUiResult plUiBackendDX12::ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image)
{
  if (!m_pImpl->m_bInitialized)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  // Inside a frame the current buffer is read; outside, the last presented one. Another active swap chain blocks it.
  const bool bInActiveFrame = (m_pImpl->m_uiActiveSwapChain == uiSwapChain);
  if (m_pImpl->m_uiActiveSwapChain != plUiInvalidSwapChainId && !bInActiveFrame)
    return PLUI_FAILURE;

  const std::uint32_t uiBufIdx = bInActiveFrame ? pEntry->m_uiCurrentBufferIndex : pEntry->m_uiLastRenderedBufferIndex;
  ID3D12Resource* pSourceTex = pEntry->m_pBuffers[uiBufIdx];
  if (pSourceTex == nullptr)
    return PLUI_FAILURE;

  const D3D12_RESOURCE_DESC texDesc = pSourceTex->GetDesc();
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
  UINT numRows = 0;
  UINT64 rowSize = 0;
  UINT64 totalBytes = 0;
  m_pImpl->m_pDevice->GetCopyableFootprints(&texDesc, 0, 1, 0, &footprint, &numRows, &rowSize, &totalBytes);

  const D3D12_HEAP_PROPERTIES readbackHeap = MakeHeapProperties(D3D12_HEAP_TYPE_READBACK);
  const D3D12_RESOURCE_DESC bufDesc = MakeBufferDesc(totalBytes);

  ID3D12Resource* pReadback = nullptr;
  if (FAILED(m_pImpl->m_pDevice->CreateCommittedResource(&readbackHeap, D3D12_HEAP_FLAG_NONE, &bufDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&pReadback))))
    return PLUI_FAILURE;

  const D3D12_TEXTURE_COPY_LOCATION srcLoc = MakeSubresourceLocation(pSourceTex, 0);
  const D3D12_TEXTURE_COPY_LOCATION dstLoc = MakeFootprintLocation(pReadback, footprint);

  if (bInActiveFrame)
  {
    // Flush the frame so far, wait for it, then reopen the frame's list so SubmitCanvas and
    // EndSwapChainAndPresent keep working. The upload rings restart because their contents were consumed.
    const D3D12_RESOURCE_STATES prevState = pEntry->m_BufferStates[uiBufIdx];
    m_pImpl->TransitionResource(m_pImpl->m_pCommandList, pSourceTex, pEntry->m_BufferStates[uiBufIdx], D3D12_RESOURCE_STATE_COPY_SOURCE);
    m_pImpl->m_pCommandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
    m_pImpl->TransitionResource(m_pImpl->m_pCommandList, pSourceTex, pEntry->m_BufferStates[uiBufIdx], prevState);

    m_pImpl->m_pCommandList->Close();
    ID3D12CommandList* lists[] = {m_pImpl->m_pCommandList};
    m_pImpl->m_pCommandQueue->ExecuteCommandLists(1, lists);
    const std::uint64_t uiFence = m_pImpl->SignalQueue();
    m_pImpl->WaitForFence(uiFence);
    m_pImpl->CollectGarbage();

    FrameContext& frame = m_pImpl->m_Frames[m_pImpl->m_uiFrameIndex];
    frame.m_uiVertexOffset = 0;
    frame.m_uiIndexOffset = 0;
    frame.m_pAllocator->Reset();
    m_pImpl->m_pCommandList->Reset(frame.m_pAllocator, nullptr);
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = m_pImpl->GetRtvCpuHandle(pEntry->m_uiRtvIndices[uiBufIdx]);
    m_pImpl->m_pCommandList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
  }
  else
  {
    m_pImpl->WaitIdle();
    m_pImpl->m_pUploadAllocator->Reset();
    m_pImpl->m_pUploadCommandList->Reset(m_pImpl->m_pUploadAllocator, nullptr);

    const D3D12_RESOURCE_STATES prevState = pEntry->m_BufferStates[uiBufIdx];
    m_pImpl->TransitionResource(m_pImpl->m_pUploadCommandList, pSourceTex, pEntry->m_BufferStates[uiBufIdx], D3D12_RESOURCE_STATE_COPY_SOURCE);
    m_pImpl->m_pUploadCommandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
    m_pImpl->TransitionResource(m_pImpl->m_pUploadCommandList, pSourceTex, pEntry->m_BufferStates[uiBufIdx], prevState);

    m_pImpl->m_pUploadCommandList->Close();
    ID3D12CommandList* lists[] = {m_pImpl->m_pUploadCommandList};
    m_pImpl->m_pCommandQueue->ExecuteCommandLists(1, lists);
    m_pImpl->m_uiUploadFenceValue = m_pImpl->SignalQueue();
    m_pImpl->WaitForFence(m_pImpl->m_uiUploadFenceValue);
  }

  D3D12_RANGE readRange = {0, static_cast<SIZE_T>(totalBytes)};
  void* pMapped = nullptr;
  if (FAILED(pReadback->Map(0, &readRange, &pMapped)))
  {
    pReadback->Release();
    return PLUI_FAILURE;
  }

  // The swap chain format is 8-bit RGBA, so each row is width * 4 bytes, padded to the footprint pitch on the GPU.
  const std::uint32_t uiWidth = pEntry->m_Size.width;
  const std::uint32_t uiHeight = pEntry->m_Size.height;
  const std::uint32_t uiRowBytes = uiWidth * 4;

  out_image.m_uiWidth = uiWidth;
  out_image.m_uiHeight = uiHeight;
  out_image.m_Pixels.resize(uiRowBytes * uiHeight);

  const std::uint8_t* pSrc = static_cast<const std::uint8_t*>(pMapped) + footprint.Offset;
  std::uint8_t* pDst = out_image.m_Pixels.data();
  for (std::uint32_t y = 0; y < uiHeight; ++y)
  {
    std::memcpy(pDst + static_cast<size_t>(y) * uiRowBytes, pSrc + static_cast<size_t>(y) * footprint.Footprint.RowPitch, uiRowBytes);
  }

  D3D12_RANGE writeRange = {0, 0};
  pReadback->Unmap(0, &writeRange);
  pReadback->Release();
  return PLUI_SUCCESS;
}
