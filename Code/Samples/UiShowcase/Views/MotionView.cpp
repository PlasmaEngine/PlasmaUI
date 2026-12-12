// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawList.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// Motion: a transport bar, an editable cubic-bezier easing curve, an audio waveform and a multi-track timeline.
// The curve, waveform and timeline are recorded into a plUiDrawListWriter in local coordinates and replayed
// at their screen rect, which is how a tool would build UI that it caches or sends elsewhere.

namespace
{
  constexpr float kTransportHeight = 36.0f;
  constexpr float kPanelGap = 24.0f;
  constexpr float kHandleHitRadius = 12.0f;

  // Easing curve panel
  constexpr float kCurvePanelW = 300.0f;
  constexpr float kCurvePanelH = 262.0f;
  constexpr std::uint32_t kCurveSegments = 56;

  // Waveform panel
  constexpr float kWaveInset = 16.0f;
  constexpr float kWaveColumnPitch = 4.0f;

  // Timeline
  constexpr std::uint32_t kTrackCount = 5;
  constexpr float kTrackHeaderW = 132.0f;
  constexpr float kRulerH = 28.0f;
  constexpr std::uint32_t kTicksPerSecond = 4;

  struct TimelineClip
  {
    std::uint32_t m_uiTrack;
    float m_fStart;
    float m_fEnd;
    const char* m_szLabel; ///< nullptr draws a mini waveform instead of a label
  };

  struct TimelineKey
  {
    std::uint32_t m_uiTrack;
    float m_fTime;
  };

  constexpr const char* kTrackNames[kTrackCount] = {"Camera", "Light rig", "Title card", "Audio bed", "Events"};
  constexpr TimelineClip kClips[5] = {
    {0, 0.4f, 3.6f, "Dolly in"},
    {0, 4.2f, 7.4f, "Orbit"},
    {1, 1.0f, 6.0f, "Sunrise"},
    {2, 2.4f, 4.4f, "Fade up"},
    {3, 0.0f, 8.0f, nullptr},
  };
  constexpr TimelineKey kKeys[12] = {
    {0, 0.4f}, {0, 2.0f}, {0, 3.6f}, {0, 4.2f}, {0, 7.4f}, {1, 1.0f}, {1, 3.5f}, {1, 6.0f}, {4, 0.8f}, {4, 2.4f}, {4, 5.2f}, {4, 6.8f}};
  constexpr std::uint32_t kEventTrack = 4; ///< keys on this track are drawn larger

  /// Maps normalized curve space (0..1, y up) to pixels inside the curve panel (y down).
  struct EasePlot
  {
    plUiRect m_Plot = plUiRect(34.0f, 22.0f, 232.0f, 184.0f);

    plUiVec2 ToLocal(const plUiVec2& p) const { return plUiVec2(m_Plot.x + p.x * m_Plot.width, m_Plot.y + (1.0f - p.y) * m_Plot.height); }
  };

  /// Timeline geometry in the timeline's local coordinates: a header column of track names, a ruler row, and
  /// a lane where time maps linearly to x.
  struct TimelineLayout
  {
    float m_fTrackH = 0.0f;
    plUiRect m_Lane;

    explicit TimelineLayout(const plUiRect& timeline)
      : m_fTrackH(plUiMath::Floor((timeline.height - kRulerH) / kTrackCount))
      , m_Lane(kTrackHeaderW, 0.0f, timeline.width - kTrackHeaderW - 16.0f, timeline.height)
    {
    }

    float TimeToX(float fTime) const { return m_Lane.x + fTime / ShowcaseAssets::kTimelineDuration * m_Lane.width; }
    float TrackY(std::uint32_t uiTrack) const { return kRulerH + uiTrack * m_fTrackH; }
  };

  plUiRect HandleRect(const plUiVec2& vCenter, float fRadius)
  {
    return plUiRect(vCenter.x - fRadius, vCenter.y - fRadius, fRadius * 2.0f, fRadius * 2.0f);
  }

