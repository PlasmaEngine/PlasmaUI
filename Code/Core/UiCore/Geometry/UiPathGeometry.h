// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiVec.h>
#include <UiCore/Types/UiTypes.h>
#include <UiCore/UiCoreDLL.h>

/// \brief One flattened subpath of a parsed SVG/XAML vector path.
struct plUiPathContour
{
  std::uint32_t m_uiFirstPoint = 0;
  std::uint32_t m_uiPointCount = 0;
  bool m_bClosed = false;

  /// Whether the fill lies outside this contour rather than inside it: an even-odd hole. Contours of fewer than three
  /// points have no fill.
  bool m_bHole = false;
};

/// \brief Parses SVG/XAML path mini-language data ("M 0,0 L 10,0 ... Z") into flattened
/// stroke contours and ear-clipped triangles (including even-odd hole bridging).
class PLUI_CORE_API plUiPathGeometry
{
public:
  static void Tessellate(plUiStringView sPathData, plUiPathFillRule::Enum fillRule,
    plUiArray<plUiVec2>& out_triangles,
    plUiArray<plUiVec2>& out_contourPoints,
    plUiArray<plUiPathContour>& out_contours,
    plUiVec2& out_vMin,
    plUiVec2& out_vMax);
};
