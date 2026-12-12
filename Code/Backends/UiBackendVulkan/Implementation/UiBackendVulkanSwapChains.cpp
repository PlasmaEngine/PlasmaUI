// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendVulkan/Implementation/UiBackendVulkanImpl.h>

#include <UiBase/UiMath.h>

using namespace plUiVulkan;

namespace
{
  /// An sRGB format the surface offers, so blending happens in linear light. Falls back to the first format.
  VkSurfaceFormatKHR PickSurfaceFormat(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface)
  {
    std::uint32_t uiCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &uiCount, nullptr);
    plUiArray<VkSurfaceFormatKHR> formats;
    formats.resize(uiCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &uiCount, formats.data());

    for (VkFormat wanted : {VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB})
    {
      for (const VkSurfaceFormatKHR& format : formats)
      {
        if (format.format == wanted && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
          return format;
      }
    }

    if (formats.empty())
      return {VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};

    plUiLog::Warning("UiBackendVulkan: The window offers no sRGB format; colours will be too dark.");
    return formats[0];
  }

  VkPresentModeKHR PickPresentMode(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, bool bVSync)
  {
    if (bVSync)
      return VK_PRESENT_MODE_FIFO_KHR;

    std::uint32_t uiCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &uiCount, nullptr);
    plUiArray<VkPresentModeKHR> modes;
    modes.resize(uiCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &uiCount, modes.data());

    for (VkPresentModeKHR wanted : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR})
    {
      if (plUiContains(modes, wanted))
        return wanted;
    }
    return VK_PRESENT_MODE_FIFO_KHR;
  }
} // namespace

