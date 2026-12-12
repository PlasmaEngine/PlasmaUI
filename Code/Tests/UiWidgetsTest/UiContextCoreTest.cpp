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

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CustomDragAndFocusQueries)
{
  plUiWidgetsTestHarness h;
  constexpr plUiId kKnob = 0x4B4E4F42u;
  const plUiRect knobRect(10, 10, 40, 40);
  bool bButtonClicked = false;

  // A custom widget that drags while its button is held, beside a button that must not react meanwhile.
  bool bStarted = false;
  auto frame = [&](plUiContext& ui) {
    if (ui.IsHot(knobRect))
      bStarted |= ui.BeginDrag(kKnob);
    if (ui.Button(ui.GetId("Other"), plUiRect(100, 10, 80, 30), "Other"))
      bButtonClicked = true;
  };

  // No press, no drag.
  h.MoveMouse(plUiVec2(20, 20));
  h.Frame(frame);
  PLUI_TEST_BOOL(!bStarted && !h.Ui().IsDragging(kKnob));

  h.Press();
  h.Frame(frame);
  PLUI_TEST_BOOL(bStarted && h.Ui().IsDragging(kKnob) && h.Ui().GetActiveId() == kKnob);

  // Dragged over the button and released there: the button ignores it, and the drag ends with the release.
  h.MoveMouse(plUiVec2(120, 20));
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsDragging(kKnob));
  h.Release();
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(!bButtonClicked);
  PLUI_TEST_BOOL(!h.Ui().IsDragging(kKnob));

  // EndDrag() ends it before the release; another id cannot end it.
  bStarted = false;
  h.MoveMouse(plUiVec2(20, 20));
  h.Press();
  h.Frame(frame);
  PLUI_TEST_BOOL(bStarted);
  h.Ui().EndDrag(kKnob + 1);
  PLUI_TEST_BOOL(h.Ui().IsDragging(kKnob));
  h.Ui().EndDrag(kKnob);
  PLUI_TEST_BOOL(!h.Ui().IsDragging(kKnob));
  h.Release();
  h.Frame(frame);

  // Focus queries.
  PLUI_TEST_BOOL(!h.Ui().HasAnyFocus());
  h.Ui().SetFocus(kKnob);
  PLUI_TEST_BOOL(h.Ui().HasAnyFocus() && h.Ui().GetFocusId() == kKnob);
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  PLUI_TEST_BOOL(h.Ui().HasFocusedInput() && h.Ui().GetFocusedInputId() == kKnob);
  h.Ui().ClearFocusedInput();
  PLUI_SUPPRESS_DEPRECATED_END
  PLUI_TEST_BOOL(!h.Ui().HasAnyFocus());
}
