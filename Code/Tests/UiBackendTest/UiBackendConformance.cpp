// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendTest/UiBackendTestPCH.h>

#include <UiBackendTest/UiBackendConformance.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Font/UiFontData.h>

namespace
{
  bool ColorNear(const plUiColor8& actual, const plUiColor8& expected, std::int32_t iTol = 2)
  {
    return plUiMath::Abs(static_cast<std::int32_t>(actual.r) - static_cast<std::int32_t>(expected.r)) <= iTol &&
           plUiMath::Abs(static_cast<std::int32_t>(actual.g) - static_cast<std::int32_t>(expected.g)) <= iTol &&
           plUiMath::Abs(static_cast<std::int32_t>(actual.b) - static_cast<std::int32_t>(expected.b)) <= iTol;
  }

  plUiViewParams Make2DView(std::uint32_t uiWidth, std::uint32_t uiHeight)
  {
    plUiViewParams vp;
    vp.m_Viewport = plUiRect(0.0f, 0.0f, static_cast<float>(uiWidth), static_cast<float>(uiHeight));
    vp.m_TargetSize = plUiSizeU32(uiWidth, uiHeight);
    vp.m_bWorldSpace = false;
    return vp;
  }

  void FillPixels(plUiArray<std::uint8_t>& out_pixels, std::uint32_t uiPixelCount, const plUiColor8& color)
  {
    out_pixels.resize(uiPixelCount * 4);
    for (std::uint32_t i = 0; i < uiPixelCount; ++i)
    {
      out_pixels[i * 4 + 0] = color.r;
      out_pixels[i * 4 + 1] = color.g;
      out_pixels[i * 4 + 2] = color.b;
      out_pixels[i * 4 + 3] = color.a;
    }
  }

  /// Draws drawData into a fresh offscreen frame cleared to clearColor and reads it back.
  void RenderOffscreen(plUiSwapChainBackend& ref_backend, plUiSwapChainId sc, const plUiDrawOutput& drawData, const plUiViewParams& vp,
    const plUiColor& clearColor, plUiReadbackImage& out_img)
  {
    PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, true, clearColor).Succeeded());
    ref_backend.SubmitCanvas(drawData, vp);
    PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());
    PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, out_img));
  }
} // namespace

