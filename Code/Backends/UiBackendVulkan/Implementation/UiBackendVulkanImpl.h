// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

// Internal to UiBackendVulkan: plUiBackendVulkan::Impl and the types its implementation files share.
//
//   UiBackendVulkan.cpp            Initialize / Shutdown, instance and device, memory, submissions and deferred release
//   UiBackendVulkanPipelines.cpp   render passes, the pipeline layout and the four pipelines per target format
//   UiBackendVulkanTextures.cpp    texture create / update / destroy, descriptor sets and the white fallback texture
//   UiBackendVulkanSwapChains.cpp  window and offscreen swap chains, Begin / End / Present and readback
//   UiBackendVulkanSubmit.cpp      SubmitCanvas and recording the frame into command buffers
//
// Frames are recorded like the WebGPU backend's: SubmitCanvas() only collects canvases and draws, and FlushFrame()
// writes them into a command buffer and submits it when the frame ends, before a texture update (so updates stay
// ordered with the draws, as on DX12) and before a readback. Every queue submission gets a serial and a fence;
// resources the GPU may still use are released once their serial has completed.

#include <UiBase/UiTypes.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiBackendVulkan/UiBackendVulkan.h>

#include <vulkan/vulkan.h>


namespace plUiVulkan
{
  constexpr std::uint32_t kFrameCount = 2; ///< frames in flight, each with its own command pool and vertex / index buffers
  constexpr std::uint64_t kInitialVertexBufferBytes = 256 * 1024;
  constexpr std::uint64_t kInitialIndexBufferBytes = 128 * 1024;
  constexpr std::uint32_t kMaxTextureDescriptorSets = 8192;
  constexpr VkFormat kOffscreenFormat = VK_FORMAT_R8G8B8A8_SRGB;

  /// Push constants of one canvas or world-space batch. Matches UiDrawConstants in Shaders/UiShader.vert and .frag,
  /// and UiDrawRootConstants of the DX12 backend.
  struct UiDrawConstants
  {

    float m_CanvasToScreen[16]; ///< column-major
    float m_ClipRect[4];        ///< world space: canvas-space clip rect (left, top, right, bottom)
    float m_ViewportParams[4];  ///< 1 / width, 1 / height, x, y
  };
  static_assert(sizeof(UiDrawConstants) == 96, "UiDrawConstants must match the GLSL push constant block.");

  inline std::uint64_t AlignUp(std::uint64_t uiValue, std::uint64_t uiAlignment)
  {
    return (uiValue + uiAlignment - 1) & ~(uiAlignment - 1);
  }

  const char* ResultToString(VkResult result);
  VkFormat ToVkFormat(plUiTextureFormat format);
  std::uint32_t GetBytesPerPixel(plUiTextureFormat format);
  bool IsBgra(VkFormat format);

  enum class SamplerKind : std::uint8_t
  {
    Linear = 0,
    Point = 1,
    Count
  };

  /// A buffer with its own memory, persistently mapped when host visible.
  struct Buffer
  {
    VkBuffer m_Buffer = VK_NULL_HANDLE;
    VkDeviceMemory m_Memory = VK_NULL_HANDLE;
    std::uint8_t* m_pMapped = nullptr;
    VkDeviceSize m_uiSize = 0;
  };

  struct TextureEntry
  {
    plUiTextureDesc m_Desc;
    VkImage m_Image = VK_NULL_HANDLE;
    VkDeviceMemory m_Memory = VK_NULL_HANDLE;
    VkImageView m_View = VK_NULL_HANDLE;
    VkDescriptorSet m_Sets[(int)SamplerKind::Count] = {}; ///< allocated on first use
  };

  struct SwapChainImage
  {
    VkImage m_Image = VK_NULL_HANDLE;
    VkImageView m_View = VK_NULL_HANDLE;
    VkFramebuffer m_Framebuffer = VK_NULL_HANDLE;
    VkImageLayout m_Layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkSemaphore m_RenderDone = VK_NULL_HANDLE; ///< window images only: signalled by the frame's last submission
  };

  /// A window swap chain, or a single offscreen render target when m_bOffscreen is set.
  struct SwapChainEntry
  {
    plUiNativeWindow m_Window;
    VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
    VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
    VkDeviceMemory m_OffscreenMemory = VK_NULL_HANDLE;
    VkFormat m_Format = VK_FORMAT_UNDEFINED;
    plUiSizeU32 m_RequestedSize = plUiSizeU32(0, 0); ///< what the owner asked for, reported by GetSwapChainSize()
    plUiSizeU32 m_Size = plUiSizeU32(0, 0);          ///< the images' actual extent
    bool m_bVSync = false;
    bool m_bOffscreen = false;
    bool m_bCanReadBack = true;
    bool m_bNeedsRecreate = false;

