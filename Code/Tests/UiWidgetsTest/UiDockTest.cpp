// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiDock.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>
#include <UiWidgetsTest/UiWidgetsTestPCH.h>

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DockSwapAndTearOff)
{
  plUiWidgetsTestHarness h;
  plUiDockSlot slots[] = {{{0, 0, 200, 100}, 0}, {{210, 0, 200, 100}, 1}};
  plUiStringView labels[] = {"Curve", "Input"};
  bool native = false;
  std::uint32_t detached = plUiInvalidIndex;
  plUiDockResult result;
  auto draw = [&](plUiContext& ui)
  { result = plUiDock::Draw(ui, 56, slots, labels, native, detached); };
  auto drag = [&](float x)
  {
    h.MoveMouse({20, 12});
    h.Press();
    h.Frame(draw);
    h.MoveMouse({x, 32});
    h.Release();
    h.Frame(draw);
  };
  drag(230);
  PLUI_TEST_BOOL(result.m_bReordered && slots[0].m_uiPanel == 1);
  drag(510);
  PLUI_TEST_BOOL(result.m_uiTearOff == plUiInvalidIndex);
  native = true;
  drag(510);
  PLUI_TEST_INT(result.m_uiTearOff, 1);
  detached = 1;
  h.Click({160, 14}, draw);
  PLUI_TEST_BOOL(result.m_bReturn);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DockPreviewTransaction)
{
  plUiWidgetsTestHarness h;
  plUiDockWorkspace dock;
  dock.Split(dock.Panel(0), dock.Panel(1), true);
  const plUiStringView names[] = {"A", "B"};
  using Event = plUiDockWorkspace::Event;
  Event event;
  auto draw = [&](plUiContext& ui)
  {
    dock.Layout(ui, 17, {0, 0, 1100, 500});
    dock.Headers(ui, names, true, plUiInvalidIndex);
    event = dock.Track(ui, ui.GetId("dockGrip"), ui.GetInput().m_vMousePos, false);
    dock.Preview(ui, names, false);
  };
  // Cross straight into another pane on the first move. No floating window or
  // release is needed to see the live target change under the same capture.
  h.MoveMouse({464, 10});
  h.Press();
  h.Frame(draw);
  h.MoveMouse({610, 180});
  h.Frame(draw);
  PLUI_TEST_BOOL(event == Event::Started && dock.GetZone() == plUiDockZone::Left && dock.IsMoving());
  const auto capture = h.Ui().GetActiveId();
  h.MoveMouse({815, 200});
  h.Frame(draw);
  PLUI_TEST_BOOL(capture != 0 && capture == h.Ui().GetActiveId() && dock.GetZone() == plUiDockZone::Tab);
  h.Input.m_bPointerCancelled = true;
  h.Release();
  h.Frame(draw);
  PLUI_TEST_BOOL(event == Event::Cancelled && !dock.IsMoving());

  h.MoveMouse({24, 10});
  h.Press();
  h.Frame(draw);
  h.MoveMouse({27, 10});
  h.Frame(draw);
  PLUI_TEST_BOOL(event == Event::None);
  h.MoveMouse({30, 10});
  h.Frame(draw);
  PLUI_TEST_BOOL(event == Event::Started);
  h.MoveMouse({610, 180});
  h.Frame(draw);
  PLUI_TEST_BOOL(dock.GetZone() == plUiDockZone::Left);
  h.Key(plUiKey::Escape);
  h.Frame(draw);
  PLUI_TEST_BOOL(event == Event::Cancelled);
  h.Release();
  h.Frame(draw);
  auto drag = [&](float x, float y)
  {
    h.MoveMouse({24, 10});
    h.Press();
    h.Frame(draw);
    h.MoveMouse({x, y});
    h.Frame(draw);
    h.Release();
    h.Frame(draw);
    PLUI_TEST_BOOL(event == Event::Docked);
    h.Frame(draw);
  };
  drag(815, 200);
  unsigned tabs = 0;
  for (const auto& p : dock.Panes())
    if (p.m_Tabs.size() == 2)
      ++tabs;
  PLUI_TEST_INT(tabs, 1);
  drag(550, 470);
  unsigned leaves = 0;
  for (const auto& p : dock.Panes())
    if (!p.m_Tabs.empty())
    {
      ++leaves;
      PLUI_TEST_BOOL(p.m_Rect.height <= 250);
    }
  PLUI_TEST_INT(leaves, 2);
}
