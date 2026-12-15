// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiBase/UiHash.h>
#include <UiBase/UiTypes.h>
#include <UiBase/UiLock.h>
#include <UiCore/Drawing/UiDrawBuilder.h>

namespace
{
  struct CachedPathTessellation
  {
    std::uint64_t m_uiHash = 0;
    std::uint64_t m_uiLastUse = 0;
    plUiPathFillRule m_FillRule = plUiPathFillRule::EvenOdd;
    plUiString m_sPathData;
    plUiPathMesh m_Mesh; ///< what parsed of a path with bad data still draws
  };

  constexpr std::uint32_t kPathCacheSets = 64;
  constexpr std::uint32_t kPathCacheWays = 4;
  std::mutex s_PathCacheMutex;
  std::uint64_t s_uiPathCacheUse = 0;
  CachedPathTessellation s_PathCache[kPathCacheSets * kPathCacheWays];

  /// The offset direction at point i of pts (which repeats no point): the left normal of the neighbouring segments,
  /// lengthened so that offsetting by it moves both segments a full unit. The miter keeps both segments at their full
  /// width and is capped where they nearly fold back.
  plUiVec2 MiterAt(plUiSpan<const plUiVec2> pts, std::uint32_t i, bool bClosed)
  {
    const std::uint32_t uiCount = pts.size();
    auto segmentNormal = [&](std::uint32_t uiFrom, std::uint32_t uiTo)
    {
      const plUiVec2 d = pts[uiTo] - pts[uiFrom];
      const float fLen = d.GetLength();
      return plUiVec2(-d.y / fLen, d.x / fLen);
    };

    const bool bHasPrev = bClosed || i > 0;
    const bool bHasNext = bClosed || i + 1 < uiCount;
    const plUiVec2 nPrev = bHasPrev ? segmentNormal((i + uiCount - 1) % uiCount, i) : segmentNormal(i, i + 1);
    const plUiVec2 nNext = bHasNext ? segmentNormal(i, (i + 1) % uiCount) : nPrev;

    plUiVec2 miter = nPrev + nNext;
    const float fMiterLen = miter.GetLength();
    if (fMiterLen < 0.001f)
      miter = nPrev;
    else
      miter = miter / fMiterLen;

    return miter / plUiMath::Max(miter.Dot(nPrev), 0.35f);
  }

  /// A key for the exact bits of a point: path triangles repeat their contour points exactly.
  std::uint64_t PointKey(const plUiVec2& p)
  {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    memcpy(&x, &p.x, sizeof(x));
    memcpy(&y, &p.y, sizeof(y));
    return (static_cast<std::uint64_t>(x) << 32) | y;
  }

  std::uint32_t HashPointKey(std::uint64_t uiKey)
  {
    uiKey ^= uiKey >> 33;
    uiKey *= 0xff51afd7ed558ccdULL;
    uiKey ^= uiKey >> 33;
    return static_cast<std::uint32_t>(uiKey);
  }

  float TriangleCross(const plUiVec2& a, const plUiVec2& b, const plUiVec2& c)
  {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
  }
} // namespace

plUiDrawBuilder::plUiDrawBuilder() = default;
plUiDrawBuilder::~plUiDrawBuilder() = default;

void plUiDrawBuilder::Begin(plUiDrawOutput& ref_output, const plUiRectU32& baseClip, float fScale, const plUiVec2& vOrigin, const plUiVec2& vScissorOrigin)
{
  m_pOutput = &ref_output;
  m_pOutput->Clear();
  m_ClipStack.clear();
  m_ClipStack.push_back(baseClip);
  m_fScale = plUiMath::Max(fScale, 0.01f);
  m_fGeometryFeather = 0.0f;
  m_vOrigin = vOrigin;
  m_vScissorOrigin = vScissorOrigin;
}

plUiRectU32 plUiDrawBuilder::GetCurrentClipPixels() const
{
  return m_ClipStack.empty() ? plUiRectU32(0, 0, 0, 0) : m_ClipStack.back();
}

plUiRect plUiDrawBuilder::GetCurrentClip() const
{
  const plUiRectU32 clip = GetCurrentClipPixels();
  const float fInvScale = 1.0f / m_fScale;
  return plUiRect(
    (static_cast<float>(clip.x) - m_vOrigin.x - m_vScissorOrigin.x) * fInvScale,
    (static_cast<float>(clip.y) - m_vOrigin.y - m_vScissorOrigin.y) * fInvScale,
    static_cast<float>(clip.width) * fInvScale,
    static_cast<float>(clip.height) * fInvScale);
}

void plUiDrawBuilder::PushClip(const plUiRect& logicalRect)
{
  if (m_ClipStack.empty())
    return;

  const std::int32_t x0 = static_cast<std::int32_t>(plUiMath::Floor(logicalRect.x * m_fScale + m_vOrigin.x + m_vScissorOrigin.x));
  const std::int32_t y0 = static_cast<std::int32_t>(plUiMath::Floor(logicalRect.y * m_fScale + m_vOrigin.y + m_vScissorOrigin.y));
  const std::int32_t x1 = static_cast<std::int32_t>(plUiMath::Ceil((logicalRect.x + logicalRect.width) * m_fScale + m_vOrigin.x + m_vScissorOrigin.x));
  const std::int32_t y1 = static_cast<std::int32_t>(plUiMath::Ceil((logicalRect.y + logicalRect.height) * m_fScale + m_vOrigin.y + m_vScissorOrigin.y));

  const plUiRectU32& cur = m_ClipStack.back();
  const std::int32_t cx0 = plUiMath::Max(x0, static_cast<std::int32_t>(cur.x));
  const std::int32_t cy0 = plUiMath::Max(y0, static_cast<std::int32_t>(cur.y));
  const std::int32_t cx1 = plUiMath::Min(x1, static_cast<std::int32_t>(cur.x + cur.width));
  const std::int32_t cy1 = plUiMath::Min(y1, static_cast<std::int32_t>(cur.y + cur.height));

  if (cx1 <= cx0 || cy1 <= cy0)
  {
    m_ClipStack.push_back(plUiRectU32(0, 0, 0, 0));
  }
  else
  {
    m_ClipStack.push_back(plUiRectU32(static_cast<std::uint32_t>(cx0), static_cast<std::uint32_t>(cy0), static_cast<std::uint32_t>(cx1 - cx0), static_cast<std::uint32_t>(cy1 - cy0)));
  }
}

void plUiDrawBuilder::PopClip()
{
  if (m_ClipStack.size() > 1)
    m_ClipStack.pop_back();
}

plUiVec4 plUiDrawBuilder::ClampRadii(const plUiVec4& vRadii, const plUiRect& rect) const
{
  const float fMax = plUiMath::Min(rect.width, rect.height) * 0.5f;
  return plUiVec4(
    plUiMath::Clamp(vRadii.x, 0.0f, fMax),
    plUiMath::Clamp(vRadii.y, 0.0f, fMax),
    plUiMath::Clamp(vRadii.z, 0.0f, fMax),
    plUiMath::Clamp(vRadii.w, 0.0f, fMax));
}

