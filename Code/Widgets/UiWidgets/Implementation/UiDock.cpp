// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiDock.h>
#include <cmath>

plUiRect plUiDock::Body(const plUiDockSlot& slot)
{
  const auto& r = slot.m_Rect;
  return {r.x, r.y + kHeaderHeight, r.width, plUiMath::Max(0.f, r.height - kHeaderHeight)};
}

plUiDockResult plUiDock::Draw(plUiContext& ui, plUiId id, plUiSpan<plUiDockSlot> slots, plUiSpan<const plUiStringView> titles, bool canDetach, std::uint32_t detached)
{
  plUiDockResult result;
  auto& b = ui.GetBuilder();
  const auto& t = ui.GetTheme();
  const auto& in = ui.GetInput();
  ui.PushId(id);
  plUiDockSlot* dragged = nullptr;
  plUiDockSlot* target = nullptr;
  for (auto& slot : slots)
  {
    const auto& r = slot.m_Rect;
    const auto panel = slot.m_uiPanel;
    if (panel >= titles.size() || r.width < 80 || r.height < kHeaderHeight)
      continue;
    ui.PushId(panel);
    const bool away = panel == detached;
    const bool button = away || (canDetach && detached == plUiInvalidIndex);
    const plUiRect grip(r.x, r.y, r.width - (button ? 74.f : 0.f), kHeaderHeight);
    const auto handle = ui.GetId("##grip");
    if (ui.IsHot(grip))
      ui.BeginDrag(handle);
    if (ui.IsDragging(handle))
      dragged = &slot;
    if (plUiContext::Hit(r, in.m_vMousePos))
      target = &slot;
    b.AddRect(r, t.m_Surface);
    b.AddRect({r.x, r.y, r.width, kHeaderHeight}, ui.IsHot(grip) || dragged == &slot ? t.m_LineStrong : t.m_Raised);
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 2; ++j)
        b.AddRect({r.x + 9 + j * 4.f, r.y + 10 + i * 5.f, 2, 2}, t.m_TextFaint);
    ui.Label(plUiFontSlot::SemiBold, {r.x + 24, r.y, grip.width - 24, kHeaderHeight}, titles[panel], 13, t.m_Text);
    if (button && ui.Button(ui.GetId("##float"), {r.Right() - 72, r.y + 3, 68, 26}, away ? "Dock" : "Pop out", {.m_Style = plUiButtonStyle::Quiet}))
    {
      if (away)
        result.m_bReturn = true;
      else
        result.m_uiTearOff = panel;
    }
    if (away)
      ui.Label(plUiFontSlot::Body, Body(slot), "Open in a separate window", 14, t.m_TextDim, plUiTextHAlign::Center);
    ui.PopId();
  }
  if (dragged)
  {
    ui.SetCursor(plUiCursor::Move);
    if (target && target != dragged)
      b.AddRectOutline({target->m_Rect.x, target->m_Rect.y, target->m_Rect.width, kHeaderHeight}, t.m_AccentInk, 3);
    if (in.WasButtonReleased(plUiMouseButton::Left))
    {
      if (target && target != dragged)
      {
        std::swap(target->m_uiPanel, dragged->m_uiPanel);
        result.m_bReordered = true;
      }
      else if (!target && canDetach && detached == plUiInvalidIndex)
        result.m_uiTearOff = dragged->m_uiPanel;
      ui.EndDrag(ui.GetActiveId());
      ui.RequestRedraw();
    }
  }
  ui.PopId();
  return result;
}

using Workspace = plUiDockWorkspace;
using Zone = plUiDockZone;
using DockIndex = Workspace::Index;

