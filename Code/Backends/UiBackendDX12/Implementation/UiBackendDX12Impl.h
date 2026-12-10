// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

// Internal to UiBackendDX12: device state shared by the implementation files.
//
//   UiBackendDX12.cpp            Initialize / Shutdown / WaitIdle and device creation
//   UiBackendDX12Device.cpp      descriptors, fences, deferred release, upload buffers and upload command lists
//   UiBackendDX12Pipelines.cpp   root signature, shader compilation and the four pipeline states
//   UiBackendDX12Textures.cpp    texture create / update / destroy and the white fallback texture
//   UiBackendDX12SwapChains.cpp  window and offscreen swap chains, Begin / End / Present and readback
//   UiBackendDX12Submit.cpp      SubmitCanvas: vertex upload and batch recording

#include <UiBackendDX12/UiBackendDX12.h>

#include <UiBase/UiWindows.h>
#include <UiBase/UiTypes.h>

#include <d3d12.h>
#include <dxgi1_4.h>


namespace plUiDX12
{
  constexpr std::uint32_t kFrameCount = 3;             ///< frames in flight, each with its own allocator and upload buffers
  constexpr std::uint32_t kSwapChainBufferCount = 2; ///< SwapChainEntry::m_uiRtvIndices initialises exactly this many
  constexpr std::uint32_t kTimestampSampleStride = 4; ///< record GPU timestamps every Nth frame to amortise ResolveQueryData
  constexpr std::uint32_t kMaxSrvDescriptors = 4096;   ///< slot 0 holds the 1x1 white fallback texture
  constexpr std::uint32_t kMaxRtvDescriptors = 128;
  constexpr std::uint32_t kSamplerLinearClamp = 0;
  constexpr std::uint32_t kSamplerPointClamp = 1;
  constexpr std::uint64_t kInitialVertexBufferBytes = 256 * 1024;
  constexpr std::uint64_t kInitialIndexBufferBytes = 128 * 1024;
  constexpr DXGI_FORMAT kSwapChainFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
  constexpr DXGI_FORMAT kRenderTargetViewFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; ///< blending happens in linear light

  template <typename T>
  void SafeRelease(T*& pObj)
  {
    if (pObj != nullptr)
    {
      pObj->Release();
      pObj = nullptr;
    }
  }

  inline std::uint64_t AlignUp(std::uint64_t uiValue, std::uint64_t uiAlignment)
  {
    return (uiValue + uiAlignment - 1) & ~(uiAlignment - 1);
  }

  /// An HRESULT as the unsigned number that log messages print with "0x{:08X}".
  inline std::uint32_t HResultArg(HRESULT hr)
  {
    return static_cast<std::uint32_t>(hr);
  }

  DXGI_FORMAT ToDxgiFormat(plUiTextureFormat format);
  std::uint32_t GetBytesPerPixel(plUiTextureFormat format);

  D3D12_RESOURCE_DESC MakeBufferDesc(std::uint64_t uiSizeBytes);
  D3D12_RESOURCE_DESC MakeTexture2DDesc(std::uint32_t uiWidth, std::uint32_t uiHeight, std::uint32_t uiMipLevels, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE);
  D3D12_HEAP_PROPERTIES MakeHeapProperties(D3D12_HEAP_TYPE type);
  D3D12_TEXTURE_COPY_LOCATION MakeSubresourceLocation(ID3D12Resource* pResource, std::uint32_t uiSubresource);
  D3D12_TEXTURE_COPY_LOCATION MakeFootprintLocation(ID3D12Resource* pResource, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& footprint);

  /// Root constants for one canvas, 24 DWORDs. Matches cbuffer UiDrawConstants in UiBackendDX12Shaders.h.
  struct UiDrawRootConstants
  {
    float m_CanvasToScreen[16];
    float m_ClipRect[4];       ///< world space only: canvas-space clip rect (x0, y0, x1, y1)
    float m_ViewportParams[4]; ///< 1 / width, 1 / height, x, y
  };

