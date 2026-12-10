// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiToast.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Accessibility tree snapshots of containers and overlays: tabs, scroll areas, tree rows, splitters, callouts, badges,
// status bars, menu bars and menus, message boxes, side sheets, tooltips and toasts.

namespace
{
  const plUiAccessNode* FindByName(const plUiAccessFrame& f, plUiAccessRole role, plUiStringView sName)
  {
    for (const plUiAccessNode& n : f.GetNodes())
    {
      if (n.m_Role == role && n.m_sName == sName)
        return &n;
    }
    return nullptr;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessContainersSnapshot)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  std::uint32_t uiTab = 1;
  float fScroll = 0.0f;
  bool bExpanded = true;
  float fSplit = 150.0f;

  auto frame = [&](plUiContext& c)
  {
    plUiTabItem tabs[3];
    tabs[0].m_sLabel = "Scene";
    tabs[1].m_sLabel = "Log";
    tabs[1].m_sBadge = "3";
    tabs[2].m_sLabel = "Notes";
    tabs[2].m_bClosable = true;
    std::uint32_t uiClosed = 0;
    c.TabBar(c.GetId("tabs"), plUiRect(0, 0, 700, 32), tabs, uiTab, uiClosed);

    const float y = c.BeginScrollArea(c.GetId("scroll"), plUiRect(0, 40, 300, 200), 400.0f, fScroll);
    c.TreeNode(c.GetId("root"), plUiRect(0, y, 280, 24), 0, "Root", false, &bExpanded);
    c.TreeNode(c.GetId("child"), plUiRect(0, y + 24, 280, 24), 1, "Child", true);
    c.EndScrollArea(plUiRect(0, 40, 300, 200), 400.0f, fScroll);

    plUiRect a, b;
    c.Splitter(c.GetId("split"), plUiRect(0, 250, 400, 100), true, fSplit, 50.0f, 50.0f, a, b);
    c.Callout(c.GetId("tip"), plUiRect(0, 360, 300, 60), "Tip", "Body", true);
    c.Badge(0, 430, "NEW", plUiColor8(255, 0, 0));

    plUiStatusSegment segs[2];
    segs[0].m_sText = "Ready";
    segs[1].m_sText = "Ln 3";
    segs[1].m_bClickable = true;
    segs[1].m_sTooltip = "Go to line";
    c.StatusBar(plUiRect(0, 570, 800, 30), segs);
  };
  h.Frame(frame);

  const float fHi = plUiMath::Max(50.0f, 400.0f - h.GetTheme().m_fSplitterThickness - 50.0f);
  plUiString sSplitter;
  sSplitter = plUiString8::Format("  Separator 150 [50..{}] [focusable] {{focus,setvalue}}\n", fHi);

  plUiString sExpected;
  sExpected.append("Window\n"
                   "  TabList [focusable] {focus}\n"
                   "    Tab \"Scene\" 1/3 {select}\n"
                   "    Tab \"Log\" value=\"3\" [selected] 2/3 {select}\n"
                   "    Tab \"Notes\" 3/3 {select}\n"
                   "      Button \"Close Notes\" {press}\n"
                   "  ScrollArea\n"
                   "    TreeItem \"Root\" [focusable,expandable,expanded] level=1 {focus,expand,collapse,select}\n"
                   "    TreeItem \"Child\" [focusable,selected] level=2 {focus,select}\n");
  sExpected.append(sSplitter);
  sExpected.append("  Group \"Tip\" desc=\"Body\"\n"
                   "    Button \"Dismiss\" [focusable] {press,focus}\n"
                   "  Text \"NEW\"\n"
                   "  StatusBar\n"
                   "    Text \"Ready\"\n"
                   "    Button \"Ln 3\" desc=\"Go to line\" {press}\n");
  PLUI_TEST_STRING(h.DumpAccessTree(), sExpected);
  PLUI_TEST_INT(ui.GetAccessTree().GetDuplicateIdCount(), 0);

  // A focused tab list reports its selected tab as the focus.
  ui.SetFocus(ui.GetId("tabs"));
  h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  PLUI_TEST_BOOL(f.GetFocusId() != 0 && f.Find(f.GetFocusId())->m_sName == "Log");

