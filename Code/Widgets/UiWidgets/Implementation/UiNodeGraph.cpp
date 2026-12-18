// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiNodeGraph.h>
#include <algorithm>

namespace
{
  // Match AddCurve's horizontal cubic. Only needed on a potential empty drop.
  bool HitsWire(plUiVec2 a, plUiVec2 b, plUiVec2 mouse)
  {
    const float dx = b.x - a.x;
    const float bend = std::copysign(plUiMath::Max(24.f, std::abs(dx) * .5f), dx);
    auto last = a;
    for (int i = 1; i <= 32; ++i)
    {
      float t = i / 32.f;
      auto p = a + (b - a) * (t * t * (3 - 2 * t)) + plUiVec2(3 * t * (1 - t) * (1 - 2 * t) * bend, 0);
      auto d = p - last;
      const float u = plUiMath::Clamp((mouse - last).Dot(d) / plUiMath::Max(.001f, d.GetLengthSquared()), 0.f, 1.f);
      if ((mouse - last - d * u).GetLengthSquared() <= 25)
        return true;
      last = p;
    }
    return false;
  }
} // namespace

plUiNodeGraphResult plUiNodeGraph::Draw(plUiContext& ui, plUiId id, const plUiRect& r, plUiNodeGraphState& state,
  plUiSpan<plUiGraphNode> nodes, plUiArray<plUiGraphLink>& links, plUiVec2 size)
{
  plUiNodeGraphResult result;
  const auto& in = ui.GetInput();
  const auto& t = ui.GetTheme();
  auto& b = ui.GetBuilder();
  const auto canvas = ui.BeginCanvas(id, r, state.m_Canvas, {.m_fGridPitch = 20});
  ui.PushId(id);
  auto socket = [&](const plUiGraphNode& n, bool output)
  {
    return canvas.ToScreen(n.m_vPosition + plUiVec2(output ? size.x : 0, size.y * .5f));
  };
  auto over = [&](const plUiGraphNode& n, bool output)
  {
    return (socket(n, output) - in.m_vMousePos).GetLengthSquared() <= 100 && plUiContext::Hit(r, in.m_vMousePos);
  };
  const plUiId cable = ui.GetId("##cable");
  auto& source = state.m_uiConnecting;
  if (!ui.IsDragging(cable) || source >= nodes.size())
    source = plUiInvalidIndex;
  if (ui.IsHot(r) && !ui.IsAnyPopupOpen() && !in.IsButtonDown(plUiMouseButton::Middle) && in.WasButtonPressed(plUiMouseButton::Left))
  {
    for (std::uint32_t i = 0; i < nodes.size(); ++i)
    {
      const auto& n = nodes[i];
      const bool out = n.m_bOutput && over(n, true);
      if ((out || (n.m_bInput && over(n, false))) && ui.BeginDrag(cable))
      {
        source = i;
        state.m_bFromOutput = out;
        break;
      }
    }
  }
  const bool forward = state.m_bFromOutput;
  const bool cancel = in.m_bPointerCancelled || !in.m_bWindowFocused || in.WasKeyPressed(plUiKey::Escape) || ui.IsAnyPopupOpen() || in.IsButtonDown(plUiMouseButton::Middle);
  if (source != plUiInvalidIndex && (cancel || in.WasButtonReleased(plUiMouseButton::Left)))
  {
    const auto type = forward ? nodes[source].m_uiOutputType : nodes[source].m_uiInputType;
    bool empty = !cancel && ui.Hit(r, in.m_vMousePos);
    for (std::uint32_t i = 0; !cancel && i < nodes.size(); ++i)
    {
      const auto& n = nodes[i];
      if (ui.Hit(canvas.ToScreen(plUiRect(n.m_vPosition, size)).GetGrown(3), in.m_vMousePos) || (n.m_bInput && over(n, false)) || (n.m_bOutput && over(n, true)))
        empty = false;
      if (i == source || !(forward ? n.m_bInput : n.m_bOutput) || !over(n, !forward))
        continue;
      const auto other = forward ? n.m_uiInputType : n.m_uiOutputType;
      if (type && other && type != other)
        break;
      const plUiGraphLink pair{forward ? source : i, forward ? i : source};
      auto it = std::find_if(links.begin(), links.end(), [&](const auto& link)
        { return link.m_uiSource == pair.m_uiSource && link.m_uiTarget == pair.m_uiTarget; });
      if (it != links.end())
        links.erase(it);
      else
        links.push_back(pair);
      result.m_bLinksChanged = true;
      break;
    }
    if (empty)
      for (const auto& link : links)
        if (link.m_uiSource < nodes.size() && link.m_uiTarget < nodes.size() && HitsWire(socket(nodes[link.m_uiSource], true), socket(nodes[link.m_uiTarget], false), in.m_vMousePos))
        {
          empty = false;
          break;
        }
    if (empty)
      result.m_Drop = {source, forward, type, canvas.ToCanvas(in.m_vMousePos), in.m_vMousePos};
    ui.EndDrag(cable);
    source = plUiInvalidIndex;
  }
  for (std::uint32_t i = 0; i < nodes.size(); ++i)
  {
    auto& n = nodes[i];
    ui.SetNextAccessName(n.m_sTitle);
    bool moving = false;
    if (ui.CanvasNode(ui.GetId(i), n.m_vPosition, size, nullptr, &moving))
      state.m_uiSelected = i;
    result.m_bMoved |= moving;
  }
  for (const auto& link : links)
  {
    if (link.m_uiSource >= nodes.size() || link.m_uiTarget >= nodes.size())
      continue;
    const auto& from = nodes[link.m_uiSource];
    const auto& to = nodes[link.m_uiTarget];
    b.AddCurve(socket(from, true), socket(to, false), from.m_Color, 2.5f);
  }
  if (source != plUiInvalidIndex)
    b.AddCurve(socket(nodes[source], forward), in.m_vMousePos, nodes[source].m_Color, 2.f, 5.f, 3.f);

  for (std::uint32_t i = 0; i < nodes.size(); ++i)
  {
    const auto& n = nodes[i];
    const auto box = canvas.ToScreen(plUiRect(n.m_vPosition.x, n.m_vPosition.y, size.x, size.y));
    if (box.x > r.Right() || box.Right() < r.x || box.y > r.Bottom() || box.Bottom() < r.y)
      continue;
    const float z = canvas.m_fZoom;
    const bool selected = i == state.m_uiSelected;
    b.AddRect(box, plUiTheme::Mix(t.m_Surface, n.m_Color, selected ? .17f : .055f), plUiTheme::Slant(8 * z));
    b.AddRectOutline(box, selected ? n.m_Color : t.m_LineStrong, selected ? 2.f : 1.f, plUiTheme::Slant(8 * z));
    const float x = box.x + 14 * z, w = box.width - 28 * z, y = box.y + box.height * .5f;
    ui.Label(plUiFontSlot::SemiBold, {x, y - 22 * z, w, 23 * z}, n.m_sTitle, 15 * z, t.m_Text);
    ui.Label(plUiFontSlot::Mono, {x, y + 1 * z, w, 20 * z}, n.m_sDetail, 12 * z, n.m_Color);
    for (bool output : {false, true})
    {
      if (output ? !n.m_bOutput : !n.m_bInput)
        continue;
      const auto pos = socket(n, output);
      const float d = over(n, output) ? 7.f : 5.f;
      b.AddRect({pos.x - d, pos.y - d, d * 2, d * 2}, n.m_Color, plUiTheme::Slant(d * .6f));
      if (!output)
        b.AddRect({pos.x - 2, pos.y - 2, 4, 4}, t.m_Field);
    }
  }
  ui.PopId();
  ui.EndCanvas();
  return result;
}