  static_assert(sizeof(UiDrawRootConstants) == 24 * sizeof(std::uint32_t), "Root constants must match 24 DWORDs.");
  constexpr std::uint32_t kRootConstantCount = sizeof(UiDrawRootConstants) / sizeof(std::uint32_t);

  /// An object the GPU may still be reading, released once the fence passes m_uiFenceValue.
  struct DeferredRelease
  {
    IUnknown* m_pObject = nullptr;
    std::uint64_t m_uiFenceValue = 0;
  };

  /// An SRV slot returned to the free list once the fence passes m_uiFenceValue.
  struct DeferredSrvFree
  {
    std::uint32_t m_uiDescriptorIndex = 0;
    std::uint64_t m_uiFenceValue = 0;
  };

  /// Per-frame command allocator and persistently mapped upload ring for vertices and indices.
  struct FrameContext
  {
    ID3D12CommandAllocator* m_pAllocator = nullptr;
    ID3D12Resource* m_pVertexBuffer = nullptr;
    std::uint8_t* m_pVertexMapped = nullptr;
    std::uint64_t m_uiVertexCapacity = 0;
    std::uint64_t m_uiVertexOffset = 0;

    ID3D12Resource* m_pIndexBuffer = nullptr;
    std::uint8_t* m_pIndexMapped = nullptr;
    std::uint64_t m_uiIndexCapacity = 0;
    std::uint64_t m_uiIndexOffset = 0;

    std::uint64_t m_uiFenceValue = 0; ///< signalled when this frame's commands finish
    bool m_bTimestampsActive = false; ///< BeginSwapChain opened a begin timestamp on this frame
    bool m_bTimestampsPending = false; ///< the frame wrote begin / end timestamps that are not read back yet
  };

  struct TextureEntry
  {
    ID3D12Resource* m_pResource = nullptr;
    plUiTextureDesc m_Desc;
    std::uint32_t m_uiSrvIndex = 0;
    D3D12_RESOURCE_STATES m_State = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
  };

  /// Direct-indexed texture slot with a non-zero generation so stale or unknown IDs never alias a reused slot.
  struct TextureSlot
  {
    TextureEntry m_Entry;
    std::uint32_t m_uiGeneration = 1;
    bool m_bOccupied = false;
  };

  inline plUiTextureId MakeTextureId(std::uint32_t uiSlot, std::uint32_t uiGeneration)
  {
    return (static_cast<std::uint64_t>(uiGeneration) << 32) | static_cast<std::uint64_t>(uiSlot);
  }

  /// A flip-model window swap chain, or a single offscreen render target when m_bOffscreen is set.
  struct SwapChainEntry
  {
    IDXGISwapChain3* m_pDxgiSwapChain = nullptr;
    HWND m_hWnd = nullptr;
    plUiSizeU32 m_Size = plUiSizeU32(0, 0);
    bool m_bVSync = false;
    bool m_bOffscreen = false;

    std::uint32_t m_uiBufferCount = 0;
    ID3D12Resource* m_pBuffers[kSwapChainBufferCount] = {};
    std::uint32_t m_uiRtvIndices[kSwapChainBufferCount] = {plUiInvalidIndex, plUiInvalidIndex}; ///< plUiInvalidIndex = not allocated
    D3D12_RESOURCE_STATES m_BufferStates[kSwapChainBufferCount] = {};
    std::uint32_t m_uiCurrentBufferIndex = 0;
    std::uint32_t m_uiLastRenderedBufferIndex = 0;
  };
} // namespace plUiDX12

struct plUiBackendDX12::Impl
{
  bool m_bInitialized = false;
  bool m_bUsingWarp = false;

  IDXGIFactory4* m_pFactory = nullptr;
  ID3D12Device* m_pDevice = nullptr;
  ID3D12CommandQueue* m_pCommandQueue = nullptr;
  ID3D12GraphicsCommandList* m_pCommandList = nullptr; ///< open between BeginSwapChain and EndSwapChainAndPresent

