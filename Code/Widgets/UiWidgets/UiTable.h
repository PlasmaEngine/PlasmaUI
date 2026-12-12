// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiWidgets/UiContext.h>

namespace plUiTableShared
{
  struct DeferredTextBatch;
  struct Access;
}

/// \brief One column of a plUiTable or plUiTree.
struct plUiTableColumn
{
  plUiStringView m_sLabel;
  float m_fWidth = 120.0f;   ///< initial width; the state keeps the user's width
  float m_fMinWidth = 32.0f;
  plUiTextHAlign::Enum m_Align = plUiTextHAlign::Left;
  bool m_bSortable = true;
  bool m_bStretch = false;   ///< takes a share of the width left over, until the user resizes it
};

/// \brief Options of plUiTable and plUiTree: metrics and look. Colours come from plUiTheme.
struct plUiTableOptions
{
  float m_fRowHeight = 26.0f;
  float m_fHeaderHeight = 28.0f;
  float m_fCellPadding = 8.0f;
  float m_fFirstCellPadding = -1.0f; ///< left padding of the first column; negative uses m_fCellPadding
  float m_fFontSize = 0.0f;   ///< cell text; 0 uses the theme's m_fFontSize
  float m_fHeaderFontSize = 11.5f;
  float m_fIndent = 16.0f;     ///< per tree level
  plUiFontSlot m_Font = plUiFontSlot::Body;
  plUiFontSlot m_HeaderFont = plUiFontSlot::SemiBold;
  bool m_bShowHeader = true;   ///< false makes a plain list
  bool m_bAlternateRows = true;
  bool m_bFrame = true;
};

/// \brief Column widths and sorting, shared by plUiTableState and plUiTreeState.
struct plUiTableHeaderState
{
  struct Column
  {
    float m_fWidth = -1.0f; ///< < 0: the column's initial width
    bool m_bUserSized = false;
  };

  plUiArray<Column> m_Columns;

  /// The sort column, -1 for none. Clicking a sortable header sets it, clicking it again flips the direction; the app
  /// sorts its rows when Draw() reports the change.
  std::int32_t m_iSortColumn = -1;
  bool m_bSortAscending = true;

  /// The column whose separator is being dragged, or -1.
  std::int32_t GetResizingColumn() const { return m_iResizing; }

private:
  friend struct plUiTableShared::Access;

  // resize drag between frames
  std::int32_t m_iResizing = -1;
  float m_fResizeStartWidth = 0.0f;
  float m_fResizeStartX = 0.0f;
};

/// \brief The app-owned state of a plUiTable: columns, sort, selection and scroll.
///
/// Rows are addressed by their display position, 0 to row count - 1. The app keeps the mapping to its data (usually a
/// sorted index array) and clears or remaps the selection when it re-sorts.
struct PLUI_WIDGETS_API plUiTableState
{
  plUiTableHeaderState m_Header;

  plUiArray<bool> m_Selection;
  std::uint32_t m_uiAnchorRow = plUiInvalidIndex;
  std::uint32_t m_uiFocusRow = plUiInvalidIndex;

  double m_fScrollY = 0.0;
  double m_fScrollX = 0.0;

  /// Draw() scrolls this row into view once, then resets it.
  std::uint32_t m_uiScrollToRow = plUiInvalidIndex;

  bool IsSelected(std::uint32_t uiRow) const { return uiRow < m_Selection.size() && m_Selection[uiRow]; }
  void SetSelected(std::uint32_t uiRow, bool bSelected);
  void SelectRange(std::uint32_t uiFirst, std::uint32_t uiLast, bool bSelected = true);
  void SelectOnly(std::uint32_t uiRow);
  void ClearSelection();
  std::uint32_t GetSelectionCount() const;
  void GetSelectedRows(plUiArray<std::uint32_t>& out_rows) const;

  /// Sizes the selection to uiRowCount rows, dropping selected rows beyond it.
  void SetRowCount(std::uint32_t uiRowCount);

private:
  friend class plUiTable;

  // scrollbar thumb drags between frames
  float m_fGrabV = 0.0f;
  float m_fGrabH = 0.0f;
};

/// \brief Passed to the cell callback: the cell's rect and state, and helpers that draw the usual cell contents.
///
/// The helpers fill the cell from left to right: an icon or status dot first, then text in the room that is left. Only
/// plUiTable and plUiTree create one.
class PLUI_WIDGETS_API plUiTableCellContext
{
public:
  plUiContext& GetUi() { return m_Ui; }
  plUiDrawBuilder& GetBuilder() { return m_Ui.GetBuilder(); }
  const plUiTheme& GetTheme() const { return m_Ui.GetTheme(); }

