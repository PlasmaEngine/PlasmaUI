// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiMath.h>

using namespace plUiDX12;

plUiResult plUiBackendDX12::Impl::CreateWhiteTexture()
{
  // Untextured batches sample SRV slot 0, so shapes multiply their colour by white.
  const D3D12_HEAP_PROPERTIES defaultHeap = MakeHeapProperties(D3D12_HEAP_TYPE_DEFAULT);
  const D3D12_RESOURCE_DESC texDesc = MakeTexture2DDesc(1, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM);

  if (FAILED(m_pDevice->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &texDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_pWhiteTexture))))
    return PLUI_FAILURE;

  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
  UINT numRows = 0;
  UINT64 rowSize = 0;
  UINT64 totalBytes = 0;
  m_pDevice->GetCopyableFootprints(&texDesc, 0, 1, 0, &footprint, &numRows, &rowSize, &totalBytes);

  std::uint8_t* pMapped = nullptr;
  ID3D12Resource* pStaging = CreateUploadBuffer(totalBytes, &pMapped);
  if (pStaging == nullptr)
    return PLUI_FAILURE;

  const std::uint8_t whitePixel[4] = {255, 255, 255, 255};
  std::memcpy(pMapped + footprint.Offset, whitePixel, 4);
  pStaging->Unmap(0, nullptr);

  ID3D12GraphicsCommandList* pCmdList = BeginUpload();
  const D3D12_TEXTURE_COPY_LOCATION dstLoc = MakeSubresourceLocation(m_pWhiteTexture, 0);
  const D3D12_TEXTURE_COPY_LOCATION srcLoc = MakeFootprintLocation(pStaging, footprint);
  pCmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

  D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
  TransitionResource(pCmdList, m_pWhiteTexture, state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  EndUpload(pStaging);

  D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
  srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  srvDesc.Texture2D.MipLevels = 1;
  m_pDevice->CreateShaderResourceView(m_pWhiteTexture, &srvDesc, GetSrvCpuHandle(0));

  return PLUI_SUCCESS;
}

