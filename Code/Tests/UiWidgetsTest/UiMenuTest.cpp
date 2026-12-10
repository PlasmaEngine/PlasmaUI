// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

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
        if (ui.MenuItem("New", "Ctrl+N"))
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
      if (ui.MenuItem("Paste", "", false))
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
  plUiShortcut s(plUiKey::B, true, true);
  plUiString sText;
  s.Format(sText);
  PLUI_TEST_STRING(sText, "Ctrl+Shift+B");
  plUiShortcut(plUiKey::F7).Format(sText);
  PLUI_TEST_STRING(sText, "F7");

  int iBuilds = 0;
  int iToggles = 0;
  plUiActionRegistry actions;
  actions.Add("Build", "Build", plUiShortcut(plUiKey::B, true), [&]() { ++iBuilds; });
  plUiAction& toggle = actions.Add("Toggle", "Toggle panel", plUiShortcut(plUiKey::T), [&]() { ++iToggles; });
  toggle.m_bCheckable = true;

  plUiWidgetsTestHarness h;
  plUiString sField;
  auto frame = [&](plUiContext& ui) {
    ui.ProcessShortcuts(actions);
    ui.TextInput(77, plUiRect(10, 100, 200, 30), sField, "Name");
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
