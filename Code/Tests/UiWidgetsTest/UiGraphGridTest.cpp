// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiNodeGraph.h>
#include <UiWidgets/UiPropertyGrid.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>
#include <UiWidgetsTest/UiWidgetsTestPCH.h>

PLUI_CREATE_SIMPLE_TEST(UiWidgets, GraphLinkGesture)
{
  plUiWidgetsTestHarness h;
  plUiNodeGraphState state;
  plUiGraphNode nodes[] = {{{20, 20}, "A", "", h.GetTheme().m_Text}, {{300, 20}, "B", "", h.GetTheme().m_Text}};
  plUiArray<plUiGraphLink> links;
  auto draw = [&](plUiContext& ui)
  { plUiNodeGraph::Draw(ui, 11, {0, 0, 500, 200}, state, nodes, links); };
  h.Click({320, 40}, draw);
  PLUI_TEST_INT(state.m_uiSelected, 1);
  for (int i = 0; i < 2; ++i)
  {
    h.MoveMouse({168, 50});
    h.Press();
    h.Frame(draw);
    h.MoveMouse({300, 50});
    h.Release();
    h.Frame(draw);
    PLUI_TEST_INT(links.size(), 1 - i);
  }
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, PropertyGridBindings)
{
  plUiWidgetsTestHarness h;
  bool enabled = false;
  plUiTextEditState name;
  auto draw = [&](plUiContext& ui)
  {
    plUiPropertyGrid grid(ui, 20, {0, 0, 300, 100});
    grid.Row("Enabled", enabled);
    grid.Row("Name", name);
  };
  h.Click({134, 18}, draw);
  PLUI_TEST_BOOL(enabled);
  h.Click({134, 54}, draw);
  h.Type("Rig");
  h.Frame(draw);
  PLUI_TEST_STRING(name.m_sText, "Rig");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, EmptySocketDrop)
{
  plUiWidgetsTestHarness h;
  plUiNodeGraphState state;
  state.m_Canvas.m_vPan = {10, 10};
  state.m_Canvas.m_fZoom = 1.5f;
  plUiGraphNode nodes[] = {{{20, 20}, "A", "", h.GetTheme().m_Text, true, true, 1, 2}, {{300, 20}, "B", "", h.GetTheme().m_Text, true, true, 1, 1}};
  plUiArray<plUiGraphLink> links;
  plUiNodeGraphResult result;
  auto draw = [&](plUiContext& ui)
  { result = plUiNodeGraph::Draw(ui, 11, {10, 20, 730, 320}, state, nodes, links); };
  auto drag = [&](float x, plUiVec2 end, bool cancel = false)
  {
    h.MoveMouse({x, 80});
    h.Press();
    h.Frame(draw);
    h.MoveMouse(end);
    if (cancel)
      h.Key(plUiKey::Escape);
    h.Release();
    h.Frame(draw);
  };
  drag(247, {310, 200});
  PLUI_TEST_BOOL(result.m_Drop.m_uiNode == 0 && result.m_Drop.m_bFromOutput && result.m_Drop.m_uiType == 2);
  PLUI_TEST_BOOL(result.m_Drop.m_vCanvas == plUiVec2(210, 130));
  drag(445, {310, 200});
  PLUI_TEST_BOOL(result.m_Drop.m_uiNode == 1 && !result.m_Drop.m_bFromOutput);
  for (auto end : {plUiVec2(445, 80), plUiVec2(480, 70), plUiVec2(780, 200)})
  {
    drag(247, end);
    PLUI_TEST_BOOL(result.m_Drop.m_uiNode == plUiInvalidIndex && links.empty());
  }
  drag(247, {310, 200}, true);
  PLUI_TEST_BOOL(result.m_Drop.m_uiNode == plUiInvalidIndex && links.empty());
  nodes[1].m_uiInputType = 2;
  drag(445, {247, 80});
  PLUI_TEST_BOOL(links.size() == 1 && result.m_Drop.m_uiNode == plUiInvalidIndex);
  drag(247, {350, 80});
  PLUI_TEST_BOOL(result.m_Drop.m_uiNode == plUiInvalidIndex);
}
