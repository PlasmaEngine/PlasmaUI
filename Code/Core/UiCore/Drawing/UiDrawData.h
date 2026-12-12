// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiCore/UiCoreDLL.h>

/// \brief A texture a backend created (plUiDrawBackend::CreateTexture()); the value is backend-defined.
using plUiTextureId = std::uint64_t;

/// \brief No texture: a draw batch with this id is untextured (white).
constexpr plUiTextureId plUiInvalidTextureId = 0;

/// \brief One UI vertex emitted by layout/drawing and consumed by any GPU backend.
///
/// Colors are stored as 8-bit sRGB (plUiColor8) and linearized in the vertex shader
/// (SrgbToLinear), eliminating 8-bit linear quantization banding in dark themes and shadows
/// while staying compatible with RGBAUByteNormalized across D3D12, Vulkan, Metal, and OpenGL.
///
/// Backends read the members by offsetof, so their order and size are the vertex layout of every shader.
struct plUiVertex
{
  plUiVec3 m_vPosition;
  plUiVec2 m_vTexCoord;
  plUiColor8 m_Color;

  // SDF brush parameters, constant across each quad (interpolation is exact).
  // m_vSdfCoord: localU, localV (0..1 across the quad), mode (0 plain / 1 fill / 2 border / 3 shadow / 4 dot grid), softness px
  // m_vSdfParams: modes 1-3: halfWidth px, halfHeight px, borderWidth px, 0; mode 4: originX px, originY px, pitch px, dotRadius px
  // m_vSdfRadii: corner radii px (TL, TR, BR, BL)
  plUiVec4 m_vSdfCoord;
  plUiVec4 m_vSdfParams;
  plUiVec4 m_vSdfRadii;
  plUiColor8 m_OutlineColor; ///< border color (mode 2) or SDF text outline color
};

/// \brief Engine-agnostic UI draw batch referencing an opaque backend texture handle.
struct plUiDrawBatch
{
  std::uint32_t m_uiFirstIndex = 0;
  std::uint32_t m_uiIndexCount = 0;
  plUiTextureId m_uiTextureId = plUiInvalidTextureId; ///< plUiInvalidTextureId = white untextured quad; otherwise a backend texture
  bool m_bSdfText = false;                            ///< render with the SDF text shader
  plUiRectU32 m_ScissorRect = plUiRectU32(0, 0, 0, 0);
};

/// \brief Complete engine-agnostic UI draw payload produced for a frame.
struct plUiDrawOutput
{
  plUiArray<plUiVertex> m_Vertices;
  plUiArray<std::uint32_t> m_Indices;
  plUiArray<plUiDrawBatch> m_Batches;

  void Clear()
  {
    m_Vertices.clear();
    m_Indices.clear();
    m_Batches.clear();
  }
};
