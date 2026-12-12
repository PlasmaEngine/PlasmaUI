// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/Implementation/UiWidgetsShared.h>
#include <UiWidgets/UiTable.h>

/// Header, layout and selection code shared by plUiTable and plUiTree. Internal to UiWidgets.
namespace plUiTableShared
{
  /// The width of every column: the user's width or the initial one, at least the minimum, with the room left over
  /// shared by the stretch columns the user has not resized. Returns the total.
  float ResolveWidths(plUiSpan<const plUiTableColumn> columns, plUiTableHeaderState& ref_header, float fViewWidth, plUiSmallArray<float, 16>& out_widths);

  /// Draws the header row in rect with the columns moved left by fScrollX, and handles sorting clicks, separator drags
  /// and separator double-clicks. Returns whether the sort changed.
  bool DrawHeader(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, plUiTableHeaderState& ref_header,
    plUiSpan<const float> widths, float fScrollX, const plUiTableOptions& options, const plUiFunction<float(std::uint32_t)>& measureColumn);

  /// Draws the background of one row.
  void DrawRowBackground(plUiContext& ref_ui, const plUiRect& row, std::uint32_t uiRow, bool bSelected, bool bHovered, bool bFocusRow, bool bWidgetFocused, const plUiTableOptions& options);

  /// options with the defaults that come from the theme filled in (a font size of 0).
  plUiTableOptions ResolveOptions(const plUiTheme& theme, const plUiTableOptions& options);

  /// Reaches the header state's resize drag, which only the table and the tree use.
  struct Access
  {
    static std::int32_t& Resizing(plUiTableHeaderState& ref_header) { return ref_header.m_iResizing; }
    static float& ResizeStartWidth(plUiTableHeaderState& ref_header) { return ref_header.m_fResizeStartWidth; }
    static float& ResizeStartX(plUiTableHeaderState& ref_header) { return ref_header.m_fResizeStartX; }
  };

  /// Rows seen through their display index, so the table (a bitfield) and the tree (a set of item ids) share the
  /// mouse and keyboard selection rules.
  class RowSelection
  {
  public:
    virtual ~RowSelection() = default;
    virtual std::uint32_t GetRowCount() const = 0;
    virtual bool IsSelected(std::uint32_t uiRow) const = 0;
    virtual void SetSelected(std::uint32_t uiRow, bool bSelected) = 0;
    virtual void SetRange(std::uint32_t uiFirst, std::uint32_t uiLast, bool bSelected);
    virtual void Clear() = 0;
    virtual std::uint32_t GetAnchor() const = 0;
    virtual void SetAnchor(std::uint32_t uiRow) = 0;
    virtual std::uint32_t GetFocus() const = 0;
    virtual void SetFocus(std::uint32_t uiRow) = 0;
  };

  /// A left press on uiRow with the given modifiers. Returns whether the selection changed.
  bool ClickRow(RowSelection& ref_sel, std::uint32_t uiRow, const plUiModifiers& modifiers);

  /// A right press on uiRow: selects it alone unless it is already selected. Returns whether the selection changed.
  bool RightClickRow(RowSelection& ref_sel, std::uint32_t uiRow);

  /// Applies a navigation key. Returns whether the key was used; out_bSelectionChanged and out_bActivate report effects.
  bool NavigateKey(RowSelection& ref_sel, const plUiKeyEvent& e, std::uint32_t uiPageRows, bool& out_bSelectionChanged, bool& out_bActivate);

  /// Scrolls so the row is fully visible.
  void EnsureRowVisible(double& ref_fScrollY, std::uint32_t uiRow, float fRowHeight, float fViewHeight);

  /// The accessibility id of the row with uiKey (a display index or an item id) in the table or tree id.
  plUiId AccessRowId(plUiId id, std::uint64_t uiKey);

  /// Takes a screen reader's Select (the row alone, as a click does) and ScrollIntoView for the row with rowId. Returns
  /// whether the selection changed.
  bool AccessRowRequests(plUiContext& ref_ui, plUiId rowId, std::uint32_t uiRow, RowSelection& ref_sel, std::uint32_t& ref_uiScrollTo);

  /// Adds the accessibility node of cell uiColumn in the row with rowId and returns its index, which the cell context's
  /// helpers then name. plUiInvalidIndex while the tree is not being built.
  std::uint32_t AccessCell(plUiContext& ref_ui, plUiId rowId, std::uint32_t uiRow, std::uint32_t uiColumn, const plUiRect& cell);

  /// Collects cell text during the untextured/shape pass of a table or tree so all fills and status dots merge before
  /// font-atlas text is emitted in one sweep.
  struct DeferredTextEntry
  {
    plUiWidgetsShared::TextFont m_Font;
    plUiRect m_Rect;
    std::uint32_t m_uiOffset = 0;
    std::uint32_t m_uiLength = 0;
    plUiColor8 m_Color;
    plUiTextHAlign::Enum m_Align = plUiTextHAlign::Left;
  };

  struct DeferredTextBatch
  {
    plUiRectU32 m_BaseClip = plUiRectU32(0, 0, 0, 0);
    plUiArray<DeferredTextEntry> m_Entries;
    plUiString m_sTextBuffer;
    bool m_bInUse = false;

    void Reset(const plUiRectU32& baseClip);
    void Append(const plUiWidgetsShared::TextFont& font, const plUiRect& rect, plUiStringView sText, const plUiColor8& color, plUiTextHAlign::Enum align);
    void Flush(plUiContext& ref_ui);
  };

  /// Borrows a reusable thread-local DeferredTextBatch (falling back to a local one if nested).
  struct ScopedDeferredTextBatch
  {
    DeferredTextBatch* m_pBatch = nullptr;
    DeferredTextBatch m_Fallback;

    explicit ScopedDeferredTextBatch(const plUiRectU32& baseClip);
    ~ScopedDeferredTextBatch();

    DeferredTextBatch* Get() { return m_pBatch; }
  };
} // namespace plUiTableShared
