// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiCore/UiCoreDLL.h>

/// \brief One UI vertex emitted by layout/drawing and consumed by any GPU backend.
///
/// Colors are stored as 8-bit sRGB (plUiColor8) and linearized in the vertex shader
/// (SrgbToLinear), eliminating 8-bit linear quantization banding in dark themes and shadows
/// while staying compatible with RGBAUByteNormalized across D3D12, Vulkan, Metal, and OpenGL.
struct plUiVertex
{

  plUiVec3 m_Position;
  plUiVec2 m_TexCoord;
  plUiColor8 m_Color;

  // SDF brush parameters, constant across each quad (interpolation is exact).
  // m_SdfCoord: localU, localV (0..1 across the quad), mode (0 plain / 1 fill / 2 border / 3 shadow / 4 dot grid), softness px
  // m_SdfParams: modes 1-3: halfWidth px, halfHeight px, borderWidth px, 0; mode 4: originX px, originY px, pitch px, dotRadius px
  // m_SdfRadii: corner radii px (TL, TR, BR, BL)
  plUiVec4 m_SdfCoord;
  plUiVec4 m_SdfParams;
  plUiVec4 m_SdfRadii;
  plUiColor8 m_ColorB; ///< border color (mode 2) or SDF text outline color
};

/// \brief Engine-agnostic UI draw batch referencing an opaque backend texture handle.
struct plUiDrawBatch
{

  std::uint32_t m_uiFirstIndex = 0;
  std::uint32_t m_uiIndexCount = 0;
  std::uint64_t m_uiTextureId = 0; ///< 0 = white untextured quad; otherwise backend-defined texture id
  bool m_bSdfText = false;    ///< render with the SDF text shader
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
