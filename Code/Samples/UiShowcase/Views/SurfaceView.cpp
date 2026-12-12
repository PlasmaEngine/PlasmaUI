// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// Surface: an SDF shape with live radius/border/shadow controls on the left; on the right a colour field that
// drives a CPU-shaded sphere texture, SVG path glyphs, linear-light gradients and an exact 16-step sRGB ramp.

namespace
{
  constexpr float kLeftColumnWidth = 440.0f;
  constexpr float kRightColumnX = 560.0f;
  constexpr float kSectionTop = 36.0f;        ///< both columns start this far below the view top
  constexpr float kSphereDisplaySize = 236.0f;
  constexpr float kCaptionFontSize = 12.5f;
  constexpr float kDividerOffset = 18.0f;     ///< hairline distance above each right-column section

  constexpr float kRampBottomOffset = 92.0f;  ///< the ramp is anchored to the bottom of the view
  constexpr float kRouteHeight = 46.0f;
  constexpr std::uint32_t kRampSteps = 16;
  constexpr std::uint8_t kRampFirstGrey = 16;

  const plUiColor8 kInk(17, 17, 18, 255);
  const plUiColor8 kWhite(255, 255, 255, 255);
} // namespace

void SurfaceView::Draw(const plUiRect& area)
{
  const float x = ShowcaseLayout::kPageMargin;
  const float fTop = area.y + kSectionTop;

  // Left column
  const plUiRect well(x, fTop, kLeftColumnWidth, 330.0f);
  DrawShapeWell(well);
  DrawShapeControls(x, well.y + well.height + 22.0f, kLeftColumnWidth);
  DrawAccentPresets(x, well.y + well.height + 238.0f, kLeftColumnWidth);

  // Right column: picker, glyphs and gradients stack down from the top, the ramp hangs from the bottom.
  const plUiRect column(kRightColumnX, area.y, area.x + area.width - ShowcaseLayout::kPageMargin - kRightColumnX, area.height);
  const float fCaptionY = fTop + kSphereDisplaySize + 12.0f;
  const float fGlyphY = fCaptionY + 56.0f;
  const float fGradientY = fGlyphY + 126.0f;

  DrawColorPicker(column, fTop);
  DrawVectorGlyphs(column, fGlyphY);
  DrawGradients(column, fGradientY);

  // The route strip sits between the gradients and the ramp when the window is tall enough for both.
  const float fRampY = area.y + area.height - kRampBottomOffset;
  const float fRouteY = fGradientY + 86.0f;
  if (fRouteY + kRouteHeight + kDividerOffset + 8.0f <= fRampY)
    DrawRouteStrip(column, fRouteY);

  DrawGreyRamp(column, fRampY);
}

void SurfaceView::DrawRouteStrip(const plUiRect& column, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  // A walking route over a ridge: the ridge is a strip of triangles down to the baseline, the route a dashed polyline
  // whose dashes run on around its corners, and a standalone arrowhead marks where it ends.
  const float fGraphW = plUiMath::Min(400.0f, column.width * 0.6f);
  const plUiRect graph(column.x, fTop, fGraphW, kRouteHeight);
  const float kRidge[] = {0.55f, 0.35f, 0.62f, 0.18f, 0.40f, 0.08f, 0.30f, 0.52f, 0.26f, 0.45f, 0.60f};
  constexpr std::uint32_t uiCount = PLUI_ARRAY_SIZE(kRidge);

  plUiSmallArray<plUiVec2, 16> ridge;
  for (std::uint32_t i = 0; i < uiCount; ++i)
    ridge.push_back(plUiVec2(graph.x + graph.width * i / (uiCount - 1), graph.y + graph.height * kRidge[i]));

  const float fBase = graph.Bottom();
  plUiSmallArray<plUiVec2, 64> triangles;
  for (std::uint32_t i = 0; i + 1 < uiCount; ++i)
  {
    const plUiVec2 a = ridge[i];
    const plUiVec2 c = ridge[i + 1];
    triangles.push_back(plUiVec2(a.x, fBase));
    triangles.push_back(a);
    triangles.push_back(c);
    triangles.push_back(plUiVec2(a.x, fBase));
    triangles.push_back(c);
    triangles.push_back(plUiVec2(c.x, fBase));
  }
  b.AddTriangles(triangles, plUiTheme::Mix(T.m_Surface, T.m_Accent, T.m_bLight ? 0.18f : 0.28f));

  // The route follows the ridge a little above it, from the first saddle to the summit and down to the far hut.
  const std::uint32_t kRoute[] = {1, 2, 3, 4, 5, 6, 8};
  plUiSmallArray<plUiVec2, 8> route;
  for (std::uint32_t i : kRoute)
    route.push_back(ridge[i] - plUiVec2(0.0f, 7.0f));
  b.AddDashedPolyline(route, T.m_AccentInk, 1.5f, 5.0f, 4.0f);
  b.AddRect(plUiRect(route[0].x - 3.0f, route[0].y - 3.0f, 6.0f, 6.0f), T.m_AccentInk, 3.0f);
  b.AddArrowhead(route.back(), route.back() - route[route.size() - 2], 9.0f, T.m_AccentInk);

  m_Ui.Label(plUiFontSlot::Body, plUiRect(graph.Right() + 24.0f, graph.y, column.Right() - graph.Right() - 24.0f, graph.height),
    "Triangles fill the ridge. The dashed route keeps its rhythm around corners and ends in an arrowhead.", kCaptionFontSize, T.m_TextDim,
    plUiTextHAlign::Left, plUiTextVAlign::Center, true);
}

