// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiWidgets/UiPropertyGrid.h>
#include <algorithm>
#include <cmath>

namespace
{
  constexpr float kCueSeconds = 8;
  constexpr plUiStringView kPanelNames[] = {"Signal patch", "Properties", "Cue curves & output", "Trim script", "Cue timeline"};
  constexpr plUiStringView kDefaultTrim = "// Channel trim, 0 to 1\nfloat amber = 0.95;\nfloat blue = 0.80;";

} // namespace

StudioView::StudioView(ShowcaseApp& app)
  : ShowcaseView(app)
{
  ResetLayout();
  m_Time.m_fTime = 2.5f;
  m_Time.m_uiTrack = 0;
  m_Time.m_uiKey = 2;
  m_Graph.m_uiSelected = 0;
  m_Links.push_back({0, 2});
  m_Links.push_back({1, 2});
  m_Links.push_back({2, 3});
  const char* names[] = {"Amber key", "Blue wash", "Submaster", "DMX out"};
  for (int i = 0; i < 4; ++i)
  {
    m_Fixtures[i].m_Name.SetText(names[i]);
    m_Nodes[i].m_bInput = i >= 2;
    m_Nodes[i].m_bOutput = i != 3;
    m_Nodes[i].m_uiInputType = m_Nodes[i].m_uiOutputType = 1;
  }
  m_Tracks[0].m_Keys = m_Keys[0];
  m_Tracks[1].m_Keys = m_Keys[1];
  m_Tracks[0].m_bBezier = m_Tracks[1].m_bBezier = true;
  m_Tracks[0].m_fMax = m_Tracks[1].m_fMax = 100;
  m_Tracks[2] = {"Audio (sim)", {}, {}, plUiLane::Waveform, m_Audio};
  m_Tracks[3] = {"Camera", {}, {}, plUiLane::Clips, m_Shots};
  for (int i = 0; i < 512; ++i)
    m_Peaks[i] = .09f + .91f * std::exp(-float(i % 32) * .075f) * (.5f + .5f * std::abs(std::sin(1.71f * i)));
  m_Code.m_Edit.SetText(kDefaultTrim);
}

void StudioView::ResetLayout()
{
  m_Dock = {};
  const auto left = m_Dock.Split(m_Dock.Panel(Patch), m_Dock.Panel(Levels), false, .54f);
  const auto right = m_Dock.Split(m_Dock.Panel(Inspector), m_Dock.Panel(Script), false, .54f);
  const auto upper = m_Dock.Split(left, right, true, .65f);
  m_Dock.Split(upper, m_Dock.Panel(Cues), false, .68f);
  m_vGraphSize = plUiVec2::MakeZero();
  m_Nodes[0].m_vPosition = {0, 0};
  m_Nodes[1].m_vPosition = {0, 94};
  m_Nodes[2].m_vPosition = {240, 47};
  m_Nodes[3].m_vPosition = {480, 47};
}

// A deliberately limited language. Only commit after both declarations parse.
bool StudioView::ApplyScript()
{
  float values[2] = {};
  int seen = 0;
  bool valid = true;
  auto parseLine = [&](plUiStringView line)
  {
    line = plUiString8::Trim(line.substr(0, line.find("//")));
    if (line.empty())
      return;
    const auto eq = line.find('=');
    if (eq == line.npos || !line.ends_with(";"))
    {
      valid = false;
      return;
    }
    const auto lhs = plUiString8::Trim(line.substr(0, eq));
    const int index = lhs == "float amber" ? 0 : lhs == "float blue" ? 1
                                                                     : -1;
    const auto number = plUiString8::ParseDouble(line.substr(eq + 1, line.size() - eq - 2));
    if (index < 0 || (seen & (1 << index)) || !number || !(*number >= 0 && *number <= 1))
    {
      valid = false;
      return;
    }
    seen |= 1 << index;
    values[index] = float(*number);
  };
  plUiString8::Split(m_Code.m_Edit.m_sText, '\n', parseLine);
  if (!valid || seen != 3)
    return false;
  m_fTrim[0] = values[0];
  m_fTrim[1] = values[1];
  return true;
}

