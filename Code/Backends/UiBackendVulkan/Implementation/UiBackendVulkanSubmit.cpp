// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendVulkan/Implementation/UiBackendVulkanImpl.h>

#include <UiBase/UiMath.h>

using namespace plUiVulkan;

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

  std::uint64_t AppendAligned(plUiArray<std::uint8_t>& ref_data, const void* pData, std::uint64_t uiBytes)
  {
    const std::uint64_t uiOffset = AlignUp(ref_data.size(), 16);
    ref_data.resize(static_cast<std::uint32_t>(uiOffset + uiBytes));
    std::memcpy(ref_data.data() + uiOffset, pData, static_cast<size_t>(uiBytes));
    return uiOffset;
  }

  VkRect2D ClampScissor(std::int64_t iLeft, std::int64_t iTop, std::int64_t iRight, std::int64_t iBottom, plUiSizeU32 target)
  {
    const std::int64_t l = plUiMath::Clamp<std::int64_t>(iLeft, 0, target.width);
    const std::int64_t t = plUiMath::Clamp<std::int64_t>(iTop, 0, target.height);
    const std::int64_t r = plUiMath::Clamp<std::int64_t>(iRight, 0, target.width);
    const std::int64_t b = plUiMath::Clamp<std::int64_t>(iBottom, 0, target.height);
    VkRect2D rect = {};
    rect.offset = {static_cast<std::int32_t>(l), static_cast<std::int32_t>(t)};
    rect.extent = {static_cast<std::uint32_t>(plUiMath::Max<std::int64_t>(r - l, 0)), static_cast<std::uint32_t>(plUiMath::Max<std::int64_t>(b - t, 0))};
    return rect;
  }

  bool operator==(const VkRect2D& a, const VkRect2D& b)
  {
    return a.offset.x == b.offset.x && a.offset.y == b.offset.y && a.extent.width == b.extent.width && a.extent.height == b.extent.height;
  }
} // namespace

SwapChainImage* plUiBackendVulkan::Impl::GetActiveImage()
{
  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_SwapChains, m_uiActiveSwapChain)) == nullptr || pEntry->m_Images.empty())
    return nullptr;
  return &pEntry->m_Images[pEntry->m_uiCurrentImage];
}

void plUiBackendVulkan::SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams)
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
  const plUiRect& vp = viewParams.m_Viewport;

  CanvasCommand& canvas = impl.m_Canvases.emplace_back();
  canvas.m_uiVertexOffset = AppendAligned(impl.m_VertexData, drawData.m_Vertices.data(), static_cast<std::uint64_t>(drawData.m_Vertices.size()) * sizeof(plUiVertex));
  canvas.m_uiIndexOffset = AppendAligned(impl.m_IndexData, drawData.m_Indices.data(), static_cast<std::uint64_t>(drawData.m_Indices.size()) * sizeof(std::uint32_t));
  canvas.m_uiFirstDraw = impl.m_Draws.size();

  // A negative height flips the viewport, so NDC y points up as on Direct3D and the shaders and world-space matrices
  // stay the same (core since Vulkan 1.1).
  canvas.m_Viewport.x = vp.x;
  canvas.m_Viewport.y = vp.y + vp.height;
  canvas.m_Viewport.width = vp.width;
  canvas.m_Viewport.height = -vp.height;
  canvas.m_Viewport.minDepth = 0.0f;
  canvas.m_Viewport.maxDepth = 1.0f;

  UiDrawConstants constants = MakeConstants(viewParams);

  VkRect2D fullScissor = {};
  std::uint32_t uiCanvasConstants = 0;
  if (viewParams.m_bWorldSpace)
  {
    // A projected canvas cannot use per-batch scissor rects: the scissor covers the viewport and the fragment shader
    // clips against each batch's canvas-space rect, pushed per draw.
    fullScissor = ClampScissor(static_cast<std::int64_t>(plUiMath::Floor(vp.x)), static_cast<std::int64_t>(plUiMath::Floor(vp.y)), static_cast<std::int64_t>(plUiMath::Ceil(vp.x + vp.width)),
      static_cast<std::int64_t>(plUiMath::Ceil(vp.y + vp.height)), target);
  }
  else
  {
    uiCanvasConstants = impl.m_Constants.size();
    impl.m_Constants.push_back(constants);
  }

  for (const plUiDrawBatch& batch : drawData.m_Batches)
  {
    if (batch.m_uiIndexCount == 0)
      continue;

    DrawCommand draw;
    draw.m_uiPipeline = (viewParams.m_bWorldSpace ? 2 : 0) + (batch.m_bSdfText ? 1 : 0);
    draw.m_uiFirstIndex = batch.m_uiFirstIndex;
    draw.m_uiIndexCount = batch.m_uiIndexCount;

    const plUiRectU32& clip = batch.m_ScissorRect;
    if (viewParams.m_bWorldSpace)
    {
      constants.m_ClipRect[0] = static_cast<float>(clip.x);
      constants.m_ClipRect[1] = static_cast<float>(clip.y);
      constants.m_ClipRect[2] = static_cast<float>(clip.x + clip.width);
      constants.m_ClipRect[3] = static_cast<float>(clip.y + clip.height);
      draw.m_uiConstants = impl.m_Constants.size();
      impl.m_Constants.push_back(constants);
      draw.m_Scissor = fullScissor;
    }
    else
    {
      draw.m_uiConstants = uiCanvasConstants;
      draw.m_Scissor = ClampScissor(clip.x, clip.y, static_cast<std::int64_t>(clip.x) + clip.width, static_cast<std::int64_t>(clip.y) + clip.height, target);
    }

    if (draw.m_Scissor.extent.width == 0 || draw.m_Scissor.extent.height == 0)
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
    draw.m_Set = impl.GetDescriptorSet(*pTex, sampler);
    if (draw.m_Set == VK_NULL_HANDLE)
      continue;

    impl.m_Draws.push_back(draw);
  }

  canvas.m_uiDrawCount = impl.m_Draws.size() - canvas.m_uiFirstDraw;
}

