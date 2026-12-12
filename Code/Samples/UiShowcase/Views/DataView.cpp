// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Text/UiTextLayout.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>
#include <UiShowcase/Content/ShowcaseSampleData.h>

// Data: a virtualised, sortable table of the sample import's steps, a column tree of its catalog and a filtered list
// of datasets. Columns keep their left edges proportional to the content width; the table and list take spare height.

namespace
{
  using namespace ShowcaseModel;

  constexpr float kDesignWidth = 1168.0f; ///< content width at 1280 x 800, where the spec's positions are measured
  constexpr float kFieldHeight = 28.0f;

  const plUiTableColumn kTableColumns[] = {
    {"DATASET", 128.0f, 96.0f, plUiTextHAlign::Left, true, false},
    {"STEP", 72.0f, 56.0f, plUiTextHAlign::Left, true, false},
    {"FILE", 276.0f, 140.0f, plUiTextHAlign::Left, true, true},
    {"STATE", 96.0f, 96.0f, plUiTextHAlign::Left, true, false},
    {"TIME", 76.0f, 64.0f, plUiTextHAlign::Right, true, false},
  };

  const plUiTableColumn kTreeColumns[] = {
    {"NAME", 264.0f, 140.0f, plUiTextHAlign::Left, false, true},
    {"TYPE", 104.0f, 60.0f, plUiTextHAlign::Left, false, false},
    {"SIZE", 92.0f, 60.0f, plUiTextHAlign::Right, false, false},
  };

  /// The table only grows stretch columns, so on narrow windows the stretch column starts narrower, down to its minimum,
  /// and the fixed columns stay in view.
  template <std::uint32_t N>
  plUiSpan<const plUiTableColumn> FitColumns(const plUiTableColumn (&columns)[N], plUiTableColumn (&out_columns)[N], float fViewWidth)
  {
    float fTotal = 0.0f;
    for (std::uint32_t i = 0; i < N; ++i)
    {
      out_columns[i] = columns[i];
      fTotal += columns[i].m_fWidth;
    }

    // stretch columns give way first, then the others, each down to its minimum
    float fDeficit = fTotal - fViewWidth;
    for (std::uint32_t uiPass = 0; uiPass < 2; ++uiPass)
    {
      for (std::uint32_t i = 0; i < N && fDeficit > 0.0f; ++i)
      {
        if (out_columns[i].m_bStretch != (uiPass == 0))
          continue;
        const float fNew = plUiMath::Max(out_columns[i].m_fMinWidth, out_columns[i].m_fWidth - fDeficit);
        fDeficit -= out_columns[i].m_fWidth - fNew;
        out_columns[i].m_fWidth = fNew;
      }
    }
    return std::span(out_columns);
  }

  plUiTableOptions MakeDataStyle()
  {
    plUiTableOptions style;
    style.m_fRowHeight = 24.0f;
    style.m_fHeaderHeight = 28.0f;
    style.m_fCellPadding = 10.0f;
    style.m_fFirstCellPadding = 12.0f;
    style.m_fFontSize = 12.5f;
    style.m_fHeaderFontSize = 11.0f;
    return style;
  }

  plUiColor8 StateLabelColor(const plUiTheme& T, ActionState state)
  {
    switch (state)
    {
      case ActionState::Failed: return T.m_Error;
      case ActionState::Running:
      case ActionState::Done: return T.m_Text;
      default: return T.m_TextDim;
    }
  }

  /// The state cell: an 8 px dot (or ring) at the cell's padding and the state name after it.
  void DrawStateCell(plUiTableCellContext& ref_ctx, ActionState state)
  {
    plUiContext& ui = ref_ctx.GetUi();
    const plUiTheme& T = ui.GetTheme();
    plUiDrawBuilder& b = ref_ctx.GetBuilder();
    const plUiRect cell = ref_ctx.GetCellRect();
    const plUiRect dot(cell.x + 10.0f, plUiMath::Round(cell.y + cell.height * 0.5f - 4.0f), 8.0f, 8.0f);

    switch (state)
    {
      case ActionState::Running:
        b.AddRect(plUiRect(dot.x - 3.0f, dot.y - 3.0f, 14.0f, 14.0f), plUiTheme::Mix(T.m_Field, T.m_Accent, T.m_bLight ? 0.14f : 0.20f), 7.0f);
        b.AddRect(dot, T.m_Accent, 4.0f);
        break;
      case ActionState::Done: b.AddRect(dot, T.m_Success, 4.0f); break;
      case ActionState::Failed: b.AddRect(dot, T.m_Error, 4.0f); break;
      case ActionState::Pending: b.AddRect(dot, T.m_TextFaint, 4.0f); break;
      case ActionState::Cached: b.AddRectOutline(dot, T.m_TextDim, 1.5f, 4.0f); break;
      default: b.AddRectOutline(dot, T.m_TextFaint, 1.5f, 4.0f); break;
    }

    ref_ctx.Reserve(16.0f);
    ref_ctx.Text(GetStateName(state), StateLabelColor(T, state));
  }
} // namespace

