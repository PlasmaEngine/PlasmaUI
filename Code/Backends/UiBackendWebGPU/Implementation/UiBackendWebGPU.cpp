// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendWebGPU/Implementation/UiBackendWebGPUImpl.h>
#include <UiBackendWebGPU/Implementation/UiBackendWebGPUShaders.h>

#include <UiBase/UiMath.h>
#include <UiBase/UiString.h>

#include <cstdlib>
#include <emscripten/emscripten.h>

using namespace plUiWebGPU;

WGPUTextureFormat plUiWebGPU::ToWebGPUFormat(plUiTextureFormat format)
{
  switch (format)
  {
    case plUiTextureFormat::RGBA8_UNORM_SRGB:
      return WGPUTextureFormat_RGBA8UnormSrgb;
    case plUiTextureFormat::RGBA8_UNORM:
      return WGPUTextureFormat_RGBA8Unorm;
    case plUiTextureFormat::R8_UNORM:
      return WGPUTextureFormat_R8Unorm;
  }
  return WGPUTextureFormat_RGBA8UnormSrgb;
}

std::uint32_t plUiWebGPU::GetBytesPerPixel(plUiTextureFormat format)
{
  return (format == plUiTextureFormat::R8_UNORM) ? 1u : 4u;
}

WGPUTextureFormat plUiWebGPU::ToSrgbFormat(WGPUTextureFormat format)
{
  switch (format)
  {
    case WGPUTextureFormat_BGRA8Unorm:
      return WGPUTextureFormat_BGRA8UnormSrgb;
    case WGPUTextureFormat_RGBA8Unorm:
      return WGPUTextureFormat_RGBA8UnormSrgb;
    default:
      return format;
  }
}

namespace
{
  plUiString ToString(WGPUStringView view)
  {
    if (view.data == nullptr)
      return plUiString();

    const size_t uiLength = (view.length == WGPU_STRLEN) ? strlen(view.data) : view.length;
    return plUiString(plUiStringView(view.data, static_cast<std::uint32_t>(uiLength)));
  }

  WGPUSampler CreateSampler(WGPUDevice device, bool bLinear)
  {
    // Clamp to edge, like the DX12 backend's static samplers.
    WGPUSamplerDescriptor desc = WGPU_SAMPLER_DESCRIPTOR_INIT;
    desc.label = MakeStringView(bLinear ? "plUiWebGPU linear clamp" : "plUiWebGPU point clamp");
    desc.addressModeU = WGPUAddressMode_ClampToEdge;
    desc.addressModeV = WGPUAddressMode_ClampToEdge;
    desc.addressModeW = WGPUAddressMode_ClampToEdge;
    desc.magFilter = bLinear ? WGPUFilterMode_Linear : WGPUFilterMode_Nearest;
    desc.minFilter = bLinear ? WGPUFilterMode_Linear : WGPUFilterMode_Nearest;
    desc.mipmapFilter = bLinear ? WGPUMipmapFilterMode_Linear : WGPUMipmapFilterMode_Nearest;
    desc.lodMinClamp = 0.0f;
    desc.lodMaxClamp = 32.0f;
    desc.maxAnisotropy = 1;
    return wgpuDeviceCreateSampler(device, &desc);
  }
} // namespace

plUiBackendWebGPU::plUiBackendWebGPU()
  : m_pImpl(std::make_unique<Impl>())
{
}

plUiBackendWebGPU::~plUiBackendWebGPU()
{
  Shutdown();
}

bool plUiBackendWebGPU::IsInitialized() const
{
  return m_pImpl->m_bInitialized;
}

const plUiString& plUiBackendWebGPU::GetAdapterDescription() const
{
  return m_pImpl->m_sAdapterDescription;
}

bool plUiBackendWebGPU::IsUsingSoftwareAdapter() const
{
  return m_pImpl->m_bSoftwareAdapter;
}

bool plUiBackendWebGPU::CanWaitForGpu()
{
  return plUiWebGPU_CanWait() != 0;
}

plUiString plUiBackendWebGPU::GetUnavailableReason()
{
  char* szReason = plUiWebGPU_GetUnavailableReason();
  if (szReason == nullptr)
    return plUiString();

  plUiString sReason(szReason);
  free(szReason);
  return sReason;
}

