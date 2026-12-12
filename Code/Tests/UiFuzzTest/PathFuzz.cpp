// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiFuzzTest/UiFuzzTestPCH.h>

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Geometry/UiPathGeometry.h>
#include <UiFuzzTest/UiFuzz.h>

namespace
{
  void AppendNumber(plUiFuzz& fuzz, plUiString& ref_sPath)
  {
    switch (fuzz.Below(14))
    {
      case 0: ref_sPath.append("1e38"); break;
      case 1: ref_sPath.append("-1e39"); break;
      case 2: ref_sPath.append("nan"); break;
      case 3: ref_sPath.append("inf"); break;
      case 4: ref_sPath.append("1e-40"); break;
      case 5: ref_sPath.append("."); break;
      case 6: ref_sPath.append("-"); break;
      case 7: ref_sPath.append("1.2.3"); break;
      case 8: plUiString8::AppendFormat(ref_sPath, "{}", fuzz.Float(-1e6f, 1e6f)); break;
      default: plUiString8::AppendFormat(ref_sPath, "{}", fuzz.Float(-100.0f, 100.0f)); break;
    }
  }

  /// Token soup: commands, numbers good and bad, separators and stray characters.
  void SoupPath(plUiFuzz& fuzz, plUiString& out_sPath)
  {
    static const char* commands[] = {"M", "m", "L", "l", "H", "h", "V", "v", "C", "c", "S", "s", "Q", "q", "T", "t", "A", "a", "Z", "z", "F0", "F1", "F", "X"};
    static const char* separators[] = {" ", ",", "  ", "\t", "\n", "", ",,"};
    out_sPath.clear();
    const std::uint32_t uiTokens = fuzz.Below(80);
    for (std::uint32_t i = 0; i < uiTokens; ++i)
    {
      if (fuzz.Chance(25))
        out_sPath.append(fuzz.Pick(commands));
      else if (fuzz.Chance(3))
        out_sPath.push_back(static_cast<char>(fuzz.Range(33, 126)));
      else
        AppendNumber(fuzz, out_sPath);
      out_sPath.append(fuzz.Pick(separators));
    }
  }