void DataView::Initialize()
{
  if (m_bKitInitialized)
    return;
  m_bKitInitialized = true;

  // The sample steps, in run order.
  plUiString sKey;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(ShowcaseSampleData::kActions); ++i)
  {
    const ShowcaseSampleData::ActionRow& row = ShowcaseSampleData::kActions[i];
    sKey = plUiString8::Format("Import|{}", i + 1);
    Action& a = m_KitList.Ensure(sKey);
    a.m_sModule = row.m_szModule;
    a.m_sKind = row.m_szKind;
    a.m_sFile = row.m_szFile;
    a.m_State = ParseStateName(row.m_szState);
    a.m_fSeconds = row.m_fSeconds;
    a.m_sAgent = row.m_szAgent;
  }

  // Default sort: Time, descending, with steps 18, 25 and 31 selected and the cursor on 18.
  m_DataTable.m_Header.m_iSortColumn = m_iDataSortColumn;
  m_DataTable.m_Header.m_bSortAscending = m_bDataSortAscending;

  // The tree's parents follow from the depths of the depth-first list.
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(ShowcaseSampleData::kTree); ++i)
  {
    m_TreeParent[i] = plUiInvalidIndex;
    for (std::int32_t j = static_cast<std::int32_t>(i) - 1; j >= 0; --j)
    {
      if (ShowcaseSampleData::kTree[j].m_uiDepth + 1 == ShowcaseSampleData::kTree[i].m_uiDepth)
      {
        m_TreeParent[i] = static_cast<std::uint32_t>(j);
        break;
      }
    }
    if (ShowcaseSampleData::kTree[i].m_bOpen)
      m_DataTree.SetExpanded(i, true);
  }
  m_DataTree.SelectOnly(8);
}

