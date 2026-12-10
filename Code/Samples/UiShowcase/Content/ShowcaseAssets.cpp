// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiFile.h>
#include <UiBase/UiVec.h>
#include <UiCore/Geometry/UiPathGeometry.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

namespace ShowcaseAssets
{
  void DrawLogo(plUiDrawBuilder& ref_builder, const plUiRect& rect, const plUiColor8& sidebar, const plUiColor8& canvas,
    const plUiColor8& log)
  {
    // AddPath fits a path's own bounds into the rect it is given, so each pane gets the rect its bounds cover on the
    // mark's grid. The bounds come from the same tessellation AddPath uses, so the panes land exactly.
    struct Pane
    {
      const char* m_szPath;
      plUiVec2 m_vMin;
      plUiVec2 m_vMax;
    };
    static Pane s_Panes[3] = {{kLogoSidebarPath}, {kLogoCanvasPath}, {kLogoLogPath}};
    static bool s_bMeasured = false;
    if (!s_bMeasured)
    {
      plUiArray<plUiVec2> tris, points;
      plUiArray<plUiPathContour> contours;
      for (Pane& pane : s_Panes)
        plUiPathGeometry::Tessellate(pane.m_szPath, plUiPathFillRule::EvenOdd, tris, points, contours, pane.m_vMin, pane.m_vMax);
      s_bMeasured = true;
    }

    const float fSide = plUiMath::Min(rect.width, rect.height);
    const float fScale = fSide / kLogoGridSize;
    const plUiVec2 vOrigin(rect.x + (rect.width - fSide) * 0.5f, rect.y + (rect.height - fSide) * 0.5f);
    const plUiColor8 colors[3] = {sidebar, canvas, log};
    for (std::uint32_t i = 0; i < 3; ++i)
    {
      const Pane& pane = s_Panes[i];
      const plUiRect paneRect(vOrigin.x + pane.m_vMin.x * fScale, vOrigin.y + pane.m_vMin.y * fScale, (pane.m_vMax.x - pane.m_vMin.x) * fScale,
        (pane.m_vMax.y - pane.m_vMin.y) * fScale);
      ref_builder.AddPath(pane.m_szPath, paneRect, colors[i]);
    }
  }

  plUiColor8 HsvToRgb(float fHue, float fSat, float fVal)
  {
    const float h = (fHue - plUiMath::Floor(fHue)) * 6.0f;
    const std::int32_t i = static_cast<std::int32_t>(h);
    const float f = h - static_cast<float>(i);
    const float p = fVal * (1.0f - fSat);
    const float q = fVal * (1.0f - fSat * f);
    const float t = fVal * (1.0f - fSat * (1.0f - f));

    float r = fVal, g = t, b = p;
    switch (i)
    {
      case 1: r = q, g = fVal, b = p; break;
      case 2: r = p, g = fVal, b = t; break;
      case 3: r = p, g = q, b = fVal; break;
      case 4: r = t, g = p, b = fVal; break;
      case 5: r = fVal, g = p, b = q; break;
      default: break;
    }

    return plUiColor8(
      static_cast<std::uint8_t>(r * 255.0f + 0.5f),
      static_cast<std::uint8_t>(g * 255.0f + 0.5f),
      static_cast<std::uint8_t>(b * 255.0f + 0.5f),
      255);
  }

  plUiColor8 ColorFieldAt(float u, float v)
  {
    return v < 0.5f ? HsvToRgb(u, v * 2.0f, 1.0f) : HsvToRgb(u, 1.0f, 1.0f - (v - 0.5f) * 2.0f);
  }

  plUiTextureId CreateColorFieldTexture(plUiDrawBackend& ref_backend)
  {
    plUiArray<std::uint8_t> pixels;
    pixels.resize(kFieldWidth * kFieldHeight * 4);

    for (std::uint32_t y = 0; y < kFieldHeight; ++y)
    {
      for (std::uint32_t x = 0; x < kFieldWidth; ++x)
      {
        const plUiColor8 c = ColorFieldAt((x + 0.5f) / kFieldWidth, (y + 0.5f) / kFieldHeight);
        std::uint8_t* pPixel = &pixels[(y * kFieldWidth + x) * 4];
        pPixel[0] = c.r;
        pPixel[1] = c.g;
        pPixel[2] = c.b;
        pPixel[3] = 255;
      }
    }

    plUiTextureDesc desc;
    desc.m_uiWidth = kFieldWidth;
    desc.m_uiHeight = kFieldHeight;
    desc.m_Format = plUiTextureFormat::RGBA8_UNORM_SRGB;

    plUiTextureSubresource sub;
    sub.m_pData = pixels.data();
    sub.m_uiRowPitch = kFieldWidth * 4;
    return ref_backend.CreateTexture(desc, std::span(&sub, 1));
  }

