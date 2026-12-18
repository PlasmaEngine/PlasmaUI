// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiWidgetsShared.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiCodeEditor.h>

using namespace plUiWidgetsShared;

namespace
{
  std::uint32_t CountCodepoints(plUiStringView sText)
  {
    std::uint32_t uiCount = 0;
    for (const char* p = sText.data(); p < sText.data() + sText.size(); ++p)
    {
      if (plUiUtf8::IsStartByte(*p))
        ++uiCount;
    }
    return uiCount;
  }

  /// The byte offset of the code point with index uiIndex (clamped to the end).
  std::uint32_t OffsetOfCodepoint(plUiStringView sText, std::uint32_t uiIndex)
  {
    std::uint32_t uiOffset = 0;
    while (uiIndex > 0 && uiOffset < sText.size())
    {
      uiOffset = NextCharOffset(sText, uiOffset);
      --uiIndex;
    }
    return uiOffset;
  }

  bool IsDigit(std::uint32_t uiCp) { return uiCp >= '0' && uiCp <= '9'; }

  /// Whether filter accepts uiCp when it lands at byte uiAt of the text.
  bool Accepts(plUiTextEditFilter filter, std::uint32_t uiCp, std::uint32_t uiAt, std::uint32_t uiPrevCp)
  {
    switch (filter)
    {
      case plUiTextEditFilter::None:
        return true;
      case plUiTextEditFilter::Integer:
        return IsDigit(uiCp) || ((uiCp == '-' || uiCp == '+') && uiAt == 0);
      case plUiTextEditFilter::Decimal:
        return IsDigit(uiCp) || uiCp == '.' || uiCp == 'e' || uiCp == 'E' || ((uiCp == '-' || uiCp == '+') && (uiAt == 0 || uiPrevCp == 'e' || uiPrevCp == 'E'));
    }
    return true;
  }

  /// What the edit draws: the text itself, or one bullet per character for passwords.
  struct DisplayText
  {
    plUiString m_sText;
    plUiStringView m_sBullet;
    bool m_bPassword = false;

    void Build(const plUiTextEditState& state, bool bPassword, const plUiFontData* pFont)
    {
      m_bPassword = bPassword;
      if (!bPassword)
        return;

      m_sBullet = (pFont != nullptr && pFont->GetGlyph(0x2022) != nullptr) ? plUiStringView("\xE2\x80\xA2") : plUiStringView("*");
      m_sText.clear();
      const std::uint32_t uiCount = CountCodepoints(state.m_sText);
      for (std::uint32_t i = 0; i < uiCount; ++i)
        m_sText.append(m_sBullet);
    }

    plUiStringView View(const plUiTextEditState& state) const { return m_bPassword ? plUiStringView(m_sText) : plUiStringView(state.m_sText); }

    std::uint32_t ToDisplay(const plUiTextEditState& state, std::uint32_t uiOffset) const
    {
      if (!m_bPassword)
        return uiOffset;
      return CountCodepoints(plUiStringView(state.m_sText.c_str(), uiOffset)) * m_sBullet.size();
    }

    std::uint32_t FromDisplay(const plUiTextEditState& state, std::uint32_t uiDisplayOffset) const
    {
      if (!m_bPassword)
        return uiDisplayOffset;
      return OffsetOfCodepoint(state.m_sText, uiDisplayOffset / m_sBullet.size());
    }
  };
} // namespace

//////////////////////////////////////////////////////////////////////////
// plUiTextEditState

void plUiTextEditState::SetText(plUiStringView sText)
{
  m_sText = sText;
  m_uiCaret = m_sText.size();
  m_uiAnchor = m_uiCaret;
  m_fScrollX = 0.0f;
  m_Undo.clear();
  m_Redo.clear();
  m_LastEdit = EditKind::None;
}

plUiStringView plUiTextEditState::GetSelectedText() const
{
  return plUiStringView(m_sText.c_str() + GetSelectionStart(), GetSelectionEnd() - GetSelectionStart());
}

void plUiTextEditState::SelectAll()
{
  m_uiAnchor = 0;
  m_uiCaret = m_sText.size();
  m_LastEdit = EditKind::None;
}

void plUiTextEditState::MoveCaret(std::uint32_t uiOffset, bool bSelect)
{
  uiOffset = plUiMath::Min(uiOffset, static_cast<std::uint32_t>(m_sText.size()));
  while (uiOffset > 0 && uiOffset < m_sText.size() && !plUiUtf8::IsStartByte(m_sText.c_str()[uiOffset]))
    --uiOffset;

  m_uiCaret = uiOffset;
  if (!bSelect)
    m_uiAnchor = uiOffset;
  m_LastEdit = EditKind::None;
}

