// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiTableShared.h>
#include <UiBase/UiHash.h>

using namespace plUiWidgetsShared;

//////////////////////////////////////////////////////////////////////////
// shared header, layout and selection code

namespace plUiTableShared
{
  float ResolveWidths(plUiSpan<const plUiTableColumn> columns, plUiTableHeaderState& ref_header, float fViewWidth, plUiSmallArray<float, 16>& out_widths)
  {
    ref_header.m_Columns.resize(columns.size());
    out_widths.resize(columns.size());

    float fTotal = 0.0f;
    std::uint32_t uiStretch = 0;
    for (std::uint32_t i = 0; i < columns.size(); ++i)
    {
      const plUiTableHeaderState::Column& state = ref_header.m_Columns[i];
      const float fWidth = state.m_fWidth >= 0.0f ? state.m_fWidth : columns[i].m_fWidth;
      out_widths[i] = plUiMath::Max(fWidth, columns[i].m_fMinWidth);
      fTotal += out_widths[i];

      if (columns[i].m_bStretch && !state.m_bUserSized)
        ++uiStretch;
    }

    const float fExtra = fViewWidth - fTotal;
    if (uiStretch > 0 && fExtra > 0.0f)
    {
      for (std::uint32_t i = 0; i < columns.size(); ++i)
      {
        if (columns[i].m_bStretch && !ref_header.m_Columns[i].m_bUserSized)
          out_widths[i] += fExtra / uiStretch;
      }
      fTotal = fViewWidth;
    }

    return fTotal;
  }

  bool DrawHeader(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, plUiTableHeaderState& ref_header,
    plUiSpan<const float> widths, float fScrollX, const plUiTableOptions& options, const plUiFunction<float(std::uint32_t)>& measureColumn)
  {
    const plUiTableOptions& style = options;
    std::int32_t& iResizing = Access::Resizing(ref_header);
    float& fResizeStartWidth = Access::ResizeStartWidth(ref_header);
    float& fResizeStartX = Access::ResizeStartX(ref_header);
    const plUiInputState& in = ref_ui.GetInput();
    const plUiTheme& theme = ref_ui.GetTheme();
    plUiDrawBuilder& b = ref_ui.GetBuilder();
    const TextFont font = GetTextFont(ref_ui, style.m_HeaderFont, style.m_fHeaderFontSize);
    const float fPad = style.m_fCellPadding;

    bool bSortChanged = false;

    b.AddRect(rect, theme.m_Surface, style.m_bFrame ? plUiVec4(2.0f, 8.0f, 0.0f, 0.0f) : plUiVec4::MakeZero());
    b.AddRect(plUiRect(rect.x, rect.y + rect.height - 1.0f, rect.width, 1.0f), theme.m_Line);
    b.PushClip(rect);
    ref_ui.PushId(static_cast<std::uint64_t>(id));

    if (!in.IsButtonDown(plUiMouseButton::Left))
      iResizing = -1;

    // Screen readers get every column header, scrolled out of view or not, in a header row.
    ref_ui.BeginAccessGroup(plUiContext::MakeSubId(id, "##header"), plUiAccessRole::Row, rect);

    struct HeaderLabel
    {
      plUiRect m_Rect;
      plUiStringView m_sText;
      plUiColor8 m_Color;
      plUiTextHAlign::Enum m_Align;
    };
    plUiSmallArray<HeaderLabel, 16> headerLabels;

    float x = rect.x - fScrollX;
    for (std::uint32_t i = 0; i < columns.size(); ++i)
    {
      const plUiTableColumn& column = columns[i];
      const float w = widths[i];
      const plUiRect cell(x, rect.y, w, rect.height);
      x += w;

      {
        const bool bSortedColumn = ref_header.m_iSortColumn == static_cast<std::int32_t>(i);
        plUiAccessBuilder a = ref_ui.Access(ref_ui.GetId(static_cast<std::uint64_t>(i) * 2), plUiAccessRole::ColumnHeader, cell);
        a.Name(column.m_sLabel).Cell(-1, static_cast<std::int32_t>(i));
        if (bSortedColumn)
          a.Value(ref_header.m_bSortAscending ? "ascending" : "descending");
        if (column.m_bSortable)
          a.Actions(plUiAccessAction::Press);
        if (cell.x + cell.width <= rect.x || cell.x >= rect.x + rect.width)
          a.State(plUiAccessState::Offscreen);
      }

      if (cell.x + cell.width + 4.0f < rect.x || cell.x - 4.0f > rect.x + rect.width)
        continue;

      // the separator comes first, so a press on it never sorts
      const plUiRect sep(cell.x + cell.width - 4.0f, rect.y, 8.0f, rect.height);
      bool bSepHovered = false;
      bool bSepHeld = false;
      ref_ui.ButtonBehavior(ref_ui.GetId(static_cast<std::uint64_t>(i) * 2 + 1), sep, &bSepHovered, &bSepHeld);
      if (bSepHovered || bSepHeld)
        ref_ui.SetCursor(plUiCursor::ResizeEW);

      if (bSepHeld && in.WasButtonPressed(plUiMouseButton::Left))
      {
        if (in.m_uiClickCount >= 2)
        {
          // fit the content, or the label without a measure callback
          const float fFit = measureColumn != nullptr ? measureColumn(i) + fPad * 2.0f : Measure(font, column.m_sLabel) + fPad * 2.0f + 14.0f;
          ref_header.m_Columns[i].m_fWidth = plUiMath::Max(fFit, column.m_fMinWidth);
          ref_header.m_Columns[i].m_bUserSized = true;
          iResizing = -1;
        }
        else
        {
          iResizing = static_cast<std::int32_t>(i);
          fResizeStartWidth = w;
          fResizeStartX = in.m_vMousePos.x;
        }
      }
      else if (bSepHeld && iResizing == static_cast<std::int32_t>(i))
      {
        ref_header.m_Columns[i].m_fWidth = plUiMath::Max(fResizeStartWidth + in.m_vMousePos.x - fResizeStartX, column.m_fMinWidth);
        ref_header.m_Columns[i].m_bUserSized = true;
      }

      bool bHovered = false;
      bool bHeld = false;
      if (ref_ui.ButtonBehavior(ref_ui.GetId(static_cast<std::uint64_t>(i) * 2), cell, &bHovered, &bHeld) && column.m_bSortable)
      {
        if (ref_header.m_iSortColumn == static_cast<std::int32_t>(i))
        {
          ref_header.m_bSortAscending = !ref_header.m_bSortAscending;
        }
        else
        {
          ref_header.m_iSortColumn = static_cast<std::int32_t>(i);
          ref_header.m_bSortAscending = true;
        }
        bSortChanged = true;
      }

      if (column.m_bSortable && (bHovered || bHeld))
        b.AddRect(cell, HoverFill(theme));

      const bool bSorted = ref_header.m_iSortColumn == static_cast<std::int32_t>(i);
      const float fArrowRoom = bSorted ? 12.0f : 0.0f;
      const float fPadLeft = (i == 0 && style.m_fFirstCellPadding >= 0.0f) ? style.m_fFirstCellPadding : fPad;
      headerLabels.push_back({plUiRect(cell.x + fPadLeft, cell.y, cell.width - fPadLeft - fPad - fArrowRoom, cell.height), column.m_sLabel, bSorted ? theme.m_Text : theme.m_TextDim, column.m_Align});

      if (bSorted)
      {
        const plUiRect arrow(cell.x + cell.width - 17.0f, cell.y + cell.height * 0.5f - 4.0f, 8.0f, 8.0f);
        b.AddPath(ref_header.m_bSortAscending ? plUiIcons::kSortUp : plUiIcons::kSortDown, arrow, theme.m_AccentInk);
      }

      if (bSepHovered || bSepHeld)
        b.AddRect(plUiRect(cell.x + cell.width - 1.0f, cell.y, 2.0f, cell.height), theme.m_AccentInk);
      else if (i + 1 < columns.size())
        b.AddRect(plUiRect(cell.x + cell.width - 1.0f, cell.y + plUiMath::Round((cell.height - 14.0f) * 0.5f), 1.0f, 14.0f), theme.m_Line);
    }

    for (const HeaderLabel& label : headerLabels)
      DrawTextFitted(ref_ui, font, label.m_Rect, label.m_sText, label.m_Color, label.m_Align);

    ref_ui.EndAccessGroup();
    ref_ui.PopId();
    b.PopClip();
    return bSortChanged;
  }

