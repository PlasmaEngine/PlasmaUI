// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiTable.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiToast.h>
#include <UiWidgets/UiTree.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Screen reader actions coming back as input: a bridge posts a request for a node, and the widget acts on it the next
// frame as if the user had clicked, typed or pressed a key.

namespace
{
  constexpr plUiStringView kActionConfigs[] = {"Debug", "Release", "Shipping"};

  /// The id of the first node with role and name in the published frame, or 0.
  plUiId FindId(plUiContext& ui, plUiAccessRole role, plUiStringView sName)
  {
    for (const plUiAccessNode& n : ui.GetAccessTree().GetPublished().GetNodes())
    {
      if (n.m_Role == role && n.m_sName == sName)
        return n.m_Id;
    }
    return 0;
  }

  const plUiAccessNode* FindNode(plUiContext& ui, plUiAccessRole role, plUiStringView sName)
  {
    return ui.GetAccessTree().GetPublished().Find(FindId(ui, role, sName));
  }

  void Post(plUiContext& ui, plUiId id, plUiAccessAction::Enum action)
  {
    plUiAccessRequest r;
    r.m_Id = id;
    r.m_Action = action;
    ui.GetAccessTree().PostRequest(r);
  }

  void PostValue(plUiContext& ui, plUiId id, plUiStringView sValue)
  {
    plUiAccessRequest r;
    r.m_Id = id;
    r.m_Action = plUiAccessAction::SetValue;
    r.m_sValue = sValue;
    ui.GetAccessTree().PostRequest(r);
  }

  void PostNumber(plUiContext& ui, plUiId id, double fValue)
  {
    plUiAccessRequest r;
    r.m_Id = id;
    r.m_Action = plUiAccessAction::SetValue;
    r.m_fValue = fValue;
    r.m_bHasNumber = true;
    ui.GetAccessTree().PostRequest(r);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessActionsControls)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  std::uint32_t uiBuilds = 0;
  std::uint32_t uiDeploys = 0;
  bool bVerbose = false;
  bool bWrap = false;
  std::uint32_t uiLevel = 0;
  float fVolume = 40.0f;
  std::int32_t iCount = 5;
  plUiSpinBoxState countState;
  plUiTextEditState search;
  search.m_uiMaxLength = 8;
  std::uint32_t uiSegment = 0;

  auto frame = [&](plUiContext& c)
  {
    if (c.Button(c.GetId("build"), plUiRect(10, 10, 100, 30), "Build"))
      ++uiBuilds;
    if (c.Button(c.GetId("deploy"), plUiRect(120, 10, 100, 30), "Deploy", {.m_bDisabled = true}))
      ++uiDeploys;
    c.Checkbox(c.GetId("verbose"), plUiRect(10, 50, 0, 20), "Verbose", bVerbose);
    c.Toggle(c.GetId("wrap"), plUiRect(10, 80, 0, 20), "Wrap", bWrap);
    c.Radio(c.GetId("low"), plUiRect(10, 110, 0, 20), "Low", 0, uiLevel);
    c.Radio(c.GetId("high"), plUiRect(100, 110, 0, 20), "High", 1, uiLevel);
    c.Slider(c.GetId("volume"), plUiRect(10, 140, 200, 44), "Volume", fVolume, 0.0f, 100.0f);
    plUiSpinBox::DrawInt(c, c.GetId("count"), plUiRect(10, 190, 120, 30), countState, iCount, {.m_fMin = 0.0, .m_fMax = 10.0});
    plUiTextEdit::Draw(c, 77, plUiRect(10, 230, 200, 30), search, {.m_sPlaceholder = "Search"});
    c.Segmented(c.GetId("seg"), plUiRect(10, 270, 200, 30), plUiSpan<const plUiStringView>(kActionConfigs, 2), uiSegment);
  };
  h.Frame(frame);

  // Press is a click; a disabled button ignores it.
  Post(ui, ui.GetId("build"), plUiAccessAction::Press);
  Post(ui, ui.GetId("deploy"), plUiAccessAction::Press);
  h.Frame(frame);
  PLUI_TEST_INT(uiBuilds, 1);
  PLUI_TEST_INT(uiDeploys, 0);

  // A request is taken once: the next frame does not press again.
  h.Frame(frame);
  PLUI_TEST_INT(uiBuilds, 1);

  // Toggle flips checkboxes and switches; Select picks a radio and a segment.
  Post(ui, FindId(ui, plUiAccessRole::CheckBox, "Verbose"), plUiAccessAction::Toggle);
  Post(ui, FindId(ui, plUiAccessRole::Switch, "Wrap"), plUiAccessAction::Toggle);
  Post(ui, FindId(ui, plUiAccessRole::RadioButton, "High"), plUiAccessAction::Select);
  Post(ui, FindId(ui, plUiAccessRole::RadioButton, "Release"), plUiAccessAction::Select);
  h.Frame(frame);
  PLUI_TEST_BOOL(bVerbose);
  PLUI_TEST_BOOL(bWrap);
  PLUI_TEST_INT(uiLevel, 1);
  PLUI_TEST_INT(uiSegment, 1);

