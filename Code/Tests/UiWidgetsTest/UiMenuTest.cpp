// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiTextEdit.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Menu bar, menus, submenus, context menus, actions and shortcuts.

namespace
{
  /// A bar with File (New, Open, Recent > a.txt / b.txt, separator, Exit) and Edit (Undo). Records the chosen item.
  struct MenuTestBar
  {
    plUiString m_sChosen;

    void Draw(plUiContext& ui)
    {
      ui.BeginMenuBar(plUiRect(0, 0, 800, 28));
      if (ui.BeginMenu("File"))
      {
        if (ui.MenuItem("New", {.m_sShortcut = "Ctrl+N"}))
          m_sChosen = "New";
        if (ui.MenuItem("Open"))
          m_sChosen = "Open";
        if (ui.BeginMenu("Recent"))
        {
          if (ui.MenuItem("a.txt"))
            m_sChosen = "a.txt";
          if (ui.MenuItem("b.txt"))
            m_sChosen = "b.txt";
          ui.EndMenu();
        }
        ui.MenuSeparator();
        if (ui.MenuItem("Exit"))
          m_sChosen = "Exit";
        ui.EndMenu();
      }
      if (ui.BeginMenu("Edit"))
      {
        if (ui.MenuItem("Undo"))
          m_sChosen = "Undo";
        ui.EndMenu();
      }
      ui.EndMenuBar();
    }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, MenuKeyboardNavigation)
{
  plUiWidgetsTestHarness h;
  MenuTestBar bar;
  auto frame = [&](plUiContext& ui) { bar.Draw(ui); };

  h.Frame(frame);
  h.Key(plUiKey::F10);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsMenuBarFocused());