  /// Second ticks get a label and a grid line down through the tracks; quarter-second ticks are short.
  void AddTimelineRuler(plUiDrawListWriter& ref_drawList, const plUiTheme& T, const TimelineLayout& layout, float fHeight)
  {
    const std::uint32_t uiTickCount = static_cast<std::uint32_t>(ShowcaseAssets::kTimelineDuration) * kTicksPerSecond;
    for (std::uint32_t i = 0; i <= uiTickCount; ++i)
    {
      const float fTickX = layout.TimeToX(i * 0.25f);
      const bool bSecond = (i % kTicksPerSecond) == 0;
      ref_drawList.AddLine(plUiVec2(fTickX, bSecond ? kRulerH - 12.0f : kRulerH - 6.0f), plUiVec2(fTickX, kRulerH), bSecond ? T.m_TextFaint : T.m_LineStrong, 1.0f);
      if (bSecond && i < uiTickCount)
      {
        ref_drawList.AddLine(plUiVec2(fTickX, kRulerH), plUiVec2(fTickX, fHeight), T.m_Line, 1.0f);
        char szSec[16];
        ref_drawList.AddText(plUiRect(fTickX + 5.0f, 2.0f, 40.0f, 16.0f), plUiString8::FormatTo(szSec, "{}s", i / kTicksPerSecond), T.m_TextFaint, 11.0f, plUiTextHAlign::Left, plUiTextVAlign::Center, true);
      }
    }
  }

  void AddTimelineTracks(plUiDrawListWriter& ref_drawList, const plUiTheme& T, const TimelineLayout& layout, float fWidth)
  {
    for (std::uint32_t i = 0; i < kTrackCount; ++i)
    {
      const float fTrackY = layout.TrackY(i);
      ref_drawList.AddLine(plUiVec2(0.0f, fTrackY), plUiVec2(fWidth, fTrackY), T.m_Line, 1.0f);
      ref_drawList.AddText(plUiRect(16.0f, fTrackY, kTrackHeaderW - 20.0f, layout.m_fTrackH), kTrackNames[i], T.m_TextDim, 13.0f, plUiTextHAlign::Left, plUiTextVAlign::Center);
    }
  }

  /// A bitmask of which timeline clips currently sit under the playhead.
  std::uint32_t ComputeActiveClipMask(float fPlayhead)
  {
    std::uint32_t uiMask = 0;
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(kClips); ++i)
    {
      if (fPlayhead >= kClips[i].m_fStart && fPlayhead <= kClips[i].m_fEnd)
        uiMask |= (1u << i);
    }
    return uiMask;
  }

  /// A clip under the playhead is tinted toward the accent. The audio clip shows a miniature of the waveform.
  void AddTimelineClips(plUiDrawListWriter& ref_drawList, const plUiTheme& T, const TimelineLayout& layout, std::uint32_t uiActiveClipMask, std::uint32_t uiWaveColumns)
  {
    const plUiColor8 clipFill = plUiTheme::Mix(T.m_Surface, T.m_Accent, T.m_bLight ? 0.30f : 0.20f);
    const plUiColor8 clipEdge = plUiTheme::Mix(T.m_Surface, T.m_AccentInk, 0.65f);

    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(kClips); ++i)
    {
      const TimelineClip& clip = kClips[i];
      const float fTrackY = layout.TrackY(clip.m_uiTrack);
      const plUiRect r(layout.TimeToX(clip.m_fStart), fTrackY + 8.0f, layout.TimeToX(clip.m_fEnd) - layout.TimeToX(clip.m_fStart), layout.m_fTrackH - 16.0f);
      const bool bUnderPlayhead = (uiActiveClipMask & (1u << i)) != 0;
      ref_drawList.AddRect(r, bUnderPlayhead ? plUiTheme::Mix(clipFill, T.m_Accent, 0.16f) : clipFill, 4.0f);
      ref_drawList.AddRectOutline(r, clipEdge, 1.0f, 4.0f);

      if (clip.m_szLabel != nullptr)
      {
        ref_drawList.AddText(plUiRect(r.x + 14.0f, r.y, r.width - 20.0f, r.height), clip.m_szLabel, T.m_Text, 12.0f, plUiTextHAlign::Left, plUiTextVAlign::Center);
        continue;
      }

      // Resample the full waveform to one zig-zag point every 4 px across the clip.
      plUiSmallArray<plUiVec2, 256> mini;
      const std::uint32_t uiPoints = static_cast<std::uint32_t>(plUiMath::Max(0.0f, r.width / 4.0f));
      for (std::uint32_t p = 0; p < uiPoints; ++p)
      {
        const float a = ShowcaseAssets::WaveAmplitude(p * uiWaveColumns / plUiMath::Max(uiPoints, 1u), uiWaveColumns) * (r.height * 0.5f - 4.0f);
        mini.push_back(plUiVec2(r.x + 4.0f + p * 4.0f, r.y + r.height * 0.5f + ((p & 1) ? a : -a)));
      }
      ref_drawList.AddPolyline(mini, T.m_AccentInk, 1.25f);
    }
  }

  /// Keyframe diamonds are drawn on top of the replayed timeline, each with a surface-coloured halo.
  void AddTimelineKeys(plUiDrawBuilder& ref_builder, const plUiTheme& T, const plUiRect& timeline, const TimelineLayout& layout, float fPlayhead)
  {
    for (const TimelineKey& key : kKeys)
    {
      const plUiVec2 c(timeline.x + layout.TimeToX(key.m_fTime), timeline.y + kRulerH + (key.m_uiTrack + 0.5f) * layout.m_fTrackH);
      const bool bReached = key.m_fTime <= fPlayhead;
      const float r = key.m_uiTrack == kEventTrack ? 7.0f : 5.5f;
      ref_builder.AddPath(ShowcaseAssets::kKeyPath, plUiRect(c.x - r - 2.0f, c.y - r - 2.0f, r * 2.0f + 4.0f, r * 2.0f + 4.0f), T.m_Surface);
      ref_builder.AddPath(ShowcaseAssets::kKeyPath, HandleRect(c, r), bReached ? T.m_Text : T.m_TextFaint);
    }
  }
} // namespace