  // Texture uploads outside a frame go through their own list so they never wait for a swap chain.
  ID3D12CommandAllocator* m_pUploadAllocator = nullptr;
  ID3D12GraphicsCommandList* m_pUploadCommandList = nullptr;
  std::uint64_t m_uiUploadFenceValue = 0;

  ID3D12Fence* m_pFence = nullptr;
  HANDLE m_hFenceEvent = nullptr;
  std::uint64_t m_uiNextFenceValue = 1;

  plUiDX12::FrameContext m_Frames[plUiDX12::kFrameCount] = {};
  std::uint32_t m_uiFrameIndex = 0;

  // GPU timing: a begin and an end timestamp per frame context, resolved into a persistently mapped readback buffer
  // and read once the frame's fence has passed.
  ID3D12QueryHeap* m_pTimestampHeap = nullptr;
  ID3D12Resource* m_pTimestampReadback = nullptr;
  const std::uint64_t* m_pTimestampMapped = nullptr;
  std::uint64_t m_uiTimestampFrequency = 0;
  std::uint32_t m_uiTimestampFrameCounter = 0;
  float m_fLastGpuFrameMs = -1.0f;

  ID3D12RootSignature* m_pRootSignature = nullptr;
  ID3D12PipelineState* m_pPsoUi2D = nullptr;
  ID3D12PipelineState* m_pPsoUiText2D = nullptr;
  ID3D12PipelineState* m_pPsoUi3D = nullptr;
  ID3D12PipelineState* m_pPsoUiText3D = nullptr;

  ID3D12DescriptorHeap* m_pSrvHeap = nullptr;
  D3D12_GPU_DESCRIPTOR_HANDLE m_SrvHeapGpuStart = {};
  std::uint32_t m_uiSrvDescriptorSize = 0;
  std::uint32_t m_uiNextSrvIndex = 1; // slot 0 is reserved for the 1x1 white fallback texture
  plUiArray<std::uint32_t> m_FreeSrvIndices;

  ID3D12DescriptorHeap* m_pSamplerHeap = nullptr;
  D3D12_GPU_DESCRIPTOR_HANDLE m_SamplerHeapGpuStart = {};
  std::uint32_t m_uiSamplerDescriptorSize = 0;

  ID3D12DescriptorHeap* m_pRtvHeap = nullptr;
  std::uint32_t m_uiRtvDescriptorSize = 0;
  std::uint32_t m_uiNextRtvIndex = 0;
  plUiArray<std::uint32_t> m_FreeRtvIndices;

  ID3D12Resource* m_pWhiteTexture = nullptr;

  plUiArray<plUiDX12::TextureSlot> m_TextureSlots;
  plUiArray<std::uint32_t> m_FreeTextureSlots;

  std::uint64_t m_uiNextSwapChainId = 1;
  plUiHashMap<plUiSwapChainId, plUiDX12::SwapChainEntry> m_SwapChains;

  plUiSwapChainId m_uiActiveSwapChain = plUiInvalidSwapChainId;
  plUiArray<plUiDX12::DeferredRelease> m_DeferredReleases;
  plUiArray<plUiDX12::DeferredSrvFree> m_DeferredSrvFrees;

  // Device creation and teardown (UiBackendDX12.cpp)
  plUiResult CreateDevice(bool bEnableDebugLayer);
  plUiResult CreateQueueAndFence();
  plUiResult CreateDescriptorHeaps();
  plUiResult CreateCommandObjects();
  /// Timestamp queries for GetLastGpuFrameMs(). Without them the backend still works and reports no GPU time.
  void CreateTimestampQueries();
  void ReleaseAll();

