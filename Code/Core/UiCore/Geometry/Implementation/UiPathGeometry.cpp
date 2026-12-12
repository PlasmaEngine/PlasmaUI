// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiMath.h>
#include <UiCore/Geometry/UiPathGeometry.h>

namespace
{
  constexpr std::uint32_t s_uiMaxPathPoints = 8192;

  struct PathParser
  {
    const char* m_szCur = nullptr;
    const char* m_szEnd = nullptr;

    void SkipSeparators()
    {
      while (m_szCur < m_szEnd && (*m_szCur == ' ' || *m_szCur == ',' || *m_szCur == '\t' || *m_szCur == '\r' || *m_szCur == '\n'))
        ++m_szCur;
    }

    bool AtEnd()
    {
      SkipSeparators();
      return m_szCur >= m_szEnd;
    }

    bool PeekIsNumber()
    {
      SkipSeparators();
      if (m_szCur >= m_szEnd)
        return false;
      const char c = *m_szCur;
      return (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.';
    }

    bool ReadFloat(float& out_fValue)
    {
      SkipSeparators();

      const char* szStart = m_szCur;
      if (m_szCur < m_szEnd && (*m_szCur == '-' || *m_szCur == '+'))
        ++m_szCur;
      while (m_szCur < m_szEnd && ((*m_szCur >= '0' && *m_szCur <= '9') || *m_szCur == '.'))
        ++m_szCur;
      if (m_szCur < m_szEnd && (*m_szCur == 'e' || *m_szCur == 'E'))
      {
        ++m_szCur;
        if (m_szCur < m_szEnd && (*m_szCur == '-' || *m_szCur == '+'))
          ++m_szCur;
        while (m_szCur < m_szEnd && *m_szCur >= '0' && *m_szCur <= '9')
          ++m_szCur;
      }

      if (m_szCur == szStart)
        return false;

      const std::optional<double> fValue = plUiString8::ParseDouble(plUiStringView(szStart, m_szCur));
      if (!fValue)
        return false;

      out_fValue = static_cast<float>(*fValue);
      return true;
    }

    bool ReadPoint(plUiVec2& out_vPoint)
    {
      return ReadFloat(out_vPoint.x) && ReadFloat(out_vPoint.y);
    }
  };

  using SubPath = plUiArray<plUiVec2>;

  void AddPoint(SubPath& ref_subPath, const plUiVec2& vPoint, std::uint32_t& ref_uiTotalPoints)
  {
    if (ref_uiTotalPoints >= s_uiMaxPathPoints)
      return;

    // skip duplicates (flattening steps can produce them)
    if (!ref_subPath.empty() && (ref_subPath.back() - vPoint).GetLengthSquared() < 0.0001f)
      return;

    ref_subPath.push_back(vPoint);
    ++ref_uiTotalPoints;
  }

  void FlattenCubic(SubPath& ref_subPath, const plUiVec2& vP0, const plUiVec2& vP1, const plUiVec2& vP2, const plUiVec2& vP3, std::uint32_t& ref_uiTotalPoints)
  {
    constexpr std::uint32_t uiSteps = 16;
    for (std::uint32_t i = 1; i <= uiSteps; ++i)
    {
      const float t = static_cast<float>(i) / uiSteps;
      const float u = 1.0f - t;
      const plUiVec2 p = vP0 * (u * u * u) + vP1 * (3.0f * u * u * t) + vP2 * (3.0f * u * t * t) + vP3 * (t * t * t);
      AddPoint(ref_subPath, p, ref_uiTotalPoints);
    }
  }

  void FlattenQuadratic(SubPath& ref_subPath, const plUiVec2& vP0, const plUiVec2& vP1, const plUiVec2& vP2, std::uint32_t& ref_uiTotalPoints)
  {
    constexpr std::uint32_t uiSteps = 12;
    for (std::uint32_t i = 1; i <= uiSteps; ++i)
    {
      const float t = static_cast<float>(i) / uiSteps;
      const float u = 1.0f - t;
      const plUiVec2 p = vP0 * (u * u) + vP1 * (2.0f * u * t) + vP2 * (t * t);
      AddPoint(ref_subPath, p, ref_uiTotalPoints);
    }
  }

