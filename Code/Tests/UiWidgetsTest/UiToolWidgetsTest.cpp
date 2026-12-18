// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiCommandPalette.h>
#include <UiWidgets/UiToast.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Toasts, the command palette, side sheets, chips, split buttons and token dropdowns.

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ToastsExpireStackAndAct)
{
  plUiWidgetsTestHarness h;
  plUiToastStack toasts;
  toasts.m_uiMaxCount = 2;

  // Beyond the maximum the oldest toast goes.
  toasts.Show("first");
  const std::uint32_t uiSecond = toasts.Show({.m_sText = "second", .m_Kind = plUiToastKind::Success, .m_fDuration = 0.1f});
  toasts.Show({.m_sText = "third", .m_Kind = plUiToastKind::Error, .m_fDuration = 0.0f, .m_sAction = "Show"});
  PLUI_TEST_INT(toasts.GetCount(), 2);
  PLUI_TEST_STRING(toasts.GetToast(0).m_sText, "second");
  PLUI_TEST_INT(toasts.GetToast(0).m_uiId, uiSecond);

  // The timed toast disappears after its time; the sticky one stays. The host is asked to redraw for the expiry.
  h.MoveMouse(plUiVec2(10, 10));
  const std::uint32_t uiRedraws = h.RedrawRequests;
  for (int i = 0; i < 10; ++i)
    h.Frame([&](plUiContext& ui) { toasts.Draw(ui, plUiRect(0, 0, 800, 600)); });
  PLUI_TEST_INT(toasts.GetCount(), 1);
  PLUI_TEST_STRING(toasts.GetToast(0).m_sText, "third");
  PLUI_TEST_BOOL(h.RedrawRequests > uiRedraws);

  // The newest toast sits at the bottom right: 360 wide, 16 from the edges, at least 46 high.
  const float fHeight = toasts.MeasureToastHeight(h.Ui(), "third", "Show");
  PLUI_TEST_FLOAT(fHeight, 46.0f, 0.01f);
  const plUiRect card(800.0f - 16.0f - 360.0f, 600.0f - 16.0f - fHeight, 360.0f, fHeight);

  // While the mouse is over a toast, its time stands still.
  toasts.Show({.m_sText = "timed", .m_fDuration = 0.05f});
  h.MoveMouse(plUiVec2(card.x + 100.0f, card.y + 20.0f));
  for (int i = 0; i < 10; ++i)
    h.Frame([&](plUiContext& ui) { toasts.Draw(ui, plUiRect(0, 0, 800, 600)); });
  PLUI_TEST_INT(toasts.GetCount(), 2);
  PLUI_TEST_STRING(toasts.GetToast(1).m_sText, "timed");
  toasts.Dismiss(toasts.GetToast(1).m_uiId);
  PLUI_TEST_INT(toasts.GetCount(), 1);

  // The action link runs the callback, reports the toast and closes it. "Show" at size 13 is 26 wide.
  int iActions = 0;
  toasts.Clear();
  const std::uint32_t uiActionToast = toasts.Show({.m_sText = "built", .m_Kind = plUiToastKind::Error, .m_fDuration = 0.0f, .m_sAction = "Show", .m_OnAction = [&]() { ++iActions; }});
  std::uint32_t uiReported = 0;
  auto frame = [&](plUiContext& ui) {
    const std::uint32_t uiResult = toasts.Draw(ui, plUiRect(0, 0, 800, 600));
    if (uiResult != 0)
      uiReported = uiResult;
  };
  h.Frame(frame);
  const float fLinkX = card.Right() - 34.0f - 38.0f + 4.0f;
  h.Click(plUiVec2(fLinkX + 10.0f, card.y + 20.0f), frame);
  PLUI_TEST_INT(iActions, 1);
  PLUI_TEST_INT(uiReported, uiActionToast);
  PLUI_TEST_INT(toasts.GetCount(), 0);

  // The close button removes a toast.
  toasts.Show({.m_sText = "closable", .m_Kind = plUiToastKind::Warning, .m_fDuration = 0.0f});
  h.Frame(frame);
  h.Click(plUiVec2(card.Right() - 19.0f, card.y + 20.0f), frame);
  PLUI_TEST_INT(toasts.GetCount(), 0);

  // The short form takes the default duration and has no action.
  toasts.Show("saved", plUiToastKind::Success);
  PLUI_TEST_BOOL(toasts.GetToast(0).m_Kind == plUiToastKind::Success);
  PLUI_TEST_FLOAT(toasts.GetToast(0).m_fDuration, 5.0f, 0.0f);
  PLUI_TEST_BOOL(toasts.GetToast(0).m_sAction.empty() && toasts.GetToast(0).m_OnAction == nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CommandPaletteFiltersAndRuns)
{
  PLUI_TEST_BOOL(plUiCommandPalette::Matches("Rebuild from scratch", ""));
  PLUI_TEST_BOOL(plUiCommandPalette::Matches("Rebuild from scratch", "build"));
  PLUI_TEST_BOOL(plUiCommandPalette::Matches("Rebuild from scratch", "SCRATCH  re"));
  PLUI_TEST_BOOL(!plUiCommandPalette::Matches("Rebuild from scratch", "build clean"));

  const plUiCommand commands[] = {
    {"Build", "Project", "F7"},
    {"Clean", "Project"},
    {"Open settings", "View", "Ctrl+,"},
    {"Deploy", "Project", plUiStringView(), plUiStringView(), false},
  };

  plUiArray<std::uint32_t> matches;
  plUiCommandPalette::Filter(std::span(commands), "project", matches);
  PLUI_TEST_INT(matches.size(), 3);
  plUiCommandPalette::Filter(std::span(commands), "cle proj", matches);
  PLUI_TEST_INT(matches.size(), 1);
  PLUI_TEST_INT(matches[0], 1);

  plUiWidgetsTestHarness h;
  plUiCommandPaletteState state;
  std::uint32_t uiRun = plUiInvalidIndex;
  auto frame = [&](plUiContext& ui) {
    const std::uint32_t uiResult = plUiCommandPalette::Draw(ui, ui.GetId("palette"), std::span(commands), state);
    if (uiResult != plUiInvalidIndex)
      uiRun = uiResult;
  };

  // Typing filters; Enter runs the first match and closes the palette.
  state.Open();
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsTextInputFocused());
  h.Type("set");
  h.Frame(frame);
  PLUI_TEST_STRING(state.m_Query.m_sText, "set");
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_INT(uiRun, 2);
  PLUI_TEST_BOOL(!state.m_bOpen);

  // Down moves the selection; a disabled command does not run.
  uiRun = plUiInvalidIndex;
  state.Open();
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  PLUI_TEST_INT(state.m_uiSelected, 1);
  h.Key(plUiKey::End, false); // ignored by the list
  h.Key(plUiKey::PageDown);
  h.Frame(frame);
  PLUI_TEST_INT(state.m_uiSelected, 3);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_INT(uiRun, plUiInvalidIndex);
  PLUI_TEST_BOOL(state.m_bOpen);

  // Escape closes it without running anything.
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(!state.m_bOpen);
  PLUI_TEST_INT(uiRun, plUiInvalidIndex);

  // A picker opened on a wire drop takes the next outside press without passing it through.
  state.Open();
  bool behind = false;
  auto picker = [&](plUiContext& ui) {
    uiRun = plUiCommandPalette::Draw(ui, ui.GetId("palette"), std::span(commands), state, {.m_bDismissOutside = true});
    behind |= ui.Button(ui.GetId("behind"), {0, 0, 64, 32}, "Behind");
  };
  h.Frame(picker);
  h.Click({16, 16}, picker);
  PLUI_TEST_BOOL(!state.m_bOpen && !behind && uiRun == plUiInvalidIndex && !h.Ui().IsAnyPopupOpen());

  // The registry overload triggers the chosen action.
  plUiActionRegistry actions;
  int iRebuilds = 0;
  actions.Add("build.rebuild", "Rebuild", plUiShortcut(plUiKey::B, plUiModifiers::Ctrl() | plUiModifiers::Shift()), [&]() { ++iRebuilds; });
  actions.Add("build.clean", "Clean");
  bool bRan = false;
  state.Open();
  h.Frame([&](plUiContext& ui) { bRan |= plUiCommandPalette::Draw(ui, ui.GetId("actions"), actions, state); });
  h.Type("reb");
  h.Frame([&](plUiContext& ui) { bRan |= plUiCommandPalette::Draw(ui, ui.GetId("actions"), actions, state); });
  h.Key(plUiKey::Enter);
  h.Frame([&](plUiContext& ui) { bRan |= plUiCommandPalette::Draw(ui, ui.GetId("actions"), actions, state); });
  PLUI_TEST_BOOL(bRan);
  PLUI_TEST_INT(iRebuilds, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CommandPaletteOptions)
{
  const plUiCommand commands[] = {{"Build"}, {"Clean"}};

  plUiWidgetsTestHarness h;
  h.Ui().SetAccessibilityEnabled(true);
  plUiCommandPaletteState state;
  plUiCommandPaletteOptions options;
  options.m_sPlaceholder = "Run a task";
  options.m_fWidth = 400.0f;
  options.m_fHeight = 300.0f;
  options.m_fRowHeight = 50.0f;
  auto frame = [&](plUiContext& ui) { plUiCommandPalette::Draw(ui, ui.GetId("palette"), std::span(commands), state, options); };

  state.Open();
  h.Frame(frame);
  h.Frame(frame);

  // the card takes the size, the query field the placeholder and every row the row height
  bool bDialog = false;
  bool bField = false;
  std::uint32_t uiRows = 0;
  for (const plUiAccessNode& n : h.Ui().GetAccessTree().GetPublished().GetNodes())
  {
    if (n.m_Role == plUiAccessRole::Dialog)
      bDialog = n.m_Bounds.width == 400.0f && n.m_Bounds.height == 300.0f;
    if (n.m_Role == plUiAccessRole::TextField)
      bField = n.m_sName == "Run a task";
    if (n.m_Role == plUiAccessRole::ListItem && n.m_Bounds.height == 50.0f)
      ++uiRows;
  }
  PLUI_TEST_BOOL(bDialog);
  PLUI_TEST_BOOL(bField);
  PLUI_TEST_INT(uiRows, 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, SideSheetLayoutButtonsAndClosing)
{
  plUiWidgetsTestHarness h;
  bool bOpen = true;
  plUiRect content;
  plUiRect footer;
  std::uint32_t uiClicked = plUiInvalidIndex;
  const plUiSheetButton buttons[] = {{"Cancel", plUiButtonStyle::Quiet}, {"Create", plUiButtonStyle::Primary}};
  auto frame = [&](plUiContext& ui) {
    if (ui.BeginSideSheet(ui.GetId("sheet"), "New module", 400.0f, &bOpen))
    {
      content = ui.GetPopupContentRect();
      footer = ui.GetSideSheetFooterRect();
      const std::uint32_t uiResult = ui.SideSheetButtons(std::span(buttons));
      if (uiResult != plUiInvalidIndex)
        uiClicked = uiResult;
      ui.EndSideSheet();
    }
  };

  h.MoveMouse(plUiVec2(600, 300));
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  PLUI_TEST_FLOAT(footer.x, 401.0f, 0.01f);
  PLUI_TEST_FLOAT(footer.height, 60.0f, 0.01f);
  PLUI_TEST_FLOAT(footer.Bottom(), 600.0f, 0.01f);
  PLUI_TEST_FLOAT(content.x, 418.0f, 0.01f);
  PLUI_TEST_BOOL(content.Bottom() <= footer.y);

  // The last button ends at the right padding: "Create" at size 13.5 is 40.5 wide, plus 32.
  const plUiRect create(800.0f - 18.0f - 72.5f, footer.y + 14.0f, 72.5f, 32.0f);
  h.Click(create.GetCenter(), frame);
  PLUI_TEST_INT(uiClicked, 1);
  PLUI_TEST_BOOL(bOpen);

  // A press on the backdrop closes the sheet.
  h.Click(plUiVec2(100, 100), frame);
  PLUI_TEST_BOOL(!bOpen);
  h.Frame(frame);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());

  // So does Escape.
  bOpen = true;
  h.Frame(frame);
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(!bOpen);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ChipsWrapAndClick)
{
  plUiWidgetsTestHarness h;

  // At size 12 every glyph is 6 wide; a chip pads its label by 10 on each side.
  PLUI_TEST_FLOAT(h.Ui().MeasureChip({"alpha"}).x, 50.0f, 0.01f);
  PLUI_TEST_BOOL(h.Ui().MeasureChip({"alpha", "12"}).x > 50.0f);
  PLUI_TEST_BOOL(h.Ui().MeasureChip({"alpha", plUiStringView(), plUiIcons::kFile}).x > 50.0f);

  const plUiChip chips[] = {{"alpha"}, {"beta"}, {"gamma", "3"}};
  float fHeight = 0.0f;
  std::uint32_t uiClicked = plUiInvalidIndex;
  auto frame = [&](plUiContext& ui) { fHeight = ui.ChipList(ui.GetId("chips"), plUiRect(0, 0, 100, 0), std::span(chips), &uiClicked); };

  // "alpha" (50) and "beta" (44) share the first row of 100; "gamma" wraps to a second row 30 lower.
  h.Frame(frame);
  PLUI_TEST_FLOAT(fHeight, 54.0f, 0.01f);

  h.Click(plUiVec2(20, 42), frame);
  PLUI_TEST_INT(uiClicked, 2);
  h.Click(plUiVec2(70, 12), frame);
  PLUI_TEST_INT(uiClicked, 1);

  // Key hints are as wide as their text plus 10.
  PLUI_TEST_FLOAT(h.Ui().MeasureKeyHint("F7"), plUiMath::Ceil(2.0f * 8.0f * 10.5f / 16.0f + 10.0f), 0.01f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, SplitButtonAndTokenDropdown)
{
  plUiWidgetsTestHarness h;

  // The main part and the chevron report separately; the chevron opens the menu.
  plUiSplitButtonResult result = plUiSplitButtonResult::None;
  bool bMenuOpen = false;
  const plUiRect rect(10, 10, 160, 32);
  auto frame = [&](plUiContext& ui) {
    const plUiSplitButtonResult r = ui.SplitButton(ui.GetId("build"), rect, "Build", {.m_Style = plUiButtonStyle::Primary, .m_sKeyHint = "F7"});
    if (r != plUiSplitButtonResult::None)
      result = r;
    bMenuOpen = ui.BeginSplitButtonMenu(ui.GetId("build"), rect);
    if (bMenuOpen)
    {
      ui.MenuItem("Rebuild");
      ui.EndMenu();
    }
  };

  h.Click(plUiVec2(40, 26), frame);
  PLUI_TEST_BOOL(result == plUiSplitButtonResult::Main);
  PLUI_TEST_BOOL(!bMenuOpen);

  result = plUiSplitButtonResult::None;
  h.Click(plUiVec2(154, 26), frame);
  PLUI_TEST_BOOL(result == plUiSplitButtonResult::Menu);
  PLUI_TEST_BOOL(bMenuOpen);

  // A disabled main part does not report, the chevron still does.
  result = plUiSplitButtonResult::None;
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  h.Click(plUiVec2(40, 26), [&](plUiContext& ui) {
    const plUiSplitButtonResult r = ui.SplitButton(ui.GetId("build"), rect, "Build", {.m_Style = plUiButtonStyle::Primary, .m_bDisabled = true});
    if (r != plUiSplitButtonResult::None)
      result = r;
  });
  PLUI_TEST_BOOL(result == plUiSplitButtonResult::None);

  // The token dropdown opens its menu below the token; Down, Down, Enter picks the second item.
  const plUiStringView items[] = {"Debug", "Development", "Shipping"};
  std::uint32_t uiSelected = 0;
  bool bChanged = false;
  auto token = [&](plUiContext& ui) {
    const plUiRect tokenRect(200, 100, ui.MeasureTokenButton(items[uiSelected]), 32);
    bChanged |= ui.TokenDropdown(ui.GetId("config"), tokenRect, std::span(items), uiSelected);
  };
  h.Click(plUiVec2(210, 116), token);
  h.Frame(token);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  h.Key(plUiKey::Down);
  h.Frame(token);
  h.Key(plUiKey::Down);
  h.Frame(token);
  h.Key(plUiKey::Enter);
  h.Frame(token);
  PLUI_TEST_BOOL(bChanged);
  PLUI_TEST_INT(uiSelected, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DropdownTypeAhead)
{
  plUiWidgetsTestHarness h;

  // A typed letter jumps to the next item starting with it: ASCII in either case, other characters as typed. The
  // first character of each item is decoded, so "\xC3\xA9" (e acute) does not match the lead byte of another item.
  const plUiStringView items[] = {"\xC3\x83" "pple", "\xC3\xA9" "clair", "beta", "Bravo"};
  std::uint32_t uiSelected = 0;
  auto frame = [&](plUiContext& ui) { ui.Dropdown(ui.GetId("pick"), plUiRect(10, 10, 160, 32), std::span(items), uiSelected); };

  auto choose = [&](plUiStringView sTyped) {
    h.Click(plUiVec2(40, 26), frame);
    h.Frame(frame);
    PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
    h.Type(sTyped);
    h.Frame(frame);
    h.Key(plUiKey::Enter);
    h.Frame(frame);
    h.Frame(frame);
  };

  choose("\xC3\xA9");
  PLUI_TEST_INT(uiSelected, 1);

  choose("B");
  PLUI_TEST_INT(uiSelected, 2);

  choose("b");
  PLUI_TEST_INT(uiSelected, 3);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, QuietButtonAndCharts)
{
  plUiWidgetsTestHarness h;
  int iClicks = 0;
  auto frame = [&](plUiContext& ui) {
    if (ui.Button(ui.GetId("quiet"), plUiRect(10, 10, 100, 30), "Cancel", {.m_Style = plUiButtonStyle::Quiet}))
      ++iClicks;
  };
  h.Click(plUiVec2(50, 25), frame);
  PLUI_TEST_INT(iClicks, 1);

  // Charts draw without input; empty series draw nothing.
  const float values[] = {1.0f, 4.0f, 2.0f, 8.0f, 5.0f};
  const float fractions[] = {0.25f, 0.5f};
  const plUiColor8 colors[] = {plUiColor8(255, 0, 0, 255), plUiColor8(0, 255, 0, 255)};
  std::uint32_t uiVertices = 0;
  h.Frame([&](plUiContext& ui) {
    ui.Sparkline(plUiRect(0, 0, 100, 20), plUiSpan<const float>());
    ui.BarChart(plUiRect(0, 0, 100, 20), plUiSpan<const float>());
  });
  uiVertices = h.Output().m_Vertices.size();
  h.Frame([&](plUiContext& ui) {
    ui.Sparkline(plUiRect(0, 0, 100, 20), std::span(values));
    ui.BarChart(plUiRect(0, 30, 100, 20), std::span(values));
    ui.Meter(plUiRect(0, 60, 100, 6), std::span(fractions), std::span(colors));
  });
  PLUI_TEST_BOOL(h.Output().m_Vertices.size() > uiVertices);

  // A bar chart narrower than its bars keeps the newest values: 5 values need 5 * 2 + 4 * 2 = 18 units.
  h.Frame([&](plUiContext& ui) { ui.BarChart(plUiRect(0, 0, 10, 20), std::span(values), 0.0f, &colors[0]); });
  PLUI_TEST_INT(h.Output().m_Vertices.size(), 3 * 4);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, OptionStructs)
{
  plUiWidgetsTestHarness h;

  // A scroll area gives back where its content starts on both axes: the padded corner with a frame, the region's
  // own corner without one.
  float fScrollY = 0.0f;
  plUiVec2 vFramed(0, 0), vPlain(0, 0);
  h.Frame([&](plUiContext& ui) {
    vFramed = ui.BeginScrollArea(ui.GetId("framed"), plUiRect(10, 20, 200, 100), 50.0f, fScrollY);
    ui.EndScrollArea();
    vPlain = ui.BeginScrollArea(ui.GetId("plain"), plUiRect(10, 20, 200, 100), 50.0f, fScrollY, {.m_bFrame = false});
    ui.EndScrollArea();
  });
  PLUI_TEST_BOOL(vFramed.x > 10.0f && vFramed.y > 20.0f);
  PLUI_TEST_FLOAT(vPlain.x, 10.0f, 0.001f);
  PLUI_TEST_FLOAT(vPlain.y, 20.0f, 0.001f);

  // A disabled button ignores clicks; an enabled one with options reports them.
  int iClicks = 0;
  auto buttons = [&](plUiContext& ui) {
    if (ui.Button(ui.GetId("off"), plUiRect(10, 10, 100, 30), "Off", {.m_Style = plUiButtonStyle::Primary, .m_bDisabled = true}))
      iClicks += 10;
    if (ui.Button(ui.GetId("on"), plUiRect(120, 10, 100, 30), "On", {.m_sIconPath = plUiIcons::kPlus, .m_sTooltip = "Adds one"}))
      ++iClicks;
  };
  h.Click(plUiVec2(50, 25), buttons);
  h.Click(plUiVec2(160, 25), buttons);
  PLUI_TEST_INT(iClicks, 1);

  // A menu item's options carry its icon and state; a disabled item cannot be chosen.
  bool bOpen = false;
  bool bChosen = false;
  auto menu = [&](plUiContext& ui) {
    ui.BeginMenuBar(plUiRect(0, 0, 400, 28));
    bOpen = ui.BeginMenu("File");
    if (bOpen)
    {
      if (ui.MenuItem("Off", {.m_sShortcut = "Ctrl+O", .m_bEnabled = false, .m_sIconPath = plUiIcons::kFolder}))
        bChosen = true;
      ui.EndMenu();
    }
    ui.EndMenuBar();
  };
  h.Click(plUiVec2(20, 14), menu);
  h.Frame(menu);
  PLUI_TEST_BOOL(bOpen);
  h.Key(plUiKey::Enter);
  h.Frame(menu);
  PLUI_TEST_BOOL(!bChosen);
}
