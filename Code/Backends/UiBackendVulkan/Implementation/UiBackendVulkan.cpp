// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendVulkan/Implementation/UiBackendVulkanImpl.h>

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiString.h>
#include <UiBase/UiFile.h>

#include <cstring>

using namespace plUiVulkan;

namespace plUiVulkan
{
  const char* ResultToString(VkResult result)
  {
    switch (result)
    {
      case VK_SUCCESS: return "VK_SUCCESS";
      case VK_NOT_READY: return "VK_NOT_READY";
      case VK_TIMEOUT: return "VK_TIMEOUT";
      case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
      case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
      case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
      case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
      case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
      case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
      case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
      case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
      case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
      case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
      case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
      case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
      default: return "VkResult error";
    }
  }

  VkFormat ToVkFormat(plUiTextureFormat format)
  {
    switch (format)
    {
      case plUiTextureFormat::RGBA8_UNORM_SRGB: return VK_FORMAT_R8G8B8A8_SRGB;
      case plUiTextureFormat::RGBA8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
      case plUiTextureFormat::R8_UNORM: return VK_FORMAT_R8_UNORM;
    }
    return VK_FORMAT_R8G8B8A8_SRGB;
  }

  std::uint32_t GetBytesPerPixel(plUiTextureFormat format)
  {
    return format == plUiTextureFormat::R8_UNORM ? 1 : 4;
  }

  bool IsBgra(VkFormat format)
  {
    return format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_B8G8R8A8_UNORM;
  }
} // namespace plUiVulkan

namespace
{
  VKAPI_ATTR VkBool32 VKAPI_CALL OnDebugMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* pData, void* pUserData)
  {
    auto* pImpl = static_cast<plUiBackendVulkan::Impl*>(pUserData);
    const char* szMessage = (pData != nullptr && pData->pMessage != nullptr) ? pData->pMessage : "";
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
      ++pImpl->m_uiValidationErrors;
      plUiLog::Error("Vulkan: {}", szMessage);
    }
    else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
      plUiLog::Warning("Vulkan: {}", szMessage);
    }
    return VK_FALSE;
  }

  bool HasExtension(const plUiArray<VkExtensionProperties>& extensions, const char* szName)
  {
    for (const VkExtensionProperties& ext : extensions)
    {
      if (std::strcmp(ext.extensionName, szName) == 0)
        return true;
    }
    return false;
  }

  std::int32_t ScoreDeviceType(VkPhysicalDeviceType type)
  {
    switch (type)
    {
      case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
      case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
      case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
      case VK_PHYSICAL_DEVICE_TYPE_CPU: return 1;
      default: return 0;
    }
  }
} // namespace

plUiBackendVulkan::plUiBackendVulkan()
  : m_pImpl(std::make_unique<Impl>())
{
}

plUiBackendVulkan::~plUiBackendVulkan()
{
  Shutdown();
}