void plUiBackendConformance::DarkThemeSrgbRoundTrip(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 192;
  const std::uint32_t H = 64;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);
  PLUI_TEST_BOOL(ref_backend.GetSwapChainSize(sc) == plUiSizeU32(W, H));

  // Consecutive dark-theme sRGB steps that previously collapsed/banded under 8-bit linear vertex colors.
  const plUiColor8 c0(24, 26, 31, 255);
  const plUiColor8 c1(26, 28, 33, 255);
  const plUiColor8 c2(28, 30, 35, 255);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddRect(plUiRect(0, 0, 64, 64), c0);
  builder.AddRect(plUiRect(64, 0, 64, 64), c1);
  builder.AddRect(plUiRect(128, 0, 64, 64), c2);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(c0), img);
  PLUI_TEST_BOOL(img.IsValid());
  PLUI_TEST_INT(img.m_uiWidth, W);
  PLUI_TEST_INT(img.m_uiHeight, H);

  const plUiColor8 p0 = img.GetPixel(32, 32);
  const plUiColor8 p1 = img.GetPixel(96, 32);
  const plUiColor8 p2 = img.GetPixel(160, 32);

  PLUI_TEST_BOOL(ColorNear(p0, c0, 1));
  PLUI_TEST_BOOL(ColorNear(p1, c1, 1));
  PLUI_TEST_BOOL(ColorNear(p2, c2, 1));

  // Every adjacent dark-theme surface step must stay strictly distinct (zero banding).
  PLUI_TEST_BOOL(p0.r < p1.r && p1.r < p2.r);
  PLUI_TEST_BOOL(p0.g < p1.g && p1.g < p2.g);
  PLUI_TEST_BOOL(p0.b < p1.b && p1.b < p2.b);

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::SdfRoundedBoxBorderAndShadow(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 256;
  const std::uint32_t H = 256;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(180, 185, 195, 255);
  const plUiColor8 fill(45, 130, 235, 255);
  const plUiColor8 border(255, 195, 60, 255);
  const plUiColor8 shadow(0, 0, 0, 190);
  const plUiRect card(64.0f, 64.0f, 128.0f, 128.0f);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddShadow(card, shadow, 20.0f, plUiVec2(0.0f, 8.0f), plUiVec4(24.0f));
  builder.AddRect(card, fill, 24.0f);
  builder.AddRectOutline(card, border, 5.0f, 24.0f);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

  // Far corner: clean unshadowed background.
  const plUiColor8 farBg = img.GetPixel(4, 4);
  PLUI_TEST_BOOL(ColorNear(farBg, bg, 2));

  // Center of card: exact rounded-box fill color.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128, 128), fill, 2));

  // Top edge center inside the 5px border band: exact border color.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128, 66), border, 4));

  // Corner of the bounding box (65, 65) is outside the 24px corner arc, so it must NOT be fill or border.
  const plUiColor8 clippedCorner = img.GetPixel(65, 65);
  PLUI_TEST_BOOL(!ColorNear(clippedCorner, fill, 20));
  PLUI_TEST_BOOL(!ColorNear(clippedCorner, border, 20));

  // Directly below the card inside the drop shadow halo: strictly darker than farBg.
  const plUiColor8 shadowPx = img.GetPixel(128, 196);
  PLUI_TEST_BOOL(shadowPx.r + 15 < farBg.r);
  PLUI_TEST_BOOL(shadowPx.g + 15 < farBg.g);
  PLUI_TEST_BOOL(shadowPx.b + 15 < farBg.b);

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::ProceduralDotGrid(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 256;
  const std::uint32_t H = 256;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(20, 22, 26, 255);
  const plUiColor8 dot(220, 225, 235, 255);

  // 1x DPI: grid inside [32, 224) with origin at (48.5, 48.5), pitch 32, radius 3.
  // Pixel centers sit at (x + 0.5, y + 0.5), so (48, 48), (80, 48), (48, 80), (144, 144) are exact dot centres.
  {
    plUiDrawOutput drawData;
    plUiDrawBuilder builder;
    builder.Begin(drawData, plUiRectU32(0, 0, W, H), 1.0f);
    builder.AddDotGrid(plUiRect(32.0f, 32.0f, 192.0f, 192.0f), plUiVec2(48.5f, 48.5f), 32.0f, 3.0f, dot);
    PLUI_TEST_INT(drawData.m_Vertices.size(), 4);

    plUiReadbackImage img;
    RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

    // Dot centres match dot colour.
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(48, 48), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(80, 48), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(48, 80), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(144, 144), dot, 2));

    // Midpoints between dots match background colour cleanly.
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(64, 48), bg, 1));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(48, 64), bg, 1));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(64, 64), bg, 1));

    // Pixels outside the dot grid rect (even on the lattice at (16, 48)) stay background.
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(16, 48), bg, 1));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(240, 48), bg, 1));
  }

  // 2x DPI: logical origin (24.25, 24.25), pitch 20, radius 2 -> physical origin (48.5, 48.5), pitch 40, radius 4.
  {
    plUiDrawOutput drawData;
    plUiDrawBuilder builder;
    builder.Begin(drawData, plUiRectU32(0, 0, W, H), 2.0f);
    builder.AddDotGrid(plUiRect(16.0f, 16.0f, 96.0f, 96.0f), plUiVec2(24.25f, 24.25f), 20.0f, 2.0f, dot);
    PLUI_TEST_INT(drawData.m_Vertices.size(), 4);

    plUiReadbackImage img;
    RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

    // Physical dot centres at (48, 48), (88, 48), (48, 88), (128, 128); inner 3px radius is fully covered.
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(48, 48), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(50, 48), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(88, 48), dot, 2));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(128, 128), dot, 2));

    // Outside the 4px dot radius and between dots stay background.
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(54, 48), bg, 1));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(68, 68), bg, 1));
  }

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::TextureCreateAndUpdateSubRect(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 128;
  const std::uint32_t H = 128;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 red(220, 40, 40, 255);
  const plUiColor8 green(40, 210, 80, 255);

  const std::uint32_t texW = 32;
  const std::uint32_t texH = 32;
  plUiArray<std::uint8_t> initialPixels;
  FillPixels(initialPixels, texW * texH, red);

  plUiTextureDesc desc;
  desc.m_uiWidth = texW;
  desc.m_uiHeight = texH;
  desc.m_uiMipLevels = 1;
  desc.m_Format = plUiTextureFormat::RGBA8_UNORM_SRGB;
  desc.m_bLinearFilter = false;

  plUiTextureSubresource sub;
  sub.m_pData = initialPixels.data();
  sub.m_uiRowPitch = texW * 4;
  sub.m_uiMipLevel = 0;

  const plUiTextureId tex = ref_backend.CreateTexture(desc, std::span(&sub, 1));
  PLUI_TEST_BOOL(tex != plUiInvalidTextureId);

  // Patch the right half (x = 16..32) to green via UpdateTexture.
  plUiArray<std::uint8_t> patchPixels;
  FillPixels(patchPixels, 16 * texH, green);
  ref_backend.UpdateTexture(tex, plUiRectU32(16, 0, 16, texH), patchPixels, 16 * 4);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddTexturedRect(plUiRect(0, 0, static_cast<float>(W), static_cast<float>(H)), tex);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor::Black(), img);

  PLUI_TEST_BOOL(ColorNear(img.GetPixel(32, 64), red, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(96, 64), green, 2));

  ref_backend.DestroyTexture(tex);
  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::TextureUpdateBetweenCanvases(plUiSwapChainBackend& ref_backend)
{
  // A texture updated between frames shows the new pixels in the next frame, and a texture destroyed while an
  // earlier frame may still be in flight can be replaced by a new one straight away (the font atlas growth path).
  const std::uint32_t W = 64;
  const std::uint32_t H = 64;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 red(220, 40, 40, 255);
  const plUiColor8 blue(40, 90, 230, 255);
  const plUiColor8 yellow(240, 210, 50, 255);

  plUiTextureDesc desc;
  desc.m_uiWidth = 8;
  desc.m_uiHeight = 8;
  desc.m_bLinearFilter = false;

  plUiArray<std::uint8_t> pixels;
  FillPixels(pixels, 8 * 8, red);
  plUiTextureSubresource sub;
  sub.m_pData = pixels.data();
  sub.m_uiRowPitch = 8 * 4;
  plUiTextureId tex = ref_backend.CreateTexture(desc, std::span(&sub, 1));
  PLUI_TEST_BOOL(tex != plUiInvalidTextureId);

  auto drawTexture = [&](plUiTextureId texture, plUiReadbackImage& out_img)
  {
    plUiDrawOutput drawData;
    plUiDrawBuilder builder;
    builder.Begin(drawData, plUiRectU32(0, 0, W, H));
    builder.AddTexturedRect(plUiRect(0, 0, static_cast<float>(W), static_cast<float>(H)), texture);
    RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor::Black(), out_img);
  };

  plUiReadbackImage img;
  drawTexture(tex, img);
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(32, 32), red, 2));

  FillPixels(pixels, 8 * 8, blue);
  ref_backend.UpdateTexture(tex, plUiRectU32(0, 0, 8, 8), pixels, 8 * 4);
  drawTexture(tex, img);
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(32, 32), blue, 2));

  // Replace it with a larger texture without waiting for the GPU.
  ref_backend.DestroyTexture(tex);
  desc.m_uiWidth = 16;
  desc.m_uiHeight = 16;
  FillPixels(pixels, 16 * 16, yellow);
  sub.m_pData = pixels.data();
  sub.m_uiRowPitch = 16 * 4;
  tex = ref_backend.CreateTexture(desc, std::span(&sub, 1));
  PLUI_TEST_BOOL(tex != plUiInvalidTextureId);
  drawTexture(tex, img);
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(32, 32), yellow, 2));

  ref_backend.DestroyTexture(tex);
  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::TextureFormatsAndMips(plUiSwapChainBackend& ref_backend)
{
  // RGBA8_UNORM stores linear values (128 is about 188 once written to the sRGB target), and a texture created with
  // a full mip chain shows mip 0 when drawn at its own size.
  const std::uint32_t W = 64;
  const std::uint32_t H = 32;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  plUiTextureDesc linearDesc;
  linearDesc.m_uiWidth = 4;
  linearDesc.m_uiHeight = 4;
  linearDesc.m_Format = plUiTextureFormat::RGBA8_UNORM;
  linearDesc.m_bLinearFilter = false;

  plUiArray<std::uint8_t> linearPixels;
  FillPixels(linearPixels, 4 * 4, plUiColor8(128, 128, 128, 255));
  plUiTextureSubresource linearSub;
  linearSub.m_pData = linearPixels.data();
  linearSub.m_uiRowPitch = 4 * 4;
  const plUiTextureId linearTex = ref_backend.CreateTexture(linearDesc, std::span(&linearSub, 1));
  PLUI_TEST_BOOL(linearTex != plUiInvalidTextureId);

  const plUiColor8 mipColors[3] = {plUiColor8(30, 200, 120, 255), plUiColor8(200, 30, 30, 255), plUiColor8(30, 30, 200, 255)};
  plUiTextureDesc mipDesc;
  mipDesc.m_uiWidth = 32;
  mipDesc.m_uiHeight = 32;
  mipDesc.m_uiMipLevels = 3;
  mipDesc.m_bLinearFilter = true;

  plUiArray<std::uint8_t> mipPixels[3];
  plUiTextureSubresource mipSubs[3];
  for (std::uint32_t uiMip = 0; uiMip < 3; ++uiMip)
  {
    const std::uint32_t uiSize = 32u >> uiMip;
    FillPixels(mipPixels[uiMip], uiSize * uiSize, mipColors[uiMip]);
    mipSubs[uiMip].m_pData = mipPixels[uiMip].data();
    mipSubs[uiMip].m_uiRowPitch = uiSize * 4;
    mipSubs[uiMip].m_uiMipLevel = uiMip;
  }
  const plUiTextureId mipTex = ref_backend.CreateTexture(mipDesc, std::span(mipSubs, 3));
  PLUI_TEST_BOOL(mipTex != plUiInvalidTextureId);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddTexturedRect(plUiRect(0, 0, 32, 32), linearTex);
  builder.AddTexturedRect(plUiRect(32, 0, 32, 32), mipTex);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor::Black(), img);

  const plUiColor8 linearPx = img.GetPixel(16, 16);
  PLUI_TEST_BOOL(ColorNear(linearPx, plUiColor8(188, 188, 188, 255), 3));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(48, 16), mipColors[0], 3));

  ref_backend.DestroyTexture(linearTex);
  ref_backend.DestroyTexture(mipTex);
  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::SdfTextRendering(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 128;
  const std::uint32_t H = 128;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  // Synthesize an exact 64x64 R8_UNORM SDF glyph atlas containing a filled disc glyph 'O'
  // (radius 18 px, spread 8 px: dist > 0 inside -> R8 > 128, edge = 128).
  const std::uint32_t atlasSize = 64;
  const float fSpread = 8.0f;
  const float fRadius = 18.0f;
  plUiArray<std::uint8_t> atlas;
  atlas.resize(atlasSize * atlasSize);
  for (std::uint32_t y = 0; y < atlasSize; ++y)
  {
    for (std::uint32_t x = 0; x < atlasSize; ++x)
    {
      const float dx = (static_cast<float>(x) + 0.5f) - 32.0f;
      const float dy = (static_cast<float>(y) + 0.5f) - 32.0f;
      const float fSignedInside = fRadius - plUiMath::Sqrt(dx * dx + dy * dy);
      const float fNorm = plUiMath::Clamp(0.5f + fSignedInside / (2.0f * fSpread), 0.0f, 1.0f);
      atlas[y * atlasSize + x] = static_cast<std::uint8_t>(plUiMath::Round(fNorm * 255.0f));
    }
  }

  plUiTextureDesc texDesc;
  texDesc.m_uiWidth = atlasSize;
  texDesc.m_uiHeight = atlasSize;
  texDesc.m_uiMipLevels = 1;
  texDesc.m_Format = plUiTextureFormat::R8_UNORM;
  texDesc.m_bLinearFilter = true;

  plUiTextureSubresource sub;
  sub.m_pData = atlas.data();
  sub.m_uiRowPitch = atlasSize;
  sub.m_uiMipLevel = 0;

  const plUiTextureId fontTex = ref_backend.CreateTexture(texDesc, std::span(&sub, 1));
  PLUI_TEST_BOOL(fontTex != plUiInvalidTextureId);

  plUiFontResourceDescriptor fontDesc;
  fontDesc.m_fBaseSize = 64.0f;
  fontDesc.m_fAscent = 64.0f;
  fontDesc.m_fDescent = 0.0f;
  fontDesc.m_fLineGap = 0.0f;
  fontDesc.m_fSdfSpread = fSpread;
  fontDesc.m_uiAtlasWidth = atlasSize;
  fontDesc.m_uiAtlasHeight = atlasSize;

  plUiFontGlyph glyph;
  glyph.m_uiCodepoint = 'O';
  glyph.m_vAtlasPos = plUiVec2U32(0u, 0u);
  glyph.m_vAtlasSize = plUiVec2U32(atlasSize, atlasSize);
  glyph.m_vBearing = plUiVec2(0.0f, 64.0f);
  glyph.m_fAdvance = 64.0f;
  fontDesc.m_Glyphs.push_back(glyph);

  plUiFontData font;
  font.SetDescriptor(std::move(fontDesc));

  const plUiColor8 bg(20, 22, 28, 255);
  const plUiColor8 fill(245, 245, 250, 255);
  const plUiColor8 outline(30, 195, 255, 255);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddText(font, fontTex, plUiRect(32.0f, 32.0f, 64.0f, 64.0f), "O", {.m_fFontSize = 64.0f, .m_Color = fill, .m_fOutlineWidthPx = 4.0f, .m_OutlineColor = outline});

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

  // Center of glyph (64, 64): white fill.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(64, 64), fill, 3));

  // Outline ring at distance ~20 px from center (radius 18 + 2 px inside 4px outline): cyan outline.
  const plUiColor8 outlinePx = img.GetPixel(64 + 20, 64);
  PLUI_TEST_BOOL(outlinePx.b > 180 && outlinePx.g > 130 && outlinePx.r < 90);

  // Far outside: clean dark background.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(4, 4), bg, 2));

  ref_backend.DestroyTexture(fontTex);
  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::VectorPathDonut(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 128;
  const std::uint32_t H = 128;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(24, 26, 31, 255);
  const plUiColor8 orange(240, 120, 30, 255);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddPath("M 0 0 L 100 0 L 100 100 L 0 100 Z M 30 30 L 70 30 L 70 70 L 30 70 Z",
    plUiRect(14.0f, 14.0f, 100.0f, 100.0f), orange, plUiPathFillRule::EvenOdd, plUiPathStretch::Uniform);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

  // Solid ring area -> orange; center hole -> untouched background.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(28, 64), orange, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(100, 64), orange, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(64, 64), bg, 2));

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::ViewportAndScissorClipping(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 256;
  const std::uint32_t H = 128;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(18, 20, 24, 255);
  const plUiColor8 leftBlue(50, 110, 220, 255);
  const plUiColor8 rightYellow(245, 205, 45, 255);

  plUiDrawOutput leftData;
  plUiDrawBuilder builder;
  builder.Begin(leftData, plUiRectU32(0, 0, 128, 128));
  builder.AddRect(plUiRect(8, 8, 112, 112), leftBlue);

  plUiDrawOutput rightData;
  builder.Begin(rightData, plUiRectU32(128, 0, 128, 128), 1.0f, plUiVec2::MakeZero(), plUiVec2(128.0f, 0.0f));
  builder.PushClip(plUiRect(16, 16, 64, 64));
  builder.AddRect(plUiRect(0, 0, 128, 128), rightYellow);
  builder.PopClip();

  plUiViewParams leftVp = Make2DView(W, H);
  leftVp.m_Viewport = plUiRect(0, 0, 128, 128);

  plUiViewParams rightVp = Make2DView(W, H);
  rightVp.m_Viewport = plUiRect(128, 0, 128, 128);

  PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, true, plUiColor(bg)).Succeeded());
  ref_backend.SubmitCanvas(leftData, leftVp);
  ref_backend.SubmitCanvas(rightData, rightVp);
  PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());

  plUiReadbackImage img;
  PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, img));

  PLUI_TEST_BOOL(ColorNear(img.GetPixel(64, 64), leftBlue, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128 + 48, 48), rightYellow, 2));
  // Outside the nested PushClip(16, 16, 64, 64) in the right sub-viewport: must remain background.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128 + 8, 8), bg, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128 + 100, 100), bg, 2));

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::WorldSpaceProjectionAndClip(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 256;
  const std::uint32_t H = 256;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(20, 22, 28, 255);
  const plUiColor8 green(50, 220, 110, 255);

  // 200x100 canvas mapped so canvas (0..200, 0..100) lands at NDC x in [-0.5, +0.5], y in [+0.25, -0.25].
  // With per-pixel clip rect [0..100, 0..100], only the left half (NDC x in [-0.5, 0]) should survive.
  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, 200, 100));
  builder.PushClip(plUiRect(0.0f, 0.0f, 100.0f, 100.0f));
  builder.AddRect(plUiRect(0.0f, 0.0f, 200.0f, 100.0f), green);
  builder.PopClip();

  plUiViewParams vp = Make2DView(W, H);
  vp.m_bWorldSpace = true;
  vp.m_CanvasToWorld = plUiMat4::MakeTranslation(plUiVec3(-1.0f, 0.5f, 0.0f)) * plUiMat4::MakeScaling(plUiVec3(0.01f, -0.01f, 1.0f));
  vp.m_ViewProjection = plUiMat4::MakeScaling(plUiVec3(0.5f, 0.5f, 1.0f));

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, vp, plUiColor(bg), img);

  // Left half of the 3D panel (NDC x = -0.25 -> px 96, NDC y = 0 -> px 128) is green.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(96, 128), green, 2));
  // Right half of the 3D panel (NDC x = +0.25 -> px 160, NDC y = 0 -> px 128) is discarded by world-space ClipRect.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(160, 128), bg, 2));
  // Above the panel (NDC y = +0.75 -> px 32) is background.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(96, 32), bg, 2));

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::BufferGrowthAndDrawListReplay(plUiSwapChainBackend& ref_backend)
{
  const std::uint32_t W = 256;
  const std::uint32_t H = 128;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 bg(18, 20, 24, 255);
  const plUiColor8 gradLeft(30, 100, 230, 255);
  const plUiColor8 gradRight(230, 60, 140, 255);
  const plUiColor8 lineColor(245, 225, 65, 255);

  plUiDrawListWriter dl;
  dl.AddHorizontalGradient(plUiRect(0, 0, 256, 64), gradLeft, gradRight);
  const plUiVec2 linePts[2] = {plUiVec2(16, 96), plUiVec2(240, 96)};
  dl.AddPolyline(linePts, lineColor, 8.0f);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));

  // Emit > 4,500 small quads (> 1.2 MB of plUiVertex) to force dynamic VB & IB upload buffer growth past initial 256 KB.
  for (std::uint32_t i = 0; i < 4500; ++i)
  {
    const float x = static_cast<float>(i % 256);
    const float y = static_cast<float>((i / 256) % 128);
    builder.AddRect(plUiRect(x, y, 1.0f, 1.0f), bg);
  }

  // Replay the draw list on top.
  builder.ReplayDrawList(dl.GetData(), plUiRect(0, 0, static_cast<float>(W), static_cast<float>(H)));
  PLUI_TEST_BOOL(drawData.m_Vertices.size() > 18000);

  plUiReadbackImage img;
  RenderOffscreen(ref_backend, sc, drawData, Make2DView(W, H), plUiColor(bg), img);

  // Left edge, midpoint, and right edge of the linear-space horizontal gradient.
  const plUiColor8 leftPx = img.GetPixel(0, 32);
  const plUiColor8 midPx = img.GetPixel(128, 32);
  const plUiColor8 rightPx = img.GetPixel(255, 32);
  PLUI_TEST_BOOL(ColorNear(leftPx, gradLeft, 4));
  PLUI_TEST_BOOL(ColorNear(rightPx, gradRight, 4));
  PLUI_TEST_BOOL(midPx.r > leftPx.r + 60 && midPx.r < rightPx.r - 20);
  // Horizontal yellow polyline drawn via ReplayDrawList.
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(128, 96), lineColor, 3));

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::ManyFramesAndClearOnly(plUiSwapChainBackend& ref_backend)
{
  // More frames than any backend keeps in flight, frames with no canvas at all, and frames that load the previous
  // contents instead of clearing them.
  const std::uint32_t W = 64;
  const std::uint32_t H = 64;
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(nullptr, plUiSizeU32(W, H), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);

  const plUiColor8 clearColors[2] = {plUiColor8(200, 60, 60, 255), plUiColor8(60, 60, 200, 255)};
  const plUiColor8 square(250, 240, 90, 255);

  for (std::uint32_t uiFrame = 0; uiFrame < 8; ++uiFrame)
  {
    const plUiColor8 clearColor = clearColors[uiFrame % 2];
    PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, true, plUiColor(clearColor)).Succeeded());
    PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());

    plUiReadbackImage img;
    PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, img));
    PLUI_TEST_BOOL(ColorNear(img.GetPixel(10, 50), clearColor, 1));
  }

  // The last frame cleared to clearColors[1]; draw a square on top of it without clearing.
  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, W, H));
  builder.AddRect(plUiRect(16, 16, 32, 32), square);

  PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, false, plUiColor::Black()).Succeeded());
  ref_backend.SubmitCanvas(drawData, Make2DView(W, H));
  PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());

  plUiReadbackImage img;
  PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, img));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(32, 32), square, 2));
  PLUI_TEST_BOOL(ColorNear(img.GetPixel(4, 4), clearColors[1], 1));

  ref_backend.DestroySwapChain(sc);
}

