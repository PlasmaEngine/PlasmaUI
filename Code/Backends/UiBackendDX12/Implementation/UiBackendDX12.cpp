// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>
#include <UiBase/UiFile.h>
#include <UiBase/UiString.h>

using namespace plUiDX12;

plUiResult plUiBackendDX12::Impl::CreateDevice(bool bEnableDebugLayer)
{
  UINT dxgiFactoryFlags = 0;
  if (bEnableDebugLayer)
  {
    ID3D12Debug* pDebug = nullptr;
    if (SUCCEEDED(::D3D12GetDebugInterface(IID_PPV_ARGS(&pDebug))))
    {
      pDebug->EnableDebugLayer();
      pDebug->Release();
      dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
    }
  }

  if (FAILED(::CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&m_pFactory))))
  {
    plUiLog::Error("UiBackendDX12: CreateDXGIFactory2 failed.");
    return PLUI_FAILURE;
  }

  // Prefer the first hardware adapter that supports D3D12; fall back to WARP on machines without one.
  // PLUI_DX12_ADAPTER=warp skips the hardware adapters, so tests can check the software rasteriser on any machine.
  const bool bForceWarp = plUiString8::IsEqualNoCase(plUiEnvironment::GetVariable("PLUI_DX12_ADAPTER"), "warp");
  IDXGIAdapter1* pAdapter = nullptr;
  for (UINT idx = 0; !bForceWarp && m_pFactory->EnumAdapters1(idx, &pAdapter) != DXGI_ERROR_NOT_FOUND; ++idx)
  {
    DXGI_ADAPTER_DESC1 desc = {};
    pAdapter->GetDesc1(&desc);

    const bool bSoftware = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
    const bool bCreated = !bSoftware && SUCCEEDED(::D3D12CreateDevice(pAdapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_pDevice)));
    pAdapter->Release();

    if (bCreated)
    {
      m_bUsingWarp = false;
      break;
    }
  }

  if (m_pDevice == nullptr)
  {
    IDXGIAdapter* pWarpAdapter = nullptr;
    if (SUCCEEDED(m_pFactory->EnumWarpAdapter(IID_PPV_ARGS(&pWarpAdapter))))
    {
      if (SUCCEEDED(::D3D12CreateDevice(pWarpAdapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_pDevice))))
      {
        m_bUsingWarp = true;
      }
      pWarpAdapter->Release();
    }
  }

  if (m_pDevice == nullptr)
  {
    plUiLog::Error("UiBackendDX12: Failed to create a D3D12 device (hardware or WARP).");
    return PLUI_FAILURE;
  }

  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::Impl::CreateQueueAndFence()
{
  D3D12_COMMAND_QUEUE_DESC queueDesc = {};
  queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
  queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

  HRESULT hr = m_pDevice->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_pCommandQueue));
  if (FAILED(hr))
  {
    plUiLog::Error("UiBackendDX12: CreateCommandQueue failed (0x{:08X}).", HResultArg(hr));
    return PLUI_FAILURE;
  }

  hr = m_pDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_pFence));
  if (FAILED(hr))
  {
    plUiLog::Error("UiBackendDX12: CreateFence failed (0x{:08X}).", HResultArg(hr));
    return PLUI_FAILURE;
  }

  m_hFenceEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (m_hFenceEvent == nullptr)
  {
    plUiLog::Error("UiBackendDX12: CreateEventW failed for the fence event.");
    return PLUI_FAILURE;
  }

  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::Impl::CreateDescriptorHeaps()
{
  D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc = {};
  srvHeapDesc.NumDescriptors = kMaxSrvDescriptors;
  srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
  srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
  if (FAILED(m_pDevice->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&m_pSrvHeap))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the SRV descriptor heap.");
    return PLUI_FAILURE;
  }
  m_uiSrvDescriptorSize = m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
  m_SrvHeapGpuStart = m_pSrvHeap->GetGPUDescriptorHandleForHeapStart();

  D3D12_DESCRIPTOR_HEAP_DESC samplerHeapDesc = {};
  samplerHeapDesc.NumDescriptors = 2;
  samplerHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
  samplerHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
  if (FAILED(m_pDevice->CreateDescriptorHeap(&samplerHeapDesc, IID_PPV_ARGS(&m_pSamplerHeap))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the sampler descriptor heap.");
    return PLUI_FAILURE;
  }
  m_uiSamplerDescriptorSize = m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
  m_SamplerHeapGpuStart = m_pSamplerHeap->GetGPUDescriptorHandleForHeapStart();

  D3D12_SAMPLER_DESC linearSampler = {};
  linearSampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  linearSampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  linearSampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  linearSampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  linearSampler.MaxLOD = D3D12_FLOAT32_MAX;
  m_pDevice->CreateSampler(&linearSampler, GetSamplerCpuHandle(kSamplerLinearClamp));

  D3D12_SAMPLER_DESC pointSampler = linearSampler;
  pointSampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
  m_pDevice->CreateSampler(&pointSampler, GetSamplerCpuHandle(kSamplerPointClamp));

  D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
  rtvHeapDesc.NumDescriptors = kMaxRtvDescriptors;
  rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
  if (FAILED(m_pDevice->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&m_pRtvHeap))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the RTV descriptor heap.");
    return PLUI_FAILURE;
  }
  m_uiRtvDescriptorSize = m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::Impl::CreateCommandObjects()
{
  for (FrameContext& frame : m_Frames)
  {
    if (FAILED(m_pDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&frame.m_pAllocator))))
    {
      plUiLog::Error("UiBackendDX12: Failed to create a frame command allocator.");
      return PLUI_FAILURE;
    }

    frame.m_pVertexBuffer = CreateUploadBuffer(kInitialVertexBufferBytes, &frame.m_pVertexMapped);
    frame.m_uiVertexCapacity = kInitialVertexBufferBytes;
    frame.m_pIndexBuffer = CreateUploadBuffer(kInitialIndexBufferBytes, &frame.m_pIndexMapped);
    frame.m_uiIndexCapacity = kInitialIndexBufferBytes;
    if (frame.m_pVertexBuffer == nullptr || frame.m_pIndexBuffer == nullptr)
      return PLUI_FAILURE;
  }

  // Both lists are created open; they are closed here so the first Reset() in BeginSwapChain / BeginUpload is valid.
  if (FAILED(m_pDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_Frames[0].m_pAllocator, nullptr, IID_PPV_ARGS(&m_pCommandList))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the frame command list.");
    return PLUI_FAILURE;
  }
  m_pCommandList->Close();

  if (FAILED(m_pDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_pUploadAllocator))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the upload command allocator.");
    return PLUI_FAILURE;
  }

  if (FAILED(m_pDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_pUploadAllocator, nullptr, IID_PPV_ARGS(&m_pUploadCommandList))))
  {
    plUiLog::Error("UiBackendDX12: Failed to create the upload command list.");
    return PLUI_FAILURE;
  }
  m_pUploadCommandList->Close();

  CreateTimestampQueries();
  return PLUI_SUCCESS;
}