  // Rows scrolled out of the view are offscreen.
  fScroll = 100.0f;
  h.Frame(frame);
  PLUI_TEST_BOOL(FindByName(ui.GetAccessTree().GetPublished(), plUiAccessRole::TreeItem, "Root")->HasState(plUiAccessState::Offscreen));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessMenusSnapshot)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  auto frame = [&](plUiContext& c)
  {
    c.BeginMenuBar(plUiRect(0, 0, 800, 28));
    if (c.BeginMenu("File"))
    {
      c.MenuItem("Open", "Ctrl+O");
      c.MenuSeparator();
      c.MenuItem("Wrap", plUiStringView(), true, true);
      c.MenuItem("Close", plUiStringView(), false);
      if (c.BeginMenu("Recent"))
      {
        c.MenuItem("a.txt");
        c.EndMenu();
      }
      c.EndMenu();
    }
    c.EndMenuBar();
  };

  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(), "Window\n"
                               "  MenuBar\n"
                               "    MenuItem \"File\" [expandable,haspopup] 1/1 {expand,collapse}\n");

  // Open the menu with a click on its title; it measures itself for a frame, then shows.
  h.Click(plUiVec2(16, 14), frame);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(), "Window\n"
                               "  MenuBar\n"
                               "    MenuItem \"File\" [expandable,expanded,haspopup] 1/1 {expand,collapse}\n"
                               "  Menu\n"
                               "    MenuItem \"Open\" 1/4 shortcut=\"Ctrl+O\" {press}\n"
                               "    Separator\n"
                               "    MenuItem \"Wrap\" [checked,checkable] 2/4 {press}\n"
                               "    MenuItem \"Close\" [disabled] 3/4 {press}\n"
                               "    MenuItem \"Recent\" [expandable,haspopup] 4/4 {expand,collapse}\n");

  // The menu's owner is the title that opened it.
  const plUiAccessFrame& f0 = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pMenu = nullptr;
  for (const plUiAccessNode& n : f0.GetNodes())
  {
    if (n.m_Role == plUiAccessRole::Menu)
      pMenu = &n;
  }
  PLUI_TEST_BOOL(pMenu != nullptr && pMenu->m_OwnerId == FindByName(f0, plUiAccessRole::MenuItem, "File")->m_Id);

  // Down highlights the first item, which takes the screen reader's focus.
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  PLUI_TEST_BOOL(f.GetFocusId() == FindByName(f, plUiAccessRole::MenuItem, "Open")->m_Id);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessDialogsSnapshot)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiMessageBox box;
  bool bSheet = false;
  auto frame = [&](plUiContext& c)
  {
    c.ShowMessageBox(box);
    if (c.BeginSideSheet(c.GetId("sheet"), "Settings", 320.0f, &bSheet))
    {
      c.Checkbox(c.GetPopupContentRect().x, c.GetPopupContentRect().y, "Autosave", bSheet);
      c.EndSideSheet();
    }
  };
  h.Frame(frame);

  box.Open("Delete", "Delete 3 files?", plUiMessageBoxButtons::YesNo);
  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(), "Window\n"
                               "  AlertDialog \"Delete\" desc=\"Delete 3 files?\" [modal] {dismiss}\n"
                               "    Button \"Close\" [focusable] {press,focus}\n"
                               "    Text \"Delete 3 files?\"\n"
                               "    Button \"Yes\" [focusable,focused] {press,focus}\n"
                               "    Button \"No\" [focusable] {press,focus}\n");
  {
    const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
    bool bAdded = false;
    for (const plUiAccessEvent& e : f.GetEvents())
      bAdded |= e.m_Type == plUiAccessEventType::Added && f.Find(e.m_Id) != nullptr && f.Find(e.m_Id)->m_Role == plUiAccessRole::AlertDialog;
    PLUI_TEST_BOOL(bAdded);
  }

  // Escape closes it; a side sheet is a modal dialog with a close button.
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  bSheet = true;
  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(), "Window\n"
                               "  Dialog \"Settings\" [modal] {dismiss}\n"
                               "    Button \"Close\" [focusable] {press,focus}\n"
                               "    CheckBox \"Autosave\" [focusable,checked,checkable] {toggle,focus}\n");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTooltipsAndToasts)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiToastStack toasts;
  auto frame = [&](plUiContext& c)
  {
    c.Button(c.GetId("save"), plUiRect(10, 10, 100, 30), "Save");
    c.SetTooltip("Saves the file");
    toasts.Draw(c, plUiRect(0, 0, 800, 600));
  };
  h.Frame(frame);

  // A new error toast is an assertive live region and is announced.
  toasts.Show("Build failed", plUiToastKind::Error);
  h.Frame(frame);
  {
    const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
    const plUiAccessNode* pToast = FindByName(f, plUiAccessRole::Alert, "Build failed");
    PLUI_TEST_BOOL(pToast != nullptr && pToast->m_Live == plUiAccessLive::Assertive);
    PLUI_TEST_BOOL(FindByName(f, plUiAccessRole::Button, "Close") != nullptr);
    bool bAnnounced = false;
    for (const plUiAccessEvent& e : f.GetEvents())
      bAnnounced |= e.m_Type == plUiAccessEventType::Announcement && e.m_sText == "Build failed" && e.m_Live == plUiAccessLive::Assertive;
    PLUI_TEST_BOOL(bAnnounced);
  }

  // Resting on the button shows its tooltip, owned by the button.
  h.MoveMouse(plUiVec2(40, 20));
  for (std::uint32_t i = 0; i < 120; ++i)
    h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pTip = FindByName(f, plUiAccessRole::Tooltip, "Saves the file");
  PLUI_TEST_BOOL(pTip != nullptr && pTip->m_OwnerId == ui.GetId("save"));
}
