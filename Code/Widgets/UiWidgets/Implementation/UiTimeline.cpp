// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiTimeline.h>

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <cmath>

namespace
{
  bool ScrubFraction(plUiContext& ui, plUiId id, const plUiRect& plot, float& value, plUiStringView name)
  {
    const auto& input = ui.GetInput();
    const float before = value;
    ui.FocusTabStop(id);
    bool held = false;
    ui.ButtonBehavior(id, plot, nullptr, &held);
    if (held)
    {
      ui.SetFocus(id);
      value = (input.m_vMousePos.x - plot.x) / plot.width;
    }
    if (ui.HasFocus(id) && ui.IsKeyboardLayer())
    {
      if (input.WasKeyPressed(plUiKey::Left))
        value -= .01f;
      if (input.WasKeyPressed(plUiKey::Right))
        value += .01f;
      if (input.WasKeyPressed(plUiKey::Home))
        value = 0;
      if (input.WasKeyPressed(plUiKey::End))
        value = 1;
      if (ui.IsFocusVisible())
        ui.DrawFocusRing(plot.GetGrown(-3), plUiVec4::MakeZero());
    }
    const auto actions = plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue;
    plUiAccessRequest request;
    if (ui.TakeAccessRequest(id, actions, request))
    {
      if (request.m_Action == plUiAccessAction::Increment)
        value += .01f;
      else if (request.m_Action == plUiAccessAction::Decrement)
        value -= .01f;
      else if (request.m_bHasNumber)
        value = float(request.m_fValue);
      else if (auto number = plUiString8::ParseDouble(request.m_sValue))
        value = float(*number);
    }
    value = std::isfinite(value) ? plUiMath::Clamp(value, 0.f, 1.f) : 0.f;
    ui.Access(id, plUiAccessRole::Slider, plot).Name(name).Range(value, 0, 1, .01).Focusable().Actions(actions | plUiAccessAction::Focus);
    return held || value != before;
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
  ScrubFraction(ui, id, plot, cursor, "Chart cursor");
  char buf[64];
  for (int i = 0; i <= 4; ++i)
  {
    const float v = i * .25f;
    const float y = plot.Bottom() - plot.height * v;
    ui.HLine(plot.x, y, plot.width, t.m_Line);
    if (i % 2 == 0)
      ui.Label(plUiFontSlot::Mono, {r.x, y - 9, 44, 18}, plUiString8::FormatTo(buf, "{:.0f}{}", options.m_fMin + (options.m_fMax - options.m_fMin) * v, options.m_sUnit), 11, t.m_TextFaint, plUiTextHAlign::Right);
  }
  for (int i = 1; i < 8; ++i)
    ui.VLine(plot.x + plot.width * i / 8, plot.y, plot.height, t.m_Line);
  const float x = plot.x + cursor * plot.width;
  ui.VLine(x, plot.y, plot.height, t.m_TextDim);
  float left = plot.x;
  plUiSmallArray<plUiVec2, 256> line;
  for (const auto& s : series)
  {
    if (s.m_Values.empty())
      continue;
    // The sparkline's opaque fill would hide earlier series. Overlay strokes on shared axes instead.
    const auto last = s.m_Values.size() - 1;
    if (series.size() == 1)
      ui.Sparkline(plot, s.m_Values, options.m_fMin, options.m_fMax, &s.m_Color);
    else if (last > 0)
    {
      line.clear();
      for (size_t j = 0; j <= last; ++j)
      {
        const float v = plUiMath::Clamp((s.m_Values[j] - options.m_fMin) / (options.m_fMax - options.m_fMin), 0.f, 1.f);
        line.push_back({plot.x + float(j) / float(last) * plot.width, plot.Bottom() - v * plot.height});
      }
      b.AddPolyline(line, s.m_Color, 2);
    }
    const double index = double(cursor) * double(last);
    const auto i = static_cast<size_t>(index);
    const float a = s.m_Values[i];
    const float value = a + (s.m_Values[plUiMath::Min(i + 1, last)] - a) * float(index - double(i));
    const float y = plot.Bottom() - plot.height * plUiMath::Clamp((value - options.m_fMin) / (options.m_fMax - options.m_fMin), 0.f, 1.f);
    b.AddRect({x - 5, y - 5, 10, 10}, t.m_Surface, 5);
    b.AddRect({x - 3.5f, y - 3.5f, 7, 7}, s.m_Color, 3.5f);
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
  plUiSpan<const plUiTimelineTrack> tracks, float duration, float snap, std::uint32_t curveOnly)
{
  plUiTimelineResult result;
  const bool solo = curveOnly < tracks.size();
  if (!(duration > 0) || r.width < 150 || r.height < 28)
    return result;
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  const auto& in = ui.GetInput();
  const auto mouse = in.m_vMousePos;
  const plUiRect plot(r.x + (solo ? 52 : 108), r.y, r.width - (solo ? 72 : 128), r.height);
  ui.PushId(id);
  const auto pan = ui.GetId("pan");
  const auto edit = ui.GetId("edit");
  const float oldStart = s.m_fStart, oldZoom = s.m_fZoom;
  const bool available = !s.IsEditing() && ui.IsHot(plot);
  s.m_fZoom = plUiMath::Clamp(s.m_fZoom, 1.f, 32.f);
  if (available && in.m_vWheel.y != 0)
  {
    const float anchor = (mouse.x - plot.x) / plot.width;
    const float before = duration / s.m_fZoom;
    s.m_fZoom = plUiMath::Clamp(s.m_fZoom * (in.m_vWheel.y > 0 ? 1.25f : .8f), 1.f, 32.f);
    s.m_fStart += anchor * (before - duration / s.m_fZoom);
  }
  const float span = duration / s.m_fZoom;
  if (available && ui.BeginDrag(pan, plUiMouseButton::Middle))
  {
    s.m_vPress = mouse;
    s.m_fPressStart = s.m_fStart;
  }
  if (ui.IsDragging(pan))
    s.m_fStart = s.m_fPressStart - (mouse.x - s.m_vPress.x) * span / plot.width;
  s.m_fStart = plUiMath::Clamp(s.m_fStart, 0.f, duration - span);
  result.m_bViewChanged = oldStart != s.m_fStart || oldZoom != s.m_fZoom;
  auto at = [&](float time)
  { return plot.x + plot.width * (time - s.m_fStart) / span; };
  auto snapped = [&](float time)
  { return snap > 0 ? std::round(time / snap) * snap : time; };
  const float step = snap > 0 ? snap : duration / 1000;
  char buf[64];
  b.PushClip(r);
  const int divisions = plot.width >= 600 ? 8 : 4;
  for (int i = 0; i <= divisions; ++i)
  {
    const float time = s.m_fStart + span * i / divisions;
    const float x = at(time);
    ui.VLine(x, r.y + 22, r.height - 22, t.m_Line);
    ui.Label(plUiFontSlot::Mono, {x - 25, r.y, 50, 20}, plUiString8::FormatTo(buf, "{:.2f}", time), 11, t.m_TextFaint, plUiTextHAlign::Center);
  }
  float units = 0;
  for (const auto& track : tracks)
    units += track.m_Lane == plUiLane::Curve ? 2 : 1;
  float y = r.y + 24;
  ui.FocusTabStop(edit);
  const bool keyboard = ui.HasFocus(edit) && ui.IsKeyboardLayer() && !s.IsEditing();
  for (std::uint32_t i = 0; i < tracks.size(); ++i)
  {
    if (solo && i != curveOnly)
      continue;
    const auto& lane = tracks[i];
    const bool curve = solo || lane.m_Lane == plUiLane::Curve;
    const bool clips = !solo && (lane.m_Lane == plUiLane::Clips || lane.m_Lane == plUiLane::Waveform);
    const float h = (r.height - 24) * (solo ? 1 : (curve ? 2 : 1) / units);
    const float mid = y + h * .5f;
    const float height = plUiMath::Max(1.f, h - 14);
    const float range = plUiMath::Max(.0001f, lane.m_fMax - lane.m_fMin);
    auto ordinate = [&](float v)
    { return curve ? y + 7 + height * (1 - (v - lane.m_fMin) / range) : mid; };
    if (!solo)
      ui.Label(plUiFontSlot::SemiBold, {r.x + 6, y, 96, h}, lane.m_sName, 12, lane.m_Color);
    if (solo)
      for (int tick = 0; tick <= 2; ++tick)
      {
        float v = lane.m_fMin + range * tick * .5f;
        ui.Label(plUiFontSlot::Mono, {r.x, ordinate(v) - 9, 38, 18}, plUiString8::FormatTo(buf, "{:.0f}", v), 11, t.m_TextFaint, plUiTextHAlign::Right);
        ui.HLine(plot.x, ordinate(v), plot.width, t.m_Line);
      }
    if (!curve && !clips)
      ui.HLine(plot.x, mid, plot.width, t.m_LineStrong);
    const plUiRect row(plot.x - 7, y, plot.width + 14, h);
    b.PushClip(row);
    auto keys = lane.m_Keys;
    const auto count = clips ? lane.m_Clips.size() : keys.size();
    if (!s.IsEditing() && ui.IsHot(row) && !ui.IsDragging(pan) && in.WasButtonPressed(plUiMouseButton::Left))
    {
      float best = 65;
      std::uint32_t hit = plUiInvalidIndex;
      for (std::uint32_t j = 0; j < count; ++j)
      {
        if (clips)
        {
          const auto& c = lane.m_Clips[j];
          if (mouse.x >= at(c.m_fStart) && mouse.x <= at(c.m_fEnd))
          {
            hit = j;
            break;
          }
        }
        else
        {
          float d = (mouse - plUiVec2(at(keys[j].m_fTime), ordinate(keys[j].m_fValue))).GetLengthSquared();
          if (d < best)
          {
            hit = j;
            best = d;
          }
        }
      }
      if (hit != plUiInvalidIndex && ui.BeginDrag(edit))
      {
        ui.SetFocus(edit);
        s.m_uiOwner = edit;
        s.m_uiTrack = i;
        s.m_vPress = mouse;
        s.m_bMoving = false;
        s.m_uiKey = clips ? plUiInvalidIndex : hit;
        s.m_uiClip = clips ? hit : plUiInvalidIndex;
        if (clips)
        {
          const auto& c = lane.m_Clips[hit];
          s.m_BeforeClip = c;
          const float left = mouse.x - at(c.m_fStart), right = at(c.m_fEnd) - mouse.x;
          s.m_iEdge = plUiMath::Min(left, right) > 7 ? 0 : left < right ? -1
                                                                        : 1;
          s.m_fTime = c.m_fStart;
        }
        else
        {
          s.m_BeforeKey = keys[hit];
          s.m_fTime = keys[hit].m_fTime;
        }
        result.m_bScrubbed = true;
      }
    }
    if (keyboard && count && (solo || s.m_uiTrack == i))
    {
      const int direction = int(in.WasKeyPressed(plUiKey::PageDown)) - int(in.WasKeyPressed(plUiKey::PageUp));
      if (direction)
      {
        auto current = clips ? s.m_uiClip : s.m_uiKey;
        auto next = current >= count ? 0u : std::uint32_t(plUiMath::Clamp(int(current) + direction, 0, int(count) - 1));
        s.m_uiTrack = i;
        s.m_uiKey = clips ? plUiInvalidIndex : next;
        s.m_uiClip = clips ? next : plUiInvalidIndex;
        s.m_fTime = clips ? lane.m_Clips[next].m_fStart : keys[next].m_fTime;
        result.m_bScrubbed = true;
      }
    }
    const auto j = clips ? s.m_uiClip : s.m_uiKey;
    const bool dragging = s.m_uiOwner == edit && s.m_uiTrack == i;
    const bool focused = keyboard && s.m_uiTrack == i;
    if (focused && !clips)
    {
      result.m_bAddKey = in.WasKeyPressed(plUiKey::Insert);
      result.m_bDeleteKey = j < count && in.WasKeyPressed(plUiKey::Delete);
    }
    if (dragging && j >= count)
    {
      ui.EndDrag(edit);
      s.m_uiOwner = 0;
    }
    if ((dragging || focused) && j < count)
    {
      const auto delta = mouse - s.m_vPress;
      const bool cancel = dragging && (!ui.IsDragging(edit) || in.m_bPointerCancelled || !in.m_bWindowFocused || in.WasKeyPressed(plUiKey::Escape));
      const bool finish = dragging && (cancel || in.WasButtonReleased(plUiMouseButton::Left));
      if (dragging)
        s.m_bMoving |= delta.GetLengthSquared() > 4;
      const int dx = focused ? int(in.WasKeyPressed(plUiKey::Right)) - int(in.WasKeyPressed(plUiKey::Left)) : 0;
      const int dy = focused && curve ? int(in.WasKeyPressed(plUiKey::Up)) - int(in.WasKeyPressed(plUiKey::Down)) : 0;
      const float dt = dragging ? delta.x * span / plot.width : dx * step;
      if ((dragging && s.m_bMoving) || dx || dy)
      {
        bool different;
        if (clips)
        {
          auto& c = lane.m_Clips[j];
          const auto base = dragging ? s.m_BeforeClip : c;
          result.m_PreviousClip = base;
          const float lo = j ? lane.m_Clips[j - 1].m_fEnd : 0;
          const float hi = j + 1 < count ? lane.m_Clips[j + 1].m_fStart : duration;
          const float length = base.m_fEnd - base.m_fStart;
          const int edge = dragging ? s.m_iEdge : 0;
          c = base;
          if (!cancel && edge < 0)
          {
            const float minStart = base.m_Peaks.empty() ? lo : plUiMath::Max(lo, base.m_fStart - base.m_fSourceOffset);
            c.m_fStart = plUiMath::Clamp(snapped(base.m_fStart + dt), minStart, base.m_fEnd - plUiMath::Min(length, step));
            if (!base.m_Peaks.empty())
              c.m_fSourceOffset += c.m_fStart - base.m_fStart;
          }
          else if (!cancel && edge > 0)
          {
            const float sourceEnd = base.m_fStart - base.m_fSourceOffset + base.m_Peaks.size() * base.m_fSecondsPerPeak;
            c.m_fEnd = plUiMath::Clamp(snapped(base.m_fEnd + dt), base.m_fStart + plUiMath::Min(length, step), base.m_Peaks.empty() ? hi : plUiMath::Min(hi, sourceEnd));
          }
          else if (!cancel)
          {
            c.m_fStart = plUiMath::Clamp(snapped(base.m_fStart + dt), lo, hi - length);
            c.m_fEnd = c.m_fStart + length;
          }
          different = c.m_fStart != base.m_fStart || c.m_fEnd != base.m_fEnd;
          result.m_bMovedClip = true;
          s.m_fTime = edge > 0 ? c.m_fEnd : c.m_fStart;
        }
        else
        {
          auto& key = keys[j];
          auto base = dragging ? s.m_BeforeKey : key;
          result.m_PreviousKey = base;
          const float lo = j ? plUiMath::Min(base.m_fTime, keys[j - 1].m_fTime + step) : 0;
          const float hi = j + 1 < count ? plUiMath::Max(base.m_fTime, keys[j + 1].m_fTime - step) : duration;
          key = base;
          if (!cancel)
          {
            if (dt != 0)
              key.m_fTime = plUiMath::Clamp(snapped(base.m_fTime + dt), lo, hi);
            if (curve)
              key.m_fValue = plUiMath::Clamp(base.m_fValue + (dragging ? -delta.y / height : dy * .01f) * range, lane.m_fMin, lane.m_fMax);
          }
          different = key.m_fTime != base.m_fTime || key.m_fValue != base.m_fValue;
          result.m_bMovedKey = true;
          s.m_fTime = key.m_fTime;
        }
        result.m_bScrubbed = true;
        result.m_bCommitted = (finish || focused) && different;
      }
      if (finish)
      {
        ui.EndDrag(edit);
        s.m_uiOwner = 0;
        ui.RequestRedraw();
      }
    }

    if (clips)
    {
      for (std::uint32_t k = 0; k < count; ++k)
      {
        const auto& c = lane.m_Clips[k];
        const float x = at(c.m_fStart), end = at(c.m_fEnd);
        if (end < plot.x || x > plot.Right())
          continue;
        const plUiRect block(x, y + 1, end - x, plUiMath::Max(1.f, h - 2));
        if (ui.IsHot(block))
          ui.SetCursor(mouse.x - x <= 7 || end - mouse.x <= 7 ? plUiCursor::ResizeEW : plUiCursor::Move);
        const bool selected = i == s.m_uiTrack && k == j;
        b.AddRect(block, plUiTheme::Mix(t.m_Surface, lane.m_Color, selected ? .42f : .19f), 3);
        b.PushClip(block);
        if (lane.m_Lane == plUiLane::Waveform && c.m_fSecondsPerPeak > 0)
        {
          for (float px = plUiMath::Max(x, plot.x); px < plUiMath::Min(end, plot.Right()); px += 3)
          {
            const auto index = size_t((c.m_fSourceOffset + (px - x) * span / plot.width) / c.m_fSecondsPerPeak);
            if (index < c.m_Peaks.size())
            {
              const float amp = c.m_Peaks[index] * block.height * .45f;
              b.AddRect({px, mid - amp, 2, 2 * amp}, lane.m_Color);
            }
          }
        }
        else
          ui.Label(plUiFontSlot::SemiBold, {x + 10, y, end - x - 20, h}, c.m_sLabel, 12, t.m_Text);
        for (float grip : {x + 2, end - 5})
          b.AddRect({grip, y + 4, 3, h - 8}, lane.m_Color, 1);
        b.PopClip();
        if (selected)
          b.AddRectOutline(block, lane.m_Color, 1, 3);
      }
    }
    else
    {
      if (curve && !keys.empty())
      {
        plUiSmallArray<plUiVec2, 32> points;
        points.push_back({at(0), ordinate(keys.front().m_fValue)});
        for (const auto& key : keys)
          points.push_back({at(key.m_fTime), ordinate(key.m_fValue)});
        points.push_back({at(duration), ordinate(keys.back().m_fValue)});
        b.AddPolyline(points, lane.m_Color, 2);
      }
      for (std::uint32_t k = 0; k < count; ++k)
      {
        const float x = at(keys[k].m_fTime), v = ordinate(keys[k].m_fValue);
        if (x < plot.x - 6 || x > plot.Right() + 6)
          continue;
        const bool selected = i == s.m_uiTrack && j == k;
        const float d = selected || ui.IsHot({x - 7, v - 7, 14, 14}) ? 7.f : 4.5f;
        if (curve)
        {
          b.AddRect({x - d, v - d, d * 2, d * 2}, selected ? t.m_Text : lane.m_Color, d);
          b.AddRect({x - 3, v - 3, 6, 6}, selected ? lane.m_Color : t.m_Surface, 3);
        }
        else
        {
          const plUiVec2 diamond[] = {{x - d, v}, {x, v - d}, {x + d, v}, {x + d, v}, {x, v + d}, {x - d, v}};
          b.AddTriangles(diamond, lane.m_Color);
        }
      }
    }
    if (focused && ui.IsFocusVisible())
      ui.DrawFocusRing(row.GetGrown(-1), plUiVec4::MakeZero());
    b.PopClip();
    y += h;
  }
  float cursor = (s.m_fTime - s.m_fStart) / span;
  cursor = plUiMath::Clamp(cursor, 0.f, 1.f);
  if (!s.IsEditing() && ScrubFraction(ui, id, plot, cursor, "Timeline playhead"))
  {
    s.m_fTime = plUiMath::Clamp(snapped(s.m_fStart + span * cursor), 0.f, duration);
    result.m_bScrubbed = true;
  }
  const float x = at(s.m_fTime);
  if (x >= plot.x && x <= plot.Right())
  {
    ui.VLine(x, r.y + 20, r.height - 20, t.m_Text);
    b.AddRect({x - 4, r.y + 18, 9, 4}, t.m_Text);
  }
  ui.PopId();
  b.PopClip();
  return result;
}