void MotionView::Draw(const plUiRect& area)
{
  const float x = ShowcaseLayout::kPageMargin;
  const float fRight = area.x + area.width - ShowcaseLayout::kPageMargin;

  // Sample the easing curve once per frame. The transport puck and the curve probe both show this value.
  const float fPhase = m_fPlayhead - plUiMath::Floor(m_fPlayhead);
  const float fEased = ShowcaseAssets::EvaluateEase(m_vEaseP1, m_vEaseP2, fPhase);

  // Row 1: transport. Row 2: curve and waveform side by side. Row 3: the timeline fills the rest.
  const float fTransportY = area.y + 28.0f;
  const plUiRect curve(x, area.y + 86.0f, kCurvePanelW, kCurvePanelH);
  const plUiRect wave(curve.x + curve.width + kPanelGap, curve.y, fRight - curve.x - curve.width - kPanelGap, curve.height);
  const float fTimelineY = curve.y + curve.height + kPanelGap;
  const plUiRect timeline(x, fTimelineY, fRight - x, area.y + area.height - 28.0f - fTimelineY);

  // The timeline's audio clip resamples the same waveform, so both share one column count.
  const std::uint32_t uiWaveColumns = static_cast<std::uint32_t>(plUiMath::Max(0.0f, (wave.width - kWaveInset * 2.0f) / kWaveColumnPitch));

  DrawTransport(x, fRight, fTransportY, fEased);

  UpdateEaseHandles(curve);

  DrawEasingCurve(curve, fPhase, fEased);
  DrawWaveform(wave, uiWaveColumns);
  DrawTimeline(timeline, uiWaveColumns);
}

void MotionView::DrawTransport(float fX, float fRight, float fTop, float fEased)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  if (m_Ui.Button(m_Ui.GetId("motion.play"), plUiRect(fX, fTop, 104.0f, kTransportHeight), m_bPlaying ? "Pause" : "Play",
        {.m_Style = plUiButtonStyle::Primary, .m_sIconPath = m_bPlaying ? plUiStringView() : plUiIcons::kPlay}))
    m_bPlaying = !m_bPlaying;
  m_Ui.Toggle(m_Ui.GetId("motion.loop"), plUiRect(fX + 124.0f, fTop + 8.0f, 80.0f, 20.0f), "Loop", m_bLoop);

  // Playhead time followed by the fixed duration in a smaller size.
  char szTime[24];
  const plUiStringView sTime = plUiString8::FormatTo(szTime, "{:05.2f}", m_fPlayhead);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(fX + 232.0f, fTop, 90.0f, kTransportHeight), sTime, 24.0f, T.m_Text);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(fX + 232.0f + m_Ui.MeasureTextWidth(plUiFontSlot::Mono, sTime, 24.0f) + 10.0f, fTop + 5.0f, 90.0f, 30.0f), "/ 08.00 s", 12.5f, T.m_TextFaint);

  // A puck that travels the rail once per second, positioned by the eased value of the current phase.
  const float fPuckSize = 22.0f;
  const float fRailX = fX + 590.0f;
  const float fRailW = fRight - fRailX - fPuckSize;
  b.AddRect(plUiRect(fRailX, fTop + 17.0f, fRailW + fPuckSize, 2.0f), T.m_Line, 1.0f);
  b.AddRect(plUiRect(fRailX + fEased * fRailW, fTop + 7.0f, fPuckSize, fPuckSize), T.m_Accent, plUiTheme::Slant(9.0f));
  m_Ui.Label(plUiFontSlot::Body, plUiRect(fRailX - 150.0f, fTop, 134.0f, kTransportHeight), "Eased by the curve", 12.5f, T.m_TextFaint, plUiTextHAlign::Right);
}