    plUiArray<SwapChainImage> m_Images;
    std::uint32_t m_uiCurrentImage = 0;
  };

  /// One indexed draw recorded by SubmitCanvas() and replayed into the render pass when the frame is flushed.
  struct DrawCommand
  {
    std::uint32_t m_uiPipeline = 0; ///< (world space ? 2 : 0) + (SDF text ? 1 : 0)
    std::uint32_t m_uiConstants = 0; ///< index into Impl::m_Constants
    VkDescriptorSet m_Set = VK_NULL_HANDLE;
    VkRect2D m_Scissor = {};
    std::uint32_t m_uiFirstIndex = 0;
    std::uint32_t m_uiIndexCount = 0;
  };

  /// One SubmitCanvas() call: its vertex and index ranges in Impl::m_VertexData / m_IndexData and its draws.
  struct CanvasCommand
  {
    std::uint64_t m_uiVertexOffset = 0;
    std::uint64_t m_uiIndexOffset = 0;
    VkViewport m_Viewport = {};
    std::uint32_t m_uiFirstDraw = 0;
    std::uint32_t m_uiDrawCount = 0;
  };

  /// Per frame in flight: command buffers and the vertex / index rings the frame's submissions read from.
  struct FrameContext
  {
    VkCommandPool m_CommandPool = VK_NULL_HANDLE;
    plUiArray<VkCommandBuffer> m_CommandBuffers;
    std::uint32_t m_uiUsedCommandBuffers = 0;

    Buffer m_VertexBuffer;
    Buffer m_IndexBuffer;
    std::uint64_t m_uiVertexOffset = 0;
    std::uint64_t m_uiIndexOffset = 0;

    std::uint64_t m_uiSerial = 0; ///< serial of the frame's last submission
  };

  /// The four pipelines (2D / world space x shapes / text) and the render passes for one target format.
  struct PipelineSet
  {
    VkFormat m_Format = VK_FORMAT_UNDEFINED;
    VkRenderPass m_LoadPass = VK_NULL_HANDLE;
    VkRenderPass m_ClearPass = VK_NULL_HANDLE;
    VkPipeline m_Pipelines[4] = {};
  };

  struct InFlightSubmission
  {
    VkFence m_Fence = VK_NULL_HANDLE;
    std::uint64_t m_uiSerial = 0;
  };

  /// Objects the GPU may still use, destroyed once submission m_uiSerial has completed. Null handles are skipped.
  struct DeferredRelease
  {
    std::uint64_t m_uiSerial = 0;
    VkBuffer m_Buffer = VK_NULL_HANDLE;
    VkImage m_Image = VK_NULL_HANDLE;
    VkImageView m_View = VK_NULL_HANDLE;
    VkDeviceMemory m_Memory = VK_NULL_HANDLE;
    VkFramebuffer m_Framebuffer = VK_NULL_HANDLE;
    VkSemaphore m_Semaphore = VK_NULL_HANDLE; ///< destroyed
    VkSemaphore m_RecycledSemaphore = VK_NULL_HANDLE; ///< returned to the free list
    VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
    VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
    VkCommandBuffer m_UploadCommandBuffer = VK_NULL_HANDLE;
    VkDescriptorSet m_Sets[(int)SamplerKind::Count] = {};
  };
} // namespace plUiVulkan

struct plUiBackendVulkan::Impl
{
  bool m_bInitialized = false;
  bool m_bValidation = false;
  bool m_bSoftware = false;
  plUiString m_sAdapterDescription;
  std::uint32_t m_uiValidationErrors = 0;

  VkInstance m_Instance = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT m_Messenger = VK_NULL_HANDLE;
  bool m_bHasXcbSurface = false;
  VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
  VkPhysicalDeviceMemoryProperties m_MemoryProperties = {};
  VkDevice m_Device = VK_NULL_HANDLE;
  bool m_bHasSwapchain = false;
  std::uint32_t m_uiQueueFamily = 0;
  VkQueue m_Queue = VK_NULL_HANDLE;

  // Submissions
  std::uint64_t m_uiLastSubmittedSerial = 0;
  std::uint64_t m_uiCompletedSerial = 0;
  plUiArray<plUiVulkan::InFlightSubmission> m_InFlight;
  plUiArray<VkFence> m_FreeFences;
  plUiArray<VkSemaphore> m_FreeSemaphores;
  plUiArray<plUiVulkan::DeferredRelease> m_DeferredReleases;

  // Uploads outside the frame command buffers
  VkCommandPool m_UploadPool = VK_NULL_HANDLE;

