// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiPropertyGrid.h>

plUiPropertyGrid::plUiPropertyGrid(plUiContext& ui, plUiId id, const plUiRect& rect, float fraction)
  : m_Ui(ui)
  , m_Row(rect)
  , m_fLabelWidth(rect.width * plUiMath::Clamp(fraction, .15f, .85f))
{
  ui.PushId(id);
  ui.PushHitClip(rect);
  ui.GetBuilder().PushClip(rect);
  m_Row.height = 36;
}

plUiPropertyGrid::~plUiPropertyGrid()
{
  m_Ui.GetBuilder().PopClip();
  m_Ui.PopHitClip();
  m_Ui.PopId();
}

plUiRect plUiPropertyGrid::Field(plUiStringView name)
{
  const auto& t = m_Ui.GetTheme();
  m_Ui.Label(plUiFontSlot::Body, {m_Row.x + 10, m_Row.y, m_fLabelWidth - 12, m_Row.height}, name, 13, t.m_TextDim);
  const plUiRect field(m_Row.x + m_fLabelWidth, m_Row.y + 4, m_Row.width - m_fLabelWidth - 10, m_Row.height - 8);
  m_Row.y += m_Row.height;
  m_Ui.HLine(m_Row.x, m_Row.y, m_Row.width, t.m_Line);
  m_Ui.SetNextAccessName(name);
  return field;
}

bool plUiPropertyGrid::Row(plUiStringView name, bool& value)
{
  return m_Ui.Toggle(m_Ui.GetId(name), Field(name), {}, value);
}

bool plUiPropertyGrid::Row(plUiStringView name, float& value, plUiSpinBoxState& edit, const plUiSpinBoxOptions& options)
{
  return plUiSpinBox::Draw(m_Ui, m_Ui.GetId(name), Field(name), edit, value, options);
}

bool plUiPropertyGrid::Row(plUiStringView name, plUiTextEditState& edit, const plUiTextEditOptions& options)
{
  return plUiTextEdit::Draw(m_Ui, m_Ui.GetId(name), Field(name), edit, options).m_bChanged;
}
