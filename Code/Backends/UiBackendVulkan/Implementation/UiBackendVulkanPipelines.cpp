// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendVulkan/Implementation/UiBackendVulkanImpl.h>
#include <UiBackendVulkan/Implementation/UiBackendVulkanShaders.h>

#include <cstddef>

using namespace plUiVulkan;

namespace
{
  VkRenderPass CreateRenderPass(VkDevice device, VkFormat format, bool bClear)
  {
    // The image is moved to COLOR_ATTACHMENT_OPTIMAL before the pass and stays there; presenting and readback move
    // it on with their own barriers.
    VkAttachmentDescription color = {};
    color.format = format;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = bClear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    VkRenderPassCreateInfo info = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = 1;
    info.pAttachments = &color;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;

    VkRenderPass pass = VK_NULL_HANDLE;
    vkCreateRenderPass(device, &info, nullptr, &pass);
    return pass;
  }

  VkShaderModule CreateShaderModule(VkDevice device, const uint32_t* pCode, size_t uiBytes)
  {
    VkShaderModuleCreateInfo info = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = uiBytes;
    info.pCode = pCode;
    VkShaderModule module = VK_NULL_HANDLE;
    vkCreateShaderModule(device, &info, nullptr, &module);
    return module;
  }
} // namespace

plUiResult plUiBackendVulkan::Impl::CreatePipelineObjects()
{
  m_VertexShader = CreateShaderModule(m_Device, kUiVertexSpirv, sizeof(kUiVertexSpirv));
  m_FragmentShader = CreateShaderModule(m_Device, kUiFragmentSpirv, sizeof(kUiFragmentSpirv));
  if (m_VertexShader == VK_NULL_HANDLE || m_FragmentShader == VK_NULL_HANDLE)
  {
    plUiLog::Error("UiBackendVulkan: Could not create the shader modules.");
    return PLUI_FAILURE;
  }

  VkDescriptorSetLayoutBinding binding = {};
  binding.binding = 0;
  binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  binding.descriptorCount = 1;
  binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

  VkDescriptorSetLayoutCreateInfo setLayoutInfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
  setLayoutInfo.bindingCount = 1;
  setLayoutInfo.pBindings = &binding;
  if (vkCreateDescriptorSetLayout(m_Device, &setLayoutInfo, nullptr, &m_SetLayout) != VK_SUCCESS)
    return PLUI_FAILURE;

  VkPushConstantRange pushRange = {};
  pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
  pushRange.size = sizeof(UiDrawConstants);

  VkPipelineLayoutCreateInfo layoutInfo = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
  layoutInfo.setLayoutCount = 1;
  layoutInfo.pSetLayouts = &m_SetLayout;
  layoutInfo.pushConstantRangeCount = 1;
  layoutInfo.pPushConstantRanges = &pushRange;
  if (vkCreatePipelineLayout(m_Device, &layoutInfo, nullptr, &m_PipelineLayout) != VK_SUCCESS)
    return PLUI_FAILURE;

  // Clamp addressing like the DX12 backend; point filtering for textures that ask for it.
  for (int i = 0; i < (int)SamplerKind::Count; ++i)
  {
    const VkFilter filter = i == (int)SamplerKind::Linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    VkSamplerCreateInfo samplerInfo = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = filter;
    samplerInfo.minFilter = filter;
    samplerInfo.mipmapMode = i == (int)SamplerKind::Linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = VK_LOD_CLAMP_NONE;
    if (vkCreateSampler(m_Device, &samplerInfo, nullptr, &m_Samplers[i]) != VK_SUCCESS)
      return PLUI_FAILURE;
  }

  VkDescriptorPoolSize poolSize = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, kMaxTextureDescriptorSets};
  VkDescriptorPoolCreateInfo poolInfo = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
  poolInfo.maxSets = kMaxTextureDescriptorSets;
  poolInfo.poolSizeCount = 1;
  poolInfo.pPoolSizes = &poolSize;
  if (vkCreateDescriptorPool(m_Device, &poolInfo, nullptr, &m_DescriptorPool) != VK_SUCCESS)
    return PLUI_FAILURE;

  return PLUI_SUCCESS;
}