void plUiTextEditState::Validate()
{
  const std::uint32_t uiCaret = m_uiCaret;
  const std::uint32_t uiAnchor = m_uiAnchor;
  const EditKind lastEdit = m_LastEdit;
  MoveCaret(uiAnchor, false);
  const std::uint32_t uiFixedAnchor = m_uiCaret;
  MoveCaret(uiCaret, false);
  m_uiAnchor = uiFixedAnchor;
  m_LastEdit = lastEdit;
}

void plUiTextEditState::PushUndo(EditKind kind, std::uint32_t uiMaxUndo)
{
  // typed characters and single-character deletions in a row form one step
  if (kind != EditKind::None && kind == m_LastEdit && !m_Undo.empty())
    return;

  UndoEntry& entry = m_Undo.emplace_back();
  entry.m_sText = m_sText;
  entry.m_uiCaret = m_uiCaret;
  entry.m_uiAnchor = m_uiAnchor;

  if (m_Undo.size() > plUiMath::Max(uiMaxUndo, 1u))
    m_Undo.erase(m_Undo.begin() + 0);

  m_Redo.clear();
}

void plUiTextEditState::Restore(const UndoEntry& entry)
{
  m_sText = entry.m_sText;
  m_uiCaret = entry.m_uiCaret;
  m_uiAnchor = entry.m_uiAnchor;
  Validate();
  m_LastEdit = EditKind::None;
}

bool plUiTextEditState::InsertText(plUiStringView sText, const plUiTextEditOptions& options)
{
  return InsertTextAs(sText, options, EditKind::None);
}

bool plUiTextEditState::InsertTextAs(plUiStringView sText, const plUiTextEditOptions& options, EditKind kind, bool bMultiline)
{
  const plUiTextEditFilter filter = options.m_Filter;
  const std::uint32_t uiMaxLength = options.m_uiMaxLength;
  Validate();

  const std::uint32_t uiStart = GetSelectionStart();
  const std::uint32_t uiEnd = GetSelectionEnd();

  std::uint32_t uiRoom = 0xFFFFFFFFu;
  if (uiMaxLength > 0)
  {
    const std::uint32_t uiKept = CountCodepoints(m_sText) - CountCodepoints(GetSelectedText());
    uiRoom = uiMaxLength > uiKept ? uiMaxLength - uiKept : 0;
  }

  plUiString sInsert;
  std::uint32_t uiPrevCp = uiStart > 0 ? CodepointAt(m_sText, PrevCharOffset(m_sText, uiStart)) : 0;
  for (const char32_t cChar : plUiUtf8::Characters(sText))
  {
    if (!(uiRoom > 0))
      break;
    const std::uint32_t uiCp = cChar;
    if ((uiCp < 32 && !(bMultiline && uiCp == '\n')) || uiCp == 127)
      continue;

    if (!Accepts(filter, uiCp, uiStart + sInsert.size(), uiPrevCp))
      continue;

    plUiUtf8::Append(sInsert, uiCp);
    uiPrevCp = uiCp;
    --uiRoom;
  }

  if (sInsert.empty() && uiStart == uiEnd)
    return false;

  PushUndo(uiStart == uiEnd ? kind : EditKind::None, options.m_uiMaxUndo);

  m_sText.replace(uiStart, uiEnd - uiStart, sInsert);
  m_uiCaret = uiStart + static_cast<std::uint32_t>(sInsert.size());
  m_uiAnchor = m_uiCaret;

  // a typed space ends the run, so the next word is its own undo step
  m_LastEdit = (kind == EditKind::Typing && sInsert.ends_with(" ")) ? EditKind::None : kind;
  return true;
}

bool plUiTextEditState::Delete(bool bForward, bool bWord, const plUiTextEditOptions& options)
{
  Validate();

  std::uint32_t uiFrom = GetSelectionStart();
  std::uint32_t uiTo = GetSelectionEnd();
  EditKind kind = EditKind::None;

  if (uiFrom == uiTo)
  {
    if (bForward)
      uiTo = bWord ? NextWordOffset(m_sText, m_uiCaret) : NextCharOffset(m_sText, m_uiCaret);
    else
      uiFrom = bWord ? PrevWordOffset(m_sText, m_uiCaret) : PrevCharOffset(m_sText, m_uiCaret);

    if (uiFrom == uiTo)
      return false;

    kind = bWord ? EditKind::None : EditKind::Deleting;
  }

  PushUndo(kind, options.m_uiMaxUndo);
  m_sText.erase(uiFrom, uiTo - uiFrom);
  m_uiCaret = uiFrom;
  m_uiAnchor = uiFrom;
  m_LastEdit = kind;
  return true;
}

bool plUiTextEditState::Undo()
{
  if (m_Undo.empty())
    return false;

  UndoEntry& current = m_Redo.emplace_back();
  current.m_sText = m_sText;
  current.m_uiCaret = m_uiCaret;
  current.m_uiAnchor = m_uiAnchor;

  Restore(m_Undo.back());
  m_Undo.pop_back();
  return true;
}