void plUiBackendDX12::Impl::CreateTimestampQueries()
{
  if (FAILED(m_pCommandQueue->GetTimestampFrequency(&m_uiTimestampFrequency)) || m_uiTimestampFrequency == 0)
    return;

  D3D12_QUERY_HEAP_DESC heapDesc = {};
  heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
  heapDesc.Count = kFrameCount * 2;
  if (FAILED(m_pDevice->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&m_pTimestampHeap))))
    return;

  const D3D12_HEAP_PROPERTIES readbackHeap = MakeHeapProperties(D3D12_HEAP_TYPE_READBACK);
  const D3D12_RESOURCE_DESC bufDesc = MakeBufferDesc(kFrameCount * 2 * sizeof(std::uint64_t));
  void* pMapped = nullptr;
  if (FAILED(m_pDevice->CreateCommittedResource(&readbackHeap, D3D12_HEAP_FLAG_NONE, &bufDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_pTimestampReadback))) ||
      FAILED(m_pTimestampReadback->Map(0, nullptr, &pMapped)))
  {
    SafeRelease(m_pTimestampReadback);
    SafeRelease(m_pTimestampHeap);
    return;
  }
  m_pTimestampMapped = static_cast<const std::uint64_t*>(pMapped);
}

void plUiBackendDX12::Impl::ReleaseAll()
{
  if (m_pCommandQueue != nullptr && m_pFence != nullptr)
  {
    WaitIdle();
  }

  for (auto it = m_SwapChains.begin(); it != m_SwapChains.end(); ++it)
  {
    ReleaseSwapChainBuffers(it->second);
    SafeRelease(it->second.m_pDxgiSwapChain);
  }
  m_SwapChains.clear();

  for (TextureSlot& slot : m_TextureSlots)
  {
    if (slot.m_bOccupied)
      SafeRelease(slot.m_Entry.m_pResource);
  }
  m_TextureSlots.clear();
  m_FreeTextureSlots.clear();

  for (DeferredRelease& rel : m_DeferredReleases)
  {
    if (rel.m_pObject != nullptr)
      rel.m_pObject->Release();
  }
  m_DeferredReleases.clear();
  m_DeferredSrvFrees.clear();

  if (m_pTimestampReadback != nullptr)
    m_pTimestampReadback->Unmap(0, nullptr);
  m_pTimestampMapped = nullptr;
  SafeRelease(m_pTimestampReadback);
  SafeRelease(m_pTimestampHeap);
  m_uiTimestampFrameCounter = 0;
  m_fLastGpuFrameMs = -1.0f;

  for (FrameContext& frame : m_Frames)
  {
    frame.m_bTimestampsActive = false;
    frame.m_bTimestampsPending = false;
    if (frame.m_pVertexBuffer != nullptr)
    {
      frame.m_pVertexBuffer->Unmap(0, nullptr);
      SafeRelease(frame.m_pVertexBuffer);
    }
    if (frame.m_pIndexBuffer != nullptr)
    {
      frame.m_pIndexBuffer->Unmap(0, nullptr);
      SafeRelease(frame.m_pIndexBuffer);
    }
    SafeRelease(frame.m_pAllocator);
    frame = FrameContext();
  }

  SafeRelease(m_pWhiteTexture);
  SafeRelease(m_pPsoUi2D);
  SafeRelease(m_pPsoUiText2D);
  SafeRelease(m_pPsoUi3D);
  SafeRelease(m_pPsoUiText3D);
  SafeRelease(m_pRootSignature);
  SafeRelease(m_pUploadCommandList);
  SafeRelease(m_pUploadAllocator);
  SafeRelease(m_pCommandList);
  SafeRelease(m_pRtvHeap);
  SafeRelease(m_pSamplerHeap);
  SafeRelease(m_pSrvHeap);
  SafeRelease(m_pFence);
  SafeRelease(m_pCommandQueue);
  SafeRelease(m_pDevice);
  SafeRelease(m_pFactory);

  if (m_hFenceEvent != nullptr)
  {
    ::CloseHandle(m_hFenceEvent);
    m_hFenceEvent = nullptr;
  }

  m_FreeSrvIndices.clear();
  m_FreeRtvIndices.clear();
  m_SrvHeapGpuStart = {};
  m_SamplerHeapGpuStart = {};
  m_uiNextSrvIndex = 1;
  m_uiNextRtvIndex = 0;
  m_uiActiveSwapChain = plUiInvalidSwapChainId;
  m_bInitialized = false;
  m_bUsingWarp = false;
}