plUiResult plUiBackendVulkan::Initialize(bool bEnableDebugLayer)
{
  if (m_pImpl->m_bInitialized)
    return PLUI_SUCCESS;

  if (m_pImpl->CreateInstance(bEnableDebugLayer).Failed() || m_pImpl->PickPhysicalDevice().Failed() || m_pImpl->CreateDevice().Failed() ||
      m_pImpl->CreatePipelineObjects().Failed())
  {
    m_pImpl->ReleaseAll();
    return PLUI_FAILURE;
  }

  for (FrameContext& frame : m_pImpl->m_Frames)
  {
    VkCommandPoolCreateInfo poolInfo = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = m_pImpl->m_uiQueueFamily;
    if (vkCreateCommandPool(m_pImpl->m_Device, &poolInfo, nullptr, &frame.m_CommandPool) != VK_SUCCESS ||
        m_pImpl->CreateBuffer(kInitialVertexBufferBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true, frame.m_VertexBuffer).Failed() ||
        m_pImpl->CreateBuffer(kInitialIndexBufferBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true, frame.m_IndexBuffer).Failed())
    {
      plUiLog::Error("UiBackendVulkan: Could not create the per-frame command pools and buffers.");
      m_pImpl->ReleaseAll();
      return PLUI_FAILURE;
    }
  }

  VkCommandPoolCreateInfo uploadPoolInfo = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  uploadPoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  uploadPoolInfo.queueFamilyIndex = m_pImpl->m_uiQueueFamily;
  if (vkCreateCommandPool(m_pImpl->m_Device, &uploadPoolInfo, nullptr, &m_pImpl->m_UploadPool) != VK_SUCCESS)
  {
    m_pImpl->ReleaseAll();
    return PLUI_FAILURE;
  }

  // Untextured batches sample a 1x1 white texture, so shapes multiply their colour by white.
  plUiTextureDesc whiteDesc;
  whiteDesc.m_uiWidth = 1;
  whiteDesc.m_uiHeight = 1;
  whiteDesc.m_Format = plUiTextureFormat::RGBA8_UNORM;
  const std::uint8_t whitePixel[4] = {255, 255, 255, 255};
  plUiTextureSubresource whiteSub;
  whiteSub.m_pData = whitePixel;
  whiteSub.m_uiRowPitch = 4;
  if (m_pImpl->CreateTextureImage(whiteDesc, std::span(&whiteSub, 1), m_pImpl->m_WhiteTexture).Failed())
  {
    m_pImpl->ReleaseAll();
    return PLUI_FAILURE;
  }

  m_pImpl->m_bInitialized = true;
  plUiLog::Info("UiBackendVulkan: Using {}{}.", m_pImpl->m_sAdapterDescription, m_pImpl->m_bValidation ? " with validation" : "");
  return PLUI_SUCCESS;
}

void plUiBackendVulkan::Shutdown()
{
  if (m_pImpl == nullptr)
    return;
  m_pImpl->ReleaseAll();
}

bool plUiBackendVulkan::IsInitialized() const
{
  return m_pImpl->m_bInitialized;
}

const plUiString& plUiBackendVulkan::GetAdapterDescription() const
{
  return m_pImpl->m_sAdapterDescription;
}

bool plUiBackendVulkan::IsUsingSoftwareAdapter() const
{
  return m_pImpl->m_bSoftware;
}

std::uint32_t plUiBackendVulkan::GetValidationErrorCount() const
{
  return m_pImpl->m_uiValidationErrors;
}

bool plUiBackendVulkan::IsValidationEnabled() const
{
  return m_pImpl->m_bValidation;
}

void plUiBackendVulkan::WaitIdle()
{
  if (m_pImpl->m_Device == VK_NULL_HANDLE)
    return;

  vkDeviceWaitIdle(m_pImpl->m_Device);
  m_pImpl->CollectGarbage();
}

