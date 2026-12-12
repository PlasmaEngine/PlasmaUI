// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiTable.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

namespace
{
  struct TableFixture
  {
    plUiWidgetsTestHarness h;
    plUiTableState state;
    plUiTableColumn columns[3];
    plUiTableResult result;
    std::uint32_t uiRows = 100000;
    plUiRect rect = plUiRect(0, 0, 400, 300);

    std::uint32_t uiCellCalls = 0;
    std::uint32_t uiMinRow = plUiInvalidIndex;
    std::uint32_t uiMaxRow = 0;
    float fMeasure = 0.0f;

    TableFixture()
    {
      columns[0].m_sLabel = "Name";
      columns[0].m_fWidth = 100.0f;
      columns[1].m_sLabel = "Status";
      columns[1].m_fWidth = 100.0f;
      columns[1].m_bSortable = false;
      columns[2].m_sLabel = "Progress";
      columns[2].m_fWidth = 80.0f;
      columns[2].m_bStretch = true;
    }

    void Frame()
    {
      uiCellCalls = 0;
      uiMinRow = plUiInvalidIndex;
      uiMaxRow = 0;

      h.Frame([&](plUiContext& ui)
        {
          plUiTableModel model;
          if (fMeasure > 0.0f)
            model.m_MeasureColumn = [this](std::uint32_t) { return fMeasure; };

          model.m_DrawCell = [this](std::uint32_t uiRow, std::uint32_t uiCol, const plUiRect&, plUiTableCellContext& ctx)
            {
              ++uiCellCalls;
              uiMinRow = plUiMath::Min(uiMinRow, uiRow);
              uiMaxRow = plUiMath::Max(uiMaxRow, uiRow);
              if (uiCol == 0)
                ctx.Text("row");
              else if (uiCol == 1)
                ctx.StatusDot(plUiColor8(0, 255, 0));
              else
                ctx.ProgressBar(0.5f);
            };

          result = plUiTable::Draw(ui, ui.GetId("Table"), rect, plUiSpan<const plUiTableColumn>(columns, 3), uiRows, model, state);
        });
    }

    /// Runs a press and a release at vPos; returns the result of the press frame.
    plUiTableResult Click(const plUiVec2& vPos, plUiMouseButton button = plUiMouseButton::Left, std::uint8_t uiClicks = 1)
    {
      h.MoveMouse(vPos);
      h.Press(button, uiClicks);
      Frame();
      const plUiTableResult pressResult = result;
      h.Release(button);
      Frame();
      return pressResult;
    }

    plUiTableResult ClickRow(std::uint32_t uiRow, bool bCtrl = false, bool bShift = false)
    {
      h.Input.m_Modifiers.m_bCtrl = bCtrl;
      h.Input.m_Modifiers.m_bShift = bShift;
      const plUiTableResult r = Click(RowPos(uiRow));
      h.Input.m_Modifiers = plUiModifiers();
      return r;
    }

    void Key(plUiKey key, bool bCtrl = false, bool bShift = false)
    {
      h.Key(key, bCtrl, bShift);
      Frame();
      h.Input.m_Modifiers = plUiModifiers();
    }

    /// The middle of a row while scrolled to the top: 28 px header, 26 px rows.
    static plUiVec2 RowPos(std::uint32_t uiRow) { return plUiVec2(50.0f, 28.0f + uiRow * 26.0f + 13.0f); }