plUiResult plUiBackendWebGPU::Initialize(bool bEnableDebugLayer)
{
  PLUI_IGNORE_UNUSED(bEnableDebugLayer); // The browser reports validation errors to the console on its own.

  if (m_pImpl->m_bInitialized)
    return PLUI_SUCCESS;

  if (plUiWebGPU_HasDevice() == 0)
  {
    plUiLog::Error("UiBackendWebGPU: {}", GetUnavailableReason());
    return PLUI_FAILURE;
  }

  m_pImpl->m_Instance = wgpuCreateInstance(nullptr);
  m_pImpl->m_Device = emscripten_webgpu_get_device();
  if (m_pImpl->m_Instance == nullptr || m_pImpl->m_Device == nullptr)
  {
    plUiLog::Error("UiBackendWebGPU: Could not take the WebGPU device the page created.");
    Shutdown();
    return PLUI_FAILURE;
  }

  m_pImpl->m_Queue = wgpuDeviceGetQueue(m_pImpl->m_Device);

  WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
  if (wgpuDeviceGetAdapterInfo(m_pImpl->m_Device, &info) == WGPUStatus_Success)
  {
    plUiString sDesc;
    const plUiString sVendor(ToString(info.vendor));
    const plUiString sArchitecture(ToString(info.architecture));
    const plUiString sDescription(ToString(info.description));
    sDesc = sVendor;
    if (!sArchitecture.empty())
      sDesc.append(sDesc.empty() ? "" : ", ").append(sArchitecture);
    if (!sDescription.empty())
      sDesc.append(sDesc.empty() ? "" : ", ").append(sDescription);
    if (sDesc.empty())
      sDesc = "unknown adapter";

    m_pImpl->m_sAdapterDescription = sDesc;
    m_pImpl->m_bSoftwareAdapter = info.adapterType == WGPUAdapterType_CPU || plUiString8::FindNoCase(sDesc, "swiftshader") != plUiStringView::npos ||
                                  plUiString8::FindNoCase(sDesc, "warp") != plUiStringView::npos || plUiString8::FindNoCase(sDesc, "llvmpipe") != plUiStringView::npos;
    wgpuAdapterInfoFreeMembers(info);
  }

  if (m_pImpl->CreatePipelineObjects().Failed() || m_pImpl->CreateWhiteTexture().Failed())
  {
    Shutdown();
    return PLUI_FAILURE;
  }

  m_pImpl->m_bInitialized = true;
  plUiLog::Debug("UiBackendWebGPU: Initialised on {}.", m_pImpl->m_sAdapterDescription);
  return PLUI_SUCCESS;
}

void plUiBackendWebGPU::Shutdown()
{
  Impl& impl = *m_pImpl;

  impl.ReleaseFrameTarget();
  impl.m_uiActiveSwapChain = plUiInvalidSwapChainId;
  impl.ReleasePending();

  for (auto it = impl.m_Textures.begin(); it != impl.m_Textures.end(); ++it)
    impl.ReleaseTextureEntry(it->second, false);
  impl.m_Textures.clear();
  impl.ReleaseTextureEntry(impl.m_WhiteTexture, false);

  for (auto it = impl.m_SwapChains.begin(); it != impl.m_SwapChains.end(); ++it)
  {
    if (it->second.m_Surface != nullptr)
    {
      wgpuSurfaceUnconfigure(it->second.m_Surface);
      wgpuSurfaceRelease(it->second.m_Surface);
    }
    if (it->second.m_Texture != nullptr)
    {
      wgpuTextureDestroy(it->second.m_Texture);
      wgpuTextureRelease(it->second.m_Texture);
    }
  }
  impl.m_SwapChains.clear();

  for (Impl::PipelineSet& set : impl.m_PipelineSets)
  {
    for (WGPURenderPipeline& pipeline : set.m_Pipelines)
    {
      if (pipeline != nullptr)
        wgpuRenderPipelineRelease(pipeline);
      pipeline = nullptr;
    }
  }
  impl.m_PipelineSets.clear();

  if (impl.m_ConstantsBindGroup != nullptr)
    wgpuBindGroupRelease(impl.m_ConstantsBindGroup);
  impl.m_ConstantsBindGroup = nullptr;

  for (WGPUBuffer* pBuffer : {&impl.m_VertexBuffer, &impl.m_IndexBuffer, &impl.m_UniformBuffer})
  {
    if (*pBuffer != nullptr)
    {
      wgpuBufferDestroy(*pBuffer);
      wgpuBufferRelease(*pBuffer);
    }
    *pBuffer = nullptr;
  }
  impl.m_uiVertexCapacity = impl.m_uiIndexCapacity = impl.m_uiUniformCapacity = 0;

  for (WGPUSampler& sampler : impl.m_Samplers)
  {
    if (sampler != nullptr)
      wgpuSamplerRelease(sampler);
    sampler = nullptr;
  }

  if (impl.m_PipelineLayout != nullptr)
    wgpuPipelineLayoutRelease(impl.m_PipelineLayout);
  if (impl.m_ConstantsLayout != nullptr)
    wgpuBindGroupLayoutRelease(impl.m_ConstantsLayout);
  if (impl.m_TextureLayout != nullptr)
    wgpuBindGroupLayoutRelease(impl.m_TextureLayout);
  if (impl.m_ShaderModule != nullptr)
    wgpuShaderModuleRelease(impl.m_ShaderModule);
  impl.m_PipelineLayout = nullptr;
  impl.m_ConstantsLayout = nullptr;
  impl.m_TextureLayout = nullptr;
  impl.m_ShaderModule = nullptr;

  if (impl.m_Queue != nullptr)
    wgpuQueueRelease(impl.m_Queue);
  if (impl.m_Device != nullptr)
    wgpuDeviceRelease(impl.m_Device);
  if (impl.m_Instance != nullptr)
    wgpuInstanceRelease(impl.m_Instance);
  impl.m_Queue = nullptr;
  impl.m_Device = nullptr;
  impl.m_Instance = nullptr;

  impl.m_bInitialized = false;
}

