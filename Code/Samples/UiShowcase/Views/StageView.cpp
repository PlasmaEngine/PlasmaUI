// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// Stage: a headline, live frame statistics, and two extra canvases drawn in 3D world space -
// a "Scope" panel that leans toward the pointer and a fading grid floor below it.

namespace
{
  constexpr float kTextColumnWidth = 410.0f;
  constexpr float kStatRowHeight = 36.0f;

  // World-space canvases
  constexpr float kPanelCanvasW = 640.0f;
  constexpr float kPanelCanvasH = 460.0f;
  constexpr float kFloorCanvasW = 2400.0f;
  constexpr float kFloorCanvasH = 1500.0f;
  constexpr float kFloorCellSize = 100.0f;
  constexpr float kFocalLengthPx = 1150.0f;
  constexpr float kPanelDepthScale = 0.86f; ///< the panel sits at this fraction of the focal distance
  constexpr float kFloorTiltDegrees = -76.0f;

  // The 3D scene centres in the space right of the text column and grows with it, from its native size in the
  // default 1280x800 window. The gap leaves room for the panel's lean.
  constexpr float kSceneGap = 86.0f;
  constexpr float kSceneRefWidth = 672.0f;  ///< free width in the default window
  constexpr float kSceneRefHeight = 716.0f; ///< view height in the default window
  constexpr float kSceneMaxScale = 1.6f;

  void AddScopeGrid(plUiDrawBuilder& ref_builder, const plUiTheme& T, const plUiRect& scope)
  {
    for (std::uint32_t i = 1; i < 8; ++i)
      ref_builder.AddRect(plUiRect(scope.x + scope.width * i / 8.0f, scope.y + 10.0f, 1.0f, scope.height - 20.0f), plUiTheme::Fade(T.m_LineStrong, i == 4 ? 0.9f : 0.4f));
    for (std::uint32_t i = 1; i < 4; ++i)
      ref_builder.AddRect(plUiRect(scope.x + 10.0f, scope.y + scope.height * i / 4.0f, scope.width - 20.0f, 1.0f), plUiTheme::Fade(T.m_LineStrong, i == 2 ? 0.9f : 0.4f));
  }

  /// Two animated, windowed sine mixes: a bright trace with a soft glow, and a faint ghost trace behind it.
  void AddScopeTraces(plUiDrawBuilder& ref_builder, const plUiTheme& T, const plUiRect& scope, float fTime)
  {
    constexpr std::uint32_t uiSamples = 96;
    plUiSmallArray<plUiVec2, 128> trace;
    plUiSmallArray<plUiVec2, 128> ghost;
    for (std::uint32_t i = 0; i < uiSamples; ++i)
    {
      const float t = static_cast<float>(i) / (uiSamples - 1);
      const float fWindow = ShowcaseAssets::Sin(t * plUiMath::Pi<float>);
      const float a = ShowcaseAssets::Sin(t * 17.0f + fTime * 3.1f) * 0.55f + ShowcaseAssets::Sin(t * 41.0f - fTime * 4.3f) * 0.22f;
      const float c = ShowcaseAssets::Sin(t * 9.0f - fTime * 1.9f + 0.8f) * 0.5f;
      const float x = scope.x + 14.0f + t * (scope.width - 28.0f);
      trace.push_back(plUiVec2(x, scope.y + scope.height * 0.5f - a * fWindow * scope.height * 0.40f));
      ghost.push_back(plUiVec2(x, scope.y + scope.height * 0.5f - c * fWindow * scope.height * 0.36f));
    }

    ref_builder.PushClip(scope);
    ref_builder.AddPolyline(ghost, plUiTheme::Fade(T.m_TextFaint, 0.8f), 1.5f);
    ref_builder.AddPolyline(trace, plUiTheme::Fade(T.m_Accent, 0.16f), 9.0f);
    ref_builder.AddPolyline(trace, T.m_AccentInk, 2.0f);
    ref_builder.PopClip();
  }