float StudioView::Level(std::uint32_t node, float time) const
{
  // Back edges in a feedback loop contribute zero. Cache shared upstream nodes for this sample.
  plUiSmallArray<float, 16> levels;
  levels.resize(m_Nodes.size(), -1.f);
  auto evaluate = [&](auto& self, std::uint32_t i) -> float
  {
    const auto& f = m_Fixtures[i];
    if (!f.m_bEnabled)
      return 0;
    if (levels[i] >= 0)
      return levels[i];
    levels[i] = 0;
    float value = i < 2 ? m_Tracks[i].Evaluate(time) * m_fTrim[i] : 0;
    for (const auto& link : m_Links)
      if (link.m_uiTarget == i)
        value += self(self, link.m_uiSource);
    value = plUiMath::Min(100.f, value);
    if (f.m_Mode == Constant)
      value = 100;
    if (f.m_Mode == Invert)
      value = 100 - value;
    if (f.m_Mode == Threshold)
      value = value >= 50 ? 100.f : 0.f;
    return levels[i] = value * f.m_fGain * .01f;
  };
  return evaluate(evaluate, node);
}

void StudioView::PickNode(plUiContext& ui, const plUiGraphDrop& drop)
{
  if (drop.m_uiNode != plUiInvalidIndex)
  {
    m_Drop = drop;
    m_Picker.Open();
  }
  if (!m_Picker.m_bOpen)
    return;
  struct Entry
  {
    plUiStringView name;
    Mode mode;
    std::uint32_t input, output;
  };
  // One port per direction. Rank inline processors before endpoints.
  constexpr Entry catalog[] = {{"Dimmer", Sum, 1, 1}, {"Invert", Invert, 1, 1}, {"Threshold", Threshold, 1, 2}, {"Relay", Relay, 2, 1}, {"House light", Constant, 0, 1}, {"Level meter", Sum, 1, 0}, {"Gate lamp", Sum, 2, 0}};
  plUiSmallArray<plUiCommand, 8> commands;
  plUiSmallArray<Entry, 8> matches;
  const bool forward = m_Drop.m_bFromOutput;
  for (const auto& entry : catalog)
  {
    auto type = forward ? entry.input : entry.output;
    if (!type || type != m_Drop.m_uiType)
      continue;
    const char* port = forward ? (type == 1 ? "Level input" : "Gate input") : (type == 1 ? "Level output" : "Gate output");
    commands.push_back({entry.name, port, {}});
    matches.push_back(entry);
  }
  auto choice = plUiCommandPalette::Draw(ui, ui.GetId("connect"), commands, m_Picker,
    {.m_sPlaceholder = forward ? "Create and connect to input" : "Create and connect from output", .m_fWidth = 408, .m_fHeight = 252, .m_bDismissOutside = true});
  if (choice >= matches.size())
    return;
  const auto& entry = matches[choice];
  const auto index = std::uint32_t(m_Nodes.size());
  m_History.push_back({Change::Node, m_Graph.m_uiSelected, index});
  auto& f = m_Fixtures.emplace_back();
  f.m_Name.SetText(entry.name);
  f.m_Mode = entry.mode;
  if (entry.mode == Sum && entry.output)
    f.m_fGain = 75;
  auto& node = m_Nodes.emplace_back();
  node.m_vPosition = m_Drop.m_vCanvas - plUiVec2(forward ? 0.f : 148.f, 30);
  node.m_bInput = entry.input != 0;
  node.m_bOutput = entry.output != 0;
  node.m_uiInputType = entry.input;
  node.m_uiOutputType = entry.output;
  node.m_Color = ui.GetTheme().m_Success;
  m_Links.push_back({forward ? m_Drop.m_uiNode : index, forward ? index : m_Drop.m_uiNode});
  m_Graph.m_uiSelected = index;
  m_Time.m_uiKey = plUiInvalidIndex;
  m_bDirty = true;
  ui.RequestRedraw();
  m_Showcase.m_App.RequestRedraw();
  m_Showcase.m_App.RedrawToolWindow();
}