void MotionView::UpdateEaseHandles(const plUiRect& curve)
{
  const EasePlot plot;
  const plUiVec2 vOrigin(curve.x, curve.y);

  // Each bezier control point is a draggable handle clamped to the unit square.
  for (std::uint32_t i = 0; i < 2; ++i)
  {
    plUiVec2& handle = i == 0 ? m_vEaseP1 : m_vEaseP2;
    const std::uint32_t uiId = i == 0 ? WidgetEaseP1 : WidgetEaseP2;
    if (m_Showcase.m_Input.WasButtonPressed(plUiMouseButton::Left) && m_Ui.IsHot(HandleRect(vOrigin + plot.ToLocal(handle), kHandleHitRadius)))
      m_Ui.BeginDrag(uiId);
    if (m_Ui.IsDragging(uiId))
    {
      handle.x = ShowcaseAssets::Saturate((m_Showcase.m_Input.m_vMousePos.x - curve.x - plot.m_Plot.x) / plot.m_Plot.width);
      handle.y = ShowcaseAssets::Saturate(1.0f - (m_Showcase.m_Input.m_vMousePos.y - curve.y - plot.m_Plot.y) / plot.m_Plot.height);
    }
  }
}

void MotionView::DrawEasingCurve(const plUiRect& curve, float fPhase, float fEased)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const EasePlot plot;
  const plUiRect& p = plot.m_Plot;

  const plUiVec2 vSize(curve.width, curve.height);
  if (m_uiMotionCurveTheme != m_Showcase.m_uiThemeRevision || m_vMotionCurveSize != vSize || m_vMotionCurveP1 != m_vEaseP1 || m_vMotionCurveP2 != m_vEaseP2)
  {
    // Background, quarter grid, the linear diagonal and the two control-point arms.
    m_MotionCurveList.Clear();
    m_MotionCurveList.AddRect(plUiRect(0, 0, curve.width, curve.height), T.m_Surface, 0.0f);
    for (std::uint32_t i = 0; i <= 4; ++i)
    {
      const float t = i / 4.0f;
      m_MotionCurveList.AddLine(plUiVec2(p.x + t * p.width, p.y), plUiVec2(p.x + t * p.width, p.y + p.height), T.m_Line, 1.0f);
      m_MotionCurveList.AddLine(plUiVec2(p.x, p.y + t * p.height), plUiVec2(p.x + p.width, p.y + t * p.height), T.m_Line, 1.0f);
    }
    m_MotionCurveList.AddLine(plot.ToLocal(plUiVec2(0, 0)), plot.ToLocal(plUiVec2(1, 1)), T.m_LineStrong, 1.0f);
    m_MotionCurveList.AddLine(plot.ToLocal(plUiVec2(0, 0)), plot.ToLocal(m_vEaseP1), T.m_TextFaint, 1.25f);
    m_MotionCurveList.AddLine(plot.ToLocal(plUiVec2(1, 1)), plot.ToLocal(m_vEaseP2), T.m_TextFaint, 1.25f);

    // The curve itself: the cubic bezier from (0,0) to (1,1) through P1 and P2.
    plUiSmallArray<plUiVec2, 64> curvePoints;
    for (std::uint32_t i = 0; i <= kCurveSegments; ++i)
    {
      const float t = i / static_cast<float>(kCurveSegments);
      const float u = 1.0f - t;
      const plUiVec2 vPoint = m_vEaseP1 * (3.0f * u * u * t) + m_vEaseP2 * (3.0f * u * t * t) + plUiVec2(1.0f, 1.0f) * (t * t * t);
      curvePoints.push_back(plot.ToLocal(vPoint));
    }
    m_MotionCurveList.AddPolyline(curvePoints, T.m_AccentInk, 2.5f);

    plUiString sBezier;
    sBezier = plUiString8::Format("cubic-bezier({:.2f}, {:.2f}, {:.2f}, {:.2f})", m_vEaseP1.x, m_vEaseP1.y, m_vEaseP2.x, m_vEaseP2.y);
    m_MotionCurveList.AddText(plUiRect(0, curve.height - 40.0f, curve.width, 26.0f), sBezier, T.m_TextDim, 12.0f, plUiTextHAlign::Center, plUiTextVAlign::Center, true);

    m_uiMotionCurveTheme = m_Showcase.m_uiThemeRevision;
    m_vMotionCurveSize = vSize;
    m_vMotionCurveP1 = m_vEaseP1;
    m_vMotionCurveP2 = m_vEaseP2;
  }
  m_Showcase.ReplayDrawList(m_MotionCurveList, curve);

  // Live elements go straight to the builder on top: the probe riding the curve, then the two handles.
  const plUiVec2 vOrigin(curve.x, curve.y);
  b.AddRect(HandleRect(vOrigin + plot.ToLocal(plUiVec2(fPhase, fEased)), 5.0f), T.m_Text, 5.0f);
  for (std::uint32_t i = 0; i < 2; ++i)
  {
    const plUiVec2 vHandle = vOrigin + plot.ToLocal(i == 0 ? m_vEaseP1 : m_vEaseP2);
    const bool bHot = m_Ui.GetActiveId() == (i == 0 ? WidgetEaseP1 : WidgetEaseP2) || m_Ui.IsHot(HandleRect(vHandle, kHandleHitRadius));
    const float r = bHot ? 8.0f : 6.5f;
    b.AddRect(HandleRect(vHandle, r), T.m_Surface, r);
    b.AddRectOutline(HandleRect(vHandle, r), T.m_AccentInk, 2.0f, r);
  }
}