void SurfaceView::DrawShapeWell(const plUiRect& well)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  b.AddRect(well, T.m_Surface, plUiTheme::Slant(18.0f));
  b.PushClip(well);

  // Dot grid behind the shape (inset by half a pitch so dots sit only on interior grid points, not the frame edges)
  b.AddDotGrid(plUiRect(well.x + 11.0f, well.y + 11.0f, well.width - 22.0f, well.height - 22.0f), plUiVec2(well.x + 22.0f, well.y + 22.0f), 22.0f, 1.0f, T.m_Line);

  // One rounded box drawn three times: soft shadow, gradient fill, then the border on top.
  const plUiRect shape(well.x + 100.0f, well.y + 82.0f, 240.0f, 150.0f);
  const plUiVec4 radii = m_bSlantOnly ? plUiVec4(0.0f, m_fRadius, 0.0f, m_fRadius) : plUiVec4(m_fRadius);
  b.AddShadow(shape, plUiTheme::Fade(T.m_Shadow, 1.0f), m_fShadow, plUiVec2(0.0f, m_fShadow * 0.45f), radii);
  b.AddVerticalGradient(shape, plUiTheme::Mix(T.m_Raised, T.m_Text, 0.05f), T.m_Raised, radii);
  b.AddRectOutline(shape, T.m_AccentInk, m_fBorder, radii);
  b.PopClip();
}

void SurfaceView::DrawShapeControls(float fX, float fTop, float fWidth)
{
  plUiLayout::VStack column(plUiRect(fX, fTop, fWidth, 200.0f), 6.0f);
  m_Ui.Slider(WidgetRadius, column.Take(44.0f), "Corner radius", m_fRadius, 0.0f, 75.0f, "px");
  m_Ui.Slider(WidgetBorder, column.Take(44.0f), "Border", m_fBorder, 0.0f, 14.0f, "px");
  m_Ui.Slider(WidgetShadow, column.Take(44.0f), "Shadow softness", m_fShadow, 0.0f, 60.0f, "px");
  column.Space(8.0f);
  m_Ui.Toggle(m_Ui.GetId("surface.slant"), column.Take(20.0f), "Round two opposite corners only", m_bSlantOnly);
}