  // Pipelines
  VkDescriptorSetLayout m_SetLayout = VK_NULL_HANDLE;
  VkPipelineLayout m_PipelineLayout = VK_NULL_HANDLE;
  VkShaderModule m_VertexShader = VK_NULL_HANDLE;
  VkShaderModule m_FragmentShader = VK_NULL_HANDLE;
  VkSampler m_Samplers[(int)plUiVulkan::SamplerKind::Count] = {};
  VkDescriptorPool m_DescriptorPool = VK_NULL_HANDLE;
  plUiArray<plUiVulkan::PipelineSet> m_PipelineSets;

  // Textures
  plUiVulkan::TextureEntry m_WhiteTexture;
  std::uint64_t m_uiNextTextureId = 1;
  plUiHashMap<plUiTextureId, plUiVulkan::TextureEntry> m_Textures;

  // Swap chains
  std::uint64_t m_uiNextSwapChainId = 1;
  plUiHashMap<plUiSwapChainId, plUiVulkan::SwapChainEntry> m_SwapChains;

  // The open frame
  plUiVulkan::FrameContext m_Frames[plUiVulkan::kFrameCount];
  std::uint32_t m_uiFrameIndex = 0;
  plUiSwapChainId m_uiActiveSwapChain = plUiInvalidSwapChainId;
  std::uint32_t m_uiFramePipelineSet = 0;
  VkSemaphore m_FrameWaitSemaphore = VK_NULL_HANDLE; ///< the image-acquired semaphore the frame's first submission waits on
  bool m_bClearPending = false;
  VkClearColorValue m_ClearColor = {};
  plUiArray<std::uint8_t> m_VertexData;
  plUiArray<std::uint8_t> m_IndexData;
  plUiArray<plUiVulkan::UiDrawConstants> m_Constants;
  plUiArray<plUiVulkan::CanvasCommand> m_Canvases;
  plUiArray<plUiVulkan::DrawCommand> m_Draws;

  // Instance, device and teardown (UiBackendVulkan.cpp)
  plUiResult CreateInstance(bool bEnableDebugLayer);
  plUiResult PickPhysicalDevice();
  plUiResult CreateDevice();
  void ReleaseAll();

  // Memory
  std::int32_t FindMemoryType(std::uint32_t uiTypeBits, VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred = 0) const;
  plUiResult CreateBuffer(VkDeviceSize uiSize, VkBufferUsageFlags usage, bool bHostVisible, plUiVulkan::Buffer& out_buffer, bool bPreferCached = false);
  void DestroyBuffer(plUiVulkan::Buffer& ref_buffer);
  VkDeviceMemory AllocateImageMemory(VkImage image);

  // Submissions and deferred release
  /// Submits one command buffer and returns its serial. A frame's pending image-acquired semaphore is waited on by
  /// the first submission after it was acquired.
  std::uint64_t Submit(VkCommandBuffer commandBuffer, VkSemaphore signalSemaphore = VK_NULL_HANDLE);
  void PollCompleted();
  void WaitForSerial(std::uint64_t uiSerial);
  void CollectGarbage();
  void DeferRelease(const plUiVulkan::DeferredRelease& release);
  void Release(const plUiVulkan::DeferredRelease& release);
  VkSemaphore AcquireSemaphore();

  /// A one-time command buffer from the upload pool, begun. EndUpload() submits it and releases staging with it.
  VkCommandBuffer BeginUpload();
  std::uint64_t EndUpload(VkCommandBuffer commandBuffer, plUiVulkan::Buffer& ref_staging);

  static void ImageBarrier(VkCommandBuffer commandBuffer, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, std::uint32_t uiMipLevels = 1);

  // Pipelines (UiBackendVulkanPipelines.cpp)
  plUiResult CreatePipelineObjects();
  /// Index into m_PipelineSets of the set for format, created on first use. plUiInvalidIndex on failure.
  std::uint32_t GetPipelineSet(VkFormat format);
  void DestroyPipelineObjects();

  // Textures (UiBackendVulkanTextures.cpp)
  plUiResult CreateTextureImage(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData, plUiVulkan::TextureEntry& out_entry);
  VkDescriptorSet GetDescriptorSet(plUiVulkan::TextureEntry& ref_entry, plUiVulkan::SamplerKind sampler);

  // Swap chains (UiBackendVulkanSwapChains.cpp)
  plUiResult CreateSwapchainImages(plUiVulkan::SwapChainEntry& ref_entry, plUiSizeU32 size);
  void ReleaseSwapchainImages(plUiVulkan::SwapChainEntry& ref_entry, bool bDeferred);

  // Frames (UiBackendVulkanSubmit.cpp)
  /// Records and submits what the open frame collected. bFinal also moves a window image to the present layout and
  /// signals its render-done semaphore.
  void FlushFrame(bool bFinal);
  plUiVulkan::SwapChainImage* GetActiveImage();
};