void plUiBackendVulkan::Impl::FlushFrame(bool bFinal)
{
  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_SwapChains, m_uiActiveSwapChain)) == nullptr)
    return;

  SwapChainImage* pImage = GetActiveImage();
  if (pImage == nullptr)
    return;

  const bool bPresent = bFinal && !pEntry->m_bOffscreen;
  const bool bRender = !m_Draws.empty() || m_bClearPending;

  // Nothing recorded and nothing to clear: the target keeps what earlier passes drew.
  if (!bRender && !bPresent)
  {
    m_Canvases.clear();
    return;
  }

  FrameContext& frame = m_Frames[m_uiFrameIndex];

  // Copy this flush's vertices and indices behind the ones earlier flushes of the frame submitted. A ring that is too
  // small is replaced; the old one lives until the submissions reading it are done.
  auto Reserve = [this](Buffer& ref_buffer, std::uint64_t& ref_uiOffset, std::uint64_t uiBytes, VkBufferUsageFlags usage) -> bool {
    if (ref_uiOffset + uiBytes <= ref_buffer.m_uiSize)
      return true;

    DeferredRelease release;
    release.m_uiSerial = m_uiLastSubmittedSerial;
    release.m_Buffer = ref_buffer.m_Buffer;
    release.m_Memory = ref_buffer.m_Memory;
    DeferRelease(release);
    ref_buffer = Buffer();
    ref_uiOffset = 0;

    std::uint64_t uiNewSize = 64 * 1024;
    while (uiNewSize < uiBytes * 2)
      uiNewSize *= 2;
    return CreateBuffer(uiNewSize, usage, true, ref_buffer).Succeeded();
  };

  const std::uint64_t uiVertexBytes = AlignUp(m_VertexData.size(), 16);
  const std::uint64_t uiIndexBytes = AlignUp(m_IndexData.size(), 16);
  if (!Reserve(frame.m_VertexBuffer, frame.m_uiVertexOffset, uiVertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) ||
      !Reserve(frame.m_IndexBuffer, frame.m_uiIndexOffset, uiIndexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT))
  {
    plUiLog::Error("UiBackendVulkan: Could not grow the vertex or index buffer; the frame's draws are dropped.");
    m_Draws.clear();
    m_Canvases.clear();
  }

  const std::uint64_t uiVertexBase = frame.m_uiVertexOffset;
  const std::uint64_t uiIndexBase = frame.m_uiIndexOffset;
  if (!m_VertexData.empty() && frame.m_VertexBuffer.m_pMapped != nullptr)
    std::memcpy(frame.m_VertexBuffer.m_pMapped + uiVertexBase, m_VertexData.data(), m_VertexData.size());
  if (!m_IndexData.empty() && frame.m_IndexBuffer.m_pMapped != nullptr)
    std::memcpy(frame.m_IndexBuffer.m_pMapped + uiIndexBase, m_IndexData.data(), m_IndexData.size());
  frame.m_uiVertexOffset += uiVertexBytes;
  frame.m_uiIndexOffset += uiIndexBytes;

  // One command buffer per flush; the frame's pool is reset when the frame context comes round again.
  if (frame.m_uiUsedCommandBuffers == frame.m_CommandBuffers.size())
  {
    VkCommandBufferAllocateInfo alloc = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    alloc.commandPool = frame.m_CommandPool;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = 1;
    VkCommandBuffer newBuffer = VK_NULL_HANDLE;
    vkAllocateCommandBuffers(m_Device, &alloc, &newBuffer);
    frame.m_CommandBuffers.push_back(newBuffer);
  }
  VkCommandBuffer cmd = frame.m_CommandBuffers[frame.m_uiUsedCommandBuffers++];

  VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(cmd, &begin);

  if (bRender)
  {
    // A clear discards what the image held, so it can start from UNDEFINED.
    if (pImage->m_Layout != VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
    {
      ImageBarrier(cmd, pImage->m_Image, m_bClearPending ? VK_IMAGE_LAYOUT_UNDEFINED : pImage->m_Layout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
      pImage->m_Layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    const PipelineSet& pipelines = m_PipelineSets[m_uiFramePipelineSet];

    VkClearValue clearValue = {};
    clearValue.color = m_ClearColor;

    VkRenderPassBeginInfo passInfo = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    passInfo.renderPass = m_bClearPending ? pipelines.m_ClearPass : pipelines.m_LoadPass;
    passInfo.framebuffer = pImage->m_Framebuffer;
    passInfo.renderArea.extent = {pEntry->m_Size.width, pEntry->m_Size.height};
    passInfo.clearValueCount = m_bClearPending ? 1 : 0;
    passInfo.pClearValues = &clearValue;
    vkCmdBeginRenderPass(cmd, &passInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkPipeline currentPipeline = VK_NULL_HANDLE;
    VkDescriptorSet currentSet = VK_NULL_HANDLE;
    std::uint32_t uiCurrentConstants = plUiInvalidIndex;
    VkRect2D currentScissor = {{-1, -1}, {0, 0}};

    for (const CanvasCommand& canvas : m_Canvases)
    {
      if (canvas.m_uiDrawCount == 0)
        continue;

      vkCmdSetViewport(cmd, 0, 1, &canvas.m_Viewport);
      const VkDeviceSize vertexOffset = uiVertexBase + canvas.m_uiVertexOffset;
      vkCmdBindVertexBuffers(cmd, 0, 1, &frame.m_VertexBuffer.m_Buffer, &vertexOffset);
      vkCmdBindIndexBuffer(cmd, frame.m_IndexBuffer.m_Buffer, uiIndexBase + canvas.m_uiIndexOffset, VK_INDEX_TYPE_UINT32);

      for (std::uint32_t i = canvas.m_uiFirstDraw; i < canvas.m_uiFirstDraw + canvas.m_uiDrawCount; ++i)
      {
        const DrawCommand& draw = m_Draws[i];

        const VkPipeline pipeline = pipelines.m_Pipelines[draw.m_uiPipeline & 3];
        if (pipeline != currentPipeline)
        {
          vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
          currentPipeline = pipeline;
        }

        if (draw.m_uiConstants != uiCurrentConstants)
        {
          vkCmdPushConstants(cmd, m_PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(UiDrawConstants), &m_Constants[draw.m_uiConstants]);
          uiCurrentConstants = draw.m_uiConstants;
        }

        if (draw.m_Set != currentSet)
        {
          vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_PipelineLayout, 0, 1, &draw.m_Set, 0, nullptr);
          currentSet = draw.m_Set;
        }

        if (!(draw.m_Scissor == currentScissor))
        {
          vkCmdSetScissor(cmd, 0, 1, &draw.m_Scissor);
          currentScissor = draw.m_Scissor;
        }

        vkCmdDrawIndexed(cmd, draw.m_uiIndexCount, 1, draw.m_uiFirstIndex, 0, 0);
      }
    }

    vkCmdEndRenderPass(cmd);
  }

  VkSemaphore signal = VK_NULL_HANDLE;
  if (bPresent)
  {
    ImageBarrier(cmd, pImage->m_Image, pImage->m_Layout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    pImage->m_Layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    signal = pImage->m_RenderDone;
  }

  vkEndCommandBuffer(cmd);
  frame.m_uiSerial = Submit(cmd, signal);

  // Later passes of this frame draw on top of this one.
  m_bClearPending = false;
  m_VertexData.clear();
  m_IndexData.clear();
  m_Constants.clear();
  m_Canvases.clear();
  m_Draws.clear();
}
