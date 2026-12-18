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
