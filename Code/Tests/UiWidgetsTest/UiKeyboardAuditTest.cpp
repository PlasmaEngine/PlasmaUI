// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiTextEdit.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Every interactive widget can be reached with Tab and used without a mouse, with the keys the WAI-ARIA authoring
// practices give its role: Enter and Space activate, arrows move within a composite, Home and End jump to its ends,
// and Escape closes whatever is open.

namespace
{
  /// Presses Tab until id has the focus. Returns false when a whole lap of the Tab order never reached it.
  template <typename FUNC>
  bool TabTo(plUiWidgetsTestHarness& ref_h, plUiId id, FUNC frame)
  {
    ref_h.Frame(frame);
    for (int i = 0; i < 24; ++i)
    {
      if (ref_h.Ui().HasFocus(id))
        return true;
      ref_h.Key(plUiKey::Tab);
      ref_h.Frame(frame);
    }
    return ref_h.Ui().HasFocus(id);
  }

  template <typename FUNC>
  void Press(plUiWidgetsTestHarness& ref_h, plUiKey key, FUNC frame, bool bCtrl = false, bool bShift = false)
  {
    ref_h.Key(key, bCtrl, bShift);
    ref_h.Frame(frame);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardButtonsAndToggles)
{
  plUiWidgetsTestHarness h;

  int iClicks = 0;
  int iLinks = 0;
  bool bToggle = false;
  bool bCheck = false;
  auto frame = [&](plUiContext& ui) {
    if (ui.Button(ui.GetId("Button"), plUiRect(10, 10, 100, 30), "Go"))
      ++iClicks;
    ui.Button(ui.GetId("Disabled"), plUiRect(10, 50, 100, 30), "Off", {.m_bDisabled = true});
    ui.Toggle(ui.GetId("Toggle"), plUiRect(10, 90, 200, 20), "Toggle", bToggle);
    ui.Checkbox(ui.GetId("Check"), plUiRect(10, 130, 200, 20), "Check", bCheck);
    if (ui.Link(ui.GetId("Link"), plUiRect(10, 170, 100, 20), "Link"))
      ++iLinks;
  };

  const plUiId idButton = h.Ui().GetId("Button");
  PLUI_TEST_BOOL(TabTo(h, idButton, frame));
  Press(h, plUiKey::Enter, frame);
  Press(h, plUiKey::Space, frame);
  PLUI_TEST_INT(iClicks, 2);

  // A disabled widget is skipped: Tab goes from the button straight to the toggle.
  Press(h, plUiKey::Tab, frame);
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Toggle")));
  PLUI_TEST_BOOL(!h.Ui().HasFocus(h.Ui().GetId("Disabled")));

  Press(h, plUiKey::Space, frame);
  PLUI_TEST_BOOL(bToggle);

  Press(h, plUiKey::Tab, frame);
  Press(h, plUiKey::Space, frame);
  PLUI_TEST_BOOL(bCheck);

  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Link"), frame));
  Press(h, plUiKey::Enter, frame);
  PLUI_TEST_INT(iLinks, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardRangesAndChoices)
{
  plUiWidgetsTestHarness h;

  float fValue = 50.0f;
  std::uint32_t uiSegment = 0;
  std::uint32_t uiRadio = 0;
  std::int32_t iSpin = 5;
  plUiSpinBoxState spinState;
  const plUiStringView segments[] = {"One", "Two", "Three", "Four"};
  auto frame = [&](plUiContext& ui) {
    ui.Slider(ui.GetId("Slider"), plUiRect(10, 10, 200, 40), "Value", fValue, 0.0f, 100.0f);
    ui.Segmented(ui.GetId("Segmented"), plUiRect(10, 60, 300, 30), segments, uiSegment);
    ui.Radio(ui.GetId("RadioA"), plUiRect(10, 100, 200, 20), "A", 0, uiRadio);
    ui.Radio(ui.GetId("RadioB"), plUiRect(10, 130, 200, 20), "B", 1, uiRadio);
    ui.Radio(ui.GetId("RadioC"), plUiRect(10, 160, 200, 20), "C", 2, uiRadio);
    plUiSpinBox::DrawInt(ui, ui.GetId("Spin"), plUiRect(10, 200, 120, 30), spinState, iSpin, {.m_fMin = 0.0, .m_fMax = 10.0});
  };

  // Slider: arrows step, Home and End reach the limits.
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Slider"), frame));
  Press(h, plUiKey::Right, frame);
  PLUI_TEST_BOOL(fValue > 50.0f);
  Press(h, plUiKey::Left, frame);
  Press(h, plUiKey::Left, frame);
  PLUI_TEST_BOOL(fValue < 50.0f);
  Press(h, plUiKey::End, frame);
  PLUI_TEST_FLOAT(fValue, 100.0f, 0.001f);
  Press(h, plUiKey::Home, frame);
  PLUI_TEST_FLOAT(fValue, 0.0f, 0.001f);

  // Segmented: arrows move, Home and End jump.
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Segmented"), frame));
  Press(h, plUiKey::Right, frame);
  PLUI_TEST_INT(uiSegment, 1);
  Press(h, plUiKey::End, frame);
  PLUI_TEST_INT(uiSegment, 3);
  Press(h, plUiKey::Home, frame);
  PLUI_TEST_INT(uiSegment, 0);

  // Radio group: arrows move the selection within the group.
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("RadioA"), frame));
  Press(h, plUiKey::Down, frame);
  PLUI_TEST_INT(uiRadio, 1);
  Press(h, plUiKey::Up, frame);
  PLUI_TEST_INT(uiRadio, 0);

