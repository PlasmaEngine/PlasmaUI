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

/// \brief The tessellated geometry of a vector path, in path units.
struct plUiPathMesh
{
  plUiArray<plUiVec2> m_Triangles;        ///< the fill, consecutive triples
  plUiArray<plUiVec2> m_ContourPoints;    ///< the points of every contour, one after another
  plUiArray<plUiPathContour> m_Contours;  ///< the flattened subpaths, which the stroke follows
  plUiVec2 m_vMin = plUiVec2::MakeZero(); ///< the bounds of every contour point
  plUiVec2 m_vMax = plUiVec2::MakeZero();

  void Clear()
  {
    m_Triangles.clear();
    m_ContourPoints.clear();
    m_Contours.clear();
    m_vMin = plUiVec2::MakeZero();
    m_vMax = plUiVec2::MakeZero();
  }
};

/// \brief Parses SVG/XAML path mini-language data ("M 0,0 L 10,0 ... Z") into flattened
/// stroke contours and ear-clipped triangles (including even-odd hole bridging).
class PLUI_CORE_API plUiPathGeometry
{
public:
  /// Tessellates sPathData into out_mesh, which it clears first.
  ///
  /// Fails when the data is malformed (an unknown command, a missing or bad number, a number after Z) or holds more
  /// points than a path may have. out_mesh then holds what parsed before the error, so a path with a typo near its end
  /// still draws most of its shape.
  static plUiResult Tessellate(plUiStringView sPathData, plUiPathFillRule fillRule, plUiPathMesh& out_mesh);
};
