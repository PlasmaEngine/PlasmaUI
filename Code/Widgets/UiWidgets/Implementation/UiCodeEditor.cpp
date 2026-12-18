// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiWidgetsShared.h>
#include <UiWidgets/UiCodeEditor.h>
#include <algorithm>

namespace
{
  using namespace plUiWidgetsShared;
  constexpr float kCodeSize = 14, kCodeRow = 20, kGutter = 42;
  TextFont CodeFont(plUiContext& ui)
  {
    return GetTextFont(ui, plUiFontSlot::Mono, kCodeSize);
  }

  // Tokenise only visible lines. Consume UTF-8 bytes together so a run never splits a code point.
  void DrawCodeLine(plUiContext& ui, const TextFont& font, plUiStringView text, float x, float y)
  {
    const auto& t = ui.GetTheme();
    auto word = [](unsigned char c)
    { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 128; };
    auto digit = [](char c)
    { return c >= '0' && c <= '9'; };
    std::uint32_t prev = 0;
    while (!text.empty())
    {
      auto ink = t.m_Text;
      size_t n = 1;
      const char c = text[0];
      if (text.starts_with("//"))
      {
        n = text.size();
        ink = t.m_TextDim;
      }
      else if (c == '"' || c == '\'')
      {
        while (n < text.size())
        {
          const char ch = text[n++];
          if (ch == c)
            break;
          if (ch == '\\' && n < text.size())
            ++n;
        }
        ink = t.m_Success;
      }
      else if (digit(c))
      {
        while (n < text.size() && (digit(text[n]) || text[n] == '.'))
          ++n;
        ink = t.m_Warning;
      }
      else if (word(c))
      {
        while (n < text.size() && (word(text[n]) || digit(text[n])))
          ++n;
        const auto token = text.substr(0, n);
        for (auto keyword : {"let", "const", "float", "int", "bool", "if", "else", "return", "true", "false", "void", "for", "while", "auto", "struct"})
          if (token == keyword)
            ink = t.m_AccentInk;
        if (n < text.size() && text[n] == '(')
          ink = t.m_Success;
      }
      x = DrawRun(ui, font, {x, y}, text.substr(0, n), ink, &prev);
      text.remove_prefix(n);
    }
  }
} // namespace

void plUiCodeEditorState::Index(plUiStringView text)
{
  if (!m_Starts.empty() && text == plUiStringView(m_sIndexed))
    return;
  m_sIndexed = text;
  m_Starts.clear();
  m_Starts.push_back(0);
  for (std::uint32_t i = 0; i < text.size(); ++i)
    if (text[i] == '\n')
      m_Starts.push_back(i + 1);
}

std::uint32_t plUiCodeEditorState::LineAt(std::uint32_t offset) const
{
  return static_cast<std::uint32_t>(std::upper_bound(m_Starts.begin(), m_Starts.end(), offset) - m_Starts.begin() - 1);
}

plUiStringView plUiCodeEditorState::Line(std::uint32_t i) const
{
  const auto end = i + 1 < m_Starts.size() ? m_Starts[i + 1] - 1 : m_sIndexed.size();
  return plUiStringView(m_sIndexed).substr(m_Starts[i], end - m_Starts[i]);
}

std::uint32_t plUiCodeEditorState::OffsetAt(plUiContext& ui, const plUiRect& rect, float x, float y)
{
  Index(m_Edit.m_sText);
  const auto font = CodeFont(ui);
  const auto line = plUiMath::Min(static_cast<std::uint32_t>(plUiMath::Max(0.f, (y - rect.y - 4 + m_fScrollY) / kCodeRow)), std::uint32_t(m_Starts.size() - 1));
  return m_Starts[line] + plUiTextLayout::GetByteOffsetAtX(font.m_pFont, Line(line), x, font.Options());
}

bool plUiCodeEditorState::Navigate(plUiContext& ui, const plUiKeyEvent& e)
{
  const auto key = e.m_Key;
  if (e.m_Modifiers.m_bCtrl || (key != plUiKey::Home && key != plUiKey::End && key != plUiKey::Up && key != plUiKey::Down))
    return false;
  Index(m_Edit.m_sText);
  const auto i = LineAt(m_Edit.m_uiCaret);
  auto dest = m_Starts[i];
  if (key == plUiKey::End)
    dest += static_cast<std::uint32_t>(Line(i).size());
  if (key == plUiKey::Up || key == plUiKey::Down)
  {
    const auto font = CodeFont(ui);
    const float x = plUiTextLayout::GetCaretX(font.m_pFont, Line(i), m_Edit.m_uiCaret - dest, font.Options());
    const auto j = key == plUiKey::Up ? (i > 0 ? i - 1 : 0) : plUiMath::Min(i + 1, std::uint32_t(m_Starts.size() - 1));
    dest = m_Starts[j] + plUiTextLayout::GetByteOffsetAtX(font.m_pFont, Line(j), x, font.Options());
  }
  m_Edit.MoveCaret(dest, e.m_Modifiers.m_bShift);
  return true;
}

