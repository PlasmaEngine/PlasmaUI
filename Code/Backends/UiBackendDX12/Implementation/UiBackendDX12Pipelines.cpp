// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendDX12/UiBackendDX12PCH.h>

#include <UiBackendDX12/Implementation/UiBackendDX12Impl.h>
#include <UiBackendDX12/Implementation/UiBackendDX12Shaders.h>

#include <d3dcompiler.h>

using namespace plUiDX12;

namespace
{
  plUiResult CompileShaderBlob(const char* szEntry, const char* szTarget, bool bWorldSpace, bool bSdfText, ID3DBlob** out_pBlob)
  {
    const D3D_SHADER_MACRO macros[] = {
      {"WORLD_SPACE", bWorldSpace ? "1" : "0"},
      {"SDF_TEXT", bSdfText ? "1" : "0"},
      {nullptr, nullptr}};

    ID3DBlob* pErrors = nullptr;
    const HRESULT hr = ::D3DCompile(
      kUiShaderSource,
      std::strlen(kUiShaderSource),
      "UiBackendDX12.hlsl",
      macros,
      nullptr,
      szEntry,
      szTarget,
      D3DCOMPILE_OPTIMIZATION_LEVEL3,
      0,
      out_pBlob,
      &pErrors);

    if (FAILED(hr))
    {
      if (pErrors != nullptr)
        plUiLog::Error("UiBackendDX12: Shader compilation failed ({}, {}): {}", szEntry, szTarget, static_cast<const char*>(pErrors->GetBufferPointer()));
      else
        plUiLog::Error("UiBackendDX12: Shader compilation failed ({}, {}, hr=0x{:08X})", szEntry, szTarget, HResultArg(hr));

      SafeRelease(pErrors);
      return PLUI_FAILURE;
    }

    SafeRelease(pErrors);
    return PLUI_SUCCESS;
  }

  /// Straight-alpha "over" blending. Destination alpha accumulates coverage.
  void SetAlphaBlend(D3D12_BLEND_DESC& out_blend)
  {
    out_blend.AlphaToCoverageEnable = FALSE;
    out_blend.IndependentBlendEnable = FALSE;

    D3D12_RENDER_TARGET_BLEND_DESC& rtBlend = out_blend.RenderTarget[0];
    rtBlend.BlendEnable = TRUE;
    rtBlend.LogicOpEnable = FALSE;
    rtBlend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    rtBlend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    rtBlend.BlendOp = D3D12_BLEND_OP_ADD;
    rtBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
    rtBlend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    rtBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    rtBlend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
  }

  /// Solid, no culling (canvases can be seen from behind in 3D), no depth.
  void SetRasterizerAndDepth(D3D12_GRAPHICS_PIPELINE_STATE_DESC& out_desc)
  {
    out_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    out_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    out_desc.RasterizerState.FrontCounterClockwise = FALSE;
    out_desc.RasterizerState.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
    out_desc.RasterizerState.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
    out_desc.RasterizerState.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
    out_desc.RasterizerState.DepthClipEnable = TRUE;
    out_desc.RasterizerState.MultisampleEnable = FALSE;
    out_desc.RasterizerState.AntialiasedLineEnable = FALSE;

    out_desc.DepthStencilState.DepthEnable = FALSE;
    out_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    out_desc.DepthStencilState.StencilEnable = FALSE;
  }
} // namespace

plUiResult plUiBackendDX12::Impl::CreatePipelines()
{
  if (CreateRootSignature().Failed())
    return PLUI_FAILURE;

  if (CreatePso(false, false, &m_pPsoUi2D).Failed())
    return PLUI_FAILURE;
  if (CreatePso(false, true, &m_pPsoUiText2D).Failed())
    return PLUI_FAILURE;
  if (CreatePso(true, false, &m_pPsoUi3D).Failed())
    return PLUI_FAILURE;
  if (CreatePso(true, true, &m_pPsoUiText3D).Failed())
    return PLUI_FAILURE;

  return PLUI_SUCCESS;
}

ID3D12PipelineState* plUiBackendDX12::Impl::GetPso(bool bWorldSpace, bool bSdfText) const
{
  if (bWorldSpace)
    return bSdfText ? m_pPsoUiText3D : m_pPsoUi3D;

  return bSdfText ? m_pPsoUiText2D : m_pPsoUi2D;
}