  // Enter opens File with its first item highlighted; Down moves to Open and Enter picks it.
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_STRING(bar.m_sChosen, "Open");
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());

  // Right on a submenu item opens it, Down and Enter pick in it.
  bar.m_sChosen.clear();
  h.Key(plUiKey::F10);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Right);
  h.Frame(frame);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_STRING(bar.m_sChosen, "b.txt");
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());

  // Right in a top-level menu moves to the next menu; Escape closes it.
  h.Key(plUiKey::F10);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  h.Frame(frame);
  h.Key(plUiKey::Right);
  h.Frame(frame);
  h.Frame(frame);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_STRING(bar.m_sChosen, "Undo");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, MenuMouse)
{
  plUiWidgetsTestHarness h;
  MenuTestBar bar;
  auto frame = [&](plUiContext& ui) { bar.Draw(ui); };

  // File's title spans x 4..50, Edit's 50..96. Menus open 4 px below the 28 px bar; rows start 4 px lower, 26 px each.
  h.Frame(frame);
  h.Click(plUiVec2(20, 14), frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Frame(frame);

  // Hovering Edit while File is open switches menus.
  h.MoveMouse(plUiVec2(70, 14));
  h.Frame(frame);
  h.Frame(frame);
  h.Click(plUiVec2(80, 45), frame);
  PLUI_TEST_STRING(bar.m_sChosen, "Undo");
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());

  // Hovering Recent opens its submenu to the right; a click picks from it.
  h.Click(plUiVec2(20, 14), frame);
  h.Frame(frame);
  h.MoveMouse(plUiVec2(60, 100));
  h.Frame(frame);
  h.Frame(frame);
  h.MoveMouse(plUiVec2(220, 125));
  h.Frame(frame);
  h.Click(plUiVec2(220, 125), frame);
  PLUI_TEST_STRING(bar.m_sChosen, "b.txt");

  // Clicking the open menu's title closes it.
  h.Click(plUiVec2(20, 14), frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Click(plUiVec2(20, 14), frame);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ContextMenuOpensOnRightRelease)
{
  plUiWidgetsTestHarness h;
  const plUiRect area(300, 300, 200, 200);
  plUiString sChosen;
  int iAreaClicks = 0;

  auto frame = [&](plUiContext& ui) {
    if (ui.ButtonBehavior(ui.GetId("Area"), area))
      ++iAreaClicks;
    if (ui.BeginContextMenu(ui.GetId("Ctx"), area))
    {
      if (ui.MenuItem("Copy"))
        sChosen = "Copy";
      if (ui.MenuItem("Paste", {.m_bEnabled = false}))
        sChosen = "Paste";
      ui.EndContextMenu();
    }
  };

  h.MoveMouse(plUiVec2(350, 350));
  h.Press(plUiMouseButton::Right);
  h.Frame(frame);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
  h.Release(plUiMouseButton::Right);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Frame(frame);

  // Rows start 4 px below the mouse: Copy at y 354..380, Paste (disabled) at 380..406.
  h.Click(plUiVec2(380, 390), frame);
  PLUI_TEST_BOOL(sChosen.empty());
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Click(plUiVec2(380, 365), frame);
  PLUI_TEST_STRING(sChosen, "Copy");
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
  PLUI_TEST_INT(iAreaClicks, 0);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ShortcutsAndActions)
{
  plUiShortcut s(plUiKey::B, plUiModifiers::Ctrl() | plUiModifiers::Shift());
  plUiString sText;
  s.Format(sText);
  PLUI_TEST_STRING(sText, "Ctrl+Shift+B");
  plUiShortcut(plUiKey::F7).Format(sText);
  PLUI_TEST_STRING(sText, "F7");

  int iBuilds = 0;
  int iToggles = 0;
  plUiActionRegistry actions;
  actions.Add("Build", "Build", plUiShortcut(plUiKey::B, plUiModifiers::Ctrl()), [&]() { ++iBuilds; });
  plUiAction& toggle = actions.Add("Toggle", "Toggle panel", plUiShortcut(plUiKey::T), [&]() { ++iToggles; });
  toggle.m_bCheckable = true;

  plUiWidgetsTestHarness h;
  plUiTextEditState field;
  auto frame = [&](plUiContext& ui) {
    ui.ProcessShortcuts(actions);
    plUiTextEdit::Draw(ui, 77, plUiRect(10, 100, 200, 30), field, {.m_sPlaceholder = "Name"});
  };

  h.Key(plUiKey::B, true);
  h.Frame(frame);
  PLUI_TEST_INT(iBuilds, 1);
  h.Key(plUiKey::T);
  h.Frame(frame);
  PLUI_TEST_INT(iToggles, 1);
  PLUI_TEST_BOOL(toggle.m_bChecked);

  // While the text field has the focus, plain-key shortcuts are typing, Ctrl shortcuts still run.
  h.Click(plUiVec2(50, 110), frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsTextInputFocused());
  h.Key(plUiKey::T);
  h.Frame(frame);
  PLUI_TEST_INT(iToggles, 1);
  h.Key(plUiKey::B, true);
  h.Frame(frame);
  PLUI_TEST_INT(iBuilds, 2);

  // Disabled actions never run, and a menu item for an action triggers it.
  actions.Find("Build")->m_bEnabled = false;
  h.Key(plUiKey::B, true);
  h.Frame(frame);
  PLUI_TEST_INT(iBuilds, 2);
  PLUI_TEST_BOOL(!actions.Trigger("Build"));
  actions.Find("Build")->m_bEnabled = true;
  PLUI_TEST_BOOL(actions.Trigger("Build"));
  PLUI_TEST_INT(iBuilds, 3);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ModifiersAndInputHelpers)
{
  const plUiModifiers ctrlShift = plUiModifiers::Ctrl() | plUiModifiers::Shift();
  PLUI_TEST_BOOL(ctrlShift.m_bCtrl && ctrlShift.m_bShift && !ctrlShift.m_bAlt);
  PLUI_TEST_BOOL(plUiModifiers().IsNone() && !plUiModifiers::Alt().IsNone());

  plUiInputState input;
  plUiKeyEvent e;
  e.m_Key = plUiKey::S;
  e.m_Modifiers = ctrlShift;
  input.m_KeyEvents.push_back(e);

  // Exactly these modifiers: Ctrl alone or no modifiers is another shortcut.
  PLUI_TEST_BOOL(input.WasShortcutPressed(plUiKey::S, ctrlShift));
  PLUI_TEST_BOOL(!input.WasShortcutPressed(plUiKey::S, plUiModifiers::Ctrl()));
  PLUI_TEST_BOOL(!input.WasShortcutPressed(plUiKey::S));
  PLUI_TEST_BOOL(plUiShortcut(plUiKey::S, ctrlShift).Matches(e));
  PLUI_TEST_BOOL(!plUiShortcut(plUiKey::S).Matches(e));

  // A repeat is not a shortcut press.
  input.m_KeyEvents[0].m_bRepeat = true;
  PLUI_TEST_BOOL(!input.WasShortcutPressed(plUiKey::S, ctrlShift));

  input.m_ButtonDown[(int)plUiMouseButton::Right] = true;
  input.m_ButtonPressed[(int)plUiMouseButton::Right] = true;
  PLUI_TEST_BOOL(input.IsButtonDown(plUiMouseButton::Right) && input.WasButtonPressed(plUiMouseButton::Right));
  PLUI_TEST_BOOL(!input.WasButtonReleased(plUiMouseButton::Right) && !input.IsButtonDown(plUiMouseButton::Left));

  // The deprecated names still answer the same, for one release.
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  PLUI_TEST_BOOL(input.IsDown(plUiMouseButton::Right) && input.WasPressed(plUiMouseButton::Right));
  PLUI_TEST_BOOL(plUiShortcut(plUiKey::S, true, true).m_Modifiers == ctrlShift);
  input.m_KeyEvents[0].m_bRepeat = false;
  PLUI_TEST_BOOL(input.WasShortcutPressed(plUiKey::S, true, true));
  PLUI_SUPPRESS_DEPRECATED_END
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ActionTriggerAndRemove)
{
  plUiActionRegistry actions;
  std::int32_t iRuns = 0;
  plUiAction& toggle = actions.Add("view.toggle", "Toggle", plUiShortcut(plUiKey::T), [&]() { ++iRuns; });
  toggle.m_bCheckable = true;
  actions.Add("file.save", "Save", plUiShortcut(plUiKey::S), [&]() { iRuns += 10; });
  actions.Add("file.close", "Close");

  PLUI_TEST_BOOL(toggle.Trigger());
  PLUI_TEST_BOOL(toggle.m_bChecked);
  PLUI_TEST_INT(iRuns, 1);
  toggle.m_bEnabled = false;
  PLUI_TEST_BOOL(!toggle.Trigger());
  PLUI_TEST_INT(iRuns, 1);

  // Read-only access by index.
  const plUiActionRegistry& constActions = actions;
  PLUI_TEST_INT(constActions.GetCount(), 3);
  PLUI_TEST_STRING(constActions.GetAction(1).m_sName, "file.save");

  // Remove takes the action out; the others stay and keep their order.
  PLUI_TEST_BOOL(actions.Remove("file.save"));
  PLUI_TEST_BOOL(!actions.Remove("file.save"));
  PLUI_TEST_INT(actions.GetCount(), 2);
  PLUI_TEST_BOOL(actions.Find("file.save") == nullptr);
  PLUI_TEST_STRING(actions.GetAction(1).m_sName, "file.close");
  PLUI_TEST_BOOL(!actions.Trigger("file.save"));

  // The deprecated static still works for one release.
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  actions.Find("view.toggle")->m_bEnabled = true;
  PLUI_TEST_BOOL(plUiActionRegistry::Trigger(*actions.Find("view.toggle")));
  PLUI_SUPPRESS_DEPRECATED_END
  PLUI_TEST_INT(iRuns, 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TabBarWithoutCloseAndStatusBarNone)
{
  plUiWidgetsTestHarness h;
  static const plUiTabItem tabs[] = {{"One"}, {"Two"}};
  std::uint32_t uiTab = 0;
  std::uint32_t uiStatus = 0;
  plUiStatusSegment segments[1];
  segments[0].m_sText = "Ready";
  h.Frame([&](plUiContext& ui) {
    ui.TabBar(ui.GetId("Tabs"), plUiRect(0, 0, 400, 30), tabs, uiTab);
    uiStatus = ui.StatusBar(plUiRect(0, 570, 800, 30), segments);
  });
  PLUI_TEST_INT(uiTab, 0);
  PLUI_TEST_INT(uiStatus, plUiInvalidIndex);
}