  /// SVG endpoint-parameterized elliptical arc, flattened to line segments.
  void FlattenArc(SubPath& ref_subPath, const plUiVec2& vFrom, float fRx, float fRy, float fXRotDeg, bool bLargeArc, bool bSweep, const plUiVec2& vTo, std::uint32_t& ref_uiTotalPoints)
  {
    fRx = plUiMath::Abs(fRx);
    fRy = plUiMath::Abs(fRy);

    if (fRx < 0.0001f || fRy < 0.0001f || (vFrom - vTo).GetLengthSquared() < 0.0001f)
    {
      AddPoint(ref_subPath, vTo, ref_uiTotalPoints);
      return;
    }

    const float fPhi = plUiMath::DegToRad(fXRotDeg);
    const float fCosPhi = plUiMath::Cos(fPhi);
    const float fSinPhi = plUiMath::Sin(fPhi);

    // to center parameterization (SVG spec appendix)
    const plUiVec2 vHalf = (vFrom - vTo) * 0.5f;
    const plUiVec2 vP1(fCosPhi * vHalf.x + fSinPhi * vHalf.y, -fSinPhi * vHalf.x + fCosPhi * vHalf.y);

    float fLambda = (vP1.x * vP1.x) / (fRx * fRx) + (vP1.y * vP1.y) / (fRy * fRy);
    if (fLambda > 1.0f)
    {
      const float fScale = plUiMath::Sqrt(fLambda);
      fRx *= fScale;
      fRy *= fScale;
    }

    const float fRx2 = fRx * fRx;
    const float fRy2 = fRy * fRy;
    const float fNum = plUiMath::Max(fRx2 * fRy2 - fRx2 * vP1.y * vP1.y - fRy2 * vP1.x * vP1.x, 0.0f);
    const float fDen = fRx2 * vP1.y * vP1.y + fRy2 * vP1.x * vP1.x;
    float fCoef = fDen > 0.0f ? plUiMath::Sqrt(fNum / fDen) : 0.0f;
    if (bLargeArc == bSweep)
      fCoef = -fCoef;

    const plUiVec2 vCp(fCoef * fRx * vP1.y / fRy, -fCoef * fRy * vP1.x / fRx);
    const plUiVec2 vCenter(
      fCosPhi * vCp.x - fSinPhi * vCp.y + (vFrom.x + vTo.x) * 0.5f,
      fSinPhi * vCp.x + fCosPhi * vCp.y + (vFrom.y + vTo.y) * 0.5f);

    auto angleOf = [&](const plUiVec2& v) { return plUiMath::ATan2(v.y, v.x); };

    const float fStart = angleOf(plUiVec2((vP1.x - vCp.x) / fRx, (vP1.y - vCp.y) / fRy));
    float fDelta = angleOf(plUiVec2((-vP1.x - vCp.x) / fRx, (-vP1.y - vCp.y) / fRy)) - fStart;

    if (!bSweep && fDelta > 0.0f)
      fDelta -= 2.0f * plUiMath::Pi<float>;
    else if (bSweep && fDelta < 0.0f)
      fDelta += 2.0f * plUiMath::Pi<float>;

    const std::uint32_t uiSteps = plUiMath::Clamp<std::uint32_t>(static_cast<std::uint32_t>(plUiMath::Abs(fDelta) / 0.26f) + 1, 2, 48); // ~15° per step

    for (std::uint32_t i = 1; i <= uiSteps; ++i)
    {
      const float fAngle = fStart + fDelta * (static_cast<float>(i) / uiSteps);
      const float fCosA = plUiMath::Cos(fAngle);
      const float fSinA = plUiMath::Sin(fAngle);
      const plUiVec2 p(
        vCenter.x + fRx * fCosA * fCosPhi - fRy * fSinA * fSinPhi,
        vCenter.y + fRx * fCosA * fSinPhi + fRy * fSinA * fCosPhi);
      AddPoint(ref_subPath, p, ref_uiTotalPoints);
    }
  }