  // Spin box: Up and Down step, within the limits. Home and End belong to its text.
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Spin"), frame));
  Press(h, plUiKey::Up, frame);
  PLUI_TEST_INT(iSpin, 6);
  Press(h, plUiKey::Down, frame);
  Press(h, plUiKey::Down, frame);
  PLUI_TEST_INT(iSpin, 4);
  for (int i = 0; i < 8; ++i)
    Press(h, plUiKey::Up, frame);
  PLUI_TEST_INT(iSpin, 10);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardDropdown)
{
  plUiWidgetsTestHarness h;

  std::uint32_t uiSelected = 0;
  const plUiStringView items[] = {"Red", "Green", "Blue"};
  auto frame = [&](plUiContext& ui) { ui.Dropdown(ui.GetId("Dropdown"), plUiRect(10, 10, 150, 30), items, uiSelected); };

  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Dropdown"), frame));

  // Enter opens, Down moves the highlight, Enter picks and closes.
  Press(h, plUiKey::Enter, frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  Press(h, plUiKey::Down, frame);
  Press(h, plUiKey::Enter, frame);
  PLUI_TEST_INT(uiSelected, 1);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Dropdown")));

  // Escape closes without changing the selection and leaves the focus on the dropdown.
  Press(h, plUiKey::Space, frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  Press(h, plUiKey::Down, frame);
  Press(h, plUiKey::Escape, frame);
  PLUI_TEST_INT(uiSelected, 1);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Dropdown")));

  // Closed, Down and Up change the selection directly, as in a native combo box.
  Press(h, plUiKey::Down, frame);
  PLUI_TEST_INT(uiSelected, 2);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardTabsTreeAndSplitter)
{
  plUiWidgetsTestHarness h;

  plUiTabItem tabs[4];
  tabs[0].m_sLabel = "One";
  tabs[1].m_sLabel = "Two";
  tabs[2].m_sLabel = "Three";
  tabs[3].m_sLabel = "Four";
  tabs[2].m_bClosable = true;
  std::uint32_t uiTab = 0;
  std::uint32_t uiClosed = plUiInvalidIndex;
  bool bExpanded = false;
  float fSplit = 100.0f;
  auto frame = [&](plUiContext& ui) {
    ui.TabBar(ui.GetId("Tabs"), plUiRect(10, 10, 500, 30), tabs, uiTab, &uiClosed);
    ui.TreeNode(ui.GetId("Node"), plUiRect(10, 50, 200, 24), 0, "Node", false, &bExpanded);
    ui.Splitter(ui.GetId("Split"), plUiRect(10, 100, 400, 200), fSplit, {.m_fMinA = 50.0f, .m_fMinB = 50.0f});
  };

  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Tabs"), frame));
  Press(h, plUiKey::Right, frame);
  PLUI_TEST_INT(uiTab, 1);
  Press(h, plUiKey::End, frame);
  PLUI_TEST_INT(uiTab, 3);
  Press(h, plUiKey::Home, frame);
  PLUI_TEST_INT(uiTab, 0);

  // Delete closes the selected tab when it is closable, and does nothing otherwise.
  Press(h, plUiKey::Delete, frame);
  PLUI_TEST_INT(uiClosed, plUiInvalidIndex);
  uiTab = 2;
  uiClosed = plUiInvalidIndex;
  Press(h, plUiKey::Delete, frame);
  PLUI_TEST_INT(uiClosed, 2);

  // Tree node: Right expands, Left collapses.
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Node"), frame));
  Press(h, plUiKey::Right, frame);
  PLUI_TEST_BOOL(bExpanded);
  Press(h, plUiKey::Left, frame);
  PLUI_TEST_BOOL(!bExpanded);

  // Splitter: a Tab stop. Pane A sits on top here, so Up and Down move the handle; Home and End give each pane its
  // minimum, and Enter resets it to half.
  const float fMax = 200.0f - h.GetTheme().m_fSplitterThickness - 50.0f;
  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Split"), frame));
  const float fStart = fSplit;
  Press(h, plUiKey::Down, frame);
  PLUI_TEST_FLOAT(fSplit, fStart + 10.0f, 0.001f);
  Press(h, plUiKey::Up, frame);
  Press(h, plUiKey::Up, frame);
  PLUI_TEST_FLOAT(fSplit, fStart - 10.0f, 0.001f);
  Press(h, plUiKey::Home, frame);
  PLUI_TEST_FLOAT(fSplit, 50.0f, 0.001f);
  Press(h, plUiKey::End, frame);
  PLUI_TEST_FLOAT(fSplit, fMax, 0.001f);
  Press(h, plUiKey::Enter, frame);
  PLUI_TEST_FLOAT(fSplit, (200.0f - h.GetTheme().m_fSplitterThickness) * 0.5f, 0.001f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardOverlaysCloseOnEscape)
{
  plUiWidgetsTestHarness h;

  // Modal: Tab stays inside, Escape closes it and gives the focus back to the button that opened it.
  bool bModal = false;
  bool bSheet = false;
  auto frame = [&](plUiContext& ui) {
    if (ui.Button(ui.GetId("Open"), plUiRect(10, 10, 100, 30), "Open"))
      bModal = true;
    ui.Button(ui.GetId("Behind"), plUiRect(10, 50, 100, 30), "Behind");
    if (bModal && ui.BeginModal(ui.GetId("Modal"), "Modal", plUiVec2(300, 200), &bModal))
    {
      const plUiRect r = ui.GetPopupContentRect();
      ui.Button(ui.GetId("Inside"), plUiRect(r.x, r.y, 80, 30), "Inside");
      ui.EndModal();
    }
  };

  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("Open"), frame));
  Press(h, plUiKey::Enter, frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(bModal);
  for (int i = 0; i < 6; ++i)
  {
    Press(h, plUiKey::Tab, frame);
    PLUI_TEST_BOOL(!h.Ui().HasFocus(h.Ui().GetId("Behind")) && !h.Ui().HasFocus(h.Ui().GetId("Open")));
  }
  Press(h, plUiKey::Escape, frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(!bModal);
  PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Open")));

  // Side sheet: Escape closes it.
  bSheet = true;
  auto sheet = [&](plUiContext& ui) {
    if (ui.BeginSideSheet(ui.GetId("Sheet"), "Sheet", 300.0f, &bSheet))
      ui.EndSideSheet();
  };
  h.Frame(sheet);
  h.Frame(sheet);
  Press(h, plUiKey::Escape, sheet);
  h.Frame(sheet);
  PLUI_TEST_BOOL(!bSheet);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, KeyboardSkipsDisabledChoices)
{
  plUiWidgetsTestHarness h;

  // Arrows in a radio group pass over a disabled option, and a click on a disabled toggle changes nothing.
  std::uint32_t uiRadio = 0;
  bool bToggle = false;
  auto frame = [&](plUiContext& ui) {
    ui.Radio(ui.GetId("RadioA"), plUiRect(10, 10, 200, 20), "A", 0, uiRadio);
    ui.Radio(ui.GetId("RadioB"), plUiRect(10, 40, 200, 20), "B", 1, uiRadio, {.m_bDisabled = true});
    ui.Radio(ui.GetId("RadioC"), plUiRect(10, 70, 200, 20), "C", 2, uiRadio);
    ui.Toggle(ui.GetId("Toggle"), plUiRect(10, 100, 200, 30), "Toggle", bToggle, {.m_bDisabled = true});
  };

  PLUI_TEST_BOOL(TabTo(h, h.Ui().GetId("RadioA"), frame));
  Press(h, plUiKey::Down, frame);
  PLUI_TEST_INT(uiRadio, 2);
  Press(h, plUiKey::Up, frame);
  PLUI_TEST_INT(uiRadio, 0);

  h.Click(plUiVec2(20, 115), frame);
  PLUI_TEST_BOOL(!bToggle);
}