plUiResult plUiBackendVulkan::Impl::CreateSwapchainImages(SwapChainEntry& ref_entry, plUiSizeU32 size)
{
  ref_entry.m_RequestedSize = size;
  plUiArray<VkImage> images;

  if (ref_entry.m_bOffscreen)
  {
    ref_entry.m_Format = kOffscreenFormat;
    ref_entry.m_Size = size;

    VkImageCreateInfo imageInfo = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = kOffscreenFormat;
    imageInfo.extent = {size.width, size.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkImage image = VK_NULL_HANDLE;
    if (vkCreateImage(m_Device, &imageInfo, nullptr, &image) != VK_SUCCESS)
      return PLUI_FAILURE;

    ref_entry.m_OffscreenMemory = AllocateImageMemory(image);
    if (ref_entry.m_OffscreenMemory == VK_NULL_HANDLE)
    {
      vkDestroyImage(m_Device, image, nullptr);
      return PLUI_FAILURE;
    }
    images.push_back(image);
  }
  else
  {
    VkSurfaceCapabilitiesKHR caps = {};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, ref_entry.m_Surface, &caps);

    // X11 reports the window's size as the current extent; it wins over the requested size, which the host may not
    // have caught up with yet.
    VkExtent2D extent = {size.width, size.height};
    if (caps.currentExtent.width != 0xFFFFFFFFu)
      extent = caps.currentExtent;
    extent.width = plUiMath::Clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    extent.height = plUiMath::Clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    if (extent.width == 0 || extent.height == 0)
      return PLUI_FAILURE; // minimised

    const VkSurfaceFormatKHR surfaceFormat = PickSurfaceFormat(m_PhysicalDevice, ref_entry.m_Surface);
    if (surfaceFormat.format == VK_FORMAT_UNDEFINED)
      return PLUI_FAILURE;

    std::uint32_t uiImageCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0)
      uiImageCount = plUiMath::Min(uiImageCount, caps.maxImageCount);

    ref_entry.m_bCanReadBack = (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;

    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((caps.supportedCompositeAlpha & compositeAlpha) == 0)
    {
      for (VkCompositeAlphaFlagBitsKHR bit : {VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})
      {
        if (caps.supportedCompositeAlpha & bit)
        {
          compositeAlpha = bit;
          break;
        }
      }
    }

    VkSwapchainCreateInfoKHR info = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = ref_entry.m_Surface;
    info.minImageCount = uiImageCount;
    info.imageFormat = surfaceFormat.format;
    info.imageColorSpace = surfaceFormat.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (ref_entry.m_bCanReadBack ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
    info.compositeAlpha = compositeAlpha;
    info.presentMode = PickPresentMode(m_PhysicalDevice, ref_entry.m_Surface, ref_entry.m_bVSync);
    info.clipped = VK_TRUE;
    info.oldSwapchain = ref_entry.m_Swapchain;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    const VkResult result = vkCreateSwapchainKHR(m_Device, &info, nullptr, &swapchain);

    // The old swap chain is retired either way; it goes once the GPU is done with it.
    if (ref_entry.m_Swapchain != VK_NULL_HANDLE)
    {
      DeferredRelease release;
      release.m_uiSerial = m_uiLastSubmittedSerial;
      release.m_Swapchain = ref_entry.m_Swapchain;
      DeferRelease(release);
      ref_entry.m_Swapchain = VK_NULL_HANDLE;
    }

    if (result != VK_SUCCESS)
    {
      plUiLog::Error("UiBackendVulkan: vkCreateSwapchainKHR failed ({}).", ResultToString(result));
      return PLUI_FAILURE;
    }

    ref_entry.m_Swapchain = swapchain;
    ref_entry.m_Format = surfaceFormat.format;
    ref_entry.m_Size = plUiSizeU32(extent.width, extent.height);

    std::uint32_t uiCount = 0;
    vkGetSwapchainImagesKHR(m_Device, swapchain, &uiCount, nullptr);
    images.resize(uiCount);
    vkGetSwapchainImagesKHR(m_Device, swapchain, &uiCount, images.data());
  }

  const std::uint32_t uiSet = GetPipelineSet(ref_entry.m_Format);
  if (uiSet == plUiInvalidIndex)
    return PLUI_FAILURE;

  for (VkImage image : images)
  {
    SwapChainImage& target = ref_entry.m_Images.emplace_back();
    target.m_Image = image;

    VkImageViewCreateInfo viewInfo = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = ref_entry.m_Format;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCreateImageView(m_Device, &viewInfo, nullptr, &target.m_View);

    VkFramebufferCreateInfo fbInfo = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbInfo.renderPass = m_PipelineSets[uiSet].m_LoadPass;
    fbInfo.attachmentCount = 1;
    fbInfo.pAttachments = &target.m_View;
    fbInfo.width = ref_entry.m_Size.width;
    fbInfo.height = ref_entry.m_Size.height;
    fbInfo.layers = 1;
    vkCreateFramebuffer(m_Device, &fbInfo, nullptr, &target.m_Framebuffer);

    if (!ref_entry.m_bOffscreen)
    {
      VkSemaphoreCreateInfo semInfo = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
      vkCreateSemaphore(m_Device, &semInfo, nullptr, &target.m_RenderDone);
    }
  }

  ref_entry.m_uiCurrentImage = 0;
  ref_entry.m_bNeedsRecreate = false;
  return PLUI_SUCCESS;
}

void plUiBackendVulkan::Impl::ReleaseSwapchainImages(SwapChainEntry& ref_entry, bool bDeferred)
{
  for (SwapChainImage& image : ref_entry.m_Images)
  {
    DeferredRelease release;
    release.m_uiSerial = m_uiLastSubmittedSerial;
    release.m_Framebuffer = image.m_Framebuffer;
    release.m_View = image.m_View;
    release.m_Semaphore = image.m_RenderDone;
    if (ref_entry.m_bOffscreen)
      release.m_Image = image.m_Image; // window images belong to the swap chain
    if (bDeferred)
      DeferRelease(release);
    else
      Release(release);
  }
  ref_entry.m_Images.clear();

  if (ref_entry.m_OffscreenMemory != VK_NULL_HANDLE)
  {
    DeferredRelease release;
    release.m_uiSerial = m_uiLastSubmittedSerial;
    release.m_Memory = ref_entry.m_OffscreenMemory;
    if (bDeferred)
      DeferRelease(release);
    else
      Release(release);
    ref_entry.m_OffscreenMemory = VK_NULL_HANDLE;
  }
}

plUiSwapChainId plUiBackendVulkan::CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || size.width == 0 || size.height == 0)
    return plUiInvalidSwapChainId;

  SwapChainEntry entry;
  entry.m_bVSync = bVSync;
  entry.m_bOffscreen = pNativeWindowHandle == nullptr;

  if (!entry.m_bOffscreen)
  {
    entry.m_Window = *static_cast<const plUiNativeWindow*>(pNativeWindowHandle);
    if (entry.m_Window.m_Kind != plUiNativeWindow::Kind::Xcb)
    {
      plUiLog::Error("UiBackendVulkan: Only X11 (XCB) windows are supported; Wayland surfaces come with the native Wayland host.");
      return plUiInvalidSwapChainId;
    }
    if (!impl.m_bHasXcbSurface || !impl.m_bHasSwapchain)
    {
      plUiLog::Error("UiBackendVulkan: The Vulkan driver cannot present to X11 windows (VK_KHR_xcb_surface or VK_KHR_swapchain is missing).");
      return plUiInvalidSwapChainId;
    }

    VkXcbSurfaceCreateInfoKHR surfaceInfo = {VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR};
    surfaceInfo.connection = static_cast<xcb_connection_t*>(entry.m_Window.m_pDisplay);
    surfaceInfo.window = static_cast<xcb_window_t>(entry.m_Window.m_uiWindow);
    const VkResult result = vkCreateXcbSurfaceKHR(impl.m_Instance, &surfaceInfo, nullptr, &entry.m_Surface);
    if (result != VK_SUCCESS)
    {
      plUiLog::Error("UiBackendVulkan: vkCreateXcbSurfaceKHR failed ({}).", ResultToString(result));
      return plUiInvalidSwapChainId;
    }

    VkBool32 bSupported = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(impl.m_PhysicalDevice, impl.m_uiQueueFamily, entry.m_Surface, &bSupported);
    if (!bSupported)
    {
      plUiLog::Error("UiBackendVulkan: '{}' cannot present to this window.", impl.m_sAdapterDescription);
      vkDestroySurfaceKHR(impl.m_Instance, entry.m_Surface, nullptr);
      return plUiInvalidSwapChainId;
    }
  }

  if (impl.CreateSwapchainImages(entry, size).Failed())
  {
    impl.ReleaseSwapchainImages(entry, false);
    if (entry.m_Swapchain != VK_NULL_HANDLE)
      vkDestroySwapchainKHR(impl.m_Device, entry.m_Swapchain, nullptr);
    if (entry.m_Surface != VK_NULL_HANDLE)
      vkDestroySurfaceKHR(impl.m_Instance, entry.m_Surface, nullptr);
    plUiLog::Error("UiBackendVulkan: Could not create a {}x{} {} swap chain.", size.width, size.height, entry.m_bOffscreen ? "offscreen" : "window");
    return plUiInvalidSwapChainId;
  }

  const plUiSwapChainId uiId = impl.m_uiNextSwapChainId++;
  impl.m_SwapChains.insert_or_assign(uiId, std::move(entry));
  return uiId;
}