void SurfaceView::DrawAccentPresets(float fX, float fTop, float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  // One swatch per plUiAccent. Clicking one resolves the theme with it, like the picker in the bottom bar.
  const float fPitch = fWidth / plUiTheme::kAccentCount;
  const float fSwatch = plUiMath::Min(fPitch - 8.0f, 22.0f);
  const float fSwatchY = fTop + 28.0f;
  plUiAccent shown = m_Showcase.m_Accent;

  for (std::uint32_t i = 0; i < plUiTheme::kAccentCount; ++i)
  {
    const plUiAccent accent = static_cast<plUiAccent>(i);
    const plUiRect swatch(fX + i * fPitch, fSwatchY, fSwatch, fSwatch);
    const plUiRect hitRect(swatch.x - 4.0f, swatch.y - 4.0f, fPitch, fSwatch + 8.0f);
    if (m_Ui.WasClicked(hitRect))
      m_Showcase.m_Accent = accent;
    if (m_Ui.IsHot(hitRect))
      shown = accent;

    b.AddRect(swatch, m_Showcase.m_Chrome.GetAccentSwatchColor(accent), plUiTheme::Slant(6.0f));

    const plUiRect ring(swatch.x - 3.0f, swatch.y - 3.0f, fSwatch + 6.0f, fSwatch + 6.0f);
    if (accent == m_Showcase.m_Accent)
      b.AddRectOutline(ring, T.m_Text, 1.5f, plUiTheme::Slant(8.0f));
    else if (m_Ui.IsHot(hitRect))
      b.AddRectOutline(ring, T.m_TextFaint, 1.0f, plUiTheme::Slant(8.0f));
  }

  // The hovered preset's name, or the current one's, as the enum value an app passes to plUiTheme::Resolve.
  char szName[48];
  const plUiStringView sName = plUiString8::FormatTo(szName, "plUiAccent::{}", plUiTheme::GetAccentPreset(shown).m_szName);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(fX, fTop, fWidth, 20.0f), "Accent presets", T.m_fFontSize, T.m_TextDim);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(fX, fTop, fWidth, 20.0f), sName, kCaptionFontSize, T.m_Text, plUiTextHAlign::Right);
}

void SurfaceView::DrawColorPicker(const plUiRect& column, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fSphere = kSphereDisplaySize;
  const plUiRect field(column.x, fTop, column.width - fSphere - 32.0f, fSphere);

  // Dragging in the field picks a colour. The sphere is re-shaded and re-uploaded only when it changes.
  if (m_Showcase.m_Input.WasButtonPressed(plUiMouseButton::Left) && m_Ui.IsHot(field))
    m_Ui.BeginDrag(WidgetColorField);
  if (m_Ui.IsDragging(WidgetColorField))
  {
    const plUiVec2 vPick(ShowcaseAssets::Saturate((m_Showcase.m_Input.m_vMousePos.x - field.x) / field.width), ShowcaseAssets::Saturate((m_Showcase.m_Input.m_vMousePos.y - field.y) / field.height));
    if (vPick != m_vPick)
    {
      m_vPick = vPick;
      m_bSphereDirty = true;
    }
  }

  // Hue wraps at u = 1, so the right edge is sampled just inside to stay red rather than jump back.
  const plUiColor8 picked = ShowcaseAssets::ColorFieldAt(plUiMath::Min(m_vPick.x, 0.9999f), m_vPick.y);
  if (m_bSphereDirty)
  {
    m_bSphereDirty = false;
    ShowcaseAssets::ShadeSphere(picked, m_SpherePixels);
    m_Showcase.m_Backend.UpdateTexture(m_SphereTex, plUiRectU32(0, 0, ShowcaseAssets::kSphereSize, ShowcaseAssets::kSphereSize), m_SpherePixels, ShowcaseAssets::kSphereSize * 4);
  }

  b.AddTexturedRect(field, m_FieldTex, kWhite, plUiVec2::MakeZero(), plUiVec2(1.0f, 1.0f), plUiTheme::Slant(18.0f));
  b.AddRectOutline(field, T.m_LineStrong, 1.0f, plUiTheme::Slant(18.0f));

  // Two-ring marker stays visible on any colour.
  const plUiVec2 vMarker(field.x + m_vPick.x * field.width, field.y + m_vPick.y * field.height);
  b.AddRectOutline(plUiRect(vMarker.x - 9.0f, vMarker.y - 9.0f, 18.0f, 18.0f), kInk, 4.0f, 9.0f);
  b.AddRectOutline(plUiRect(vMarker.x - 8.0f, vMarker.y - 8.0f, 16.0f, 16.0f), kWhite, 2.0f, 8.0f);

  const plUiRect sphere(field.x + field.width + 32.0f, field.y, fSphere, fSphere);
  b.AddShadow(plUiRect(sphere.x + 30.0f, sphere.y + fSphere - 34.0f, fSphere - 60.0f, 20.0f), T.m_Shadow, 22.0f, plUiVec2(0.0f, 12.0f), plUiVec4(10.0f));
  b.AddTexturedRect(sphere, m_SphereTex);

  // Caption: swatch, hex value and a hint.
  char szHex[16];
  const plUiStringView sHex = plUiString8::FormatTo(szHex, "#{:02X}{:02X}{:02X}", picked.r, picked.g, picked.b);
  const float fCaptionY = field.y + fSphere + 12.0f;
  b.AddRect(plUiRect(column.x, fCaptionY + 4.0f, 12.0f, 12.0f), picked, plUiTheme::Slant(4.0f));
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(column.x + 20.0f, fCaptionY, 80.0f, 20.0f), sHex, kCaptionFontSize, T.m_Text);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(column.x + 100.0f, fCaptionY, column.width - 100.0f, 20.0f),
    "Drag across the field. The sphere is shaded on the CPU and uploaded again.", kCaptionFontSize, T.m_TextFaint);
}