  // Descriptors (UiBackendDX12Device.cpp)
  D3D12_CPU_DESCRIPTOR_HANDLE GetSrvCpuHandle(std::uint32_t uiIndex) const;
  D3D12_GPU_DESCRIPTOR_HANDLE GetSrvGpuHandle(std::uint32_t uiIndex) const;
  D3D12_CPU_DESCRIPTOR_HANDLE GetSamplerCpuHandle(std::uint32_t uiIndex) const;
  D3D12_GPU_DESCRIPTOR_HANDLE GetSamplerGpuHandle(std::uint32_t uiIndex) const;
  D3D12_CPU_DESCRIPTOR_HANDLE GetRtvCpuHandle(std::uint32_t uiIndex) const;

  /// Returns 0 (the reserved white-texture slot) when the heap is exhausted.
  std::uint32_t AllocateSrvIndex();
  /// Returns plUiInvalidIndex when the heap is exhausted.
  std::uint32_t AllocateRtvIndex();
  void FreeRtvIndex(std::uint32_t uiIdx);

  // Synchronisation and deferred release (UiBackendDX12Device.cpp)
  void WaitForFence(std::uint64_t uiFenceValue);
  std::uint64_t SignalQueue();
  void WaitIdle();
  void CollectGarbage();
  void DeferRelease(IUnknown* pObj, std::uint64_t uiFenceValue);
  void TransitionResource(ID3D12GraphicsCommandList* pCmdList, ID3D12Resource* pResource, D3D12_RESOURCE_STATES& inout_state, D3D12_RESOURCE_STATES newState);

  // Upload memory (UiBackendDX12Device.cpp)
  ID3D12Resource* CreateUploadBuffer(std::uint64_t uiSizeBytes, std::uint8_t** out_pMapped = nullptr);
  plUiResult EnsureFrameUploadSpace(plUiDX12::FrameContext& frame, std::uint64_t uiVertexBytes, std::uint64_t uiIndexBytes);
  /// Replaces one persistently mapped ring buffer with a larger one if uiBytes more do not fit.
  plUiResult GrowUploadRing(ID3D12Resource*& ref_pBuffer, std::uint8_t*& ref_pMapped, std::uint64_t& ref_uiCapacity, std::uint64_t& ref_uiOffset, std::uint64_t uiBytes, std::uint64_t uiInitialBytes);

  /// Returns the command list a texture copy should be recorded on. Inside a frame that is the frame's own list,
  /// so the copy is ordered with the draws. Outside a frame the dedicated upload list is reset and returned.
  ID3D12GraphicsCommandList* BeginUpload();
  /// Executes the upload list if BeginUpload() opened it, and keeps pStaging alive until the GPU has consumed it.
  void EndUpload(ID3D12Resource* pStaging);

  // Pipelines (UiBackendDX12Pipelines.cpp)
  plUiResult CreatePipelines();
  plUiResult CreateRootSignature();
  plUiResult CreatePso(bool bWorldSpace, bool bSdfText, ID3D12PipelineState** out_pPso);
  ID3D12PipelineState* GetPso(bool bWorldSpace, bool bSdfText) const;

  // Textures (UiBackendDX12Textures.cpp)
  plUiResult CreateWhiteTexture();
  plUiDX12::TextureEntry* FindTexture(plUiTextureId uiTexture)
  {
    const std::uint32_t uiSlot = static_cast<std::uint32_t>(uiTexture);
    const std::uint32_t uiGeneration = static_cast<std::uint32_t>(uiTexture >> 32);
    if (uiSlot >= m_TextureSlots.size())
      return nullptr;
    plUiDX12::TextureSlot& slot = m_TextureSlots[uiSlot];
    if (!slot.m_bOccupied || slot.m_uiGeneration != uiGeneration)
      return nullptr;
    return &slot.m_Entry;
  }

  // Swap chains (UiBackendDX12SwapChains.cpp)
  plUiResult PopulateSwapChainBuffers(plUiDX12::SwapChainEntry& entry);
  void ReleaseSwapChainBuffers(plUiDX12::SwapChainEntry& entry);
  void FreeSwapChainRtvs(plUiDX12::SwapChainEntry& entry);
};
