// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>

#include <UiBase/UiMath.h>

using namespace plUiDX12;

// Small D3D12 struct builders shared by the implementation files

DXGI_FORMAT plUiDX12::ToDxgiFormat(plUiTextureFormat format)
{
  switch (format)
  {
    case plUiTextureFormat::RGBA8_UNORM_SRGB:
      return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case plUiTextureFormat::RGBA8_UNORM:
      return DXGI_FORMAT_R8G8B8A8_UNORM;
    case plUiTextureFormat::R8_UNORM:
      return DXGI_FORMAT_R8_UNORM;
    default:
      return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
  }
}

std::uint32_t plUiDX12::GetBytesPerPixel(plUiTextureFormat format)
{
  return (format == plUiTextureFormat::R8_UNORM) ? 1u : 4u;
}

D3D12_RESOURCE_DESC plUiDX12::MakeBufferDesc(std::uint64_t uiSizeBytes)
{
  D3D12_RESOURCE_DESC desc = {};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  desc.Width = uiSizeBytes;
  desc.Height = 1;
  desc.DepthOrArraySize = 1;
  desc.MipLevels = 1;
  desc.Format = DXGI_FORMAT_UNKNOWN;
  desc.SampleDesc.Count = 1;
  desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  return desc;
}

D3D12_RESOURCE_DESC plUiDX12::MakeTexture2DDesc(std::uint32_t uiWidth, std::uint32_t uiHeight, std::uint32_t uiMipLevels, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags)
{
  D3D12_RESOURCE_DESC desc = {};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = uiWidth;
  desc.Height = uiHeight;
  desc.DepthOrArraySize = 1;
  desc.MipLevels = static_cast<UINT16>(uiMipLevels);
  desc.Format = format;
  desc.SampleDesc.Count = 1;
  desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
  desc.Flags = flags;
  return desc;
}

D3D12_HEAP_PROPERTIES plUiDX12::MakeHeapProperties(D3D12_HEAP_TYPE type)
{
  D3D12_HEAP_PROPERTIES props = {};
  props.Type = type;
  return props;
}

D3D12_TEXTURE_COPY_LOCATION plUiDX12::MakeSubresourceLocation(ID3D12Resource* pResource, std::uint32_t uiSubresource)
{
  D3D12_TEXTURE_COPY_LOCATION loc = {};
  loc.pResource = pResource;
  loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  loc.SubresourceIndex = uiSubresource;
  return loc;
}

D3D12_TEXTURE_COPY_LOCATION plUiDX12::MakeFootprintLocation(ID3D12Resource* pResource, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& footprint)
{
  D3D12_TEXTURE_COPY_LOCATION loc = {};
  loc.pResource = pResource;
  loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  loc.PlacedFootprint = footprint;
  return loc;
}

// Descriptors

D3D12_CPU_DESCRIPTOR_HANDLE plUiBackendDX12::Impl::GetSrvCpuHandle(std::uint32_t uiIndex) const
{
  D3D12_CPU_DESCRIPTOR_HANDLE h = m_pSrvHeap->GetCPUDescriptorHandleForHeapStart();
  h.ptr += static_cast<SIZE_T>(uiIndex) * m_uiSrvDescriptorSize;
  return h;
}

D3D12_GPU_DESCRIPTOR_HANDLE plUiBackendDX12::Impl::GetSrvGpuHandle(std::uint32_t uiIndex) const
{
  D3D12_GPU_DESCRIPTOR_HANDLE h = m_SrvHeapGpuStart;
  h.ptr += static_cast<UINT64>(uiIndex) * m_uiSrvDescriptorSize;
  return h;
}

D3D12_CPU_DESCRIPTOR_HANDLE plUiBackendDX12::Impl::GetSamplerCpuHandle(std::uint32_t uiIndex) const
{
  D3D12_CPU_DESCRIPTOR_HANDLE h = m_pSamplerHeap->GetCPUDescriptorHandleForHeapStart();
  h.ptr += static_cast<SIZE_T>(uiIndex) * m_uiSamplerDescriptorSize;
  return h;
}

D3D12_GPU_DESCRIPTOR_HANDLE plUiBackendDX12::Impl::GetSamplerGpuHandle(std::uint32_t uiIndex) const
{
  D3D12_GPU_DESCRIPTOR_HANDLE h = m_SamplerHeapGpuStart;
  h.ptr += static_cast<UINT64>(uiIndex) * m_uiSamplerDescriptorSize;
  return h;
}