plUiResult plUiBackendDX12::Impl::CreateRootSignature()
{
  // Parameter 0: 24 root constants (UiDrawRootConstants). 1: one SRV table. 2: one sampler table.
  D3D12_DESCRIPTOR_RANGE srvRange = {};
  srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  srvRange.NumDescriptors = 1;
  srvRange.BaseShaderRegister = 0;
  srvRange.RegisterSpace = 0;
  srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

  D3D12_DESCRIPTOR_RANGE samplerRange = srvRange;
  samplerRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;

  D3D12_ROOT_PARAMETER rootParams[3] = {};
  rootParams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  rootParams[0].Constants.ShaderRegister = 0;
  rootParams[0].Constants.RegisterSpace = 0;
  rootParams[0].Constants.Num32BitValues = kRootConstantCount;
  rootParams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

  rootParams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  rootParams[1].DescriptorTable.NumDescriptorRanges = 1;
  rootParams[1].DescriptorTable.pDescriptorRanges = &srvRange;
  rootParams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

  rootParams[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  rootParams[2].DescriptorTable.NumDescriptorRanges = 1;
  rootParams[2].DescriptorTable.pDescriptorRanges = &samplerRange;
  rootParams[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

  D3D12_ROOT_SIGNATURE_DESC rootDesc = {};
  rootDesc.NumParameters = PLUI_ARRAY_SIZE(rootParams);
  rootDesc.pParameters = rootParams;
  rootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

  ID3DBlob* pSigBlob = nullptr;
  ID3DBlob* pErrBlob = nullptr;
  HRESULT hr = ::D3D12SerializeRootSignature(&rootDesc, D3D_ROOT_SIGNATURE_VERSION_1, &pSigBlob, &pErrBlob);
  if (FAILED(hr))
  {
    if (pErrBlob != nullptr)
      plUiLog::Error("UiBackendDX12: D3D12SerializeRootSignature failed: {}", static_cast<const char*>(pErrBlob->GetBufferPointer()));
    else
      plUiLog::Error("UiBackendDX12: D3D12SerializeRootSignature failed (hr=0x{:08X}).", HResultArg(hr));

    SafeRelease(pErrBlob);
    SafeRelease(pSigBlob);
    return PLUI_FAILURE;
  }
  SafeRelease(pErrBlob);

  hr = m_pDevice->CreateRootSignature(0, pSigBlob->GetBufferPointer(), pSigBlob->GetBufferSize(), IID_PPV_ARGS(&m_pRootSignature));
  SafeRelease(pSigBlob);
  if (FAILED(hr))
  {
    plUiLog::Error("UiBackendDX12: CreateRootSignature failed (hr=0x{:08X}).", HResultArg(hr));
    return PLUI_FAILURE;
  }

  return PLUI_SUCCESS;
}

plUiResult plUiBackendDX12::Impl::CreatePso(bool bWorldSpace, bool bSdfText, ID3D12PipelineState** out_pPso)
{
  ID3DBlob* pVsBlob = nullptr;
  ID3DBlob* pPsBlob = nullptr;

  if (CompileShaderBlob("VSMain", "vs_5_0", bWorldSpace, bSdfText, &pVsBlob).Failed())
    return PLUI_FAILURE;

  if (CompileShaderBlob("PSMain", "ps_5_0", bWorldSpace, bSdfText, &pPsBlob).Failed())
  {
    SafeRelease(pVsBlob);
    return PLUI_FAILURE;
  }

  // Matches plUiVertex and VS_IN in UiBackendDX12Shaders.h.
  const D3D12_INPUT_ELEMENT_DESC inputElements[] = {
    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(plUiVertex, m_vPosition)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(plUiVertex, m_vTexCoord)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(plUiVertex, m_Color)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(plUiVertex, m_vSdfCoord)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(plUiVertex, m_vSdfParams)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"TEXCOORD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(plUiVertex, m_vSdfRadii)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    {"COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0, static_cast<UINT>(offsetof(plUiVertex, m_OutlineColor)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
  };

  D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
  psoDesc.pRootSignature = m_pRootSignature;
  psoDesc.VS = {pVsBlob->GetBufferPointer(), pVsBlob->GetBufferSize()};
  psoDesc.PS = {pPsBlob->GetBufferPointer(), pPsBlob->GetBufferSize()};
  psoDesc.InputLayout = {inputElements, PLUI_ARRAY_SIZE(inputElements)};
  psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  SetAlphaBlend(psoDesc.BlendState);
  psoDesc.SampleMask = UINT_MAX;
  SetRasterizerAndDepth(psoDesc);
  psoDesc.NumRenderTargets = 1;
  psoDesc.RTVFormats[0] = kRenderTargetViewFormat;
  psoDesc.SampleDesc.Count = 1;

  const HRESULT hr = m_pDevice->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(out_pPso));
  SafeRelease(pVsBlob);
  SafeRelease(pPsBlob);

  if (FAILED(hr))
  {
    plUiLog::Error("UiBackendDX12: CreateGraphicsPipelineState failed (hr=0x{:08X})", HResultArg(hr));
    return PLUI_FAILURE;
  }

  return PLUI_SUCCESS;
}
