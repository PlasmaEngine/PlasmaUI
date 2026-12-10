// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Rendering/UiRenderBackend.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Surface: an SDF shape with live radius/border/shadow controls on the left; on the right a colour field that
/// drives a CPU-shaded sphere texture, SVG path glyphs, linear-light gradients and an exact 16-step sRGB ramp.
class SurfaceView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void VerifyRamp(const plUiReadbackImage& img) const;
  /// Creates the colour field and sphere textures. False if the backend could not.
  bool Initialize(plUiDrawBackend& ref_backend);
  void Draw(const plUiRect& area);

  plUiTextureId m_FieldTex = plUiInvalidTextureId;
  plUiTextureId m_SphereTex = plUiInvalidTextureId;
  plUiArray<std::uint8_t> m_SpherePixels;
  // Page state
  float m_fRadius = 44.0f;
  float m_fBorder = 2.0f;
  float m_fShadow = 30.0f;
  bool m_bSlantOnly = true;
  plUiVec2 m_vPick = plUiVec2(0.907f, 0.385f);
  bool m_bSphereDirty = true;
  plUiRect m_RampRect = plUiRect(0, 0, 0, 0);

private:
  void DrawShapeWell(const plUiRect& well);
  void DrawShapeControls(float fX, float fTop, float fWidth);
  void DrawAccentPresets(float fX, float fTop, float fWidth);
  void DrawColorPicker(const plUiRect& column, float fTop);
  void DrawVectorGlyphs(const plUiRect& column, float fTop);
  void DrawGradients(const plUiRect& column, float fTop);
  void DrawGreyRamp(const plUiRect& column, float fTop);
  void DrawRouteStrip(const plUiRect& column, float fTop);
};