plUiResult plUiBackendVulkan::ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size)
{
  Impl& impl = *m_pImpl;
  SwapChainEntry* pEntry = nullptr;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain == uiSwapChain || (pEntry = plUiFind(impl.m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  // A minimised window has no size; the swap chain keeps its images until it has one again.
  if (size.width == 0 || size.height == 0)
    return PLUI_FAILURE;

  if (pEntry->m_RequestedSize == size && !pEntry->m_bNeedsRecreate)
    return PLUI_SUCCESS;

  impl.ReleaseSwapchainImages(*pEntry, true);
  if (impl.CreateSwapchainImages(*pEntry, size).Failed())
  {
    pEntry->m_bNeedsRecreate = true;
    return PLUI_FAILURE;
  }
  return PLUI_SUCCESS;
}

plUiSizeU32 plUiBackendVulkan::GetSwapChainSize(plUiSwapChainId uiSwapChain) const
{
  const SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return plUiSizeU32(0, 0);
  return pEntry->m_RequestedSize;
}

void plUiBackendVulkan::DestroySwapChain(plUiSwapChainId uiSwapChain)
{
  Impl& impl = *m_pImpl;
  SwapChainEntry entry;
  if (!impl.m_bInitialized || !plUiTake(impl.m_SwapChains, uiSwapChain, entry))
    return;

  if (impl.m_uiActiveSwapChain == uiSwapChain)
  {
    impl.m_uiActiveSwapChain = plUiInvalidSwapChainId;
    impl.m_Canvases.clear();
    impl.m_Draws.clear();
  }

  // The window may go right after this, so its surface and swap chain go now rather than with the deferred queue.
  vkDeviceWaitIdle(impl.m_Device);
  impl.CollectGarbage();
  impl.ReleaseSwapchainImages(entry, false);
  if (entry.m_Swapchain != VK_NULL_HANDLE)
    vkDestroySwapchainKHR(impl.m_Device, entry.m_Swapchain, nullptr);
  if (entry.m_Surface != VK_NULL_HANDLE)
    vkDestroySurfaceKHR(impl.m_Instance, entry.m_Surface, nullptr);
}

plUiResult plUiBackendVulkan::BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain != plUiInvalidSwapChainId)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(impl.m_SwapChains, uiSwapChain)) == nullptr)
    return PLUI_FAILURE;

  impl.CollectGarbage();

  if (pEntry->m_bNeedsRecreate && !pEntry->m_bOffscreen)
  {
    impl.ReleaseSwapchainImages(*pEntry, true);
    if (impl.CreateSwapchainImages(*pEntry, pEntry->m_RequestedSize).Failed())
    {
      pEntry->m_bNeedsRecreate = true;
      return PLUI_FAILURE;
    }
  }

  // The frame context about to be reused must be done on the GPU.
  impl.m_uiFrameIndex = (impl.m_uiFrameIndex + 1) % kFrameCount;
  FrameContext& frame = impl.m_Frames[impl.m_uiFrameIndex];
  impl.WaitForSerial(frame.m_uiSerial);
  impl.CollectGarbage();
  vkResetCommandPool(impl.m_Device, frame.m_CommandPool, 0);
  frame.m_uiUsedCommandBuffers = 0;
  frame.m_uiVertexOffset = 0;
  frame.m_uiIndexOffset = 0;

  if (!pEntry->m_bOffscreen)
  {
    for (int iAttempt = 0; iAttempt < 2; ++iAttempt)
    {
      VkSemaphore acquired = impl.AcquireSemaphore();
      std::uint32_t uiImage = 0;
      const VkResult result = vkAcquireNextImageKHR(impl.m_Device, pEntry->m_Swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &uiImage);
      if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
      {
        pEntry->m_uiCurrentImage = uiImage;
        impl.m_FrameWaitSemaphore = acquired;
        if (result == VK_SUBOPTIMAL_KHR)
          pEntry->m_bNeedsRecreate = true;
        break;
      }

      // An unsignalled semaphore can go straight back to the pool.
      impl.m_FreeSemaphores.push_back(acquired);

      if (result != VK_ERROR_OUT_OF_DATE_KHR || iAttempt == 1)
      {
        plUiLog::Warning("UiBackendVulkan: vkAcquireNextImageKHR failed ({}).", ResultToString(result));
        pEntry->m_bNeedsRecreate = true;
        return PLUI_FAILURE;
      }

      impl.ReleaseSwapchainImages(*pEntry, true);
      if (impl.CreateSwapchainImages(*pEntry, pEntry->m_RequestedSize).Failed())
      {
        pEntry->m_bNeedsRecreate = true;
        return PLUI_FAILURE;
      }
    }
  }

  impl.m_uiActiveSwapChain = uiSwapChain;
  impl.m_uiFramePipelineSet = impl.GetPipelineSet(pEntry->m_Format);
  impl.m_bClearPending = bClear;
  // Like the DX12 backend's sRGB render target view, the clear colour is linear and stored encoded.
  impl.m_ClearColor.float32[0] = clearColor.r;
  impl.m_ClearColor.float32[1] = clearColor.g;
  impl.m_ClearColor.float32[2] = clearColor.b;
  impl.m_ClearColor.float32[3] = clearColor.a;

  impl.m_VertexData.clear();
  impl.m_IndexData.clear();
  impl.m_Constants.clear();
  impl.m_Canvases.clear();
  impl.m_Draws.clear();
  return PLUI_SUCCESS;
}

