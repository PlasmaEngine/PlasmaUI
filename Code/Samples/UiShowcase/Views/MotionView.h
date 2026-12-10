// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Drawing/UiDrawList.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Motion: a transport bar, an editable cubic-bezier easing curve, an audio waveform and a multi-track timeline.
/// The curve, waveform and timeline are recorded into a plUiDrawListWriter in local coordinates and replayed
/// at their screen rect, which is how a tool would build UI that it caches or sends elsewhere.
class MotionView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void Draw(const plUiRect& area);

  // Page state
  bool m_bPlaying = true;
  bool m_bLoop = true;
  float m_fPlayhead = 3.42f;
  plUiVec2 m_vEaseP1 = plUiVec2(0.30f, 0.0f);
  plUiVec2 m_vEaseP2 = plUiVec2(0.20f, 1.0f);

  // Cached draw lists and waveform heights for the Motion view, rebuilt only when their inputs change.
  plUiDrawListWriter m_MotionCurveList;
  std::uint32_t m_uiMotionCurveTheme = 0;
  plUiVec2 m_vMotionCurveSize = plUiVec2::MakeZero();
  plUiVec2 m_vMotionCurveP1 = plUiVec2(-1.0f, -1.0f);
  plUiVec2 m_vMotionCurveP2 = plUiVec2(-1.0f, -1.0f);

  plUiDrawListWriter m_MotionWaveBgList;
  plUiDrawListWriter m_MotionWaveLabelsList;
  std::uint32_t m_uiMotionWaveTheme = 0;
  plUiVec2 m_vMotionWaveSize = plUiVec2::MakeZero();
  plUiArray<float> m_MotionWaveHeights;
  float m_fMotionWaveHeightsH = -1.0f;
  std::uint32_t m_uiMotionWaveHeightCols = 0;

  plUiDrawListWriter m_MotionTimelineList;
  std::uint32_t m_uiMotionTimelineTheme = 0;
  plUiVec2 m_vMotionTimelineSize = plUiVec2::MakeZero();
  std::uint32_t m_uiMotionTimelineWaveCols = 0;
  std::uint32_t m_uiMotionTimelineClipMask = 0xFFFFFFFFu;

private:
  void DrawTransport(float fX, float fRight, float fTop, float fEased);
  void UpdateEaseHandles(const plUiRect& curve);
  void DrawEasingCurve(const plUiRect& curve, float fPhase, float fEased);
  void DrawWaveform(const plUiRect& wave, std::uint32_t uiColumns);
  void DrawTimeline(const plUiRect& timeline, std::uint32_t uiWaveColumns);
};