plUiResult plUiBackendVulkan::Impl::CreateInstance(bool bEnableDebugLayer)
{
  std::uint32_t uiApiVersion = VK_API_VERSION_1_0;
  vkEnumerateInstanceVersion(&uiApiVersion);
  if (uiApiVersion < VK_API_VERSION_1_1)
  {
    plUiLog::Error("UiBackendVulkan: The Vulkan loader supports only Vulkan 1.0; 1.1 is needed.");
    return PLUI_FAILURE;
  }

  std::uint32_t uiExtCount = 0;
  vkEnumerateInstanceExtensionProperties(nullptr, &uiExtCount, nullptr);
  plUiArray<VkExtensionProperties> extensions;
  extensions.resize(uiExtCount);
  vkEnumerateInstanceExtensionProperties(nullptr, &uiExtCount, extensions.data());

  plUiSmallArray<const char*, 8> enabledExtensions;
  plUiSmallArray<const char*, 2> enabledLayers;

  // Window surfaces are optional: a machine without a display still renders offscreen.
  if (HasExtension(extensions, VK_KHR_SURFACE_EXTENSION_NAME) && HasExtension(extensions, VK_KHR_XCB_SURFACE_EXTENSION_NAME))
  {
    enabledExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    enabledExtensions.push_back(VK_KHR_XCB_SURFACE_EXTENSION_NAME);
    m_bHasXcbSurface = true;
  }

  if (bEnableDebugLayer)
  {
    std::uint32_t uiLayerCount = 0;
    vkEnumerateInstanceLayerProperties(&uiLayerCount, nullptr);
    plUiArray<VkLayerProperties> layers;
    layers.resize(uiLayerCount);
    vkEnumerateInstanceLayerProperties(&uiLayerCount, layers.data());

    bool bHasLayer = false;
    for (const VkLayerProperties& layer : layers)
      bHasLayer = bHasLayer || std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0;

    if (bHasLayer && HasExtension(extensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
    {
      enabledLayers.push_back("VK_LAYER_KHRONOS_validation");
      enabledExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
      m_bValidation = true;
    }
    else
    {
      plUiLog::Warning("UiBackendVulkan: The Khronos validation layer is not installed; running without it.");
    }
  }

  VkApplicationInfo appInfo = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
  appInfo.pApplicationName = "Plasma UI";
  appInfo.pEngineName = "Plasma UI";
  appInfo.apiVersion = VK_API_VERSION_1_1;

  VkDebugUtilsMessengerCreateInfoEXT messengerInfo = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
  messengerInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  messengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
  messengerInfo.pfnUserCallback = &OnDebugMessage;
  messengerInfo.pUserData = this;

  VkInstanceCreateInfo instanceInfo = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  instanceInfo.pNext = m_bValidation ? &messengerInfo : nullptr;
  instanceInfo.pApplicationInfo = &appInfo;
  instanceInfo.enabledExtensionCount = enabledExtensions.size();
  instanceInfo.ppEnabledExtensionNames = enabledExtensions.data();
  instanceInfo.enabledLayerCount = enabledLayers.size();
  instanceInfo.ppEnabledLayerNames = enabledLayers.data();

  const VkResult result = vkCreateInstance(&instanceInfo, nullptr, &m_Instance);
  if (result != VK_SUCCESS)
  {
    plUiLog::Error("UiBackendVulkan: vkCreateInstance failed ({}). Is a Vulkan driver installed?", ResultToString(result));
    return PLUI_FAILURE;
  }

  if (m_bValidation)
  {
    auto createMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(m_Instance, "vkCreateDebugUtilsMessengerEXT"));
    if (createMessenger != nullptr)
      createMessenger(m_Instance, &messengerInfo, nullptr, &m_Messenger);
  }

  return PLUI_SUCCESS;
}

plUiResult plUiBackendVulkan::Impl::PickPhysicalDevice()
{
  std::uint32_t uiCount = 0;
  vkEnumeratePhysicalDevices(m_Instance, &uiCount, nullptr);
  plUiArray<VkPhysicalDevice> devices;
  devices.resize(uiCount);
  vkEnumeratePhysicalDevices(m_Instance, &uiCount, devices.data());

  const plUiString sWanted(plUiEnvironment::GetVariable("PLUI_VULKAN_DEVICE", ""));

  std::int32_t iBestScore = -1;
  for (VkPhysicalDevice device : devices)
  {
    VkPhysicalDeviceProperties props = {};
    vkGetPhysicalDeviceProperties(device, &props);
    if (props.apiVersion < VK_API_VERSION_1_1)
      continue;

    std::uint32_t uiFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &uiFamilyCount, nullptr);
    plUiArray<VkQueueFamilyProperties> families;
    families.resize(uiFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &uiFamilyCount, families.data());

    std::int32_t iFamily = -1;
    for (std::uint32_t i = 0; i < uiFamilyCount; ++i)
    {
      if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
      {
        iFamily = static_cast<std::int32_t>(i);
        break;
      }
    }
    if (iFamily < 0)
      continue;

    // Drivers that report no Vulkan conformance (such as Dozen, Mesa's layer over Direct3D 12 in WSL) break rules
    // the backend relies on, like sub-rectangle texture copies, so any conformant device wins over them.
    std::int32_t iScore = ScoreDeviceType(props.deviceType);
    if (props.apiVersion >= VK_API_VERSION_1_2)
    {
      VkPhysicalDeviceDriverProperties driverProps = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
      VkPhysicalDeviceProperties2 props2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
      props2.pNext = &driverProps;
      vkGetPhysicalDeviceProperties2(device, &props2);
      if (driverProps.conformanceVersion.major != 0)
        iScore += 10;
    }
    else
    {
      iScore += 10;
    }

    if (!sWanted.empty())
      iScore = plUiString8::FindNoCase(plUiStringView(props.deviceName), sWanted) != plUiStringView::npos ? 100 : -1;

    if (iScore > iBestScore)
    {
      iBestScore = iScore;
      m_PhysicalDevice = device;
      m_uiQueueFamily = static_cast<std::uint32_t>(iFamily);
      m_bSoftware = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
      m_sAdapterDescription = props.deviceName;
    }
  }

  if (m_PhysicalDevice == VK_NULL_HANDLE)
  {
    if (!sWanted.empty())
      plUiLog::Error("UiBackendVulkan: No Vulkan 1.1 device matches PLUI_VULKAN_DEVICE='{}'.", sWanted);
    else
      plUiLog::Error("UiBackendVulkan: No Vulkan 1.1 device with a graphics queue was found.");
    return PLUI_FAILURE;
  }

  // Name the driver too, when the device reports it (Vulkan 1.2 or VK_KHR_driver_properties).
  VkPhysicalDeviceDriverProperties driverProps = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
  VkPhysicalDeviceProperties2 props2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
  VkPhysicalDeviceProperties baseProps = {};
  vkGetPhysicalDeviceProperties(m_PhysicalDevice, &baseProps);
  if (baseProps.apiVersion >= VK_API_VERSION_1_2)
  {
    props2.pNext = &driverProps;
    vkGetPhysicalDeviceProperties2(m_PhysicalDevice, &props2);
    if (driverProps.driverName[0] != '\0' && plUiStringView(baseProps.deviceName).find(driverProps.driverName) == plUiStringView::npos)
    {
      plUiString sDesc;
      sDesc = plUiString8::Format("{} ({})", baseProps.deviceName, driverProps.driverName);
      m_sAdapterDescription = sDesc;
    }
  }

  vkGetPhysicalDeviceMemoryProperties(m_PhysicalDevice, &m_MemoryProperties);
  return PLUI_SUCCESS;
}