  void DrawRowBackground(plUiContext& ref_ui, const plUiRect& row, std::uint32_t uiRow, bool bSelected, bool bHovered, bool bFocusRow, bool bWidgetFocused, const plUiTableOptions& style)
  {
    const plUiTheme& theme = ref_ui.GetTheme();
    plUiDrawBuilder& b = ref_ui.GetBuilder();

    if (bSelected)
    {
      b.AddRect(row, SelectionFill(theme, bWidgetFocused));
      if (bWidgetFocused)
        b.AddRect(plUiRect(row.x, row.y, 2.0f, row.height), theme.m_Accent);
    }
    else if (bHovered)
      b.AddRect(row, HoverFill(theme));
    else if (style.m_bAlternateRows && (uiRow & 1u) != 0)
      b.AddRect(row, AltRowFill(theme));

    if (bFocusRow && bWidgetFocused)
      b.AddRectOutline(row, theme.m_AccentInk, 1.0f);
  }

  void RowSelection::SetRange(std::uint32_t uiFirst, std::uint32_t uiLast, bool bSelected)
  {
    for (std::uint32_t i = uiFirst; i <= uiLast; ++i)
      SetSelected(i, bSelected);
  }

  plUiTableOptions ResolveOptions(const plUiTheme& theme, const plUiTableOptions& options)
  {
    plUiTableOptions resolved = options;
    if (resolved.m_fFontSize <= 0.0f)
      resolved.m_fFontSize = theme.m_fFontSize;
    return resolved;
  }

  bool ClickRow(RowSelection& ref_sel, std::uint32_t uiRow, const plUiModifiers& modifiers)
  {
    if (modifiers.m_bShift)
    {
      std::uint32_t uiAnchor = ref_sel.GetAnchor();
      if (uiAnchor >= ref_sel.GetRowCount())
      {
        uiAnchor = uiRow;
        ref_sel.SetAnchor(uiRow);
      }

      if (!modifiers.m_bCtrl)
        ref_sel.Clear();
      ref_sel.SetRange(plUiMath::Min(uiAnchor, uiRow), plUiMath::Max(uiAnchor, uiRow), true);
      ref_sel.SetFocus(uiRow);
      return true;
    }

    if (modifiers.m_bCtrl)
    {
      ref_sel.SetSelected(uiRow, !ref_sel.IsSelected(uiRow));
      ref_sel.SetAnchor(uiRow);
      ref_sel.SetFocus(uiRow);
      return true;
    }

    ref_sel.Clear();
    ref_sel.SetSelected(uiRow, true);
    ref_sel.SetAnchor(uiRow);
    ref_sel.SetFocus(uiRow);
    return true;
  }