void plUiBackendWebGPU::WaitIdle()
{
  if (m_pImpl->m_bInitialized)
    plUiWebGPU_WaitIdle(m_pImpl->m_Device);
}

// --- Pipelines ---

plUiResult plUiBackendWebGPU::Impl::CreatePipelineObjects()
{
  WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
  wgsl.code = MakeStringView(kUiShaderSource);

  WGPUShaderModuleDescriptor moduleDesc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
  moduleDesc.nextInChain = &wgsl.chain;
  moduleDesc.label = MakeStringView("plUiWebGPU UI shaders");
  m_ShaderModule = wgpuDeviceCreateShaderModule(m_Device, &moduleDesc);
  if (m_ShaderModule == nullptr)
  {
    plUiLog::Error("UiBackendWebGPU: Could not create the shader module.");
    return PLUI_FAILURE;
  }

  // Group 0: the draw constants, one 256-byte slot per canvas (2D) or per batch (world space).
  WGPUBindGroupLayoutEntry constantsEntry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
  constantsEntry.binding = 0;
  constantsEntry.visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
  constantsEntry.buffer.type = WGPUBufferBindingType_Uniform;
  constantsEntry.buffer.hasDynamicOffset = true;
  constantsEntry.buffer.minBindingSize = sizeof(UiDrawConstants);

  WGPUBindGroupLayoutDescriptor constantsDesc = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
  constantsDesc.label = MakeStringView("plUiWebGPU constants");
  constantsDesc.entryCount = 1;
  constantsDesc.entries = &constantsEntry;
  m_ConstantsLayout = wgpuDeviceCreateBindGroupLayout(m_Device, &constantsDesc);

  // Group 1: the batch texture and its sampler.
  WGPUBindGroupLayoutEntry textureEntries[2] = {WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT, WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT};
  textureEntries[0].binding = 0;
  textureEntries[0].visibility = WGPUShaderStage_Fragment;
  textureEntries[0].texture.sampleType = WGPUTextureSampleType_Float;
  textureEntries[0].texture.viewDimension = WGPUTextureViewDimension_2D;
  textureEntries[1].binding = 1;
  textureEntries[1].visibility = WGPUShaderStage_Fragment;
  textureEntries[1].sampler.type = WGPUSamplerBindingType_Filtering;

  WGPUBindGroupLayoutDescriptor textureDesc = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
  textureDesc.label = MakeStringView("plUiWebGPU texture");
  textureDesc.entryCount = 2;
  textureDesc.entries = textureEntries;
  m_TextureLayout = wgpuDeviceCreateBindGroupLayout(m_Device, &textureDesc);

  WGPUBindGroupLayout layouts[2] = {m_ConstantsLayout, m_TextureLayout};
  WGPUPipelineLayoutDescriptor layoutDesc = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
  layoutDesc.label = MakeStringView("plUiWebGPU pipeline layout");
  layoutDesc.bindGroupLayoutCount = 2;
  layoutDesc.bindGroupLayouts = layouts;
  m_PipelineLayout = wgpuDeviceCreatePipelineLayout(m_Device, &layoutDesc);

  m_Samplers[(int)SamplerKind::Linear] = CreateSampler(m_Device, true);
  m_Samplers[(int)SamplerKind::Point] = CreateSampler(m_Device, false);

  if (m_ConstantsLayout == nullptr || m_TextureLayout == nullptr || m_PipelineLayout == nullptr || m_Samplers[0] == nullptr || m_Samplers[1] == nullptr)
  {
    plUiLog::Error("UiBackendWebGPU: Could not create the pipeline layout or the samplers.");
    return PLUI_FAILURE;
  }

  EnsureBuffer(m_VertexBuffer, m_uiVertexCapacity, kInitialVertexBufferBytes, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, "plUiWebGPU vertices");
  EnsureBuffer(m_IndexBuffer, m_uiIndexCapacity, kInitialIndexBufferBytes, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, "plUiWebGPU indices");
  EnsureBuffer(m_UniformBuffer, m_uiUniformCapacity, kInitialUniformBufferBytes, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst, "plUiWebGPU constants");
  return PLUI_SUCCESS;
}

