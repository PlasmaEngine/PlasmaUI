// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendWebGPU/Implementation/UiBackendWebGPUImpl.h>

#include <UiBase/UiMath.h>

using namespace plUiWebGPU;

namespace
{
  /// 2D canvases map canvas pixels to the viewport in the vertex shader, so their matrix is unused (identity).
  /// World-space canvases project through ViewProjection * CanvasToWorld.
  UiDrawConstants MakeConstants(const plUiViewParams& viewParams)
  {
    UiDrawConstants constants = {};
    const plUiMat4 canvasToScreen = viewParams.m_bWorldSpace ? viewParams.m_ViewProjection * viewParams.m_CanvasToWorld : plUiMat4::MakeIdentity();
    std::copy_n(canvasToScreen.m_fElementsCM, 16, constants.m_CanvasToScreen);

    constants.m_ViewportParams[0] = 1.0f / viewParams.m_Viewport.width;
    constants.m_ViewportParams[1] = 1.0f / viewParams.m_Viewport.height;
    constants.m_ViewportParams[2] = viewParams.m_Viewport.x;
    constants.m_ViewportParams[3] = viewParams.m_Viewport.y;
    return constants;
  }

  /// Appends data at a 16-byte (or uiAlignment) aligned offset and returns that offset.
  std::uint64_t AppendAligned(plUiArray<std::uint8_t>& ref_data, const void* pData, std::uint64_t uiBytes, std::uint64_t uiAlignment)
  {
    const std::uint64_t uiOffset = AlignUp(ref_data.size(), uiAlignment);
    ref_data.resize(static_cast<std::uint32_t>(uiOffset + uiBytes));
    std::memcpy(ref_data.data() + uiOffset, pData, static_cast<size_t>(uiBytes));
    return uiOffset;
  }

  void ClampScissor(std::int64_t iLeft, std::int64_t iTop, std::int64_t iRight, std::int64_t iBottom, plUiSizeU32 target, std::uint32_t* out_pScissor)
  {
    const std::int64_t l = plUiMath::Clamp<std::int64_t>(iLeft, 0, target.width);
    const std::int64_t t = plUiMath::Clamp<std::int64_t>(iTop, 0, target.height);
    const std::int64_t r = plUiMath::Clamp<std::int64_t>(iRight, 0, target.width);
    const std::int64_t b = plUiMath::Clamp<std::int64_t>(iBottom, 0, target.height);
    out_pScissor[0] = static_cast<std::uint32_t>(l);
    out_pScissor[1] = static_cast<std::uint32_t>(t);
    out_pScissor[2] = static_cast<std::uint32_t>(plUiMath::Max<std::int64_t>(r - l, 0));
    out_pScissor[3] = static_cast<std::uint32_t>(plUiMath::Max<std::int64_t>(b - t, 0));
  }
} // namespace

plUiResult plUiBackendWebGPU::BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain != plUiInvalidSwapChainId)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(impl.m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  if (pEntry->m_Surface != nullptr)
  {
    WGPUSurfaceTexture surfaceTexture = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(pEntry->m_Surface, &surfaceTexture);
    if (surfaceTexture.texture == nullptr || (surfaceTexture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
                                               surfaceTexture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal))
    {
      if (surfaceTexture.texture != nullptr)
        wgpuTextureRelease(surfaceTexture.texture);

      plUiLog::Warning("UiBackendWebGPU: The canvas gave no texture to draw into (status {}).", static_cast<int>(surfaceTexture.status));
      return PLUI_FAILURE;
    }
    impl.m_FrameTexture = surfaceTexture.texture;
  }
  else
  {
    impl.m_FrameTexture = pEntry->m_Texture;
    wgpuTextureAddRef(impl.m_FrameTexture);
  }

  WGPUTextureViewDescriptor viewDesc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
  viewDesc.format = pEntry->m_ViewFormat;
  viewDesc.dimension = WGPUTextureViewDimension_2D;
  viewDesc.mipLevelCount = 1;
  viewDesc.arrayLayerCount = 1;
  impl.m_FrameView = wgpuTextureCreateView(impl.m_FrameTexture, &viewDesc);

  impl.m_uiActiveSwapChain = uiSwapChain;
  impl.m_uiFramePipelineSet = impl.GetPipelineSet(pEntry->m_ViewFormat);
  impl.m_bClearPending = bClear;
  // Like the DX12 backend's sRGB render target view, the clear colour is linear and stored encoded.
  impl.m_ClearColor = {clearColor.r, clearColor.g, clearColor.b, clearColor.a};

  impl.m_VertexData.clear();
  impl.m_IndexData.clear();
  impl.m_UniformData.clear();
  impl.m_Canvases.clear();
  impl.m_Draws.clear();
  return PLUI_SUCCESS;
}