  bool RightClickRow(RowSelection& ref_sel, std::uint32_t uiRow)
  {
    ref_sel.SetFocus(uiRow);
    if (ref_sel.IsSelected(uiRow))
      return false;

    ref_sel.Clear();
    ref_sel.SetSelected(uiRow, true);
    ref_sel.SetAnchor(uiRow);
    return true;
  }

  bool NavigateKey(RowSelection& ref_sel, const plUiKeyEvent& e, std::uint32_t uiPageRows, bool& out_bSelectionChanged, bool& out_bActivate)
  {
    const std::uint32_t uiCount = ref_sel.GetRowCount();
    if (uiCount == 0)
      return false;

    const bool bCtrl = e.m_Modifiers.m_bCtrl;
    const bool bShift = e.m_Modifiers.m_bShift;
    const std::uint32_t uiFocus = ref_sel.GetFocus() < uiCount ? ref_sel.GetFocus() : plUiInvalidIndex;
    const std::int64_t iFocus = uiFocus == plUiInvalidIndex ? -1 : static_cast<std::int64_t>(uiFocus);
    const std::int64_t iPage = plUiMath::Max<std::int64_t>(1, uiPageRows);

    std::int64_t iTarget = 0;
    switch (e.m_Key)
    {
      case plUiKey::Up:
        iTarget = iFocus < 0 ? 0 : iFocus - 1;
        break;
      case plUiKey::Down:
        iTarget = iFocus < 0 ? 0 : iFocus + 1;
        break;
      case plUiKey::PageUp:
        iTarget = iFocus < 0 ? 0 : iFocus - iPage;
        break;
      case plUiKey::PageDown:
        iTarget = iFocus < 0 ? 0 : iFocus + iPage;
        break;
      case plUiKey::Home:
        iTarget = 0;
        break;
      case plUiKey::End:
        iTarget = static_cast<std::int64_t>(uiCount) - 1;
        break;

      case plUiKey::A:
        if (!bCtrl)
          return false;
        ref_sel.SetRange(0, uiCount - 1, true);
        out_bSelectionChanged = true;
        return true;

      case plUiKey::Enter:
        if (uiFocus == plUiInvalidIndex)
          return false;
        out_bActivate = true;
        return true;

      case plUiKey::Space:
        if (uiFocus == plUiInvalidIndex)
          return false;
        if (bCtrl)
          ref_sel.SetSelected(uiFocus, !ref_sel.IsSelected(uiFocus));
        else
          ref_sel.SetSelected(uiFocus, true);
        ref_sel.SetAnchor(uiFocus);
        out_bSelectionChanged = true;
        return true;

      default:
        return false;
    }

    const std::uint32_t uiTarget = static_cast<std::uint32_t>(plUiMath::Clamp<std::int64_t>(iTarget, 0, static_cast<std::int64_t>(uiCount) - 1));
    ref_sel.SetFocus(uiTarget);

    if (bShift)
    {
      std::uint32_t uiAnchor = ref_sel.GetAnchor();
      if (uiAnchor >= uiCount)
      {
        uiAnchor = uiFocus != plUiInvalidIndex ? uiFocus : uiTarget;
        ref_sel.SetAnchor(uiAnchor);
      }

      if (!bCtrl)
        ref_sel.Clear();
      ref_sel.SetRange(plUiMath::Min(uiAnchor, uiTarget), plUiMath::Max(uiAnchor, uiTarget), true);
      out_bSelectionChanged = true;
    }
    else if (!bCtrl)
    {
      ref_sel.Clear();
      ref_sel.SetSelected(uiTarget, true);
      ref_sel.SetAnchor(uiTarget);
      out_bSelectionChanged = true;
    }

    return true;
  }

  void EnsureRowVisible(double& ref_fScrollY, std::uint32_t uiRow, float fRowHeight, float fViewHeight)
  {
    const double fTop = uiRow * static_cast<double>(fRowHeight);
    if (fTop < ref_fScrollY)
      ref_fScrollY = fTop;
    else if (fTop + fRowHeight > ref_fScrollY + fViewHeight)
      ref_fScrollY = fTop + fRowHeight - fViewHeight;
  }

  plUiId AccessRowId(plUiId id, std::uint64_t uiKey)
  {
    const plUiId rowId = plUiHash::XxHash32(&uiKey, sizeof(uiKey), plUiContext::MakeSubId(id, "##row"));
    return rowId != 0 ? rowId : 1;
  }

  bool AccessRowRequests(plUiContext& ref_ui, plUiId rowId, std::uint32_t uiRow, RowSelection& ref_sel, std::uint32_t& ref_uiScrollTo)
  {
    if (ref_ui.TakeAccessAction(rowId, plUiAccessAction::ScrollIntoView))
    {
      ref_uiScrollTo = uiRow;
      ref_ui.RequestRedraw(0.0f);
    }

    if (!ref_ui.TakeAccessAction(rowId, plUiAccessAction::Select))
      return false;

    // like a plain click: the row alone, and the anchor and focus on it; rows drawn before this one show it next frame
    ref_ui.RequestRedraw(0.0f);
    ref_sel.Clear();
    ref_sel.SetSelected(uiRow, true);
    ref_sel.SetAnchor(uiRow);
    ref_sel.SetFocus(uiRow);
    return true;
  }

