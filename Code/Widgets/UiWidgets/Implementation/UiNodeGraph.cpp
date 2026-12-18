// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiNodeGraph.h>
#include <algorithm>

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
  if (ui.IsHot(r) && in.WasButtonPressed(plUiMouseButton::Left))
  {
    for (std::uint32_t i = 0; i < nodes.size(); ++i)
      if (nodes[i].m_bOutput && over(nodes[i], true) && ui.BeginDrag(cable))
      {
        source = i;
        break;
      }
  }
  if (source != plUiInvalidIndex && in.WasButtonReleased(plUiMouseButton::Left))
  {
    for (std::uint32_t i = 0; i < nodes.size(); ++i)
    {
      if (i == source || !nodes[i].m_bInput || !over(nodes[i], false))
        continue;
      auto it = std::find_if(links.begin(), links.end(), [&](const auto& link)
        { return link.m_uiSource == source && link.m_uiTarget == i; });
      if (it != links.end())
        links.erase(it);
      else
        links.push_back({source, i});
      result.m_bLinksChanged = true;
      break;
    }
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
    b.AddCurve(socket(nodes[source], true), in.m_vMousePos, nodes[source].m_Color, 2.f, 5.f, 3.f);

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
