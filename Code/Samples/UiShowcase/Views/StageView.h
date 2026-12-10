// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Rendering/UiRenderBackend.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Stage: a headline, live frame statistics, and two extra canvases drawn in 3D world space -
/// a "Scope" panel that leans toward the pointer and a fading grid floor below it.
class StageView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void Draw(const plUiRect& area, float fDeltaSeconds);
  /// Called by the app after the main canvas: draws the floor and the panel when this frame laid them out.
  void SubmitWorldCanvases(plUiSwapChainBackend& ref_backend, const plUiViewParams& screenView);

  // Page state
  plUiVec2 m_vTilt = plUiVec2::MakeZero();
  // Cached world-space canvases of the Stage view (floor grid and tilted panel), drawn after the main canvas.
  plUiDrawOutput m_FloorDraw;
  std::uint32_t m_uiFloorThemeRevision = 0;
  plUiDrawOutput m_PanelStaticDraw;
  plUiDrawOutput m_PanelDynamicDraw;
  plUiDrawBuilder m_PanelDynamicBuilder;
  plUiDrawOutput m_PanelDraw;
  std::uint32_t m_uiPanelStaticTheme = 0;
  float m_fPanelStaticDpi = 0.0f;
  std::uint32_t m_uiPanelSemiAtlasVersion = 0;
  std::uint64_t m_uiPanelSemiTextureId = 0;
  std::uint32_t m_uiPanelDynamicTheme = 0;
  float m_fPanelDynamicDpi = 0.0f;
  std::uint32_t m_uiPanelMonoAtlasVersion = 0;
  std::uint64_t m_uiPanelMonoTextureId = 0;
  float m_fPanelDrawTime = -1.0f;
  plUiViewParams m_FloorView;
  plUiViewParams m_PanelView;
  bool m_bHasWorldCanvases = false;

private:
  void DrawStageHeadline(float fX, float fTop);
  void DrawStageStats(float fX, float fBottom);
  void UpdateStageCanvases(const plUiRect& area, float fDeltaSeconds);
};