  /// A row of animated level bars along the bottom of the panel, tinted toward the accent as they rise.
  void AddSpectrumBars(plUiDrawBuilder& ref_builder, const plUiTheme& T, const plUiRect& panel, float fTime)
  {
    constexpr std::uint32_t uiBars = 36;
    const float fBarsX = panel.x + 22.0f;
    const float fBarsW = panel.width - 44.0f;
    const float fBarsBottom = panel.y + panel.height - 24.0f;
    const float fPitch = fBarsW / uiBars;
    for (std::uint32_t i = 0; i < uiBars; ++i)
    {
      const float fFalloff = 1.0f - 0.55f * static_cast<float>(i) / uiBars;
      const float fBarLevel = fFalloff * (0.18f + 0.82f * plUiMath::Abs(ShowcaseAssets::Sin(i * 0.71f + fTime * 1.3f) * ShowcaseAssets::Cos(i * 0.23f - fTime * 0.7f)));
      const float h = 4.0f + fBarLevel * 58.0f;
      ref_builder.AddRect(plUiRect(fBarsX + i * fPitch, fBarsBottom - h, fPitch - 4.0f, h), plUiTheme::Mix(T.m_LineStrong, T.m_Accent, fBarLevel * 1.25f), plUiVec4(2.0f, 2.0f, 0.0f, 0.0f));
    }
  }

  /// Records the static chrome of the "Scope" panel (shadow, card, logo, title, scope frame and grid).
  void BuildPanelStaticCanvas(const ShowcaseApp& app, const plUiTheme& T, plUiDrawOutput& out_draw)
  {
    const float fCanvasW = kPanelCanvasW;
    const float fCanvasH = kPanelCanvasH;

    plUiDrawBuilder pb;
    pb.Begin(out_draw, plUiRectU32(0, 0, static_cast<std::uint32_t>(fCanvasW), static_cast<std::uint32_t>(fCanvasH)));
    pb.SetGeometryFeather(1.0f);

    const plUiRect panel(40.0f, 30.0f, fCanvasW - 80.0f, fCanvasH - 90.0f);
    pb.AddShadow(panel, plUiTheme::Fade(T.m_Shadow, 0.9f), 38.0f, plUiVec2(0.0f, 26.0f), plUiTheme::Slant(22.0f));
    pb.AddRect(panel, T.m_Raised, plUiTheme::Slant(22.0f));
    pb.AddRectOutline(panel, T.m_LineStrong, 1.0f, plUiTheme::Slant(22.0f));

    ShowcaseAssets::DrawLogo(pb, plUiRect(panel.x + 20.0f, panel.y + 13.0f, 28.0f, 28.0f), T.m_Text, T.m_Accent, T.m_TextDim);
    pb.AddText(app.m_Semi.m_Font, app.m_Semi.m_uiTextureId, plUiRect(panel.x + 50.0f, panel.y + 14.0f, 200.0f, 26.0f), "Scope",
      {.m_fFontSize = 15.0f, .m_Color = T.m_Text, .m_VAlign = plUiTextVAlign::Center});

    const plUiRect scope(panel.x + 22.0f, panel.y + 54.0f, panel.width - 44.0f, 206.0f);
    pb.AddRect(scope, T.m_Field, plUiTheme::Slant(12.0f));
    pb.AddRectOutline(scope, T.m_Line, 1.0f, plUiTheme::Slant(12.0f));
    AddScopeGrid(pb, T, scope);
  }

  /// Records the animated parts of the "Scope" panel (dB readout, traces and spectrum bars) using a reused builder.
  void BuildPanelDynamicCanvas(const ShowcaseApp& app, const plUiTheme& T, plUiDrawBuilder& ref_builder, plUiDrawOutput& out_draw)
  {
    const float fCanvasW = kPanelCanvasW;
    const float fCanvasH = kPanelCanvasH;

    ref_builder.Begin(out_draw, plUiRectU32(0, 0, static_cast<std::uint32_t>(fCanvasW), static_cast<std::uint32_t>(fCanvasH)));
    ref_builder.SetGeometryFeather(1.0f);

    const plUiRect panel(40.0f, 30.0f, fCanvasW - 80.0f, fCanvasH - 90.0f);
    const float fLevel = -12.4f + 3.2f * ShowcaseAssets::Sin(app.m_fTime * 1.7f);
    plUiString s;
    s = plUiString8::Format("{:.1f} dB", fLevel);
    ref_builder.AddText(app.m_Mono.m_Font, app.m_Mono.m_uiTextureId, plUiRect(panel.x + panel.width - 162.0f, panel.y + 14.0f, 140.0f, 26.0f), s,
      {.m_fFontSize = 13.0f, .m_Color = T.m_AccentInk, .m_HAlign = plUiTextHAlign::Right, .m_VAlign = plUiTextVAlign::Center});

    const plUiRect scope(panel.x + 22.0f, panel.y + 54.0f, panel.width - 44.0f, 206.0f);
    AddScopeTraces(ref_builder, T, scope, app.m_fTime);
    AddSpectrumBars(ref_builder, T, panel, app.m_fTime);
  }