  /// Flattens path data into subpaths; out_closed tells which ended with Z. Subpaths with fewer than two points are
  /// dropped.
  /// Returns false when the data is malformed or too long; the subpaths then hold what parsed before that.
  bool ParsePathData(plUiStringView sData, plUiArray<SubPath>& out_subPaths, plUiArray<bool>& out_closed)
  {
    bool bValid = true;

    PathParser parser;
    parser.m_szCur = sData.data();
    parser.m_szEnd = sData.data() + sData.size();

    // XAML fill-rule prefix ("F0" / "F1")
    parser.SkipSeparators();
    if (parser.m_szCur + 2 <= parser.m_szEnd && (*parser.m_szCur == 'F' || *parser.m_szCur == 'f'))
      parser.m_szCur += 2;

    std::uint32_t uiTotalPoints = 0;
    plUiVec2 vCurrent = plUiVec2::MakeZero();
    plUiVec2 vSubStart = plUiVec2::MakeZero();
    plUiVec2 vLastControl = plUiVec2::MakeZero();
    char cLastCommand = 0;

    SubPath* pCurrent = nullptr;

    auto beginSubPath = [&](const plUiVec2& vStart)
    {
      pCurrent = &out_subPaths.emplace_back();
      out_closed.push_back(false);
      AddPoint(*pCurrent, vStart, uiTotalPoints);
      vSubStart = vStart;
    };

    while (!parser.AtEnd())
    {
      char cCommand = *parser.m_szCur;

      if (parser.PeekIsNumber())
      {
        // implicit command repetition; an implicit M continues as L
        if (cLastCommand == 'M')
          cCommand = 'L';
        else if (cLastCommand == 'm')
          cCommand = 'l';
        else if (cLastCommand == 'Z' || cLastCommand == 'z')
        {
          bValid = false; // Z takes no numbers, so repeating it would never consume this one: an error, as in SVG
          break;
        }
        else
          cCommand = cLastCommand;
      }
      else
      {
        ++parser.m_szCur;
      }

      if (cCommand == 0)
      {
        bValid = false; // a number before any command
        break;
      }

      const bool bRelative = cCommand >= 'a' && cCommand <= 'z';
      const char cUpper = bRelative ? static_cast<char>(cCommand - 'a' + 'A') : cCommand;
      const plUiVec2 vBase = bRelative ? vCurrent : plUiVec2::MakeZero();

      bool bOk = true;

      switch (cUpper)
      {
        case 'M':
        {
          plUiVec2 p;
          bOk = parser.ReadPoint(p);
          if (bOk)
          {
            vCurrent = vBase + p;
            beginSubPath(vCurrent);
          }
          break;
        }

        case 'L':
        {
          plUiVec2 p;
          bOk = parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            vCurrent = vBase + p;
            AddPoint(*pCurrent, vCurrent, uiTotalPoints);
          }
          break;
        }

        case 'H':
        {
          float x = 0.0f;
          bOk = parser.ReadFloat(x);
          if (bOk && pCurrent != nullptr)
          {
            vCurrent.x = (bRelative ? vCurrent.x : 0.0f) + x;
            AddPoint(*pCurrent, vCurrent, uiTotalPoints);
          }
          break;
        }

        case 'V':
        {
          float y = 0.0f;
          bOk = parser.ReadFloat(y);
          if (bOk && pCurrent != nullptr)
          {
            vCurrent.y = (bRelative ? vCurrent.y : 0.0f) + y;
            AddPoint(*pCurrent, vCurrent, uiTotalPoints);
          }
          break;
        }

        case 'C':
        {
          plUiVec2 c1, c2, p;
          bOk = parser.ReadPoint(c1) && parser.ReadPoint(c2) && parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            FlattenCubic(*pCurrent, vCurrent, vBase + c1, vBase + c2, vBase + p, uiTotalPoints);
            vLastControl = vBase + c2;
            vCurrent = vBase + p;
          }
          break;
        }

        case 'S':
        {
          plUiVec2 c2, p;
          bOk = parser.ReadPoint(c2) && parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            const char cPrev = cLastCommand >= 'a' ? static_cast<char>(cLastCommand - 'a' + 'A') : cLastCommand;
            const plUiVec2 c1 = (cPrev == 'C' || cPrev == 'S') ? vCurrent * 2.0f - vLastControl : vCurrent;
            FlattenCubic(*pCurrent, vCurrent, c1, vBase + c2, vBase + p, uiTotalPoints);
            vLastControl = vBase + c2;
            vCurrent = vBase + p;
          }
          break;
        }

