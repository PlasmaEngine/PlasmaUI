// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiTimeline.h>

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <cmath>

namespace
{
  bool ScrubFraction(plUiContext& ui, plUiId id, const plUiRect& plot, float& value)
  {
    bool held = false;
    ui.ButtonBehavior(id, plot, nullptr, &held);
    if (held)
      value = plUiMath::Clamp((ui.GetInput().m_vMousePos.x - plot.x) / plot.width, 0.f, 1.f);
    return held;
  }
} // namespace

bool plUiChart::Draw(plUiContext& ui, plUiId id, const plUiRect& r, float& cursor,
  plUiSpan<const plUiChartSeries> series, const plUiChartOptions& options)
{
  if (r.width < 80 || r.height < 52 || !(options.m_fMax > options.m_fMin))
    return false;
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  b.PushClip(r);
  const plUiRect plot(r.x + 52, r.y + 30, r.width - 64, r.height - 42);
  const float before = cursor;
  cursor = plUiMath::Clamp(cursor, 0.f, 1.f);
  ScrubFraction(ui, id, plot, cursor);
  char buf[64];
  for (int i = 0; i <= 4; ++i)
  {
    const float v = i * .25f;
    const float y = plot.Bottom() - plot.height * v;
    ui.HLine(plot.x, y, plot.width, t.m_Line);
    if (i % 2 == 0)
      ui.Label(plUiFontSlot::Mono, {r.x, y - 9, 44, 18}, plUiString8::FormatTo(buf, "{:.0f}{}", options.m_fMin + (options.m_fMax - options.m_fMin) * v, options.m_sUnit), 11, t.m_TextFaint, plUiTextHAlign::Right);
  }
  const float x = plot.x + cursor * plot.width;
  ui.VLine(x, plot.y, plot.height, t.m_TextDim);
  float left = plot.x;
  for (const auto& s : series)
  {
    if (s.m_Values.empty())
      continue;
    ui.Sparkline(plot, s.m_Values, options.m_fMin, options.m_fMax, &s.m_Color);
    const float index = cursor * float(s.m_Values.size() - 1);
    const auto i = static_cast<size_t>(index);
    const float a = s.m_Values[i];
    const float value = a + (s.m_Values[plUiMath::Min(i + 1, s.m_Values.size() - 1)] - a) * (index - float(i));
    const float y = plot.Bottom() - plot.height * plUiMath::Clamp((value - options.m_fMin) / (options.m_fMax - options.m_fMin), 0.f, 1.f);
    b.AddRect({x - 3, y - 3, 6, 6}, s.m_Color);
    const auto label = plUiString8::FormatTo(buf, "{}  {:.1f}{}", s.m_sName, value, options.m_sUnit);
    const float width = ui.MeasureTextWidth(plUiFontSlot::Mono, label, 12) + 2;
    ui.Label(plUiFontSlot::Mono, {left, r.y, width, 24}, label, 12, s.m_Color);
    left += width + 20;
  }
  b.PopClip();
  return cursor != before;
}

float plUiTimelineTrack::Evaluate(float time) const
{
  if (m_Keys.empty())
    return 0;
  if (time <= m_Keys.front().m_fTime)
    return m_Keys.front().m_fValue;
  for (size_t i = 1; i < m_Keys.size(); ++i)
  {
    const auto& a = m_Keys[i - 1];
    const auto& b = m_Keys[i];
    if (time <= b.m_fTime)
      return a.m_fValue + (time - a.m_fTime) / (b.m_fTime - a.m_fTime) * (b.m_fValue - a.m_fValue);
  }
  return m_Keys.back().m_fValue;
}

plUiTimelineResult plUiTimeline::Draw(plUiContext& ui, plUiId id, const plUiRect& r, plUiTimelineState& s,
  plUiSpan<const plUiTimelineTrack> tracks, float duration, float snap)
{
  plUiTimelineResult result;
  if (!(duration > 0) || r.width < 150 || r.height < 28)
    return result;
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  const plUiRect plot(r.x + 108, r.y, r.width - 128, r.height);
  const float rowH = (r.height - 24) / float(plUiMath::Max<size_t>(1, tracks.size()));
  auto at = [&](float time)
  { return plot.x + plot.width * time / duration; };
  b.PushClip(r);
  ui.PushId(id);
  const int divisions = plot.width >= 600 ? 8 : 4;
  for (int i = 0; i <= divisions; ++i)
  {
    const float time = duration * float(i) / float(divisions);
    const float x = at(time);
    ui.VLine(x, r.y + 23, r.height - 23, t.m_Line);
    char buf[32];
    ui.Label(plUiFontSlot::Mono, {x - 25, r.y, 50, 20}, plUiString8::FormatTo(buf, "{:.1f}s", time), 11, t.m_TextFaint, plUiTextHAlign::Center);
  }
  for (std::uint32_t i = 0; i < tracks.size(); ++i)
  {
    ui.PushId(i);
    const auto& track = tracks[i];
    const float y = r.y + 24 + (i + .5f) * rowH;
    ui.Label(plUiFontSlot::SemiBold, {r.x + 10, y - rowH * .5f, 88, rowH}, track.m_sName, 12, track.m_Color);
    ui.HLine(plot.x, y, plot.width, t.m_LineStrong);
    for (std::uint32_t j = 0; j < track.m_Keys.size(); ++j)
    {
      auto& key = track.m_Keys[j];
      bool held = false, hover = false;
      ui.ButtonBehavior(ui.GetId(j), {at(key.m_fTime) - 7, y - 7, 14, 14}, &hover, &held);
      if (held)
      {
        s.m_uiTrack = i;
        s.m_uiKey = j;
        if (!ui.GetInput().WasButtonPressed(plUiMouseButton::Left))
        {
          float time = duration * (ui.GetInput().m_vMousePos.x - plot.x) / plot.width;
          if (snap > 0)
            time = std::round(time / snap) * snap;
          const float lo = j == 0 ? 0 : track.m_Keys[j - 1].m_fTime;
          const float hi = j + 1 == track.m_Keys.size() ? duration : track.m_Keys[j + 1].m_fTime;
          time = plUiMath::Clamp(time, lo, hi);
          result.m_bMovedKey = time != key.m_fTime;
          key.m_fTime = time;
        }
        s.m_fTime = key.m_fTime;
        result.m_bScrubbed = true;
      }
      const float x = at(key.m_fTime);
      const float d = hover || (s.m_uiTrack == i && s.m_uiKey == j) ? 7.f : 5.f;
      const plUiVec2 diamond[] = {{x - d, y}, {x, y - d}, {x + d, y}, {x + d, y}, {x, y + d}, {x - d, y}};
      b.AddTriangles(diamond, track.m_Color);
    }
    ui.PopId();
  }
  ui.PopId();
  float cursor = plUiMath::Clamp(s.m_fTime / duration, 0.f, 1.f);
  if (ScrubFraction(ui, id, plot, cursor))
  {
    s.m_fTime = cursor * duration;
    result.m_bScrubbed = true;
  }
  const float x = plot.x + cursor * plot.width;
  ui.VLine(x, r.y + 20, r.height - 20, t.m_Text);
  b.AddRect({x - 4, r.y + 18, 9, 4}, t.m_Text);
  b.PopClip();
  return result;
}