  void ShadeSphere(const plUiColor8& albedo, plUiArray<std::uint8_t>& out_pixels)
  {
    out_pixels.resize(kSphereSize * kSphereSize * 4);

    const plUiVec3 vAlbedo(plUiMath::Pow(albedo.r / 255.0f, 2.2f), plUiMath::Pow(albedo.g / 255.0f, 2.2f), plUiMath::Pow(albedo.b / 255.0f, 2.2f));
    const plUiVec3 vLight = plUiVec3(-0.48f, -0.62f, 0.62f).GetNormalized();
    const plUiVec3 vHalf = (vLight + plUiVec3(0, 0, 1)).GetNormalized();
    const float fRadiusPx = kSphereSize * 0.5f - 1.0f;

    for (std::uint32_t y = 0; y < kSphereSize; ++y)
    {
      for (std::uint32_t x = 0; x < kSphereSize; ++x)
      {
        const float nx = (x + 0.5f - kSphereSize * 0.5f) / fRadiusPx;
        const float ny = (y + 0.5f - kSphereSize * 0.5f) / fRadiusPx;
        const float fDist = plUiMath::Sqrt(nx * nx + ny * ny);
        const plUiVec3 n(nx, ny, plUiMath::Sqrt(plUiMath::Max(0.0f, 1.0f - nx * nx - ny * ny)));

        const float fDiffuse = plUiMath::Max(0.0f, n.Dot(vLight));
        const float fSpecular = plUiMath::Pow(plUiMath::Max(0.0f, n.Dot(vHalf)), 56.0f) * 0.55f;
        const float fRim = plUiMath::Pow(1.0f - n.z, 4.0f) * 0.10f;
        const plUiVec3 vLit = vAlbedo * (0.035f + 0.965f * fDiffuse) + plUiVec3(fSpecular + fRim);

        std::uint8_t* pPixel = &out_pixels[(y * kSphereSize + x) * 4];
        pPixel[0] = static_cast<std::uint8_t>(plUiMath::Pow(Saturate(vLit.x), 1.0f / 2.2f) * 255.0f + 0.5f);
        pPixel[1] = static_cast<std::uint8_t>(plUiMath::Pow(Saturate(vLit.y), 1.0f / 2.2f) * 255.0f + 0.5f);
        pPixel[2] = static_cast<std::uint8_t>(plUiMath::Pow(Saturate(vLit.z), 1.0f / 2.2f) * 255.0f + 0.5f);
        pPixel[3] = static_cast<std::uint8_t>(Saturate((1.0f - fDist) * fRadiusPx) * 255.0f + 0.5f);
      }
    }
  }

  bool WriteBmpFile(const char* szPath, const plUiReadbackImage& img)
  {
    if (!img.IsValid())
      return false;

    const std::uint32_t uiWidth = img.m_uiWidth;
    const std::uint32_t uiHeight = img.m_uiHeight;
    const std::uint32_t uiRowStride = (uiWidth * 3 + 3u) & ~3u;
    const std::uint32_t uiImageBytes = uiRowStride * uiHeight;
    const std::uint32_t uiFileBytes = 54u + uiImageBytes;

    plUiArray<std::uint8_t> bmp;
    bmp.resize(uiFileBytes, 0);

    bmp[0] = 'B';
    bmp[1] = 'M';
    std::memcpy(&bmp[2], &uiFileBytes, 4);
    const std::uint32_t uiPixelOffset = 54u;
    std::memcpy(&bmp[10], &uiPixelOffset, 4);

    const std::uint32_t uiInfoSize = 40u;
    const std::int32_t iW = static_cast<std::int32_t>(uiWidth);
    const std::int32_t iH = static_cast<std::int32_t>(uiHeight);
    const std::uint16_t uiPlanes = 1;
    const std::uint16_t uiBpp = 24;
    std::memcpy(&bmp[14], &uiInfoSize, 4);
    std::memcpy(&bmp[18], &iW, 4);
    std::memcpy(&bmp[22], &iH, 4);
    std::memcpy(&bmp[26], &uiPlanes, 2);
    std::memcpy(&bmp[28], &uiBpp, 2);
    std::memcpy(&bmp[34], &uiImageBytes, 4);

    for (std::uint32_t y = 0; y < uiHeight; ++y)
    {
      std::uint8_t* pDstRow = bmp.data() + 54u + static_cast<size_t>(uiHeight - 1 - y) * uiRowStride;
      for (std::uint32_t x = 0; x < uiWidth; ++x)
      {
        const plUiColor8 px = img.GetPixel(x, y);
        pDstRow[x * 3 + 0] = px.b;
        pDstRow[x * 3 + 1] = px.g;
        pDstRow[x * 3 + 2] = px.r;
      }
    }

    return plUiFile::WriteBytes(szPath, bmp.data(), bmp.size()).Succeeded();
  }

  plUiMat4 MakePanelProjection(float fFocalPx, float fViewportW, float fViewportH)
  {
    plUiMat4 m = plUiMat4::MakeIdentity();
    m.SetRow(0, plUiVec4(2.0f * fFocalPx / fViewportW, 0, 0, 0));
    m.SetRow(1, plUiVec4(0, -2.0f * fFocalPx / fViewportH, 0, 0));
    m.SetRow(2, plUiVec4(0, 0, 0.5f, 0));
    m.SetRow(3, plUiVec4(0, 0, 1.0f, 0));
    return m;
  }

  float EvaluateEase(const plUiVec2& p1, const plUiVec2& p2, float fX)
  {
    auto bezier = [](float a, float b, float t)
    {
      const float u = 1.0f - t;
      return 3.0f * u * u * t * a + 3.0f * u * t * t * b + t * t * t;
    };

    float fLow = 0.0f;
    float fHigh = 1.0f;
    for (std::uint32_t i = 0; i < 24; ++i)
    {
      const float fMid = (fLow + fHigh) * 0.5f;
      if (bezier(p1.x, p2.x, fMid) < fX)
        fLow = fMid;
      else
        fHigh = fMid;
    }

    return bezier(p1.y, p2.y, (fLow + fHigh) * 0.5f);
  }

  float WaveAmplitude(std::uint32_t uiIndex, std::uint32_t uiCount)
  {
    std::uint32_t h = uiIndex * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;

    const float fNoise = (h & 0xFFFF) / 65535.0f;
    const float t = static_cast<float>(uiIndex) / static_cast<float>(plUiMath::Max(uiCount, 1u));
    const float fEnvelope = 0.30f + 0.70f * plUiMath::Abs(Sin(t * 9.0f) * Cos(t * 2.3f + 0.4f));
    return Saturate(fEnvelope * (0.35f + 0.65f * fNoise));
  }
} // namespace ShowcaseAssets
