// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiTree.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

namespace
{
  /// Small model: root -> 1, 2, 3; 1 -> 10, 11; 11 -> 110. The big model has uiBigCount top-level items and no children.
  struct TreeFixture
  {
    plUiWidgetsTestHarness h;
    plUiTreeState state;
    plUiTreeResult result;
    plUiTreeModel model;
    std::uint32_t uiBigCount = 0;

    std::uint32_t uiLabelCalls = 0;
    plUiHashSet<std::uint64_t> drawnItems;

    TreeFixture()
    {
      model.m_GetChildCount = [this](std::uint64_t uiParent) -> std::uint32_t
      {
        if (uiBigCount > 0)
          return uiParent == plUiTreeRoot ? uiBigCount : 0;

        switch (uiParent)
        {
          case plUiTreeRoot:
            return 3;
          case 1:
            return 2;
          case 11:
            return 1;
          default:
            return 0;
        }
      };

      model.m_GetChild = [this](std::uint64_t uiParent, std::uint32_t uiIndex) -> std::uint64_t
      {
        if (uiBigCount > 0 || uiParent == plUiTreeRoot)
          return uiIndex + 1;
        return uiParent * 10 + uiIndex;
      };

      model.m_GetLabel = [this](std::uint64_t uiItem, plUiString& out_sLabel)
      {
        ++uiLabelCalls;
        drawnItems.insert(uiItem);
        out_sLabel = plUiString8::Format("Item {}", uiItem);
      };
    }

    void Frame()
    {
      uiLabelCalls = 0;
      drawnItems.clear();
      h.Frame([&](plUiContext& ui) { result = plUiTree::Draw(ui, ui.GetId("Tree"), plUiRect(0, 0, 300, 300), {}, model, state); });
    }

    /// Runs a press and a release at vPos; returns the result of the press frame.
    plUiTreeResult Click(const plUiVec2& vPos, std::uint8_t uiClicks = 1)
    {
      h.MoveMouse(vPos);
      h.Press(plUiMouseButton::Left, uiClicks);
      Frame();
      const plUiTreeResult pressResult = result;
      h.Release();
      Frame();
      return pressResult;
    }

    plUiTreeResult Key(plUiKey key)
    {
      h.Key(key);
      Frame();
      h.Input.m_Modifiers = plUiModifiers();
      return result;
    }

    /// Without columns there is no header: row r spans y = 26 r to 26 (r + 1).
    static plUiVec2 RowPos(std::uint32_t uiRow, float fX = 150.0f) { return plUiVec2(fX, uiRow * 26.0f + 13.0f); }