void StudioView::SaveKeys(std::uint32_t track, const plUiKeyframe* previous)
{
  auto& change = m_History.emplace_back(Change{Change::Keys, track, m_Time.m_uiKey, m_Keys[track]});
  if (previous)
    change.m_Keys[m_Time.m_uiKey] = *previous;
}

void StudioView::Undo()
{
  if (m_History.empty() || m_Time.IsEditing())
    return;
  auto& c = m_History.back();
  if (c.m_Kind == Change::Node)
  {
    std::erase_if(m_Links, [&](auto link)
      { return link.m_uiSource == c.m_uiItem || link.m_uiTarget == c.m_uiItem; });
    m_Nodes.pop_back();
    m_Fixtures.pop_back();
    m_Graph.m_uiSelected = c.m_uiTrack;
    m_Time.m_uiKey = plUiInvalidIndex;
  }
  else
  {
    m_Time.m_uiTrack = c.m_uiTrack;
    m_Time.m_uiKey = m_Time.m_uiClip = plUiInvalidIndex;
    if (c.m_Kind == Change::Keys)
    {
      m_Graph.m_uiSelected = m_uiCurve = c.m_uiTrack;
      m_Time.m_uiKey = c.m_uiItem;
      m_Keys[c.m_uiTrack] = std::move(c.m_Keys);
      m_Tracks[c.m_uiTrack].m_Keys = m_Keys[c.m_uiTrack];
      if (c.m_uiItem < m_Keys[c.m_uiTrack].size())
        m_Time.m_fTime = m_Keys[c.m_uiTrack][c.m_uiItem].m_fTime;
    }
    else
    {
      m_Time.m_uiClip = c.m_uiItem;
      m_Tracks[c.m_uiTrack].m_Clips[c.m_uiItem] = c.m_Clip;
      m_Time.m_fTime = c.m_Clip.m_fStart;
    }
  }
  m_Time.m_iTangent = 0;
  m_History.pop_back();
  m_bDirty = true;
  m_bPlaying = false;
  m_Showcase.m_App.RequestRedraw();
  m_Showcase.m_App.RedrawToolWindow();
}