void DataView::Draw(const plUiRect& area)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const plUiRect inner = plUiLayout::Inset(area, ShowcaseLayout::kPageMargin, 24.0f);
  const float fScale = inner.width / kDesignWidth;
  const float fLeftW = plUiMath::Round(660.0f * fScale);
  const float fRightX = plUiMath::Round(inner.x + 696.0f * fScale);
  const float fRightW = inner.x + inner.width - fRightX;
  const float fBottom = inner.y + inner.height;
  const float x = inner.x;
  const float y = inner.y;

  // --- virtualised table ---
  KitSectionHeader(x, y, fLeftW, "VIRTUALISED TABLE", "40 rows");

  plUiTextEditOptions searchOptions;
  searchOptions.m_bSearch = true;
  searchOptions.m_sPlaceholder = "Filter rows";
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("DataFilter"), plUiRect(x, y + 32.0f, plUiMath::Min(240.0f, fLeftW * 0.4f), kFieldHeight), m_DataFilter, searchOptions);
  m_Ui.Dropdown(m_Ui.GetId("DataState"), plUiRect(x + plUiMath::Min(240.0f, fLeftW * 0.4f) + 8.0f, y + 32.0f, 140.0f, kFieldHeight), std::span(ShowcaseSampleData::kStateFilters), m_uiDataStateFilter);

  // rebuild the view when the filter or the sort changed, keeping the selected actions selected
  if (m_sDataViewFilter != plUiStringView(m_DataFilter.m_sText) || m_uiDataViewState != m_uiDataStateFilter || m_DataRows.empty() ||
      m_iDataSortColumn != m_DataTable.m_Header.m_iSortColumn || m_bDataSortAscending != m_DataTable.m_Header.m_bSortAscending)
  {
    plUiSmallArray<std::uint32_t, 16> selectedActions;
    std::uint32_t uiFocusAction = plUiInvalidIndex;
    if (m_DataRows.empty() && m_sDataViewFilter.empty() && m_uiDataViewState == 0xFFFFFFFF)
    {
      selectedActions.push_back(17);
      selectedActions.push_back(24);
      selectedActions.push_back(30);
      uiFocusAction = 17;
    }
    else
    {
      for (std::uint32_t r = 0; r < m_DataRows.size(); ++r)
      {
        if (m_DataTable.IsSelected(r))
          selectedActions.push_back(m_DataRows[r]);
      }
      if (m_DataTable.m_uiFocusRow < m_DataRows.size())
        uiFocusAction = m_DataRows[m_DataTable.m_uiFocusRow];
    }

    m_sDataViewFilter = plUiStringView(m_DataFilter.m_sText);
    m_uiDataViewState = m_uiDataStateFilter;
    m_iDataSortColumn = m_DataTable.m_Header.m_iSortColumn;
    m_bDataSortAscending = m_DataTable.m_Header.m_bSortAscending;
    BuildView(m_KitList, m_sDataViewFilter, m_uiDataStateFilter, m_iDataSortColumn, m_bDataSortAscending, m_DataRows);

    m_DataTable.ClearSelection();
    m_DataTable.SetRowCount(m_DataRows.size());
    m_DataTable.m_uiFocusRow = plUiInvalidIndex;
    for (std::uint32_t r = 0; r < m_DataRows.size(); ++r)
    {
      if (plUiContains(selectedActions, m_DataRows[r]))
        m_DataTable.SetSelected(r, true);
      if (m_DataRows[r] == uiFocusAction)
        m_DataTable.m_uiFocusRow = r;
    }
  }

  const std::uint32_t uiSelected = m_DataTable.GetSelectionCount();
  if (uiSelected > 0)
  {
    char szSel[32];
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x, y + 32.0f, fLeftW, kFieldHeight), plUiString8::FormatTo(szSel, "{} selected", uiSelected), 12.0f, T.m_TextFaint, plUiTextHAlign::Right);
  }

  const float fHintY = fBottom - 18.0f;
  const plUiRect tableRect(x, y + 70.0f, fLeftW, fHintY - 8.0f - (y + 70.0f));
  const plUiTableOptions style = MakeDataStyle();
  plUiTableColumn tableColumns[PLUI_ARRAY_SIZE(kTableColumns)];

  auto drawCell = [this](std::uint32_t uiRow, std::uint32_t uiColumn, const plUiRect& cell, plUiTableCellContext& ref_ctx)
  {
    const plUiTheme& T = m_Ui.GetTheme();
    const Action& a = m_KitList[m_DataRows[uiRow]];
    const plUiRect content = ref_ctx.GetContentRect();
    switch (uiColumn)
    {
      case 0: ref_ctx.Text(a.m_sModule, T.m_Text); break;
      case 1: m_Ui.Label(plUiFontSlot::Body, content, a.m_sKind, 12.0f, T.m_TextDim); break;
      case 2:
      {
        // narrow windows cut long paths at the column edge; skip the per-cell clip when the text already fits
        const plUiFontData* pMono = m_Ui.GetFont(plUiFontSlot::Mono);
        plUiTextLayoutOptions monoOpts;
        monoOpts.m_fFontSize = 12.0f;
        const bool bClip = pMono == nullptr || plUiTextLayout::MeasureRun(pMono, a.m_sFile, monoOpts) + 2.0f > content.width;
        if (bClip)
          ref_ctx.GetBuilder().PushClip(content);
        m_Ui.Label(plUiFontSlot::Mono, content, a.m_sFile, 12.0f, T.m_Text);
        if (bClip)
          ref_ctx.GetBuilder().PopClip();
        break;
      }
      case 3: DrawStateCell(ref_ctx, a.m_State); break;
      default:
      {
        char szTime[32];
        const plUiStringView s = a.m_fSeconds < 0.0f
          ? plUiStringView("-")
          : plUiString8::FormatTo(szTime, "{:.{}f} s", a.m_fSeconds, static_cast<int>(a.m_State == ActionState::Running ? 1 : 2));
        m_Ui.Label(plUiFontSlot::Mono, content, s, 12.0f, a.m_State == ActionState::Running ? T.m_AccentInk : (a.m_fSeconds < 0.0f ? T.m_TextFaint : T.m_Text), plUiTextHAlign::Right);
        break;
      }
    }
    PLUI_IGNORE_UNUSED(cell);
  };

  const std::int32_t iPrevSort = m_DataTable.m_Header.m_iSortColumn;
  const bool bPrevAscending = m_DataTable.m_Header.m_bSortAscending;
  const plUiTableResult result = plUiTable::Draw(m_Ui, m_Ui.GetId("DataTable"), tableRect, FitColumns(kTableColumns, tableColumns, tableRect.width - 14.0f), static_cast<std::uint32_t>(m_DataRows.size()), {.m_DrawCell = drawCell}, m_DataTable, style);
  if (result.m_bSortChanged)
    m_DataTable.m_Header.m_iSortColumn = AdvanceSortCycle(iPrevSort, bPrevAscending, m_DataTable.m_Header.m_iSortColumn, m_DataTable.m_Header.m_bSortAscending);

  if (m_DataRows.empty())
    m_Ui.Label(plUiFontSlot::Body, plUiRect(tableRect.x, tableRect.y + 28.0f, tableRect.width, tableRect.height - 28.0f), "No rows match the filter", 12.5f, T.m_TextDim, plUiTextHAlign::Center);

  m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fHintY, fLeftW, 16.0f), "Click a header to sort. Drag a column edge to resize. Ctrl and Shift extend the selection.", 12.0f, T.m_TextFaint);

  // --- column tree ---
  KitSectionHeader(fRightX, y, fRightW, "COLUMN TREE", "15 nodes");

  plUiTreeModel model;
  model.m_GetChildCount = [this](std::uint64_t uiParent) -> std::uint32_t
  {
    const std::uint32_t uiWanted = uiParent == plUiTreeRoot ? plUiInvalidIndex : static_cast<std::uint32_t>(uiParent);
    std::uint32_t n = 0;
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(m_TreeParent); ++i)
      n += m_TreeParent[i] == uiWanted ? 1 : 0;
    return n;
  };
  model.m_GetChild = [this](std::uint64_t uiParent, std::uint32_t uiIndex) -> std::uint64_t
  {
    const std::uint32_t uiWanted = uiParent == plUiTreeRoot ? plUiInvalidIndex : static_cast<std::uint32_t>(uiParent);
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(m_TreeParent); ++i)
    {
      if (m_TreeParent[i] == uiWanted && uiIndex-- == 0)
        return i;
    }
    return 0;
  };
  model.m_GetLabel = [](std::uint64_t uiItem, plUiString& out_sLabel) { out_sLabel = ShowcaseSampleData::kTree[uiItem].m_szName; };
  model.m_DrawCell = [this](std::uint64_t uiItem, std::uint32_t uiColumn, const plUiRect& cell, plUiTableCellContext& ref_ctx)
  {
    const ShowcaseSampleData::TreeRow& row = ShowcaseSampleData::kTree[uiItem];
    const plUiRect content = ref_ctx.GetContentRect();
    if (uiColumn == 1)
      m_Ui.Label(plUiFontSlot::Body, content, row.m_szType, 12.0f, m_Ui.GetTheme().m_TextDim);
    else if (uiColumn == 2)
      m_Ui.Label(plUiFontSlot::Mono, content, row.m_szSize, 12.0f, m_Ui.GetTheme().m_TextDim, plUiTextHAlign::Right);
    PLUI_IGNORE_UNUSED(cell);
  };

  plUiTableOptions treeStyle = MakeDataStyle();
  plUiTableColumn treeColumns[PLUI_ARRAY_SIZE(kTreeColumns)];
  plUiTree::Draw(m_Ui, m_Ui.GetId("DataTree"), plUiRect(fRightX, y + 32.0f, fRightW, 268.0f), FitColumns(kTreeColumns, treeColumns, fRightW - 14.0f), model, m_DataTree, treeStyle);

  // --- list with filter ---
  const float fListY = y + 324.0f;
  KitSectionHeader(fRightX, fListY, fRightW, "LIST WITH FILTER", "18 items");

  plUiTextEditOptions listSearch;
  listSearch.m_bSearch = true;
  listSearch.m_sPlaceholder = "Filter datasets";
  const float fListFilterW = plUiMath::Round(220.0f * fScale);
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("ListFilter"), plUiRect(fRightX, fListY + 32.0f, fListFilterW, kFieldHeight), m_ListFilter, listSearch);
  m_Ui.Segmented(m_Ui.GetId("ListGroup"), plUiRect(fRightX + fListFilterW + 8.0f, fListY + 32.0f, fRightW - fListFilterW - 8.0f, kFieldHeight),
    std::span(ShowcaseSampleData::kListGroups), m_uiListGroup);

  plUiSmallArray<std::uint32_t, 18> items;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(ShowcaseSampleData::kList); ++i)
  {
    const ShowcaseSampleData::ListRow& row = ShowcaseSampleData::kList[i];
    const bool bGroup = m_uiListGroup == 0 || plUiStringView(row.m_szTag) == ShowcaseSampleData::kListGroups[m_uiListGroup];
    const bool bText = m_ListFilter.m_sText.empty() || plUiString8::FindNoCase(plUiStringView(row.m_szName), m_ListFilter.m_sText) != plUiStringView::npos;
    if (bGroup && bText)
      items.push_back(i);
  }

  const plUiRect listRect(fRightX, fListY + 68.0f, fRightW, plUiMath::Max(56.0f, fBottom - 18.0f - (fListY + 68.0f)));
  const float fPitch = 28.0f;
  const float fTop = m_Ui.BeginScrollArea(m_Ui.GetId("ListKit"), listRect, items.size() * fPitch + 6.0f, m_fListScrollKit).y;
  const float fRowW = listRect.width - 6.0f - 14.0f;
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  for (std::uint32_t r = 0; r < items.size(); ++r)
  {
    const ShowcaseSampleData::ListRow& row = ShowcaseSampleData::kList[items[r]];
    const plUiRect rowRect(listRect.x + 3.0f, fTop + 3.0f + r * fPitch, fRowW, 26.0f);
    const bool bSelected = items[r] == m_uiListSelected;
    const bool bHot = m_Ui.IsHot(rowRect);
    if (m_Ui.WasClicked(rowRect))
      m_uiListSelected = items[r];

    if (bSelected)
      b.AddRect(rowRect, plUiTheme::Mix(T.m_Field, T.m_Accent, T.m_bLight ? 0.14f : 0.22f), plUiTheme::Slant(6.0f));
    else if (bHot)
      b.AddRect(rowRect, T.m_Raised, plUiTheme::Slant(6.0f));

    // the matching part of the name in the accent ink
    const plUiFontSlot font = bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body;
    const plUiColor8 ink = (bSelected || bHot) ? T.m_Text : T.m_TextDim;
    const plUiStringView sName = row.m_szName;
    const std::size_t uiMatch = m_ListFilter.m_sText.empty() ? plUiStringView::npos : plUiString8::FindNoCase(sName, m_ListFilter.m_sText);
    const char* szMatch = uiMatch == plUiStringView::npos ? nullptr : sName.data() + uiMatch;
    float fPen = rowRect.x + 12.0f;
    if (szMatch == nullptr)
    {
      m_Ui.Label(font, plUiRect(fPen, rowRect.y, rowRect.width - 120.0f, rowRect.height), sName, 12.5f, ink);
    }
    else
    {
      const plUiStringView parts[3] = {plUiStringView(sName.data(), szMatch), plUiStringView(szMatch, szMatch + m_ListFilter.m_sText.size()),
        plUiStringView(szMatch + m_ListFilter.m_sText.size(), sName.data() + sName.size())};
      for (std::uint32_t p = 0; p < 3; ++p)
      {
        const float w = m_Ui.MeasureTextWidth(font, parts[p], 12.5f);
        m_Ui.Label(font, plUiRect(fPen, rowRect.y, w + 2.0f, rowRect.height), parts[p], 12.5f, p == 1 ? T.m_AccentInk : ink);
        fPen += w;
      }
    }

    m_Ui.Label(plUiFontSlot::Body, plUiRect(rowRect.x, rowRect.y, rowRect.width - 10.0f, rowRect.height), row.m_szTag, 11.5f, T.m_TextFaint, plUiTextHAlign::Right);
  }

  if (items.empty())
  {
    char szEmpty[128];
    m_Ui.Label(plUiFontSlot::Body, plUiRect(listRect.x, fTop, listRect.width, 60.0f),
      plUiString8::FormatTo(szEmpty, "No datasets match \"{}\"", m_ListFilter.m_sText), 12.5f, T.m_TextDim, plUiTextHAlign::Center);
  }
  m_Ui.EndScrollArea();
}