    std::uint64_t FocusItem() const { return state.m_uiFocusItem; }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TreeExpandAndKeys)
{
  TreeFixture f;
  f.Frame();
  PLUI_TEST_INT(f.state.GetRows().size(), 3);

  // the chevron of a top-level item sits 4 px in and is 16 px wide
  const plUiTreeResult chevron = f.Click(plUiVec2(10, 13));
  PLUI_TEST_BOOL(chevron.m_bExpansionChanged);
  PLUI_TEST_BOOL(f.state.IsExpanded(1));
  PLUI_TEST_INT(f.state.GetRows().size(), 5);
  PLUI_TEST_INT(f.state.GetRows()[1].m_uiItem, 10);
  PLUI_TEST_INT(f.state.GetRows()[1].m_uiDepth, 1);
  PLUI_TEST_INT(f.state.GetRows()[3].m_uiItem, 2);
  PLUI_TEST_BOOL(f.state.GetSelectionCount() == 0);

  // a click on the label selects instead
  f.Click(TreeFixture::RowPos(0));
  PLUI_TEST_BOOL(f.state.IsSelected(1));
  PLUI_TEST_INT(f.FocusItem(), 1);
  PLUI_TEST_BOOL(f.state.IsExpanded(1));

  // Right on an expanded item goes to its first child, Right on a collapsed one expands it
  f.Key(plUiKey::Right);
  PLUI_TEST_INT(f.FocusItem(), 10);
  PLUI_TEST_BOOL(f.state.IsSelected(10) && !f.state.IsSelected(1));
  f.Key(plUiKey::Down);
  PLUI_TEST_INT(f.FocusItem(), 11);
  f.Key(plUiKey::Right);
  PLUI_TEST_BOOL(f.state.IsExpanded(11));
  PLUI_TEST_INT(f.state.GetRows().size(), 6);
  f.Key(plUiKey::Right);
  PLUI_TEST_INT(f.FocusItem(), 110);

  // Left on a leaf goes to the parent, Left on an expanded item collapses it
  f.Key(plUiKey::Left);
  PLUI_TEST_INT(f.FocusItem(), 11);
  f.Key(plUiKey::Left);
  PLUI_TEST_BOOL(!f.state.IsExpanded(11));
  PLUI_TEST_INT(f.FocusItem(), 11);
  f.Key(plUiKey::Left);
  PLUI_TEST_INT(f.FocusItem(), 1);
  f.Key(plUiKey::Left);
  PLUI_TEST_BOOL(!f.state.IsExpanded(1));
  PLUI_TEST_INT(f.state.GetRows().size(), 3);
  PLUI_TEST_INT(f.FocusItem(), 1);

  f.Key(plUiKey::Down);
  PLUI_TEST_INT(f.FocusItem(), 2);
  PLUI_TEST_INT(f.Key(plUiKey::Enter).m_uiActivatedItem, 2);

  // a double-click activates; on an item with children it also toggles it
  f.Click(TreeFixture::RowPos(2));
  plUiTreeResult r = f.Click(TreeFixture::RowPos(2), 2);
  PLUI_TEST_INT(r.m_uiActivatedItem, 3);
  PLUI_TEST_BOOL(!r.m_bExpansionChanged);

  f.Click(TreeFixture::RowPos(0));
  r = f.Click(TreeFixture::RowPos(0), 2);
  PLUI_TEST_INT(r.m_uiActivatedItem, 1);
  PLUI_TEST_BOOL(f.state.IsExpanded(1));

  // a click below the last row clears the selection
  f.Click(TreeFixture::RowPos(9));
  PLUI_TEST_BOOL(f.state.GetSelectionCount() == 0);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TreeVirtualisation)
{
  TreeFixture f;
  f.uiBigCount = 100000;

  // 300 px at 26 px per row: only the 12 visible labels are asked for
  f.Frame();
  PLUI_TEST_INT(f.state.GetRows().size(), 100000);
  PLUI_TEST_INT(f.uiLabelCalls, 12);
  PLUI_TEST_BOOL(f.drawnItems.contains(1) && f.drawnItems.contains(12));

  // scrolling an item into view draws the rows around it only
  f.state.m_uiScrollToItem = 50000;
  f.Frame();
  PLUI_TEST_BOOL(f.drawnItems.contains(50000));
  PLUI_TEST_BOOL(!f.drawnItems.contains(1));
  PLUI_TEST_BOOL(f.uiLabelCalls <= 13);

  // the wheel scrolls by its value in logical px
  const double fBefore = f.state.m_fScrollY;
  f.h.MoveMouse(plUiVec2(100, 100));
  f.Frame();
  f.h.Input.m_vWheel = plUiVec2(0.0f, 120.0f);
  f.Frame();
  PLUI_TEST_FLOAT(static_cast<float>(fBefore - f.state.m_fScrollY), 120.0f, 0.01f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TreeSelectionState)
{
  TreeFixture f;
  f.Frame();

  // nothing is focused, anchored, activated or hovered at first
  PLUI_TEST_BOOL(f.state.m_uiFocusItem == plUiTreeNoItem);
  PLUI_TEST_BOOL(f.state.m_uiAnchorItem == plUiTreeNoItem);
  PLUI_TEST_BOOL(f.result.m_uiActivatedItem == plUiTreeNoItem);
  PLUI_TEST_BOOL(f.result.m_uiContextItem == plUiTreeNoItem);

  // the app selects and deselects items itself, also ones that are not visible
  f.state.SetSelected(3, true);
  f.state.SetSelected(110, true);
  f.state.SetSelected(1, true);
  PLUI_TEST_INT(f.state.GetSelectionCount(), 3);
  f.state.SetSelected(110, false);
  f.state.SetSelected(110, false);
  PLUI_TEST_INT(f.state.GetSelectionCount(), 2);

  plUiArray<std::uint64_t> items;
  f.state.GetSelectedItems(items);
  PLUI_TEST_INT(items.size(), 2);
  PLUI_TEST_INT(items[0], 1);
  PLUI_TEST_INT(items[1], 3);

  // a click selects the row alone and moves the anchor and focus there
  f.Click(TreeFixture::RowPos(1));
  f.state.GetSelectedItems(items);
  PLUI_TEST_INT(items.size(), 1);
  PLUI_TEST_INT(items[0], 2);
  PLUI_TEST_INT(f.state.m_uiAnchorItem, 2);
  PLUI_TEST_INT(f.state.m_uiFocusItem, 2);

  // the hovered row is reported by item
  f.h.MoveMouse(TreeFixture::RowPos(2));
  f.Frame();
  PLUI_TEST_INT(f.result.m_uiHoveredItem, 3);
}