void MotionView::DrawWaveform(const plUiRect& wave, std::uint32_t uiColumns)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fPlayed = m_fPlayhead / ShowcaseAssets::kTimelineDuration;
  const float fCenterY = wave.height * 0.5f;

  const plUiVec2 vSize(wave.width, wave.height);
  if (m_uiMotionWaveTheme != m_Showcase.m_uiThemeRevision || m_vMotionWaveSize != vSize)
  {
    m_MotionWaveBgList.Clear();
    m_MotionWaveBgList.AddRect(plUiRect(0, 0, wave.width, wave.height), T.m_Surface, 0.0f);
    m_MotionWaveBgList.AddLine(plUiVec2(kWaveInset, fCenterY), plUiVec2(wave.width - kWaveInset, fCenterY), T.m_Line, 1.0f);

    m_MotionWaveLabelsList.Clear();
    m_MotionWaveLabelsList.AddText(plUiRect(18.0f, 10.0f, 300.0f, 20.0f), "Audio bed", T.m_TextDim, 13.0f, plUiTextHAlign::Left, plUiTextVAlign::Center);
    m_MotionWaveLabelsList.AddText(plUiRect(wave.width - 318.0f, 10.0f, 300.0f, 20.0f), "48 kHz stereo", T.m_TextFaint, 12.0f, plUiTextHAlign::Right, plUiTextVAlign::Center, true);

    m_uiMotionWaveTheme = m_Showcase.m_uiThemeRevision;
    m_vMotionWaveSize = vSize;
  }

  if (m_fMotionWaveHeightsH != wave.height || m_uiMotionWaveHeightCols != uiColumns)
  {
    m_MotionWaveHeights.resize(uiColumns);
    const float fScaleH = wave.height - 76.0f;
    for (std::uint32_t i = 0; i < uiColumns; ++i)
      m_MotionWaveHeights[i] = 3.0f + ShowcaseAssets::WaveAmplitude(i, uiColumns) * fScaleH;
    m_fMotionWaveHeightsH = wave.height;
    m_uiMotionWaveHeightCols = uiColumns;
  }

  std::uint32_t uiPlayedCols = 0;
  if (uiColumns > 0 && fPlayed > 0.0f)
  {
    const float fCols = fPlayed * static_cast<float>(uiColumns);
    uiPlayedCols = fCols >= static_cast<float>(uiColumns) ? uiColumns : static_cast<std::uint32_t>(fCols);
    while (uiPlayedCols < uiColumns && static_cast<float>(uiPlayedCols) / uiColumns < fPlayed)
      ++uiPlayedCols;
    while (uiPlayedCols > 0 && !(static_cast<float>(uiPlayedCols - 1) / uiColumns < fPlayed))
      --uiPlayedCols;
  }

  m_Showcase.ReplayDrawList(m_MotionWaveBgList, wave);

  // One bar per column, mirrored around the centre line. Played columns take the accent.
  b.PushClip(wave);
  const float fBaseX = wave.x + kWaveInset;
  const float fMidY = wave.y + fCenterY;
  for (std::uint32_t i = 0; i < uiPlayedCols; ++i)
  {
    const float h = m_MotionWaveHeights[i];
    b.AddRect(plUiRect(fBaseX + i * kWaveColumnPitch, fMidY - h * 0.5f, 2.0f, h), T.m_AccentInk, 1.0f);
  }
  for (std::uint32_t i = uiPlayedCols; i < uiColumns; ++i)
  {
    const float h = m_MotionWaveHeights[i];
    b.AddRect(plUiRect(fBaseX + i * kWaveColumnPitch, fMidY - h * 0.5f, 2.0f, h), T.m_LineStrong, 1.0f);
  }

  const float fPlayX = wave.x + kWaveInset + fPlayed * uiColumns * kWaveColumnPitch;
  const plUiVec2 playLine[2] = {plUiVec2(fPlayX, wave.y + 12.0f), plUiVec2(fPlayX, wave.y + wave.height - 12.0f)};
  b.AddPolyline(std::span(playLine), T.m_Text, 1.5f);
  b.PopClip();

  m_Showcase.ReplayDrawList(m_MotionWaveLabelsList, wave);
}

