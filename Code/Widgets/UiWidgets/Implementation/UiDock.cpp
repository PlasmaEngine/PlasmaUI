// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiDock.h>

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
