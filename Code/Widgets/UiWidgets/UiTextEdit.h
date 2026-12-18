// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiContext.h>

/// \brief Which characters a plUiTextEdit accepts from typing and pasting.
enum class plUiTextEditFilter : std::uint8_t
{
  None,    ///< any code point
  Integer, ///< digits and a leading '-' or '+'
  Decimal, ///< digits, sign, '.', and an exponent ('e' or 'E')
};

/// \brief Options of plUiTextEdit::Draw(), and of the plUiTextEditState edits that check the text.
struct plUiTextEditOptions
{
  plUiStringView m_sPlaceholder;          ///< shown in faint text while the edit is empty
  plUiFontSlot m_Font = plUiFontSlot::Body;
  float m_fFontSize = 0.0f;             ///< 0 uses the theme's m_fFontSize
  plUiTextEditFilter m_Filter = plUiTextEditFilter::None;
  std::uint32_t m_uiMaxLength = 0;      ///< maximum length in code points; 0 means unlimited
  std::uint32_t m_uiMaxUndo = 100;      ///< undo steps kept; the oldest is dropped beyond this
  bool m_bSearch = false;               ///< search look: a magnifier on the left and a clear button while not empty
  bool m_bPassword = false;             ///< shows a bullet per character and refuses to copy or cut
  bool m_bReadOnly = false;             ///< the text can be selected and copied but not changed
  bool m_bSelectAllOnFocus = false;     ///< focusing by click or Tab selects everything
  bool m_bEnterCommits = true;          ///< Enter reports a commit and drops the focus
  bool m_bFrame = true;                 ///< draws the field background and outline
  float m_fPaddingX = 10.0f;
};

/// \brief The app-owned state of a single-line text edit: the text, caret, selection, scroll and undo history.
///
/// Positions are byte offsets into m_sText and always lie on UTF-8 character boundaries. The selection runs from
/// m_uiAnchor to m_uiCaret; they are equal when nothing is selected.
struct PLUI_WIDGETS_API plUiTextEditState
{
  plUiString m_sText;
  std::uint32_t m_uiCaret = 0;
  std::uint32_t m_uiAnchor = 0;
  float m_fScrollX = 0.0f;

  /// Replaces the text, puts the caret at its end and clears the undo history.
  void SetText(plUiStringView sText);

  bool HasSelection() const { return m_uiCaret != m_uiAnchor; }
  std::uint32_t GetSelectionStart() const { return plUiMath::Min(m_uiCaret, m_uiAnchor); }
  std::uint32_t GetSelectionEnd() const { return plUiMath::Max(m_uiCaret, m_uiAnchor); }
  plUiStringView GetSelectedText() const;

  void SelectAll();

  /// Moves the caret to uiOffset (clamped and moved back to a character boundary). bSelect keeps the anchor.
  void MoveCaret(std::uint32_t uiOffset, bool bSelect);

  /// Replaces the selection with sText as one undoable step. Characters options.m_Filter rejects and characters beyond
  /// options.m_uiMaxLength are dropped; the undo history keeps options.m_uiMaxUndo steps. Pass the options the edit is
  /// drawn with. Returns whether the text changed.
  bool InsertText(plUiStringView sText, const plUiTextEditOptions& options = {});

  /// Deletes the selection, or the character (bWord: the word) before or after the caret, as one undoable step that
  /// keeps options.m_uiMaxUndo steps. Returns whether the text changed.
  bool Delete(bool bForward, bool bWord, const plUiTextEditOptions& options = {});

  bool CanUndo() const { return !m_Undo.empty(); }
  bool CanRedo() const { return !m_Redo.empty(); }
  std::uint32_t GetUndoCount() const { return static_cast<std::uint32_t>(m_Undo.size()); }
  std::uint32_t GetRedoCount() const { return static_cast<std::uint32_t>(m_Redo.size()); }
  bool Undo();
  bool Redo();