void plUiBackendConformance::WindowSwapChainLifecycle(plUiSwapChainBackend& ref_backend, void* pNativeWindow, plUiFunction<void(plUiSizeU32)> resizeWindow)
{
  const plUiSwapChainId sc = ref_backend.CreateSwapChain(pNativeWindow, plUiSizeU32(160, 120), false);
  PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId);
  PLUI_TEST_BOOL(ref_backend.GetSwapChainSize(sc) == plUiSizeU32(160, 120));

  const plUiColor8 purple(155, 75, 225, 255);
  const plUiColor8 teal(35, 195, 185, 255);

  plUiDrawOutput drawData;
  plUiDrawBuilder builder;
  builder.Begin(drawData, plUiRectU32(0, 0, 160, 120));
  builder.AddRect(plUiRect(0, 0, 160, 120), purple);

  PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, true, plUiColor::Black()).Succeeded());
  ref_backend.SubmitCanvas(drawData, Make2DView(160, 120));

  // Read back mid-frame: before Present() the back buffer pixels are guaranteed to be intact.
  plUiReadbackImage img1;
  PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, img1));
  PLUI_TEST_INT(img1.m_uiWidth, 160);
  PLUI_TEST_INT(img1.m_uiHeight, 120);
  PLUI_TEST_BOOL(ColorNear(img1.GetPixel(80, 60), purple, 2));
  PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());

  // Resize the swap chain and render again.
  if (resizeWindow != nullptr)
    resizeWindow(plUiSizeU32(200, 140));
  PLUI_TEST_BOOL(ref_backend.ResizeSwapChain(sc, plUiSizeU32(200, 140)).Succeeded());
  PLUI_TEST_BOOL(ref_backend.GetSwapChainSize(sc) == plUiSizeU32(200, 140));

  builder.Begin(drawData, plUiRectU32(0, 0, 200, 140));
  builder.AddRect(plUiRect(0, 0, 200, 140), teal);

  PLUI_TEST_BOOL(ref_backend.BeginSwapChain(sc, true, plUiColor::Black()).Succeeded());
  ref_backend.SubmitCanvas(drawData, Make2DView(200, 140));

  plUiReadbackImage img2;
  PLUI_TEST_RESULT(ref_backend.ReadbackSwapChain(sc, img2));
  PLUI_TEST_INT(img2.m_uiWidth, 200);
  PLUI_TEST_INT(img2.m_uiHeight, 140);
  PLUI_TEST_BOOL(ColorNear(img2.GetPixel(100, 70), teal, 2));
  PLUI_TEST_BOOL(ref_backend.EndSwapChainAndPresent(sc).Succeeded());

  ref_backend.DestroySwapChain(sc);
}