        case 'Q':
        {
          plUiVec2 c1, p;
          bOk = parser.ReadPoint(c1) && parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            FlattenQuadratic(*pCurrent, vCurrent, vBase + c1, vBase + p, uiTotalPoints);
            vLastControl = vBase + c1;
            vCurrent = vBase + p;
          }
          break;
        }

        case 'T':
        {
          plUiVec2 p;
          bOk = parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            const char cPrev = cLastCommand >= 'a' ? static_cast<char>(cLastCommand - 'a' + 'A') : cLastCommand;
            const plUiVec2 c1 = (cPrev == 'Q' || cPrev == 'T') ? vCurrent * 2.0f - vLastControl : vCurrent;
            FlattenQuadratic(*pCurrent, vCurrent, c1, vBase + p, uiTotalPoints);
            vLastControl = c1;
            vCurrent = vBase + p;
          }
          break;
        }

        case 'A':
        {
          float fRx = 0, fRy = 0, fRot = 0, fLarge = 0, fSweep = 0;
          plUiVec2 p;
          bOk = parser.ReadFloat(fRx) && parser.ReadFloat(fRy) && parser.ReadFloat(fRot) && parser.ReadFloat(fLarge) && parser.ReadFloat(fSweep) && parser.ReadPoint(p);
          if (bOk && pCurrent != nullptr)
          {
            const plUiVec2 vTo = vBase + p;
            FlattenArc(*pCurrent, vCurrent, fRx, fRy, fRot, fLarge != 0.0f, fSweep != 0.0f, vTo, uiTotalPoints);
            vCurrent = vTo;
          }
          break;
        }

        case 'Z':
          vCurrent = vSubStart;
          if (pCurrent != nullptr)
            out_closed.back() = true;
          pCurrent = nullptr;
          break;

        default:
          bOk = false; // unknown command: abort parsing (partial shape is better than garbage)
          break;
      }

      if (!bOk)
      {
        bValid = false;
        break;
      }

      cLastCommand = cCommand;

      if (uiTotalPoints >= s_uiMaxPathPoints)
      {
        bValid = false;
        break;
      }
    }

    // drop degenerate subpaths (in order: holes are matched to their outlines by position, not index)
    for (std::uint32_t i = out_subPaths.size(); i-- > 0;)
    {
      // a closing point identical to the start is redundant
      SubPath& subPath = out_subPaths[i];
      if (subPath.size() >= 3 && (subPath.back() - subPath[0]).GetLengthSquared() < 0.0001f)
      {
        subPath.pop_back();
        out_closed[i] = true;
      }

      if (subPath.size() < 2)
      {
        out_subPaths.erase(out_subPaths.begin() + i);
        out_closed.erase(out_closed.begin() + i);
      }
    }

    return bValid;
  }

  // ————— ear-clipping triangulation —————

  float SignedArea(const SubPath& polygon)
  {
    float fArea = 0.0f;
    for (std::uint32_t i = 0; i < polygon.size(); ++i)
    {
      const plUiVec2& a = polygon[i];
      const plUiVec2& b = polygon[(i + 1) % polygon.size()];
      fArea += a.x * b.y - b.x * a.y;
    }
    return fArea * 0.5f;
  }

  float Cross2(const plUiVec2& vO, const plUiVec2& vA, const plUiVec2& vB)
  {
    return (vA.x - vO.x) * (vB.y - vO.y) - (vA.y - vO.y) * (vB.x - vO.x);
  }

  bool PointInTriangle(const plUiVec2& p, const plUiVec2& a, const plUiVec2& b, const plUiVec2& c)
  {
    const float d1 = Cross2(p, a, b);
    const float d2 = Cross2(p, b, c);
    const float d3 = Cross2(p, c, a);

    const bool bHasNeg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    const bool bHasPos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(bHasNeg && bHasPos);
  }

  void Triangulate(const SubPath& polygon, plUiArray<plUiVec2>& out_triangles)
  {
    const std::uint32_t uiCount = polygon.size();
    if (uiCount < 3)
      return;

    const float fOrientation = SignedArea(polygon) >= 0.0f ? 1.0f : -1.0f;

    plUiSmallArray<std::uint32_t, 64> indices;
    indices.resize(uiCount);
    for (std::uint32_t i = 0; i < uiCount; ++i)
      indices[i] = i;

    std::uint32_t uiGuard = 0;

    while (indices.size() > 3 && uiGuard < uiCount * uiCount)
    {
      bool bClipped = false;

      for (std::uint32_t i = 0; i < indices.size(); ++i)
      {
        const std::uint32_t uiPrev = indices[(i + indices.size() - 1) % indices.size()];
        const std::uint32_t uiCurr = indices[i];
        const std::uint32_t uiNext = indices[(i + 1) % indices.size()];

        const plUiVec2& a = polygon[uiPrev];
        const plUiVec2& b = polygon[uiCurr];
        const plUiVec2& c = polygon[uiNext];

        // convex (respecting winding)?
        if (Cross2(a, b, c) * fOrientation <= 0.00001f)
          continue;

        // no other vertex inside? (bridged holes repeat their bridge points: copies of a corner do not count)
        bool bContains = false;
        for (std::uint32_t j = 0; j < indices.size(); ++j)
        {
          const std::uint32_t uiTest = indices[j];
          if (uiTest == uiPrev || uiTest == uiCurr || uiTest == uiNext)
            continue;

          const plUiVec2& vTest = polygon[uiTest];
          if (vTest.IsEqual(a, 0.0001f) || vTest.IsEqual(b, 0.0001f) || vTest.IsEqual(c, 0.0001f))
            continue;

          if (PointInTriangle(vTest, a, b, c))
          {
            bContains = true;
            break;
          }
        }

        if (bContains)
          continue;

        out_triangles.push_back(a);
        out_triangles.push_back(b);
        out_triangles.push_back(c);
        indices.erase(indices.begin() + i);
        bClipped = true;
        break;
      }

      ++uiGuard;

      if (!bClipped)
        break; // degenerate (self-intersecting) remainder: stop cleanly
    }

    if (indices.size() == 3)
    {
      out_triangles.push_back(polygon[indices[0]]);
      out_triangles.push_back(polygon[indices[1]]);
      out_triangles.push_back(polygon[indices[2]]);
    }
  }

  // ————— even-odd: holes bridged into their outlines —————

  bool PointInPolygon(const plUiVec2& p, const SubPath& polygon)
  {
    bool bInside = false;
    for (std::uint32_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
    {
      const plUiVec2& a = polygon[i];
      const plUiVec2& b = polygon[j];
      if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
        bInside = !bInside;
    }
    return bInside;
  }

  bool SegmentsCross(const plUiVec2& a, const plUiVec2& b, const plUiVec2& c, const plUiVec2& d)
  {
    const float d1 = Cross2(c, d, a);
    const float d2 = Cross2(c, d, b);
    const float d3 = Cross2(a, b, c);
    const float d4 = Cross2(a, b, d);
    return ((d1 > 0.0f) != (d2 > 0.0f)) && ((d3 > 0.0f) != (d4 > 0.0f)) && d1 != 0.0f && d2 != 0.0f && d3 != 0.0f && d4 != 0.0f;
  }

  /// Whether v lies on the segment from p to q, strictly between its ends.
  bool IsPointOnSegment(const plUiVec2& p, const plUiVec2& q, const plUiVec2& v)
  {
    if (v.IsEqual(p, 0.0001f) || v.IsEqual(q, 0.0001f) || plUiMath::Abs(Cross2(p, q, v)) > 0.001f)
      return false;

    const plUiVec2 vDir = q - p;
    const float t = (v - p).Dot(vDir) / vDir.GetLengthSquared();
    return t > 0.0f && t < 1.0f;
  }

  /// Whether the segments p-q and a-b lie on one line and share more than a point.
  bool SegmentsOverlap(const plUiVec2& p, const plUiVec2& q, const plUiVec2& a, const plUiVec2& b)
  {
    if (plUiMath::Abs(Cross2(p, q, a)) > 0.001f || plUiMath::Abs(Cross2(p, q, b)) > 0.001f)
      return false;

    const plUiVec2 vDir = q - p;
    const float fLengthSquared = vDir.GetLengthSquared();
    if (fLengthSquared <= 0.0f)
      return false;

    const float ta = (a - p).Dot(vDir) / fLengthSquared;
    const float tb = (b - p).Dot(vDir) / fLengthSquared;
    const float fOverlap = plUiMath::Min(1.0f, plUiMath::Max(ta, tb)) - plUiMath::Max(0.0f, plUiMath::Min(ta, tb));
    return fOverlap * plUiMath::Sqrt(fLengthSquared) > 0.001f;
  }

  /// Whether a bridge from p to q crosses no edge of the polygons (edges touching p or q do not count). A bridge that
  /// runs along an edge or through another vertex is blocked too: it would cut the polygon into pieces that touch.
  bool IsBridgeVisible(const plUiVec2& p, const plUiVec2& q, plUiSpan<const SubPath* const> polygons)
  {
    for (const SubPath* pPolygon : polygons)
    {
      for (std::uint32_t i = 0; i < pPolygon->size(); ++i)
      {
        const plUiVec2& a = (*pPolygon)[i];
        const plUiVec2& b = (*pPolygon)[(i + 1) % pPolygon->size()];
        if (SegmentsCross(p, q, a, b) || SegmentsOverlap(p, q, a, b) || IsPointOnSegment(p, q, a))
          return false;
      }
    }
    return true;
  }

  /// Whether p lies inside the corner of polygon at vertex i, so a bridge from the vertex towards p starts inside the
  /// fill. A vertex that a bridge repeats has one copy per corner, and only one of them opens towards p.
  bool IsInsideCorner(const SubPath& polygon, std::uint32_t i, const plUiVec2& p, float fOrientation)
  {
    const std::uint32_t uiCount = polygon.size();
    const plUiVec2& a = polygon[(i + uiCount - 1) % uiCount];
    const plUiVec2& v = polygon[i];
    const plUiVec2& c = polygon[(i + 1) % uiCount];
    const bool bLeftOfIn = Cross2(a, v, p) * fOrientation > 0.0f;
    const bool bLeftOfOut = Cross2(v, c, p) * fOrientation > 0.0f;
    return Cross2(a, v, c) * fOrientation > 0.0f ? (bLeftOfIn && bLeftOfOut) : (bLeftOfIn || bLeftOfOut);
  }

  std::uint32_t GetRightmostVertex(const SubPath& polygon)
  {
    std::uint32_t uiBest = 0;
    for (std::uint32_t i = 1; i < polygon.size(); ++i)
    {
      if (polygon[i].x > polygon[uiBest].x)
        uiBest = i;
    }
    return uiBest;
  }

  /// Cuts a hole into an outline: from the hole's rightmost vertex a bridge runs to the nearest outline vertex it can
  /// see, around the hole (wound against the outline) and back along the same bridge. The outline already holds the
  /// bridges of earlier holes, so later bridges neither cross them nor attach to the wrong copy of a shared vertex.
  void BridgeHole(SubPath& ref_outline, SubPath hole, plUiSpan<const SubPath* const> holes)
  {
    const float fOrientation = SignedArea(ref_outline) >= 0.0f ? 1.0f : -1.0f;
    if ((fOrientation > 0.0f) == (SignedArea(hole) >= 0.0f))
    {
      for (std::uint32_t i = 0, j = hole.size() - 1; i < j; ++i, --j)
        plUiMath::Swap(hole[i], hole[j]);
    }

    const std::uint32_t uiHoleVertex = GetRightmostVertex(hole);
    const plUiVec2 vHole = hole[uiHoleVertex];

    plUiSmallArray<const SubPath*, 9> obstacles;
    obstacles.push_back(&ref_outline);
    plUiAppend(obstacles, holes);

    std::uint32_t uiOutlineVertex = plUiInvalidIndex;
    float fBestDistance = plUiMath::MaxValue<float>();
    for (std::uint32_t i = 0; i < ref_outline.size(); ++i)
    {
      const float fDistance = (ref_outline[i] - vHole).GetLengthSquared();
      if (fDistance < fBestDistance && IsInsideCorner(ref_outline, i, vHole, fOrientation) && IsBridgeVisible(vHole, ref_outline[i], obstacles))
      {
        fBestDistance = fDistance;
        uiOutlineVertex = i;
      }
    }

    if (uiOutlineVertex == plUiInvalidIndex)
      return; // no visible vertex (self-intersecting input): the hole stays filled

    SubPath merged;
    for (std::uint32_t i = 0; i <= uiOutlineVertex; ++i)
      merged.push_back(ref_outline[i]);
    for (std::uint32_t i = 0; i <= hole.size(); ++i)
      merged.push_back(hole[(uiHoleVertex + i) % hole.size()]);
    for (std::uint32_t i = uiOutlineVertex; i < ref_outline.size(); ++i)
      merged.push_back(ref_outline[i]);

    ref_outline = std::move(merged);
  }

  /// The even-odd fill: a subpath inside an odd number of others is a hole of the one directly around it.
  void TriangulateEvenOdd(const plUiArray<SubPath>& subPaths, plUiArray<plUiVec2>& out_triangles)
  {
    const std::uint32_t uiCount = subPaths.size();

    // nesting depth and the subpath directly around each one (the smallest containing it)
    plUiSmallArray<std::uint32_t, 16> depth;
    plUiSmallArray<std::int32_t, 16> parent;
    depth.resize(uiCount);
    parent.resize(uiCount);

    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      parent[i] = -1;
      float fSmallest = plUiMath::MaxValue<float>();

      for (std::uint32_t j = 0; j < uiCount; ++j)
      {
        if (i == j || !PointInPolygon(subPaths[i][0], subPaths[j]))
          continue;

        ++depth[i];
        const float fArea = plUiMath::Abs(SignedArea(subPaths[j]));
        if (fArea < fSmallest)
        {
          fSmallest = fArea;
          parent[i] = static_cast<std::int32_t>(j);
        }
      }
    }

    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      if (depth[i] % 2 != 0)
        continue; // a hole

      SubPath outline = subPaths[i];
      plUiSmallArray<const SubPath*, 8> obstacles;

      plUiSmallArray<std::uint32_t, 8> holes;
      for (std::uint32_t j = 0; j < uiCount; ++j)
      {
        if (parent[j] == static_cast<std::int32_t>(i) && depth[j] % 2 != 0)
        {
          holes.push_back(j);
          obstacles.push_back(&subPaths[j]);
        }
      }

      // rightmost holes first, so earlier bridges do not block later ones
      std::sort(holes.begin(), holes.end(), [&](std::uint32_t a, std::uint32_t b)
        { return subPaths[a][GetRightmostVertex(subPaths[a])].x > subPaths[b][GetRightmostVertex(subPaths[b])].x; });

      for (std::uint32_t uiHole : holes)
        BridgeHole(outline, subPaths[uiHole], obstacles);

      Triangulate(outline, out_triangles);
    }
  }
} // namespace

