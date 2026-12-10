// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

// Internal to UiBackendWebGPU: plUiBackendWebGPU::Impl and the types it shares between the implementation files.

#include <UiBase/UiTypes.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiBackendWebGPU/UiBackendWebGPU.h>

#include <webgpu/webgpu.h>

namespace plUiWebGPU
{
  constexpr std::uint64_t kUniformSlotBytes = 256;  ///< minUniformBufferOffsetAlignment
  constexpr std::uint64_t kInitialVertexBufferBytes = 256 * 1024;
  constexpr std::uint64_t kInitialIndexBufferBytes = 128 * 1024;
  constexpr std::uint64_t kInitialUniformBufferBytes = 64 * kUniformSlotBytes;

  /// Matches UiDrawConstants in UiBackendWebGPUShaders.h and UiDrawRootConstants of the DX12 backend.
  struct UiDrawConstants
  {
    float m_CanvasToScreen[16]; ///< column-major
    float m_ClipRect[4];        ///< world space: canvas-space clip rect (left, top, right, bottom)
    float m_ViewportParams[4];  ///< 1 / width, 1 / height, x, y
  };
  static_assert(sizeof(UiDrawConstants) == 96, "UiDrawConstants must match the WGSL struct.");

  inline std::uint64_t AlignUp(std::uint64_t uiValue, std::uint64_t uiAlignment)
  {
    return (uiValue + uiAlignment - 1) & ~(uiAlignment - 1);
  }

  inline WGPUStringView MakeStringView(const char* szText)
  {
    WGPUStringView view = WGPU_STRING_VIEW_INIT;
    view.data = szText;
    view.length = WGPU_STRLEN;
    return view;
  }

  WGPUTextureFormat ToWebGPUFormat(plUiTextureFormat format);
  std::uint32_t GetBytesPerPixel(plUiTextureFormat format);

  /// The sRGB view format of a canvas format, so blending happens in linear light.
  WGPUTextureFormat ToSrgbFormat(WGPUTextureFormat format);

  enum class SamplerKind : std::uint8_t
  {
    Linear = 0,
    Point = 1,
    Count
  };

  struct TextureEntry
  {
    plUiTextureDesc m_Desc;
    WGPUTexture m_Texture = nullptr;
    WGPUTextureView m_View = nullptr;
    WGPUBindGroup m_BindGroups[(int)SamplerKind::Count] = {}; ///< created on first use
  };

  struct SwapChainEntry
  {
    plUiString m_sCanvasSelector; ///< empty for offscreen targets
    WGPUSurface m_Surface = nullptr;
    WGPUTexture m_Texture = nullptr; ///< offscreen render target (canvas targets acquire one per frame)
    WGPUTextureFormat m_Format = WGPUTextureFormat_Undefined;     ///< the texture's own format
    WGPUTextureFormat m_ViewFormat = WGPUTextureFormat_Undefined; ///< the sRGB format it is drawn through
    plUiSizeU32 m_Size = plUiSizeU32(0, 0);
  };

  /// One indexed draw recorded by SubmitCanvas() and replayed into the render pass when the frame is flushed.
  struct DrawCommand
  {
    std::uint32_t m_uiPipeline = 0;
    WGPUBindGroup m_TextureBindGroup = nullptr;
    std::uint32_t m_uiUniformOffset = 0;
    std::uint32_t m_uiScissor[4] = {}; ///< x, y, width, height in target pixels
    std::uint32_t m_uiFirstIndex = 0;
    std::uint32_t m_uiIndexCount = 0;
  };

  /// One SubmitCanvas() call: its viewport, where its vertices and indices sit in the frame buffers, and its draws.
  struct CanvasCommand
  {
    float m_Viewport[4] = {}; ///< x, y, width, height
    std::uint64_t m_uiVertexOffset = 0;
    std::uint64_t m_uiVertexBytes = 0;
    std::uint64_t m_uiIndexOffset = 0;
    std::uint64_t m_uiIndexBytes = 0;
    std::uint32_t m_uiFirstDraw = 0;
    std::uint32_t m_uiDrawCount = 0;
  };
} // namespace plUiWebGPU

struct plUiBackendWebGPU::Impl
{
  bool m_bInitialized = false;
  plUiString m_sAdapterDescription;
  bool m_bSoftwareAdapter = false;

  WGPUInstance m_Instance = nullptr;
  WGPUDevice m_Device = nullptr;
  WGPUQueue m_Queue = nullptr;

