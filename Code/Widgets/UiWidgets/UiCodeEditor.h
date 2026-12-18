// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiTextEdit.h>

/// A compact source editor for snippets. UTF-8 byte offsets, LF line breaks and the same undo model as plUiTextEdit.
struct PLUI_WIDGETS_API plUiCodeEditorState
{
  plUiTextEditState m_Edit;
  float m_fScrollY = 0;

private:
  friend class plUiTextEdit;
  void Index(plUiStringView sText);
  std::uint32_t LineAt(std::uint32_t offset) const;
  plUiStringView Line(std::uint32_t i) const;
  std::uint32_t OffsetAt(plUiContext& ui, const plUiRect& rect, float x, float y);
  bool Navigate(plUiContext& ui, const plUiKeyEvent& key);
  void Paint(plUiContext& ui, plUiId id, const plUiRect& rect, plUiStringView text, std::uint32_t caret, bool follow, bool composing, bool editable);
  plUiString m_sIndexed;
  plUiArray<std::uint32_t> m_Starts;
};

class PLUI_WIDGETS_API plUiCodeEditor
{
public:
  static plUiTextEditResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiCodeEditorState& ref_state, bool bReadOnly = false);
};