  // Sliders and spin boxes step and take values, clamped to their range.
  Post(ui, ui.GetId("volume"), plUiAccessAction::Increment);
  Post(ui, ui.GetId("count"), plUiAccessAction::Decrement);
  h.Frame(frame);
  PLUI_TEST_FLOAT(fVolume, 41.0f, 0.001f);
  PLUI_TEST_INT(iCount, 4);

  PostNumber(ui, ui.GetId("volume"), 250.0);
  PostValue(ui, ui.GetId("count"), "7");
  PostValue(ui, 77, "a long search text");
  h.Frame(frame);
  PLUI_TEST_FLOAT(fVolume, 100.0f, 0.001f);
  PLUI_TEST_INT(iCount, 7);
  PLUI_TEST_STRING(search.m_sText, "a long s");

  // Focus moves the keyboard focus and shows the ring.
  Post(ui, ui.GetId("count"), plUiAccessAction::Focus);
  h.Frame(frame);
  PLUI_TEST_BOOL(ui.HasFocus(ui.GetId("count")));
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().GetFocusId() == ui.GetId("count"));

  // With accessibility off, requests are dropped.
  ui.SetAccessibilityEnabled(false);
  Post(ui, ui.GetId("build"), plUiAccessAction::Press);
  h.Frame(frame);
  PLUI_TEST_INT(uiBuilds, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessActionsPopups)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  std::uint32_t uiConfig = 0;
  bool bModal = false;
  std::uint32_t uiOpened = 0;
  plUiToastStack toasts;

  auto frame = [&](plUiContext& c)
  {
    c.Dropdown(c.GetId("config"), plUiRect(10, 10, 200, 30), kActionConfigs, uiConfig);

    c.BeginMenuBar(plUiRect(0, 560, 800, 28));
    if (c.BeginMenu("File"))
    {
      if (c.MenuItem("Open"))
        ++uiOpened;
      c.EndMenu();
    }
    c.EndMenuBar();

    if (bModal)
    {
      c.OpenPopup(c.GetId("about"));
      bModal = false;
    }
    if (c.BeginModal(c.GetId("about"), "About", plUiVec2(300, 200)))
      c.EndModal();

    toasts.Draw(c, plUiRect(0, 0, 800, 600));
  };
  h.Frame(frame);

  // Expand opens a dropdown; Expand on an open one does nothing, and Select picks an item.
  const plUiId comboId = FindId(ui, plUiAccessRole::ComboBox, "");
  PLUI_TEST_BOOL(comboId != 0);
  Post(ui, comboId, plUiAccessAction::Expand);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().Find(comboId)->HasState(plUiAccessState::Expanded));
  Post(ui, comboId, plUiAccessAction::Expand);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().Find(comboId)->HasState(plUiAccessState::Expanded));
  Post(ui, FindId(ui, plUiAccessRole::ListItem, "Shipping"), plUiAccessAction::Select);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_INT(uiConfig, 2);
  PLUI_TEST_BOOL(!ui.GetAccessTree().GetPublished().Find(comboId)->HasState(plUiAccessState::Expanded));

  // A press on a menu bar title opens its menu, and a press on an item runs it.
  Post(ui, FindId(ui, plUiAccessRole::MenuItem, "File"), plUiAccessAction::Press);
  h.Frame(frame);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::MenuItem, "Open") != nullptr);
  Post(ui, FindId(ui, plUiAccessRole::MenuItem, "Open"), plUiAccessAction::Press);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_INT(uiOpened, 1);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::MenuItem, "Open") == nullptr);

  // Dismiss closes a dialog and a toast.
  bModal = true;
  toasts.Show("Saved", plUiToastKind::Info);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::Dialog, "About") != nullptr);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::Status, "Saved") != nullptr);
  Post(ui, FindId(ui, plUiAccessRole::Dialog, "About"), plUiAccessAction::Dismiss);
  Post(ui, FindId(ui, plUiAccessRole::Status, "Saved"), plUiAccessAction::Dismiss);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::Dialog, "About") == nullptr);
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::Status, "Saved") == nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessActionsDataWidgets)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();
  ui.SetAccessibilityEnabled(true);

  plUiTextEditState name;
  name.SetText("Plasma");
  plUiSpinBoxState spin;
  std::int32_t iJobs = 4;
  bool bCommitted = false;

  plUiTableColumn column;
  column.m_sLabel = "Name";
  plUiTableState table;
  plUiTableResult tableResult;

  plUiTreeModel model;
  model.m_GetChildCount = [](std::uint64_t uiParent) -> std::uint32_t
  { return uiParent == plUiTreeRoot ? 2 : (uiParent == 1 ? 1 : 0); };
  model.m_GetChild = [](std::uint64_t uiParent, std::uint32_t uiIndex) -> std::uint64_t
  { return uiParent == plUiTreeRoot ? uiIndex + 1 : uiParent * 10 + uiIndex; };
  model.m_GetLabel = [](std::uint64_t uiItem, plUiString& out_sLabel)
  { out_sLabel = plUiString8::Format("Item {}", uiItem); };
  plUiTreeState tree;

  plUiCanvasState canvas;
  plUiVec2 vNode(600.0f, 20.0f);
  bool bNodeSelected = false;

  auto frame = [&](plUiContext& c)
  {
    plUiTextEditOptions options;
    options.m_sPlaceholder = "Name";
    bool bDone = false;
    plUiTextEdit::Draw(c, c.GetId("name"), plUiRect(0, 0, 200, 28), name, options, &bDone);
    bCommitted |= bDone;

    plUiSpinBoxOptions spinOptions;
    spinOptions.m_fMin = 0.0;
    spinOptions.m_fMax = 10.0;
    plUiSpinBox::DrawInt(c, c.GetId("jobs"), plUiRect(0, 40, 120, 28), spin, iJobs, spinOptions);

    tableResult = plUiTable::Draw(c, c.GetId("table"), plUiRect(0, 80, 300, 100), plUiSpan<const plUiTableColumn>(&column, 1), 20, table,
      [](std::uint32_t uiRow, std::uint32_t, const plUiRect&, plUiTableCellContext& ctx)
      {
        plUiString s;
        s = plUiString8::Format("Row {}", uiRow);
        ctx.Text(s);
      });

    plUiTree::Draw(c, c.GetId("tree"), plUiRect(0, 200, 300, 100), {}, model, tree);

    c.BeginCanvas(c.GetId("canvas"), plUiRect(400, 0, 300, 200), canvas);
    c.SetNextAccessName("Sampler");
    bNodeSelected |= c.CanvasNode(c.GetId("node"), vNode, plUiVec2(100, 50));
    c.EndCanvas();
  };
  h.Frame(frame);

  // SetValue replaces the text and commits it; SetTextSelection moves the caret and the selection.
  PostValue(ui, ui.GetId("name"), "Engine");
  h.Frame(frame);
  PLUI_TEST_STRING(name.m_sText, "Engine");
  PLUI_TEST_BOOL(bCommitted);

  plUiAccessRequest sel;
  sel.m_Id = ui.GetId("name");
  sel.m_Action = plUiAccessAction::SetTextSelection;
  sel.m_iSelStart = 1;
  sel.m_iSelEnd = 3;
  ui.GetAccessTree().PostRequest(sel);
  h.Frame(frame);
  PLUI_TEST_INT(name.m_uiAnchor, 1);
  PLUI_TEST_INT(name.m_uiCaret, 3);

  // The spin box steps and takes a number.
  Post(ui, ui.GetId("jobs"), plUiAccessAction::Increment);
  h.Frame(frame);
  PLUI_TEST_INT(iJobs, 5);
  PostNumber(ui, ui.GetId("jobs"), 9.0);
  h.Frame(frame);
  PLUI_TEST_INT(iJobs, 9);

  // Select on a table row selects it alone, like a click.
  const plUiAccessFrame& f = ui.GetAccessTree().GetPublished();
  plUiId row2 = 0;
  for (const plUiAccessNode& n : f.GetNodes())
  {
    if (n.m_Role == plUiAccessRole::Row && n.m_iRow == 2)
      row2 = n.m_Id;
  }
  Post(ui, row2, plUiAccessAction::Select);
  h.Frame(frame);
  PLUI_TEST_BOOL(tableResult.m_bSelectionChanged);
  PLUI_TEST_BOOL(table.IsSelected(2));
  PLUI_TEST_INT(table.GetSelectionCount(), 1);

  // Expand and Collapse open and close tree items; a no-op is dropped.
  Post(ui, FindId(ui, plUiAccessRole::TreeItem, "Item 1"), plUiAccessAction::Expand);
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(tree.IsExpanded(1));
  PLUI_TEST_BOOL(FindNode(ui, plUiAccessRole::TreeItem, "Item 10") != nullptr);
  Post(ui, FindId(ui, plUiAccessRole::TreeItem, "Item 1"), plUiAccessAction::Expand);
  h.Frame(frame);
  PLUI_TEST_BOOL(tree.IsExpanded(1));
  Post(ui, FindId(ui, plUiAccessRole::TreeItem, "Item 1"), plUiAccessAction::Collapse);
  Post(ui, FindId(ui, plUiAccessRole::TreeItem, "Item 2"), plUiAccessAction::Select);
  h.Frame(frame);
  PLUI_TEST_BOOL(!tree.IsExpanded(1));
  PLUI_TEST_BOOL(tree.IsSelected(2));

  // Select on a canvas node reports it pressed.
  Post(ui, FindId(ui, plUiAccessRole::Group, "Sampler"), plUiAccessAction::Select);
  h.Frame(frame);
  PLUI_TEST_BOOL(bNodeSelected);
}