bool plUiTextEditState::Redo()
{
  if (m_Redo.empty())
    return false;

  UndoEntry& current = m_Undo.emplace_back();
  current.m_sText = m_sText;
  current.m_uiCaret = m_uiCaret;
  current.m_uiAnchor = m_uiAnchor;

  Restore(m_Redo.back());
  m_Redo.pop_back();
  return true;
}

//////////////////////////////////////////////////////////////////////////
// plUiTextEdit

plUiTextEditResult plUiTextEdit::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTextEditState& ref_state, const plUiTextEditOptions& options)
{
  return DrawImpl(ref_ui, id, rect, ref_state, options, nullptr);
}

plUiTextEditResult plUiTextEdit::DrawImpl(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiTextEditState& ref_state, const plUiTextEditOptions& options, plUiCodeEditorState* pCode)
{
  plUiTextEditState& s = ref_state;
  const plUiInputState& in = ref_ui.GetInput();
  const plUiTheme& theme = ref_ui.GetTheme();
  const TextFont font = GetTextFont(ref_ui, options.m_Font, options.m_fFontSize > 0.0f ? options.m_fFontSize : ref_ui.GetTheme().m_fFontSize);
  const plUiTextLayoutOptions layout = font.Options();

  s.Validate();
  const std::uint32_t uiCaretBefore = s.m_uiCaret;
  const std::uint32_t uiAnchorBefore = s.m_uiAnchor;
  bool bChanged = false;
  bool bCommitted = false;

  ref_ui.FocusTabStop(id);

  // geometry: [search icon] text [clear button]
  float fTextX = rect.x + options.m_fPaddingX;
  float fTextRight = rect.x + rect.width - options.m_fPaddingX;
  if (options.m_bSearch)
    fTextX += 20.0f;

  const bool bShowClear = options.m_bSearch && !options.m_bReadOnly && !s.m_sText.empty();
  const plUiRect clearRect(rect.x + rect.width - 28.0f, rect.y + 4.0f, 22.0f, rect.height - 8.0f);
  if (bShowClear)
    fTextRight = clearRect.x - 2.0f;

  const plUiRect textArea(rect.x, rect.y, (bShowClear ? clearRect.x : rect.x + rect.width) - rect.x, rect.height);
  const float fTextW = plUiMath::Max(fTextRight - fTextX, 1.0f);

  DisplayText display;
  display.Build(s, options.m_bPassword, font.m_pFont);

  auto offsetAtMouse = [&]()
  {
    const float x = in.m_vMousePos.x - fTextX + s.m_fScrollX;
    if (pCode)
      return pCode->OffsetAt(ref_ui, rect, x, in.m_vMousePos.y);
    return display.FromDisplay(s, plUiTextLayout::GetByteOffsetAtX(font.m_pFont, display.View(s), x, layout));
  };

  // Focus that arrived by Tab selects everything when asked to.
  if (ref_ui.HasFocus(id) && !s.m_bHadFocus && options.m_bSelectAllOnFocus && !in.WasButtonPressed(plUiMouseButton::Left))
    s.SelectAll();

  // --- mouse ---
  bool bHovered = false;
  bool bHeld = false;
  ref_ui.ButtonBehavior(id, textArea, &bHovered, &bHeld);
  if (bHovered || bHeld)
    ref_ui.SetCursor(plUiCursor::IBeam);

  if (bHeld && in.WasButtonPressed(plUiMouseButton::Left))
  {
    const bool bWasFocused = ref_ui.HasFocus(id);
    ref_ui.SetFocus(id);
    s.m_bDragSelecting = false;

    const std::uint32_t uiOffset = offsetAtMouse();
    if (!bWasFocused && options.m_bSelectAllOnFocus)
    {
      s.SelectAll();
    }
    else if (in.m_uiClickCount >= 3)
    {
      s.SelectAll();
    }
    else if (in.m_uiClickCount == 2)
    {
      std::uint32_t uiStart = 0;
      std::uint32_t uiEnd = 0;
      WordAt(s.m_sText, uiOffset, uiStart, uiEnd);
      s.MoveCaret(uiStart, false);
      s.MoveCaret(uiEnd, true);
    }
    else
    {
      s.MoveCaret(uiOffset, in.m_Modifiers.m_bShift);
      s.m_bDragSelecting = true;
    }
  }
  else if (bHeld && s.m_bDragSelecting)
  {
    s.MoveCaret(offsetAtMouse(), true);
  }

  if (!bHeld)
    s.m_bDragSelecting = false;

  // a press anywhere else takes the focus away
  if (in.WasButtonPressed(plUiMouseButton::Left) && !plUiContext::Hit(rect, in.m_vMousePos) && ref_ui.HasFocus(id))
    ref_ui.ClearFocus();

  // --- clear button ---
  if (bShowClear)
  {
    bool bClearHovered = false;
    if (ref_ui.ButtonBehavior(id ^ 0x5bd1e995u, clearRect, &bClearHovered))
    {
      s.SelectAll();
      bChanged |= s.Delete(false, false, options);
      ref_ui.SetFocus(id);
    }
    ref_ui.GetBuilder().AddPath(plUiIcons::kClose, plUiRect(clearRect.x + 6.5f, clearRect.y + clearRect.height * 0.5f - 4.5f, 9.0f, 9.0f), bClearHovered ? theme.m_Text : theme.m_TextFaint);
  }

  // --- keyboard ---
  if (ref_ui.HasFocus(id))
  {
    // Shortcut processing leaves plain keys alone while a text field holds the focus.
    ref_ui.MarkTextInput(id);

    const bool bEditable = !options.m_bReadOnly;
    const bool bCanCopy = !options.m_bPassword;

    // While the IME composes, keys belong to it: hosts do not forward them, and any that arrive are ignored.
    const bool bComposingNow = bEditable && !options.m_bPassword && in.m_Ime.IsActive();

    for (const plUiKeyEvent& e : in.m_KeyEvents)
    {
      if (bComposingNow)
        break;

      const bool bCtrl = e.m_Modifiers.m_bCtrl;
      const bool bShift = e.m_Modifiers.m_bShift;

      if (pCode && pCode->Navigate(ref_ui, e))
        continue;

      switch (e.m_Key)
      {
        case plUiKey::Left:
          if (s.HasSelection() && !bShift)
            s.MoveCaret(s.GetSelectionStart(), false);
          else
            s.MoveCaret(bCtrl ? PrevWordOffset(s.m_sText, s.m_uiCaret) : PrevCharOffset(s.m_sText, s.m_uiCaret), bShift);
          break;

        case plUiKey::Right:
          if (s.HasSelection() && !bShift)
            s.MoveCaret(s.GetSelectionEnd(), false);
          else
            s.MoveCaret(bCtrl ? NextWordOffset(s.m_sText, s.m_uiCaret) : NextCharOffset(s.m_sText, s.m_uiCaret), bShift);
          break;

        case plUiKey::Home:
          s.MoveCaret(0, bShift);
          break;

        case plUiKey::End:
          s.MoveCaret(s.m_sText.size(), bShift);
          break;

        case plUiKey::Backspace:
          if (bEditable)
            bChanged |= s.Delete(false, bCtrl, options);
          break;

        case plUiKey::Delete:
          if (bEditable)
            bChanged |= s.Delete(true, bCtrl, options);
          break;

        case plUiKey::A:
          if (bCtrl)
            s.SelectAll();
          break;

        case plUiKey::C:
          if (bCtrl && bCanCopy && s.HasSelection())
            ref_ui.GetPlatformServices().SetClipboardText(s.GetSelectedText());
          break;

        case plUiKey::X:
          if (bCtrl && bCanCopy && bEditable && s.HasSelection())
          {
            ref_ui.GetPlatformServices().SetClipboardText(s.GetSelectedText());
            bChanged |= s.Delete(false, false, options);
          }
          break;

        case plUiKey::V:
          if (bCtrl && bEditable)
          {
            plUiString sClip;
            if (ref_ui.GetPlatformServices().GetClipboardText(sClip))
            {
              plUiString8::ReplaceAll(sClip, "\r\n", "\n");
              plUiString8::ReplaceAll(sClip, "\r", "\n");
              if (!pCode)
                plUiString8::ReplaceAll(sClip, "\n", " ");
              else
                plUiString8::ReplaceAll(sClip, "\t", "  ");
              bChanged |= s.InsertTextAs(sClip, options, plUiTextEditState::EditKind::None, pCode != nullptr);
            }
          }
          break;

        case plUiKey::Z:
          if (bCtrl && bEditable)
            bChanged |= bShift ? s.Redo() : s.Undo();
          break;

        case plUiKey::Y:
          if (bCtrl && bEditable)
            bChanged |= s.Redo();
          break;

        case plUiKey::Enter:
          if (pCode && bEditable)
            bChanged |= s.InsertTextAs("\n", options, plUiTextEditState::EditKind::None, true);
          else if (options.m_bEnterCommits)
          {
            bCommitted = true;
            ref_ui.ClearFocus();
          }
          break;

        case plUiKey::Escape:
          ref_ui.ClearFocus();
          break;

        default:
          break;
      }

      if (!ref_ui.HasFocus(id))
        break;
    }

    if (bEditable && ref_ui.HasFocus(id))
    {
      for (std::uint32_t uiCp : in.m_TypedChars)
      {
        // A host can deliver a lone UTF-16 surrogate (the browser does for a split pair), a value past U+10FFFF or a
        // control character such as U+0000. None of them belongs in the text, and the first two do not even encode
        // as valid UTF-8 (one invalid byte in m_sText would break every later edit).
        if (uiCp < 32 || uiCp == 127 || (uiCp >= 0xD800 && uiCp <= 0xDFFF) || uiCp > 0x10FFFF)
          continue;

        plUiString sChar;
        plUiUtf8::Append(sChar, uiCp);
        bChanged |= s.InsertTextAs(sChar, options, plUiTextEditState::EditKind::Typing);
      }
    }
  }

  // A screen reader replaces the text as one undoable edit and commits it, or moves the caret and the selection (given
  // in offsets of the text it was shown, so bullets for a password).
  plUiAccessRequest request;
  if (ref_ui.TakeAccessRequest(id, plUiAccessAction::SetValue | plUiAccessAction::SetTextSelection, request))
  {
    if (request.m_Action == plUiAccessAction::SetValue)
    {
      if (!options.m_bReadOnly)
      {
        s.SelectAll();
        bChanged |= s.InsertTextAs(request.m_sValue, options, plUiTextEditState::EditKind::None, pCode != nullptr);
        bCommitted = true;
      }
    }
    else
    {
      if (bChanged)
        display.Build(s, options.m_bPassword, font.m_pFont);
      const std::uint32_t uiShownLength = display.View(s).size();
      s.m_uiAnchor = display.FromDisplay(s, static_cast<std::uint32_t>(plUiMath::Clamp<std::int32_t>(request.m_iSelStart, 0, static_cast<std::int32_t>(uiShownLength))));
      s.m_uiCaret = display.FromDisplay(s, static_cast<std::uint32_t>(plUiMath::Clamp<std::int32_t>(request.m_iSelEnd, 0, static_cast<std::int32_t>(uiShownLength))));
      s.Validate();
    }
  }

  const bool bFocused = ref_ui.HasFocus(id);
  if (s.m_bHadFocus && !bFocused)
    bCommitted = true;
  s.m_bHadFocus = bFocused;

  if (bChanged || s.m_uiCaret != uiCaretBefore || s.m_uiAnchor != uiAnchorBefore)
    s.m_fLastActivity = ref_ui.GetTime();

  // --- scroll so the caret stays visible ---
  if (bChanged)
    display.Build(s, options.m_bPassword, font.m_pFont);

  // An IME composition is drawn in place of the selection, as the text it would become, without changing the text.
  const plUiImeComposition& ime = in.m_Ime;
  const bool bAllowIme = !options.m_bReadOnly && !options.m_bPassword;
  const bool bComposing = bFocused && bAllowIme && ime.IsActive();
  plUiString sComposed;
  std::uint32_t uiPreeditStart = 0;
  if (bComposing)
  {
    uiPreeditStart = s.GetSelectionStart();
    sComposed.append(plUiStringView(s.m_sText).substr(0, uiPreeditStart));
    sComposed.append(ime.m_sText);
    sComposed.append(plUiStringView(s.m_sText).substr(s.GetSelectionEnd()));
  }

  const std::uint32_t uiPreeditLen = ime.m_sText.size();
  auto clampToPreedit = [&](std::uint32_t uiOffset)
  { return uiPreeditStart + plUiMath::Min(uiOffset, uiPreeditLen); };

  const plUiStringView sShown = bComposing ? plUiStringView(sComposed) : display.View(s);
  const std::uint32_t uiShownCaret = bComposing ? clampToPreedit(ime.m_uiCaret) : display.ToDisplay(s, s.m_uiCaret);
  if (pCode)
  {
    pCode->Paint(ref_ui, id, rect, sShown, uiShownCaret, bChanged || s.m_uiCaret != uiCaretBefore || bComposing, bComposing, bAllowIme);
  }
  else
  {
    const float fFullWidth = plUiTextLayout::MeasureRun(font.m_pFont, sShown, layout);
    const float fCaretX = plUiTextLayout::GetCaretX(font.m_pFont, sShown, uiShownCaret, layout);

    if (bFocused)
    {
      if (fCaretX - s.m_fScrollX > fTextW - 1.0f)
        s.m_fScrollX = fCaretX - fTextW + 1.0f;
      if (fCaretX - s.m_fScrollX < 0.0f)
        s.m_fScrollX = fCaretX;
    }
    s.m_fScrollX = plUiMath::Clamp(s.m_fScrollX, 0.0f, plUiMath::Max(0.0f, fFullWidth + 1.0f - fTextW));

    // --- drawing ---
    plUiDrawBuilder& b = ref_ui.GetBuilder();
    if (options.m_bFrame)
    {
      b.AddRect(rect, bFocused ? theme.m_Raised : theme.m_Surface, plUiTheme::Slant(8.0f));
      b.AddRectOutline(rect, bFocused ? theme.m_AccentInk : (bHovered ? theme.m_TextFaint : theme.m_LineStrong), bFocused ? 1.5f : 1.0f, plUiTheme::Slant(8.0f));
    }

    if (options.m_bSearch)
      b.AddPath(plUiIcons::kSearch, plUiRect(rect.x + 11.0f, rect.y + rect.height * 0.5f - 6.5f, 13.0f, 13.0f), bFocused ? theme.m_AccentInk : theme.m_TextFaint);

    const float fLineH = GetLineHeight(font);
    const float fTop = rect.y + (rect.height - fLineH) * 0.5f;
    const float fOriginX = fTextX - s.m_fScrollX;

    b.PushClip(plUiRect(fTextX - 2.0f, rect.y + 2.0f, fTextW + 4.0f, rect.height - 4.0f));

    if (s.HasSelection() && !bComposing)
    {
      const float x0 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, display.ToDisplay(s, s.GetSelectionStart()), layout);
      const float x1 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, display.ToDisplay(s, s.GetSelectionEnd()), layout);
      b.AddRect(plUiRect(fOriginX + x0, fTop, x1 - x0, fLineH), TextSelectionFill(theme, bFocused));
    }

    if (sShown.empty())
      DrawRun(ref_ui, font, plUiVec2(fTextX, fTop), options.m_sPlaceholder, theme.m_TextFaint);
    else
      DrawRun(ref_ui, font, plUiVec2(fOriginX, fTop), sShown, options.m_bReadOnly ? theme.m_TextDim : theme.m_Text);

    // the composition is underlined, and the clause being converted more heavily in the accent
    if (bComposing)
    {
      const float x0 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, uiPreeditStart, layout);
      const float x1 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, uiPreeditStart + uiPreeditLen, layout);
      const float fUnderlineY = fTop + fLineH - 1.0f;
      b.AddRect(plUiRect(fOriginX + x0, fUnderlineY, x1 - x0, 1.0f), theme.m_Text);

      if (ime.m_uiTargetEnd > ime.m_uiTargetStart)
      {
        const float t0 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, clampToPreedit(ime.m_uiTargetStart), layout);
        const float t1 = plUiTextLayout::GetCaretX(font.m_pFont, sShown, clampToPreedit(ime.m_uiTargetEnd), layout);
        b.AddRect(plUiRect(fOriginX + t0, fUnderlineY - 1.0f, t1 - t0, 2.0f), theme.m_AccentInk);
      }
    }

    // the caret blinks at 1 Hz, starting visible whenever it moves
    if (bFocused)
    {
      // with reduced motion it stays on and asks for no frames
      const float fPhase = theme.m_bReducedMotion ? 0.0f : plUiMath::Mod(ref_ui.GetTime() - s.m_fLastActivity, 1.0f);
      if (fPhase < 0.5f)
        b.AddRect(plUiRect(fOriginX + fCaretX, fTop, 1.5f, fLineH), theme.m_AccentInk);

      if (!theme.m_bReducedMotion)
        ref_ui.RequestRedraw(0.5f - plUiMath::Mod(fPhase, 0.5f));

      // the IME's candidate window goes next to the caret, kept inside the field
      const float fImeCaretX = plUiMath::Clamp(fOriginX + fCaretX, fTextX, fTextX + fTextW);
      ref_ui.SetTextInputCaret(id, plUiRect(fImeCaretX, fTop, 1.5f, fLineH), bAllowIme);
    }

    b.PopClip();
  }

  // Screen readers get the text as shown (bullets for a password) with the caret and the selection.
  {
    plUiAccessBuilder a = ref_ui.Access(id, plUiAccessRole::TextField, rect);
    if (a.IsActive())
    {
      a.Name(options.m_sPlaceholder)
        .Text(sShown, static_cast<std::int32_t>(display.ToDisplay(s, s.m_uiCaret)), static_cast<std::int32_t>(display.ToDisplay(s, s.GetSelectionStart())),
          static_cast<std::int32_t>(display.ToDisplay(s, s.GetSelectionEnd())))
        .Focusable()
        .State(plUiAccessState::ReadOnly, options.m_bReadOnly)
        .State(plUiAccessState::Editable, !options.m_bReadOnly)
        .Actions(plUiAccessAction::Focus | plUiAccessAction::SetTextSelection | (options.m_bReadOnly ? 0u : plUiAccessAction::SetValue));
      if (options.m_bPassword)
        a.RoleDescription("password");
    }
  }

  plUiTextEditResult result;
  result.m_bChanged = bChanged;
  result.m_bCommitted = bCommitted;
  return result;
}