plUiResult plUiBackendVulkan::Impl::CreateDevice()
{
  std::uint32_t uiExtCount = 0;
  vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &uiExtCount, nullptr);
  plUiArray<VkExtensionProperties> extensions;
  extensions.resize(uiExtCount);
  vkEnumerateDeviceExtensionProperties(m_PhysicalDevice, nullptr, &uiExtCount, extensions.data());

  plUiSmallArray<const char*, 4> enabledExtensions;
  if (m_bHasXcbSurface && HasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
  {
    enabledExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    m_bHasSwapchain = true;
  }

  const float fPriority = 1.0f;
  VkDeviceQueueCreateInfo queueInfo = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  queueInfo.queueFamilyIndex = m_uiQueueFamily;
  queueInfo.queueCount = 1;
  queueInfo.pQueuePriorities = &fPriority;

  VkDeviceCreateInfo deviceInfo = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  deviceInfo.queueCreateInfoCount = 1;
  deviceInfo.pQueueCreateInfos = &queueInfo;
  deviceInfo.enabledExtensionCount = enabledExtensions.size();
  deviceInfo.ppEnabledExtensionNames = enabledExtensions.data();

  const VkResult result = vkCreateDevice(m_PhysicalDevice, &deviceInfo, nullptr, &m_Device);
  if (result != VK_SUCCESS)
  {
    plUiLog::Error("UiBackendVulkan: vkCreateDevice failed ({}).", ResultToString(result));
    return PLUI_FAILURE;
  }

  vkGetDeviceQueue(m_Device, m_uiQueueFamily, 0, &m_Queue);
  return PLUI_SUCCESS;
}