std::uint32_t plUiBackendWebGPU::Impl::GetPipelineSet(WGPUTextureFormat viewFormat)
{
  for (std::uint32_t i = 0; i < m_PipelineSets.size(); ++i)
  {
    if (m_PipelineSets[i].m_Format == viewFormat)
      return i;
  }

  PipelineSet& set = m_PipelineSets.emplace_back();
  set.m_Format = viewFormat;
  for (std::uint32_t i = 0; i < 4; ++i)
    set.m_Pipelines[i] = CreatePipeline(viewFormat, (i & 2) != 0, (i & 1) != 0);

  return m_PipelineSets.size() - 1;
}

WGPURenderPipeline plUiBackendWebGPU::Impl::CreatePipeline(WGPUTextureFormat viewFormat, bool bWorldSpace, bool bSdfText)
{
  // Matches plUiVertex and VsIn in UiBackendWebGPUShaders.h.
  WGPUVertexAttribute attributes[7] = {};
  const WGPUVertexFormat formats[7] = {WGPUVertexFormat_Float32x3, WGPUVertexFormat_Float32x2, WGPUVertexFormat_Unorm8x4, WGPUVertexFormat_Float32x4,
    WGPUVertexFormat_Float32x4, WGPUVertexFormat_Float32x4, WGPUVertexFormat_Unorm8x4};
  const std::uint64_t offsets[7] = {offsetof(plUiVertex, m_vPosition), offsetof(plUiVertex, m_vTexCoord), offsetof(plUiVertex, m_Color),
    offsetof(plUiVertex, m_vSdfCoord), offsetof(plUiVertex, m_vSdfParams), offsetof(plUiVertex, m_vSdfRadii), offsetof(plUiVertex, m_OutlineColor)};
  for (std::uint32_t i = 0; i < 7; ++i)
  {
    attributes[i].format = formats[i];
    attributes[i].offset = offsets[i];
    attributes[i].shaderLocation = i;
  }

  WGPUVertexBufferLayout vertexLayout = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
  vertexLayout.stepMode = WGPUVertexStepMode_Vertex;
  vertexLayout.arrayStride = sizeof(plUiVertex);
  vertexLayout.attributeCount = 7;
  vertexLayout.attributes = attributes;

  WGPUConstantEntry constants[2] = {WGPU_CONSTANT_ENTRY_INIT, WGPU_CONSTANT_ENTRY_INIT};
  constants[0].key = MakeStringView("WORLD_SPACE");
  constants[0].value = bWorldSpace ? 1.0 : 0.0;
  constants[1].key = MakeStringView("SDF_TEXT");
  constants[1].value = bSdfText ? 1.0 : 0.0;

  // Straight-alpha "over" blending. Destination alpha accumulates coverage.
  WGPUBlendState blend = WGPU_BLEND_STATE_INIT;
  blend.color.operation = WGPUBlendOperation_Add;
  blend.color.srcFactor = WGPUBlendFactor_SrcAlpha;
  blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
  blend.alpha.operation = WGPUBlendOperation_Add;
  blend.alpha.srcFactor = WGPUBlendFactor_One;
  blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

  WGPUColorTargetState target = WGPU_COLOR_TARGET_STATE_INIT;
  target.format = viewFormat;
  target.blend = &blend;
  target.writeMask = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
  fragment.module = m_ShaderModule;
  fragment.entryPoint = MakeStringView("fsMain");
  fragment.constantCount = 2;
  fragment.constants = constants;
  fragment.targetCount = 1;
  fragment.targets = &target;

  WGPURenderPipelineDescriptor desc = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
  desc.label = MakeStringView(bWorldSpace ? (bSdfText ? "plUiWebGPU text 3D" : "plUiWebGPU shapes 3D") : (bSdfText ? "plUiWebGPU text 2D" : "plUiWebGPU shapes 2D"));
  desc.layout = m_PipelineLayout;
  desc.vertex.module = m_ShaderModule;
  desc.vertex.entryPoint = MakeStringView("vsMain");
  desc.vertex.constantCount = 2;
  desc.vertex.constants = constants;
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &vertexLayout;
  // Solid, no culling (canvases can be seen from behind in 3D), no depth.
  desc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
  desc.primitive.cullMode = WGPUCullMode_None;
  desc.multisample.count = 1;
  desc.multisample.mask = 0xFFFFFFFFu;
  desc.fragment = &fragment;

  WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(m_Device, &desc);
  if (pipeline == nullptr)
    plUiLog::Error("UiBackendWebGPU: Could not create a render pipeline.");
  return pipeline;
}