plUiResult plUiBackendVulkan::EndSwapChainAndPresent(plUiSwapChainId uiSwapChain)
{
  Impl& impl = *m_pImpl;
  if (!impl.m_bInitialized || impl.m_uiActiveSwapChain != uiSwapChain)
    return PLUI_FAILURE;

  SwapChainEntry* pEntry = nullptr;
  pEntry = plUiFind(impl.m_SwapChains, uiSwapChain);

  impl.FlushFrame(true);
  impl.m_uiActiveSwapChain = plUiInvalidSwapChainId;

  if (pEntry == nullptr || pEntry->m_bOffscreen)
    return PLUI_SUCCESS;

  VkPresentInfoKHR present = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
  present.waitSemaphoreCount = 1;
  present.pWaitSemaphores = &pEntry->m_Images[pEntry->m_uiCurrentImage].m_RenderDone;
  present.swapchainCount = 1;
  present.pSwapchains = &pEntry->m_Swapchain;
  present.pImageIndices = &pEntry->m_uiCurrentImage;

  const VkResult result = vkQueuePresentKHR(impl.m_Queue, &present);
  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
  {
    pEntry->m_bNeedsRecreate = true;
    return PLUI_SUCCESS;
  }
  if (result != VK_SUCCESS)
  {
    plUiLog::Warning("UiBackendVulkan: vkQueuePresentKHR failed ({}).", ResultToString(result));
    pEntry->m_bNeedsRecreate = true;
    return PLUI_FAILURE;
  }
  return PLUI_SUCCESS;
}

