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
