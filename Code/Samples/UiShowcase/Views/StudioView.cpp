// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiWidgets/UiPropertyGrid.h>
#include <cmath>

namespace
{
  constexpr float kCueSeconds = 8;
  constexpr plUiStringView kPanelNames[] = {"Signal patch", "Properties", "Output levels", "Trim script", "Cue timeline"};
  constexpr plUiStringView kDefaultTrim = "// Channel trim, 0 to 1\nfloat amber = 0.95;\nfloat blue = 0.80;";

  // Store proportions so the layout follows the window after a manual resize.
  plUiSplitterResult StudioSplit(plUiContext& ui, plUiStringView name, plUiRect r, float& ratio, bool vertical, float minA, float minB, float home)
  {
    const float size = vertical ? r.width : r.height;
    float offset = std::round(size * ratio);
    auto result = ui.Splitter(ui.GetId(name), r, offset, {vertical, minA, minB, size * home});
    if (result.m_bChanged && size > 0)
      ratio = offset / size;
    return result;
  }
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
  }
  m_Tracks[0].m_Keys = m_Keys[0];
  m_Tracks[1].m_Keys = m_Keys[1];
  m_Code.m_Edit.SetText(kDefaultTrim);
}

void StudioView::ResetLayout()
{
  for (std::uint32_t i = 0; i < Count; ++i)
    m_Slots[i].m_uiPanel = i;
  m_fColumns = .65f;
  m_fRows = .54f;
  m_fRightRows = .54f;
  m_fUpper = .78f;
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
  const auto& f = m_Fixtures[node];
  if (!f.m_bEnabled)
    return 0;
  float level = 0;
  if (node < 2)
    level = m_Tracks[node].Evaluate(time) * m_fTrim[node];
  else
  {
    // Only the two source nodes and the submaster have outputs. The submaster cannot feed itself.
    for (const auto& link : m_Links)
      if (link.m_uiTarget == node && link.m_uiSource < node)
        level += Level(link.m_uiSource, time);
  }
  return plUiMath::Min(100.f, level * f.m_fGain * .01f);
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
    char detail[4][48];
    const char* channel[] = {"Ch 01", "Ch 02", "Bus A", "U 01"};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
      auto& n = m_Nodes[i];
      n.m_sTitle = m_Fixtures[i].m_Name.m_sText;
      n.m_sDetail = m_Fixtures[i].m_bEnabled ? plUiString8::FormatTo(detail[i], "{}   {:3.0f}%", channel[i], Level(i, m_Time.m_fTime)) : plUiStringView("Muted");
    }
    const auto old = m_Graph.m_uiSelected;
    const auto result = plUiNodeGraph::Draw(ui, ui.GetId("graph"), r, m_Graph, m_Nodes, m_Links);
    changed = result.m_bLinksChanged || old != m_Graph.m_uiSelected;
    resample = result.m_bLinksChanged;
    if (old != m_Graph.m_uiSelected)
      m_Time.m_uiKey = plUiInvalidIndex;
    for (auto& n : m_Nodes)
      n.m_sDetail = {};
  }
  else if (panel == Inspector)
  {
    const auto i = m_Graph.m_uiSelected;
    auto& f = m_Fixtures[i];
    const bool keyed = i < 2 && m_Time.m_uiTrack == i && m_Time.m_uiKey < 7;
    const float rows = keyed ? 150.f : 114.f;
    const auto p = ui.BeginScrollArea(ui.GetId("fields"), r, rows + 42, m_fInspectorScroll, {.m_bFrame = false});
    {
      plUiPropertyGrid grid(ui, ui.GetId(i), {p.x + 4, p.y + 2, r.width - 18, 148});
      changed |= grid.Row("Fixture", f.m_Name, {.m_sPlaceholder = {}, .m_uiMaxLength = 16});
      changed |= grid.Row("Enabled", f.m_bEnabled);
      const plUiSpinBoxOptions percent = {.m_fMin = 0, .m_fMax = 100, .m_fStep = 5, .m_uiDecimals = 0, .m_sSuffix = "%"};
      changed |= grid.Row("Intensity", f.m_fGain, f.m_GainEdit, percent);
      if (keyed)
        changed |= grid.Row("Key level", m_Keys[i][m_Time.m_uiKey].m_fValue, m_KeyEdit, percent);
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
  else if (panel == Levels)
  {
    if (m_bDirty)
      UpdateOutput();
    plUiChartSeries series[] = {{"Amber", m_Nodes[0].m_Color, m_Samples[0]}, {"Blue", m_Nodes[1].m_Color, m_Samples[1]}, {"DMX", m_Nodes[3].m_Color, m_Samples[2]}};
    float cursor = m_Time.m_fTime / kCueSeconds;
    if (plUiChart::Draw(ui, ui.GetId("output"), r.GetGrown(-4), cursor, series, {0, 100, "%"}))
    {
      m_Time.m_fTime = cursor * kCueSeconds;
      m_bPlaying = false;
      changed = true;
    }
  }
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
  else if (panel == Cues)
  {
    const auto result = plUiTimeline::Draw(ui, ui.GetId("time"), r.GetGrown(-4), m_Time, m_Tracks, kCueSeconds, .05f);
    resample = result.m_bMovedKey;
    if (result.m_bScrubbed)
    {
      m_bPlaying = false;
      if (m_Time.m_uiKey != plUiInvalidIndex)
        m_Graph.m_uiSelected = m_Time.m_uiTrack;
      changed = true;
    }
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
  auto& app = m_Showcase.m_App;
  auto draw = [this, panel](plUiContext& ui, const plUiRect& client)
  {
    ui.Label(plUiFontSlot::SemiBold, {12, 0, client.width - 108, 38}, kPanelNames[panel], 14, ui.GetTheme().m_Text);
    if (ui.Button(ui.GetId("return"), {client.Right() - 86, 5, 78, 28}, "Dock", {.m_Style = plUiButtonStyle::Primary}))
      m_Showcase.m_App.CloseToolWindow();
    PanelBody(ui, panel, {0, 38, client.width, client.height - 38});
  };
  m_bWindowError = app.OpenToolWindow(desc, draw).Failed();
  if (!m_bWindowError)
    m_uiDetached = panel;
}

void StudioView::Draw(const plUiRect& area, float dt)
{
  auto& app = m_Showcase.m_App;
  auto& ui = m_Ui;
  const auto& t = ui.GetTheme();
  if (!app.HasToolWindow())
    m_uiDetached = plUiInvalidIndex;
  if (m_bPlaying)
  {
    m_Time.m_fTime = plUiMath::Mod(m_Time.m_fTime + dt, kCueSeconds);
    ui.RequestRedraw();
    app.RedrawToolWindow();
  }
  m_Nodes[0].m_Color = m_Tracks[0].m_Color = t.m_Warning;
  m_Nodes[1].m_Color = m_Tracks[1].m_Color = t.m_bHighContrast ? t.m_Text : (t.m_bLight ? plUiColor8(20, 92, 165, 255) : plUiColor8(99, 185, 250, 255));
  m_Nodes[2].m_Color = t.m_TextDim;
  m_Nodes[3].m_Color = t.m_AccentInk;
  const float x = area.x + 16, y = area.y + 8;
  const float titleWidth = ui.MeasureTextWidth(plUiFontSlot::Display, "Night Tide", 23);
  ui.Label(plUiFontSlot::Display, {x, y, titleWidth + 4, 36}, "Night Tide", 23, t.m_Text);
  ui.Label(plUiFontSlot::Body, {x + titleWidth + 12, y, area.width - titleWidth - 436, 36}, m_bWindowError ? "Could not open window. Try Pop out again." : "Pier stage   /   Lighting cue 04", 14, m_bWindowError ? t.m_Error : t.m_TextDim);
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
  auto rows = StudioSplit(ui, "timelineSplit", workspace, m_fUpper, false, 320, 100, .78f);
  auto columns = StudioSplit(ui, "studioColumns", rows.m_A, m_fColumns, true, 380, 310, .65f);
  auto left = StudioSplit(ui, "patchSplit", columns.m_A, m_fRows, false, 150, 146, .54f);
  auto right = StudioSplit(ui, "propertySplit", columns.m_B, m_fRightRows, false, 150, 146, .54f);
  m_Slots[0].m_Rect = left.m_A;
  m_Slots[1].m_Rect = right.m_A;
  m_Slots[2].m_Rect = left.m_B;
  m_Slots[3].m_Rect = right.m_B;
  m_Slots[4].m_Rect = rows.m_B;
  if (area.width >= 1120 && !m_bWindowError)
  {
    constexpr plUiStringView hints[] = {"Drag between sockets to add or remove a cable.", "Select a node or key to inspect its values.",
      "Drag across the chart to scrub the cue.", "Set each channel trim between 0 and 1.", "Drag a diamond to retime it in 50 ms steps."};
    plUiStringView hint = "Drag panel titles to swap positions.";
    for (const auto& slot : m_Slots)
      if (slot.m_uiPanel != m_uiDetached && ui.Hit(plUiDock::Body(slot), ui.GetInput().m_vMousePos))
        hint = hints[slot.m_uiPanel];
    ui.Label(plUiFontSlot::Body, {x + 340, y, area.width - 770, 36}, hint, 13, t.m_TextFaint, plUiTextHAlign::Center);
  }
  const auto result = plUiDock::Draw(ui, ui.GetId("studioDock"), m_Slots, kPanelNames, app.CanOpenToolWindow(), m_uiDetached);
  if (result.m_bReturn)
    app.CloseToolWindow();
  if (result.m_uiTearOff != plUiInvalidIndex)
    Detach(result.m_uiTearOff);
  for (const auto& slot : m_Slots)
    if (slot.m_uiPanel != m_uiDetached)
      PanelBody(ui, slot.m_uiPanel, plUiDock::Body(slot));
}