    std::uint32_t Selected() const { return state.GetSelectionCount(); }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TableVirtualisation)
{
  TableFixture f;

  // 272 px of body at 26 px per row: rows 0 to 10, three columns each
  f.Frame();
  PLUI_TEST_INT(f.uiCellCalls, 11 * 3);
  PLUI_TEST_INT(f.uiMinRow, 0);
  PLUI_TEST_INT(f.uiMaxRow, 10);

  f.state.m_fScrollY = 26.0 * 50000;
  f.Frame();
  PLUI_TEST_INT(f.uiMinRow, 50000);
  PLUI_TEST_INT(f.uiMaxRow, 50010);
  PLUI_TEST_INT(f.uiCellCalls, 11 * 3);

  // the wheel scrolls by its value in logical px
  f.h.MoveMouse(plUiVec2(100, 100));
  f.Frame();
  f.h.Input.m_vWheel = plUiVec2(0.0f, 130.0f);
  f.Frame();
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), 26.0f * 50000 - 130.0f, 0.01f);
  PLUI_TEST_INT(f.uiMinRow, 49995);

  // columns are only drawn while they are in view: 100 + 2000 + 80 px across 390 px; the row count stays 11, as
  // 262 px of body (less the horizontal scrollbar) still shows rows 0 to 10
  f.state.m_fScrollY = 0.0;
  f.columns[1].m_fWidth = 2000.0f;
  f.Frame();
  PLUI_TEST_INT(f.uiCellCalls, 11 * 2);
  f.state.m_fScrollX = 1000.0;
  f.Frame();
  PLUI_TEST_INT(f.uiCellCalls, 11);
  f.state.m_fScrollX = 5000.0;
  f.Frame();
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollX), 2180.0f - 390.0f, 0.01f);
  PLUI_TEST_INT(f.uiCellCalls, 11 * 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TableSortAndResize)
{
  TableFixture f;
  f.uiRows = 20;
  f.Frame();

  // a click on a sortable header sorts by it, another flips the direction
  plUiTableResult r = f.Click(plUiVec2(40, 14));
  PLUI_TEST_BOOL(!r.m_bSortChanged);
  PLUI_TEST_BOOL(f.result.m_bSortChanged);
  PLUI_TEST_INT(f.state.m_Header.m_iSortColumn, 0);
  PLUI_TEST_BOOL(f.state.m_Header.m_bSortAscending);
  f.Click(plUiVec2(40, 14));
  PLUI_TEST_BOOL(f.result.m_bSortChanged);
  PLUI_TEST_BOOL(!f.state.m_Header.m_bSortAscending);

  // a column that is not sortable ignores clicks
  f.Click(plUiVec2(150, 14));
  PLUI_TEST_BOOL(!f.result.m_bSortChanged);
  PLUI_TEST_INT(f.state.m_Header.m_iSortColumn, 0);

  // dragging the separator after the first column resizes it, without sorting
  f.h.MoveMouse(plUiVec2(100, 14));
  f.Frame();
  PLUI_TEST_BOOL(f.h.Ui().GetRequestedCursor() == plUiCursor::ResizeEW);
  f.h.Press();
  f.Frame();
  f.h.MoveMouse(plUiVec2(140, 14));
  f.Frame();
  f.h.Release();
  f.Frame();
  PLUI_TEST_FLOAT(f.state.m_Header.m_Columns[0].m_fWidth, 140.0f, 0.01f);
  PLUI_TEST_BOOL(f.state.m_Header.m_Columns[0].m_bUserSized);
  PLUI_TEST_BOOL(!f.result.m_bSortChanged);
  PLUI_TEST_BOOL(!f.state.m_Header.m_bSortAscending);

  // the minimum width holds
  f.h.Press();
  f.Frame();
  f.h.MoveMouse(plUiVec2(0, 14));
  f.Frame();
  f.h.Release();
  f.Frame();
  PLUI_TEST_FLOAT(f.state.m_Header.m_Columns[0].m_fWidth, 32.0f, 0.01f);

  // a double-click on the separator fits the column to the measured content plus padding
  f.fMeasure = 200.0f;
  f.Click(plUiVec2(32, 14));
  f.Click(plUiVec2(32, 14), plUiMouseButton::Left, 2);
  PLUI_TEST_FLOAT(f.state.m_Header.m_Columns[0].m_fWidth, 216.0f, 0.01f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TableSelection)
{
  TableFixture f;
  f.Frame();

  f.ClickRow(2);
  PLUI_TEST_BOOL(f.result.m_bSelectionChanged || f.state.IsSelected(2));
  PLUI_TEST_INT(f.Selected(), 1);
  PLUI_TEST_BOOL(f.state.IsSelected(2));

  // Ctrl+click toggles, Shift+click selects the range from the anchor
  f.ClickRow(5, true);
  PLUI_TEST_INT(f.Selected(), 2);
  f.ClickRow(8, false, true);
  PLUI_TEST_INT(f.Selected(), 4);
  PLUI_TEST_BOOL(f.state.IsSelected(5) && f.state.IsSelected(6) && f.state.IsSelected(7) && f.state.IsSelected(8));
  PLUI_TEST_BOOL(!f.state.IsSelected(2));
  f.ClickRow(5, true);
  PLUI_TEST_INT(f.Selected(), 3);

  // keyboard
  f.ClickRow(8);
  f.Key(plUiKey::Down);
  PLUI_TEST_INT(f.state.m_uiFocusRow, 9);
  PLUI_TEST_INT(f.Selected(), 1);
  f.Key(plUiKey::Down, false, true);
  f.Key(plUiKey::Down, false, true);
  PLUI_TEST_INT(f.Selected(), 3);
  PLUI_TEST_BOOL(f.state.IsSelected(9) && f.state.IsSelected(10) && f.state.IsSelected(11));
  f.Key(plUiKey::Up, true);
  PLUI_TEST_INT(f.state.m_uiFocusRow, 10);
  PLUI_TEST_INT(f.Selected(), 3);
  f.Key(plUiKey::Home);
  PLUI_TEST_INT(f.state.m_uiFocusRow, 0);
  PLUI_TEST_INT(f.Selected(), 1);
  f.Key(plUiKey::PageDown);
  PLUI_TEST_INT(f.state.m_uiFocusRow, 9);

  // End scrolls the last row into view
  f.Key(plUiKey::End);
  PLUI_TEST_INT(f.state.m_uiFocusRow, 99999);
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), 100000.0f * 26.0f - 272.0f, 1.0f);
  PLUI_TEST_INT(f.uiMaxRow, 99999);

  f.Key(plUiKey::A, true);
  PLUI_TEST_INT(f.Selected(), 100000);
  PLUI_TEST_BOOL(f.result.m_bSelectionChanged);

  // Enter activates the focus row
  f.Key(plUiKey::Enter);
  PLUI_TEST_INT(f.result.m_uiActivatedRow, 99999);

  // back at the top: double-click activates
  f.Key(plUiKey::Home);
  f.ClickRow(3);
  const plUiTableResult r = f.Click(TableFixture::RowPos(3), plUiMouseButton::Left, 2);
  PLUI_TEST_INT(r.m_uiActivatedRow, 3);

  // right-click selects an unselected row alone and reports it; on a selected row it keeps the selection
  f.ClickRow(1);
  f.ClickRow(2, false, true);
  plUiTableResult ctx = f.Click(TableFixture::RowPos(2), plUiMouseButton::Right);
  PLUI_TEST_INT(ctx.m_uiContextRow, 2);
  PLUI_TEST_INT(f.Selected(), 2);
  ctx = f.Click(TableFixture::RowPos(6), plUiMouseButton::Right);
  PLUI_TEST_INT(ctx.m_uiContextRow, 6);
  PLUI_TEST_INT(f.Selected(), 1);
  PLUI_TEST_BOOL(f.state.IsSelected(6));

  // a click below the last row clears the selection
  f.uiRows = 3;
  f.Frame();
  f.Click(TableFixture::RowPos(6));
  PLUI_TEST_INT(f.Selected(), 0);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ListViewWithoutHeader)
{
  // a single column without a header is a plain list
  plUiWidgetsTestHarness h;
  plUiTableState state;
  plUiTableColumn column;
  column.m_bStretch = true;
  plUiTableOptions options;
  options.m_bShowHeader = false;

  std::uint32_t uiCalls = 0;
  float fCellWidth = 0.0f;
  auto draw = [&](plUiContext& ui)
  {
    plUiTable::Draw(ui, ui.GetId("List"), plUiRect(0, 0, 200, 104), plUiSpan<const plUiTableColumn>(&column, 1), 4,
      {.m_DrawCell = [&](std::uint32_t, std::uint32_t, const plUiRect& cell, plUiTableCellContext&)
        {
          ++uiCalls;
          fCellWidth = cell.width;
        }},
      state, options);
  };

  h.Frame(draw);
  PLUI_TEST_INT(uiCalls, 4);
  PLUI_TEST_FLOAT(fCellWidth, 200.0f, 0.01f);

  h.Click(plUiVec2(50, 13 + 26 * 3), draw);
  PLUI_TEST_BOOL(state.IsSelected(3));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TableTwoPassBatching)
{
  TableFixture f;
  f.rect = plUiRect(0, 0, 400, 600);
  f.uiRows = 20;
  f.state.SelectOnly(2);
  f.Frame();

  // Frame, header (fills + labels), body (all row backgrounds + dots/bars merged + all cell text merged), frame outline.
  PLUI_TEST_BOOL(f.h.Output().m_Batches.size() <= 8);
  PLUI_TEST_INT(f.uiCellCalls, 20 * 3);
}