DockIndex Workspace::Allocate()
{
  for (Index i = 0; i < m_Panes.size(); ++i)
    if (m_Panes[i].m_Tabs.empty() && m_Panes[i].m_uiFirst == plUiInvalidIndex)
      return i;
  m_Panes.emplace_back();
  return Index(m_Panes.size() - 1);
}
DockIndex Workspace::Panel(Index panel)
{
  auto i = Allocate();
  m_Panes[i].m_Tabs.push_back(panel);
  m_Panes[i].m_uiActive = panel;
  return m_uiRoot = i;
}
DockIndex Workspace::Split(Index first, Index second, bool vertical, float ratio)
{
  auto i = Allocate();
  auto& p = m_Panes[i];
  p.m_uiFirst = first;
  p.m_uiSecond = second;
  p.m_bVertical = vertical;
  p.m_fRatio = p.m_fHome = ratio;
  return m_uiRoot = i;
}
DockIndex Workspace::Find(Index panel) const
{
  for (Index i = 0; i < m_Panes.size(); ++i)
    for (auto tab : m_Panes[i].m_Tabs)
      if (tab == panel)
        return i;
  return plUiInvalidIndex;
}
void Workspace::Place()
{
  const auto source = Find(m_uiDragged);
  auto& p = m_Panes[source];
  const auto targetPanel = m_Panes[m_uiTarget].m_uiActive;
  for (auto it = p.m_Tabs.begin(); it != p.m_Tabs.end(); ++it)
    if (*it == m_uiDragged)
    {
      p.m_Tabs.erase(it);
      break;
    }
  if (p.m_Tabs.empty())
  {
    // Promote the sibling in place, then resolve the target again by panel identity.
    for (auto& parent : m_Panes)
      if (parent.m_uiFirst == source || parent.m_uiSecond == source)
      {
        const auto sibling = parent.m_uiFirst == source ? parent.m_uiSecond : parent.m_uiFirst;
        parent = std::move(m_Panes[sibling]);
        m_Panes[sibling] = Pane{};
        p = Pane{};
        break;
      }
  }
  else if (p.m_uiActive == m_uiDragged)
    p.m_uiActive = p.m_Tabs.front();
  auto target = source == m_uiTarget ? source : Find(targetPanel);
  if (m_Zone == Zone::Tab)
  {
    m_Panes[target].m_Tabs.push_back(m_uiDragged);
    m_Panes[target].m_uiActive = m_uiDragged;
    return;
  }
  const auto root = m_uiRoot;
  auto added = Panel(m_uiDragged);
  auto old = Allocate();
  m_Panes[old] = std::move(m_Panes[target]);
  auto& split = m_Panes[target];
  split = Pane{};
  const bool before = m_Zone == Zone::Left || m_Zone == Zone::Top;
  split.m_uiFirst = before ? added : old;
  split.m_uiSecond = before ? old : added;
  split.m_bVertical = m_Zone == Zone::Left || m_Zone == Zone::Right;
  m_uiRoot = root;
}
void Workspace::Arrange(plUiContext* ui, Index index, plUiRect r)
{
  auto& p = m_Panes[index];
  p.m_Rect = r;
  if (p.m_uiFirst == plUiInvalidIndex)
    return;
  const bool v = p.m_bVertical;
  const float size = v ? r.width : r.height;
  const float avail = plUiMath::Max(0.f, size - m_fGap);
  const float min = plUiMath::Min(avail * .5f, v ? 235.f : 115.f);
  float offset = plUiMath::Clamp(std::round(size * p.m_fRatio), min, avail - min);
  if (ui)
  {
    auto split = ui->Splitter(ui->GetId(index), r, offset, {v, min, min, size * p.m_fHome});
    if (split.m_bChanged && size > 0)
      p.m_fRatio = offset / size;
  }
  auto a = r, b = r;
  if (v)
  {
    a.width = offset;
    b.x += offset + m_fGap;
    b.width = avail - offset;
  }
  else
  {
    a.height = offset;
    b.y += offset + m_fGap;
    b.height = avail - offset;
  }
  Arrange(ui, p.m_uiFirst, a);
  Arrange(ui, p.m_uiSecond, b);
}
void Workspace::Layout(plUiContext& ui, plUiId id, plUiRect rect)
{
  m_fGap = ui.GetTheme().m_fSplitterThickness;
  ui.PushId(id);
  if (m_uiRoot != plUiInvalidIndex)
    Arrange(&ui, m_uiRoot, rect);
  ui.PopId();
}
void Workspace::Begin(Index panel, plUiVec2 pointer, bool floating)
{
  m_uiDragged = panel;
  m_vPress = pointer;
  m_bFloating = floating;
  m_bMoving = false;
}
void Workspace::Cancel()
{
  m_uiDragged = m_uiTarget = plUiInvalidIndex;
  m_bFloating = m_bMoving = false;
  m_Zone = Zone::Float;
}
Workspace::Event Workspace::Track(plUiContext& ui, plUiId id, plUiVec2 point, bool floating)
{
  if (m_uiDragged == plUiInvalidIndex || floating != m_bFloating)
    return Event::None;
  const auto& in = ui.GetInput();
  auto finish = [&](Event event)
  {
    Cancel();
    ui.EndDrag(id);
    ui.RequestRedraw();
    return event;
  };
  if (!ui.IsDragging(id) || in.m_bPointerCancelled || !in.m_bWindowFocused || in.WasKeyPressed(plUiKey::Escape) || ui.IsAnyPopupOpen())
    return finish(Event::Cancelled);
  const bool release = in.WasButtonReleased(plUiMouseButton::Left);
  const bool started = !m_bMoving;
  if (started && (point - m_vPress).GetLengthSquared() < 25)
    return release ? finish(Event::None) : Event::None;
  m_vPoint = point;
  m_bMoving = true;
  ui.SetCursor(plUiCursor::Move);
  m_uiTarget = plUiInvalidIndex;
  m_Zone = Zone::Float;
  for (Index i = 0; i < m_Panes.size(); ++i)
  {
    const auto& p = m_Panes[i];
    const auto r = p.m_Rect;
    if (p.m_Tabs.empty() || !ui.Hit(r, point))
      continue;
    const float u = (point.x - r.x) / r.width, v = (point.y - r.y) / r.height;
    Zone zone = Zone::Tab;
    if (point.y >= r.y + plUiDock::kHeaderHeight)
    {
      if (r.width >= 480 && u < .22f)
        zone = Zone::Left;
      else if (r.width >= 480 && u > .78f)
        zone = Zone::Right;
      else if (r.height >= 238 && v < .25f)
        zone = Zone::Top;
      else if (r.height >= 238 && v > .75f)
        zone = Zone::Bottom;
    }
    if (i == Find(m_uiDragged))
    {
      if (p.m_Tabs.size() == 1 || zone == Zone::Tab)
      {
        if (floating && point.y < r.y + plUiDock::kHeaderHeight)
        {
          m_uiTarget = i;
          m_Zone = Zone::Tab;
        }
        break;
      }
    }
    m_uiTarget = i;
    m_Zone = zone;
    break;
  }
  if (!release)
    return started ? Event::Started : Event::Moving;
  if (m_uiTarget == plUiInvalidIndex)
    return finish(Event::Floated);
  if (m_uiTarget != Find(m_uiDragged) || m_Zone != Zone::Tab)
    Place();
  return finish(Event::Docked);
}