void StudioView::DrawLanes(plUiContext& ui, plUiRect r, bool solo)
{
  bool add = false, remove = false;
  const auto quiet = plUiButtonStyle::Quiet;
  auto button = [&](float x, float w, plUiStringView label, bool on = false)
  { return ui.Button(ui.GetId(label), {r.x + x, r.y + 2, w, 24}, label, {.m_Style = on ? plUiButtonStyle::Primary : quiet}); };
  if (solo)
  {
    if (button(4, 70, "Curves", !m_bTelemetry))
      m_bTelemetry = false;
    if (button(78, 70, "Output", m_bTelemetry))
      m_bTelemetry = true;
    if (m_bTelemetry)
    {
      if (m_bDirty)
        UpdateOutput();
      plUiChartSeries series[] = {{"Amber", m_Nodes[0].m_Color, m_Samples[0]}, {"Blue", m_Nodes[1].m_Color, m_Samples[1]}, {"DMX", m_Nodes[3].m_Color, m_Samples[2]}};
      float cursor = m_Time.m_fTime / kCueSeconds;
      if (plUiChart::Draw(ui, ui.GetId("output"), {r.x + 4, r.y + 30, r.width - 8, r.height - 34}, cursor, series, {0, 100, "%"}))
      {
        m_Time.m_fTime = cursor * kCueSeconds;
        m_bPlaying = false;
        m_Showcase.m_App.RequestRedraw();
        m_Showcase.m_App.RedrawToolWindow();
      }
      return;
    }
    if (button(155, 74, m_uiCurve ? "Blue" : "Amber"))
    {
      m_uiCurve = 1 - m_uiCurve;
      m_Graph.m_uiSelected = m_Time.m_uiTrack = m_uiCurve;
      m_Time.m_uiKey = m_Time.m_uiClip = plUiInvalidIndex;
      ui.RequestRedraw();
    }
    add = button(232, 58, "+ Key");
    remove = button(292, 64, "Delete");
    char value[72];
    const auto& track = m_Tracks[m_uiCurve];
    if (m_Time.m_uiTrack == m_uiCurve && m_Time.m_uiKey < track.m_Keys.size())
    {
      auto& key = track.m_Keys[m_Time.m_uiKey];
      if (button(358, 82, key.m_bSmooth ? "Smooth" : "Broken", key.m_bSmooth) && !m_Time.IsEditing())
      {
        SaveKeys(m_uiCurve);
        key.m_bSmooth = !key.m_bSmooth;
        if (key.m_bSmooth)
        {
          const bool incoming = m_Time.m_iTangent < 0 || m_Time.m_uiKey + 1 == track.m_Keys.size();
          const float slope = incoming ? key.m_In.m_fSlope : key.m_Out.m_fSlope;
          key.m_In.m_fSlope = key.m_Out.m_fSlope = slope;
        }
        m_bDirty = true;
        m_Showcase.m_App.RequestRedraw();
        m_Showcase.m_App.RedrawToolWindow();
      }
    }
    if (r.width > 690)
      ui.Label(plUiFontSlot::Mono, {r.x + 446, r.y, r.width - 462, 28}, plUiString8::FormatTo(value, "{:.2f} s    {:.1f}%    /    DMX {:.1f}%", m_Time.m_fTime, track.Evaluate(m_Time.m_fTime), Level(3, m_Time.m_fTime)), 12, track.m_Color, plUiTextHAlign::Right);
    r.y += 28;
    r.height -= 28;
  }
  else
  {
    if (button(1, 98, m_bInline ? "- Curve" : "+ Curve", m_bInline))
      m_bInline = !m_bInline;
  }
  for (int i = 0; i < 2; ++i)
    m_Tracks[i].m_Lane = m_bInline && std::uint32_t(i) == m_uiCurve ? plUiLane::Curve : plUiLane::Keys;
  const auto result = plUiTimeline::Draw(ui, ui.GetId("time"), r.GetGrown(-3), m_Time, m_Tracks, kCueSeconds, .05f, solo ? m_uiCurve : plUiInvalidIndex);
  if (result.m_bCommitted)
  {
    if (result.m_bMovedKey)
      SaveKeys(m_Time.m_uiTrack, &result.m_PreviousKey);
    else
      m_History.push_back({Change::Clip, m_Time.m_uiTrack, m_Time.m_uiClip, {}, result.m_PreviousClip});
  }
  if (result.m_bViewChanged)
  {
    m_Showcase.m_App.RequestRedraw();
    m_Showcase.m_App.RedrawToolWindow();
  }
  if (result.m_bScrubbed)
  {
    m_bPlaying = false;
    if (m_Time.m_uiKey != plUiInvalidIndex)
      m_Graph.m_uiSelected = m_uiCurve = m_Time.m_uiTrack;
  }
  bool resized = false;
  auto& keys = m_Keys[m_uiCurve];
  if (!m_Time.IsEditing() && (add || result.m_bAddKey))
  {
    const float at = std::round(m_Time.m_fTime * 20) / 20;
    auto pos = std::lower_bound(keys.begin(), keys.end(), at, [](auto key, float time)
      { return key.m_fTime < time; });
    if ((pos == keys.end() || pos->m_fTime - at >= .0499f) && (pos == keys.begin() || at - (pos - 1)->m_fTime >= .0499f))
    {
      m_Time.m_uiTrack = m_Graph.m_uiSelected = m_uiCurve;
      m_Time.m_uiClip = m_Time.m_uiKey = plUiInvalidIndex;
      SaveKeys(m_uiCurve);
      m_Time.m_iTangent = 0;
      m_Time.m_uiKey = std::uint32_t(pos - keys.begin());
      keys.insert(pos, {at, m_Tracks[m_uiCurve].Evaluate(at)});
      m_Time.m_fTime = at;
      resized = true;
    }
  }
  if (!m_Time.IsEditing() && (remove || result.m_bDeleteKey) && m_Time.m_uiTrack == m_uiCurve && m_Time.m_uiKey < keys.size() && keys.size() > 1)
  {
    SaveKeys(m_uiCurve);
    keys.erase(keys.begin() + m_Time.m_uiKey);
    m_Time.m_uiKey = plUiInvalidIndex;
    resized = true;
  }
  if (resized)
    m_bPlaying = false;
  if (resized)
    m_Tracks[m_uiCurve].m_Keys = keys;
  if (resized || result.m_bScrubbed)
  {
    m_bDirty |= resized || result.m_bMovedKey;
    m_Showcase.m_App.RequestRedraw();
    m_Showcase.m_App.RedrawToolWindow();
  }
}