void plUiBackendWebGPU::SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain == plUiInvalidSwapChainId)
    return;

  if (drawData.m_Vertices.empty() || drawData.m_Indices.empty() || drawData.m_Batches.empty())
    return;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(impl.m_SwapChains, impl.m_uiActiveSwapChain)) == nullptr)
    return;

  if (viewParams.m_Viewport.width <= 0.0f || viewParams.m_Viewport.height <= 0.0f)
    return;

  const plUiSizeU32 target = pEntry->m_Size;

  CanvasCommand& canvas = impl.m_Canvases.emplace_back();
  canvas.m_uiVertexBytes = static_cast<std::uint64_t>(drawData.m_Vertices.size()) * sizeof(plUiVertex);
  canvas.m_uiIndexBytes = static_cast<std::uint64_t>(drawData.m_Indices.size()) * sizeof(std::uint32_t);
  canvas.m_uiVertexOffset = AppendAligned(impl.m_VertexData, drawData.m_Vertices.data(), canvas.m_uiVertexBytes, 16);
  canvas.m_uiIndexOffset = AppendAligned(impl.m_IndexData, drawData.m_Indices.data(), canvas.m_uiIndexBytes, 16);
  canvas.m_uiFirstDraw = impl.m_Draws.size();

  // WebGPU wants the viewport inside the target. The UI always draws into a viewport that fits, so clamping only
  // guards against validation errors.
  const plUiRect& vp = viewParams.m_Viewport;
  canvas.m_Viewport[0] = plUiMath::Clamp(vp.x, 0.0f, static_cast<float>(target.width));
  canvas.m_Viewport[1] = plUiMath::Clamp(vp.y, 0.0f, static_cast<float>(target.height));
  canvas.m_Viewport[2] = plUiMath::Clamp(vp.width, 0.0f, static_cast<float>(target.width) - canvas.m_Viewport[0]);
  canvas.m_Viewport[3] = plUiMath::Clamp(vp.height, 0.0f, static_cast<float>(target.height) - canvas.m_Viewport[1]);
  if (canvas.m_Viewport[2] <= 0.0f || canvas.m_Viewport[3] <= 0.0f)
  {
    impl.m_Canvases.pop_back();
    return;
  }

  UiDrawConstants constants = MakeConstants(viewParams);

  std::uint32_t fullScissor[4] = {};
  std::uint32_t uiCanvasUniformOffset = 0;
  if (viewParams.m_bWorldSpace)
  {
    // A projected canvas cannot use per-batch scissor rects: the scissor covers the viewport and the fragment
    // shader clips against each batch's canvas-space rect, in a constants slot of its own.
    ClampScissor(static_cast<std::int64_t>(plUiMath::Floor(vp.x)), static_cast<std::int64_t>(plUiMath::Floor(vp.y)), static_cast<std::int64_t>(plUiMath::Ceil(vp.x + vp.width)),
      static_cast<std::int64_t>(plUiMath::Ceil(vp.y + vp.height)), target, fullScissor);
  }
  else
  {
    uiCanvasUniformOffset = static_cast<std::uint32_t>(AppendAligned(impl.m_UniformData, &constants, sizeof(constants), kUniformSlotBytes));
  }

  const std::uint32_t uiPipelineBase = impl.m_uiFramePipelineSet * 4 + (viewParams.m_bWorldSpace ? 2 : 0);

  for (const plUiDrawBatch& batch : drawData.m_Batches)
  {
    if (batch.m_uiIndexCount == 0)
      continue;

    DrawCommand draw;
    draw.m_uiPipeline = uiPipelineBase + (batch.m_bSdfText ? 1 : 0);
    draw.m_uiFirstIndex = batch.m_uiFirstIndex;
    draw.m_uiIndexCount = batch.m_uiIndexCount;

    const plUiRectU32& clip = batch.m_ScissorRect;
    if (viewParams.m_bWorldSpace)
    {
      constants.m_ClipRect[0] = static_cast<float>(clip.x);
      constants.m_ClipRect[1] = static_cast<float>(clip.y);
      constants.m_ClipRect[2] = static_cast<float>(clip.x + clip.width);
      constants.m_ClipRect[3] = static_cast<float>(clip.y + clip.height);
      draw.m_uiUniformOffset = static_cast<std::uint32_t>(AppendAligned(impl.m_UniformData, &constants, sizeof(constants), kUniformSlotBytes));
      std::copy_n(fullScissor, 4, draw.m_uiScissor);
    }
    else
    {
      draw.m_uiUniformOffset = uiCanvasUniformOffset;
      ClampScissor(clip.x, clip.y, static_cast<std::int64_t>(clip.x) + clip.width, static_cast<std::int64_t>(clip.y) + clip.height, target, draw.m_uiScissor);
    }

    if (draw.m_uiScissor[2] == 0 || draw.m_uiScissor[3] == 0)
      continue;

    // Untextured batches and unknown texture IDs sample the white texture.
    TextureEntry* pTex = &impl.m_WhiteTexture;
    SamplerKind sampler = SamplerKind::Linear;
    if (batch.m_uiTextureId != plUiInvalidTextureId)
    {
      TextureEntry* pFound = nullptr;
      if ((pFound = plUiFind(impl.m_Textures, batch.m_uiTextureId)) != nullptr)
      {
        pTex = pFound;
        sampler = (batch.m_bSdfText || pFound->m_Desc.m_bLinearFilter) ? SamplerKind::Linear : SamplerKind::Point;
      }
    }
    draw.m_TextureBindGroup = impl.GetTextureBindGroup(*pTex, sampler);

    impl.m_Draws.push_back(draw);
  }

  canvas.m_uiDrawCount = impl.m_Draws.size() - canvas.m_uiFirstDraw;
}

