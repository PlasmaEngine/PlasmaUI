// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>

#include <UiBase/UiMath.h>

using namespace plUiDX12;

namespace
{
  D3D12_RECT ClampedScissor(LONG iLeft, LONG iTop, LONG iRight, LONG iBottom, LONG iTargetW, LONG iTargetH)
  {
    D3D12_RECT r = {};
    r.left = plUiMath::Clamp(iLeft, 0L, iTargetW);
    r.top = plUiMath::Clamp(iTop, 0L, iTargetH);
    r.right = plUiMath::Clamp(iRight, 0L, iTargetW);
    r.bottom = plUiMath::Clamp(iBottom, 0L, iTargetH);
    return r;
  }

  bool operator!=(const D3D12_RECT& a, const D3D12_RECT& b)
  {
    return a.left != b.left || a.top != b.top || a.right != b.right || a.bottom != b.bottom;
  }

  /// 2D canvases map canvas pixels to the viewport in the vertex shader, so their matrix is unused (identity).
  /// World-space canvases project through ViewProjection * CanvasToWorld.
  UiDrawRootConstants MakeRootConstants(const plUiViewParams& viewParams)
  {
    UiDrawRootConstants constants = {};
    const plUiMat4 canvasToScreen = viewParams.m_bWorldSpace ? viewParams.m_ViewProjection * viewParams.m_CanvasToWorld : plUiMat4::MakeIdentity();
    std::copy_n(canvasToScreen.m_fElementsCM, 16, constants.m_CanvasToScreen);

    constants.m_ViewportParams[0] = 1.0f / viewParams.m_Viewport.width;
    constants.m_ViewportParams[1] = 1.0f / viewParams.m_Viewport.height;
    constants.m_ViewportParams[2] = viewParams.m_Viewport.x;
    constants.m_ViewportParams[3] = viewParams.m_Viewport.y;
    return constants;
  }
} // namespace