  /// Well-formed polygons that stress the ear clipper: duplicate points, collinear runs, self-intersections, rings
  /// nested and touching, very large and very small coordinates, and arcs with zero or huge radii.
  void PolygonPath(plUiFuzz& fuzz, plUiString& out_sPath)
  {
    out_sPath.clear();
    static const float scales[] = {1e-6f, 1e-3f, 1.0f, 100.0f, 1e5f, 1e9f};
    const float fScale = fuzz.Pick(scales);
    const std::uint32_t uiContours = 1 + fuzz.Below(5);
    for (std::uint32_t c = 0; c < uiContours; ++c)
    {
      const std::uint32_t uiPoints = fuzz.Below(40);
      const float cx = fuzz.Float(-1.0f, 1.0f) * fScale;
      const float cy = fuzz.Float(-1.0f, 1.0f) * fScale;
      float x = cx;
      float y = cy;
      plUiString8::AppendFormat(out_sPath, "M {} {} ", x, y);
      for (std::uint32_t i = 0; i < uiPoints; ++i)
      {
        const float fControlX = cx + fuzz.Float(-2.0f, 2.0f) * fScale;
        const float fControlY = cy + fuzz.Float(-2.0f, 2.0f) * fScale;
        switch (fuzz.Below(5))
        {
          case 0: break;                     // duplicate point
          case 1: x += fScale * 0.1f; break; // collinear run
          case 2:
          {
            const float a = fuzz.Float(0.0f, 6.2831853f);
            x = cx + plUiMath::Cos(a) * fScale * 0.5f;
            y = cy + plUiMath::Sin(a) * fScale * 0.5f;
            break;
          }
          default:
            x = cx + fuzz.Float(-1.0f, 1.0f) * fScale;
            y = cy + fuzz.Float(-1.0f, 1.0f) * fScale;
            break;
        }

        switch (fuzz.Below(6))
        {
          case 0: plUiString8::AppendFormat(out_sPath, "Q {} {} {} {} ", fControlX, fControlY, x, y); break;
          case 1:
            plUiString8::AppendFormat(out_sPath, "C {} {} {} {} {} {} ", fControlX, fControlY, cx + fuzz.Float(-2.0f, 2.0f) * fScale, cy + fuzz.Float(-2.0f, 2.0f) * fScale, x, y);
            break;
          case 2:
            plUiString8::AppendFormat(out_sPath, "A {} {} {} {} {} {} {} ", fuzz.Chance(30) ? 0.0f : fuzz.Float(0.0f, 2.0f) * fScale, fuzz.Float(0.0f, 2.0f) * fScale, fuzz.Float(-720.0f, 720.0f), fuzz.Below(2), fuzz.Below(2), x, y);
            break;
          default: plUiString8::AppendFormat(out_sPath, "L {} {} ", x, y); break;
        }
      }
      if (fuzz.Chance(70))
        out_sPath.append("Z ");
    }
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Fuzz, PathTessellation)
{
  plUiFuzz fuzz("PathTessellation", 2000);

  plUiString sPath;
  plUiPathMesh mesh;
  const plUiArray<plUiVec2>& triangles = mesh.m_Triangles;
  const plUiArray<plUiVec2>& contourPoints = mesh.m_ContourPoints;
  const plUiArray<plUiPathContour>& contours = mesh.m_Contours;
  plUiDrawBuilder builder;
  plUiDrawOutput output;
  double fWorstSeconds = 0.0;

  while (fuzz.Next())
  {
    if (fuzz.Chance(40))
      SoupPath(fuzz, sPath);
    else
      PolygonPath(fuzz, sPath);

    const plUiPathFillRule fillRule = fuzz.Chance(50) ? plUiPathFillRule::EvenOdd : plUiPathFillRule::Separate;

    const plUiTimePoint start = plUiTime::Now();
    // random soup may be malformed: only the geometry's soundness is checked, not the result
    plUiPathGeometry::Tessellate(sPath, fillRule, mesh).IgnoreResult();
    const double fSeconds = plUiTime::ToSeconds(plUiTime::Now() - start);
    fWorstSeconds = plUiMath::Max(fWorstSeconds, fSeconds);

    if (!fuzz.Check(triangles.size() % 3 == 0, "whole triangles"))
      break;
    bool bContoursInRange = true;
    for (const plUiPathContour& contour : contours)
      bContoursInRange &= contour.m_uiFirstPoint + contour.m_uiPointCount <= contourPoints.size();
    if (!fuzz.Check(bContoursInRange, "contours within the contour points"))
      break;
    if (!fuzz.Check(fSeconds < 2.0, "tessellation finishes in under 2 s"))
      break;

    // The same path through the draw builder, with a random rect, stretch and feather.
    output.Clear();
    builder.Begin(output, plUiRectU32(0, 0, 512, 512));
    builder.SetGeometryFeather(fuzz.Chance(50) ? 0.0f : fuzz.Float(0.0f, 4.0f));
    const plUiRect rect(fuzz.Float(-100.0f, 500.0f), fuzz.Float(-100.0f, 500.0f), fuzz.Float(-10.0f, 600.0f), fuzz.Float(-10.0f, 600.0f));
    static const plUiPathStretch stretches[] = {plUiPathStretch::Uniform, plUiPathStretch::Fill, plUiPathStretch::None};
    builder.AddPath(sPath, rect, plUiColor8(255, 255, 255, 255), fillRule, fuzz.Pick(stretches));

    bool bIndicesInRange = true;
    for (std::uint32_t uiIndex : output.m_Indices)
      bIndicesInRange &= uiIndex < output.m_Vertices.size();
    if (!fuzz.Check(bIndicesInRange, "AddPath indices in range"))
      break;
    if (!fuzz.Check(output.m_Indices.size() % 3 == 0, "AddPath whole triangles"))
      break;
  }

  plUiString sMessage;
  sMessage = plUiString8::Format("Slowest tessellation: {:.2f} ms", fWorstSeconds * 1000.0);
  plUiFuzz::Report(sMessage);
}