bool plUiDrawBuilder::BeginBatch(plUiTextureId uiTextureId, bool bSdfText)
{
  if (m_pOutput == nullptr)
    return false;

  const plUiRectU32 clip = GetCurrentClipPixels();
  if (clip.width == 0 || clip.height == 0)
    return false;

  // A batch is only extended while its indices end where the next ones go. Code that reorders batches, such as
  // plUiContext moving popups after everything else, can leave a batch last whose indices lie earlier.
  if (m_pOutput->m_Batches.empty() ||
      m_pOutput->m_Batches.back().m_uiFirstIndex + m_pOutput->m_Batches.back().m_uiIndexCount != m_pOutput->m_Indices.size() ||
      m_pOutput->m_Batches.back().m_uiTextureId != uiTextureId ||
      m_pOutput->m_Batches.back().m_bSdfText != bSdfText ||
      m_pOutput->m_Batches.back().m_ScissorRect != clip)
  {
    plUiDrawBatch& batch = m_pOutput->m_Batches.emplace_back();
    batch.m_uiFirstIndex = m_pOutput->m_Indices.size();
    batch.m_uiIndexCount = 0;
    batch.m_uiTextureId = uiTextureId;
    batch.m_bSdfText = bSdfText;
    batch.m_ScissorRect = clip;
  }

  return true;
}