void StudioView::UpdateOutput()
{
  for (int i = 0; i < 161; ++i)
  {
    const float time = i * kCueSeconds / 160;
    m_Samples[0][i] = Level(0, time);
    m_Samples[1][i] = Level(1, time);
    m_Samples[2][i] = Level(3, time);
  }
  m_bDirty = false;
}

void StudioView::PanelBody(plUiContext& ui, std::uint32_t panel, plUiRect r)
{
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  ui.PushId(panel + 7200);
  b.PushClip(r);
  ui.PushHitClip(r);
  bool changed = false;
  bool resample = false;
  for (int i = 0; i < 2; ++i)
    m_Tracks[i].m_sName = m_Fixtures[i].m_Name.m_sText;
  if (panel == Patch)
  {
    if (r.GetExtents() != m_vGraphSize)
    {
      m_vGraphSize = r.GetExtents();
      plUiRect bounds(m_Nodes[0].m_vPosition, {148, 60});
      for (const auto& node : m_Nodes)
        bounds.ExpandToInclude({node.m_vPosition, {148, 60}});
      m_Graph.m_Canvas.Frame(bounds, m_vGraphSize, 14);
    }

    const char* channel[] = {"Ch 01", "Ch 02", "Bus A", "U 01"};
    for (std::uint32_t i = 0; i < m_Nodes.size(); ++i)
    {
      auto& n = m_Nodes[i];
      n.m_sTitle = m_Fixtures[i].m_Name.m_sText;
      n.m_sDetail = m_Fixtures[i].m_bEnabled ? plUiString8::FormatTo(m_Fixtures[i].m_Detail, "{}   {:3.0f}%", i < 4 ? channel[i] : n.m_uiOutputType == 2 ? "Gate"
                                                                                                                                                         : "Level",
                                                 Level(i, m_Time.m_fTime))
                                             : plUiStringView("Muted");
    }
    const auto old = m_Graph.m_uiSelected;
    const auto result = plUiNodeGraph::Draw(ui, ui.GetId("graph"), r, m_Graph, m_Nodes, m_Links);
    changed = result.m_bLinksChanged || old != m_Graph.m_uiSelected;
    resample = result.m_bLinksChanged;
    if (old != m_Graph.m_uiSelected)
      m_Time.m_uiKey = plUiInvalidIndex;
    if (old != m_Graph.m_uiSelected && m_Graph.m_uiSelected < 2)
      m_uiCurve = m_Graph.m_uiSelected;
    PickNode(ui, result.m_Drop);
  }
  else if (panel == Inspector)
  {
    const auto i = m_Graph.m_uiSelected;
    auto& f = m_Fixtures[i];
    const bool keyed = i < 2 && m_Time.m_uiTrack == i && m_Time.m_uiKey < m_Keys[i].size();
    const float rows = keyed ? 184.f : 114.f;
    const auto p = ui.BeginScrollArea(ui.GetId("fields"), r, rows + 42, m_fInspectorScroll, {.m_bFrame = false});
    {
      plUiPropertyGrid grid(ui, ui.GetId(i), {p.x + 4, p.y + 2, r.width - 18, 184});
      changed |= grid.Row("Fixture", f.m_Name, {.m_sPlaceholder = {}, .m_uiMaxLength = 16});
      changed |= grid.Row("Enabled", f.m_bEnabled);
      const plUiSpinBoxOptions percent = {.m_fMin = 0, .m_fMax = 100, .m_fStep = 5, .m_uiDecimals = 0, .m_sSuffix = "%"};
      changed |= grid.Row("Intensity", f.m_fGain, f.m_GainEdit, percent);
      if (keyed)
      {
        const auto j = m_Time.m_uiKey;
        auto& keys = m_Keys[i];
        auto before = keys[j];
        const float lo = j ? keys[j - 1].m_fTime + .05f : 0;
        const float hi = j + 1 < keys.size() ? keys[j + 1].m_fTime - .05f : kCueSeconds;
        bool updated = grid.Row("Key level", keys[j].m_fValue, m_KeyEdit, percent);
        updated |= grid.Row("Key time", keys[j].m_fTime, m_TimeEdit, {.m_fMin = lo, .m_fMax = hi, .m_fStep = .05f, .m_uiDecimals = 2, .m_sSuffix = " s"});
        if (updated)
        {
          SaveKeys(i, &before);
          m_Time.m_fTime = keys[j].m_fTime;
          changed = true;
        }
      }
    }
    const float value = Level(i, m_Time.m_fTime);
    const auto color = m_Nodes[i].m_Color;
    char buffer[32];
    ui.Label(plUiFontSlot::Body, {p.x + 14, p.y + rows, r.width - 28, 34}, "Live output", 13, t.m_TextDim);
    ui.Label(plUiFontSlot::Mono, {p.x + 14, p.y + rows, r.width - 44, 34}, plUiString8::FormatTo(buffer, "{:.1f}%", value), 13, color, plUiTextHAlign::Right);
    const float pitch = (r.width - 192) / 32;
    for (int bar = 0; bar < 32; ++bar)
      b.AddRect({p.x + 106 + bar * pitch, p.y + rows + 11, pitch - 2, 12}, bar * 100 < value * 32 ? color : t.m_LineStrong);
    ui.EndScrollArea();
    resample = changed;
  }
  else if (panel == Levels || panel == Cues)
    DrawLanes(ui, r, panel == Levels);
  else if (panel == Script)
  {
    if (plUiCodeEditor::Draw(ui, ui.GetId("trim"), {r.x, r.y, r.width, r.height - 32}, m_Code).m_bChanged)
    {
      m_bValid = ApplyScript();
      changed = true;
    }
    ui.Label(plUiFontSlot::Body, {r.x + 10, r.Bottom() - 32, r.width - 86, 32}, m_bValid ? "Live trim applied" : "Invalid trim. Using last valid values.", 12, m_bValid ? t.m_Success : t.m_Error);
    if (ui.Button(ui.GetId("reset"), {r.Right() - 72, r.Bottom() - 29, 66, 26}, "Reset", {.m_Style = plUiButtonStyle::Quiet}))
    {
      m_Code.m_Edit.SetText(kDefaultTrim);
      m_bValid = ApplyScript();
      changed = true;
    }
    resample = changed && m_bValid;
  }
  ui.PopHitClip();
  b.PopClip();
  ui.PopId();
  if (changed)
  {
    m_bDirty |= resample;
    m_Showcase.m_App.RequestRedraw();
    m_Showcase.m_App.RedrawToolWindow();
  }
}