void plUiBackendVulkan::Impl::ReleaseAll()
{
  if (m_Device != VK_NULL_HANDLE)
  {
    vkDeviceWaitIdle(m_Device);

    plUiArray<plUiSwapChainId> swapChains;
    for (auto it = m_SwapChains.begin(); it != m_SwapChains.end(); ++it)
      swapChains.push_back(it->first);
    for (plUiSwapChainId id : swapChains)
    {
      SwapChainEntry& entry = m_SwapChains[id];
      ReleaseSwapchainImages(entry, false);
      if (entry.m_Swapchain != VK_NULL_HANDLE)
        vkDestroySwapchainKHR(m_Device, entry.m_Swapchain, nullptr);
      if (entry.m_Surface != VK_NULL_HANDLE)
        vkDestroySurfaceKHR(m_Instance, entry.m_Surface, nullptr);
    }
    m_SwapChains.clear();

    for (auto it = m_Textures.begin(); it != m_Textures.end(); ++it)
    {
      vkDestroyImageView(m_Device, it->second.m_View, nullptr);
      vkDestroyImage(m_Device, it->second.m_Image, nullptr);
      vkFreeMemory(m_Device, it->second.m_Memory, nullptr);
    }
    m_Textures.clear();

    vkDestroyImageView(m_Device, m_WhiteTexture.m_View, nullptr);
    vkDestroyImage(m_Device, m_WhiteTexture.m_Image, nullptr);
    vkFreeMemory(m_Device, m_WhiteTexture.m_Memory, nullptr);
    m_WhiteTexture = TextureEntry();

    m_uiCompletedSerial = m_uiLastSubmittedSerial;
    for (const DeferredRelease& release : m_DeferredReleases)
      Release(release);
    m_DeferredReleases.clear();

    for (const InFlightSubmission& submission : m_InFlight)
      vkDestroyFence(m_Device, submission.m_Fence, nullptr);
    m_InFlight.clear();
    for (VkFence fence : m_FreeFences)
      vkDestroyFence(m_Device, fence, nullptr);
    m_FreeFences.clear();
    for (VkSemaphore semaphore : m_FreeSemaphores)
      vkDestroySemaphore(m_Device, semaphore, nullptr);
    m_FreeSemaphores.clear();

    for (FrameContext& frame : m_Frames)
    {
      DestroyBuffer(frame.m_VertexBuffer);
      DestroyBuffer(frame.m_IndexBuffer);
      if (frame.m_CommandPool != VK_NULL_HANDLE)
        vkDestroyCommandPool(m_Device, frame.m_CommandPool, nullptr);
      frame = FrameContext();
    }

    if (m_UploadPool != VK_NULL_HANDLE)
      vkDestroyCommandPool(m_Device, m_UploadPool, nullptr);
    m_UploadPool = VK_NULL_HANDLE;

    DestroyPipelineObjects();

    vkDestroyDevice(m_Device, nullptr);
    m_Device = VK_NULL_HANDLE;
  }

  if (m_Messenger != VK_NULL_HANDLE)
  {
    auto destroyMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(m_Instance, "vkDestroyDebugUtilsMessengerEXT"));
    if (destroyMessenger != nullptr)
      destroyMessenger(m_Instance, m_Messenger, nullptr);
    m_Messenger = VK_NULL_HANDLE;
  }

  if (m_Instance != VK_NULL_HANDLE)
  {
    vkDestroyInstance(m_Instance, nullptr);
    m_Instance = VK_NULL_HANDLE;
  }

  m_PhysicalDevice = VK_NULL_HANDLE;
  m_Queue = VK_NULL_HANDLE;
  m_bHasXcbSurface = false;
  m_bHasSwapchain = false;
  m_bInitialized = false;
  m_uiActiveSwapChain = plUiInvalidSwapChainId;
  m_FrameWaitSemaphore = VK_NULL_HANDLE;
  m_uiLastSubmittedSerial = 0;
  m_uiCompletedSerial = 0;
  m_VertexData.clear();
  m_IndexData.clear();
  m_Constants.clear();
  m_Canvases.clear();
  m_Draws.clear();
}