void plUiCodeEditorState::Paint(plUiContext& ui, plUiId id, const plUiRect& r, plUiStringView text, std::uint32_t caret, bool follow, bool composing, bool editable)
{
  Index(text);
  const auto& t = ui.GetTheme();
  const auto font = CodeFont(ui);
  auto& b = ui.GetBuilder();
  const auto active = LineAt(caret);
  auto xAt = [&](std::uint32_t i, std::uint32_t offset)
  {
    return plUiTextLayout::GetCaretX(font.m_pFont, Line(i), offset - m_Starts[i], font.Options());
  };
  const float x = xAt(active, caret);
  const float width = plUiMath::Max(1.f, r.width - kGutter - 6);
  const float height = plUiMath::Max(kCodeRow, r.height - 8);
  if (ui.IsHot(r))
    m_fScrollY -= ui.GetInput().m_vWheel.y;
  if (follow)
  {
    m_fScrollY = plUiMath::Clamp(m_fScrollY, (active + 1) * kCodeRow - height, active * kCodeRow);
    m_Edit.m_fScrollX = plUiMath::Clamp(m_Edit.m_fScrollX, plUiMath::Max(0.f, x - width), x);
  }
  m_fScrollY = plUiMath::Clamp(m_fScrollY, 0.f, plUiMath::Max(0.f, m_Starts.size() * kCodeRow - height));
  const float origin = r.x + kGutter - m_Edit.m_fScrollX;
  b.PushClip(r);
  b.AddRect(r, t.m_Field);
  for (auto i = std::uint32_t(m_fScrollY / kCodeRow); i < m_Starts.size(); ++i)
  {
    const float y = r.y + 4 + i * kCodeRow - m_fScrollY;
    if (y >= r.Bottom())
      break;
    if (i == active && ui.HasFocus(id))
      b.AddRect({r.x, y, r.width, kCodeRow}, t.m_Surface);
    char buf[16];
    ui.Label(plUiFontSlot::Mono, {r.x, y, kGutter - 12, kCodeRow}, plUiString8::FormatTo(buf, "{}", i + 1), 12, t.m_TextFaint, plUiTextHAlign::Right);
    b.PushClip({r.x + kGutter, y, width + 3, kCodeRow});
    if (!composing && m_Edit.HasSelection())
    {
      const auto start = plUiMath::Max(m_Starts[i], m_Edit.GetSelectionStart());
      const auto end = plUiMath::Min(m_Starts[i] + std::uint32_t(Line(i).size()), m_Edit.GetSelectionEnd());
      if (end > start)
        b.AddRect({origin + xAt(i, start), y, xAt(i, end) - xAt(i, start), kCodeRow}, plUiWidgetsShared::TextSelectionFill(t, ui.HasFocus(id)));
    }
    DrawCodeLine(ui, font, Line(i), origin, y + (kCodeRow - plUiWidgetsShared::GetLineHeight(font)) * .5f);
    if (i == active && ui.HasFocus(id))
    {
      const plUiRect cursor(origin + x, y + 1, 1.5f, kCodeRow - 2);
      ui.SetTextInputCaret(id, cursor, editable);
      b.AddRect(cursor, t.m_AccentInk);
    }
    b.PopClip();
  }
  b.PopClip();
}

plUiTextEditResult plUiCodeEditor::Draw(plUiContext& ui, plUiId id, const plUiRect& rect, plUiCodeEditorState& state, bool readOnly)
{
  plUiTextEditOptions options;
  options.m_Font = plUiFontSlot::Mono;
  options.m_fFontSize = kCodeSize;
  options.m_fPaddingX = kGutter;
  options.m_bReadOnly = readOnly;
  options.m_bEnterCommits = false;
  options.m_sPlaceholder = "Source code";
  return plUiTextEdit::DrawImpl(ui, id, rect, state.m_Edit, options, &state);
}
