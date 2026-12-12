// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiTableShared.h>
#include <UiWidgets/UiTree.h>

#include <algorithm>

using namespace plUiWidgetsShared;
using namespace plUiTableShared;

//////////////////////////////////////////////////////////////////////////
// plUiTreeState

void plUiTreeState::SetExpanded(std::uint64_t uiItem, bool bExpanded)
{
  if (bExpanded)
    m_Expanded.insert(uiItem);
  else
    m_Expanded.erase(uiItem);
}

void plUiTreeState::SetSelected(std::uint64_t uiItem, bool bSelected)
{
  if (bSelected)
    m_Selection.insert(uiItem);
  else
    m_Selection.erase(uiItem);
}

void plUiTreeState::SelectOnly(std::uint64_t uiItem)
{
  m_Selection.clear();
  m_Selection.insert(uiItem);
  m_uiAnchorItem = uiItem;
  m_uiFocusItem = uiItem;
}

void plUiTreeState::GetSelectedItems(plUiArray<std::uint64_t>& out_items) const
{
  out_items.clear();
  out_items.reserve(m_Selection.size());
  for (std::uint64_t uiItem : m_Selection)
    out_items.push_back(uiItem);
  std::sort(out_items.begin(), out_items.end());
}

std::uint32_t plUiTreeState::FindRow(std::uint64_t uiItem) const
{
  for (std::uint32_t i = 0; i < m_Rows.size(); ++i)
  {
    if (m_Rows[i].m_uiItem == uiItem)
      return i;
  }
  return plUiInvalidIndex;
}

//////////////////////////////////////////////////////////////////////////
// plUiTree

namespace
{
  /// Walks the expanded part of the model depth first into ref_rows.
  void Flatten(const plUiTreeModel& model, const plUiTreeState& state, plUiArray<plUiTreeState::Row>& ref_rows)
  {
    ref_rows.clear();
    if (model.m_GetChildCount == nullptr || model.m_GetChild == nullptr)
      return;

    struct Level
    {

      std::uint64_t m_uiParent;
      std::uint32_t m_uiParentRow;
      std::uint32_t m_uiNext;
      std::uint32_t m_uiCount;
    };

    plUiSmallArray<Level, 32> stack;
    stack.push_back({plUiTreeRoot, plUiInvalidIndex, 0, model.m_GetChildCount(plUiTreeRoot)});

    while (!stack.empty())
    {
      const std::uint32_t uiTop = stack.size() - 1;
      if (stack[uiTop].m_uiNext >= stack[uiTop].m_uiCount)
      {
        stack.pop_back();
        continue;
      }

      const std::uint64_t uiItem = model.m_GetChild(stack[uiTop].m_uiParent, stack[uiTop].m_uiNext++);
      const std::uint32_t uiChildren = model.m_GetChildCount(uiItem);

      plUiTreeState::Row& row = ref_rows.emplace_back();
      row.m_uiItem = uiItem;
      row.m_uiParentRow = stack[uiTop].m_uiParentRow;
      row.m_uiDepth = static_cast<std::uint16_t>(plUiMath::Min<std::uint32_t>(uiTop, 0xFFFF));
      row.m_bHasChildren = uiChildren > 0;

      if (uiChildren > 0 && state.IsExpanded(uiItem))
        stack.push_back({uiItem, static_cast<std::uint32_t>(ref_rows.size()) - 1, 0, uiChildren});
    }
  }

  class TreeSelection final : public RowSelection
  {
  public:
    explicit TreeSelection(plUiTreeState& ref_state)
      : m_State(ref_state)
    {
    }

    std::uint32_t GetRowCount() const override { return static_cast<std::uint32_t>(m_State.GetRows().size()); }
    bool IsSelected(std::uint32_t uiRow) const override { return m_State.IsSelected(m_State.GetRows()[uiRow].m_uiItem); }
    void SetSelected(std::uint32_t uiRow, bool bSelected) override
    {
      if (bSelected)
        m_State.m_Selection.insert(m_State.GetRows()[uiRow].m_uiItem);
      else
        m_State.m_Selection.erase(m_State.GetRows()[uiRow].m_uiItem);
    }
    void Clear() override { m_State.m_Selection.clear(); }
    std::uint32_t GetAnchor() const override { return m_State.FindRow(m_State.m_uiAnchorItem); }
    void SetAnchor(std::uint32_t uiRow) override { m_State.m_uiAnchorItem = uiRow < GetRowCount() ? m_State.GetRows()[uiRow].m_uiItem : plUiTreeNoItem; }
    std::uint32_t GetFocus() const override { return m_State.FindRow(m_State.m_uiFocusItem); }
    void SetFocus(std::uint32_t uiRow) override { m_State.m_uiFocusItem = uiRow < GetRowCount() ? m_State.GetRows()[uiRow].m_uiItem : plUiTreeNoItem; }