  /// Combines the cached static panel geometry and the per-frame animated geometry into one draw output.
  void SpliceDrawOutputs(const plUiDrawOutput& a, const plUiDrawOutput& b, plUiDrawOutput& out_combined)
  {
    out_combined.Clear();
    const std::uint32_t uiVertOffset = static_cast<std::uint32_t>(a.m_Vertices.size());
    const std::uint32_t uiIndexOffset = static_cast<std::uint32_t>(a.m_Indices.size());

    out_combined.m_Vertices.reserve(a.m_Vertices.size() + b.m_Vertices.size());
    out_combined.m_Vertices.insert(out_combined.m_Vertices.end(), a.m_Vertices.begin(), a.m_Vertices.end());
    out_combined.m_Vertices.insert(out_combined.m_Vertices.end(), b.m_Vertices.begin(), b.m_Vertices.end());

    out_combined.m_Indices.resize(a.m_Indices.size() + b.m_Indices.size());
    if (!a.m_Indices.empty())
      std::copy_n(a.m_Indices.data(), a.m_Indices.size(), out_combined.m_Indices.data());
    std::uint32_t* pDst = out_combined.m_Indices.data() + uiIndexOffset;
    const std::uint32_t* pSrc = b.m_Indices.data();
    const std::size_t uiBIndices = b.m_Indices.size();
    for (std::size_t i = 0; i < uiBIndices; ++i)
      pDst[i] = pSrc[i] + uiVertOffset;

    out_combined.m_Batches.reserve(a.m_Batches.size() + b.m_Batches.size());
    out_combined.m_Batches.insert(out_combined.m_Batches.end(), a.m_Batches.begin(), a.m_Batches.end());
    for (plUiDrawBatch batch : b.m_Batches)
    {
      batch.m_uiFirstIndex += uiIndexOffset;
      if (!out_combined.m_Batches.empty())
      {
        plUiDrawBatch& prev = out_combined.m_Batches.back();
        if (prev.m_uiTextureId == batch.m_uiTextureId && prev.m_bSdfText == batch.m_bSdfText && prev.m_ScissorRect == batch.m_ScissorRect &&
            prev.m_uiFirstIndex + prev.m_uiIndexCount == batch.m_uiFirstIndex)
        {
          prev.m_uiIndexCount += batch.m_uiIndexCount;
          continue;
        }
      }
      out_combined.m_Batches.push_back(batch);
    }
  }

  /// Records a grid of short line segments that fade out with distance from the canvas centre.
  void BuildFloorCanvas(const plUiTheme& T, plUiDrawOutput& out_draw)
  {
    const float fCanvasW = kFloorCanvasW;
    const float fCanvasH = kFloorCanvasH;
    const float fCell = kFloorCellSize;

    plUiDrawBuilder fb;
    fb.Begin(out_draw, plUiRectU32(0, 0, static_cast<std::uint32_t>(fCanvasW), static_cast<std::uint32_t>(fCanvasH)));
    fb.SetGeometryFeather(1.25f);

    const plUiVec2 vCenter(fCanvasW * 0.5f, fCanvasH * 0.5f);
    const float fReach = fCanvasH * 0.54f;
    const float fStrength = T.m_bLight ? 0.16f : 0.20f;

    auto addSegment = [&](const plUiVec2& a, const plUiVec2& b)
    {
      const float fDist = ((a + b) * 0.5f - vCenter).GetLength();
      const float fWeight = ShowcaseAssets::Saturate(1.0f - fDist / fReach);
      if (fWeight <= 0.01f)
        return;

      const plUiVec2 line[2] = {a, b};
      fb.AddPolyline(std::span(line), plUiTheme::Fade(T.m_Text, fStrength * fWeight * fWeight), 1.5f);
    };

    for (float x = 0.0f; x <= fCanvasW; x += fCell)
    {
      for (float y = 0.0f; y < fCanvasH; y += fCell)
        addSegment(plUiVec2(x, y), plUiVec2(x, y + fCell));
    }
    for (float y = 0.0f; y <= fCanvasH; y += fCell)
    {
      for (float x = 0.0f; x < fCanvasW; x += fCell)
        addSegment(plUiVec2(x, y), plUiVec2(x + fCell, y));
    }
  }
} // namespace

