// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiTable.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiTree.h>
#include <UiShowcase/Content/ShowcaseModel.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Data: a virtualised, sortable table of the sample import's steps, a column tree of its catalog and a filtered list
/// of datasets. Columns keep their left edges proportional to the content width; the table and list take spare height.
class DataView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void Initialize();
  void Draw(const plUiRect& area);

  // Page state
  bool m_bKitInitialized = false;
  plUiTextEditState m_DataFilter;
  std::uint32_t m_uiDataStateFilter = 0;
  ShowcaseModel::ActionList m_KitList; ///< the 40 steps of the sample import
  plUiTableState m_DataTable;
  plUiArray<std::uint32_t> m_DataRows; ///< action indices in display order
  plUiString m_sDataViewFilter;          ///< filter the rows were built with
  std::uint32_t m_uiDataViewState = 0xFFFFFFFF;
  std::uint32_t m_TreeParent[15] = {};
  std::int32_t m_iDataSortColumn = 4;
  bool m_bDataSortAscending = false;
  plUiTreeState m_DataTree;
  plUiTextEditState m_ListFilter;
  std::uint32_t m_uiListGroup = 0;
  std::uint32_t m_uiListSelected = 2;
  float m_fListScrollKit = 0.0f;

private:

};