// --- Buffers ---

void plUiBackendWebGPU::Impl::EnsureBuffer(WGPUBuffer& ref_buffer, std::uint64_t& ref_uiCapacity, std::uint64_t uiRequiredBytes, WGPUBufferUsage usage, const char* szLabel)
{
  if (ref_buffer != nullptr && ref_uiCapacity >= uiRequiredBytes)
    return;

  std::uint64_t uiCapacity = plUiMath::Max<std::uint64_t>(ref_uiCapacity, 4096);
  while (uiCapacity < uiRequiredBytes)
    uiCapacity *= 2;

  // Commands recorded before this growth were already submitted (buffers grow only in FlushFrame before encoding).
  if (ref_buffer != nullptr)
    m_PendingBufferReleases.push_back(ref_buffer);

  WGPUBufferDescriptor desc = WGPU_BUFFER_DESCRIPTOR_INIT;
  desc.label = MakeStringView(szLabel);
  desc.usage = usage;
  desc.size = uiCapacity;
  ref_buffer = wgpuDeviceCreateBuffer(m_Device, &desc);
  ref_uiCapacity = uiCapacity;

  if (&ref_buffer == &m_UniformBuffer)
  {
    if (m_ConstantsBindGroup != nullptr)
      m_PendingBindGroupReleases.push_back(m_ConstantsBindGroup);

    WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
    entry.binding = 0;
    entry.buffer = m_UniformBuffer;
    entry.offset = 0;
    entry.size = sizeof(UiDrawConstants);

    WGPUBindGroupDescriptor groupDesc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    groupDesc.label = MakeStringView("plUiWebGPU constants");
    groupDesc.layout = m_ConstantsLayout;
    groupDesc.entryCount = 1;
    groupDesc.entries = &entry;
    m_ConstantsBindGroup = wgpuDeviceCreateBindGroup(m_Device, &groupDesc);
  }
}

// --- Textures ---

plUiResult plUiBackendWebGPU::Impl::CreateWhiteTexture()
{
  // Untextured batches sample this, so shapes multiply their colour by white.
  WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
  desc.label = MakeStringView("plUiWebGPU white");
  desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
  desc.dimension = WGPUTextureDimension_2D;
  desc.size = {1, 1, 1};
  desc.format = WGPUTextureFormat_RGBA8Unorm;
  desc.mipLevelCount = 1;
  desc.sampleCount = 1;
  m_WhiteTexture.m_Texture = wgpuDeviceCreateTexture(m_Device, &desc);
  if (m_WhiteTexture.m_Texture == nullptr)
    return PLUI_FAILURE;

  m_WhiteTexture.m_Desc.m_uiWidth = 1;
  m_WhiteTexture.m_Desc.m_uiHeight = 1;
  m_WhiteTexture.m_Desc.m_Format = plUiTextureFormat::RGBA8_UNORM;
  m_WhiteTexture.m_View = wgpuTextureCreateView(m_WhiteTexture.m_Texture, nullptr);

  const std::uint8_t whitePixel[4] = {255, 255, 255, 255};
  WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
  dst.texture = m_WhiteTexture.m_Texture;
  WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
  layout.bytesPerRow = 4;
  layout.rowsPerImage = 1;
  const WGPUExtent3D extent = {1, 1, 1};
  wgpuQueueWriteTexture(m_Queue, &dst, whitePixel, sizeof(whitePixel), &layout, &extent);
  return PLUI_SUCCESS;
}