plUiDockResult Workspace::Headers(plUiContext& ui, plUiSpan<const plUiStringView> names, bool native, Index detached)
{
  plUiDockResult result;
  auto& b = ui.GetBuilder();
  const auto& t = ui.GetTheme();
  auto grip = ui.GetId("dockGrip");
  for (auto& p : m_Panes)
  {
    auto r = p.m_Rect;
    if (p.m_Tabs.empty() || r.width < 80 || r.height < 32)
      continue;
    b.AddRect(r, t.m_Surface);
    b.AddRect({r.x, r.y, r.width, 32}, t.m_Raised);
    const bool away = p.m_uiActive == detached;
    const bool button = native || away;
    const float w = (r.width - (button ? 74 : 0)) / p.m_Tabs.size();
    float x = r.x;
    for (auto panel : p.m_Tabs)
    {
      plUiRect tab(x, r.y, w, 32);
      const bool hot = ui.IsHot(tab);
      if (hot && ui.BeginDrag(grip))
      {
        p.m_uiActive = panel;
        if (panel != detached)
          Begin(panel, ui.GetInput().m_vMousePos, false);
      }
      const bool active = panel == p.m_uiActive;
      if (hot || (active && p.m_Tabs.size() > 1))
        b.AddRect(tab, t.m_LineStrong);
      if (active && p.m_Tabs.size() > 1)
        b.AddRect({x, r.y + 30, w, 2}, t.m_AccentInk);
      for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
          b.AddRect({x + 8 + j * 4.f, r.y + 10 + i * 5.f, 2, 2}, t.m_TextFaint);
      ui.Label(plUiFontSlot::SemiBold, {x + 22, r.y, w - 24, 32}, names[panel], 13, active ? t.m_Text : t.m_TextDim);
      x += w;
    }
    ui.PushId(p.m_uiActive);
    if (button && ui.Button(ui.GetId("float"), {r.Right() - 72, r.y + 3, 68, 26}, away ? "Dock" : "Pop out", {.m_Style = plUiButtonStyle::Quiet}))
    {
      if (away)
        result.m_bReturn = true;
      else
        result.m_uiTearOff = p.m_uiActive;
    }
    if (away)
      ui.Label(plUiFontSlot::Body, plUiDock::Body({r, detached}), "Floating   /   Drop on title to return", 13, t.m_TextDim, plUiTextHAlign::Center);
    ui.PopId();
  }
  return result;
}