  std::uint32_t AccessCell(plUiContext& ref_ui, plUiId rowId, std::uint32_t uiRow, std::uint32_t uiColumn, const plUiRect& cell)
  {
    if (!ref_ui.GetAccessTree().IsBuilding())
      return plUiInvalidIndex;

    plUiId cellId = plUiHash::XxHash32(&uiColumn, sizeof(uiColumn), rowId);
    cellId = cellId != 0 ? cellId : 1;
    plUiAccessBuilder a = ref_ui.Access(cellId, plUiAccessRole::Cell, cell);
    a.Cell(static_cast<std::int32_t>(uiRow), static_cast<std::int32_t>(uiColumn));
    return a.IsActive() ? a.GetIndex() : plUiInvalidIndex;
  }

  void DeferredTextBatch::Reset(const plUiRectU32& baseClip)
  {
    m_BaseClip = baseClip;
    m_Entries.clear();
    m_sTextBuffer.clear();
  }

  void DeferredTextBatch::Append(const plUiWidgetsShared::TextFont& font, const plUiRect& rect, plUiStringView sText, const plUiColor8& color, plUiTextHAlign::Enum align)
  {
    if (sText.empty() || rect.width <= 0.0f)
      return;

    DeferredTextEntry entry;
    entry.m_Font = font;
    entry.m_Rect = rect;
    entry.m_uiOffset = static_cast<std::uint32_t>(m_sTextBuffer.size());
    entry.m_uiLength = static_cast<std::uint32_t>(sText.size());
    entry.m_Color = color;
    entry.m_Align = align;
    m_sTextBuffer.append(sText.data(), sText.size());
    m_Entries.push_back(entry);
  }

  void DeferredTextBatch::Flush(plUiContext& ref_ui)
  {
    for (const DeferredTextEntry& e : m_Entries)
    {
      const plUiStringView s(m_sTextBuffer.data() + e.m_uiOffset, e.m_uiLength);
      DrawTextFitted(ref_ui, e.m_Font, e.m_Rect, s, e.m_Color, e.m_Align);
    }
    m_Entries.clear();
    m_sTextBuffer.clear();
  }

  ScopedDeferredTextBatch::ScopedDeferredTextBatch(const plUiRectU32& baseClip)
  {
    thread_local DeferredTextBatch s_SharedBatch;
    if (!s_SharedBatch.m_bInUse)
    {
      s_SharedBatch.m_bInUse = true;
      m_pBatch = &s_SharedBatch;
    }
    else
    {
      m_pBatch = &m_Fallback;
    }
    m_pBatch->Reset(baseClip);
  }

  ScopedDeferredTextBatch::~ScopedDeferredTextBatch()
  {
    if (m_pBatch != &m_Fallback)
      m_pBatch->m_bInUse = false;
  }
} // namespace plUiTableShared

using namespace plUiTableShared;

//////////////////////////////////////////////////////////////////////////
// plUiTableState

void plUiTableState::SetSelected(std::uint32_t uiRow, bool bSelected)
{
  if (uiRow >= m_Selection.size())
  {
    if (!bSelected)
      return;
    m_Selection.resize(uiRow + 1);
  }
  m_Selection[uiRow] = bSelected;
}

void plUiTableState::SelectRange(std::uint32_t uiFirst, std::uint32_t uiLast, bool bSelected)
{
  if (uiFirst > uiLast)
    plUiMath::Swap(uiFirst, uiLast);

  if (uiLast >= m_Selection.size())
  {
    if (!bSelected)
      uiLast = static_cast<std::uint32_t>(m_Selection.size()) - 1;
    else
      m_Selection.resize(uiLast + 1);
  }

  if (m_Selection.empty() || uiFirst > uiLast)
    return;

  std::fill(m_Selection.begin() + uiFirst, m_Selection.begin() + uiLast + 1, bSelected);
}

void plUiTableState::SelectOnly(std::uint32_t uiRow)
{
  ClearSelection();
  SetSelected(uiRow, true);
  m_uiAnchorRow = uiRow;
  m_uiFocusRow = uiRow;
}

void plUiTableState::ClearSelection()
{
  std::fill(m_Selection.begin(), m_Selection.end(), false);
}

std::uint32_t plUiTableState::GetSelectionCount() const
{
  return static_cast<std::uint32_t>(std::count(m_Selection.begin(), m_Selection.end(), true));
}

void plUiTableState::GetSelectedRows(plUiArray<std::uint32_t>& out_rows) const
{
  out_rows.clear();
  for (std::uint32_t i = 0; i < m_Selection.size(); ++i)
  {
    if (m_Selection[i])
      out_rows.push_back(i);
  }
}

void plUiTableState::SetRowCount(std::uint32_t uiRowCount)
{
  m_Selection.resize(uiRowCount);

  if (m_uiAnchorRow != plUiInvalidIndex && m_uiAnchorRow >= uiRowCount)
    m_uiAnchorRow = plUiInvalidIndex;
  if (m_uiFocusRow != plUiInvalidIndex && m_uiFocusRow >= uiRowCount)
    m_uiFocusRow = uiRowCount > 0 ? uiRowCount - 1 : plUiInvalidIndex;
}

//////////////////////////////////////////////////////////////////////////
// plUiTableCellContext