WGPUBindGroup plUiBackendWebGPU::Impl::GetTextureBindGroup(TextureEntry& ref_entry, SamplerKind sampler)
{
  WGPUBindGroup& group = ref_entry.m_BindGroups[(int)sampler];
  if (group != nullptr)
    return group;

  WGPUBindGroupEntry entries[2] = {WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT};
  entries[0].binding = 0;
  entries[0].textureView = ref_entry.m_View;
  entries[1].binding = 1;
  entries[1].sampler = m_Samplers[(int)sampler];

  WGPUBindGroupDescriptor desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
  desc.layout = m_TextureLayout;
  desc.entryCount = 2;
  desc.entries = entries;
  group = wgpuDeviceCreateBindGroup(m_Device, &desc);
  return group;
}

void plUiBackendWebGPU::Impl::ReleaseTextureEntry(TextureEntry& ref_entry, bool bDeferred)
{
  for (WGPUBindGroup& group : ref_entry.m_BindGroups)
  {
    if (group != nullptr)
    {
      if (bDeferred)
        m_PendingBindGroupReleases.push_back(group);
      else
        wgpuBindGroupRelease(group);
    }
    group = nullptr;
  }

  if (ref_entry.m_View != nullptr)
  {
    if (bDeferred)
      m_PendingViewReleases.push_back(ref_entry.m_View);
    else
      wgpuTextureViewRelease(ref_entry.m_View);
  }
  ref_entry.m_View = nullptr;

  if (ref_entry.m_Texture != nullptr)
  {
    if (bDeferred)
      m_PendingTextureReleases.push_back(ref_entry.m_Texture);
    else
    {
      wgpuTextureDestroy(ref_entry.m_Texture);
      wgpuTextureRelease(ref_entry.m_Texture);
    }
  }
  ref_entry.m_Texture = nullptr;
}

void plUiBackendWebGPU::Impl::ReleasePending()
{
  for (WGPUBindGroup group : m_PendingBindGroupReleases)
    wgpuBindGroupRelease(group);
  for (WGPUTextureView view : m_PendingViewReleases)
    wgpuTextureViewRelease(view);
  for (WGPUTexture texture : m_PendingTextureReleases)
  {
    wgpuTextureDestroy(texture);
    wgpuTextureRelease(texture);
  }
  for (WGPUBuffer buffer : m_PendingBufferReleases)
  {
    wgpuBufferDestroy(buffer);
    wgpuBufferRelease(buffer);
  }

  m_PendingBindGroupReleases.clear();
  m_PendingViewReleases.clear();
  m_PendingTextureReleases.clear();
  m_PendingBufferReleases.clear();
}

plUiTextureId plUiBackendWebGPU::CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData)
{
  if (!m_pImpl->m_bInitialized || desc.m_uiWidth == 0 || desc.m_uiHeight == 0)
    return plUiInvalidTextureId;

  const std::uint32_t uiMipLevels = plUiMath::Max(desc.m_uiMipLevels, 1u);

  WGPUTextureDescriptor texDesc = WGPU_TEXTURE_DESCRIPTOR_INIT;
  texDesc.label = MakeStringView("plUiWebGPU texture");
  texDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
  texDesc.dimension = WGPUTextureDimension_2D;
  texDesc.size = {desc.m_uiWidth, desc.m_uiHeight, 1};
  texDesc.format = ToWebGPUFormat(desc.m_Format);
  texDesc.mipLevelCount = uiMipLevels;
  texDesc.sampleCount = 1;

  TextureEntry entry;
  entry.m_Desc = desc;
  entry.m_Desc.m_uiMipLevels = uiMipLevels;
  entry.m_Texture = wgpuDeviceCreateTexture(m_pImpl->m_Device, &texDesc);
  if (entry.m_Texture == nullptr)
  {
    plUiLog::Error("UiBackendWebGPU: Could not create a {}x{} texture.", desc.m_uiWidth, desc.m_uiHeight);
    return plUiInvalidTextureId;
  }
  entry.m_View = wgpuTextureCreateView(entry.m_Texture, nullptr);

  // Mips without data stay zero, as in the DX12 backend.
  const std::uint32_t uiBpp = GetBytesPerPixel(desc.m_Format);
  for (const plUiTextureSubresource& sub : initialData)
  {
    if (sub.m_pData == nullptr || sub.m_uiMipLevel >= uiMipLevels)
      continue;

    const std::uint32_t uiMipW = plUiMath::Max(1u, desc.m_uiWidth >> sub.m_uiMipLevel);
    const std::uint32_t uiMipH = plUiMath::Max(1u, desc.m_uiHeight >> sub.m_uiMipLevel);
    const std::uint32_t uiRowPitch = (sub.m_uiRowPitch > 0) ? sub.m_uiRowPitch : uiMipW * uiBpp;

    WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    dst.texture = entry.m_Texture;
    dst.mipLevel = sub.m_uiMipLevel;
    WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
    layout.bytesPerRow = uiRowPitch;
    layout.rowsPerImage = uiMipH;
    const WGPUExtent3D extent = {uiMipW, uiMipH, 1};
    const size_t uiDataSize = static_cast<size_t>(uiRowPitch) * (uiMipH - 1) + static_cast<size_t>(uiMipW) * uiBpp;
    wgpuQueueWriteTexture(m_pImpl->m_Queue, &dst, sub.m_pData, uiDataSize, &layout, &extent);
  }

  const plUiTextureId uiId = m_pImpl->m_uiNextTextureId++;
  m_pImpl->m_Textures.insert_or_assign(uiId, entry);
  return uiId;
}

