// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Accessibility tree snapshots of the controls: buttons, toggles, checkboxes, radios, sliders, spin boxes, text
// edits, dropdowns, progress bars, segmented controls, chips, facts, split buttons and token dropdowns.

namespace
{
  constexpr plUiStringView kConfigs[] = {"Debug", "Release"};
  constexpr plUiStringView kAB[] = {"A", "B"};
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessControlsSnapshot)
{
  plUiWidgetsTestHarness h(1000.0f, 800.0f);
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);
  ui.SetAccessibilityName("Controls");

  bool bWrap = true;
  bool bVerbose = false;
  std::uint32_t uiLevel = 0;
  float fVolume = 40.0f;
  std::int32_t iCount = 5;
  plUiSpinBoxState countState;
  plUiTextEditState search;
  std::uint32_t uiSegment = 1;
  std::uint32_t uiConfig = 1;
  std::uint32_t uiToken = 0;

  auto frame = [&](plUiContext& c)
  {
    c.Button(c.GetId("build"), plUiRect(10, 10, 100, 30), "Build");
    c.Button(c.GetId("deploy"), plUiRect(120, 10, 100, 30), "Deploy", {.m_bDisabled = true});
    c.IconButton(c.GetId("run"), plUiRect(230, 10, 30, 30), {.m_szIconPath = plUiIcons::kPlay, .m_bToggled = true, .m_sTooltip = "Run"});
    c.Link(c.GetId("Docs"), plUiRect(270, 10, 60, 20), "Docs");
    c.Toggle(c.GetId("Wrap"), plUiRect(10, 50, 0, 20), "Wrap", bWrap);
    c.Checkbox(c.GetId("Verbose"), plUiRect(10, 80, 0, 20), "Verbose", bVerbose);
    c.Radio(c.GetId("Low"), plUiRect(10, 110, 0, 20), "Low", 0, uiLevel);
    c.Radio(c.GetId("High"), plUiRect(100, 110, 0, 20), "High", 1, uiLevel);
    c.Slider(c.GetId("volume"), plUiRect(10, 140, 200, 44), "Volume", fVolume, 0.0f, 100.0f, "%");
    plUiSpinBox::DrawInt(c, c.GetId("count"), plUiRect(10, 190, 120, 30), countState, iCount, {.m_fMin = 0.0, .m_fMax = 10.0});
    plUiTextEdit::Draw(c, 77, plUiRect(10, 230, 200, 30), search, {.m_sPlaceholder = "Search"});
    c.ProgressBar(plUiRect(10, 270, 200, 8), 0.4f);
    c.Segmented(c.GetId("seg"), plUiRect(10, 290, 200, 30), kAB, uiSegment);
    c.Dropdown(c.GetId("config"), plUiRect(10, 330, 200, 30), kConfigs, uiConfig);
    plUiChip chip;
    chip.m_sLabel = "Errors";
    chip.m_sCount = "3";
    chip.m_bSelected = true;
    c.Chip(c.GetId("chip"), plUiVec2(10, 370), chip);
    c.Fact(plUiRect(10, 400, 200, 40), "Branch", "main");
    c.SplitButton(c.GetId("split"), plUiRect(10, 450, 160, 30), "Build", {.m_Style = plUiButtonStyle::Primary, .m_sKeyHint = "Ctrl+B"});
    c.TokenDropdown(c.GetId("token"), plUiRect(10, 490, 80, 24), kConfigs, uiToken);
  };
  h.Frame(frame);

  PLUI_TEST_STRING(h.DumpAccessTree(), "Window \"Controls\"\n"
                               "  Button \"Build\" [focusable] {press,focus}\n"
                               "  Button \"Deploy\" [disabled] {press,focus}\n"
                               "  Button \"Run\" [focusable,pressed] {press,focus}\n"
                               "  Link \"Docs\" [focusable] {press,focus}\n"
                               "  Switch \"Wrap\" [focusable,checked,checkable] {toggle,focus}\n"
                               "  CheckBox \"Verbose\" [focusable,checkable] {toggle,focus}\n"
                               "  RadioButton \"Low\" [focusable,checked,checkable] {focus,select}\n"
                               "  RadioButton \"High\" [focusable,checkable] {focus,select}\n"
                               "  Slider \"Volume\" value=\"40 %\" 40 [0..100 step 1] [focusable] {focus,increment,decrement,setvalue}\n"
                               "  SpinButton value=\"5\" 5 [0..10 step 1] caret=1 sel=1..1 [focusable,editable] {focus,increment,decrement,setvalue,settextselection}\n"
                               "  TextField \"Search\" value=\"\" caret=0 sel=0..0 [focusable,editable] {focus,setvalue,settextselection}\n"
                               "  ProgressBar value=\"40 %\" 0.4 [0..1]\n"
                               "  RadioGroup [focusable] {focus}\n"
                               "    RadioButton \"A\" [checkable] 1/2 {select}\n"
                               "    RadioButton \"B\" [checked,checkable] 2/2 {select}\n"
                               "  ComboBox value=\"Release\" [focusable,expandable,haspopup] {focus,expand,collapse}\n"
                               "  Button \"Errors\" value=\"3\" [focusable,pressed] {press,focus}\n"
                               "  Text \"Branch\" value=\"main\"\n"
                               "  SplitButton \"Build\"\n"
                               "    Button \"Build\" [focusable] shortcut=\"Ctrl+B\" {press,focus}\n"
                               "    Button \"More options\" [focusable,expandable,haspopup] {press,focus,expand,collapse}\n"
                               "  ComboBox \"Debug\" value=\"Debug\" [focusable,expandable,haspopup] {press,focus,expand,collapse}\n");
  PLUI_TEST_INT(ui.GetAccessTree().GetDuplicateIdCount(), 0);

  // Ids are stable: drawing the same frame again changes nothing.
  h.Frame(frame);
  PLUI_TEST_INT(ui.GetAccessTree().GetPublished().GetEvents().size(), 0);

  // Clicking the checkbox flips its state, and the focus moves to it.
  h.Click(plUiVec2(15, 85), frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pBox = f.Find(ui.GetId("Verbose"));
  PLUI_TEST_BOOL(pBox != nullptr && pBox->HasState(plUiAccessState::Checked) && pBox->HasState(plUiAccessState::Focused));
  PLUI_TEST_INT(f.GetFocusId(), ui.GetId("Verbose"));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessDropdownListAndForms)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  std::uint32_t uiConfig = 1;
  bool bOpen = true;
  std::int32_t iJobs = 4;
  plUiSpinBoxState jobsState;

  auto frame = [&](plUiContext& c)
  {
    // The app opens the list through the popup stack.
    const plUiId configId = c.GetId("config");
    if (bOpen)
    {
      c.OpenPopup(plUiContext::MakeSubId(configId, "##list"));
      bOpen = false;
    }
    c.Dropdown(configId, plUiRect(10, 10, 200, 30), kConfigs, uiConfig);

    const plUiStringView labels[] = {"Jobs"};
    plUiLayout::Form form = c.BeginForm(plUiRect(10, 300, 300, 100), labels);
    plUiSpinBox::DrawInt(c, c.GetId("jobs"), c.FormRow(form, "Jobs"), jobsState, iJobs, {.m_fMin = 1.0, .m_fMax = 16.0});
  };
  h.Frame(frame);
  h.Frame(frame);

  // The open list hangs under its combo box; the highlighted item has the focus; the form label names the spin box.
  PLUI_TEST_STRING(h.DumpAccessTree(), "Window\n"
                               "  ComboBox value=\"Release\" [focusable,expandable,expanded,haspopup] {focus,expand,collapse}\n"
                               "    ListBox rows=2\n"
                               "      ListItem \"Debug\" 1/2 {select}\n"
                               "      ListItem \"Release\" [focused,selected] 2/2 {select}\n"
                               "  SpinButton \"Jobs\" value=\"4\" 4 [1..16 step 1] caret=1 sel=1..1 [focusable,editable] {focus,increment,decrement,setvalue,settextselection}\n");

  // Down moves the highlight, and with it the screen reader's focus.
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Up);
  h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pDebug = nullptr;
  for (const plUiAccessNode& n : f.GetNodes())
  {
    if (n.m_Role == plUiAccessRole::ListItem && n.m_sName == "Debug")
      pDebug = &n;
  }
  PLUI_TEST_BOOL(pDebug != nullptr && f.GetFocusId() == pDebug->m_Id);
  bool bSawFocusEvent = false;
  for (const plUiAccessEvent& e : f.GetEvents())
    bSawFocusEvent |= e.m_Type == plUiAccessEventType::FocusChanged && e.m_Id == pDebug->m_Id;
  PLUI_TEST_BOOL(bSawFocusEvent);
}