D3D12_CPU_DESCRIPTOR_HANDLE plUiBackendDX12::Impl::GetRtvCpuHandle(std::uint32_t uiIndex) const
{
  D3D12_CPU_DESCRIPTOR_HANDLE h = m_pRtvHeap->GetCPUDescriptorHandleForHeapStart();
  h.ptr += static_cast<SIZE_T>(uiIndex) * m_uiRtvDescriptorSize;
  return h;
}

std::uint32_t plUiBackendDX12::Impl::AllocateSrvIndex()
{
  if (!m_FreeSrvIndices.empty())
  {
    const std::uint32_t uiIdx = m_FreeSrvIndices.back();
    m_FreeSrvIndices.pop_back();
    return uiIdx;
  }

  if (m_uiNextSrvIndex >= kMaxSrvDescriptors)
    return 0;

  return m_uiNextSrvIndex++;
}

std::uint32_t plUiBackendDX12::Impl::AllocateRtvIndex()
{
  if (!m_FreeRtvIndices.empty())
  {
    const std::uint32_t uiIdx = m_FreeRtvIndices.back();
    m_FreeRtvIndices.pop_back();
    return uiIdx;
  }

  if (m_uiNextRtvIndex >= kMaxRtvDescriptors)
    return plUiInvalidIndex;

  return m_uiNextRtvIndex++;
}

void plUiBackendDX12::Impl::FreeRtvIndex(std::uint32_t uiIdx)
{
  if (uiIdx != plUiInvalidIndex)
    m_FreeRtvIndices.push_back(uiIdx);
}

// Synchronisation and deferred release

void plUiBackendDX12::Impl::WaitForFence(std::uint64_t uiFenceValue)
{
  if (m_pFence == nullptr || uiFenceValue == 0)
    return;

  if (m_pFence->GetCompletedValue() >= uiFenceValue)
    return;

  // Without a completion event the wait would never return, so give up instead (the device is likely lost).
  if (FAILED(m_pFence->SetEventOnCompletion(uiFenceValue, m_hFenceEvent)))
  {
    plUiLog::Error("UiBackendDX12: SetEventOnCompletion failed for fence value {}.", uiFenceValue);
    return;
  }

  ::WaitForSingleObject(m_hFenceEvent, INFINITE);
}

std::uint64_t plUiBackendDX12::Impl::SignalQueue()
{
  const std::uint64_t uiValue = m_uiNextFenceValue++;
  m_pCommandQueue->Signal(m_pFence, uiValue);
  return uiValue;
}

void plUiBackendDX12::Impl::WaitIdle()
{
  if (m_pCommandQueue == nullptr || m_pFence == nullptr)
    return;

  const std::uint64_t uiValue = SignalQueue();
  WaitForFence(uiValue);
  CollectGarbage();
}

void plUiBackendDX12::Impl::CollectGarbage()
{
  if (m_pFence == nullptr)
    return;

  const std::uint64_t uiCompleted = m_pFence->GetCompletedValue();

  for (std::uint32_t i = m_DeferredReleases.size(); i > 0; --i)
  {
    const std::uint32_t uiIdx = i - 1;
    if (m_DeferredReleases[uiIdx].m_uiFenceValue <= uiCompleted)
    {
      if (m_DeferredReleases[uiIdx].m_pObject != nullptr)
        m_DeferredReleases[uiIdx].m_pObject->Release();
      plUiRemoveAtSwap(m_DeferredReleases, uiIdx);
    }
  }

  for (std::uint32_t i = m_DeferredSrvFrees.size(); i > 0; --i)
  {
    const std::uint32_t uiIdx = i - 1;
    if (m_DeferredSrvFrees[uiIdx].m_uiFenceValue <= uiCompleted)
    {
      m_FreeSrvIndices.push_back(m_DeferredSrvFrees[uiIdx].m_uiDescriptorIndex);
      plUiRemoveAtSwap(m_DeferredSrvFrees, uiIdx);
    }
  }
}

void plUiBackendDX12::Impl::DeferRelease(IUnknown* pObj, std::uint64_t uiFenceValue)
{
  if (pObj == nullptr)
    return;

  m_DeferredReleases.push_back({pObj, uiFenceValue});
}