void plUiBackendWebGPU::UpdateTexture(plUiTextureId uiTexture, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch)
{
  if (!m_pImpl->m_bInitialized || rect.width == 0 || rect.height == 0 || data.empty())
    return;

  TextureEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_Textures, uiTexture)) == nullptr || pEntry->m_Texture == nullptr)
    return;

  if (rect.x + rect.width > pEntry->m_Desc.m_uiWidth || rect.y + rect.height > pEntry->m_Desc.m_uiHeight)
    return;

  const std::uint32_t uiBpp = GetBytesPerPixel(pEntry->m_Desc.m_Format);
  const std::uint32_t uiSrcRowPitch = (uiRowPitch > 0) ? uiRowPitch : (rect.width * uiBpp);
  const std::uint32_t uiCopyRowBytes = rect.width * uiBpp;

  // Rows beyond the end of data are left untouched rather than read out of bounds.
  std::uint32_t uiRows = rect.height;
  while (uiRows > 0 && static_cast<std::uint64_t>(uiRows - 1) * uiSrcRowPitch + uiCopyRowBytes > data.size())
    --uiRows;
  if (uiRows == 0)
    return;

  WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
  dst.texture = pEntry->m_Texture;
  dst.origin = {rect.x, rect.y, 0};
  WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
  layout.bytesPerRow = uiSrcRowPitch;
  layout.rowsPerImage = uiRows;
  const WGPUExtent3D extent = {rect.width, uiRows, 1};
  const size_t uiDataSize = static_cast<size_t>(uiSrcRowPitch) * (uiRows - 1) + uiCopyRowBytes;
  wgpuQueueWriteTexture(m_pImpl->m_Queue, &dst, data.data(), uiDataSize, &layout, &extent);
}

void plUiBackendWebGPU::DestroyTexture(plUiTextureId uiTexture)
{
  if (!m_pImpl->m_bInitialized || uiTexture == plUiInvalidTextureId)
    return;

  TextureEntry entry;
  if (!plUiTake(m_pImpl->m_Textures, uiTexture, entry))
    return;

  // Draws already recorded this frame may still sample the texture, so it outlives the next submit.
  m_pImpl->ReleaseTextureEntry(entry, true);
}

// --- Swap chains ---

WGPUTexture plUiBackendWebGPU::Impl::CreateRenderTargetTexture(plUiSizeU32 size, WGPUTextureFormat format)
{
  WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
  desc.label = MakeStringView("plUiWebGPU offscreen target");
  desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc | WGPUTextureUsage_TextureBinding;
  desc.dimension = WGPUTextureDimension_2D;
  desc.size = {plUiMath::Max(size.width, 1u), plUiMath::Max(size.height, 1u), 1};
  desc.format = format;
  desc.mipLevelCount = 1;
  desc.sampleCount = 1;
  return wgpuDeviceCreateTexture(m_Device, &desc);
}

void plUiBackendWebGPU::Impl::ConfigureSurface(SwapChainEntry& ref_entry)
{
  // The canvas is configured with its preferred format and drawn through the sRGB view of it.
  WGPUSurfaceConfiguration config = WGPU_SURFACE_CONFIGURATION_INIT;
  config.device = m_Device;
  config.format = ref_entry.m_Format;
  config.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
  config.width = plUiMath::Max(ref_entry.m_Size.width, 1u);
  config.height = plUiMath::Max(ref_entry.m_Size.height, 1u);
  config.viewFormatCount = 1;
  config.viewFormats = &ref_entry.m_ViewFormat;
  config.alphaMode = WGPUCompositeAlphaMode_Opaque;
  config.presentMode = WGPUPresentMode_Fifo;
  wgpuSurfaceConfigure(ref_entry.m_Surface, &config);
}

