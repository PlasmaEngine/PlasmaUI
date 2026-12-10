// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendVulkan/Implementation/UiBackendVulkanImpl.h>

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiMath.h>

using namespace plUiVulkan;

plUiResult plUiBackendVulkan::Impl::CreateTextureImage(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData, TextureEntry& out_entry)
{
  out_entry = TextureEntry();
  out_entry.m_Desc = desc;
  out_entry.m_Desc.m_uiMipLevels = plUiMath::Max(desc.m_uiMipLevels, 1u);

  const std::uint32_t uiMipLevels = out_entry.m_Desc.m_uiMipLevels;
  const VkFormat format = ToVkFormat(desc.m_Format);
  const std::uint32_t uiBpp = GetBytesPerPixel(desc.m_Format);

  VkImageCreateInfo imageInfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  imageInfo.imageType = VK_IMAGE_TYPE_2D;
  imageInfo.format = format;
  imageInfo.extent = {desc.m_uiWidth, desc.m_uiHeight, 1};
  imageInfo.mipLevels = uiMipLevels;
  imageInfo.arrayLayers = 1;
  imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
  imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
  imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  if (vkCreateImage(m_Device, &imageInfo, nullptr, &out_entry.m_Image) != VK_SUCCESS)
    return PLUI_FAILURE;

  out_entry.m_Memory = AllocateImageMemory(out_entry.m_Image);
  if (out_entry.m_Memory == VK_NULL_HANDLE)
  {
    vkDestroyImage(m_Device, out_entry.m_Image, nullptr);
    out_entry = TextureEntry();
    plUiLog::Error("UiBackendVulkan: Could not allocate memory for a {}x{} texture.", desc.m_uiWidth, desc.m_uiHeight);
    return PLUI_FAILURE;
  }

  VkImageViewCreateInfo viewInfo = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  viewInfo.image = out_entry.m_Image;
  viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
  viewInfo.format = format;
  viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, uiMipLevels, 0, 1};
  vkCreateImageView(m_Device, &viewInfo, nullptr, &out_entry.m_View);

  // Every mip is uploaded, the ones without data as zeros, so a new texture never shows stale memory (the DX12
  // backend's committed resources start zeroed too).
  plUiSmallArray<VkBufferImageCopy, 12> regions;
  std::uint64_t uiTotalBytes = 0;
  for (std::uint32_t uiMip = 0; uiMip < uiMipLevels; ++uiMip)
  {
    const std::uint32_t uiMipW = plUiMath::Max(1u, desc.m_uiWidth >> uiMip);
    const std::uint32_t uiMipH = plUiMath::Max(1u, desc.m_uiHeight >> uiMip);
    VkBufferImageCopy& region = regions.emplace_back();
    region = {};
    region.bufferOffset = uiTotalBytes;
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, uiMip, 0, 1};
    region.imageExtent = {uiMipW, uiMipH, 1};
    uiTotalBytes = AlignUp(uiTotalBytes + static_cast<std::uint64_t>(uiMipW) * uiMipH * uiBpp, 16);
  }

  Buffer staging;
  if (CreateBuffer(uiTotalBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging).Failed())
  {
    vkDestroyImageView(m_Device, out_entry.m_View, nullptr);
    vkDestroyImage(m_Device, out_entry.m_Image, nullptr);
    vkFreeMemory(m_Device, out_entry.m_Memory, nullptr);
    out_entry = TextureEntry();
    return PLUI_FAILURE;
  }

  std::memset(staging.m_pMapped, 0, static_cast<size_t>(uiTotalBytes));
  for (const plUiTextureSubresource& sub : initialData)
  {
    if (sub.m_pData == nullptr || sub.m_uiMipLevel >= uiMipLevels)
      continue;

    const VkBufferImageCopy& region = regions[sub.m_uiMipLevel];
    const std::uint32_t uiRowBytes = region.imageExtent.width * uiBpp;
    const std::uint32_t uiSrcPitch = sub.m_uiRowPitch > 0 ? sub.m_uiRowPitch : uiRowBytes;
    const std::uint8_t* pSrc = static_cast<const std::uint8_t*>(sub.m_pData);
    for (std::uint32_t y = 0; y < region.imageExtent.height; ++y)
      std::memcpy(staging.m_pMapped + region.bufferOffset + static_cast<size_t>(y) * uiRowBytes, pSrc + static_cast<size_t>(y) * uiSrcPitch, uiRowBytes);
  }

  VkCommandBuffer commandBuffer = BeginUpload();
  ImageBarrier(commandBuffer, out_entry.m_Image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, uiMipLevels);
  vkCmdCopyBufferToImage(commandBuffer, staging.m_Buffer, out_entry.m_Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, regions.size(), regions.data());
  ImageBarrier(commandBuffer, out_entry.m_Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, uiMipLevels);
  EndUpload(commandBuffer, staging);
  return PLUI_SUCCESS;
}