void MotionView::DrawTimeline(const plUiRect& timeline, std::uint32_t uiWaveColumns)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const TimelineLayout layout(timeline);

  // Pressing anywhere over the lane starts scrubbing. Advance() pauses playback while the scrub is active.
  const plUiRect scrubRect(timeline.x + kTrackHeaderW - 6.0f, timeline.y, layout.m_Lane.width + 12.0f, timeline.height);
  if (m_Showcase.m_Input.WasButtonPressed(plUiMouseButton::Left) && m_Ui.IsHot(scrubRect))
    m_Ui.BeginDrag(WidgetScrub);
  if (m_Ui.IsDragging(WidgetScrub))
    m_fPlayhead = ShowcaseAssets::Saturate((m_Showcase.m_Input.m_vMousePos.x - timeline.x - layout.m_Lane.x) / layout.m_Lane.width) * ShowcaseAssets::kTimelineDuration;

  const plUiVec2 vSize(timeline.width, timeline.height);
  const std::uint32_t uiActiveClipMask = ComputeActiveClipMask(m_fPlayhead);
  if (m_uiMotionTimelineTheme != m_Showcase.m_uiThemeRevision || m_vMotionTimelineSize != vSize ||
      m_uiMotionTimelineWaveCols != uiWaveColumns || m_uiMotionTimelineClipMask != uiActiveClipMask)
  {
    m_MotionTimelineList.Clear();
    m_MotionTimelineList.AddRect(plUiRect(0, 0, timeline.width, timeline.height), T.m_Surface, 0.0f);
    m_MotionTimelineList.AddRect(plUiRect(0, 0, timeline.width, kRulerH), T.m_Raised, 0.0f);
    AddTimelineRuler(m_MotionTimelineList, T, layout, timeline.height);
    AddTimelineTracks(m_MotionTimelineList, T, layout, timeline.width);
    AddTimelineClips(m_MotionTimelineList, T, layout, uiActiveClipMask, uiWaveColumns);

    m_uiMotionTimelineTheme = m_Showcase.m_uiThemeRevision;
    m_vMotionTimelineSize = vSize;
    m_uiMotionTimelineWaveCols = uiWaveColumns;
    m_uiMotionTimelineClipMask = uiActiveClipMask;
  }
  m_Showcase.ReplayDrawList(m_MotionTimelineList, timeline);

  // Playhead line, keys and grip are clipped to the timeline so they never spill into the bottom bar.
  const float fPlayX = layout.TimeToX(m_fPlayhead);
  b.PushClip(timeline);
  const plUiVec2 playLine[2] = {plUiVec2(timeline.x + fPlayX, timeline.y + kRulerH - 4.0f), plUiVec2(timeline.x + fPlayX, timeline.y + timeline.height)};
  b.AddPolyline(std::span(playLine), T.m_Text, 1.5f);
  AddTimelineKeys(b, T, timeline, layout, m_fPlayhead);
  const float fGripX = timeline.x + fPlayX;
  b.AddRect(plUiRect(fGripX - 7.0f, timeline.y + 5.0f, 14.0f, 18.0f), T.m_Text, plUiVec4(3.0f, 3.0f, 7.0f, 7.0f));
  b.PopClip();
}