  /// The whole cell, and the part inside the padding that the helpers have not used yet.
  const plUiRect& GetCellRect() const { return m_Cell; }
  plUiRect GetContentRect() const;

  bool IsSelected() const { return m_bSelected; }
  bool IsHovered() const { return m_bHovered; }

  /// The colour text gets by default: brighter on selected and hovered rows.
  plUiColor8 GetTextColor() const;

  /// Text in the remaining room, aligned like the column and cut with an ellipsis when it does not fit. A colour with
  /// alpha 0 means GetTextColor().
  void Text(plUiStringView sText, plUiColor8 color = plUiColor8(0, 0, 0, 0));

  /// Text in the theme's dim colour.
  void TextDim(plUiStringView sText);

  /// A small filled circle, e.g. a build status.
  void StatusDot(const plUiColor8& color);

  /// An SVG path icon (see plUiIcons) in a square of the font size.
  void Icon(plUiStringView sPathData, plUiColor8 color = plUiColor8(0, 0, 0, 0));

  /// A thin progress bar over the remaining room; fFraction is clamped to 0..1, below 0 shows an indeterminate stripe.
  void ProgressBar(float fFraction, plUiColor8 color = plUiColor8(0, 0, 0, 0));

  /// A small rounded label tinted with color.
  void Badge(plUiStringView sLabel, const plUiColor8& color);

  /// Reserves fWidth px of the remaining room, e.g. for custom drawing, and returns that rect.
  plUiRect Reserve(float fWidth);

  /// Adds sText to what screen readers read for this cell. Text(), TextDim(), Badge() and ProgressBar() do this
  /// themselves; call it for custom drawing.
  void AccessText(plUiStringView sText);

private:
  friend class plUiTable;
  friend class plUiTree;

  plUiTableCellContext(plUiContext& ref_ui, const plUiTableOptions& options, const plUiRect& cell, plUiTextHAlign::Enum align, bool bSelected, bool bHovered);

  plUiContext& m_Ui;
  const plUiTableOptions& m_Options;
  plUiRect m_Cell;
  plUiTextHAlign::Enum m_Align;
  float m_fCursorX;
  bool m_bSelected;
  bool m_bHovered;
  std::uint32_t m_uiAccessCell = plUiInvalidIndex; ///< the cell's node in the accessibility tree, if it is being built
  plUiString m_sAccessText;
  plUiTableShared::DeferredTextBatch* m_pDeferredText = nullptr;
};

/// \brief What happened in a plUiTable this frame.
struct plUiTableResult
{
  bool m_bSortChanged = false;      ///< the app re-sorts by m_Header.m_iSortColumn / m_bSortAscending
  bool m_bSelectionChanged = false;
  std::uint32_t m_uiActivatedRow = plUiInvalidIndex; ///< double-click or Enter
  std::uint32_t m_uiContextRow = plUiInvalidIndex;   ///< right-clicked; the app opens its context menu at m_vContextPos
  plUiVec2 m_vContextPos = plUiVec2::MakeZero();
  std::uint32_t m_uiHoveredRow = plUiInvalidIndex;
};

/// \brief Callbacks through which plUiTable reads the app's rows. Both run inside Draw() only; captures need to live
/// until it returns.
struct plUiTableModel
{
  /// Draws the cell of row uiRow (a display position) in column uiColumn. Called for each visible cell.
  plUiFunction<void(std::uint32_t uiRow, std::uint32_t uiColumn, const plUiRect& cell, plUiTableCellContext& ref_ctx)> m_DrawCell;

  /// Optional: the width column uiColumn needs for its widest content, used by double-clicking a header separator.
  /// Without it the column fits its header label.
  plUiFunction<float(std::uint32_t uiColumn)> m_MeasureColumn;
};

/// \brief A virtualised table: only the visible rows are drawn, so 100k rows cost about as much as a screenful.
///
/// The data stays with the app and is read through plUiTableModel: m_DrawCell is called for each visible cell. Clicking
/// a sortable header sets or flips the sort; dragging a header separator resizes a column and double-clicking it fits
/// the column (to m_MeasureColumn, or to the header label without one). Rows are selected by click, Ctrl+click
/// (toggle), Shift+click (range) and the keys Up/Down/Page Up/Page Down/Home/End (Shift extends, Ctrl moves only the
/// focus, Ctrl+Space toggles); Ctrl+A selects all. Double-click and Enter activate a row; right-click selects it
/// (unless it already is) and reports it.
class PLUI_WIDGETS_API plUiTable
{
public:
  static plUiTableResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, std::uint32_t uiRowCount,
    const plUiTableModel& model, plUiTableState& ref_state, const plUiTableOptions& options = {});
};