plUiBackendDX12::plUiBackendDX12()
  : m_pImpl(std::make_unique<Impl>())
{
}

plUiBackendDX12::~plUiBackendDX12()
{
  Shutdown();
}

bool plUiBackendDX12::IsInitialized() const
{
  return m_pImpl != nullptr && m_pImpl->m_bInitialized;
}

bool plUiBackendDX12::IsUsingWarpAdapter() const
{
  return m_pImpl != nullptr && m_pImpl->m_bUsingWarp;
}

plUiResult plUiBackendDX12::Initialize(bool bEnableDebugLayer)
{
  if (m_pImpl->m_bInitialized)
    return PLUI_SUCCESS;

  const bool bCreated = m_pImpl->CreateDevice(bEnableDebugLayer).Succeeded() &&
                        m_pImpl->CreateQueueAndFence().Succeeded() &&
                        m_pImpl->CreateDescriptorHeaps().Succeeded() &&
                        m_pImpl->CreateCommandObjects().Succeeded() &&
                        m_pImpl->CreatePipelines().Succeeded() &&
                        m_pImpl->CreateWhiteTexture().Succeeded();

  if (!bCreated)
  {
    m_pImpl->ReleaseAll();
    return PLUI_FAILURE;
  }

  m_pImpl->WaitIdle();
  m_pImpl->m_bInitialized = true;
  return PLUI_SUCCESS;
}

void plUiBackendDX12::Shutdown()
{
  if (m_pImpl != nullptr)
  {
    m_pImpl->ReleaseAll();
  }
}

float plUiBackendDX12::GetLastGpuFrameMs() const
{
  return m_pImpl != nullptr ? m_pImpl->m_fLastGpuFrameMs : -1.0f;
}

void plUiBackendDX12::WaitIdle()
{
  if (m_pImpl != nullptr && m_pImpl->m_bInitialized)
  {
    m_pImpl->WaitIdle();
  }
}