plUiTextureId plUiBackendDX12::CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData)
{
  if (!m_pImpl->m_bInitialized || desc.m_uiWidth == 0 || desc.m_uiHeight == 0)
    return plUiInvalidTextureId;

  m_pImpl->CollectGarbage();

  const std::uint32_t uiSrvIndex = m_pImpl->AllocateSrvIndex();
  if (uiSrvIndex == 0)
  {
    plUiLog::Error("UiBackendDX12: Exhausted SRV descriptor heap ({} slots).", kMaxSrvDescriptors);
    return plUiInvalidTextureId;
  }

  const std::uint32_t uiMipLevels = plUiMath::Max(desc.m_uiMipLevels, 1u);
  const DXGI_FORMAT dxgiFormat = ToDxgiFormat(desc.m_Format);
  const std::uint32_t uiBpp = GetBytesPerPixel(desc.m_Format);

  const D3D12_HEAP_PROPERTIES defaultHeap = MakeHeapProperties(D3D12_HEAP_TYPE_DEFAULT);
  const D3D12_RESOURCE_DESC texDesc = MakeTexture2DDesc(desc.m_uiWidth, desc.m_uiHeight, uiMipLevels, dxgiFormat);

  const bool bHasInitialData = !initialData.empty();
  const D3D12_RESOURCE_STATES initialState = bHasInitialData ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_COMMON;

  ID3D12Resource* pResource = nullptr;
  if (FAILED(m_pImpl->m_pDevice->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &texDesc, initialState, nullptr, IID_PPV_ARGS(&pResource))))
  {
    m_pImpl->m_FreeSrvIndices.push_back(uiSrvIndex);
    return plUiInvalidTextureId;
  }

  D3D12_RESOURCE_STATES currentState = initialState;

  if (bHasInitialData)
  {
    plUiSmallArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT, 12> footprints;
    plUiSmallArray<UINT, 12> numRows;
    plUiSmallArray<UINT64, 12> rowSizes;
    footprints.resize(uiMipLevels);
    numRows.resize(uiMipLevels);
    rowSizes.resize(uiMipLevels);
    UINT64 totalBytes = 0;

    m_pImpl->m_pDevice->GetCopyableFootprints(&texDesc, 0, uiMipLevels, 0, footprints.data(), numRows.data(), rowSizes.data(), &totalBytes);

    std::uint8_t* pMapped = nullptr;
    ID3D12Resource* pStaging = m_pImpl->CreateUploadBuffer(totalBytes, &pMapped);
    if (pStaging == nullptr)
    {
      pResource->Release();
      m_pImpl->m_FreeSrvIndices.push_back(uiSrvIndex);
      return plUiInvalidTextureId;
    }

    // Mips without data stay zero. Rows are copied one by one because the GPU row pitch is 256-byte aligned.
    std::memset(pMapped, 0, static_cast<size_t>(totalBytes));

    plUiSmallArray<std::uint32_t, 12> uploadedMips;
    for (const plUiTextureSubresource& sub : initialData)
    {
      if (sub.m_pData == nullptr || sub.m_uiMipLevel >= uiMipLevels)
        continue;

      const std::uint32_t uiMip = sub.m_uiMipLevel;
      const std::uint32_t uiMipW = plUiMath::Max(1u, desc.m_uiWidth >> uiMip);
      const std::uint32_t uiMipH = plUiMath::Max(1u, desc.m_uiHeight >> uiMip);
      const std::uint32_t uiSrcRowPitch = (sub.m_uiRowPitch > 0) ? sub.m_uiRowPitch : (uiMipW * uiBpp);
      const std::uint32_t uiCopyBytes = plUiMath::Min(uiMipW * uiBpp, static_cast<std::uint32_t>(rowSizes[uiMip]));
      const std::uint32_t uiCopyRows = plUiMath::Min(uiMipH, static_cast<std::uint32_t>(numRows[uiMip]));

      const std::uint8_t* pSrc = static_cast<const std::uint8_t*>(sub.m_pData);
      std::uint8_t* pDst = pMapped + footprints[uiMip].Offset;
      for (std::uint32_t y = 0; y < uiCopyRows; ++y)
      {
        std::memcpy(pDst + static_cast<size_t>(y) * footprints[uiMip].Footprint.RowPitch, pSrc + static_cast<size_t>(y) * uiSrcRowPitch, uiCopyBytes);
      }

      uploadedMips.push_back(uiMip);
    }
    pStaging->Unmap(0, nullptr);

    ID3D12GraphicsCommandList* pCmdList = m_pImpl->BeginUpload();
    for (std::uint32_t uiMip : uploadedMips)
    {
      const D3D12_TEXTURE_COPY_LOCATION dstLoc = MakeSubresourceLocation(pResource, uiMip);
      const D3D12_TEXTURE_COPY_LOCATION srcLoc = MakeFootprintLocation(pStaging, footprints[uiMip]);
      pCmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
    }

    m_pImpl->TransitionResource(pCmdList, pResource, currentState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    m_pImpl->EndUpload(pStaging);
  }

  D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
  srvDesc.Format = dxgiFormat;
  srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  srvDesc.Texture2D.MipLevels = uiMipLevels;
  m_pImpl->m_pDevice->CreateShaderResourceView(pResource, &srvDesc, m_pImpl->GetSrvCpuHandle(uiSrvIndex));

  TextureEntry entry;
  entry.m_pResource = pResource;
  entry.m_Desc = desc;
  entry.m_Desc.m_uiMipLevels = uiMipLevels;
  entry.m_uiSrvIndex = uiSrvIndex;
  entry.m_State = currentState;

  std::uint32_t uiSlot = 0;
  if (!m_pImpl->m_FreeTextureSlots.empty())
  {
    uiSlot = m_pImpl->m_FreeTextureSlots.back();
    m_pImpl->m_FreeTextureSlots.pop_back();
  }
  else
  {
    uiSlot = static_cast<std::uint32_t>(m_pImpl->m_TextureSlots.size());
    m_pImpl->m_TextureSlots.emplace_back();
  }

  TextureSlot& slot = m_pImpl->m_TextureSlots[uiSlot];
  slot.m_Entry = entry;
  slot.m_bOccupied = true;
  return MakeTextureId(uiSlot, slot.m_uiGeneration);
}