void plUiBackendDX12::Impl::TransitionResource(ID3D12GraphicsCommandList* pCmdList, ID3D12Resource* pResource, D3D12_RESOURCE_STATES& inout_state, D3D12_RESOURCE_STATES newState)
{
  if (pResource == nullptr || inout_state == newState)
    return;

  D3D12_RESOURCE_BARRIER barrier = {};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
  barrier.Transition.pResource = pResource;
  barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  barrier.Transition.StateBefore = inout_state;
  barrier.Transition.StateAfter = newState;
  pCmdList->ResourceBarrier(1, &barrier);
  inout_state = newState;
}

// Upload memory

ID3D12Resource* plUiBackendDX12::Impl::CreateUploadBuffer(std::uint64_t uiSizeBytes, std::uint8_t** out_pMapped)
{
  const D3D12_HEAP_PROPERTIES heapProps = MakeHeapProperties(D3D12_HEAP_TYPE_UPLOAD);
  const D3D12_RESOURCE_DESC desc = MakeBufferDesc(plUiMath::Max<std::uint64_t>(uiSizeBytes, 256));

  ID3D12Resource* pBuffer = nullptr;
  if (FAILED(m_pDevice->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&pBuffer))))
    return nullptr;

  if (out_pMapped != nullptr)
  {
    D3D12_RANGE readRange = {0, 0};
    void* pData = nullptr;
    if (FAILED(pBuffer->Map(0, &readRange, &pData)))
    {
      pBuffer->Release();
      return nullptr;
    }
    *out_pMapped = static_cast<std::uint8_t*>(pData);
  }

  return pBuffer;
}

plUiResult plUiBackendDX12::Impl::GrowUploadRing(ID3D12Resource*& ref_pBuffer, std::uint8_t*& ref_pMapped, std::uint64_t& ref_uiCapacity, std::uint64_t& ref_uiOffset, std::uint64_t uiBytes, std::uint64_t uiInitialBytes)
{
  if (ref_uiOffset + uiBytes <= ref_uiCapacity)
    return PLUI_SUCCESS;

  const std::uint64_t uiNewCapacity = plUiMath::Max(ref_uiCapacity * 2, AlignUp(uiBytes + uiInitialBytes, 65536));
  std::uint8_t* pNewMapped = nullptr;
  ID3D12Resource* pNewBuffer = CreateUploadBuffer(uiNewCapacity, &pNewMapped);
  if (pNewBuffer == nullptr)
    return PLUI_FAILURE;

  // Commands recorded earlier this frame may still read the old buffer, so it lives until this frame's fence.
  if (ref_pBuffer != nullptr)
  {
    ref_pBuffer->Unmap(0, nullptr);
    DeferRelease(ref_pBuffer, m_uiNextFenceValue);
  }

  ref_pBuffer = pNewBuffer;
  ref_pMapped = pNewMapped;
  ref_uiCapacity = uiNewCapacity;
  ref_uiOffset = 0;
  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::Impl::EnsureFrameUploadSpace(FrameContext& frame, std::uint64_t uiVertexBytes, std::uint64_t uiIndexBytes)
{
  if (GrowUploadRing(frame.m_pVertexBuffer, frame.m_pVertexMapped, frame.m_uiVertexCapacity, frame.m_uiVertexOffset, uiVertexBytes, kInitialVertexBufferBytes).Failed())
    return PLUI_FAILURE;

  return GrowUploadRing(frame.m_pIndexBuffer, frame.m_pIndexMapped, frame.m_uiIndexCapacity, frame.m_uiIndexOffset, uiIndexBytes, kInitialIndexBufferBytes);
}

ID3D12GraphicsCommandList* plUiBackendDX12::Impl::BeginUpload()
{
  if (m_uiActiveSwapChain != plUiInvalidSwapChainId)
    return m_pCommandList;

  WaitForFence(m_uiUploadFenceValue);
  m_pUploadAllocator->Reset();
  m_pUploadCommandList->Reset(m_pUploadAllocator, nullptr);
  return m_pUploadCommandList;
}

void plUiBackendDX12::Impl::EndUpload(ID3D12Resource* pStaging)
{
  if (m_uiActiveSwapChain != plUiInvalidSwapChainId)
  {
    // Recorded on the frame's list: the staging buffer lives until that frame's fence.
    DeferRelease(pStaging, m_uiNextFenceValue);
    return;
  }

  m_pUploadCommandList->Close();
  ID3D12CommandList* lists[] = {m_pUploadCommandList};
  m_pCommandQueue->ExecuteCommandLists(1, lists);
  m_uiUploadFenceValue = SignalQueue();
  DeferRelease(pStaging, m_uiUploadFenceValue);
}