  /// Clamps the caret and anchor after the app changed m_sText directly.
  void Validate();

private:
  friend class plUiTextEdit;
  friend class plUiSpinBox;

  struct UndoEntry
  {
    plUiString m_sText;
    std::uint32_t m_uiCaret = 0;
    std::uint32_t m_uiAnchor = 0;
  };

  enum class EditKind : std::uint8_t
  {
    None,
    Typing,
    Deleting,
  };

  bool InsertTextAs(plUiStringView sText, const plUiTextEditOptions& options, EditKind kind, bool bMultiline = false);
  void PushUndo(EditKind kind, std::uint32_t uiMaxUndo);
  void Restore(const UndoEntry& entry);

  plUiArray<UndoEntry> m_Undo;
  plUiArray<UndoEntry> m_Redo;

  /// The kind of the last edit. Typed characters (and deletions) in a row coalesce into one undo step until the caret
  /// moves, the kind changes or a space is typed.
  EditKind m_LastEdit = EditKind::None;

  /// Time of the last caret movement or edit; the caret blinks relative to it.
  float m_fLastActivity = 0.0f;

  /// Whether the edit had the keyboard focus at the end of its last Draw().
  bool m_bHadFocus = false;

  /// While the mouse button is held after a single click, dragging extends the selection.
  bool m_bDragSelecting = false;
};

/// \brief What happened in a plUiTextEdit this frame.
struct plUiTextEditResult
{
  bool m_bChanged = false;   ///< the text changed
  bool m_bCommitted = false; ///< Enter was pressed (with m_bEnterCommits) or the edit lost the focus
};

/// \brief A single-line text edit.
///
/// Click places the caret, drag selects, double-click selects a word and triple-click everything. Shift extends with
/// the arrows, Home and End; Ctrl+Left/Right jump words; Ctrl+A/C/X/V/Z/Y (and Ctrl+Shift+Z) select all, use the
/// clipboard through plUiPlatformServices, undo and redo; Backspace and Delete remove a character, with Ctrl a word.
/// Tab focuses it through plUiContext::FocusTabStop(); Escape drops the focus.
class PLUI_WIDGETS_API plUiTextEdit
{
public:
  static plUiTextEditResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTextEditState& ref_state, const plUiTextEditOptions& options = {});

private:
  friend class plUiCodeEditor;
  static plUiTextEditResult DrawImpl(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTextEditState& ref_state,
    const plUiTextEditOptions& options, struct plUiCodeEditorState* pCode);
};

/// \brief The app-owned state of a plUiSpinBox.
struct plUiSpinBoxState
{
  plUiTextEditState m_Edit;
};

/// \brief Options of plUiSpinBox.
struct plUiSpinBoxOptions
{
  double m_fMin = -1e300;
  double m_fMax = 1e300;
  double m_fStep = 1.0;
  std::uint8_t m_uiDecimals = 2; ///< digits after the point when the value is shown (floats only)
  plUiStringView m_sSuffix;   ///< unit shown after the value while not editing, e.g. "ms"
  float m_fFontSize = 0.0f;   ///< 0 uses the theme's m_fFontSize
};

/// \brief A numeric field: type a value, or step it with the buttons, the wheel or Up/Down.
///
/// While focused, the text is edited freely; Enter or losing the focus parses it, clamps it to the range and writes the
/// value. Up/Down and the buttons step by m_fStep (Shift: ten steps). The wheel steps while the mouse is over it.
class PLUI_WIDGETS_API plUiSpinBox
{
public:
  /// Returns true when the value changed.
  static bool Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, double& ref_fValue, const plUiSpinBoxOptions& options = {});
  static bool Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, float& ref_fValue, const plUiSpinBoxOptions& options = {});

  /// Integer variant: the value is rounded to whole steps and shown without decimals.
  static bool Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, std::int32_t& ref_iValue, const plUiSpinBoxOptions& options = {});

private:
  static bool DrawImpl(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, double& ref_fValue, const plUiSpinBoxOptions& options, bool bInteger);
};