void StudioView::Detach(std::uint32_t panel)
{
  plUiAppDesc desc;
  desc.m_sTitle = kPanelNames[panel];
  desc.m_Size = {540, 340};
  desc.m_MinSize = {360, 240};
  desc.m_bVSync = false;
  desc.m_bStartHidden = m_bTransient;
  auto& app = m_Showcase.m_App;
  auto draw = [this, panel](plUiContext& ui, const plUiRect& client)
  {
#if PLUI_PLATFORM_WINDOWS
    auto& host = m_Showcase.m_App;
    auto& tool = *host.GetToolWindow();
    auto id = ui.GetId("title");
    const auto screen = tool.GetPointerScreen();
    const auto point = host.GetWindow().ScreenToLogical(screen);
    const auto pos = ui.GetInput().m_vMousePos;
    if (!m_bTransient && !ui.IsAnyPopupOpen() && pos.y < 38 && (pos.y < 0 || pos.x < client.width - 90) && ui.BeginDrag(id))
    {
      m_vOrigin = tool.GetFrameOrigin();
      m_vGrab = screen - m_vOrigin;
      m_Dock.Begin(panel, point, true);
    }
    using Event = plUiDockWorkspace::Event;
    const auto event = m_Dock.Track(ui, id, point, true);
    if (event == Event::Cancelled)
      tool.MoveTool(m_vOrigin);
    if (event == Event::Started || event == Event::Moving || event == Event::Floated)
      tool.MoveTool(screen - m_vGrab, event == Event::Floated);
    if (event == Event::Docked)
      host.CloseToolWindow();
    if (event != Event::None)
      host.RequestRedraw();
#endif
    ui.Label(plUiFontSlot::SemiBold, {12, 0, client.width - 108, 38}, kPanelNames[panel], 14, ui.GetTheme().m_Text);
    if (ui.Button(ui.GetId("return"), {client.Right() - 86, 5, 78, 28}, "Dock", {.m_Style = plUiButtonStyle::Primary}))
      m_Showcase.m_App.CloseToolWindow();
    PanelBody(ui, panel, {0, 38, client.width, client.height - 38});
  };
  m_bWindowError = app.OpenToolWindow(desc, draw).Failed();
  if (!m_bWindowError)
  {
    m_uiDetached = panel;
#if PLUI_PLATFORM_WINDOWS
    app.GetToolWindow()->EnableDockCaption(app.GetWindow());
#endif
  }
}