void plUiBackendDX12::UpdateTexture(plUiTextureId uiTexture, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch)
{
  if (!m_pImpl->m_bInitialized || rect.width == 0 || rect.height == 0 || data.empty())
    return;

  TextureEntry* pEntry = m_pImpl->FindTexture(uiTexture);
  if (pEntry == nullptr || pEntry->m_pResource == nullptr)
    return;

  if (rect.x + rect.width > pEntry->m_Desc.m_uiWidth || rect.y + rect.height > pEntry->m_Desc.m_uiHeight)
    return;

  const std::uint32_t uiBpp = GetBytesPerPixel(pEntry->m_Desc.m_Format);
  const std::uint32_t uiSrcRowPitch = (uiRowPitch > 0) ? uiRowPitch : (rect.width * uiBpp);
  const std::uint32_t uiCopyRowBytes = rect.width * uiBpp;
  const std::uint32_t uiAlignedRowPitch = static_cast<std::uint32_t>(AlignUp(uiCopyRowBytes, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
  const std::uint64_t uiTotalBytes = static_cast<std::uint64_t>(uiAlignedRowPitch) * rect.height;

  std::uint8_t* pMapped = nullptr;
  ID3D12Resource* pStaging = m_pImpl->CreateUploadBuffer(uiTotalBytes, &pMapped);
  if (pStaging == nullptr)
    return;

  // Rows beyond the end of data are left untouched rather than read out of bounds.
  const std::uint8_t* pSrc = data.data();
  for (std::uint32_t y = 0; y < rect.height; ++y)
  {
    const std::uint64_t uiSrcOffset = static_cast<std::uint64_t>(y) * uiSrcRowPitch;
    if (uiSrcOffset + uiCopyRowBytes > data.size())
      break;
    std::memcpy(pMapped + static_cast<size_t>(y) * uiAlignedRowPitch, pSrc + uiSrcOffset, uiCopyRowBytes);
  }
  pStaging->Unmap(0, nullptr);

  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
  footprint.Offset = 0;
  footprint.Footprint.Format = ToDxgiFormat(pEntry->m_Desc.m_Format);
  footprint.Footprint.Width = rect.width;
  footprint.Footprint.Height = rect.height;
  footprint.Footprint.Depth = 1;
  footprint.Footprint.RowPitch = uiAlignedRowPitch;

  ID3D12GraphicsCommandList* pCmdList = m_pImpl->BeginUpload();
  m_pImpl->TransitionResource(pCmdList, pEntry->m_pResource, pEntry->m_State, D3D12_RESOURCE_STATE_COPY_DEST);

  const D3D12_TEXTURE_COPY_LOCATION dstLoc = MakeSubresourceLocation(pEntry->m_pResource, 0);
  const D3D12_TEXTURE_COPY_LOCATION srcLoc = MakeFootprintLocation(pStaging, footprint);
  pCmdList->CopyTextureRegion(&dstLoc, rect.x, rect.y, 0, &srcLoc, nullptr);

  m_pImpl->TransitionResource(pCmdList, pEntry->m_pResource, pEntry->m_State, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  m_pImpl->EndUpload(pStaging);
}

void plUiBackendDX12::DestroyTexture(plUiTextureId uiTexture)
{
  if (!m_pImpl->m_bInitialized || uiTexture == plUiInvalidTextureId)
    return;

  const std::uint32_t uiSlot = static_cast<std::uint32_t>(uiTexture);
  const std::uint32_t uiGeneration = static_cast<std::uint32_t>(uiTexture >> 32);
  if (uiSlot >= m_pImpl->m_TextureSlots.size())
    return;

  TextureSlot& slot = m_pImpl->m_TextureSlots[uiSlot];
  if (!slot.m_bOccupied || slot.m_uiGeneration != uiGeneration)
    return;

  const TextureEntry entry = slot.m_Entry;
  slot.m_Entry = TextureEntry();
  slot.m_bOccupied = false;
  if (++slot.m_uiGeneration == 0)
    slot.m_uiGeneration = 1;
  m_pImpl->m_FreeTextureSlots.push_back(uiSlot);

  // Commands already recorded this frame may still sample the texture, so it and its SRV slot outlive this frame.
  const std::uint64_t uiSafeFence = m_pImpl->m_uiNextFenceValue;
  m_pImpl->DeferRelease(entry.m_pResource, uiSafeFence);
  m_pImpl->m_DeferredSrvFrees.push_back({entry.m_uiSrvIndex, uiSafeFence});
}