  WGPUShaderModule m_ShaderModule = nullptr;
  WGPUBindGroupLayout m_ConstantsLayout = nullptr;
  WGPUBindGroupLayout m_TextureLayout = nullptr;
  WGPUPipelineLayout m_PipelineLayout = nullptr;
  WGPUSampler m_Samplers[(int)plUiWebGPU::SamplerKind::Count] = {};
  plUiWebGPU::TextureEntry m_WhiteTexture;

  /// Render pipelines per target view format: index = format slot * 4 + world space * 2 + SDF text.
  struct PipelineSet
  {
    WGPUTextureFormat m_Format = WGPUTextureFormat_Undefined;
    WGPURenderPipeline m_Pipelines[4] = {};
  };
  plUiSmallArray<PipelineSet, 2> m_PipelineSets;

  plUiHashMap<plUiTextureId, plUiWebGPU::TextureEntry> m_Textures;
  plUiHashMap<plUiSwapChainId, plUiWebGPU::SwapChainEntry> m_SwapChains;
  plUiTextureId m_uiNextTextureId = 1;
  plUiSwapChainId m_uiNextSwapChainId = 1;

  // GPU buffers shared by every frame. The queue writes them before each submit.
  WGPUBuffer m_VertexBuffer = nullptr;
  WGPUBuffer m_IndexBuffer = nullptr;
  WGPUBuffer m_UniformBuffer = nullptr;
  std::uint64_t m_uiVertexCapacity = 0;
  std::uint64_t m_uiIndexCapacity = 0;
  std::uint64_t m_uiUniformCapacity = 0;
  WGPUBindGroup m_ConstantsBindGroup = nullptr; ///< bound to m_UniformBuffer, recreated when it grows

  // The open frame: BeginSwapChain() to EndSwapChainAndPresent().
  plUiSwapChainId m_uiActiveSwapChain = plUiInvalidSwapChainId;
  WGPUTexture m_FrameTexture = nullptr; ///< the canvas texture of this frame, or the offscreen target
  WGPUTextureView m_FrameView = nullptr;
  bool m_bClearPending = false;         ///< the next pass clears the target (only the first pass of a frame does)
  WGPUColor m_ClearColor = {0, 0, 0, 1};
  std::uint32_t m_uiFramePipelineSet = 0;

  // Data and draws recorded since the last flush.
  plUiArray<std::uint8_t> m_VertexData;
  plUiArray<std::uint8_t> m_IndexData;
  plUiArray<std::uint8_t> m_UniformData;
  plUiArray<plUiWebGPU::CanvasCommand> m_Canvases;
  plUiArray<plUiWebGPU::DrawCommand> m_Draws;

  // Released after the next submit: commands already recorded may still use them.
  plUiArray<WGPUTexture> m_PendingTextureReleases;
  plUiArray<WGPUTextureView> m_PendingViewReleases;
  plUiArray<WGPUBindGroup> m_PendingBindGroupReleases;
  plUiArray<WGPUBuffer> m_PendingBufferReleases;

  plUiResult CreatePipelineObjects();
  std::uint32_t GetPipelineSet(WGPUTextureFormat viewFormat);
  WGPURenderPipeline CreatePipeline(WGPUTextureFormat viewFormat, bool bWorldSpace, bool bSdfText);
  plUiResult CreateWhiteTexture();
  WGPUBindGroup GetTextureBindGroup(plUiWebGPU::TextureEntry& ref_entry, plUiWebGPU::SamplerKind sampler);
  WGPUTexture CreateRenderTargetTexture(plUiSizeU32 size, WGPUTextureFormat format);
  void ConfigureSurface(plUiWebGPU::SwapChainEntry& ref_entry);
  void EnsureBuffer(WGPUBuffer& ref_buffer, std::uint64_t& ref_uiCapacity, std::uint64_t uiRequiredBytes, WGPUBufferUsage usage, const char* szLabel);

  /// Encodes the draws recorded since the last flush into a render pass on the frame target and submits it.
  void FlushFrame();
  void ReleasePending();
  void ReleaseFrameTarget();
  void ReleaseTextureEntry(plUiWebGPU::TextureEntry& ref_entry, bool bDeferred);
};

// UiBackendWebGPU.lib.js
extern "C"
{
  int plUiWebGPU_GetPreferredCanvasFormat();
  char* plUiWebGPU_GetUnavailableReason(); ///< malloc'ed, or null
  int plUiWebGPU_HasDevice();
  int plUiWebGPU_CanWait();
  int plUiWebGPU_ReadBuffer(WGPUBuffer buffer, std::uint32_t uiSize, void* pDestination);
  void plUiWebGPU_WaitIdle(WGPUDevice device);
}