plUiTableCellContext::plUiTableCellContext(plUiContext& ref_ui, const plUiTableOptions& options, const plUiRect& cell, plUiTextHAlign::Enum align, bool bSelected, bool bHovered)
  : m_Ui(ref_ui)
  , m_Options(options)
  , m_Cell(cell)
  , m_Align(align)
  , m_fCursorX(cell.x + options.m_fCellPadding)
  , m_bSelected(bSelected)
  , m_bHovered(bHovered)
{
}

plUiRect plUiTableCellContext::GetContentRect() const
{
  const float fRight = m_Cell.x + m_Cell.width - m_Options.m_fCellPadding;
  return plUiRect(m_fCursorX, m_Cell.y, plUiMath::Max(fRight - m_fCursorX, 0.0f), m_Cell.height);
}

plUiColor8 plUiTableCellContext::GetTextColor() const
{
  return m_Ui.GetTheme().m_Text;
}

void plUiTableCellContext::Text(plUiStringView sText, plUiColor8 color)
{
  const TextFont font = GetTextFont(m_Ui, m_Options.m_Font, m_Options.m_fFontSize);
  const plUiRect content = GetContentRect();
  const plUiColor8 ink = color.a == 0 ? GetTextColor() : color;
  if (m_pDeferredText != nullptr && GetBuilder().GetCurrentClip() == m_pDeferredText->m_BaseClip)
    m_pDeferredText->Append(font, content, sText, ink, m_Align);
  else
    DrawTextFitted(m_Ui, font, content, sText, ink, m_Align);
  m_fCursorX = m_Cell.x + m_Cell.width - m_Options.m_fCellPadding;
  AccessText(sText);
}

void plUiTableCellContext::AccessText(plUiStringView sText)
{
  if (m_uiAccessCell == plUiInvalidIndex || sText.empty())
    return;

  if (!m_sAccessText.empty())
    m_sAccessText.append(", ");
  m_sAccessText.append(sText);
  plUiAccessBuilder(&m_Ui.GetAccessTree(), m_uiAccessCell).Name(m_sAccessText);
}

void plUiTableCellContext::TextDim(plUiStringView sText)
{
  Text(sText, m_Ui.GetTheme().m_TextDim);
}

void plUiTableCellContext::StatusDot(const plUiColor8& color)
{
  const plUiRect r = Reserve(14.0f);
  GetBuilder().AddRect(plUiRect(r.x, r.y + r.height * 0.5f - 4.0f, 8.0f, 8.0f), color, 4.0f);
}

void plUiTableCellContext::Icon(plUiStringView sPathData, plUiColor8 color)
{
  const float fSize = m_Options.m_fFontSize + 1.0f;
  const plUiRect r = Reserve(fSize + 6.0f);
  GetBuilder().AddPath(sPathData, plUiRect(r.x, r.y + (r.height - fSize) * 0.5f, fSize, fSize), color.a == 0 ? m_Ui.GetTheme().m_TextDim : color);
}

void plUiTableCellContext::ProgressBar(float fFraction, plUiColor8 color)
{
  const plUiTheme& theme = m_Ui.GetTheme();
  const plUiRect r = GetContentRect();
  const plUiRect track(r.x, r.y + r.height * 0.5f - 3.0f, r.width, 6.0f);
  const plUiColor8 fill = color.a == 0 ? theme.m_Accent : color;

  GetBuilder().AddRect(track, theme.m_Line, 3.0f);
  if (fFraction < 0.0f)
  {
    // indeterminate: a stripe slides along the track, or rests in the middle with reduced motion
    const bool bStill = theme.m_bReducedMotion;
    const float fPhase = bStill ? 0.5f : plUiMath::Mod(m_Ui.GetTime() * 0.8f, 1.0f);
    const float fStripe = track.width * 0.3f;
    const float fStart = track.x - fStripe + (track.width + fStripe) * fPhase;
    const float x0 = plUiMath::Max(fStart, track.x);
    const float x1 = plUiMath::Min(fStart + fStripe, track.x + track.width);
    if (x1 > x0)
      GetBuilder().AddRect(plUiRect(x0, track.y, x1 - x0, track.height), fill, 3.0f);
    if (!bStill)
      m_Ui.RequestRedraw(0.0f);
  }
  else
  {
    const float fWidth = track.width * plUiMath::Clamp(fFraction, 0.0f, 1.0f);
    if (fWidth > 0.0f)
      GetBuilder().AddRect(plUiRect(track.x, track.y, fWidth, track.height), fill, 3.0f);
  }

  m_fCursorX = r.x + r.width;

  if (m_uiAccessCell != plUiInvalidIndex)
  {
    plUiString sPercent;
    if (fFraction < 0.0f)
      sPercent = "busy";
    else
      sPercent = plUiString8::Format("{} %", static_cast<std::int32_t>(plUiMath::Round(plUiMath::Clamp(fFraction, 0.0f, 1.0f) * 100.0f)));
    AccessText(sPercent);
  }
}