void Workspace::Preview(plUiContext& ui, plUiSpan<const plUiStringView> names, bool native) const
{
  if (!m_bMoving)
    return;
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  if (m_uiTarget != plUiInvalidIndex)
  {
    auto proposed = *this;
    if (m_uiTarget != Find(m_uiDragged) || m_Zone != Zone::Tab)
      proposed.Place();
    proposed.Arrange(nullptr, proposed.m_uiRoot, m_Panes[m_uiRoot].m_Rect);
    auto dest = proposed.m_Panes[proposed.Find(m_uiDragged)].m_Rect;
    auto target = m_Panes[m_uiTarget].m_Rect;
    auto tint = t.m_AccentInk;
    tint.a = 48;
    b.AddRect(dest, tint);
    b.AddRectOutline(dest, t.m_AccentInk, 3);
    b.AddRectOutline(target.GetGrown(-5), t.m_Text, 1);
    const char* labels[] = {"Float", "Dock as tab", "Split left", "Split right", "Split above", "Split below"};
    char text[96];
    const auto label = plUiString8::FormatTo(text, "{}   /   {}", labels[int(m_Zone)], names[m_uiDragged]);
    const float width = plUiMath::Min(target.width - 12, ui.MeasureTextWidth(plUiFontSlot::SemiBold, label, 13) + 24);
    plUiRect tag(target.x + 6, target.y + 5, width, 26);
    b.AddRect(tag, t.m_Surface, 4);
    b.AddRectOutline(tag, t.m_AccentInk, 2, 4);
    ui.Label(plUiFontSlot::SemiBold, tag, label, 13, t.m_AccentInk, plUiTextHAlign::Center);
  }
  if (!native)
  {
    const auto viewport = ui.GetViewport();
    const float x = plUiMath::Clamp(m_vPoint.x + 12, viewport.x, plUiMath::Max(viewport.x, viewport.Right() - 196));
    const float y = plUiMath::Clamp(m_vPoint.y + 12, viewport.y, plUiMath::Max(viewport.y, viewport.Bottom() - 44));
    plUiRect ghost(x, y, 194, 42);
    b.AddRect(ghost, t.m_Raised, 5);
    b.AddRectOutline(ghost, t.m_AccentInk, 2, 5);
    ui.Label(plUiFontSlot::SemiBold, ghost, names[m_uiDragged], 14, t.m_Text, plUiTextHAlign::Center);
  }
}