void SurfaceView::DrawVectorGlyphs(const plUiRect& column, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  constexpr float kCellSize = 56.0f;

  m_Ui.HLine(column.x, fTop - kDividerOffset, column.width, T.m_Line);

  // Six glyphs left to right. Hovering one grows it and tints it with the accent.
  for (std::uint32_t i = 0; i < 6; ++i)
  {
    const plUiRect cell(column.x + i * 66.0f - 6.0f, fTop, kCellSize, kCellSize);
    const bool bHot = m_Ui.IsHot(cell);
    const float fInset = bHot ? 3.0f : 7.0f;
    b.AddPath(ShowcaseAssets::kGlyphPaths[i], plUiRect(cell.x + fInset, cell.y + fInset, kCellSize - fInset * 2.0f, kCellSize - fInset * 2.0f),
      (i == 0 || bHot) ? T.m_AccentInk : T.m_TextDim);
  }

  // The Plasma mark at five sizes, right-aligned and sitting on a shared baseline.
  constexpr float kMarkSizes[5] = {12.0f, 16.0f, 24.0f, 36.0f, 52.0f};
  float fMarkX = column.x + column.width;
  for (std::int32_t i = 4; i >= 0; --i)
  {
    fMarkX -= kMarkSizes[i];
    b.AddPath(ShowcaseAssets::kLogoPath, plUiRect(fMarkX, fTop + 52.0f - kMarkSizes[i], kMarkSizes[i], kMarkSizes[i]), T.m_Text);
    fMarkX -= 16.0f;
  }

  m_Ui.Label(plUiFontSlot::Body, plUiRect(column.x, fTop + 68.0f, column.width, 20.0f),
    "Paths are parsed from SVG data, cached on the CPU and feathered by one pixel.", kCaptionFontSize, T.m_TextFaint);
}

void SurfaceView::DrawGradients(const plUiRect& column, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const plUiColor8 picked = ShowcaseAssets::ColorFieldAt(plUiMath::Min(m_vPick.x, 0.9999f), m_vPick.y);

  m_Ui.HLine(column.x, fTop - kDividerOffset, column.width, T.m_Line);

  // Three equal swatches with 16 px gaps.
  const float fGradientW = (column.width - 32.0f) / 3.0f;
  b.AddHorizontalGradient(plUiRect(column.x, fTop, fGradientW, 34.0f), plUiTheme::GetAccentPreset(plUiAccent::Plasma).m_Fill, plUiTheme::GetAccentPreset(plUiAccent::Teal).m_Fill, plUiTheme::Slant(12.0f));
  b.AddHorizontalGradient(plUiRect(column.x + fGradientW + 16.0f, fTop, fGradientW, 34.0f), plUiTheme::GetAccentPreset(plUiAccent::Lime).m_Fill, kInk, plUiTheme::Slant(12.0f));
  b.AddHorizontalGradient(plUiRect(column.x + (fGradientW + 16.0f) * 2.0f, fTop, fGradientW, 34.0f), picked, plUiTheme::Fade(picked, 0.0f), plUiTheme::Slant(12.0f));

  m_Ui.Label(plUiFontSlot::Body, plUiRect(column.x, fTop + 46.0f, column.width, 20.0f),
    "Gradients blend in linear light, so their midpoints stay bright. The last one fades out the picked colour.", kCaptionFontSize, T.m_TextFaint);
}

