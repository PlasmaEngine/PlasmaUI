// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiTable.h>

/// \brief The parent id that asks a plUiTreeModel for its top-level items. It is never an item id.
inline constexpr std::uint64_t plUiTreeRoot = 0xFFFFFFFFFFFFFFFFull;

/// \brief "No item" in plUiTreeState and plUiTreeResult, such as no focus or nothing activated. It is never an item id.
inline constexpr std::uint64_t plUiTreeNoItem = 0xFFFFFFFFFFFFFFFFull;

/// \brief Callbacks through which plUiTree reads the app's model. Item ids are the app's own; they must be unique and
/// stay the same across frames (expansion and selection are kept by id), and neither plUiTreeRoot nor plUiTreeNoItem.
/// The callbacks run inside Draw() only; captures need to live until it returns.
struct plUiTreeModel
{
  /// Number of children of uiParent (plUiTreeRoot for the top level). Required.
  plUiFunction<std::uint32_t(std::uint64_t uiParent)> m_GetChildCount;

  /// Id of child uiIndex of uiParent. Required.
  plUiFunction<std::uint64_t(std::uint64_t uiParent, std::uint32_t uiIndex)> m_GetChild;

  /// Text of the first column. Without it, m_DrawCell draws the first column too.
  plUiFunction<void(std::uint64_t uiItem, plUiString& out_sLabel)> m_GetLabel;

  /// Optional SVG path icon (see plUiIcons) in front of the label; an empty view for none.
  plUiFunction<plUiStringView(std::uint64_t uiItem)> m_GetIcon;

  /// Draws the other columns (and the first one without m_GetLabel). For the first column, the cell starts after the
  /// indentation and the chevron.
  plUiFunction<void(std::uint64_t uiItem, std::uint32_t uiColumn, const plUiRect& cell, plUiTableCellContext& ref_ctx)> m_DrawCell;
};

/// \brief The app-owned state of a plUiTree: expanded items, selection, columns and scroll.
struct PLUI_WIDGETS_API plUiTreeState
{
  /// One visible row of the flattened tree, rebuilt by every Draw().
  struct Row
  {
    std::uint64_t m_uiItem = plUiTreeRoot;
    std::uint32_t m_uiParentRow = plUiInvalidIndex; ///< plUiInvalidIndex at the top level
    std::uint16_t m_uiDepth = 0;
    bool m_bHasChildren = false;
  };

  plUiTableHeaderState m_Header;
  plUiHashSet<std::uint64_t> m_Expanded;
  plUiHashSet<std::uint64_t> m_Selection;
  std::uint64_t m_uiAnchorItem = plUiTreeNoItem;
  std::uint64_t m_uiFocusItem = plUiTreeNoItem;

  double m_fScrollY = 0.0;
  double m_fScrollX = 0.0;

  /// Draw() scrolls this item into view once (when it is visible in the flattened tree), then resets it.
  std::uint64_t m_uiScrollToItem = plUiTreeNoItem;

  bool IsExpanded(std::uint64_t uiItem) const { return m_Expanded.contains(uiItem); }
  void SetExpanded(std::uint64_t uiItem, bool bExpanded);
  bool IsSelected(std::uint64_t uiItem) const { return m_Selection.contains(uiItem); }
  void SetSelected(std::uint64_t uiItem, bool bSelected);
  void SelectOnly(std::uint64_t uiItem);
  void ClearSelection() { m_Selection.clear(); }
  std::uint32_t GetSelectionCount() const { return static_cast<std::uint32_t>(m_Selection.size()); }

  /// The selected items, sorted by id.
  void GetSelectedItems(plUiArray<std::uint64_t>& out_items) const;

  /// The visible rows of the last Draw(): the expanded part of the model, flattened depth first.
  plUiSpan<const Row> GetRows() const { return m_Rows; }

  /// The row index of uiItem in the last flattened tree, or plUiInvalidIndex.
  std::uint32_t FindRow(std::uint64_t uiItem) const;

private:
  friend class plUiTree;

  plUiArray<Row> m_Rows;

  // scrollbar thumb drags between frames
  float m_fGrabV = 0.0f;
  float m_fGrabH = 0.0f;
};

/// \brief What happened in a plUiTree this frame.
struct plUiTreeResult
{
  bool m_bSortChanged = false;
  bool m_bSelectionChanged = false;
  bool m_bExpansionChanged = false;
  std::uint64_t m_uiActivatedItem = plUiTreeNoItem; ///< double-click or Enter
  std::uint64_t m_uiContextItem = plUiTreeNoItem;   ///< right-clicked; the app opens its context menu at m_vContextPos
  plUiVec2 m_vContextPos = plUiVec2::MakeZero();
  std::uint64_t m_uiHoveredItem = plUiTreeNoItem;
};

/// \brief A virtualised column tree (outline).
///
/// The model stays with the app and is read through plUiTreeModel. The expanded items are flattened into rows every
/// frame and only the visible rows are drawn. Columns work like plUiTable's (pass none for a single unlabeled column
/// without a header). Clicking a chevron, or double-clicking a row, toggles it. Left collapses or goes to the parent,
/// Right expands or goes to the first child, Up/Down/Page Up/Page Down/Home/End move, Enter activates; selection
/// follows plUiTable's mouse and keyboard rules.
class PLUI_WIDGETS_API plUiTree
{
public:
  static plUiTreeResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, const plUiTreeModel& model,
    plUiTreeState& ref_state, const plUiTableOptions& options = {});
};