  private:
    plUiTreeState& m_State;
  };

  constexpr float kChevronBox = 16.0f;

  /// Opens the accessibility group of the item in row uiRow: level, position among its siblings, expansion and
  /// selection. Close it with EndAccessGroup().
  plUiAccessBuilder AccessTreeItem(plUiContext& ref_ui, const plUiTreeModel& model, const plUiTreeState& s, plUiId rowId, std::uint32_t uiRow, const plUiRect& rowRect)
  {
    plUiAccessBuilder a = ref_ui.BeginAccessGroup(rowId, plUiAccessRole::TreeItem, rowRect);
    if (!a.IsActive())
      return a;

    const plUiTreeState::Row& row = s.GetRows()[uiRow];
    const std::uint32_t uiParentRow = row.m_uiParentRow;
    std::uint32_t uiPos = 1;
    for (std::uint32_t i = (uiParentRow == plUiInvalidIndex ? 0 : uiParentRow + 1); i < uiRow; ++i)
    {
      if (s.GetRows()[i].m_uiParentRow == uiParentRow)
        ++uiPos;
    }
    const std::uint64_t uiParent = uiParentRow == plUiInvalidIndex ? plUiTreeRoot : s.GetRows()[uiParentRow].m_uiItem;

    a.Level(row.m_uiDepth + 1u)
      .PosInSet(uiPos, plUiMath::Max(uiPos, model.m_GetChildCount(uiParent)))
      .Cell(static_cast<std::int32_t>(uiRow), -1)
      .Selected(s.IsSelected(row.m_uiItem))
      .Actions(plUiAccessAction::Select | plUiAccessAction::ScrollIntoView);
    if (row.m_bHasChildren)
      a.Expanded(s.IsExpanded(row.m_uiItem)).Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
    return a;
  }
} // namespace