void StageView::Draw(const plUiRect& area, float fDeltaSeconds)
{
  const float x = ShowcaseLayout::kPageMargin;

  DrawStageHeadline(x, area.y);
  DrawStageStats(x, area.y + area.height - 44.0f);
  UpdateStageCanvases(area, fDeltaSeconds);

  m_Ui.Label(plUiFontSlot::Body, plUiRect(area.x + area.width - ShowcaseLayout::kPageMargin - 420.0f, area.y + 28.0f, 420.0f, 20.0f),
    "This panel is a second canvas in 3D. It leans toward the pointer.", 12.5f, m_Ui.GetTheme().m_TextFaint, plUiTextHAlign::Right);
}

void StageView::DrawStageHeadline(float fX, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();

  // Display type has a little side bearing, so it is nudged left to align optically with the body text.
  m_Ui.Label(plUiFontSlot::Display, plUiRect(fX - 3.0f, fTop + 64.0f, 520.0f, 76.0f), "NATIVE UI,", 72.0f, T.m_Text);
  m_Ui.Label(plUiFontSlot::Display, plUiRect(fX - 3.0f, fTop + 136.0f, 520.0f, 76.0f), "ON THE GPU.", 72.0f, T.m_AccentInk);

  char szIntro[256];
  const plUiStringView sIntro = plUiString8::FormatTo(szIntro,
    "Plasma UI draws rounded boxes, vector paths and text as signed distance fields, in one {} pass. "
    "For desktop apps, tools and games, with swappable renderer, platform and font modules.", ShowcasePlatform::kGraphicsApi);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(fX, fTop + 240.0f, kTextColumnWidth, 100.0f), sIntro,
    15.0f, T.m_TextDim, plUiTextHAlign::Left, plUiTextVAlign::Top, true);

  if (m_Ui.Button(m_Ui.GetId("stage.specimen"), plUiRect(fX, fTop + 344.0f, 196.0f, 40.0f), "See the type specimen", {.m_Style = plUiButtonStyle::Primary}))
    m_Showcase.SelectTab(TabType);
  if (m_Ui.Button(m_Ui.GetId("stage.motion"), plUiRect(fX + 208.0f, fTop + 344.0f, 150.0f, 40.0f), m_Showcase.m_bMotion ? "Pause motion" : "Resume motion"))
    m_Showcase.m_bMotion = !m_Showcase.m_bMotion;
}

void StageView::DrawStageStats(float fX, float fBottom)
{
  const plUiTheme& T = m_Ui.GetTheme();

  char szBuild[32], szBatches[24], szVertices[24], szTarget[48];
  const plUiStringView kValues[4] = {
    plUiString8::FormatTo(szBuild, "{:.2f} ms", m_Showcase.m_fBuildMs),
    plUiString8::FormatTo(szBatches, "{}", m_Showcase.m_uiBatches),
    plUiString8::FormatTo(szVertices, "{}", m_Showcase.m_uiVertices),
    plUiString8::FormatTo(szTarget, "{} \xC3\x97 {} sRGB", m_Showcase.m_Size.width, m_Showcase.m_Size.height),
  };

  const char* kLabels[4] = {"Building and submitting this frame", "Draw batches", "Vertices", "Render target"};

  // Label on the left, value right-aligned, a hairline above every row and below the last.
  const float fListY = fBottom - 4.0f * kStatRowHeight;
  for (std::uint32_t i = 0; i < 4; ++i)
  {
    const float y = fListY + i * kStatRowHeight;
    m_Ui.HLine(fX, y, kTextColumnWidth, T.m_Line);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(fX, y, 300.0f, kStatRowHeight), kLabels[i], 13.0f, T.m_TextDim);
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fX, y, kTextColumnWidth, kStatRowHeight), kValues[i], 13.0f, T.m_Text, plUiTextHAlign::Right);
  }
  m_Ui.HLine(fX, fListY + 4.0f * kStatRowHeight, kTextColumnWidth, T.m_Line);
}