std::int32_t plUiBackendVulkan::Impl::FindMemoryType(std::uint32_t uiTypeBits, VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred) const
{
  for (int pass = 0; pass < 2; ++pass)
  {
    const VkMemoryPropertyFlags wanted = pass == 0 ? (required | preferred) : required;
    for (std::uint32_t i = 0; i < m_MemoryProperties.memoryTypeCount; ++i)
    {
      if ((uiTypeBits & (1u << i)) != 0 && (m_MemoryProperties.memoryTypes[i].propertyFlags & wanted) == wanted)
        return static_cast<std::int32_t>(i);
    }
  }
  return -1;
}

plUiResult plUiBackendVulkan::Impl::CreateBuffer(VkDeviceSize uiSize, VkBufferUsageFlags usage, bool bHostVisible, Buffer& out_buffer, bool bPreferCached)
{
  out_buffer = Buffer();

  VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  info.size = plUiMath::Max<VkDeviceSize>(uiSize, 16);
  info.usage = usage;
  info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  if (vkCreateBuffer(m_Device, &info, nullptr, &out_buffer.m_Buffer) != VK_SUCCESS)
    return PLUI_FAILURE;

  VkMemoryRequirements req = {};
  vkGetBufferMemoryRequirements(m_Device, out_buffer.m_Buffer, &req);

  const VkMemoryPropertyFlags required = bHostVisible ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  const std::int32_t iType = FindMemoryType(req.memoryTypeBits, required, bPreferCached ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0);

  VkMemoryAllocateInfo alloc = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  alloc.allocationSize = req.size;
  alloc.memoryTypeIndex = static_cast<std::uint32_t>(iType);
  if (iType < 0 || vkAllocateMemory(m_Device, &alloc, nullptr, &out_buffer.m_Memory) != VK_SUCCESS)
  {
    vkDestroyBuffer(m_Device, out_buffer.m_Buffer, nullptr);
    out_buffer = Buffer();
    plUiLog::Error("UiBackendVulkan: Could not allocate {} bytes of buffer memory.", static_cast<std::uint64_t>(req.size));
    return PLUI_FAILURE;
  }

  vkBindBufferMemory(m_Device, out_buffer.m_Buffer, out_buffer.m_Memory, 0);
  out_buffer.m_uiSize = info.size;

  if (bHostVisible)
  {
    void* pMapped = nullptr;
    vkMapMemory(m_Device, out_buffer.m_Memory, 0, VK_WHOLE_SIZE, 0, &pMapped);
    out_buffer.m_pMapped = static_cast<std::uint8_t*>(pMapped);
  }
  return PLUI_SUCCESS;
}

void plUiBackendVulkan::Impl::DestroyBuffer(Buffer& ref_buffer)
{
  if (m_Device == VK_NULL_HANDLE)
    return;
  if (ref_buffer.m_Buffer != VK_NULL_HANDLE)
    vkDestroyBuffer(m_Device, ref_buffer.m_Buffer, nullptr);
  if (ref_buffer.m_Memory != VK_NULL_HANDLE)
    vkFreeMemory(m_Device, ref_buffer.m_Memory, nullptr);
  ref_buffer = Buffer();
}

