// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiContext.h>

/// Uniformly spaced samples. Series share a time range, but may have different resolutions.
struct plUiChartSeries
{
  plUiStringView m_sName;
  plUiColor8 m_Color;
  plUiSpan<const float> m_Values;
};

struct plUiChartOptions
{
  float m_fMin = 0;
  float m_fMax = 1;
  plUiStringView m_sUnit;
};

/// Multi-series plot with a draggable normalized cursor and legend at the cursor.
class PLUI_WIDGETS_API plUiChart
{
public:
  static bool Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, float& ref_fCursor,
    plUiSpan<const plUiChartSeries> series, const plUiChartOptions& options = {});
};

struct plUiKeyframe
{
  float m_fTime;
  float m_fValue;
};

/// Keep keys sorted by time in [0, duration]. Dragging preserves their order.
struct PLUI_WIDGETS_API plUiTimelineTrack
{
  plUiStringView m_sName;
  plUiColor8 m_Color;
  plUiSpan<plUiKeyframe> m_Keys;

  /// Piecewise linear, holding the first and last values outside the keyed interval.
  float Evaluate(float fTime) const;
};

struct plUiTimelineState
{
  float m_fTime = 0;
  std::uint32_t m_uiTrack = plUiInvalidIndex;
  std::uint32_t m_uiKey = plUiInvalidIndex;

private:
  friend class plUiTimeline;
  float m_fPressX = 0;
  float m_fPressTime = 0;
  bool m_bMoving = false;
};

struct plUiTimelineResult
{
  bool m_bScrubbed = false;
  bool m_bMovedKey = false;
};

class PLUI_WIDGETS_API plUiTimeline
{
public:
  static plUiTimelineResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTimelineState& ref_state,
    plUiSpan<const plUiTimelineTrack> tracks, float fDuration, float fSnap = 0);
};