VkDescriptorSet plUiBackendVulkan::Impl::GetDescriptorSet(TextureEntry& ref_entry, SamplerKind sampler)
{
  VkDescriptorSet& set = ref_entry.m_Sets[(int)sampler];
  if (set != VK_NULL_HANDLE)
    return set;

  VkDescriptorSetAllocateInfo alloc = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
  alloc.descriptorPool = m_DescriptorPool;
  alloc.descriptorSetCount = 1;
  alloc.pSetLayouts = &m_SetLayout;
  if (vkAllocateDescriptorSets(m_Device, &alloc, &set) != VK_SUCCESS)
  {
    plUiLog::Error("UiBackendVulkan: Exhausted the texture descriptor pool ({} sets).", kMaxTextureDescriptorSets);
    set = VK_NULL_HANDLE;
    return VK_NULL_HANDLE;
  }

  VkDescriptorImageInfo imageInfo = {};
  imageInfo.sampler = m_Samplers[(int)sampler];
  imageInfo.imageView = ref_entry.m_View;
  imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

  VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  write.dstSet = set;
  write.dstBinding = 0;
  write.descriptorCount = 1;
  write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  write.pImageInfo = &imageInfo;
  vkUpdateDescriptorSets(m_Device, 1, &write, 0, nullptr);
  return set;
}

plUiTextureId plUiBackendVulkan::CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData)
{
  if (!m_pImpl->m_bInitialized || desc.m_uiWidth == 0 || desc.m_uiHeight == 0)
    return plUiInvalidTextureId;

  m_pImpl->CollectGarbage();

  TextureEntry entry;
  if (m_pImpl->CreateTextureImage(desc, initialData, entry).Failed())
    return plUiInvalidTextureId;

  const plUiTextureId uiId = m_pImpl->m_uiNextTextureId++;
  m_pImpl->m_Textures.insert_or_assign(uiId, entry);
  return uiId;
}

void plUiBackendVulkan::UpdateTexture(plUiTextureId uiTexture, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || rect.width == 0 || rect.height == 0 || data.empty())
    return;

  TextureEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(impl.m_Textures, uiTexture)) == nullptr)
    return;

  if (rect.x + rect.width > pEntry->m_Desc.m_uiWidth || rect.y + rect.height > pEntry->m_Desc.m_uiHeight)
    return;

  // Draws recorded so far in an open frame sample the old texels, as on DX12, where the copy is recorded in order.
  if (!impl.m_Draws.empty())
    impl.FlushFrame(false);

  const std::uint32_t uiBpp = GetBytesPerPixel(pEntry->m_Desc.m_Format);
  const std::uint32_t uiRowBytes = rect.width * uiBpp;
  const std::uint32_t uiSrcPitch = uiRowPitch > 0 ? uiRowPitch : uiRowBytes;

  Buffer staging;
  if (impl.CreateBuffer(static_cast<std::uint64_t>(uiRowBytes) * rect.height, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging).Failed())
    return;

  // Rows beyond the end of data are left zero rather than read out of bounds.
  std::memset(staging.m_pMapped, 0, static_cast<size_t>(staging.m_uiSize));
  for (std::uint32_t y = 0; y < rect.height; ++y)
  {
    const std::uint64_t uiSrcOffset = static_cast<std::uint64_t>(y) * uiSrcPitch;
    if (uiSrcOffset + uiRowBytes > data.size())
      break;
    std::memcpy(staging.m_pMapped + static_cast<size_t>(y) * uiRowBytes, data.data() + uiSrcOffset, uiRowBytes);
  }

  VkBufferImageCopy region = {};
  region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  region.imageOffset = {static_cast<std::int32_t>(rect.x), static_cast<std::int32_t>(rect.y), 0};
  region.imageExtent = {rect.width, rect.height, 1};

  VkCommandBuffer commandBuffer = impl.BeginUpload();
  Impl::ImageBarrier(commandBuffer, pEntry->m_Image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, pEntry->m_Desc.m_uiMipLevels);
  vkCmdCopyBufferToImage(commandBuffer, staging.m_Buffer, pEntry->m_Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
  Impl::ImageBarrier(commandBuffer, pEntry->m_Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, pEntry->m_Desc.m_uiMipLevels);
  impl.EndUpload(commandBuffer, staging);
}

void plUiBackendVulkan::DestroyTexture(plUiTextureId uiTexture)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || uiTexture == plUiInvalidTextureId)
    return;

  TextureEntry entry;
  if (!plUiTake(impl.m_Textures, uiTexture, entry))
    return;

  // Draws recorded in this frame may sample it: they are submitted first, and the texture outlives every submission
  // so far.
  if (!impl.m_Draws.empty())
    impl.FlushFrame(false);

  DeferredRelease release;
  release.m_uiSerial = impl.m_uiLastSubmittedSerial;
  release.m_Image = entry.m_Image;
  release.m_View = entry.m_View;
  release.m_Memory = entry.m_Memory;
  for (int i = 0; i < (int)SamplerKind::Count; ++i)
    release.m_Sets[i] = entry.m_Sets[i];
  impl.DeferRelease(release);
}