VkDeviceMemory plUiBackendVulkan::Impl::AllocateImageMemory(VkImage image)
{
  VkMemoryRequirements req = {};
  vkGetImageMemoryRequirements(m_Device, image, &req);
  const std::int32_t iType = FindMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (iType < 0)
    return VK_NULL_HANDLE;

  VkMemoryAllocateInfo alloc = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  alloc.allocationSize = req.size;
  alloc.memoryTypeIndex = static_cast<std::uint32_t>(iType);

  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (vkAllocateMemory(m_Device, &alloc, nullptr, &memory) != VK_SUCCESS)
    return VK_NULL_HANDLE;

  vkBindImageMemory(m_Device, image, memory, 0);
  return memory;
}

std::uint64_t plUiBackendVulkan::Impl::Submit(VkCommandBuffer commandBuffer, VkSemaphore signalSemaphore)
{
  VkFence fence = VK_NULL_HANDLE;
  if (!m_FreeFences.empty())
  {
    fence = m_FreeFences.back();
    m_FreeFences.pop_back();
    vkResetFences(m_Device, 1, &fence);
  }
  else
  {
    VkFenceCreateInfo fenceInfo = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    vkCreateFence(m_Device, &fenceInfo, nullptr, &fence);
  }

  const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &commandBuffer;

  const VkSemaphore waitSemaphore = m_FrameWaitSemaphore;
  if (waitSemaphore != VK_NULL_HANDLE)
  {
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &waitSemaphore;
    submit.pWaitDstStageMask = &waitStage;
    m_FrameWaitSemaphore = VK_NULL_HANDLE;
  }
  if (signalSemaphore != VK_NULL_HANDLE)
  {
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &signalSemaphore;
  }

  const VkResult result = vkQueueSubmit(m_Queue, 1, &submit, fence);
  if (result != VK_SUCCESS)
    plUiLog::Error("UiBackendVulkan: vkQueueSubmit failed ({}).", ResultToString(result));

  const std::uint64_t uiSerial = ++m_uiLastSubmittedSerial;
  m_InFlight.push_back({fence, uiSerial});

  // The acquire semaphore can be reused once this submission, which waited on it, has finished.
  if (waitSemaphore != VK_NULL_HANDLE)
  {
    DeferredRelease release;
    release.m_uiSerial = uiSerial;
    release.m_RecycledSemaphore = waitSemaphore;
    m_DeferredReleases.push_back(release);
  }
  return uiSerial;
}

void plUiBackendVulkan::Impl::PollCompleted()
{
  while (!m_InFlight.empty())
  {
    const InFlightSubmission& oldest = m_InFlight[0];
    if (vkGetFenceStatus(m_Device, oldest.m_Fence) != VK_SUCCESS)
      break;

    m_uiCompletedSerial = oldest.m_uiSerial;
    m_FreeFences.push_back(oldest.m_Fence);
    m_InFlight.erase(m_InFlight.begin() + 0);
  }
}

void plUiBackendVulkan::Impl::WaitForSerial(std::uint64_t uiSerial)
{
  while (m_uiCompletedSerial < uiSerial && !m_InFlight.empty())
  {
    vkWaitForFences(m_Device, 1, &m_InFlight[0].m_Fence, VK_TRUE, UINT64_MAX);
    PollCompleted();
  }
}

void plUiBackendVulkan::Impl::CollectGarbage()
{
  PollCompleted();
  for (std::uint32_t i = 0; i < m_DeferredReleases.size();)
  {
    if (m_DeferredReleases[i].m_uiSerial <= m_uiCompletedSerial)
    {
      Release(m_DeferredReleases[i]);
      plUiRemoveAtSwap(m_DeferredReleases, i);
    }
    else
    {
      ++i;
    }
  }
}

void plUiBackendVulkan::Impl::DeferRelease(const DeferredRelease& release)
{
  m_DeferredReleases.push_back(release);
}