void plUiTableCellContext::Badge(plUiStringView sLabel, const plUiColor8& color)
{
  const plUiTheme& theme = m_Ui.GetTheme();
  const TextFont font = GetTextFont(m_Ui, plUiFontSlot::SemiBold, m_Options.m_fFontSize - 1.5f);
  const float fWidth = plUiMath::Min(Measure(font, sLabel) + 12.0f, GetContentRect().width);
  const plUiRect r = Reserve(fWidth + 6.0f);
  const plUiRect badge(r.x, r.y + r.height * 0.5f - 9.0f, fWidth, 18.0f);

  GetBuilder().AddRect(badge, plUiTheme::Fade(color, theme.m_bLight ? 0.14f : 0.20f), plUiTheme::Slant(5.0f));
  GetBuilder().AddRectOutline(badge, plUiTheme::Fade(color, 0.55f), 1.0f, plUiTheme::Slant(5.0f));
  const plUiRect textRect(badge.x + 6.0f, badge.y, badge.width - 12.0f, badge.height);
  const plUiColor8 textColor = theme.m_bLight ? plUiTheme::Mix(color, theme.m_Text, 0.35f) : color;
  if (m_pDeferredText != nullptr && GetBuilder().GetCurrentClip() == m_pDeferredText->m_BaseClip)
    m_pDeferredText->Append(font, textRect, sLabel, textColor, plUiTextHAlign::Left);
  else
    DrawTextFitted(m_Ui, font, textRect, sLabel, textColor);
  AccessText(sLabel);
}

plUiRect plUiTableCellContext::Reserve(float fWidth)
{
  const plUiRect content = GetContentRect();
  const float w = plUiMath::Min(fWidth, content.width);
  m_fCursorX += w;
  return plUiRect(content.x, content.y, w, content.height);
}

//////////////////////////////////////////////////////////////////////////
// plUiTable

namespace
{
  class TableSelection final : public RowSelection
  {
  public:
    TableSelection(plUiTableState& ref_state, std::uint32_t uiRowCount)
      : m_State(ref_state)
      , m_uiRowCount(uiRowCount)
    {
    }

    std::uint32_t GetRowCount() const override { return m_uiRowCount; }
    bool IsSelected(std::uint32_t uiRow) const override { return m_State.IsSelected(uiRow); }
    void SetSelected(std::uint32_t uiRow, bool bSelected) override { m_State.SetSelected(uiRow, bSelected); }
    void SetRange(std::uint32_t uiFirst, std::uint32_t uiLast, bool bSelected) override { m_State.SelectRange(uiFirst, uiLast, bSelected); }
    void Clear() override { m_State.ClearSelection(); }
    std::uint32_t GetAnchor() const override { return m_State.m_uiAnchorRow; }
    void SetAnchor(std::uint32_t uiRow) override { m_State.m_uiAnchorRow = uiRow; }
    std::uint32_t GetFocus() const override { return m_State.m_uiFocusRow; }
    void SetFocus(std::uint32_t uiRow) override { m_State.m_uiFocusRow = uiRow; }

  private:
    plUiTableState& m_State;
    std::uint32_t m_uiRowCount;
  };
} // namespace