//////////////////////////////////////////////////////////////////////////
// plUiSpinBox

namespace
{
  void FormatValue(double fValue, bool bInteger, std::uint8_t uiDecimals, plUiStringView sSuffix, plUiString& out_sText)
  {
    if (bInteger)
      out_sText = plUiString8::Format("{}", static_cast<std::int64_t>(plUiMath::Round(fValue)));
    else
      out_sText = plUiString8::Format("{:.{}f}", fValue, static_cast<int>(uiDecimals));

    if (!sSuffix.empty())
      out_sText.append(" ").append(sSuffix);
  }

  double ClampValue(double fValue, const plUiSpinBoxOptions& options, bool bInteger)
  {
    if (bInteger)
      fValue = plUiMath::Round(fValue);
    return plUiMath::Clamp(fValue, options.m_fMin, options.m_fMax);
  }

  // up and down triangles for the step buttons, in a 100 x 100 box
  constexpr const char* kStepUp = "M 20 66 L 50 30 L 80 66 Z";
  constexpr const char* kStepDown = "M 20 34 L 80 34 L 50 70 Z";
} // namespace

bool plUiSpinBox::DrawImpl(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, double& ref_fValue, const plUiSpinBoxOptions& options, bool bInteger)
{
  const plUiInputState& in = ref_ui.GetInput();
  const plUiTheme& theme = ref_ui.GetTheme();
  plUiTextEditState& edit = ref_state.m_Edit;

  constexpr float fButtonW = 20.0f;
  const plUiRect editRect(rect.x, rect.y, rect.width - fButtonW, rect.height);
  const plUiRect upRect(rect.x + rect.width - fButtonW, rect.y, fButtonW, rect.height * 0.5f);
  const plUiRect downRect(upRect.x, rect.y + rect.height * 0.5f, fButtonW, rect.height * 0.5f);

  const double fOld = ref_fValue;
  ref_fValue = ClampValue(ref_fValue, options, bInteger);

  // while not editing, the field shows the value with its suffix
  const bool bFocusedBefore = ref_ui.HasFocus(id);
  if (!bFocusedBefore)
  {
    plUiString sShown;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, options.m_sSuffix, sShown);
    if (sShown != plUiStringView(edit.m_sText))
      edit.SetText(sShown);
  }

  auto step = [&](double fSteps)
  {
    double fBase = ref_fValue;
    if (ref_ui.HasFocus(id))
    {
      if (const std::optional<double> fTyped = plUiString8::ParseDouble(edit.m_sText))
        fBase = *fTyped;
    }

    ref_fValue = ClampValue(fBase + fSteps * options.m_fStep, options, bInteger);

    plUiString sText;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, ref_ui.HasFocus(id) ? plUiStringView() : options.m_sSuffix, sText);
    edit.SetText(sText);
    if (ref_ui.HasFocus(id))
      edit.SelectAll();
  };

  plUiTextEditOptions editOptions;
  editOptions.m_Filter = bInteger ? plUiTextEditFilter::Integer : plUiTextEditFilter::Decimal;
  editOptions.m_bSelectAllOnFocus = true;
  editOptions.m_fFontSize = options.m_fFontSize;
  editOptions.m_bFrame = false;

  plUiDrawBuilder& b = ref_ui.GetBuilder();
  const bool bHot = ref_ui.IsHot(rect);
  b.AddRect(rect, bFocusedBefore ? theme.m_Raised : theme.m_Surface, plUiTheme::Slant(8.0f));

  // focus arriving by Tab: the edit selects all, but the suffix must go first
  if (ref_ui.HasFocus(id) && !edit.m_bHadFocus)
  {
    plUiString sText;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, {}, sText);
    edit.SetText(sText);
  }

  // A screen reader's SetValue is a number or text to parse; the spin box takes it before its text field would.
  plUiAccessRequest valueRequest;
  if (ref_ui.TakeAccessRequest(id, plUiAccessAction::SetValue, valueRequest))
  {
    double fTyped = ref_fValue;
    if (valueRequest.m_bHasNumber)
      fTyped = valueRequest.m_fValue;
    else if (const std::optional<double> fParsed = plUiString8::ParseDouble(valueRequest.m_sValue))
      fTyped = *fParsed;
    ref_fValue = ClampValue(fTyped, options, bInteger);

    plUiString sText;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, ref_ui.HasFocus(id) ? plUiStringView() : options.m_sSuffix, sText);
    edit.SetText(sText);
  }

  const bool bCommitted = plUiTextEdit::Draw(ref_ui, id, editRect, edit, editOptions).m_bCommitted;

  // focus arriving by click: drop the suffix and select everything
  if (ref_ui.HasFocus(id) && !bFocusedBefore)
  {
    plUiString sText;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, {}, sText);
    edit.SetText(sText);
    edit.SelectAll();
  }

  if (bCommitted)
  {
    if (const std::optional<double> fTyped = plUiString8::ParseDouble(edit.m_sText))
      ref_fValue = ClampValue(*fTyped, options, bInteger);

    plUiString sText;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, ref_ui.HasFocus(id) ? plUiStringView() : options.m_sSuffix, sText);
    edit.SetText(sText);
  }

  if (ref_ui.HasFocus(id))
  {
    for (const plUiKeyEvent& e : in.m_KeyEvents)
    {
      const double fMul = e.m_Modifiers.m_bShift ? 10.0 : 1.0;
      if (e.m_Key == plUiKey::Up)
        step(fMul);
      else if (e.m_Key == plUiKey::Down)
        step(-fMul);
    }
  }

  if (in.m_vWheel.y != 0.0f && (bHot || ref_ui.HasFocus(id)) && plUiContext::Hit(rect, in.m_vMousePos))
    step(in.m_vWheel.y > 0.0f ? 1.0 : -1.0);

  // A screen reader steps like the buttons.
  plUiAccessRequest request;
  if (ref_ui.TakeAccessRequest(id, plUiAccessAction::Increment | plUiAccessAction::Decrement, request))
    step(request.m_Action == plUiAccessAction::Increment ? 1.0 : -1.0);

  // step buttons
  bool bUpHovered = false;
  bool bDownHovered = false;
  bool bUpHeld = false;
  bool bDownHeld = false;
  if (ref_ui.ButtonBehavior(id ^ 0x2c1b3c6du, upRect, &bUpHovered, &bUpHeld))
    step(in.m_Modifiers.m_bShift ? 10.0 : 1.0);
  if (ref_ui.ButtonBehavior(id ^ 0x7f4a7c15u, downRect, &bDownHovered, &bDownHeld))
    step(in.m_Modifiers.m_bShift ? -10.0 : -1.0);

  const bool bFocused = ref_ui.HasFocus(id);
  if (bUpHovered || bUpHeld)
    b.AddRect(plUiRect(upRect.x + 1.0f, upRect.y + 2.0f, upRect.width - 3.0f, upRect.height - 2.0f), bUpHeld ? theme.m_LineStrong : theme.m_Raised, 3.0f);
  if (bDownHovered || bDownHeld)
    b.AddRect(plUiRect(downRect.x + 1.0f, downRect.y, downRect.width - 3.0f, downRect.height - 2.0f), bDownHeld ? theme.m_LineStrong : theme.m_Raised, 3.0f);

  b.AddPath(kStepUp, plUiRect(upRect.x + 5.0f, upRect.y + upRect.height * 0.5f - 4.0f, 10.0f, 8.0f), bUpHovered ? theme.m_Text : theme.m_TextDim);
  b.AddPath(kStepDown, plUiRect(downRect.x + 5.0f, downRect.y + downRect.height * 0.5f - 4.0f, 10.0f, 8.0f), bDownHovered ? theme.m_Text : theme.m_TextDim);
  b.AddRect(plUiRect(upRect.x, rect.y + 4.0f, 1.0f, rect.height - 8.0f), theme.m_Line);
  b.AddRectOutline(rect, bFocused ? theme.m_AccentInk : (bHot ? theme.m_TextFaint : theme.m_LineStrong), bFocused ? 1.5f : 1.0f, plUiTheme::Slant(8.0f));

  // The text field's node becomes a spin button over the whole widget; the step buttons are its Increment/Decrement.
  plUiAccessTree& tree = ref_ui.GetAccessTree();
  const std::uint32_t uiNode = tree.IsBuilding() ? tree.FindBuilding(id) : plUiInvalidIndex;
  if (uiNode != plUiInvalidIndex)
  {
    plUiAccessNode& node = tree.GetBuildingNode(uiNode);
    node.m_Role = plUiAccessRole::SpinButton;
    node.m_Bounds = rect;
    plUiString sValue;
    FormatValue(ref_fValue, bInteger, options.m_uiDecimals, options.m_sSuffix, sValue);
    const double fMin = options.m_fMin > -1e299 ? options.m_fMin : 0.0;
    const double fMax = options.m_fMax < 1e299 ? options.m_fMax : 0.0;
    plUiAccessBuilder(&tree, uiNode)
      .Value(sValue)
      .Range(ref_fValue, fMin, fMax, options.m_fStep)
      .Actions(plUiAccessAction::Increment | plUiAccessAction::Decrement);
  }

  return ref_fValue != fOld;
}

bool plUiSpinBox::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, double& ref_fValue, const plUiSpinBoxOptions& options)
{
  return DrawImpl(ref_ui, id, rect, ref_state, ref_fValue, options, false);
}

bool plUiSpinBox::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, float& ref_fValue, const plUiSpinBoxOptions& options)
{
  double fValue = ref_fValue;
  const bool bChanged = DrawImpl(ref_ui, id, rect, ref_state, fValue, options, false);
  ref_fValue = static_cast<float>(fValue);
  return bChanged;
}

bool plUiSpinBox::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiSpinBoxState& ref_state, std::int32_t& ref_iValue, const plUiSpinBoxOptions& options)
{
  double fValue = ref_iValue;
  const bool bChanged = DrawImpl(ref_ui, id, rect, ref_state, fValue, options, true);
  ref_iValue = static_cast<std::int32_t>(fValue);
  return bChanged;
}