plUiResult plUiBackendVulkan::ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image)
{
  Impl& impl = *m_pImpl;
  out_image = plUiReadbackImage();

  SwapChainEntry* pEntry = nullptr;
  if (!impl.m_bInitialized || (pEntry = plUiFind(impl.m_SwapChains, uiSwapChain)) == nullptr || pEntry->m_Images.empty())
    return PLUI_FAILURE;

  const bool bActive = impl.m_uiActiveSwapChain == uiSwapChain;
  if (!pEntry->m_bOffscreen && !bActive)
  {
    plUiLog::Warning("UiBackendVulkan: A window's image can only be read back while its frame is open.");
    return PLUI_FAILURE;
  }
  if (!pEntry->m_bCanReadBack)
  {
    plUiLog::Warning("UiBackendVulkan: The window's swap chain images cannot be copied from on this driver.");
    return PLUI_FAILURE;
  }

  // The draws so far, including a pending clear, are submitted first so the copy sees them.
  if (bActive)
    impl.FlushFrame(false);

  SwapChainImage& image = pEntry->m_Images[pEntry->m_uiCurrentImage];
  if (image.m_Layout == VK_IMAGE_LAYOUT_UNDEFINED)
    return PLUI_FAILURE; // never drawn

  const std::uint32_t uiWidth = pEntry->m_Size.width;
  const std::uint32_t uiHeight = pEntry->m_Size.height;
  const std::uint64_t uiBytes = static_cast<std::uint64_t>(uiWidth) * uiHeight * 4;

  Buffer staging;
  if (impl.CreateBuffer(uiBytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true, staging, true).Failed())
    return PLUI_FAILURE;

  VkBufferImageCopy region = {};
  region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  region.imageExtent = {uiWidth, uiHeight, 1};

  VkCommandBuffer commandBuffer = impl.BeginUpload();
  Impl::ImageBarrier(commandBuffer, image.m_Image, image.m_Layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
  vkCmdCopyImageToBuffer(commandBuffer, image.m_Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.m_Buffer, 1, &region);
  Impl::ImageBarrier(commandBuffer, image.m_Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.m_Layout);
  vkEndCommandBuffer(commandBuffer);

  const std::uint64_t uiSerial = impl.Submit(commandBuffer);
  impl.WaitForSerial(uiSerial);
  vkFreeCommandBuffers(impl.m_Device, impl.m_UploadPool, 1, &commandBuffer);

  // Window images may be BGRA; the image is always RGBA, top to bottom.
  const bool bSwapRB = IsBgra(pEntry->m_Format);
  out_image.m_uiWidth = uiWidth;
  out_image.m_uiHeight = uiHeight;
  out_image.m_Pixels.resize(static_cast<std::uint32_t>(uiBytes));
  std::memcpy(out_image.m_Pixels.data(), staging.m_pMapped, static_cast<size_t>(uiBytes));
  if (bSwapRB)
  {
    std::uint8_t* pPixels = out_image.m_Pixels.data();
    for (std::uint64_t i = 0; i < uiBytes; i += 4)
      plUiMath::Swap(pPixels[i + 0], pPixels[i + 2]);
  }

  impl.DestroyBuffer(staging);
  return PLUI_SUCCESS;
}