void SurfaceView::DrawGreyRamp(const plUiRect& column, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  m_Ui.HLine(column.x, fTop - 16.0f, column.width, T.m_Line);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(column.x, fTop, column.width, 20.0f),
    "Sixteen neighbouring 8-bit greys. Every seam should be faintly visible, and none missing.", kCaptionFontSize, T.m_TextFaint);

  // Step edges are rounded to whole pixels so every grey covers solid pixels. RunSnapshot() reads the
  // centre of each step back from the GPU through m_RampRect and checks the exact value.
  m_RampRect = plUiRect(column.x, fTop + 28.0f, column.width, 30.0f);
  for (std::uint32_t i = 0; i < kRampSteps; ++i)
  {
    const std::uint8_t v = static_cast<std::uint8_t>(kRampFirstGrey + i);
    const float fStepX = plUiMath::Round(m_RampRect.x + column.width * i / kRampSteps);
    const float fStepW = plUiMath::Round(m_RampRect.x + column.width * (i + 1) / kRampSteps) - fStepX;
    b.AddRect(plUiRect(fStepX, m_RampRect.y, fStepW, m_RampRect.height), plUiColor8(v, v, v, 255));

    char szGrey[16];
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fStepX, m_RampRect.y + 34.0f, fStepW, 14.0f), plUiString8::FormatTo(szGrey, "{}", v), 10.0f, T.m_TextFaint, plUiTextHAlign::Center);
  }
}

void SurfaceView::VerifyRamp(const plUiReadbackImage& img) const
{
  // Sample the centre of each of the 16 ramp steps. Step i is drawn as sRGB grey 16 + i.
  const float fStepW = m_RampRect.width / 16.0f;
  std::uint32_t uiExact = 0;
  for (std::uint32_t i = 0; i < 16; ++i)
  {
    const std::uint32_t x = static_cast<std::uint32_t>(m_RampRect.x + (i + 0.5f) * fStepW);
    const std::uint32_t y = static_cast<std::uint32_t>(m_RampRect.y + m_RampRect.height * 0.5f);
    const plUiColor8 px = img.GetPixel(x, y);
    if (px.r == 16 + i && px.g == 16 + i && px.b == 16 + i)
      ++uiExact;
  }

  if (uiExact == 16)
    plUiLog::Success("UiShowcase: sRGB ramp read back exactly, 16 of 16 one-step greys.");
  else
    plUiLog::Error("UiShowcase: sRGB ramp lost precision, only {} of 16 one-step greys read back exactly.", uiExact);
}

bool SurfaceView::Initialize(plUiDrawBackend& ref_backend)
{
  m_FieldTex = ShowcaseAssets::CreateColorFieldTexture(ref_backend);

  // The sphere texture is re-shaded on the CPU and re-uploaded whenever the picked colour changes.
  ShowcaseAssets::ShadeSphere(ShowcaseAssets::ColorFieldAt(m_vPick.x, m_vPick.y), m_SpherePixels);
  plUiTextureDesc sphereDesc;
  sphereDesc.m_uiWidth = ShowcaseAssets::kSphereSize;
  sphereDesc.m_uiHeight = ShowcaseAssets::kSphereSize;
  sphereDesc.m_Format = plUiTextureFormat::RGBA8_UNORM_SRGB;

  plUiTextureSubresource sphereData;
  sphereData.m_pData = m_SpherePixels.data();
  sphereData.m_uiRowPitch = ShowcaseAssets::kSphereSize * 4;
  m_SphereTex = ref_backend.CreateTexture(sphereDesc, std::span(&sphereData, 1));

  return m_FieldTex != plUiInvalidTextureId && m_SphereTex != plUiInvalidTextureId;
}