#if PLUI_PLATFORM_WINDOWS
void StudioView::UpdateFloat(plUiDockWorkspace::Event event, std::uint32_t panel)
{
  auto& app = m_Showcase.m_App;
  using Event = plUiDockWorkspace::Event;
  // Present the first drag frame before doing any native work. A direct dock never
  // creates a tool. Once a target is hot, keep its preview unobstructed.
  if (event == Event::Started)
  {
    app.RequestRedraw();
    return;
  }
  if (event == Event::Moving && m_Dock.GetZone() != plUiDockZone::Float)
  {
    if (m_bTransient)
      app.GetToolWindow()->HideTool();
    return;
  }
  if ((event == Event::Moving || event == Event::Floated) && app.CanOpenToolWindow())
  {
    m_bTransient = true;
    Detach(panel);
    if (m_bWindowError)
      m_bTransient = false;
  }
  if (!m_bTransient)
    return;
  if (event == Event::Cancelled || event == Event::Docked)
  {
    app.CloseToolWindow();
    m_bTransient = false;
    m_uiDetached = plUiInvalidIndex;
    return;
  }
  const auto point = app.GetWindow().GetPointerScreen();
  app.GetToolWindow()->MoveTool(point + plUiVec2(12, 12) * app.GetWindow().GetDpiScale(), event == Event::Floated);
  if (event == Event::Floated)
    m_bTransient = false;
}
#endif

