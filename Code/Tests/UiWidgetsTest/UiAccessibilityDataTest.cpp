// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiCommandPalette.h>
#include <UiWidgets/UiLogView.h>
#include <UiWidgets/UiTable.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiTree.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Accessibility tree snapshots of the data widgets: text edits, spin boxes, tables, column trees, the log view, the
// command palette and the canvas.

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTextEditAndSpinBox)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiTextEditState name;
  name.SetText("Plasma");
  plUiTextEditState secret;
  secret.SetText("abc");
  plUiTextEditState fixed;
  fixed.SetText("v1.0");
  plUiSpinBoxState spin;
  std::int32_t iCount = 4;

  auto frame = [&](plUiContext& ui)
  {
    plUiTextEditOptions options;
    options.m_sPlaceholder = "Name";
    plUiTextEdit::Draw(ui, ui.GetId("name"), plUiRect(0, 0, 200, 28), name, options);

    plUiTextEditOptions password;
    password.m_sPlaceholder = "Password";
    password.m_bPassword = true;
    plUiTextEdit::Draw(ui, ui.GetId("secret"), plUiRect(0, 40, 200, 28), secret, password);

    plUiTextEditOptions readOnly;
    readOnly.m_sPlaceholder = "Version";
    readOnly.m_bReadOnly = true;
    plUiTextEdit::Draw(ui, ui.GetId("fixed"), plUiRect(0, 80, 200, 28), fixed, readOnly);

    plUiSpinBoxOptions spinOptions;
    spinOptions.m_fMin = 0.0;
    spinOptions.m_fMax = 10.0;
    spinOptions.m_sSuffix = "jobs";
    ui.SetNextAccessName("Jobs");
    plUiSpinBox::Draw(ui, ui.GetId("spin"), plUiRect(0, 120, 120, 28), spin, iCount, spinOptions);
  };

  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(),
    "Window\n"
    "  TextField \"Name\" value=\"Plasma\" caret=6 sel=6..6 [focusable,editable] {focus,setvalue,settextselection}\n"
    "  TextField \"Password\" value=\"***\" caret=3 sel=3..3 [focusable,editable] roledesc=\"password\" {focus,setvalue,settextselection}\n"
    "  TextField \"Version\" value=\"v1.0\" caret=4 sel=4..4 [focusable,readonly] {focus,settextselection}\n"
    "  SpinButton \"Jobs\" value=\"4 jobs\" 4 [0..10 step 1] caret=6 sel=6..6 [focusable,editable] {focus,increment,decrement,setvalue,settextselection}\n");

  // A selection shows up as the caret and the selected range.
  ui.SetFocus(ui.GetId("name"));
  name.m_uiAnchor = 1;
  name.m_uiCaret = 4;
  h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pName = f.Find(ui.GetId("name"));
  PLUI_TEST_BOOL(pName != nullptr);
  if (pName != nullptr)
  {
    PLUI_TEST_INT(pName->m_iCaret, 4);
    PLUI_TEST_INT(pName->m_iSelStart, 1);
    PLUI_TEST_INT(pName->m_iSelEnd, 4);
    PLUI_TEST_BOOL(pName->HasState(plUiAccessState::Focused));
  }
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTableSnapshot)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiTableColumn columns[3];
  columns[0].m_sLabel = "Name";
  columns[1].m_sLabel = "State";
  columns[2].m_sLabel = "Progress";
  columns[2].m_bSortable = false;
  plUiTableState state;
  state.m_Header.m_iSortColumn = 0;

  auto frame = [&](plUiContext& ui)
  {
    plUiTableOptions options;
    options.m_fRowHeight = 20.0f;
    options.m_fHeaderHeight = 20.0f;
    plUiTable::Draw(ui, ui.GetId("Table"), plUiRect(0, 0, 360, 80), plUiSpan<const plUiTableColumn>(columns, 3), 100,
      {.m_DrawCell = [](std::uint32_t uiRow, std::uint32_t uiCol, const plUiRect&, plUiTableCellContext& ctx)
      {
        plUiString s;
        if (uiCol == 0)
        {
          s = plUiString8::Format("Job {}", uiRow);
          ctx.Text(s);
        }
        else if (uiCol == 1)
        {
          ctx.StatusDot(plUiColor8(0, 255, 0));
          ctx.Badge(uiRow == 0 ? "Failed" : "Done", plUiColor8(255, 0, 0));
        }
        else
        {
          ctx.ProgressBar(uiRow == 1 ? -1.0f : 0.25f);
        }
      }},
      state, options);
  };

  const char* szRows = "    Row row=0 {select,scrollintoview}\n"
                       "      Cell \"Job 0\" row=0 col=0\n"
                       "      Cell \"Failed\" row=0 col=1\n"
                       "      Cell \"25 %\" row=0 col=2\n"
                       "    Row row=1 {select,scrollintoview}\n"
                       "      Cell \"Job 1\" row=1 col=0\n"
                       "      Cell \"Done\" row=1 col=1\n"
                       "      Cell \"busy\" row=1 col=2\n"
                       "    Row row=2 {select,scrollintoview}\n"
                       "      Cell \"Job 2\" row=2 col=0\n"
                       "      Cell \"Done\" row=2 col=1\n"
                       "      Cell \"25 %\" row=2 col=2\n";

  plUiString sExpected;
  sExpected = "Window\n"
              "  Table [focusable,multiselectable] rows=100 cols=3 {focus}\n"
              "    Row\n"
              "      ColumnHeader \"Name\" value=\"ascending\" col=0 {press}\n"
              "      ColumnHeader \"State\" col=1 {press}\n"
              "      ColumnHeader \"Progress\" col=2\n";
  sExpected.append(szRows);

  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(), sExpected);

  // The focused row is what screen readers read as focused, even after it scrolls out of view.
  ui.SetFocus(ui.GetId("Table"));
  state.SelectOnly(50);
  state.m_uiFocusRow = 50;
  h.Frame(frame);
  sExpected.append("    Row [focused,selected,offscreen] row=50 {select,scrollintoview}\n");
  PLUI_TEST_STRING(h.DumpAccessTree(), sExpected);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeSnapshot)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  // root -> 1, 2; 1 -> 10, 11
  plUiTreeModel model;
  model.m_GetChildCount = [](std::uint64_t uiParent) -> std::uint32_t
  { return uiParent == plUiTreeRoot ? 2 : (uiParent == 1 ? 2 : 0); };
  model.m_GetChild = [](std::uint64_t uiParent, std::uint32_t uiIndex) -> std::uint64_t
  { return uiParent == plUiTreeRoot ? uiIndex + 1 : uiParent * 10 + uiIndex; };
  model.m_GetLabel = [](std::uint64_t uiItem, plUiString& out_sLabel)
  { out_sLabel = plUiString8::Format("Item {}", uiItem); };
  model.m_DrawCell = [](std::uint64_t uiItem, std::uint32_t, const plUiRect&, plUiTableCellContext& ctx)
  {
    plUiString s;
    s = plUiString8::Format("{} KB", uiItem * 2);
    ctx.TextDim(s);
  };

  plUiTableColumn columns[2];
  columns[0].m_sLabel = "File";
  columns[1].m_sLabel = "Size";
  plUiTreeState state;
  state.SetExpanded(1, true);
  state.SelectOnly(10);

  auto frame = [&](plUiContext& ui)
  { plUiTree::Draw(ui, ui.GetId("Tree"), plUiRect(0, 0, 300, 200), plUiSpan<const plUiTableColumn>(columns, 2), model, state); };

  ui.SetFocus(ui.GetId("Tree"));
  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(),
    "Window\n"
    "  Tree [focusable,multiselectable] cols=2 {focus}\n"
    "    Row\n"
    "      ColumnHeader \"File\" col=0 {press}\n"
    "      ColumnHeader \"Size\" col=1 {press}\n"
    "    TreeItem \"Item 1\" [expandable,expanded] 1/2 level=1 row=0 {expand,collapse,select,scrollintoview}\n"
    "      Cell \"2 KB\" row=0 col=1\n"
    "    TreeItem \"Item 10\" [focused,selected] 1/2 level=2 row=1 {select,scrollintoview}\n"
    "      Cell \"20 KB\" row=1 col=1\n"
    "    TreeItem \"Item 11\" 2/2 level=2 row=2 {select,scrollintoview}\n"
    "      Cell \"22 KB\" row=2 col=1\n"
    "    TreeItem \"Item 2\" 2/2 level=1 row=3 {select,scrollintoview}\n"
    "      Cell \"4 KB\" row=3 col=1\n");

  // Collapsing removes the children's subtrees and changes the item's states.
  state.SetExpanded(1, false);
  state.SelectOnly(1);
  h.Frame(frame);
  std::uint32_t uiRemoved = 0;
  for (const plUiAccessEvent& e : ui.GetAccessTree().GetPublished().GetEvents())
  {
    if (e.m_Type == plUiAccessEventType::Removed)
      ++uiRemoved;
  }
  PLUI_TEST_INT(uiRemoved, 2);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  const plUiAccessNode* pFocus = f.Find(f.GetFocusId());
  PLUI_TEST_BOOL(pFocus != nullptr && pFocus->m_sName == "Item 1" && !pFocus->HasState(plUiAccessState::Expanded));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessLogView)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiLogBuffer buffer;
  buffer.AddLine("Compiling main.cpp");
  plUiLogViewState state;
  plUiLogViewOptions options;
  options.m_fFontSize = 16.0f;

  auto frame = [&](plUiContext& ui)
  { plUiLogView::Draw(ui, ui.GetId("Log"), plUiRect(0, 0, 400, 100), buffer, state, options); };

  // Runs uiFrames frames and returns what they announced.
  auto run = [&](std::uint32_t uiFrames)
  {
    plUiString s;
    for (std::uint32_t i = 0; i < uiFrames; ++i)
    {
      h.Frame(frame);
      for (const plUiAccessEvent& e : ui.GetAccessTree().GetPublished().GetEvents())
      {
        if (e.m_Type == plUiAccessEventType::Announcement)
          plUiString8::AppendFormat(s, "[{}]", e.m_sText);
      }
    }
    return s;
  };

  // The lines already there when the reader arrives are not announced.
  PLUI_TEST_STRING(run(1), "");
  PLUI_TEST_STRING(h.DumpAccessTree(),
    "Window\n"
    "  Log [focusable] rows=1 {focus}\n"
    "    Text \"Compiling main.cpp\" row=0\n");

  // A few new lines are read out, skipping empty ones.
  buffer.AddLine("Linking");
  buffer.AddLine("");
  buffer.AddLine("Done");
  PLUI_TEST_STRING(run(1), "[Linking. Done]");

  // More arriving within the second wait, then are summed up with the last line.
  for (std::uint32_t i = 0; i < 5; ++i)
    buffer.AddLine("warning: unused variable");
  PLUI_TEST_STRING(run(30), "");
  PLUI_TEST_STRING(run(40), "[5 new lines: warning: unused variable]");

  // Turned off, nothing is announced and later lines do not pile up.
  options.m_bAnnounceNewLines = false;
  buffer.AddLine("quiet");
  PLUI_TEST_STRING(run(70), "");
  options.m_bAnnounceNewLines = true;
  buffer.AddLine("loud");
  PLUI_TEST_STRING(run(1), "[loud]");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessCommandPaletteAndCanvas)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  const plUiCommand commands[] = {
    {"Build", "Project", "Ctrl+B"},
    {"Clean", "Project"},
    {"Deploy", "Project", plUiStringView(), plUiStringView(), false},
  };
  plUiCommandPaletteState palette;
  palette.Open();
  plUiCanvasState canvasState;
  plUiVec2 vNode(20.0f, 20.0f);

  auto frame = [&](plUiContext& ui)
  {
    ui.SetNextAccessName("Graph");
    ui.BeginCanvas(ui.GetId("Canvas"), plUiRect(0, 0, 400, 300), canvasState);
    ui.SetNextAccessName("Texture sampler");
    ui.CanvasNode(ui.GetId("node"), vNode, plUiVec2(120.0f, 60.0f));
    ui.EndCanvas();

    plUiCommandPalette::Draw(ui, ui.GetId("palette"), std::span(commands), palette);
  };

  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_STRING(h.DumpAccessTree(),
    "Window\n"
    "  Canvas \"Graph\"\n"
    "    Group \"Texture sampler\" roledesc=\"node\" {select,scrollintoview}\n"
    "  Dialog \"Command palette\" [modal] {dismiss}\n"
    "    Button \"Close\" [focusable] {press,focus}\n"
    "    TextField \"Type a command\" value=\"\" caret=0 sel=0..0 [focusable,editable] {focus,setvalue,settextselection}\n"
    "    ListBox \"Commands\" rows=3\n"
    "      ScrollArea\n"
    "        ListItem \"Build\" desc=\"Project\" [focused,selected] 1/3 shortcut=\"Ctrl+B\" {press,select}\n"
    "        ListItem \"Clean\" desc=\"Project\" 2/3 {press,select}\n"
    "        ListItem \"Deploy\" desc=\"Project\" [disabled] 3/3 {select}\n");

  // Nothing matching is said politely.
  palette.m_Query.SetText("zzz");
  h.Frame(frame);
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  bool bNothing = false;
  for (const plUiAccessNode& n : f.GetNodes())
    bNothing |= n.m_Role == plUiAccessRole::Status && n.m_sName == "Nothing matches." && n.m_Live == plUiAccessLive::Polite;
  PLUI_TEST_BOOL(bNothing);
}