void plUiDrawBuilder::EmitQuad(const plUiRect& rect, const plUiVec2& vUvMin, const plUiVec2& vUvMax, const plUiColor8 cornerColors[4], plUiTextureId uiTextureId, bool bSdfText, plUiVertex proto)
{
  if (rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  if (!BeginBatch(uiTextureId, bSdfText))
    return;

  const std::uint32_t uiFirstVertex = m_pOutput->m_Vertices.size();

  const plUiVec2 corners[4] = {
    plUiVec2(rect.x, rect.y),
    plUiVec2(rect.x + rect.width, rect.y),
    plUiVec2(rect.x + rect.width, rect.y + rect.height),
    plUiVec2(rect.x, rect.y + rect.height)};

  const plUiVec2 uvs[4] = {
    plUiVec2(vUvMin.x, vUvMin.y),
    plUiVec2(vUvMax.x, vUvMin.y),
    plUiVec2(vUvMax.x, vUvMax.y),
    plUiVec2(vUvMin.x, vUvMax.y)};

  const plUiVec2 localUvs[4] = {plUiVec2(0, 0), plUiVec2(1, 0), plUiVec2(1, 1), plUiVec2(0, 1)};

  for (std::uint32_t i = 0; i < 4; ++i)
  {
    proto.m_vPosition = plUiVec3(corners[i].x * m_fScale + m_vOrigin.x, corners[i].y * m_fScale + m_vOrigin.y, 0.0f);
    proto.m_vTexCoord = uvs[i];
    proto.m_vSdfCoord.x = localUvs[i].x;
    proto.m_vSdfCoord.y = localUvs[i].y;
    proto.m_Color = cornerColors[i];
    m_pOutput->m_Vertices.push_back(proto);
  }

  m_pOutput->m_Indices.push_back(uiFirstVertex + 0);
  m_pOutput->m_Indices.push_back(uiFirstVertex + 1);
  m_pOutput->m_Indices.push_back(uiFirstVertex + 2);
  m_pOutput->m_Indices.push_back(uiFirstVertex + 0);
  m_pOutput->m_Indices.push_back(uiFirstVertex + 2);
  m_pOutput->m_Indices.push_back(uiFirstVertex + 3);

  m_pOutput->m_Batches.back().m_uiIndexCount += 6;
}

void plUiDrawBuilder::AddRect(const plUiRect& rect, const plUiColor8& color, const plUiVec4& vCornerRadii)
{
  if (color.a == 0 || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect);
  const bool bRounded = radii.x > 0.0f || radii.y > 0.0f || radii.z > 0.0f || radii.w > 0.0f;

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, bRounded ? 1.0f : 0.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(rect.width * 0.5f * m_fScale, rect.height * 0.5f * m_fScale, 0.0f, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = plUiColor8(255, 255, 255, 255);

  const plUiColor8 colors[4] = {color, color, color, color};
  EmitQuad(rect, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddRect(const plUiRect& rect, const plUiColor8& color, float fCornerRadius)
{
  AddRect(rect, color, plUiVec4(fCornerRadius));
}

void plUiDrawBuilder::AddRectOutline(const plUiRect& rect, const plUiColor8& borderColor, float fBorderWidth, const plUiVec4& vCornerRadii)
{
  if (borderColor.a == 0 || fBorderWidth <= 0.0f || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect);

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, 2.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(rect.width * 0.5f * m_fScale, rect.height * 0.5f * m_fScale, fBorderWidth * m_fScale, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = borderColor;

  const plUiColor8 white(255, 255, 255, 255);
  const plUiColor8 colors[4] = {white, white, white, white};
  EmitQuad(rect, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddRectOutline(const plUiRect& rect, const plUiColor8& borderColor, float fBorderWidth, float fCornerRadius)
{
  AddRectOutline(rect, borderColor, fBorderWidth, plUiVec4(fCornerRadius));
}

void plUiDrawBuilder::AddShadow(const plUiRect& rect, const plUiColor8& shadowColor, float fSoftness, const plUiVec2& vOffset, const plUiVec4& vCornerRadii)
{
  if (shadowColor.a == 0 || fSoftness <= 0.0f || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiRect expanded(
    rect.x + vOffset.x - fSoftness,
    rect.y + vOffset.y - fSoftness,
    rect.width + fSoftness * 2.0f,
    rect.height + fSoftness * 2.0f);

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect) + plUiVec4(fSoftness);

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, 3.0f, fSoftness * m_fScale);
  v.m_vSdfParams = plUiVec4(expanded.width * 0.5f * m_fScale, expanded.height * 0.5f * m_fScale, 0.0f, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = shadowColor;

  const plUiColor8 colors[4] = {shadowColor, shadowColor, shadowColor, shadowColor};
  EmitQuad(expanded, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddDotGrid(const plUiRect& rect, const plUiVec2& vOrigin, float fPitch, float fDotRadius, const plUiColor8& color)
{
  if (color.a == 0 || rect.width <= 0.0f || rect.height <= 0.0f || fPitch <= 0.0f || fDotRadius <= 0.0f)
    return;

  // Shift the grid origin by whole pitches to sit just before rect's top-left, keeping shader coordinates small even
  // when a canvas is panned far away.
  const float fOriginX = vOrigin.x + plUiMath::Floor((rect.x - vOrigin.x) / fPitch) * fPitch;
  const float fOriginY = vOrigin.y + plUiMath::Floor((rect.y - vOrigin.y) / fPitch) * fPitch;

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, 4.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(fOriginX * m_fScale + m_vOrigin.x, fOriginY * m_fScale + m_vOrigin.y, fPitch * m_fScale, fDotRadius * m_fScale);
  v.m_vSdfRadii = plUiVec4::MakeZero();
  v.m_OutlineColor = plUiColor8(255, 255, 255, 255);

  const plUiColor8 colors[4] = {color, color, color, color};
  EmitQuad(rect, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddHorizontalGradient(const plUiRect& rect, const plUiColor8& left, const plUiColor8& right, const plUiVec4& vCornerRadii)
{
  if ((left.a == 0 && right.a == 0) || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect);
  const bool bRounded = radii.x > 0.0f || radii.y > 0.0f || radii.z > 0.0f || radii.w > 0.0f;

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, bRounded ? 1.0f : 0.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(rect.width * 0.5f * m_fScale, rect.height * 0.5f * m_fScale, 0.0f, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = plUiColor8(255, 255, 255, 255);

  const plUiColor8 colors[4] = {left, right, right, left};
  EmitQuad(rect, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddVerticalGradient(const plUiRect& rect, const plUiColor8& top, const plUiColor8& bottom, const plUiVec4& vCornerRadii)
{
  if ((top.a == 0 && bottom.a == 0) || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect);
  const bool bRounded = radii.x > 0.0f || radii.y > 0.0f || radii.z > 0.0f || radii.w > 0.0f;

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, bRounded ? 1.0f : 0.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(rect.width * 0.5f * m_fScale, rect.height * 0.5f * m_fScale, 0.0f, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = plUiColor8(255, 255, 255, 255);

  const plUiColor8 colors[4] = {top, top, bottom, bottom};
  EmitQuad(rect, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), colors, 0, false, v);
}

void plUiDrawBuilder::AddTexturedRect(const plUiRect& rect, plUiTextureId uiTextureId, const plUiColor8& tint, const plUiVec2& vUvMin, const plUiVec2& vUvMax, const plUiVec4& vCornerRadii)
{
  if (tint.a == 0 || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const plUiVec4 radii = ClampRadii(vCornerRadii, rect);
  const bool bRounded = radii.x > 0.0f || radii.y > 0.0f || radii.z > 0.0f || radii.w > 0.0f;

  plUiVertex v;
  v.m_vSdfCoord = plUiVec4(0.0f, 0.0f, bRounded ? 1.0f : 0.0f, 0.0f);
  v.m_vSdfParams = plUiVec4(rect.width * 0.5f * m_fScale, rect.height * 0.5f * m_fScale, 0.0f, 0.0f);
  v.m_vSdfRadii = radii * m_fScale;
  v.m_OutlineColor = plUiColor8(255, 255, 255, 255);

  const plUiColor8 colors[4] = {tint, tint, tint, tint};
  EmitQuad(rect, vUvMin, vUvMax, colors, uiTextureId, false, v);
}

void plUiDrawBuilder::AddTriangles(plUiSpan<const plUiVec2> points, const plUiColor8& color)
{
  if (color.a == 0 || points.size() < 3)
    return;

  if (!BeginBatch(0, false))
    return;

  const std::uint32_t uiFirstVertex = m_pOutput->m_Vertices.size();
  const std::uint32_t uiPointCount = points.size() - (points.size() % 3);

  plUiVertex v;
  v.m_vTexCoord = plUiVec2::MakeZero();
  v.m_vSdfCoord = plUiVec4::MakeZero();
  v.m_vSdfParams = plUiVec4::MakeZero();
  v.m_vSdfRadii = plUiVec4::MakeZero();
  v.m_Color = color;
  v.m_OutlineColor = color;

  for (std::uint32_t i = 0; i < uiPointCount; ++i)
  {
    v.m_vPosition = plUiVec3(points[i].x * m_fScale + m_vOrigin.x, points[i].y * m_fScale + m_vOrigin.y, 0.0f);
    m_pOutput->m_Vertices.push_back(v);
    m_pOutput->m_Indices.push_back(uiFirstVertex + i);
  }

  m_pOutput->m_Batches.back().m_uiIndexCount += uiPointCount;
}

void plUiDrawBuilder::EmitFeatheredStrip(plUiSpan<const plUiVec2> points, bool bClosed, float fHalfCore, float fFeather, const plUiColor8& color)
{
  plUiArray<plUiVec2>& pts = m_ScratchStripPoints;
  pts.clear();
  pts.reserve(points.size());
  for (const plUiVec2& p : points)
  {
    if (pts.empty() || (p - pts.back()).GetLengthSquared() > 1e-8f)
      pts.push_back(p);
  }

  if (bClosed && pts.size() > 2 && (pts[0] - pts.back()).GetLengthSquared() <= 1e-8f)
    pts.pop_back();

  const std::uint32_t uiCount = pts.size();
  if (uiCount < 2 || (bClosed && uiCount < 3))
    return;

  if (!BeginBatch(0, false))
    return;

  const bool bCore = fHalfCore > 0.0f;
  const std::uint32_t uiRows = bCore ? 4 : 3;
  const std::uint32_t uiFirstVertex = m_pOutput->m_Vertices.size();

  plUiColor8 clear = color;
  clear.a = 0;

  plUiVertex v;
  v.m_vTexCoord = plUiVec2::MakeZero();
  v.m_vSdfCoord = plUiVec4::MakeZero();
  v.m_vSdfParams = plUiVec4::MakeZero();
  v.m_vSdfRadii = plUiVec4::MakeZero();
  v.m_OutlineColor = color;

  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const plUiVec2 miter = MiterAt(pts, i, bClosed);

    const float offsets[4] = {-(fHalfCore + fFeather), -fHalfCore, fHalfCore, fHalfCore + fFeather};
    const plUiColor8 colors[4] = {clear, color, color, clear};

    for (std::uint32_t r = 0; r < 4; ++r)
    {
      if (!bCore && r == 2)
        continue;

      const plUiVec2 p = pts[i] + miter * offsets[r];
      v.m_vPosition = plUiVec3(p.x * m_fScale + m_vOrigin.x, p.y * m_fScale + m_vOrigin.y, 0.0f);
      v.m_Color = colors[r];
      m_pOutput->m_Vertices.push_back(v);
    }
  }

  const std::uint32_t uiSegments = bClosed ? uiCount : uiCount - 1;
  for (std::uint32_t i = 0; i < uiSegments; ++i)
  {
    const std::uint32_t a = uiFirstVertex + i * uiRows;
    const std::uint32_t b = uiFirstVertex + ((i + 1) % uiCount) * uiRows;

    for (std::uint32_t r = 0; r + 1 < uiRows; ++r)
    {
      m_pOutput->m_Indices.push_back(a + r);
      m_pOutput->m_Indices.push_back(a + r + 1);
      m_pOutput->m_Indices.push_back(b + r + 1);
      m_pOutput->m_Indices.push_back(a + r);
      m_pOutput->m_Indices.push_back(b + r + 1);
      m_pOutput->m_Indices.push_back(b + r);
    }
  }

  m_pOutput->m_Batches.back().m_uiIndexCount += uiSegments * (uiRows - 1) * 6;
}

void plUiDrawBuilder::EmitFeatheredFill(plUiSpan<const plUiVec2> triangles, plUiSpan<const plUiVec2> contourPoints, plUiSpan<const plUiPathContour> contours,
  const plUiColor8& color)
{
  // A hard fill steps from full colour to nothing at a pixel centre, so the edge is antialiased by a rim instead: it
  // ramps from full colour half the feather inside the outline to clear half the feather outside, half covered on the
  // outline itself. The fill is inset by half the feather to meet the rim, so the two never overlap, a translucent fill
  // does not blend twice, and the covered area stays that of the shape: it neither grows nor closes its holes.
  if (color.a == 0)
    return;

  const float fHalf = m_fGeometryFeather / m_fScale * 0.5f;

  plUiArray<plUiVec2>& rimPoints = m_ScratchRimPoints;
  plUiArray<plUiVec2>& rimInsets = m_ScratchRimInsets;
  plUiArray<std::uint32_t>& rimStarts = m_ScratchRimStarts;
  plUiArray<std::uint32_t>& sourceToRim = m_ScratchSourceToRim;
  rimPoints.clear();
  rimInsets.clear();
  rimStarts.clear();

  // Open-addressed scratch table keyed by exact point bits, invalidated in O(1) via a generation stamp.
  std::uint32_t uiMaxInsertions = 0;
  for (const plUiPathContour& contour : contours)
  {
    if (contour.m_uiPointCount >= 3)
      uiMaxInsertions += contour.m_uiPointCount;
  }

  std::uint32_t uiTableSize = 16;
  while (uiTableSize < uiMaxInsertions * 2)
    uiTableSize <<= 1;

  if (m_ScratchInsetTable.size() < uiTableSize)
    m_ScratchInsetTable.resize(uiTableSize);

  ++m_uiInsetTableStamp;
  if (m_uiInsetTableStamp == 0)
  {
    for (InsetTableEntry& entry : m_ScratchInsetTable)
      entry.m_uiStamp = 0;
    m_uiInsetTableStamp = 1;
  }
  const std::uint32_t uiStamp = m_uiInsetTableStamp;
  const std::uint32_t uiMask = uiTableSize - 1;
  InsetTableEntry* pInsetTable = m_ScratchInsetTable.data();

  for (const plUiPathContour& contour : contours)
  {
    if (contour.m_uiPointCount < 3)
      continue;

    const plUiSpan<const plUiVec2> source = contourPoints.subspan(contour.m_uiFirstPoint, contour.m_uiPointCount);
    const std::uint32_t uiFirst = rimPoints.size();

    // Repeated points have no direction: they collapse into the rim point before them.
    sourceToRim.clear();
    for (const plUiVec2& p : source)
    {
      if (rimPoints.size() == uiFirst || (p - rimPoints.back()).GetLengthSquared() > 1e-8f)
        rimPoints.push_back(p);
      sourceToRim.push_back(rimPoints.size() - 1);
    }

    if (rimPoints.size() - uiFirst > 2 && (rimPoints[uiFirst] - rimPoints.back()).GetLengthSquared() <= 1e-8f)
    {
      rimPoints.pop_back();
      for (std::uint32_t& uiRim : sourceToRim)
      {
        if (uiRim == rimPoints.size())
          uiRim = uiFirst;
      }
    }

    const std::uint32_t uiCount = rimPoints.size() - uiFirst;
    const plUiSpan<const plUiVec2> pts = plUiSpan<const plUiVec2>(rimPoints).subspan(uiFirst, uiCount);

    float fArea = 0.0f;
    for (std::uint32_t i = 0; i < uiCount; ++i)
      fArea += pts[i].x * pts[(i + 1) % uiCount].y - pts[(i + 1) % uiCount].x * pts[i].y;

    if (uiCount < 3 || plUiMath::Abs(fArea) < 1e-8f)
    {
      rimPoints.resize(uiFirst);
      continue;
    }

    // The miter points left of the direction of travel, which is inside a contour of positive area. A hole is filled
    // on its outside.
    const float fInward = ((fArea > 0.0f) != contour.m_bHole) ? fHalf : -fHalf;
    for (std::uint32_t i = 0; i < uiCount; ++i)
      rimInsets.push_back(MiterAt(pts, i, true) * fInward);

    for (std::uint32_t i = 0; i < source.size(); ++i)
    {
      const std::uint64_t uiKey = PointKey(source[i]);
      const plUiVec2 vInset = rimInsets[sourceToRim[i]];
      std::uint32_t uiSlot = HashPointKey(uiKey) & uiMask;
      for (;;)
      {
        InsetTableEntry& entry = pInsetTable[uiSlot];
        if (entry.m_uiStamp != uiStamp)
        {
          entry.m_uiKey = uiKey;
          entry.m_vOffset = vInset;
          entry.m_uiStamp = uiStamp;
          break;
        }
        if (entry.m_uiKey == uiKey)
          break;
        uiSlot = (uiSlot + 1) & uiMask;
      }
    }

    rimStarts.push_back(uiFirst);
  }

  rimStarts.push_back(rimPoints.size());

  // Every fill triangle has its corners on the contours, so it moves with the rim and the inset fill stays watertight.
  // A triangle across a part thinner than the feather turns over when inset: the rims on both sides cover that part.
  plUiArray<plUiVec2>& inset = m_ScratchInsetTris;
  inset.clear();
  inset.reserve(triangles.size());
  for (std::uint32_t i = 0; i + 2 < triangles.size(); i += 3)
  {
    plUiVec2 corners[3];
    for (std::uint32_t k = 0; k < 3; ++k)
    {
      const std::uint64_t uiKey = PointKey(triangles[i + k]);
      plUiVec2 vOffset = plUiVec2::MakeZero();
      std::uint32_t uiSlot = HashPointKey(uiKey) & uiMask;
      for (;;)
      {
        const InsetTableEntry& entry = pInsetTable[uiSlot];
        if (entry.m_uiStamp != uiStamp)
          break;
        if (entry.m_uiKey == uiKey)
        {
          vOffset = entry.m_vOffset;
          break;
        }
        uiSlot = (uiSlot + 1) & uiMask;
      }
      corners[k] = triangles[i + k] + vOffset;
    }

    if (TriangleCross(triangles[i], triangles[i + 1], triangles[i + 2]) * TriangleCross(corners[0], corners[1], corners[2]) <= 0.0f)
      continue;

    inset.push_back(corners[0]);
    inset.push_back(corners[1]);
    inset.push_back(corners[2]);
  }

  AddTriangles(inset, color);

  if (rimPoints.empty() || !BeginBatch(0, false))
    return;

  plUiColor8 clear = color;
  clear.a = 0;

  plUiVertex v;
  v.m_vTexCoord = plUiVec2::MakeZero();
  v.m_vSdfCoord = plUiVec4::MakeZero();
  v.m_vSdfParams = plUiVec4::MakeZero();
  v.m_vSdfRadii = plUiVec4::MakeZero();
  v.m_OutlineColor = color;

  const std::uint32_t uiFirstVertex = m_pOutput->m_Vertices.size();
  std::uint32_t uiIndexCount = 0;

  for (std::uint32_t r = 0; r + 1 < rimStarts.size(); ++r)
  {
    const std::uint32_t uiStart = rimStarts[r];
    const std::uint32_t uiCount = rimStarts[r + 1] - uiStart;

    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      const plUiVec2 vInner = rimPoints[uiStart + i] + rimInsets[uiStart + i];
      const plUiVec2 vOuter = rimPoints[uiStart + i] - rimInsets[uiStart + i];

      v.m_vPosition = plUiVec3(vInner.x * m_fScale + m_vOrigin.x, vInner.y * m_fScale + m_vOrigin.y, 0.0f);
      v.m_Color = color;
      m_pOutput->m_Vertices.push_back(v);

      v.m_vPosition = plUiVec3(vOuter.x * m_fScale + m_vOrigin.x, vOuter.y * m_fScale + m_vOrigin.y, 0.0f);
      v.m_Color = clear;
      m_pOutput->m_Vertices.push_back(v);
    }

    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      const std::uint32_t a = uiFirstVertex + (uiStart + i) * 2;
      const std::uint32_t b = uiFirstVertex + (uiStart + (i + 1) % uiCount) * 2;
      m_pOutput->m_Indices.push_back(a);
      m_pOutput->m_Indices.push_back(a + 1);
      m_pOutput->m_Indices.push_back(b + 1);
      m_pOutput->m_Indices.push_back(a);
      m_pOutput->m_Indices.push_back(b + 1);
      m_pOutput->m_Indices.push_back(b);
    }

    uiIndexCount += uiCount * 6;
  }

  m_pOutput->m_Batches.back().m_uiIndexCount += uiIndexCount;
}

void plUiDrawBuilder::AddPolyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth)
{
  if (color.a == 0 || fWidth <= 0.0f || points.size() < 2)
    return;

  if (m_fGeometryFeather > 0.0f)
  {
    // A line thinner than the feather keeps the feather's width and fades instead, so hairlines do not shimmer.
    const float fFeather = m_fGeometryFeather / m_fScale;
    plUiColor8 faded = color;
    faded.a = static_cast<std::uint8_t>(plUiMath::Min(1.0f, fWidth / fFeather) * color.a + 0.5f);
    EmitFeatheredStrip(points, false, plUiMath::Max((fWidth - fFeather) * 0.5f, 0.0f), fFeather, faded);
    return;
  }

  const float fHalf = fWidth * 0.5f;
  plUiSmallArray<plUiVec2, 64> tris;
  tris.reserve((points.size() - 1) * 6);

  for (std::uint32_t i = 0; i + 1 < points.size(); ++i)
  {
    const plUiVec2 a = points[i];
    const plUiVec2 b = points[i + 1];
    const plUiVec2 delta = b - a;
    const float fLen = delta.GetLength();
    if (fLen < 0.0001f)
      continue;

    const plUiVec2 n(-delta.y / fLen * fHalf, delta.x / fLen * fHalf);
    const plUiVec2 a0 = a - n;
    const plUiVec2 a1 = a + n;
    const plUiVec2 b0 = b - n;
    const plUiVec2 b1 = b + n;

    tris.push_back(a0);
    tris.push_back(a1);
    tris.push_back(b1);
    tris.push_back(a0);
    tris.push_back(b1);
    tris.push_back(b0);
  }

  AddTriangles(tris, color);
}

void plUiDrawBuilder::AddDashedPolyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth, float fDashLength, float fGapLength)
{
  if (fDashLength <= 0.0f || fGapLength <= 0.0f)
  {
    AddPolyline(points, color, fWidth);
    return;
  }

  if (color.a == 0 || fWidth <= 0.0f || points.size() < 2)
    return;

  // Walk the line, cutting it where the pattern switches between dash and gap.
  plUiSmallArray<plUiVec2, 16> dash;
  bool bOn = true;
  float fLeft = fDashLength;
  dash.push_back(points[0]);
  for (std::uint32_t i = 0; i + 1 < points.size(); ++i)
  {
    plUiVec2 vFrom = points[i];
    const plUiVec2 vTo = points[i + 1];
    float fSegment = (vTo - vFrom).GetLength();
    while (fSegment > fLeft)
    {
      const plUiVec2 vSplit = vFrom + (vTo - vFrom) * (fLeft / fSegment);
      if (bOn)
      {
        dash.push_back(vSplit);
        AddPolyline(dash, color, fWidth);
      }

      dash.clear();
      dash.push_back(vSplit);
      fSegment -= fLeft;
      vFrom = vSplit;
      bOn = !bOn;
      fLeft = bOn ? fDashLength : fGapLength;
    }

    fLeft -= fSegment;
    if (bOn)
      dash.push_back(vTo);
  }

  if (bOn && dash.size() > 1)
    AddPolyline(dash, color, fWidth);
}

void plUiDrawBuilder::FlattenBezier(const plUiVec2& vStart, const plUiVec2& vControl1, const plUiVec2& vControl2, const plUiVec2& vEnd, plUiArray<plUiVec2>& out_points,
  std::uint32_t uiSegments)
{
  if (uiSegments == 0)
  {
    // The control polygon is at least as long as the curve: about one segment per 8 units of it.
    const float fLength = (vControl1 - vStart).GetLength() + (vControl2 - vControl1).GetLength() + (vEnd - vControl2).GetLength();
    uiSegments = plUiMath::Clamp(static_cast<std::uint32_t>(fLength / 8.0f), 8u, 64u);
  }

  for (std::uint32_t i = 0; i <= uiSegments; ++i)
  {
    const float t = static_cast<float>(i) / static_cast<float>(uiSegments);
    const float u = 1.0f - t;
    out_points.push_back(vStart * (u * u * u) + vControl1 * (3.0f * u * u * t) + vControl2 * (3.0f * u * t * t) + vEnd * (t * t * t));
  }
}

void plUiDrawBuilder::AddBezier(const plUiVec2& vStart, const plUiVec2& vControl1, const plUiVec2& vControl2, const plUiVec2& vEnd, const plUiColor8& color, float fWidth,
  float fDashLength, float fGapLength)
{
  // Hard-edged segments would stair-step and crack open at every join, so curves always antialias.
  const float fFeather = m_fGeometryFeather;
  if (fFeather <= 0.0f)
    m_fGeometryFeather = kDefaultCurveFeatherPx;

  plUiArray<plUiVec2>& points = m_ScratchBezier;
  points.clear();
  FlattenBezier(vStart, vControl1, vControl2, vEnd, points);
  AddDashedPolyline(points, color, fWidth, fDashLength, fGapLength);

  m_fGeometryFeather = fFeather;
}

void plUiDrawBuilder::AddCurve(const plUiVec2& vStart, const plUiVec2& vEnd, const plUiColor8& color, float fWidth, float fDashLength, float fGapLength, float fArrowSize)
{
  const float fFeather = m_fGeometryFeather;
  if (fFeather <= 0.0f)
    m_fGeometryFeather = kDefaultCurveFeatherPx;

  const float fSide = vEnd.x >= vStart.x ? 1.0f : -1.0f;
  const float fBend = plUiMath::Max(24.0f, plUiMath::Abs(vEnd.x - vStart.x) * 0.5f);

  // An arrowhead covers the last fArrowSize units, arriving horizontally like the curve.
  const plUiVec2 vLineEnd = fArrowSize > 0.0f ? vEnd - plUiVec2(fSide * fArrowSize, 0.0f) : vEnd;
  AddBezier(vStart, vStart + plUiVec2(fSide * fBend, 0.0f), vLineEnd - plUiVec2(fSide * fBend, 0.0f), vLineEnd, color, fWidth, fDashLength, fGapLength);

  if (fArrowSize > 0.0f)
    AddArrowhead(vEnd, plUiVec2(fSide, 0.0f), fArrowSize, color);

  m_fGeometryFeather = fFeather;
}

void plUiDrawBuilder::AddArrowhead(const plUiVec2& vTip, const plUiVec2& vDirection, float fLength, const plUiColor8& color)
{
  if (fLength <= 0.0f || vDirection.IsZero(0.0001f))
    return;

  plUiVec2 vDir = vDirection;
  vDir.Normalize();
  const plUiVec2 vSide(-vDir.y * fLength * 0.5f, vDir.x * fLength * 0.5f);
  const plUiVec2 vBase = vTip - vDir * fLength;
  const plUiVec2 points[3] = {vTip, vBase + vSide, vBase - vSide};
  if (m_fGeometryFeather <= 0.0f)
  {
    AddTriangles(std::span(points), color);
    return;
  }

  plUiPathContour contour;
  contour.m_uiPointCount = 3;
  contour.m_bClosed = true;
  EmitFeatheredFill(std::span(points), std::span(points), plUiSpan<const plUiPathContour>(&contour, 1), color);
}

void plUiDrawBuilder::AddPath(plUiStringView sPathData, const plUiRect& rect, const plUiColor8& fillColor, plUiPathFillRule fillRule, plUiPathStretch stretch)
{
  if (fillColor.a == 0 || rect.width <= 0.0f || rect.height <= 0.0f || sPathData.empty())
    return;

  const std::uint64_t uiHash = plUiHash::XxHash64(sPathData, static_cast<std::uint64_t>(fillRule) + 1);
  const std::uint32_t uiSetBase = static_cast<std::uint32_t>(uiHash & (kPathCacheSets - 1)) * kPathCacheWays;

  plUiArray<plUiVec2>& tris = m_ScratchPathTris;
  plUiArray<plUiVec2>& contourPoints = m_ScratchPathContourPoints;
  plUiArray<plUiPathContour>& contours = m_ScratchPathContours;
  tris.clear();
  contourPoints.clear();
  contours.clear();
  plUiVec2 vMin, vMax;

  {
    PLUI_LOCK(s_PathCacheMutex);
    const std::uint64_t uiUse = ++s_uiPathCacheUse;
    CachedPathTessellation* pEntry = nullptr;
    CachedPathTessellation* pVictim = &s_PathCache[uiSetBase];

    for (std::uint32_t uiWay = 0; uiWay < kPathCacheWays; ++uiWay)
    {
      CachedPathTessellation& candidate = s_PathCache[uiSetBase + uiWay];
      if (candidate.m_uiLastUse != 0 && candidate.m_uiHash == uiHash && candidate.m_FillRule == fillRule && candidate.m_sPathData == sPathData)
      {
        candidate.m_uiLastUse = uiUse;
        pEntry = &candidate;
        break;
      }

      if (candidate.m_uiLastUse < pVictim->m_uiLastUse)
        pVictim = &candidate;
    }

    if (pEntry == nullptr)
    {
      pEntry = pVictim;
      pEntry->m_uiHash = uiHash;
      pEntry->m_uiLastUse = uiUse;
      pEntry->m_FillRule = fillRule;
      pEntry->m_sPathData.assign(sPathData.data(), sPathData.size());
      plUiPathGeometry::Tessellate(sPathData, fillRule, pEntry->m_Mesh).IgnoreResult();
    }

    if (pEntry->m_Mesh.m_Triangles.empty())
      return;

    tris.assign(pEntry->m_Mesh.m_Triangles.begin(), pEntry->m_Mesh.m_Triangles.end());
    if (m_fGeometryFeather > 0.0f)
    {
      contourPoints.assign(pEntry->m_Mesh.m_ContourPoints.begin(), pEntry->m_Mesh.m_ContourPoints.end());
      contours.assign(pEntry->m_Mesh.m_Contours.begin(), pEntry->m_Mesh.m_Contours.end());
    }
    vMin = pEntry->m_Mesh.m_vMin;
    vMax = pEntry->m_Mesh.m_vMax;
  }

  const plUiVec2 vSize = vMax - vMin;
  plUiVec2 vScale(1.0f, 1.0f);
  plUiVec2 vOffset(rect.x, rect.y);

  if (stretch == plUiPathStretch::Uniform)
  {
    const float sx = vSize.x > 0.0001f ? rect.width / vSize.x : 1.0f;
    const float sy = vSize.y > 0.0001f ? rect.height / vSize.y : 1.0f;
    const float s = plUiMath::Min(sx, sy);
    vScale = plUiVec2(s, s);
    vOffset.x = rect.x + (rect.width - vSize.x * s) * 0.5f - vMin.x * s;
    vOffset.y = rect.y + (rect.height - vSize.y * s) * 0.5f - vMin.y * s;
  }
  else if (stretch == plUiPathStretch::Fill)
  {
    const float sx = vSize.x > 0.0001f ? rect.width / vSize.x : 1.0f;
    const float sy = vSize.y > 0.0001f ? rect.height / vSize.y : 1.0f;
    vScale = plUiVec2(sx, sy);
    vOffset.x = rect.x - vMin.x * sx;
    vOffset.y = rect.y - vMin.y * sy;
  }

  for (plUiVec2& p : tris)
  {
    p.x = p.x * vScale.x + vOffset.x;
    p.y = p.y * vScale.y + vOffset.y;
  }

  if (m_fGeometryFeather <= 0.0f)
  {
    AddTriangles(tris, fillColor);
    return;
  }

  // The contour points go through the same arithmetic as the triangles, so the triangles' corners still match them
  // exactly and the fill can be inset along the contours.
  for (plUiVec2& p : contourPoints)
  {
    p.x = p.x * vScale.x + vOffset.x;
    p.y = p.y * vScale.y + vOffset.y;
  }

  EmitFeatheredFill(tris, contourPoints, contours, fillColor);
}

void plUiDrawBuilder::AddText(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiRect& rect, plUiStringView sText, const plUiTextStyle& style)
{
  const float fFontSize = style.m_fFontSize;
  const plUiColor8& color = style.m_Color;
  const plUiTextHAlign hAlign = style.m_HAlign;
  const plUiTextVAlign vAlign = style.m_VAlign;
  const bool bWrap = style.m_bWrap;
  const float fOutlineWidthPx = style.m_fOutlineWidthPx;
  const plUiColor8& outlineColor = style.m_OutlineColor;
  const plUiVec2& vShadowOffset = style.m_vShadowOffset;
  const float fShadowSoftnessPx = style.m_fShadowSoftnessPx;
  const plUiColor8& shadowColor = style.m_ShadowColor;

  if (color.a == 0 || sText.empty() || !font.HasGlyphs() || font.GetBaseSize() <= 0.0f || font.GetAtlasWidth() == 0 || font.GetAtlasHeight() == 0)
    return;

  const plUiRect clip = GetCurrentClip();
  if (clip.width <= 0.0f || clip.height <= 0.0f)
    return;

  plUiTextLayoutOptions options;
  options.m_fFontSize = fFontSize;
  options.m_fWrapWidth = bWrap ? rect.width : 0.0f;

  const float fScale = options.m_fFontSize / font.GetBaseSize();
  const float fLineHeight = plUiTextLayout::GetLineHeight(&font, options);
  const float fBaselineOffset = plUiTextLayout::GetBaselineOffset(font, options);

  // A line is drawn when its box, grown by a line height (glyphs may overhang it) and the shadow offset, meets the clip.
  const float fSlack = fLineHeight + (shadowColor.a > 0 ? plUiMath::Abs(vShadowOffset.y) + fShadowSoftnessPx : 0.0f) + fOutlineWidthPx;

  // The visible lines are either a range of a full wrapped layout (pAllLines, from uiFirstLine) or, without wrapping,
  // the visible lines laid out one by one into m_ScratchLines with their indices in lineIndices.
  const plUiArray<plUiTextLine>* pAllLines = nullptr;
  std::uint32_t uiFirstLine = 0;
  std::uint32_t uiVisibleCount = 0;
  plUiArray<plUiTextLine>& lines = m_ScratchLines;
  lines.clear();
  plUiSmallArray<std::uint32_t, 8> lineIndices;
  float fTop = rect.y;

  auto alignTop = [&](std::uint32_t uiLineCount)
  {
    const float fTotalHeight = uiLineCount * fLineHeight;
    if (vAlign == plUiTextVAlign::Center)
      fTop = rect.y + (rect.height - fTotalHeight) * 0.5f;
    else if (vAlign == plUiTextVAlign::Bottom)
      fTop = rect.y + rect.height - fTotalHeight;
  };

  auto isLineVisible = [&](std::uint32_t uiLine)
  {
    const float fLineTop = fTop + uiLine * fLineHeight;
    return fLineTop + fLineHeight + fSlack > clip.y && fLineTop - fSlack < clip.y + clip.height;
  };

  if (bWrap)
  {
    // wrapping needs the whole layout to know where lines break (kept between frames for long texts); only the glyph
    // emission is culled
    pAllLines = &plUiTextLayout::LayoutCached(font, sText, options, m_ScratchSingleLine);
    const std::uint32_t uiLineCount = pAllLines->size();
    alignTop(uiLineCount);

    // the visible lines are one run
    while (uiFirstLine < uiLineCount && !isLineVisible(uiFirstLine))
      ++uiFirstLine;
    while (uiFirstLine + uiVisibleCount < uiLineCount && isLineVisible(uiFirstLine + uiVisibleCount))
      ++uiVisibleCount;
  }
  else
  {
    // every '\n' starts a line, so the line count and the line starts come from a byte scan; only visible lines are laid out
    const char* pStart = sText.data();
    const char* pEnd = sText.data() + sText.size();

    std::uint32_t uiLineCount = 1;
    for (const char* p = pStart; p < pEnd; ++p)
    {
      if (*p == '\n')
        ++uiLineCount;
    }
    alignTop(uiLineCount);

    plUiArray<plUiTextLine>& single = m_ScratchSingleLine;
    const char* pLine = pStart;
    for (std::uint32_t uiLine = 0; uiLine < uiLineCount; ++uiLine)
    {
      const char* pLineEnd = pLine;
      while (pLineEnd < pEnd && *pLineEnd != '\n')
        ++pLineEnd;

      if (isLineVisible(uiLine))
      {
        plUiTextLayout::Layout(font, plUiStringView(pLine, pLineEnd), options, single);
        lines.push_back(single[0]);
        lineIndices.push_back(uiLine);
      }
      else if (fTop + uiLine * fLineHeight - fSlack >= clip.y + clip.height)
      {
        break;
      }

      pLine = pLineEnd + 1;
    }
  }

  if (pAllLines == nullptr)
    uiVisibleCount = lines.size();

  if (uiVisibleCount == 0)
    return;

  const float fSdfPerPx = (font.GetSdfSpread() > 0.0f && fScale > 0.0f) ? (0.5f / (font.GetSdfSpread() * fScale)) : 0.0f;
  const float fOutlineSdf = plUiMath::Min(fOutlineWidthPx * fSdfPerPx, 0.45f);

  auto emitPass = [&](const plUiVec2& vPassOffset, const plUiColor8& passColor, float fMode, float fOutline, float fSoftness, const plUiColor8& passColorB)
  {
    plUiVertex proto;
    proto.m_vSdfCoord = plUiVec4(0.0f, 0.0f, fMode, fSoftness);
    proto.m_vSdfParams = plUiVec4(fOutline, 0.0f, 0.0f, 0.0f);
    proto.m_vSdfRadii = plUiVec4::MakeZero();
    proto.m_OutlineColor = passColorB;

    const plUiColor8 colors[4] = {passColor, passColor, passColor, passColor};

    for (std::uint32_t i = 0; i < uiVisibleCount; ++i)
    {
      const plUiTextLine& line = pAllLines != nullptr ? (*pAllLines)[uiFirstLine + i] : lines[i];
      const std::uint32_t uiLineIndex = pAllLines != nullptr ? uiFirstLine + i : lineIndices[i];
      float fStartX = rect.x;
      if (hAlign == plUiTextHAlign::Center)
        fStartX = rect.x + (rect.width - line.m_fWidth) * 0.5f;
      else if (hAlign == plUiTextHAlign::Right)
        fStartX = rect.x + rect.width - line.m_fWidth;

      fStartX += vPassOffset.x;
      const float fBaseline = fTop + uiLineIndex * fLineHeight + fBaselineOffset + vPassOffset.y;

      for (const plUiTextGlyph& placed : line.m_Glyphs)
      {
        if (placed.m_pGlyph != nullptr)
          EmitGlyph(font, uiAtlasTextureId, *placed.m_pGlyph, fStartX + placed.m_fPenX, fBaseline, fScale, clip, colors, proto);
      }
    }
  };

  if (shadowColor.a > 0)
  {
    emitPass(vShadowOffset, shadowColor, 1.0f, fOutlineSdf, fShadowSoftnessPx * fSdfPerPx, plUiColor8(0, 0, 0, 0));
  }

  emitPass(plUiVec2::MakeZero(), color, 0.0f, outlineColor.a > 0 ? fOutlineSdf : 0.0f, 0.0f, outlineColor);
}

void plUiDrawBuilder::EmitGlyph(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiFontGlyph& g, float fPenX, float fBaseline, float fScale,
  const plUiRect& clip, const plUiColor8 colors[4], const plUiVertex& proto)
{
  if (g.m_vAtlasSize.x == 0 || g.m_vAtlasSize.y == 0)
    return;

  const plUiRect glyphRect(
    fPenX + g.m_vBearing.x * fScale,
    fBaseline - g.m_vBearing.y * fScale,
    g.m_vAtlasSize.x * fScale,
    g.m_vAtlasSize.y * fScale);

  if (glyphRect.x >= clip.x + clip.width || glyphRect.x + glyphRect.width <= clip.x || glyphRect.y >= clip.y + clip.height || glyphRect.y + glyphRect.height <= clip.y)
    return;

  const float fAtlasW = static_cast<float>(font.GetAtlasWidth());
  const float fAtlasH = static_cast<float>(font.GetAtlasHeight());
  const plUiVec2 vUvMin(g.m_vAtlasPos.x / fAtlasW, g.m_vAtlasPos.y / fAtlasH);
  const plUiVec2 vUvMax((g.m_vAtlasPos.x + g.m_vAtlasSize.x) / fAtlasW, (g.m_vAtlasPos.y + g.m_vAtlasSize.y) / fAtlasH);
  EmitQuad(glyphRect, vUvMin, vUvMax, colors, uiAtlasTextureId, true, proto);
}

float plUiDrawBuilder::AddTextRun(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiVec2& vTopLeft, plUiStringView sText, float fFontSize, const plUiColor8& color,
  float fLetterSpacing, std::uint32_t* ref_pPrevCodepoint)
{
  if (!font.HasGlyphs() || font.GetBaseSize() <= 0.0f || font.GetAtlasWidth() == 0 || font.GetAtlasHeight() == 0)
    return vTopLeft.x;

  plUiTextLayoutOptions options;
  options.m_fFontSize = fFontSize;
  options.m_fLetterSpacing = fLetterSpacing;

  const plUiRect clip = GetCurrentClip();
  const float fLineHeight = plUiTextLayout::GetLineHeight(&font, options);
  const bool bVisible = color.a > 0 && clip.width > 0.0f && clip.height > 0.0f && vTopLeft.y + fLineHeight * 2.0f > clip.y && vTopLeft.y - fLineHeight < clip.y + clip.height;

  std::uint32_t uiPrevCp = ref_pPrevCodepoint != nullptr ? *ref_pPrevCodepoint : 0;

  // a line outside the clip only advances the pen
  if (!bVisible)
  {
    const float fWidth = plUiTextLayout::MeasureRun(&font, sText, options, uiPrevCp);
    if (ref_pPrevCodepoint != nullptr)
    {
      for (const char32_t cChar : plUiUtf8::Characters(sText))
      {
        if (cChar == '\n')
          break;
        if (cChar >= 32)
          *ref_pPrevCodepoint = cChar;
      }
    }
    return vTopLeft.x + fWidth;
  }

  const float fScale = fFontSize / font.GetBaseSize();
  const float fBaseline = vTopLeft.y + plUiTextLayout::GetBaselineOffset(font, options);
  const float fEm = font.GetBaseSize() * fScale;

  plUiVertex proto;
  proto.m_vSdfCoord = plUiVec4::MakeZero();
  proto.m_vSdfParams = plUiVec4::MakeZero();
  proto.m_vSdfRadii = plUiVec4::MakeZero();
  proto.m_OutlineColor = plUiColor8(0, 0, 0, 0);
  const plUiColor8 colors[4] = {color, color, color, color};

  float fPen = vTopLeft.x;
  const char* p = sText.data();
  const char* pEnd = sText.data() + sText.size();
  while (p < pEnd)
  {
    const std::uint32_t uiCp = plUiUtf8::DecodeNext(p, pEnd);
    if (uiCp == '\n')
      break;
    if (uiCp < 32)
      continue;

    const plUiFontGlyph* pGlyph = font.GetGlyph(uiCp);
    if (pGlyph != nullptr)
    {
      if (uiPrevCp != 0)
        fPen += font.GetKerning(uiPrevCp, uiCp) * fScale;

      EmitGlyph(font, uiAtlasTextureId, *pGlyph, fPen, fBaseline, fScale, clip, colors, proto);
      fPen += pGlyph->m_fAdvance * fScale;
    }
    else
    {
      const bool bSpace = uiCp == ' ' || uiCp == 0x3000;
      fPen += bSpace ? fEm * 0.25f : fEm * plUiTextLayout::kMissingGlyphAdvance;
    }

    fPen += fLetterSpacing;
    uiPrevCp = uiCp;
  }

  if (ref_pPrevCodepoint != nullptr)
    *ref_pPrevCodepoint = uiPrevCp;

  return fPen;
}

void plUiDrawBuilder::AddTextLine(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiVec2& vTopLeft, const plUiTextLine& line, float fFontSize, const plUiColor8& color)
{
  if (color.a == 0 || font.GetBaseSize() <= 0.0f || font.GetAtlasWidth() == 0 || font.GetAtlasHeight() == 0)
    return;

  const plUiRect clip = GetCurrentClip();
  if (clip.width <= 0.0f || clip.height <= 0.0f)
    return;

  plUiTextLayoutOptions options;
  options.m_fFontSize = fFontSize;

  const float fScale = fFontSize / font.GetBaseSize();
  const float fBaseline = vTopLeft.y + plUiTextLayout::GetBaselineOffset(font, options);

  plUiVertex proto;
  proto.m_vSdfCoord = plUiVec4::MakeZero();
  proto.m_vSdfParams = plUiVec4::MakeZero();
  proto.m_vSdfRadii = plUiVec4::MakeZero();
  proto.m_OutlineColor = plUiColor8(0, 0, 0, 0);
  const plUiColor8 colors[4] = {color, color, color, color};

  for (const plUiTextGlyph& placed : line.m_Glyphs)
  {
    if (placed.m_pGlyph != nullptr)
      EmitGlyph(font, uiAtlasTextureId, *placed.m_pGlyph, vTopLeft.x + placed.m_fPenX, fBaseline, fScale, clip, colors, proto);
  }
}

void plUiDrawBuilder::ReplayDrawList(plUiSpan<const std::uint8_t> data, const plUiRect& originRect,
  const plUiFontData* pFont, plUiTextureId uiAtlasTextureId,
  const plUiFontData* pMonoFont, plUiTextureId uiMonoAtlasTextureId)
{
  if (data.empty())
    return;

  const plUiVec2 vOrigin(originRect.x, originRect.y);
  auto offsetRect = [&](plUiRect r)
  {
    r.x += vOrigin.x;
    r.y += vOrigin.y;
    return r;
  };

  plUiSmallArray<plUiVec2, 64> points;
  auto readPoints = [&](plUiDrawListReader& reader)
  {
    points.clear();
    const std::uint32_t uiCount = reader.ReadU32();
    for (std::uint32_t i = 0; i < uiCount && !reader.IsAtEnd(); ++i)
    {
      const float x = reader.ReadFloat();
      const float y = reader.ReadFloat();
      points.push_back(vOrigin + plUiVec2(x, y));
    }
  };

  std::uint32_t uiClipDepth = 0;
  PushClip(originRect);

  plUiDrawListReader reader(data);
  while (!reader.IsAtEnd())
  {
    switch (reader.ReadCommand())
    {
      case plUiDrawCommand::Rect:
      {
        const plUiRect r = offsetRect(reader.ReadRect());
        const plUiColor8 c = reader.ReadColor();
        const float fRadius = reader.ReadFloat();
        AddRect(r, c, fRadius);
        break;
      }

      case plUiDrawCommand::RectOutline:
      {
        const plUiRect r = offsetRect(reader.ReadRect());
        const plUiColor8 c = reader.ReadColor();
        const float fRadius = reader.ReadFloat();
        const float fWidth = reader.ReadFloat();
        AddRectOutline(r, c, fWidth, fRadius);
        break;
      }

      case plUiDrawCommand::Polyline:
      {
        const plUiColor8 c = reader.ReadColor();
        const float fWidth = reader.ReadFloat();
        const float fDashLength = reader.ReadFloat();
        const float fGapLength = reader.ReadFloat();
        readPoints(reader);
        if (fDashLength > 0.0f)
          AddDashedPolyline(points, c, fWidth, fDashLength, fGapLength);
        else
          AddPolyline(points, c, fWidth);
        break;
      }

      case plUiDrawCommand::Triangles:
      {
        const plUiColor8 c = reader.ReadColor();
        readPoints(reader);
        AddTriangles(points, c);
        break;
      }

      case plUiDrawCommand::HorizontalGradient:
      {
        const plUiRect r = offsetRect(reader.ReadRect());
        const plUiColor8 left = reader.ReadColor();
        const plUiColor8 right = reader.ReadColor();
        AddHorizontalGradient(r, left, right);
        break;
      }

      case plUiDrawCommand::Text:
      {
        const plUiRect r = offsetRect(reader.ReadRect());
        plUiTextStyle style;
        style.m_Color = reader.ReadColor();
        style.m_fFontSize = reader.ReadFloat();
        style.m_HAlign = static_cast<plUiTextHAlign>(reader.ReadU8());
        style.m_VAlign = static_cast<plUiTextVAlign>(reader.ReadU8());
        const bool bMono = reader.ReadU8() != 0;
        const plUiStringView sText = reader.ReadString();

        const plUiFontData* pChosen = (bMono && pMonoFont != nullptr) ? pMonoFont : pFont;
        const plUiTextureId uiTex = (bMono && pMonoFont != nullptr) ? uiMonoAtlasTextureId : uiAtlasTextureId;
        if (pChosen != nullptr && uiTex != plUiInvalidTextureId && style.m_fFontSize > 0.0f)
        {
          AddText(*pChosen, uiTex, r, sText, style);
        }
        break;
      }

      case plUiDrawCommand::PushClip:
      {
        PushClip(offsetRect(reader.ReadRect()));
        ++uiClipDepth;
        break;
      }

      case plUiDrawCommand::PopClip:
      {
        if (uiClipDepth > 0)
        {
          PopClip();
          --uiClipDepth;
        }
        break;
      }

      case plUiDrawCommand::Image:
      {
        PLUI_IGNORE_UNUSED(reader.ReadRect());
        PLUI_IGNORE_UNUSED(reader.ReadColor());
        PLUI_IGNORE_UNUSED(reader.ReadString());
        break;
      }

      default:
        break;
    }
  }

  while (uiClipDepth-- > 0)
    PopClip();

  PopClip();
}
