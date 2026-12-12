// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiTextEdit.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

namespace
{
  /// The harness font plus a few code points beyond ASCII, all 8 px wide at size 16.
  void UseFontWithAccents(plUiWidgetsTestHarness& ref_h, plUiFontData& ref_font)
  {
    plUiFontResourceDescriptor desc = plUiWidgetsTestHarness::MakeFontDescriptor();
    for (std::uint32_t cp : {0xE9u, 0xFCu, 0x2022u})
    {
      plUiFontGlyph glyph = desc.m_Glyphs[1];
      glyph.m_uiCodepoint = cp;
      desc.m_Glyphs.push_back(glyph);
    }
    ref_font.SetDescriptor(std::move(desc));

    for (std::uint32_t i = 0; i < (std::uint32_t)plUiFontSlot::Count; ++i)
      ref_h.Ui().SetFont((plUiFontSlot)i, &ref_font, 1);
  }

  struct EditFixture
  {
    plUiWidgetsTestHarness h;
    plUiTextEditState state;
    plUiTextEditOptions options;
    plUiRect rect = plUiRect(10, 10, 300, 30);
    bool bChanged = false;
    bool bCommitted = false;

    EditFixture() { options.m_fFontSize = 16.0f; }

    void Frame()
    {
      h.Frame([&](plUiContext& ui)
        {
          const plUiTextEditResult result = plUiTextEdit::Draw(ui, ui.GetId("Edit"), rect, state, options);
          bChanged = result.m_bChanged;
          bCommitted = result.m_bCommitted;
        });
    }

    /// x of the boundary before character uiChar (the text starts at 20, 8 px per character).
    static float CharX(std::uint32_t uiChar) { return 20.0f + uiChar * 8.0f; }

    void ClickAt(float x, std::uint8_t uiClicks = 1)
    {
      h.MoveMouse(plUiVec2(x, 25.0f));
      h.Press(plUiMouseButton::Left, uiClicks);
      Frame();
      h.Release();
      Frame();
    }

    void Key(plUiKey key, bool bCtrl = false, bool bShift = false)
    {
      h.Key(key, bCtrl, bShift);
      Frame();
      h.Input.m_Modifiers = plUiModifiers();
    }

    void Type(plUiStringView sText)
    {
      h.Type(sText);
      Frame();
    }