plUiTableResult plUiTable::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpan<const plUiTableColumn> columns, std::uint32_t uiRowCount,
  const plUiTableModel& model, plUiTableState& ref_state, const plUiTableOptions& options)
{
  plUiTableResult result;
  plUiTableState& s = ref_state;
  const plUiInputState& in = ref_ui.GetInput();
  const plUiTheme& theme = ref_ui.GetTheme();
  const plUiTableOptions style = ResolveOptions(theme, options);
  const auto& drawCell = model.m_DrawCell;
  plUiDrawBuilder& b = ref_ui.GetBuilder();

  s.SetRowCount(uiRowCount);
  TableSelection selection(s, uiRowCount);

  // --- layout ---
  const float fHeaderH = style.m_bShowHeader ? style.m_fHeaderHeight : 0.0f;
  const float fRowH = plUiMath::Max(style.m_fRowHeight, 1.0f);
  const double fContentH = uiRowCount * static_cast<double>(fRowH);
  const float fBodyH = rect.height - fHeaderH;

  bool bVBar = fContentH > fBodyH;
  float fViewW = rect.width - (bVBar ? kScrollbarSize : 0.0f);
  plUiSmallArray<float, 16> widths;
  float fTotalW = ResolveWidths(columns, s.m_Header, fViewW, widths);
  const bool bHBar = fTotalW > fViewW + 0.5f;
  if (bHBar && !bVBar && fContentH > fBodyH - kScrollbarSize)
  {
    bVBar = true;
    fViewW -= kScrollbarSize;
    fTotalW = ResolveWidths(columns, s.m_Header, fViewW, widths);
  }

  const plUiRect headerRect(rect.x, rect.y, fViewW, fHeaderH);
  const plUiRect body(rect.x, rect.y + fHeaderH, fViewW, fBodyH - (bHBar ? kScrollbarSize : 0.0f));
  const double fMaxY = plUiMath::Max(0.0, fContentH - body.height);
  const double fMaxX = plUiMath::Max(0.0, static_cast<double>(fTotalW) - fViewW);
  const std::uint32_t uiPageRows = static_cast<std::uint32_t>(plUiMath::Max(1.0f, plUiMath::Floor(body.height / fRowH) - 1.0f));

  ref_ui.FocusTabStop(id);

  // The table node holds the header row and the visible rows; screen readers learn the full size from the counts.
  ref_ui.BeginAccessGroup(id, plUiAccessRole::Table, rect)
    .RowCount(static_cast<std::int32_t>(uiRowCount), static_cast<std::int32_t>(columns.size()))
    .Focusable()
    .State(plUiAccessState::Multiselectable)
    .Actions(plUiAccessAction::Focus);

  if (style.m_bFrame)
    b.AddRect(rect, theme.m_Field, plUiTheme::Slant(8.0f));

  // --- header (sticky: it does not scroll vertically) ---
  if (style.m_bShowHeader)
    result.m_bSortChanged = DrawHeader(ref_ui, id, headerRect, columns, s.m_Header, widths, static_cast<float>(s.m_fScrollX), style, model.m_MeasureColumn);

  // --- wheel ---
  const bool bOverBody = plUiContext::Hit(body, in.m_vMousePos) && (ref_ui.IsHot(body) || ref_ui.GetActiveId() == id);
  if (bOverBody && !in.m_vWheel.IsZero())
  {
    // the wheel is in logical px
    if (in.m_Modifiers.m_bShift && in.m_vWheel.x == 0.0f)
      s.m_fScrollX -= in.m_vWheel.y;
    else
    {
      s.m_fScrollY -= in.m_vWheel.y;
      s.m_fScrollX += in.m_vWheel.x;
    }
  }

  // --- keyboard ---
  if (ref_ui.HasFocus(id))
  {
    for (const plUiKeyEvent& e : in.m_KeyEvents)
    {
      bool bActivate = false;
      if (NavigateKey(selection, e, uiPageRows, result.m_bSelectionChanged, bActivate))
      {
        if (bActivate)
          result.m_uiActivatedRow = s.m_uiFocusRow;
        else if (s.m_uiFocusRow != plUiInvalidIndex)
          s.m_uiScrollToRow = s.m_uiFocusRow;
      }
    }
  }

  // --- scrollbars ---
  if (bVBar)
    Scrollbar(ref_ui, id ^ 0x68e31da4u, plUiRect(rect.x + rect.width - kScrollbarSize, body.y, kScrollbarSize, body.height), true, fContentH, body.height, s.m_fScrollY, s.m_fGrabV);
  if (bHBar)
    Scrollbar(ref_ui, id ^ 0x1b56c4e9u, plUiRect(rect.x, rect.y + rect.height - kScrollbarSize, fViewW, kScrollbarSize), false, fTotalW, fViewW, s.m_fScrollX, s.m_fGrabH);

  // --- mouse on the rows ---
  auto rowAt = [&](float fY) -> std::uint32_t
  {
    const double fRow = (fY - body.y + s.m_fScrollY) / fRowH;
    if (fRow < 0.0 || fRow >= uiRowCount)
      return plUiInvalidIndex;
    return static_cast<std::uint32_t>(fRow);
  };

  bool bHovered = false;
  bool bHeld = false;
  ref_ui.ButtonBehavior(id, body, &bHovered, &bHeld);

  if (bHeld && in.WasButtonPressed(plUiMouseButton::Left))
  {
    ref_ui.SetFocus(id);
    const std::uint32_t uiRow = rowAt(in.m_vMousePos.y);
    if (uiRow == plUiInvalidIndex)
    {
      if (!in.m_Modifiers.m_bCtrl && !in.m_Modifiers.m_bShift && s.GetSelectionCount() > 0)
      {
        s.ClearSelection();
        result.m_bSelectionChanged = true;
      }
    }
    else if (in.m_uiClickCount == 2 && !in.m_Modifiers.m_bCtrl && !in.m_Modifiers.m_bShift)
    {
      result.m_uiActivatedRow = uiRow;
    }
    else
    {
      result.m_bSelectionChanged |= ClickRow(selection, uiRow, in.m_Modifiers);
    }
  }

  if (in.WasButtonPressed(plUiMouseButton::Right) && ref_ui.IsHot(body))
  {
    ref_ui.SetFocus(id);
    const std::uint32_t uiRow = rowAt(in.m_vMousePos.y);
    if (uiRow != plUiInvalidIndex)
    {
      result.m_bSelectionChanged |= RightClickRow(selection, uiRow);
      result.m_uiContextRow = uiRow;
      result.m_vContextPos = in.m_vMousePos;
    }
  }

  if (in.WasButtonPressed(plUiMouseButton::Left) && !plUiContext::Hit(rect, in.m_vMousePos) && ref_ui.HasFocus(id))
    ref_ui.ClearFocus();

  if (bHovered)
    result.m_uiHoveredRow = rowAt(in.m_vMousePos.y);

  // --- scroll ---
  if (s.m_uiScrollToRow != plUiInvalidIndex)
  {
    if (s.m_uiScrollToRow < uiRowCount)
      EnsureRowVisible(s.m_fScrollY, s.m_uiScrollToRow, fRowH, body.height);
    s.m_uiScrollToRow = plUiInvalidIndex;
  }
  s.m_fScrollY = plUiMath::Clamp(s.m_fScrollY, 0.0, fMaxY);
  s.m_fScrollX = plUiMath::Clamp(s.m_fScrollX, 0.0, fMaxX);

  // --- rows: only the visible ones ---
  const bool bFocused = ref_ui.HasFocus(id);
  b.PushClip(body);

  const std::uint32_t uiFirst = static_cast<std::uint32_t>(plUiMath::Floor(s.m_fScrollY / fRowH));
  const std::uint32_t uiLast = plUiMath::Min(uiRowCount, static_cast<std::uint32_t>(plUiMath::Ceil((s.m_fScrollY + body.height) / fRowH)));

  // Pass 1: draw every visible row background together so untextured fills merge into one batch.
  const bool bAccessRequests = ref_ui.HasAccessRequests();
  for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
  {
    const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
    const plUiRect rowRect(body.x, y, body.width, fRowH);
    const bool bSelected = s.IsSelected(uiRow);
    const bool bRowHovered = result.m_uiHoveredRow == uiRow;
    DrawRowBackground(ref_ui, rowRect, uiRow, bSelected, bRowHovered, uiRow == s.m_uiFocusRow, bFocused, style);

    if (bAccessRequests)
    {
      const plUiId rowId = AccessRowId(id, uiRow);
      if (AccessRowRequests(ref_ui, rowId, uiRow, selection, s.m_uiScrollToRow))
        result.m_bSelectionChanged = true;
    }
  }

  // Pass 2 & 3: draw cell shapes/custom content and collect cell text into a deferred pass so dots and fills
  // do not alternate with font-atlas text. When the accessibility tree is not being built, iterate column-major
  // so custom labels sharing a font slot merge across all visible rows.
  ScopedDeferredTextBatch deferredText(b.GetCurrentClip());

  if (ref_ui.GetAccessTree().IsBuilding())
  {
    for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
    {
      const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
      const plUiRect rowRect(body.x, y, body.width, fRowH);
      const bool bSelected = s.IsSelected(uiRow);
      const bool bRowHovered = result.m_uiHoveredRow == uiRow;

      const plUiId rowId = AccessRowId(id, uiRow);
      ref_ui.BeginAccessGroup(rowId, plUiAccessRole::Row, rowRect).Cell(static_cast<std::int32_t>(uiRow), -1).Selected(bSelected).Actions(plUiAccessAction::Select | plUiAccessAction::ScrollIntoView);
      if (bFocused && uiRow == s.m_uiFocusRow)
        ref_ui.SetAccessFocus(rowId);

      if (drawCell != nullptr)
      {
        float x = static_cast<float>(body.x - s.m_fScrollX);
        for (std::uint32_t uiCol = 0; uiCol < columns.size(); ++uiCol)
        {
          const float w = widths[uiCol];
          if (x + w > body.x && x < body.x + body.width)
          {
            const plUiRect cell(x, y, w, fRowH);
            const float fExtra = (uiCol == 0 && style.m_fFirstCellPadding >= 0.0f) ? style.m_fFirstCellPadding - style.m_fCellPadding : 0.0f;
            plUiTableCellContext ctx(ref_ui, style, plUiRect(cell.x + fExtra, cell.y, cell.width - fExtra, cell.height), columns[uiCol].m_Align, bSelected, bRowHovered);
            ctx.m_uiAccessCell = AccessCell(ref_ui, rowId, uiRow, uiCol, cell);
            ctx.m_pDeferredText = deferredText.Get();
            drawCell(uiRow, uiCol, cell, ctx);
          }
          x += w;
        }
      }

      ref_ui.EndAccessGroup();
    }
  }
  else if (drawCell != nullptr)
  {
    float x = static_cast<float>(body.x - s.m_fScrollX);
    for (std::uint32_t uiCol = 0; uiCol < columns.size(); ++uiCol)
    {
      const float w = widths[uiCol];
      if (x + w > body.x && x < body.x + body.width)
      {
        const float fExtra = (uiCol == 0 && style.m_fFirstCellPadding >= 0.0f) ? style.m_fFirstCellPadding - style.m_fCellPadding : 0.0f;
        const plUiTextHAlign::Enum align = columns[uiCol].m_Align;
        for (std::uint32_t uiRow = uiFirst; uiRow < uiLast; ++uiRow)
        {
          const float y = static_cast<float>(body.y + uiRow * static_cast<double>(fRowH) - s.m_fScrollY);
          const plUiRect cell(x, y, w, fRowH);
          const bool bSelected = s.IsSelected(uiRow);
          const bool bRowHovered = result.m_uiHoveredRow == uiRow;
          plUiTableCellContext ctx(ref_ui, style, plUiRect(cell.x + fExtra, cell.y, cell.width - fExtra, cell.height), align, bSelected, bRowHovered);
          ctx.m_pDeferredText = deferredText.Get();
          drawCell(uiRow, uiCol, cell, ctx);
        }
      }
      x += w;
    }
  }

  deferredText.Get()->Flush(ref_ui);

  b.PopClip();

  // The focused row stays in the tree when it is scrolled out of view, so a screen reader keeps its place.
  if (bFocused && s.m_uiFocusRow < uiRowCount && (s.m_uiFocusRow < uiFirst || s.m_uiFocusRow >= uiLast))
  {
    const plUiId rowId = AccessRowId(id, s.m_uiFocusRow);
    result.m_bSelectionChanged |= AccessRowRequests(ref_ui, rowId, s.m_uiFocusRow, selection, s.m_uiScrollToRow);
    const float y = static_cast<float>(body.y + s.m_uiFocusRow * static_cast<double>(fRowH) - s.m_fScrollY);
    ref_ui.Access(rowId, plUiAccessRole::Row, plUiRect(body.x, y, body.width, fRowH))
      .Cell(static_cast<std::int32_t>(s.m_uiFocusRow), -1)
      .Selected(s.IsSelected(s.m_uiFocusRow))
      .State(plUiAccessState::Offscreen)
      .Actions(plUiAccessAction::Select | plUiAccessAction::ScrollIntoView);
    ref_ui.SetAccessFocus(rowId);
  }

  ref_ui.EndAccessGroup();

  if (style.m_bFrame)
    b.AddRectOutline(rect, theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));

  // With no row to outline, the ring goes round the whole table so keyboard focus is never invisible.
  if (bFocused && s.m_uiFocusRow >= uiRowCount)
    ref_ui.DrawFocusRing(rect, plUiTheme::Slant(8.0f));

  return result;
}