plUiResult plUiPathGeometry::Tessellate(plUiStringView sPathData, plUiPathFillRule fillRule, plUiPathMesh& out_mesh)
{
  out_mesh.Clear();
  plUiArray<plUiVec2>& out_triangles = out_mesh.m_Triangles;
  plUiArray<plUiVec2>& out_contourPoints = out_mesh.m_ContourPoints;
  plUiArray<plUiPathContour>& out_contours = out_mesh.m_Contours;
  plUiVec2& out_vMin = out_mesh.m_vMin;
  plUiVec2& out_vMax = out_mesh.m_vMax;

  plUiArray<SubPath> subPaths;
  plUiArray<bool> closed;
  const bool bValid = ParsePathData(sPathData, subPaths, closed);

  // the stroke follows every subpath
  for (std::uint32_t i = 0; i < subPaths.size(); ++i)
  {
    plUiPathContour& contour = out_contours.emplace_back();
    contour.m_uiFirstPoint = out_contourPoints.size();
    contour.m_uiPointCount = subPaths[i].size();
    contour.m_bClosed = closed[i];
    plUiAppend(out_contourPoints, subPaths[i]);
  }

  // the fill takes every subpath with an area; an open one fills as if closed (as in SVG)
  plUiArray<SubPath> fillPaths;
  plUiSmallArray<std::uint32_t, 16> fillContours;
  for (std::uint32_t i = 0; i < subPaths.size(); ++i)
  {
    if (subPaths[i].size() >= 3)
    {
      fillPaths.push_back(subPaths[i]);
      fillContours.push_back(i);
    }
  }

  // Even-odd: a subpath inside an odd number of others is a hole, filled outside, as TriangulateEvenOdd() cuts it.
  // Separate fills every subpath on its inside.
  if (fillRule == plUiPathFillRule::EvenOdd)
  {
    for (std::uint32_t i = 0; i < fillPaths.size(); ++i)
    {
      std::uint32_t uiDepth = 0;
      for (std::uint32_t j = 0; j < fillPaths.size(); ++j)
      {
        if (i != j && PointInPolygon(fillPaths[i][0], fillPaths[j]))
          ++uiDepth;
      }
      out_contours[fillContours[i]].m_bHole = (uiDepth % 2) != 0;
    }
  }

  if (fillRule == plUiPathFillRule::EvenOdd)
  {
    TriangulateEvenOdd(fillPaths, out_triangles);
  }
  else
  {
    for (const SubPath& subPath : fillPaths)
      Triangulate(subPath, out_triangles);
  }

  // the bounds cover the stroke's centre line too, so outlines map into the rect like fills
  if (!out_contourPoints.empty())
  {
    out_vMin = out_vMax = out_contourPoints[0];
    for (const plUiVec2& p : out_contourPoints)
    {
      out_vMin = out_vMin.CompMin(p);
      out_vMax = out_vMax.CompMax(p);
    }
  }

  return bValid ? PLUI_SUCCESS : PLUI_FAILURE;
}
