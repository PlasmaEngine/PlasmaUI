// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgetsTest/UiWidgetsTestHarness.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(UiWidgets);

PLUI_CREATE_SIMPLE_TEST(UiWidgets, IdsFocusAndClickOnRelease)
{
  plUiWidgetsTestHarness h;

  plUiId idA = 0, idB = 0;
  h.Frame([&](plUiContext& ui) {
    idA = ui.GetId("Button");
    ui.PushId("Panel");
    idB = ui.GetId("Button");
    ui.PopId();
  });
  PLUI_TEST_BOOL(idA != 0 && idB != 0 && idA != idB);

  // A click fires on release, and only when the release is over the widget.
  const plUiRect rect(10, 10, 100, 30);
  int iClicks = 0;
  auto button = [&](plUiContext& ui) {
    if (ui.ButtonBehavior(ui.GetId("B"), rect))
      ++iClicks;
  };
  h.MoveMouse(plUiVec2(20, 20));
  h.Press();
  h.Frame(button);
  PLUI_TEST_INT(iClicks, 0);
  h.Release();
  h.Frame(button);
  PLUI_TEST_INT(iClicks, 1);

  h.Press();
  h.Frame(button);
  h.MoveMouse(plUiVec2(500, 500));
  h.Release();
  h.Frame(button);
  PLUI_TEST_INT(iClicks, 1);

  // Tab walks the order the widgets registered last frame.
  auto stops = [&](plUiContext& ui) {
    ui.FocusTabStop(ui.GetId("One"));
    ui.FocusTabStop(ui.GetId("Two"));
  };
  h.Frame(stops);
  h.Key(plUiKey::Tab);
  h.Frame(stops);
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("One")));
  h.Key(plUiKey::Tab);
  h.Frame(stops);
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Two")));
  h.Key(plUiKey::Tab, false, true);
  h.Frame(stops);
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("One")));
}