void plUiBackendVulkan::Impl::Release(const DeferredRelease& release)
{
  if (release.m_Framebuffer != VK_NULL_HANDLE)
    vkDestroyFramebuffer(m_Device, release.m_Framebuffer, nullptr);
  if (release.m_View != VK_NULL_HANDLE)
    vkDestroyImageView(m_Device, release.m_View, nullptr);
  if (release.m_Image != VK_NULL_HANDLE)
    vkDestroyImage(m_Device, release.m_Image, nullptr);
  if (release.m_Buffer != VK_NULL_HANDLE)
    vkDestroyBuffer(m_Device, release.m_Buffer, nullptr);
  if (release.m_Memory != VK_NULL_HANDLE)
    vkFreeMemory(m_Device, release.m_Memory, nullptr);
  if (release.m_Semaphore != VK_NULL_HANDLE)
    vkDestroySemaphore(m_Device, release.m_Semaphore, nullptr);
  if (release.m_RecycledSemaphore != VK_NULL_HANDLE)
    m_FreeSemaphores.push_back(release.m_RecycledSemaphore);
  if (release.m_Swapchain != VK_NULL_HANDLE)
    vkDestroySwapchainKHR(m_Device, release.m_Swapchain, nullptr);
  if (release.m_Surface != VK_NULL_HANDLE)
    vkDestroySurfaceKHR(m_Instance, release.m_Surface, nullptr);
  if (release.m_UploadCommandBuffer != VK_NULL_HANDLE)
    vkFreeCommandBuffers(m_Device, m_UploadPool, 1, &release.m_UploadCommandBuffer);
  for (VkDescriptorSet set : release.m_Sets)
  {
    if (set != VK_NULL_HANDLE)
      vkFreeDescriptorSets(m_Device, m_DescriptorPool, 1, &set);
  }
}

VkSemaphore plUiBackendVulkan::Impl::AcquireSemaphore()
{
  if (!m_FreeSemaphores.empty())
  {
    VkSemaphore semaphore = m_FreeSemaphores.back();
    m_FreeSemaphores.pop_back();
    return semaphore;
  }

  VkSemaphoreCreateInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  VkSemaphore semaphore = VK_NULL_HANDLE;
  vkCreateSemaphore(m_Device, &info, nullptr, &semaphore);
  return semaphore;
}

VkCommandBuffer plUiBackendVulkan::Impl::BeginUpload()
{
  VkCommandBufferAllocateInfo alloc = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  alloc.commandPool = m_UploadPool;
  alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc.commandBufferCount = 1;

  VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
  if (vkAllocateCommandBuffers(m_Device, &alloc, &commandBuffer) != VK_SUCCESS)
    return VK_NULL_HANDLE;

  VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(commandBuffer, &begin);
  return commandBuffer;
}

std::uint64_t plUiBackendVulkan::Impl::EndUpload(VkCommandBuffer commandBuffer, Buffer& ref_staging)
{
  vkEndCommandBuffer(commandBuffer);
  const std::uint64_t uiSerial = Submit(commandBuffer);

  DeferredRelease release;
  release.m_uiSerial = uiSerial;
  release.m_Buffer = ref_staging.m_Buffer;
  release.m_Memory = ref_staging.m_Memory;
  release.m_UploadCommandBuffer = commandBuffer;
  DeferRelease(release);
  ref_staging = Buffer();
  return uiSerial;
}

void plUiBackendVulkan::Impl::ImageBarrier(VkCommandBuffer commandBuffer, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout, std::uint32_t uiMipLevels)
{
  // UI frames are small; a full barrier keeps every transition correct without tracking stages per use.
  VkImageMemoryBarrier barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
  barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
  barrier.oldLayout = oldLayout;
  barrier.newLayout = newLayout;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.image = image;
  barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  barrier.subresourceRange.levelCount = uiMipLevels;
  barrier.subresourceRange.layerCount = 1;
  vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}