plUiTreeResult plUiTree::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, const plUiTreeModel& model,
  plUiTreeState& ref_state, const plUiTableOptions& options)
{
  plUiTreeResult result;
  plUiTreeState& s = ref_state;
  const plUiInputState& in = ref_ui.GetInput();
  const plUiTheme& theme = ref_ui.GetTheme();
  plUiDrawBuilder& b = ref_ui.GetBuilder();

  // without columns the tree is one stretching column and has no header
  plUiTableOptions style = ResolveOptions(theme, options);
  plUiTableColumn implicitColumn;
  implicitColumn.m_bStretch = true;
  implicitColumn.m_bSortable = false;
  implicitColumn.m_fWidth = 0.0f;
  if (columns.empty())
  {
    columns = plUiSpan<const plUiTableColumn>(&implicitColumn, 1);
    style.m_bShowHeader = false;
  }

  Flatten(model, s, s.m_Rows);
  TreeSelection selection(s);

  // --- layout ---
  const float fHeaderH = style.m_bShowHeader ? style.m_fHeaderHeight : 0.0f;
  const float fRowH = plUiMath::Max(style.m_fRowHeight, 1.0f);
  const float fBodyH = rect.height - fHeaderH;
  auto contentHeight = [&]()
  { return s.m_Rows.size() * static_cast<double>(fRowH); };

  bool bVBar = contentHeight() > fBodyH;
  float fViewW = rect.width - (bVBar ? kScrollbarSize : 0.0f);
  plUiSmallArray<float, 16> widths;
  float fTotalW = ResolveWidths(columns, s.m_Header, fViewW, widths);
  const bool bHBar = fTotalW > fViewW + 0.5f;
  if (bHBar && !bVBar && contentHeight() > fBodyH - kScrollbarSize)
  {
    bVBar = true;
    fViewW -= kScrollbarSize;
    fTotalW = ResolveWidths(columns, s.m_Header, fViewW, widths);
  }

  const plUiRect headerRect(rect.x, rect.y, fViewW, fHeaderH);
  const plUiRect body(rect.x, rect.y + fHeaderH, fViewW, fBodyH - (bHBar ? kScrollbarSize : 0.0f));
  const std::uint32_t uiPageRows = static_cast<std::uint32_t>(plUiMath::Max(1.0f, plUiMath::Floor(body.height / fRowH) - 1.0f));

  ref_ui.FocusTabStop(id);

  ref_ui.BeginAccessGroup(id, plUiAccessRole::Tree, rect)
    .RowCount(-1, style.m_bShowHeader ? static_cast<std::int32_t>(columns.size()) : -1)
    .Focusable()
    .State(plUiAccessState::Multiselectable)
    .Actions(plUiAccessAction::Focus);

  if (style.m_bFrame)
    b.AddRect(rect, theme.m_Field, plUiTheme::Slant(8.0f));

  if (style.m_bShowHeader)
    result.m_bSortChanged = DrawHeader(ref_ui, id, headerRect, columns, s.m_Header, widths, static_cast<float>(s.m_fScrollX), style, {});

  // --- wheel (logical px) ---
  if (plUiContext::Hit(body, in.m_vMousePos) && (ref_ui.IsHot(body) || ref_ui.GetActiveId() == id) && !in.m_vWheel.IsZero())
  {
    if (in.m_Modifiers.m_bShift && in.m_vWheel.x == 0.0f)
      s.m_fScrollX -= in.m_vWheel.y;
    else
    {
      s.m_fScrollY -= in.m_vWheel.y;
      s.m_fScrollX += in.m_vWheel.x;
    }
  }

  auto toggle = [&](std::uint32_t uiRow)
  {
    const std::uint64_t uiItem = s.m_Rows[uiRow].m_uiItem;
    s.SetExpanded(uiItem, !s.IsExpanded(uiItem));
    result.m_bExpansionChanged = true;
  };

  auto moveTo = [&](std::uint32_t uiRow, const plUiModifiers& modifiers)
  {
    selection.SetFocus(uiRow);
    if (!modifiers.m_bCtrl)
    {
      selection.Clear();
      selection.SetSelected(uiRow, true);
      selection.SetAnchor(uiRow);
      result.m_bSelectionChanged = true;
    }
    s.m_uiScrollToItem = s.m_Rows[uiRow].m_uiItem;
  };

  // --- keyboard ---
  if (ref_ui.HasFocus(id))
  {
    for (const plUiKeyEvent& e : in.m_KeyEvents)
    {
      const std::uint32_t uiFocus = selection.GetFocus();
      if ((e.m_Key == plUiKey::Left || e.m_Key == plUiKey::Right) && uiFocus != plUiInvalidIndex)
      {
        const plUiTreeState::Row row = s.m_Rows[uiFocus];
        const bool bExpanded = row.m_bHasChildren && s.IsExpanded(row.m_uiItem);

        if (e.m_Key == plUiKey::Left)
        {
          if (bExpanded)
            toggle(uiFocus);
          else if (row.m_uiParentRow != plUiInvalidIndex)
            moveTo(row.m_uiParentRow, e.m_Modifiers);
        }
        else
        {
          if (row.m_bHasChildren && !bExpanded)
            toggle(uiFocus);
          else if (bExpanded && uiFocus + 1 < s.m_Rows.size() && s.m_Rows[uiFocus + 1].m_uiParentRow == uiFocus)
            moveTo(uiFocus + 1, e.m_Modifiers);
        }

        // later keys this frame see the new rows
        if (result.m_bExpansionChanged)
          Flatten(model, s, s.m_Rows);
        continue;
      }

      bool bActivate = false;
      if (NavigateKey(selection, e, uiPageRows, result.m_bSelectionChanged, bActivate))
      {
        if (bActivate)
          result.m_uiActivatedItem = s.m_uiFocusItem;
        else
          s.m_uiScrollToItem = s.m_uiFocusItem;
      }
    }
  }

  // --- scrollbars ---
  if (bVBar)
    Scrollbar(ref_ui, id ^ 0x68e31da4u, plUiRect(rect.x + rect.width - kScrollbarSize, body.y, kScrollbarSize, body.height), true, contentHeight(), body.height, s.m_fScrollY, s.m_fGrabV);
  if (bHBar)
    Scrollbar(ref_ui, id ^ 0x1b56c4e9u, plUiRect(rect.x, rect.y + rect.height - kScrollbarSize, fViewW, kScrollbarSize), false, fTotalW, fViewW, s.m_fScrollX, s.m_fGrabH);

  // --- mouse ---
  auto rowAt = [&](float fY) -> std::uint32_t
  {
    const double fRow = (fY - body.y + s.m_fScrollY) / fRowH;
    if (fRow < 0.0 || fRow >= s.m_Rows.size())
      return plUiInvalidIndex;
    return static_cast<std::uint32_t>(fRow);
  };

  auto chevronX = [&](std::uint32_t uiRow)
  { return static_cast<float>(body.x - s.m_fScrollX) + style.m_fCellPadding * 0.5f + s.m_Rows[uiRow].m_uiDepth * style.m_fIndent; };

  bool bHovered = false;
  bool bHeld = false;
  ref_ui.ButtonBehavior(id, body, &bHovered, &bHeld);

  if (bHeld && in.WasButtonPressed(plUiMouseButton::Left))
  {
    ref_ui.SetFocus(id);
    const std::uint32_t uiRow = rowAt(in.m_vMousePos.y);
    if (uiRow == plUiInvalidIndex)
    {
      if (!in.m_Modifiers.m_bCtrl && !in.m_Modifiers.m_bShift && s.m_Selection.size() != 0)
      {
        s.ClearSelection();
        result.m_bSelectionChanged = true;
      }
    }
    else
    {
      const float fChevronX = chevronX(uiRow);
      const bool bOnChevron = s.m_Rows[uiRow].m_bHasChildren && in.m_vMousePos.x >= fChevronX && in.m_vMousePos.x < fChevronX + kChevronBox;

      if (bOnChevron)
      {
        toggle(uiRow);
      }
      else if (in.m_uiClickCount == 2 && !in.m_Modifiers.m_bCtrl && !in.m_Modifiers.m_bShift)
      {
        result.m_uiActivatedItem = s.m_Rows[uiRow].m_uiItem;
        if (s.m_Rows[uiRow].m_bHasChildren)
          toggle(uiRow);
      }
      else
      {
        result.m_bSelectionChanged |= ClickRow(selection, uiRow, in.m_Modifiers);
      }
    }
  }

  if (in.WasButtonPressed(plUiMouseButton::Right) && ref_ui.IsHot(body))
  {
    ref_ui.SetFocus(id);
    const std::uint32_t uiRow = rowAt(in.m_vMousePos.y);
    if (uiRow != plUiInvalidIndex)
    {
      result.m_bSelectionChanged |= RightClickRow(selection, uiRow);
      result.m_uiContextItem = s.m_Rows[uiRow].m_uiItem;
      result.m_vContextPos = in.m_vMousePos;
    }
  }

  if (in.WasButtonPressed(plUiMouseButton::Left) && !plUiContext::Hit(rect, in.m_vMousePos) && ref_ui.HasFocus(id))
    ref_ui.ClearFocus();

  // A screen reader selects, expands, collapses or scrolls to an item by its row's id.
  if (ref_ui.HasAccessRequests())
  {
    for (std::uint32_t uiRow = 0; uiRow < s.m_Rows.size(); ++uiRow)
    {
      const plUiTreeState::Row& row = s.m_Rows[uiRow];
      const plUiId rowId = AccessRowId(id, row.m_uiItem);

      std::uint32_t uiScrollRow = plUiInvalidIndex;
      result.m_bSelectionChanged |= AccessRowRequests(ref_ui, rowId, uiRow, selection, uiScrollRow);
      if (uiScrollRow != plUiInvalidIndex)
        s.m_uiScrollToItem = row.m_uiItem;

      plUiAccessRequest request;
      if (row.m_bHasChildren && ref_ui.TakeAccessRequest(rowId, plUiAccessAction::Expand | plUiAccessAction::Collapse, request))
      {
        s.SetExpanded(row.m_uiItem, request.m_Action == plUiAccessAction::Expand);
        result.m_bExpansionChanged = true;
      }
    }
  }

  if (result.m_bExpansionChanged)
    Flatten(model, s, s.m_Rows);

  const std::uint32_t uiRowCount = s.m_Rows.size();
  std::uint32_t uiHoveredRow = plUiInvalidIndex;
  if (bHovered)
  {
    uiHoveredRow = rowAt(in.m_vMousePos.y);
    if (uiHoveredRow != plUiInvalidIndex)
      result.m_uiHoveredItem = s.m_Rows[uiHoveredRow].m_uiItem;
  }

  // --- scroll ---
  if (s.m_uiScrollToItem != plUiTreeNoItem)
  {
    const std::uint32_t uiRow = s.FindRow(s.m_uiScrollToItem);
    if (uiRow != plUiInvalidIndex)
      EnsureRowVisible(s.m_fScrollY, uiRow, fRowH, body.height);
    s.m_uiScrollToItem = plUiTreeNoItem;
  }
  s.m_fScrollY = plUiMath::Clamp(s.m_fScrollY, 0.0, plUiMath::Max(0.0, contentHeight() - body.height));
  s.m_fScrollX = plUiMath::Clamp(s.m_fScrollX, 0.0, plUiMath::Max(0.0, static_cast<double>(fTotalW) - fViewW));

  // --- rows: only the visible ones ---
  const bool bFocused = ref_ui.HasFocus(id);
  const std::uint32_t uiFocusRow = selection.GetFocus();
  b.PushClip(body);

  const std::uint32_t uiFirst = static_cast<std::uint32_t>(plUiMath::Floor(s.m_fScrollY / fRowH));
  const std::uint32_t uiLast = plUiMath::Min(uiRowCount, static_cast<std::uint32_t>(plUiMath::Ceil((s.m_fScrollY + body.height) / fRowH)));

  // Pass 1: draw all visible row backgrounds and expand chevrons together so untextured shapes merge into one batch.
  const float fCol0X = static_cast<float>(body.x - s.m_fScrollX);
  const bool bCol0Visible = !columns.empty() && fCol0X + widths[0] > body.x && fCol0X < body.x + body.width;
  for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
  {
    const plUiTreeState::Row& row = s.m_Rows[uiRow];
    const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
    const bool bSelected = s.IsSelected(row.m_uiItem);
    const bool bRowHovered = uiRow == uiHoveredRow;
    DrawRowBackground(ref_ui, plUiRect(body.x, y, body.width, fRowH), uiRow, bSelected, bRowHovered, uiRow == uiFocusRow, bFocused, style);

    if (bCol0Visible && row.m_bHasChildren)
    {
      const float fChevronX = chevronX(uiRow);
      const bool bExpanded = s.IsExpanded(row.m_uiItem);
      b.AddPath(bExpanded ? plUiIcons::kChevronDown : plUiIcons::kChevronRight, plUiRect(fChevronX + 3.0f, y + fRowH * 0.5f - 5.0f, 10.0f, 10.0f),
        bRowHovered ? theme.m_Text : theme.m_TextDim);
    }
  }

  // Pass 2 & 3: draw cells with deferred text; column-major when the accessibility tree is not being built.
  ScopedDeferredTextBatch deferredText(b.GetCurrentClipPixels());
  plUiString sLabel;

  if (ref_ui.GetAccessTree().IsBuilding())
  {
    for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
    {
      const plUiTreeState::Row& row = s.m_Rows[uiRow];
      const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
      const bool bSelected = s.IsSelected(row.m_uiItem);
      const bool bRowHovered = uiRow == uiHoveredRow;

      // The item's node is named by the first column; the other columns are its cells.
      const plUiId rowId = AccessRowId(id, row.m_uiItem);
      const std::uint32_t uiItemNode = AccessTreeItem(ref_ui, model, s, rowId, uiRow, plUiRect(body.x, y, body.width, fRowH)).GetIndex();
      if (bFocused && uiRow == uiFocusRow)
        ref_ui.SetAccessFocus(rowId);

      float x = fCol0X;
      for (std::uint32_t uiCol = 0; uiCol < columns.size(); ++uiCol)
      {
        const float w = widths[uiCol];
        if (x + w > body.x && x < body.x + body.width)
        {
          plUiRect cell(x, y, w, fRowH);
          if (uiCol == 0)
          {
            const float fInner = chevronX(uiRow) + kChevronBox - style.m_fCellPadding * 0.5f;
            cell = plUiRect(fInner, y, plUiMath::Max(x + w - fInner, 0.0f), fRowH);
          }

          plUiTableCellContext ctx(ref_ui, style, cell, columns[uiCol].m_Align, bSelected, bRowHovered);
          ctx.m_uiAccessCell = uiCol == 0 ? uiItemNode : AccessCell(ref_ui, rowId, uiRow, uiCol, cell);
          ctx.m_pDeferredText = deferredText.Get();
          if (uiCol == 0 && model.m_GetLabel != nullptr)
          {
            if (model.m_GetIcon != nullptr)
            {
              const plUiStringView sIcon = model.m_GetIcon(row.m_uiItem);
              if (!sIcon.empty())
                ctx.Icon(sIcon);
            }

            sLabel.clear();
            model.m_GetLabel(row.m_uiItem, sLabel);
            ctx.Text(sLabel);
          }
          else if (model.m_DrawCell != nullptr)
          {
            model.m_DrawCell(row.m_uiItem, uiCol, cell, ctx);
          }
        }
        x += w;
      }

      ref_ui.EndAccessGroup();
    }
  }
  else
  {
    float x = fCol0X;
    for (std::uint32_t uiCol = 0; uiCol < columns.size(); ++uiCol)
    {
      const float w = widths[uiCol];
      if (x + w > body.x && x < body.x + body.width)
      {
        const plUiTextHAlign align = columns[uiCol].m_Align;
        for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
        {
          const plUiTreeState::Row& row = s.m_Rows[uiRow];
          const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
          const bool bSelected = s.IsSelected(row.m_uiItem);
          const bool bRowHovered = uiRow == uiHoveredRow;

          plUiRect cell(x, y, w, fRowH);
          if (uiCol == 0)
          {
            const float fInner = chevronX(uiRow) + kChevronBox - style.m_fCellPadding * 0.5f;
            cell = plUiRect(fInner, y, plUiMath::Max(x + w - fInner, 0.0f), fRowH);
          }

          plUiTableCellContext ctx(ref_ui, style, cell, align, bSelected, bRowHovered);
          ctx.m_pDeferredText = deferredText.Get();
          if (uiCol == 0 && model.m_GetLabel != nullptr)
          {
            if (model.m_GetIcon != nullptr)
            {
              const plUiStringView sIcon = model.m_GetIcon(row.m_uiItem);
              if (!sIcon.empty())
                ctx.Icon(sIcon);
            }

            sLabel.clear();
            model.m_GetLabel(row.m_uiItem, sLabel);
            ctx.Text(sLabel);
          }
          else if (model.m_DrawCell != nullptr)
          {
            model.m_DrawCell(row.m_uiItem, uiCol, cell, ctx);
          }
        }
      }
      x += w;
    }
  }

  deferredText.Get()->Flush(ref_ui);

  b.PopClip();

  // The focused item stays in the tree when it is scrolled out of view, so a screen reader keeps its place.
  if (bFocused && uiFocusRow != plUiInvalidIndex && uiFocusRow < uiRowCount && (uiFocusRow < uiFirst || uiFocusRow >= uiLast))
  {
    const plUiId rowId = AccessRowId(id, s.m_Rows[uiFocusRow].m_uiItem);
    const float y = static_cast<float>(body.y + uiFocusRow * static_cast<double>(fRowH) - s.m_fScrollY);
    plUiAccessBuilder a = AccessTreeItem(ref_ui, model, s, rowId, uiFocusRow, plUiRect(body.x, y, body.width, fRowH));
    a.State(plUiAccessState::Offscreen);
    if (a.IsActive() && model.m_GetLabel != nullptr)
    {
      sLabel.clear();
      model.m_GetLabel(s.m_Rows[uiFocusRow].m_uiItem, sLabel);
      a.Name(sLabel);
    }
    ref_ui.EndAccessGroup();
    ref_ui.SetAccessFocus(rowId);
  }

  ref_ui.EndAccessGroup();

  if (style.m_bFrame)
    b.AddRectOutline(rect, theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));

  // With no row to outline, the ring goes round the whole tree so keyboard focus is never invisible.
  if (bFocused && (uiFocusRow == plUiInvalidIndex || uiFocusRow >= uiRowCount))
    ref_ui.DrawFocusRing(rect, plUiTheme::Slant(8.0f));

  return result;
}