std::uint32_t plUiBackendVulkan::Impl::GetPipelineSet(VkFormat format)
{
  for (std::uint32_t i = 0; i < m_PipelineSets.size(); ++i)
  {
    if (m_PipelineSets[i].m_Format == format)
      return i;
  }

  PipelineSet set;
  set.m_Format = format;
  set.m_LoadPass = CreateRenderPass(m_Device, format, false);
  set.m_ClearPass = CreateRenderPass(m_Device, format, true);

  const VkVertexInputBindingDescription vertexBinding = {0, sizeof(plUiVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  const VkVertexInputAttributeDescription attributes[] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(plUiVertex, m_vPosition))},
    {1, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(plUiVertex, m_vTexCoord))},
    {2, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(plUiVertex, m_Color))},
    {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(plUiVertex, m_vSdfCoord))},
    {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(plUiVertex, m_vSdfParams))},
    {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(plUiVertex, m_vSdfRadii))},
    {6, 0, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(plUiVertex, m_OutlineColor))},
  };

  VkPipelineVertexInputStateCreateInfo vertexInput = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  vertexInput.vertexBindingDescriptionCount = 1;
  vertexInput.pVertexBindingDescriptions = &vertexBinding;
  vertexInput.vertexAttributeDescriptionCount = PLUI_ARRAY_SIZE(attributes);
  vertexInput.pVertexAttributeDescriptions = attributes;

  VkPipelineInputAssemblyStateCreateInfo inputAssembly = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
  inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

  VkPipelineViewportStateCreateInfo viewportState = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
  viewportState.viewportCount = 1;
  viewportState.scissorCount = 1;

  // Solid, no culling (canvases can be seen from behind in 3D), no depth.
  VkPipelineRasterizationStateCreateInfo raster = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
  raster.polygonMode = VK_POLYGON_MODE_FILL;
  raster.cullMode = VK_CULL_MODE_NONE;
  raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
  raster.lineWidth = 1.0f;

  VkPipelineMultisampleStateCreateInfo multisample = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
  multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

  VkPipelineDepthStencilStateCreateInfo depth = {VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};

  // Straight alpha over, in linear light; the destination alpha accumulates coverage like the DX12 backend.
  VkPipelineColorBlendAttachmentState blendAttachment = {};
  blendAttachment.blendEnable = VK_TRUE;
  blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
  blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
  blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
  blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
  blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

  VkPipelineColorBlendStateCreateInfo blend = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
  blend.attachmentCount = 1;
  blend.pAttachments = &blendAttachment;

  const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynamic = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
  dynamic.dynamicStateCount = PLUI_ARRAY_SIZE(dynamicStates);
  dynamic.pDynamicStates = dynamicStates;

  bool bOk = set.m_LoadPass != VK_NULL_HANDLE && set.m_ClearPass != VK_NULL_HANDLE;
  for (std::uint32_t uiPipeline = 0; uiPipeline < 4 && bOk; ++uiPipeline)
  {
    // Specialisation constants 0 (WORLD_SPACE) and 1 (SDF_TEXT), as 32-bit booleans.
    const VkBool32 constants[2] = {(uiPipeline & 2) ? VK_TRUE : VK_FALSE, (uiPipeline & 1) ? VK_TRUE : VK_FALSE};
    const VkSpecializationMapEntry entries[2] = {{0, 0, sizeof(VkBool32)}, {1, sizeof(VkBool32), sizeof(VkBool32)}};
    VkSpecializationInfo specialization = {};
    specialization.mapEntryCount = 2;
    specialization.pMapEntries = entries;
    specialization.dataSize = sizeof(constants);
    specialization.pData = constants;

    VkPipelineShaderStageCreateInfo stages[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = m_VertexShader;
    stages[0].pName = "main";
    stages[0].pSpecializationInfo = &specialization;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = m_FragmentShader;
    stages[1].pName = "main";
    stages[1].pSpecializationInfo = &specialization;

    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &inputAssembly;
    info.pViewportState = &viewportState;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = m_PipelineLayout;
    info.renderPass = set.m_LoadPass;

    bOk = vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &info, nullptr, &set.m_Pipelines[uiPipeline]) == VK_SUCCESS;
  }

  if (!bOk)
  {
    plUiLog::Error("UiBackendVulkan: Could not create the UI pipelines for format {}.", static_cast<std::int32_t>(format));
    for (VkPipeline pipeline : set.m_Pipelines)
      vkDestroyPipeline(m_Device, pipeline, nullptr);
    vkDestroyRenderPass(m_Device, set.m_LoadPass, nullptr);
    vkDestroyRenderPass(m_Device, set.m_ClearPass, nullptr);
    return plUiInvalidIndex;
  }

  m_PipelineSets.push_back(set);
  return m_PipelineSets.size() - 1;
}

void plUiBackendVulkan::Impl::DestroyPipelineObjects()
{
  for (PipelineSet& set : m_PipelineSets)
  {
    for (VkPipeline pipeline : set.m_Pipelines)
      vkDestroyPipeline(m_Device, pipeline, nullptr);
    vkDestroyRenderPass(m_Device, set.m_LoadPass, nullptr);
    vkDestroyRenderPass(m_Device, set.m_ClearPass, nullptr);
  }
  m_PipelineSets.clear();

  for (VkSampler& sampler : m_Samplers)
  {
    vkDestroySampler(m_Device, sampler, nullptr);
    sampler = VK_NULL_HANDLE;
  }

  vkDestroyDescriptorPool(m_Device, m_DescriptorPool, nullptr);
  vkDestroyPipelineLayout(m_Device, m_PipelineLayout, nullptr);
  vkDestroyDescriptorSetLayout(m_Device, m_SetLayout, nullptr);
  vkDestroyShaderModule(m_Device, m_VertexShader, nullptr);
  vkDestroyShaderModule(m_Device, m_FragmentShader, nullptr);
  m_DescriptorPool = VK_NULL_HANDLE;
  m_PipelineLayout = VK_NULL_HANDLE;
  m_SetLayout = VK_NULL_HANDLE;
  m_VertexShader = VK_NULL_HANDLE;
  m_FragmentShader = VK_NULL_HANDLE;
}
