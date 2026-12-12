// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiFuzzTest/UiFuzzTestPCH.h>

#include <UiFuzzTest/UiFuzz.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(Fuzz);

namespace
{
  bool IsBoundary(const plUiString& sText, std::uint32_t uiOffset)
  {
    if (uiOffset > sText.size())
      return false;
    if (uiOffset == sText.size())
      return true;
    return (static_cast<std::uint8_t>(sText.c_str()[uiOffset]) & 0xC0) != 0x80;
  }

  bool IsFinite(const plUiVec2& v) { return plUiMath::IsFinite(v.x) && plUiMath::IsFinite(v.y); }

  /// Every index in range, every batch inside the index buffer, every position finite.
  bool IsOutputSane(const plUiDrawOutput& output)
  {
    const std::uint32_t uiVertices = output.m_Vertices.size();
    for (std::uint32_t uiIndex : output.m_Indices)
    {
      if (uiIndex >= uiVertices)
        return false;
    }
    for (const plUiDrawBatch& batch : output.m_Batches)
    {
      if (batch.m_uiFirstIndex + batch.m_uiIndexCount > output.m_Indices.size())
        return false;
    }
    for (const plUiVertex& v : output.m_Vertices)
    {
      if (!IsFinite(v.m_vPosition.GetAsVec2()) || !IsFinite(v.m_vTexCoord))
        return false;
    }
    return true;
  }

