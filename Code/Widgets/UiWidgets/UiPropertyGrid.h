// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once
#include <UiWidgets/UiTextEdit.h>

/// Declare rows in draw order. Use stable, unique labels within a grid. The caller owns the values and edit states.
class PLUI_WIDGETS_API plUiPropertyGrid
{
public:
  plUiPropertyGrid(plUiContext& ref_ui, plUiId id, const plUiRect& rect, float fLabelFraction = .4f);
  ~plUiPropertyGrid();
  plUiPropertyGrid(const plUiPropertyGrid&) = delete;
  plUiPropertyGrid& operator=(const plUiPropertyGrid&) = delete;

  bool Row(plUiStringView sName, bool& ref_bValue);
  bool Row(plUiStringView sName, float& ref_fValue, plUiSpinBoxState& ref_edit, const plUiSpinBoxOptions& options = {});
  bool Row(plUiStringView sName, plUiTextEditState& ref_edit, const plUiTextEditOptions& options = {});
  /// Field bounds for a custom value widget. Draw it before adding the next row.
  plUiRect Field(plUiStringView sName);

private:
  plUiContext& m_Ui;
  plUiRect m_Row;
  float m_fLabelWidth;
};