void StageView::UpdateStageCanvases(const plUiRect& area, float fDeltaSeconds)
{
  const plUiTheme& T = m_Ui.GetTheme();

  if (m_uiFloorThemeRevision != m_Showcase.m_uiThemeRevision)
  {
    BuildFloorCanvas(T, m_FloorDraw);
    m_uiFloorThemeRevision = m_Showcase.m_uiThemeRevision;
  }

  const float fDpi = m_Showcase.m_Input.m_fDpiScale;
  const std::uint32_t uiSemiAtlas = m_Showcase.m_Semi.m_Font.GetAtlasVersion();
  const std::uint64_t uiSemiTex = m_Showcase.m_Semi.m_uiTextureId;
  const bool bStaticDirty = m_uiPanelStaticTheme != m_Showcase.m_uiThemeRevision || m_fPanelStaticDpi != fDpi ||
    m_uiPanelSemiAtlasVersion != uiSemiAtlas || m_uiPanelSemiTextureId != uiSemiTex;
  if (bStaticDirty)
  {
    BuildPanelStaticCanvas(m_Showcase, T, m_PanelStaticDraw);
    m_uiPanelStaticTheme = m_Showcase.m_uiThemeRevision;
    m_fPanelStaticDpi = fDpi;
    m_uiPanelSemiAtlasVersion = uiSemiAtlas;
    m_uiPanelSemiTextureId = uiSemiTex;
  }

  const std::uint32_t uiMonoAtlas = m_Showcase.m_Mono.m_Font.GetAtlasVersion();
  const std::uint64_t uiMonoTex = m_Showcase.m_Mono.m_uiTextureId;
  const bool bDynamicDirty = bStaticDirty || m_uiPanelDynamicTheme != m_Showcase.m_uiThemeRevision || m_fPanelDynamicDpi != fDpi ||
    m_uiPanelMonoAtlasVersion != uiMonoAtlas || m_uiPanelMonoTextureId != uiMonoTex || m_fPanelDrawTime != m_Showcase.m_fTime;
  if (bDynamicDirty)
  {
    BuildPanelDynamicCanvas(m_Showcase, T, m_PanelDynamicBuilder, m_PanelDynamicDraw);
    SpliceDrawOutputs(m_PanelStaticDraw, m_PanelDynamicDraw, m_PanelDraw);
    m_uiPanelDynamicTheme = m_Showcase.m_uiThemeRevision;
    m_fPanelDynamicDpi = fDpi;
    m_uiPanelMonoAtlasVersion = uiMonoAtlas;
    m_uiPanelMonoTextureId = uiMonoTex;
    m_fPanelDrawTime = m_Showcase.m_fTime;
  }

  // Ease the tilt toward the pointer while it is over the view, and back to rest when it leaves.
  const float fSceneLeft = area.x + ShowcaseLayout::kPageMargin + kTextColumnWidth + kSceneGap;
  const float fSceneRight = area.x + area.width - ShowcaseLayout::kPageMargin;
  const float fScale = plUiMath::Clamp(plUiMath::Min((fSceneRight - fSceneLeft) / kSceneRefWidth, area.height / kSceneRefHeight), 1.0f, kSceneMaxScale);
  const plUiVec2 vPanelCenter((fSceneLeft + fSceneRight) * 0.5f, area.y + area.height * 0.5f - 6.0f);
  plUiVec2 vTarget = plUiVec2::MakeZero();
  if (plUiContext::Hit(area, m_Showcase.m_Input.m_vMousePos))
  {
    vTarget.x = plUiMath::Clamp((m_Showcase.m_Input.m_vMousePos.x - vPanelCenter.x) / (520.0f * fScale), -1.0f, 1.0f);
    vTarget.y = plUiMath::Clamp((m_Showcase.m_Input.m_vMousePos.y - vPanelCenter.y) / (360.0f * fScale), -1.0f, 1.0f);
  }
  m_vTilt += (vTarget - m_vTilt) * ShowcaseAssets::Saturate(fDeltaSeconds * 6.0f);

  // A slow idle sway keeps the panel alive when the pointer is still.
  const float fYaw = 0.31f - 0.20f * m_vTilt.x + 0.025f * ShowcaseAssets::Sin(m_Showcase.m_fTime * 0.6f);
  const float fPitch = -0.10f + 0.13f * m_vTilt.y + 0.015f * ShowcaseAssets::Sin(m_Showcase.m_fTime * 0.45f + 1.0f);

  // Canvas pixels map to world units at the focal distance, so the panel reads at roughly its native size.
  const float fDepth = kFocalLengthPx * kPanelDepthScale;
  const plUiVec3 vOffset(vPanelCenter.x - (area.x + area.width * 0.5f), vPanelCenter.y - (area.y + area.height * 0.5f), 0.0f);

  m_PanelView = plUiViewParams();
  m_PanelView.m_Viewport = area;
  m_PanelView.m_TargetSize = m_Showcase.m_Size;
  m_PanelView.m_bWorldSpace = true;
  m_PanelView.m_ViewProjection = ShowcaseAssets::MakePanelProjection(kFocalLengthPx, area.width, area.height);
  m_PanelView.m_CanvasToWorld =
    plUiMat4::MakeTranslation(plUiVec3(vOffset.x * kPanelDepthScale, vOffset.y * kPanelDepthScale, fDepth)) *
    plUiMat4::MakeRotationX(fPitch) *
    plUiMat4::MakeRotationY(fYaw) *
    plUiMat4::MakeScaling(plUiVec3(fScale, fScale, 1.0f)) *
    plUiMat4::MakeTranslation(plUiVec3(-kPanelCanvasW * 0.5f, -kPanelCanvasH * 0.5f, 0.0f));

  // The floor lies almost flat, a little below and behind the panel.
  m_FloorView = m_PanelView;
  m_FloorView.m_CanvasToWorld =
    plUiMat4::MakeTranslation(plUiVec3(vOffset.x * kPanelDepthScale, vOffset.y * kPanelDepthScale + 250.0f * fScale, fDepth + 60.0f * fScale)) *
    plUiMat4::MakeRotationX(plUiMath::DegToRad(kFloorTiltDegrees)) *
    plUiMat4::MakeScaling(plUiVec3(fScale, fScale, 1.0f)) *
    plUiMat4::MakeTranslation(plUiVec3(-kFloorCanvasW * 0.5f, -kFloorCanvasH * 0.5f, 0.0f));

  m_bHasWorldCanvases = true;
}