void plUiBackendWebGPU::Impl::FlushFrame()
{
  if (m_FrameView == nullptr)
    return;

  // Nothing recorded and nothing to clear: the target keeps what earlier passes drew.
  if (m_Draws.empty() && !m_bClearPending)
  {
    m_Canvases.clear();
    return;
  }

  EnsureBuffer(m_VertexBuffer, m_uiVertexCapacity, m_VertexData.size(), WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, "plUiWebGPU vertices");
  EnsureBuffer(m_IndexBuffer, m_uiIndexCapacity, m_IndexData.size(), WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, "plUiWebGPU indices");
  EnsureBuffer(m_UniformBuffer, m_uiUniformCapacity, m_UniformData.size() + kUniformSlotBytes, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst, "plUiWebGPU constants");

  // writeBuffer sizes must be multiples of 4; the recorded data is padded to 16-byte offsets already.
  auto Upload = [this](WGPUBuffer buffer, plUiArray<std::uint8_t>& ref_data) {
    if (ref_data.empty())
      return;
    ref_data.resize(static_cast<std::uint32_t>(AlignUp(ref_data.size(), 4)));
    wgpuQueueWriteBuffer(m_Queue, buffer, 0, ref_data.data(), ref_data.size());
  };
  Upload(m_VertexBuffer, m_VertexData);
  Upload(m_IndexBuffer, m_IndexData);
  Upload(m_UniformBuffer, m_UniformData);

  WGPUCommandEncoderDescriptor encoderDesc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
  WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(m_Device, &encoderDesc);

  WGPURenderPassColorAttachment color = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
  color.view = m_FrameView;
  color.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
  color.loadOp = m_bClearPending ? WGPULoadOp_Clear : WGPULoadOp_Load;
  color.storeOp = WGPUStoreOp_Store;
  color.clearValue = m_ClearColor;

  WGPURenderPassDescriptor passDesc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
  passDesc.label = MakeStringView("plUiWebGPU frame");
  passDesc.colorAttachmentCount = 1;
  passDesc.colorAttachments = &color;
  WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);

  const PipelineSet& pipelines = m_PipelineSets[m_uiFramePipelineSet];
  WGPURenderPipeline currentPipeline = nullptr;
  WGPUBindGroup currentTexture = nullptr;
  std::uint32_t uiCurrentUniformOffset = 0xFFFFFFFFu;
  std::uint32_t currentScissor[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};

  for (const CanvasCommand& canvas : m_Canvases)
  {
    if (canvas.m_uiDrawCount == 0)
      continue;

    wgpuRenderPassEncoderSetViewport(pass, canvas.m_Viewport[0], canvas.m_Viewport[1], canvas.m_Viewport[2], canvas.m_Viewport[3], 0.0f, 1.0f);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_VertexBuffer, canvas.m_uiVertexOffset, canvas.m_uiVertexBytes);
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_IndexBuffer, WGPUIndexFormat_Uint32, canvas.m_uiIndexOffset, canvas.m_uiIndexBytes);

    for (std::uint32_t i = canvas.m_uiFirstDraw; i < canvas.m_uiFirstDraw + canvas.m_uiDrawCount; ++i)
    {
      const DrawCommand& draw = m_Draws[i];

      const WGPURenderPipeline pipeline = pipelines.m_Pipelines[draw.m_uiPipeline & 3];
      if (pipeline == nullptr)
        continue;

      if (pipeline != currentPipeline)
      {
        wgpuRenderPassEncoderSetPipeline(pass, pipeline);
        currentPipeline = pipeline;
        // A new pipeline keeps compatible bind groups, but rebinding is cheap and keeps the state obvious.
        uiCurrentUniformOffset = 0xFFFFFFFFu;
        currentTexture = nullptr;
      }

      if (draw.m_uiUniformOffset != uiCurrentUniformOffset)
      {
        wgpuRenderPassEncoderSetBindGroup(pass, 0, m_ConstantsBindGroup, 1, &draw.m_uiUniformOffset);
        uiCurrentUniformOffset = draw.m_uiUniformOffset;
      }

      if (draw.m_TextureBindGroup != currentTexture)
      {
        wgpuRenderPassEncoderSetBindGroup(pass, 1, draw.m_TextureBindGroup, 0, nullptr);
        currentTexture = draw.m_TextureBindGroup;
      }

      if (!std::equal(draw.m_uiScissor, draw.m_uiScissor + 4, currentScissor))
      {
        wgpuRenderPassEncoderSetScissorRect(pass, draw.m_uiScissor[0], draw.m_uiScissor[1], draw.m_uiScissor[2], draw.m_uiScissor[3]);
        std::copy_n(draw.m_uiScissor, 4, currentScissor);
      }

      wgpuRenderPassEncoderDrawIndexed(pass, draw.m_uiIndexCount, 1, draw.m_uiFirstIndex, 0, 0);
    }
  }

  wgpuRenderPassEncoderEnd(pass);
  wgpuRenderPassEncoderRelease(pass);

  WGPUCommandBufferDescriptor commandsDesc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
  WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, &commandsDesc);
  wgpuCommandEncoderRelease(encoder);
  wgpuQueueSubmit(m_Queue, 1, &commands);
  wgpuCommandBufferRelease(commands);

  // Later passes of this frame draw on top of this one.
  m_bClearPending = false;
  m_VertexData.clear();
  m_IndexData.clear();
  m_UniformData.clear();
  m_Canvases.clear();
  m_Draws.clear();

  ReleasePending();
}