    bool Focused() { return h.Ui().HasFocus(h.Ui().GetId("Edit")); }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditTypingAndCaret)
{
  EditFixture f;

  // a click focuses and puts the caret; the IBeam shows over the field
  f.ClickAt(EditFixture::CharX(0) + 1.0f);
  PLUI_TEST_BOOL(f.Focused());
  PLUI_TEST_BOOL(f.h.Ui().GetRequestedCursor() == plUiCursor::IBeam);

  f.Type("hello");
  PLUI_TEST_BOOL(f.bChanged);
  PLUI_TEST_STRING(f.state.m_sText, "hello");
  PLUI_TEST_INT(f.state.m_uiCaret, 5);

  // the caret blink asks for redraws while focused
  const std::uint32_t uiRedraws = f.h.RedrawRequests;
  f.Frame();
  PLUI_TEST_BOOL(f.h.RedrawRequests > uiRedraws);

  f.Key(plUiKey::Left);
  PLUI_TEST_INT(f.state.m_uiCaret, 4);
  f.Key(plUiKey::Home);
  PLUI_TEST_INT(f.state.m_uiCaret, 0);
  f.Key(plUiKey::End, false, true);
  PLUI_TEST_INT(f.state.GetSelectionStart(), 0);
  PLUI_TEST_INT(f.state.GetSelectionEnd(), 5);

  // typing replaces the selection
  f.Type("x");
  PLUI_TEST_STRING(f.state.m_sText, "x");

  f.Key(plUiKey::Backspace);
  PLUI_TEST_STRING(f.state.m_sText, "");

  // clicking places the caret at the nearest boundary
  f.Type("abcdef");
  f.ClickAt(EditFixture::CharX(2) + 1.0f);
  PLUI_TEST_INT(f.state.m_uiCaret, 2);
  f.ClickAt(EditFixture::CharX(3) - 1.0f);
  PLUI_TEST_INT(f.state.m_uiCaret, 3);

  // Shift+click extends
  f.h.Input.m_Modifiers.m_bShift = true;
  f.ClickAt(EditFixture::CharX(5) + 1.0f);
  f.h.Input.m_Modifiers = plUiModifiers();
  PLUI_TEST_INT(f.state.GetSelectionStart(), 3);
  PLUI_TEST_INT(f.state.GetSelectionEnd(), 5);

  // drag selects
  f.h.MoveMouse(plUiVec2(EditFixture::CharX(1) + 1.0f, 25.0f));
  f.h.Press();
  f.Frame();
  f.h.MoveMouse(plUiVec2(EditFixture::CharX(4) + 1.0f, 25.0f));
  f.Frame();
  f.h.Release();
  f.Frame();
  PLUI_TEST_INT(f.state.GetSelectionStart(), 1);
  PLUI_TEST_INT(f.state.GetSelectionEnd(), 4);

  // Delete removes the selection, then a character
  f.Key(plUiKey::Delete);
  PLUI_TEST_STRING(f.state.m_sText, "aef");
  f.Key(plUiKey::Delete);
  PLUI_TEST_STRING(f.state.m_sText, "af");

  // Enter commits and drops the focus
  f.Key(plUiKey::Enter);
  PLUI_TEST_BOOL(f.bCommitted);
  PLUI_TEST_BOOL(!f.Focused());

  // a click elsewhere also drops the focus, Escape too
  f.ClickAt(EditFixture::CharX(0));
  PLUI_TEST_BOOL(f.Focused());
  f.h.MoveMouse(plUiVec2(500, 500));
  f.h.Press();
  f.Frame();
  PLUI_TEST_BOOL(!f.Focused());
  PLUI_TEST_BOOL(f.bCommitted);
  f.h.Release();
  f.Frame();

  f.ClickAt(EditFixture::CharX(0));
  f.Key(plUiKey::Escape);
  PLUI_TEST_BOOL(!f.Focused());

  // typing without focus does nothing
  f.Type("zzz");
  PLUI_TEST_STRING(f.state.m_sText, "af");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditWordsAndClicks)
{
  EditFixture f;
  f.state.SetText("foo bar_baz qux");
  f.ClickAt(EditFixture::CharX(0));
  f.Key(plUiKey::Home);

  f.Key(plUiKey::Right, true);
  PLUI_TEST_INT(f.state.m_uiCaret, 4);
  f.Key(plUiKey::Right, true);
  PLUI_TEST_INT(f.state.m_uiCaret, 12);
  f.Key(plUiKey::Left, true);
  PLUI_TEST_INT(f.state.m_uiCaret, 4);
  f.Key(plUiKey::Right, true, true);
  PLUI_TEST_STRING(f.state.GetSelectedText(), "bar_baz ");

  // double-click selects the word, triple-click everything
  f.ClickAt(EditFixture::CharX(6) + 1.0f, 2);
  PLUI_TEST_STRING(f.state.GetSelectedText(), "bar_baz");
  f.ClickAt(EditFixture::CharX(6) + 1.0f, 3);
  PLUI_TEST_STRING(f.state.GetSelectedText(), "foo bar_baz qux");

  // Ctrl+Backspace and Ctrl+Delete remove words
  f.Key(plUiKey::End);
  f.Key(plUiKey::Backspace, true);
  PLUI_TEST_STRING(f.state.m_sText, "foo bar_baz ");
  f.Key(plUiKey::Home);
  f.Key(plUiKey::Delete, true);
  PLUI_TEST_STRING(f.state.m_sText, "bar_baz ");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditUndoAndClipboard)
{
  EditFixture f;
  f.ClickAt(EditFixture::CharX(0));

  // typed runs coalesce into one undo step; a space ends the run
  f.Type("ab");
  f.Type("cd");
  f.Type(" ef");
  PLUI_TEST_STRING(f.state.m_sText, "abcd ef");
  f.Key(plUiKey::Z, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd ");
  f.Key(plUiKey::Z, true);
  PLUI_TEST_STRING(f.state.m_sText, "");
  f.Key(plUiKey::Y, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd ");
  f.Key(plUiKey::Z, true, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd ef");

  // moving the caret ends a run
  f.Key(plUiKey::Left);
  f.Type("X");
  f.Key(plUiKey::End);
  f.Type("Y");
  PLUI_TEST_STRING(f.state.m_sText, "abcd eXfY");
  f.Key(plUiKey::Z, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd eXf");

  // clipboard
  f.Key(plUiKey::A, true);
  f.Key(plUiKey::C, true);
  PLUI_TEST_STRING(f.h.Clipboard, "abcd eXf");
  f.Key(plUiKey::X, true);
  PLUI_TEST_STRING(f.state.m_sText, "");
  f.Key(plUiKey::V, true);
  f.Key(plUiKey::V, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd eXfabcd eXf");

  // pasted line breaks become spaces
  f.h.Clipboard = "1\n2\r\n3";
  f.Key(plUiKey::A, true);
  f.Key(plUiKey::V, true);
  PLUI_TEST_STRING(f.state.m_sText, "1 2 3");
  f.Key(plUiKey::Z, true);
  PLUI_TEST_STRING(f.state.m_sText, "abcd eXfabcd eXf");

  // passwords are never copied; read-only text is never changed
  f.options.m_bPassword = true;
  f.h.Clipboard = "keep";
  f.Key(plUiKey::A, true);
  f.Key(plUiKey::C, true);
  PLUI_TEST_STRING(f.h.Clipboard, "keep");
  f.options.m_bPassword = false;

  f.options.m_bReadOnly = true;
  f.Type("zz");
  f.Key(plUiKey::Backspace);
  PLUI_TEST_STRING(f.state.m_sText, "abcd eXfabcd eXf");
  f.options.m_bReadOnly = false;
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditUtf8FiltersAndFocus)
{
  EditFixture f;
  plUiFontData font;
  UseFontWithAccents(f.h, font);

  f.ClickAt(EditFixture::CharX(0));
  f.Type("h\xC3\xA9llo");
  PLUI_TEST_STRING(f.state.m_sText, "h\xC3\xA9llo");
  PLUI_TEST_INT(f.state.m_uiCaret, 6);

  f.Key(plUiKey::Home);
  f.Key(plUiKey::Right);
  f.Key(plUiKey::Right);
  PLUI_TEST_INT(f.state.m_uiCaret, 3);
  f.Key(plUiKey::Left, false, true);
  PLUI_TEST_STRING(f.state.GetSelectedText(), "\xC3\xA9");
  f.Key(plUiKey::Backspace);
  PLUI_TEST_STRING(f.state.m_sText, "hllo");

  // a lone surrogate, a value past U+10FFFF or U+0000 from the host is dropped, so the text stays valid UTF-8
  f.Key(plUiKey::End);
  f.h.Input.m_TypedChars.push_back(0xD83D);
  f.h.Input.m_TypedChars.push_back(0x110000);
  f.h.Input.m_TypedChars.push_back(0);
  f.h.Input.m_TypedChars.push_back('!');
  f.Frame();
  PLUI_TEST_STRING(f.state.m_sText, "hllo!");
  f.Key(plUiKey::Backspace);

  // the mouse maps through the accented glyph's advance
  f.state.SetText("\xC3\xBC\xC3\xA9x");
  f.ClickAt(EditFixture::CharX(2) + 1.0f);
  PLUI_TEST_INT(f.state.m_uiCaret, 4);

  // any code point is accepted, even without a glyph
  f.Key(plUiKey::End);
  f.h.Input.m_TypedChars.push_back(0x1F600);
  f.Frame();
  PLUI_TEST_STRING(f.state.m_sText, "\xC3\xBC\xC3\xA9x\xF0\x9F\x98\x80");
  f.Key(plUiKey::Backspace);
  PLUI_TEST_STRING(f.state.m_sText, "\xC3\xBC\xC3\xA9x");

  // the maximum length counts code points
  f.state.SetText("");
  f.options.m_uiMaxLength = 3;
  f.Type("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9");
  PLUI_TEST_STRING(f.state.m_sText, "\xC3\xA9\xC3\xA9\xC3\xA9");
  f.options.m_uiMaxLength = 0;

  // numeric filters
  f.state.SetText("");
  f.options.m_Filter = plUiTextEditFilter::Integer;
  f.Type("-12a3-");
  PLUI_TEST_STRING(f.state.m_sText, "-123");
  f.state.SetText("");
  f.options.m_Filter = plUiTextEditFilter::Decimal;
  f.Type("1.5e-3x");
  PLUI_TEST_STRING(f.state.m_sText, "1.5e-3");
  f.options.m_Filter = plUiTextEditFilter::None;

  // a long text scrolls so the caret stays visible
  f.state.SetText("");
  f.Type("0123456789012345678901234567890123456789");
  f.Frame();
  PLUI_TEST_BOOL(f.state.m_fScrollX > 0.0f);
  f.Key(plUiKey::Home);
  PLUI_TEST_FLOAT(f.state.m_fScrollX, 0.0f, 0.001f);

  // Tab focuses it, selecting everything when asked to
  f.Key(plUiKey::Escape);
  f.options.m_bSelectAllOnFocus = true;
  f.state.SetText("tabbed");
  f.state.MoveCaret(0, false);
  f.Frame();
  f.Key(plUiKey::Tab);
  PLUI_TEST_BOOL(f.Focused());
  PLUI_TEST_STRING(f.state.GetSelectedText(), "tabbed");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, SpinBox)
{
  plUiWidgetsTestHarness h;
  plUiSpinBoxState state;
  plUiSpinBoxOptions options;
  options.m_fMin = 0.0;
  options.m_fMax = 10.0;
  options.m_fFontSize = 16.0f;

  std::int32_t iValue = 5;
  bool bChanged = false;
  const plUiRect rect(10, 10, 120, 30);
  auto draw = [&](plUiContext& ui)
  { bChanged = plUiSpinBox::Draw(ui, ui.GetId("Spin"), rect, state, iValue, options); };

  h.Frame(draw);
  PLUI_TEST_STRING(state.m_Edit.m_sText, "5");

  // click to edit: everything is selected, so typing replaces it
  h.Click(plUiVec2(40, 25), draw);
  PLUI_TEST_STRING(state.m_Edit.GetSelectedText(), "5");
  h.Type("8");
  h.Frame(draw);
  PLUI_TEST_INT(iValue, 5);
  h.Key(plUiKey::Enter);
  h.Frame(draw);
  PLUI_TEST_BOOL(bChanged);
  PLUI_TEST_INT(iValue, 8);

  // values are clamped
  h.Click(plUiVec2(40, 25), draw);
  h.Type("99");
  h.Frame(draw);
  h.Key(plUiKey::Enter);
  h.Frame(draw);
  PLUI_TEST_INT(iValue, 10);

  // Up and Down step while focused
  h.Click(plUiVec2(40, 25), draw);
  h.Key(plUiKey::Down);
  h.Frame(draw);
  PLUI_TEST_INT(iValue, 9);
  PLUI_TEST_STRING(state.m_Edit.m_sText, "9");
  h.Key(plUiKey::Down, false, true);
  h.Frame(draw);
  PLUI_TEST_INT(iValue, 0);
  h.Input.m_Modifiers = plUiModifiers();

  // the wheel steps while the mouse is over it
  h.Input.m_vWheel = plUiVec2(0.0f, 120.0f);
  h.Frame(draw);
  PLUI_TEST_INT(iValue, 1);

  // the step buttons on the right
  h.Click(plUiVec2(rect.x + rect.width - 10.0f, rect.y + 5.0f), draw);
  PLUI_TEST_INT(iValue, 2);
  h.Click(plUiVec2(rect.x + rect.width - 10.0f, rect.y + 25.0f), draw);
  PLUI_TEST_INT(iValue, 1);

  // a float spin box keeps decimals
  plUiSpinBoxState floatState;
  float fValue = 0.5f;
  options.m_fStep = 0.25;
  options.m_uiDecimals = 2;
  h.Frame([&](plUiContext& ui)
    { plUiSpinBox::Draw(ui, ui.GetId("Float"), plUiRect(10, 60, 120, 30), floatState, fValue, options); });
  PLUI_TEST_STRING(floatState.m_Edit.m_sText, "0.50");

  // so does a double one; all three types go through the same Draw() name
  plUiSpinBoxState doubleState;
  double fDouble = 1.25;
  h.Frame([&](plUiContext& ui)
    { plUiSpinBox::Draw(ui, ui.GetId("Double"), plUiRect(10, 100, 120, 30), doubleState, fDouble, options); });
  PLUI_TEST_STRING(doubleState.m_Edit.m_sText, "1.25");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditOptionsLimitDirectEdits)
{
  // the app's own edits obey the same options as the drawn edit
  plUiTextEditState state;
  plUiTextEditOptions options;
  options.m_uiMaxLength = 4;
  options.m_Filter = plUiTextEditFilter::Integer;
  PLUI_TEST_BOOL(state.InsertText("12a345", options));
  PLUI_TEST_STRING(state.m_sText, "1234");
  PLUI_TEST_BOOL(!state.InsertText("5", options));
  PLUI_TEST_STRING(state.m_sText, "1234");

  // without options there is no limit and no filter
  PLUI_TEST_BOOL(state.InsertText("x5"));
  PLUI_TEST_STRING(state.m_sText, "1234x5");

  // m_uiMaxUndo caps the history of inserts and deletes
  state.SetText("");
  options = plUiTextEditOptions();
  options.m_uiMaxUndo = 2;
  for (const char* sz : {"a ", "b ", "c ", "d "})
    state.InsertText(sz, options);
  PLUI_TEST_INT(state.GetUndoCount(), 2);
  PLUI_TEST_BOOL(state.Delete(false, true, options));
  PLUI_TEST_INT(state.GetUndoCount(), 2);
  PLUI_TEST_BOOL(state.Undo());
  PLUI_TEST_INT(state.GetRedoCount(), 1);
  PLUI_TEST_STRING(state.m_sText, "a b c d ");

  // the result reports a change and a commit separately
  EditFixture f;
  f.ClickAt(EditFixture::CharX(0) + 1.0f);
  f.Type("hi");
  PLUI_TEST_BOOL(f.bChanged);
  PLUI_TEST_BOOL(!f.bCommitted);
  f.Key(plUiKey::Enter);
  PLUI_TEST_BOOL(!f.bChanged);
  PLUI_TEST_BOOL(f.bCommitted);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextEditImeComposition)
{
  EditFixture f;

  // nothing focused: no text input is asked for
  f.Frame();
  PLUI_TEST_BOOL(!f.h.Ui().GetTextInputRequest().m_bActive);

  f.ClickAt(EditFixture::CharX(0) + 1.0f);
  f.Type("ab");
  f.Key(plUiKey::Left);
  PLUI_TEST_INT(f.state.m_uiCaret, 1);

  // focused: the IME is on and its window goes to the caret
  {
    const plUiTextInputRequest& req = f.h.Ui().GetTextInputRequest();
    PLUI_TEST_BOOL(req.m_bActive);
    PLUI_TEST_BOOL(req.m_bAllowIme);
    PLUI_TEST_FLOAT(req.m_CaretRect.x, EditFixture::CharX(1), 0.01f);
  }

  // a composition is drawn at the caret, but the text does not change until it is committed
  f.h.Input.m_Ime.m_sText = "xy";
  f.h.Input.m_Ime.m_uiCaret = 2;
  f.h.Input.m_Ime.m_uiTargetStart = 0;
  f.h.Input.m_Ime.m_uiTargetEnd = 2;
  f.h.Input.m_bImeChanged = true;
  PLUI_TEST_BOOL(f.h.Input.HasEvents());
  f.Frame();
  PLUI_TEST_BOOL(!f.bChanged);
  PLUI_TEST_STRING(f.state.m_sText, "ab");
  PLUI_TEST_INT(f.state.m_uiCaret, 1);
  PLUI_TEST_FLOAT(f.h.Ui().GetTextInputRequest().m_CaretRect.x, EditFixture::CharX(3), 0.01f);

  // the IME's cursor moves inside the composition
  f.h.Input.m_Ime.m_uiCaret = 1;
  f.Frame();
  PLUI_TEST_FLOAT(f.h.Ui().GetTextInputRequest().m_CaretRect.x, EditFixture::CharX(2), 0.01f);

  // keys belong to the IME while it composes
  f.Key(plUiKey::Backspace);
  f.Key(plUiKey::Home);
  PLUI_TEST_STRING(f.state.m_sText, "ab");
  PLUI_TEST_INT(f.state.m_uiCaret, 1);

  // committing clears the composition and delivers the result as typed text, as one frame
  f.h.Input.m_Ime.Clear();
  f.h.Input.m_bImeChanged = true;
  f.Type("XY");
  PLUI_TEST_BOOL(f.bChanged);
  PLUI_TEST_STRING(f.state.m_sText, "aXYb");
  PLUI_TEST_INT(f.state.m_uiCaret, 3);
  PLUI_TEST_FLOAT(f.h.Ui().GetTextInputRequest().m_CaretRect.x, EditFixture::CharX(3), 0.01f);

  // keys work again after the composition
  f.Key(plUiKey::Backspace);
  PLUI_TEST_STRING(f.state.m_sText, "aXb");

  // a composition over a selection is drawn in its place, and the commit replaces it
  f.state.SelectAll();
  f.h.Input.m_Ime.m_sText = "z";
  f.h.Input.m_Ime.m_uiCaret = 1;
  f.Frame();
  PLUI_TEST_FLOAT(f.h.Ui().GetTextInputRequest().m_CaretRect.x, EditFixture::CharX(1), 0.01f);
  PLUI_TEST_STRING(f.state.m_sText, "aXb");
  f.h.Input.m_Ime.Clear();
  f.Type("z");
  PLUI_TEST_STRING(f.state.m_sText, "z");

  // a cancelled composition leaves the text as it was
  f.h.Input.m_Ime.m_sText = "q";
  f.h.Input.m_Ime.m_uiCaret = 1;
  f.Frame();
  f.h.Input.m_Ime.Clear();
  f.Frame();
  PLUI_TEST_STRING(f.state.m_sText, "z");
  PLUI_TEST_INT(f.state.m_uiCaret, 1);

  // an IME caret past the end of the composition is clamped to it
  f.h.Input.m_Ime.m_sText = "uv";
  f.h.Input.m_Ime.m_uiCaret = 99;
  f.h.Input.m_Ime.m_uiTargetStart = 1;
  f.h.Input.m_Ime.m_uiTargetEnd = 99;
  f.Frame();
  PLUI_TEST_FLOAT(f.h.Ui().GetTextInputRequest().m_CaretRect.x, EditFixture::CharX(3), 0.01f);
  f.h.Input.m_Ime.Clear();
  f.Frame();

  // passwords and read-only fields take no composed text and keep the IME off
  f.options.m_bPassword = true;
  f.Frame();
  PLUI_TEST_BOOL(f.h.Ui().GetTextInputRequest().m_bActive);
  PLUI_TEST_BOOL(!f.h.Ui().GetTextInputRequest().m_bAllowIme);
  f.h.Input.m_Ime.m_sText = "w";
  f.Frame();
  PLUI_TEST_STRING(f.state.m_sText, "z");
  f.h.Input.m_Ime.Clear();
  f.options.m_bPassword = false;
  f.options.m_bReadOnly = true;
  f.Frame();
  PLUI_TEST_BOOL(!f.h.Ui().GetTextInputRequest().m_bAllowIme);
  f.options.m_bReadOnly = false;

  // losing the focus ends the request
  f.Key(plUiKey::Escape);
  PLUI_TEST_BOOL(!f.Focused());
  PLUI_TEST_BOOL(!f.h.Ui().GetTextInputRequest().m_bActive);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TextInputKeepsImeOff)
{
  plUiWidgetsTestHarness h;
  plUiString sText;
  auto frame = [&](plUiContext& ui)
  { ui.TextInput(5, plUiRect(10, 10, 200, 30), sText, "Name"); };

  h.Click(plUiVec2(20, 25), frame);
  PLUI_TEST_BOOL(h.Ui().GetTextInputRequest().m_bActive);
  PLUI_TEST_BOOL(!h.Ui().GetTextInputRequest().m_bAllowIme);
}
