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

struct plUiTangent
{
  float m_fWeight = 1.f / 3; ///< Fraction of the neighbouring time interval, constrained to [0.08, 0.49].
  float m_fSlope = 0;        ///< Value units per second.
  bool operator==(const plUiTangent&) const = default;
};

struct plUiKeyframe
{
  float m_fTime;
  float m_fValue;
  plUiTangent m_In = {}, m_Out = {};
  bool m_bSmooth = false;
  bool operator==(const plUiKeyframe&) const = default;
};

enum class plUiLane
{
  Keys,
  Curve,
  Clips,
  Waveform
};

/// Sorted, non-overlapping intervals. Optional peaks are normalized absolute amplitudes
/// sampled uniformly from source time zero at m_fSecondsPerPeak.
struct plUiTimelineClip
{
  plUiStringView m_sLabel;
  float m_fStart, m_fEnd;
  plUiSpan<const float> m_Peaks = {};
  float m_fSecondsPerPeak = 0;
  float m_fSourceOffset = 0;
};

/// Keep keys sorted by time in [0, duration]. Dragging preserves their order.
struct PLUI_WIDGETS_API plUiTimelineTrack
{
  plUiStringView m_sName;
  plUiColor8 m_Color;
  plUiSpan<plUiKeyframe> m_Keys;
  plUiLane m_Lane = plUiLane::Keys;
  plUiSpan<plUiTimelineClip> m_Clips = {};
  float m_fMin = 0, m_fMax = 1; ///< Curve range
  bool m_bBezier = false;

  /// Data-space control point. Side -1 needs a predecessor, +1 a successor.
  plUiVec2 Control(std::uint32_t index, int side) const;
  /// Linear by default. Both modes hold endpoint values outside the keyed interval.
  float Evaluate(float fTime) const;
};

struct plUiTimelineState
{
  float m_fTime = 0;
  std::uint32_t m_uiTrack = plUiInvalidIndex;
  std::uint32_t m_uiKey = plUiInvalidIndex;

  std::uint32_t m_uiClip = plUiInvalidIndex;
  float m_fZoom = 1, m_fStart = 0;
  int m_iTangent = 0; ///< -1 incoming, 0 key, +1 outgoing
  bool IsEditing() const { return m_uiOwner != 0; }

private:
  friend class plUiTimeline;
  plUiId m_uiOwner = 0;
  plUiVec2 m_vPress = plUiVec2::MakeZero();
  plUiKeyframe m_BeforeKey = {};
  plUiTimelineClip m_BeforeClip = {};
  int m_iEdge = 0;
  plUiVec2 m_vBeforeControl = plUiVec2::MakeZero();
  float m_fBeforeTime = 0;
  float m_fPressStart = 0;
  bool m_bMoving = false;
};

struct plUiTimelineResult
{
  bool m_bScrubbed = false;
  bool m_bMovedKey = false;
  bool m_bViewChanged = false;
  bool m_bMovedClip = false;
  bool m_bCommitted = false; ///< Once per completed edit. Selection identifies the changed item.
  plUiKeyframe m_PreviousKey = {};
  plUiTimelineClip m_PreviousClip = {};
  bool m_bAddKey = false, m_bDeleteKey = false; ///< Requests for the owner of the key storage.
};

class PLUI_WIDGETS_API plUiTimeline
{
public:
  static plUiTimelineResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTimelineState& ref_state,
    plUiSpan<const plUiTimelineTrack> tracks, float fDuration, float fSnap = 0, std::uint32_t uiCurveOnly = plUiInvalidIndex);
};