void plUiBackendWebGPU::Impl::ReleaseFrameTarget()
{
  if (m_FrameView != nullptr)
    wgpuTextureViewRelease(m_FrameView);
  if (m_FrameTexture != nullptr)
    wgpuTextureRelease(m_FrameTexture);
  m_FrameView = nullptr;
  m_FrameTexture = nullptr;
}

plUiResult plUiBackendWebGPU::EndSwapChainAndPresent(plUiSwapChainId uiSwapChain)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain != uiSwapChain)
    return PLUI_FAILURE;

  impl.FlushFrame();

  // The browser shows the canvas texture once the program returns to the event loop; there is no explicit present.
  impl.ReleaseFrameTarget();
  impl.m_uiActiveSwapChain = plUiInvalidSwapChainId;
  return PLUI_SUCCESS;
}

plUiResult plUiBackendWebGPU::ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image)
{
  Impl& impl = *m_pImpl;
  out_image = plUiReadbackImage();

  SwapChainEntry* pEntry = nullptr;
  if (!impl.m_bInitialized || (pEntry = plUiFind(impl.m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  if (!CanWaitForGpu())
  {
    plUiLog::Warning("UiBackendWebGPU: Readback needs a program linked with Asyncify or JSPI.");
    return PLUI_FAILURE;
  }

  // During a frame the draws so far are submitted first, so the copy sees them. A canvas texture only lives while
  // its frame is open; offscreen targets keep their last frame.
  WGPUTexture source = nullptr;
  if (impl.m_uiActiveSwapChain == uiSwapChain)
  {
    impl.FlushFrame();
    source = impl.m_FrameTexture;
  }
  else
  {
    source = pEntry->m_Texture;
  }

  if (source == nullptr)
    return PLUI_FAILURE;

  const std::uint32_t uiWidth = pEntry->m_Size.width;
  const std::uint32_t uiHeight = pEntry->m_Size.height;
  const std::uint32_t uiRowPitch = static_cast<std::uint32_t>(AlignUp(uiWidth * 4, 256));
  const std::uint32_t uiBytes = uiRowPitch * uiHeight;

  WGPUBufferDescriptor bufferDesc = WGPU_BUFFER_DESCRIPTOR_INIT;
  bufferDesc.label = MakeStringView("plUiWebGPU readback");
  bufferDesc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
  bufferDesc.size = uiBytes;
  WGPUBuffer buffer = wgpuDeviceCreateBuffer(impl.m_Device, &bufferDesc);

  WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(impl.m_Device, nullptr);
  WGPUTexelCopyTextureInfo src = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
  src.texture = source;
  WGPUTexelCopyBufferInfo dst = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
  dst.buffer = buffer;
  dst.layout.bytesPerRow = uiRowPitch;
  dst.layout.rowsPerImage = uiHeight;
  const WGPUExtent3D extent = {uiWidth, uiHeight, 1};
  wgpuCommandEncoderCopyTextureToBuffer(encoder, &src, &dst, &extent);
  WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
  wgpuCommandEncoderRelease(encoder);
  wgpuQueueSubmit(impl.m_Queue, 1, &commands);
  wgpuCommandBufferRelease(commands);

  plUiArray<std::uint8_t> staging;
  staging.resize(uiBytes);
  const bool bRead = plUiWebGPU_ReadBuffer(buffer, uiBytes, staging.data()) != 0;
  wgpuBufferDestroy(buffer);
  wgpuBufferRelease(buffer);
  if (!bRead)
    return PLUI_FAILURE;

  // Canvases may use BGRA; the image is always RGBA, top to bottom.
  const bool bSwapRB = pEntry->m_Format == WGPUTextureFormat_BGRA8Unorm || pEntry->m_Format == WGPUTextureFormat_BGRA8UnormSrgb;
  out_image.m_uiWidth = uiWidth;
  out_image.m_uiHeight = uiHeight;
  out_image.m_Pixels.resize(uiWidth * uiHeight * 4);
  for (std::uint32_t y = 0; y < uiHeight; ++y)
  {
    const std::uint8_t* pSrc = staging.data() + static_cast<size_t>(y) * uiRowPitch;
    std::uint8_t* pDst = out_image.m_Pixels.data() + static_cast<size_t>(y) * uiWidth * 4;
    std::memcpy(pDst, pSrc, uiWidth * 4);
    if (bSwapRB)
    {
      for (std::uint32_t x = 0; x < uiWidth; ++x)
        plUiMath::Swap(pDst[x * 4 + 0], pDst[x * 4 + 2]);
    }
  }

  return PLUI_SUCCESS;
}