  void RandomText(plUiFuzz& fuzz, plUiString& out_sText)
  {
    if (fuzz.Chance(25))
      fuzz.Ascii(out_sText, 64); // control characters, tabs and newlines in a single-line edit
    else
      fuzz.Utf8(out_sText, 24);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Fuzz, TextEdit)
{
  plUiFuzz fuzz("TextEdit", 400);
  std::uint32_t uiFrames = 0;
  std::uint32_t uiMaxLength = 0;
  std::uint32_t uiFocusedFrames = 0;

  while (fuzz.Next())
  {
    plUiWidgetsTestHarness h(400.0f, 200.0f);
    plUiTextEditState state;
    plUiTextEditOptions options;

    static const plUiTextEditFilter filters[] = {plUiTextEditFilter::None, plUiTextEditFilter::None, plUiTextEditFilter::Integer, plUiTextEditFilter::Decimal};
    options.m_Filter = fuzz.Pick(filters);
    options.m_bPassword = fuzz.Chance(15);
    options.m_bReadOnly = fuzz.Chance(10);
    options.m_bSearch = fuzz.Chance(15);
    options.m_bSelectAllOnFocus = fuzz.Chance(20);
    options.m_bEnterCommits = fuzz.Chance(70);
    options.m_fFontSize = fuzz.Chance(5) ? fuzz.Float(0.0f, 0.5f) : fuzz.Float(6.0f, 40.0f);
    options.m_fPaddingX = fuzz.Float(0.0f, 30.0f);
    options.m_uiMaxLength = fuzz.Chance(30) ? fuzz.Below(12) : 0;
    options.m_uiMaxUndo = fuzz.Below(8);

    plUiRect rect(fuzz.Float(0.0f, 40.0f), fuzz.Float(0.0f, 40.0f), fuzz.Float(0.0f, 300.0f), fuzz.Float(0.0f, 40.0f));
    if (fuzz.Chance(3))
      rect.width = -rect.width;

    plUiString sText;
    RandomText(fuzz, sText);
    if (fuzz.Chance(10))
      state.m_sText = sText; // the app sets the text directly and validates it
    else
      state.SetText(sText);
    state.Validate();

    const plUiId id = h.Ui().GetId("fuzz");
    auto draw = [&](plUiContext& ui) { plUiTextEdit::Draw(ui, id, rect, state, options); };

    // Most runs start focused, so the keys and characters below reach the edit; the rest gain the focus by clicking.
    if (fuzz.Chance(85))
      h.Ui().SetFocus(id);

    const std::uint32_t uiSteps = 1 + fuzz.Below(40);
    for (std::uint32_t uiStep = 0; uiStep < uiSteps; ++uiStep)
    {
      switch (fuzz.Below(12))
      {
        case 0: // click or multi-click somewhere around the field
          h.MoveMouse(plUiVec2(fuzz.Float(rect.x - 30.0f, rect.Right() + 30.0f), fuzz.Float(rect.y - 10.0f, rect.Bottom() + 10.0f)));
          h.Press(plUiMouseButton::Left, static_cast<std::uint8_t>(1 + fuzz.Below(4)));
          break;
        case 1: // drag or release
          h.MoveMouse(plUiVec2(fuzz.Float(-50.0f, 450.0f), fuzz.Float(-50.0f, 250.0f)));
          if (fuzz.Chance(50))
            h.Release();
          break;
        case 2:
        case 3:
        case 4: // keys, often with modifiers
        {
          const std::uint32_t uiKeys = 1 + fuzz.Below(4);
          for (std::uint32_t k = 0; k < uiKeys; ++k)
            h.Key(static_cast<plUiKey>(1 + fuzz.Below(static_cast<std::uint32_t>(plUiKey::Count) - 1)), fuzz.Chance(30), fuzz.Chance(30), fuzz.Chance(10));
          break;
        }
        case 5:
        case 6: // typed characters, including control characters, lone surrogates and values past U+10FFFF
        {
          const std::uint32_t uiChars = 1 + fuzz.Below(8);
          for (std::uint32_t c = 0; c < uiChars; ++c)
            h.Input.m_TypedChars.push_back(fuzz.CodePoint());
          break;
        }
        case 7: // paste whatever is on the clipboard
          RandomText(fuzz, h.Clipboard);
          h.Key(plUiKey::V, true);
          break;
        case 8: // direct API calls, as an app would make them
        {
          switch (fuzz.Below(6))
          {
            case 0: state.MoveCaret(fuzz.U32() % (state.m_sText.size() + 8), fuzz.Chance(50)); break;
            case 1: RandomText(fuzz, sText); state.InsertText(sText, options); break;
            case 2: state.Delete(fuzz.Chance(50), fuzz.Chance(50), options); break;
            case 3: state.Undo(); break;
            case 4: state.Redo(); break;
            default: state.SelectAll(); break;
          }
          break;
        }
        case 9: // the app writes garbage into the caret and anchor, then validates
          state.m_uiCaret = fuzz.Chance(50) ? fuzz.U32() : fuzz.Below(state.m_sText.size() + 4);
          state.m_uiAnchor = fuzz.Chance(50) ? fuzz.U32() : fuzz.Below(state.m_sText.size() + 4);
          state.Validate();
          break;
        case 10: // the wheel and time passing
          h.Input.m_vWheel = plUiVec2(fuzz.Float(-5.0f, 5.0f), fuzz.Float(-5.0f, 5.0f));
          break;
        default: // the focus goes away now and then
          if (fuzz.Chance(15))
            h.Ui().ClearFocus();
          break;
      }

      h.Frame(draw);
      ++uiFrames;
      uiFocusedFrames += h.Ui().HasFocus(id) ? 1 : 0;
      uiMaxLength = plUiMath::Max(uiMaxLength, static_cast<std::uint32_t>(plUiUtf8::CountCharacters(state.m_sText)));

      const plUiString& s = state.m_sText;
      if (!fuzz.Check(state.m_uiCaret <= s.size() && state.m_uiAnchor <= s.size(), "caret and anchor within the text"))
        break;
      if (!fuzz.Check(IsBoundary(s, state.m_uiCaret) && IsBoundary(s, state.m_uiAnchor), "caret and anchor on character boundaries"))
        break;
      if (!fuzz.Check(state.GetUndoCount() <= plUiMath::Max(options.m_uiMaxUndo, 1u), "undo history within m_uiMaxUndo"))
        break;
      if (!fuzz.Check(IsOutputSane(h.Output()), "draw output finite and indices in range"))
        break;
    }
  }

  plUiString sMessage;
  sMessage = plUiString8::Format("{} frames ({} focused), longest text {} characters", uiFrames, uiFocusedFrames, uiMaxLength);
  plUiFuzz::Report(sMessage);
}