void StageView::SubmitWorldCanvases(plUiSwapChainBackend& ref_backend, const plUiViewParams& screenView)
{
  if (!m_bHasWorldCanvases)
    return;

  m_Showcase.m_uiBatches += m_FloorDraw.m_Batches.size() + m_PanelDraw.m_Batches.size();
  m_Showcase.m_uiVertices += m_FloorDraw.m_Vertices.size() + m_PanelDraw.m_Vertices.size();

  // The page places the canvases in logical pixels; the render target is in physical pixels.
  const float fScale = m_Showcase.m_Input.m_fDpiScale;
  auto scaleRect = [fScale](const plUiRect& rect) { return plUiRect(rect.x * fScale, rect.y * fScale, rect.width * fScale, rect.height * fScale); };

  plUiViewParams floorView = m_FloorView;
  floorView.m_Viewport = scaleRect(m_FloorView.m_Viewport);
  floorView.m_TargetSize = screenView.m_TargetSize;

  plUiViewParams panelView = m_PanelView;
  panelView.m_Viewport = scaleRect(m_PanelView.m_Viewport);
  panelView.m_TargetSize = screenView.m_TargetSize;

  ref_backend.SubmitCanvas(m_FloorDraw, floorView);
  ref_backend.SubmitCanvas(m_PanelDraw, panelView);
}