plUiSwapChainId plUiBackendWebGPU::CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync)
{
  PLUI_IGNORE_UNUSED(bVSync); // The browser presents in step with its own refresh.

  if (!m_pImpl->m_bInitialized || size.width == 0 || size.height == 0)
    return plUiInvalidSwapChainId;

  SwapChainEntry entry;
  entry.m_Size = size;

  if (pNativeWindowHandle == nullptr)
  {
    entry.m_Format = WGPUTextureFormat_RGBA8UnormSrgb;
    entry.m_ViewFormat = WGPUTextureFormat_RGBA8UnormSrgb;
    entry.m_Texture = m_pImpl->CreateRenderTargetTexture(size, entry.m_Format);
    if (entry.m_Texture == nullptr)
    {
      plUiLog::Error("UiBackendWebGPU: Could not create a {}x{} offscreen target.", size.width, size.height);
      return plUiInvalidSwapChainId;
    }
  }
  else
  {
    entry.m_sCanvasSelector = static_cast<const char*>(pNativeWindowHandle);

    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvasSource = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
    canvasSource.selector = MakeStringView(entry.m_sCanvasSelector.c_str());

    WGPUSurfaceDescriptor surfaceDesc = WGPU_SURFACE_DESCRIPTOR_INIT;
    surfaceDesc.nextInChain = &canvasSource.chain;
    surfaceDesc.label = MakeStringView("plUiWebGPU canvas");
    entry.m_Surface = wgpuInstanceCreateSurface(m_pImpl->m_Instance, &surfaceDesc);
    if (entry.m_Surface == nullptr)
    {
      plUiLog::Error("UiBackendWebGPU: Could not create a surface for the canvas '{}'.", entry.m_sCanvasSelector);
      return plUiInvalidSwapChainId;
    }

    entry.m_Format = plUiWebGPU_GetPreferredCanvasFormat() == 1 ? WGPUTextureFormat_RGBA8Unorm : WGPUTextureFormat_BGRA8Unorm;
    entry.m_ViewFormat = ToSrgbFormat(entry.m_Format);
    m_pImpl->ConfigureSurface(entry);
  }

  const plUiSwapChainId uiId = m_pImpl->m_uiNextSwapChainId++;
  m_pImpl->m_SwapChains.insert_or_assign(uiId, entry);
  return uiId;
}

plUiResult plUiBackendWebGPU::ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size)
{
  SwapChainEntry* pEntry = nullptr;
  if (!m_pImpl->m_bInitialized || (pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr || size.width == 0 || size.height == 0)
    return PLUI_FAILURE;

  if (m_pImpl->m_uiActiveSwapChain == uiSwapChain)
    return PLUI_FAILURE; // not while a frame draws into it

  if (pEntry->m_Size == size)
    return PLUI_SUCCESS;

  pEntry->m_Size = size;
  if (pEntry->m_Surface != nullptr)
  {
    m_pImpl->ConfigureSurface(*pEntry);
  }
  else
  {
    m_pImpl->m_PendingTextureReleases.push_back(pEntry->m_Texture);
    pEntry->m_Texture = m_pImpl->CreateRenderTargetTexture(size, pEntry->m_Format);
  }

  return PLUI_SUCCESS;
}

plUiSizeU32 plUiBackendWebGPU::GetSwapChainSize(plUiSwapChainId uiSwapChain) const
{
  const SwapChainEntry* pEntry = nullptr;
  if ((pEntry = plUiFind(m_pImpl->m_SwapChains, uiSwapChain)) == nullptr)
    return plUiSizeU32(0, 0);

  return pEntry->m_Size;
}

void plUiBackendWebGPU::DestroySwapChain(plUiSwapChainId uiSwapChain)
{
  SwapChainEntry entry;
  if (!plUiTake(m_pImpl->m_SwapChains, uiSwapChain, entry))
    return;

  if (m_pImpl->m_uiActiveSwapChain == uiSwapChain)
  {
    m_pImpl->ReleaseFrameTarget();
    m_pImpl->m_uiActiveSwapChain = plUiInvalidSwapChainId;
    m_pImpl->m_Canvases.clear();
    m_pImpl->m_Draws.clear();
  }

  if (entry.m_Surface != nullptr)
  {
    wgpuSurfaceUnconfigure(entry.m_Surface);
    wgpuSurfaceRelease(entry.m_Surface);
  }
  if (entry.m_Texture != nullptr)
    m_pImpl->m_PendingTextureReleases.push_back(entry.m_Texture);
}