void StudioView::Draw(const plUiRect& area, float dt)
{
  auto& app = m_Showcase.m_App;
  auto& ui = m_Ui;
  const auto& t = ui.GetTheme();
  if (!app.HasToolWindow())
  {
    if (m_Dock.FromTool())
      m_Dock.Cancel();
    m_uiDetached = plUiInvalidIndex;
    m_bTransient = false;
  }
  if (m_bPlaying)
  {
    m_Time.m_fTime = plUiMath::Mod(m_Time.m_fTime + dt, kCueSeconds);
    ui.RequestRedraw();
    app.RedrawToolWindow();
  }
  m_Nodes[0].m_Color = m_Tracks[0].m_Color = t.m_Warning;
  m_Nodes[1].m_Color = m_Tracks[1].m_Color = t.m_bHighContrast ? t.m_Text : (t.m_bLight ? plUiColor8(20, 92, 165, 255) : plUiColor8(99, 185, 250, 255));
  m_Nodes[2].m_Color = t.m_TextDim;
  m_Nodes[3].m_Color = m_Tracks[3].m_Color = t.m_AccentInk;
  m_Tracks[2].m_Color = t.m_Success;
  plUiStringView shot = "Blackout";
  for (const auto& c : m_Shots)
    if (m_Time.m_fTime >= c.m_fStart && m_Time.m_fTime < c.m_fEnd)
      shot = c.m_sLabel;
  if (ui.Button(ui.GetId("undoCue"), {area.Right() - 474, area.y + 10, 72, 32}, "Undo", {.m_bDisabled = m_History.empty() || m_Time.IsEditing()}) ||
      (!ui.IsAnyPopupOpen() && !ui.IsTextInputFocused() && ui.GetInput().WasShortcutPressed(plUiKey::Z, plUiModifiers::Ctrl())))
    Undo();
  const float x = area.x + 16, y = area.y + 8;
  const float titleWidth = ui.MeasureTextWidth(plUiFontSlot::Display, "Night Tide", 23);
  ui.Label(plUiFontSlot::Display, {x, y, titleWidth + 4, 36}, "Night Tide", 23, t.m_Text);
  ui.Label(plUiFontSlot::Body, {x + titleWidth + 12, y, area.width - titleWidth - 436, 36}, m_bWindowError ? "Could not open window. Try Pop out again." : shot, 14, m_bWindowError ? t.m_Error : t.m_TextDim);
  char time[40];
  ui.Label(plUiFontSlot::Mono, {area.Right() - 390, y, 150, 36}, plUiString8::FormatTo(time, "{:05.2f} / 08.00 s", m_Time.m_fTime), 15, t.m_Text);
  if (ui.Button(ui.GetId("playCue"), {area.Right() - 238, y + 2, 92, 32}, m_bPlaying ? "Pause" : "Play", {.m_Style = plUiButtonStyle::Primary, .m_sIconPath = m_bPlaying ? plUiIcons::kStop : plUiIcons::kPlay}))
    TogglePlayback();
  if (ui.Button(ui.GetId("resetDock"), {area.Right() - 136, y + 2, 120, 32}, "Reset layout"))
  {
    app.CloseToolWindow();
    ResetLayout();
  }
  const plUiRect workspace(x, y + 45, area.width - 32, area.height - 65);
  using Event = plUiDockWorkspace::Event;
#if PLUI_PLATFORM_WINDOWS
  const auto panel = m_Dock.Dragged();
#endif
  const auto event = m_Dock.Track(ui, ui.GetId("dockGrip"), ui.GetInput().m_vMousePos, false);
#if PLUI_PLATFORM_WINDOWS
  UpdateFloat(event, panel);
#else
  (void)event;
#endif
  m_Dock.Layout(ui, ui.GetId("studioDock"), workspace);
  if (area.width >= 1120 && !m_bWindowError)
  {
    constexpr plUiStringView hints[] = {"Drag a pin to empty space to create a node.", "Select a node or key to inspect its values.",
      "Drag circles for keys and squares for tangents.", "Set each channel trim between 0 and 1.", "Drag clips or trim edges. Middle-drag to pan."};
    plUiStringView hint = app.CanOpenToolWindow() ? "Drag a title to float or dock." : "Drag a title to split or group tabs.";
    for (const auto& p : m_Dock.Panes())
      if (!p.m_Tabs.empty() && p.m_uiActive != m_uiDetached && ui.Hit(plUiDock::Body({p.m_Rect, p.m_uiActive}), ui.GetInput().m_vMousePos))
        hint = hints[p.m_uiActive];
    if (m_Dock.IsMoving())
      hint = "Edges split   /   Centre tabs   /   Esc cancels";
    ui.Label(plUiFontSlot::Body, {x + 340, y, area.width - 840, 36}, hint, 13, t.m_TextFaint, plUiTextHAlign::Center);
  }
  const auto result = m_Dock.Headers(ui, kPanelNames, app.CanOpenToolWindow(), m_uiDetached);
  if (result.m_bReturn)
    app.CloseToolWindow();
  if (result.m_uiTearOff != plUiInvalidIndex)
    Detach(result.m_uiTearOff);
  for (const auto& p : m_Dock.Panes())
    if (!p.m_Tabs.empty() && p.m_uiActive != m_uiDetached)
      PanelBody(ui, p.m_uiActive, plUiDock::Body({p.m_Rect, p.m_uiActive}));
  m_Dock.Preview(ui, kPanelNames, m_Dock.FromTool());
}