void plUiBackendDX12::SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams)
{
  if (!m_pImpl->m_bInitialized || m_pImpl->m_uiActiveSwapChain == plUiInvalidSwapChainId)
    return;

  if (drawData.m_Vertices.empty() || drawData.m_Indices.empty() || drawData.m_Batches.empty())
    return;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, m_pImpl->m_uiActiveSwapChain)) == nullptr)
    return;

  if (viewParams.m_Viewport.width <= 0.0f || viewParams.m_Viewport.height <= 0.0f)
    return;

  // Copy vertices and indices into this frame's upload rings. Each canvas gets its own 16-byte aligned range.
  FrameContext& frame = m_pImpl->m_Frames[m_pImpl->m_uiFrameIndex];
  const std::uint64_t uiVertexBytes = static_cast<std::uint64_t>(drawData.m_Vertices.size()) * sizeof(plUiVertex);
  const std::uint64_t uiIndexBytes = static_cast<std::uint64_t>(drawData.m_Indices.size()) * sizeof(std::uint32_t);

  if (m_pImpl->EnsureFrameUploadSpace(frame, uiVertexBytes, uiIndexBytes).Failed())
    return;

  const std::uint64_t uiVertexOffset = frame.m_uiVertexOffset;
  const std::uint64_t uiIndexOffset = frame.m_uiIndexOffset;

  std::memcpy(frame.m_pVertexMapped + uiVertexOffset, drawData.m_Vertices.data(), static_cast<size_t>(uiVertexBytes));
  std::memcpy(frame.m_pIndexMapped + uiIndexOffset, drawData.m_Indices.data(), static_cast<size_t>(uiIndexBytes));

  frame.m_uiVertexOffset = AlignUp(uiVertexOffset + uiVertexBytes, 16);
  frame.m_uiIndexOffset = AlignUp(uiIndexOffset + uiIndexBytes, 16);

  // Canvas-wide state
  ID3D12GraphicsCommandList* pCmdList = m_pImpl->m_pCommandList;

  D3D12_VIEWPORT vp = {};
  vp.TopLeftX = viewParams.m_Viewport.x;
  vp.TopLeftY = viewParams.m_Viewport.y;
  vp.Width = viewParams.m_Viewport.width;
  vp.Height = viewParams.m_Viewport.height;
  vp.MinDepth = 0.0f;
  vp.MaxDepth = 1.0f;
  pCmdList->RSSetViewports(1, &vp);

  ID3D12DescriptorHeap* heaps[2] = {m_pImpl->m_pSrvHeap, m_pImpl->m_pSamplerHeap};
  pCmdList->SetDescriptorHeaps(2, heaps);
  pCmdList->SetGraphicsRootSignature(m_pImpl->m_pRootSignature);
  pCmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

  D3D12_VERTEX_BUFFER_VIEW vbv = {};
  vbv.BufferLocation = frame.m_pVertexBuffer->GetGPUVirtualAddress() + uiVertexOffset;
  vbv.SizeInBytes = static_cast<UINT>(uiVertexBytes);
  vbv.StrideInBytes = sizeof(plUiVertex);
  pCmdList->IASetVertexBuffers(0, 1, &vbv);

  D3D12_INDEX_BUFFER_VIEW ibv = {};
  ibv.BufferLocation = frame.m_pIndexBuffer->GetGPUVirtualAddress() + uiIndexOffset;
  ibv.SizeInBytes = static_cast<UINT>(uiIndexBytes);
  ibv.Format = DXGI_FORMAT_R32_UINT;
  pCmdList->IASetIndexBuffer(&ibv);

  UiDrawRootConstants constants = MakeRootConstants(viewParams);
  const LONG iTargetW = static_cast<LONG>(pEntry->m_Size.width);
  const LONG iTargetH = static_cast<LONG>(pEntry->m_Size.height);

  if (viewParams.m_bWorldSpace)
  {
    // A projected canvas cannot use per-batch scissor rects: the scissor covers the viewport and the pixel
    // shader clips against each batch's canvas-space rect, uploaded per batch below.
    const D3D12_RECT fullScissor = ClampedScissor(static_cast<LONG>(plUiMath::Floor(vp.TopLeftX)), static_cast<LONG>(plUiMath::Floor(vp.TopLeftY)),
      static_cast<LONG>(plUiMath::Ceil(vp.TopLeftX + vp.Width)), static_cast<LONG>(plUiMath::Ceil(vp.TopLeftY + vp.Height)), iTargetW, iTargetH);
    pCmdList->RSSetScissorRects(1, &fullScissor);
  }
  else
  {
    pCmdList->SetGraphicsRoot32BitConstants(0, kRootConstantCount, &constants, 0);
  }

  // Per-batch state. Pipeline, scissor, SRV and sampler are only set when they change.
  ID3D12PipelineState* pCurrentPso = nullptr;
  std::uint32_t uiCurrentSrv = plUiInvalidIndex;
  std::uint32_t uiCurrentSampler = plUiInvalidIndex;
  D3D12_RECT currentScissor = {-1, -1, -1, -1};
  plUiTextureId uiLastTextureId = plUiInvalidTextureId;
  TextureEntry* pLastTex = nullptr;

  for (const plUiDrawBatch& batch : drawData.m_Batches)
  {
    if (batch.m_uiIndexCount == 0)
      continue;

    ID3D12PipelineState* pPso = m_pImpl->GetPso(viewParams.m_bWorldSpace, batch.m_bSdfText);
    if (pPso != pCurrentPso)
    {
      pCmdList->SetPipelineState(pPso);
      pCurrentPso = pPso;
    }

    const plUiRectU32& clip = batch.m_ScissorRect;
    if (viewParams.m_bWorldSpace)
    {
      constants.m_ClipRect[0] = static_cast<float>(clip.x);
      constants.m_ClipRect[1] = static_cast<float>(clip.y);
      constants.m_ClipRect[2] = static_cast<float>(clip.x + clip.width);
      constants.m_ClipRect[3] = static_cast<float>(clip.y + clip.height);
      pCmdList->SetGraphicsRoot32BitConstants(0, kRootConstantCount, &constants, 0);
    }
    else
    {
      const D3D12_RECT scissor = ClampedScissor(static_cast<LONG>(clip.x), static_cast<LONG>(clip.y),
        static_cast<LONG>(clip.x + clip.width), static_cast<LONG>(clip.y + clip.height), iTargetW, iTargetH);
      if (scissor.right <= scissor.left || scissor.bottom <= scissor.top)
        continue;

      if (scissor != currentScissor)
      {
        pCmdList->RSSetScissorRects(1, &scissor);
        currentScissor = scissor;
      }
    }

    // Untextured batches and unknown texture IDs sample the white texture in SRV slot 0.
    std::uint32_t uiSrvIndex = 0;
    std::uint32_t uiSamplerIndex = kSamplerLinearClamp;
    if (batch.m_uiTextureId != plUiInvalidTextureId)
    {
      if (batch.m_uiTextureId != uiLastTextureId)
      {
        uiLastTextureId = batch.m_uiTextureId;
        pLastTex = m_pImpl->FindTexture(batch.m_uiTextureId);
        if (pLastTex != nullptr)
          m_pImpl->TransitionResource(pCmdList, pLastTex->m_pResource, pLastTex->m_State, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
      }
      if (pLastTex != nullptr)
      {
        uiSrvIndex = pLastTex->m_uiSrvIndex;
        uiSamplerIndex = (batch.m_bSdfText || pLastTex->m_Desc.m_bLinearFilter) ? kSamplerLinearClamp : kSamplerPointClamp;
      }
    }

    if (uiSrvIndex != uiCurrentSrv)
    {
      pCmdList->SetGraphicsRootDescriptorTable(1, m_pImpl->GetSrvGpuHandle(uiSrvIndex));
      uiCurrentSrv = uiSrvIndex;
    }
    if (uiSamplerIndex != uiCurrentSampler)
    {
      pCmdList->SetGraphicsRootDescriptorTable(2, m_pImpl->GetSamplerGpuHandle(uiSamplerIndex));
      uiCurrentSampler = uiSamplerIndex;
    }
    pCmdList->DrawIndexedInstanced(batch.m_uiIndexCount, 1, batch.m_uiFirstIndex, 0, 0);
  }
}
