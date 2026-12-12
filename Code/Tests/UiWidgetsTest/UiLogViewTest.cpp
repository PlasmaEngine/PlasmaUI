// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiLogView.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

namespace
{
  /// Distinct opaque colours, so glyphs of each role can be counted in the output.
  plUiLogPalette MakeTestPalette()
  {
    plUiLogPalette palette;
    for (std::uint32_t i = 0; i < (std::uint32_t)plUiLogColor::Count; ++i)
      palette.m_Colors[i] = plUiColor8(static_cast<std::uint8_t>(10 + i * 30), 200, 100, 255);
    return palette;
  }

  /// Glyph quads drawn in color.
  std::uint32_t CountGlyphQuads(const plUiDrawOutput& output, const plUiColor8& color)
  {
    std::uint32_t uiVertices = 0;
    for (const plUiDrawBatch& batch : output.m_Batches)
    {
      if (!batch.m_bSdfText)
        continue;

      for (std::uint32_t i = batch.m_uiFirstIndex; i < batch.m_uiFirstIndex + batch.m_uiIndexCount; i += 6)
      {
        if (output.m_Vertices[output.m_Indices[i]].m_Color == color)
          ++uiVertices;
      }
    }
    return uiVertices;
  }

  struct LogFixture
  {
    plUiWidgetsTestHarness h;
    plUiLogBuffer buffer;
    plUiLogViewState state;
    plUiLogViewOptions options;
    plUiLogPalette palette = MakeTestPalette();
    plUiRect rect = plUiRect(0, 0, 400, 300);

    LogFixture()
    {
      options.m_fFontSize = 16.0f; // 8 px per character, 16 px lines
      options.m_pPalette = &palette;
    }

    void Frame()
    {
      h.Frame([&](plUiContext& ui)
        { plUiLogView::Draw(ui, ui.GetId("Log"), rect, buffer, state, options); });
    }

    void Click(const plUiVec2& vPos)
    {
      h.MoveMouse(vPos);
      h.Press();
      Frame();
      h.Release();
      Frame();
    }

    /// The middle of character uiChar on line uiLine while scrolled to the top (8 px padding).
    static plUiVec2 At(std::uint32_t uiLine, std::uint32_t uiChar) { return plUiVec2(8.0f + uiChar * 8.0f, 8.0f + uiLine * 16.0f + 8.0f); }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LogBufferParsing)
{
  plUiLogBuffer buffer;

  // ANSI colours and bold become runs; the escapes are removed
  buffer.AddLine("\x1b[31mred\x1b[0m plain \x1b[1;32mok\x1b[0m");
  PLUI_TEST_STRING(buffer.GetLineText(0), "red plain ok");
  plUiSpan<const plUiLogRun> runs = buffer.GetLineRuns(0);
  if (PLUI_TEST_INT(runs.size(), 3))
  {
    PLUI_TEST_INT(runs[0].m_uiStart, 0);
    PLUI_TEST_BOOL(runs[0].m_Color == plUiLogColor::Error);
    PLUI_TEST_INT(runs[1].m_uiStart, 3);
    PLUI_TEST_BOOL(runs[1].m_Color == plUiLogColor::Default);
    PLUI_TEST_INT(runs[2].m_uiStart, 10);
    PLUI_TEST_BOOL(runs[2].m_Color == plUiLogColor::Success);
    PLUI_TEST_BOOL(runs[2].m_bBold);
  }

  // other escapes are stripped, colours carry over to the next line, tabs expand and '\r' starts a line over
  buffer.AddLine("\x1b[2K\x1b]0;title\x07\x1b[33mcarry");
  buffer.AddLine("still");
  buffer.AddLine("\x1b[0ma\tb");
  buffer.AddLine("50%\r100%\r");
  PLUI_TEST_STRING(buffer.GetLineText(1), "carry");
  PLUI_TEST_BOOL(buffer.GetLineRuns(2)[0].m_Color == plUiLogColor::Warning);
  PLUI_TEST_STRING(buffer.GetLineText(3), "a   b");
  PLUI_TEST_STRING(buffer.GetLineText(4), "100%");

  // rules colour uncoloured lines
  buffer.AddLine("C:\\src\\a.cpp(12): error C2065: 'x': undeclared identifier");
  buffer.AddLine("src/b.cpp:3:7: warning: unused variable");
  buffer.AddLine("0 errors, all fine");
  PLUI_TEST_BOOL(buffer.GetLineRuns(5)[0].m_Color == plUiLogColor::Error);
  PLUI_TEST_BOOL(buffer.GetLineRuns(6)[0].m_Color == plUiLogColor::Warning);
  PLUI_TEST_BOOL(buffer.GetLineRuns(7)[0].m_Color == plUiLogColor::Default);

  buffer.GetRules().clear();
  plUiLogRule& rule = buffer.GetRules().emplace_back();
  rule.m_sPattern = "pass";
  rule.m_bCaseSensitive = false;
  rule.m_Color = plUiLogColor::Success;
  buffer.AddLine("Tests PASSED");
  PLUI_TEST_BOOL(buffer.GetLineRuns(8)[0].m_Color == plUiLogColor::Success);

  // chunks: a line is stored when its '\n' arrives
  plUiLogBuffer chunks;
  chunks.AppendText("abc");
  PLUI_TEST_INT(chunks.GetLineCount(), 0);
  chunks.AppendText("def\r\nxy\n");
  chunks.AppendText("tail");
  PLUI_TEST_INT(chunks.GetLineCount(), 2);
  PLUI_TEST_STRING(chunks.GetLineText(0), "abcdef");
  PLUI_TEST_STRING(chunks.GetLineText(1), "xy");
  chunks.Flush();
  PLUI_TEST_STRING(chunks.GetLineText(2), "tail");

  // beyond the limit the oldest lines go; absolute numbers keep counting
  plUiLogBuffer ring;
  ring.SetMaxLines(1000);
  plUiString sLine;
  for (std::uint32_t i = 0; i < 5000; ++i)
  {
    sLine = plUiString8::Format("line {}", i);
    ring.AddLine(sLine);
  }
  PLUI_TEST_INT(ring.GetLineCount(), 1000);
  PLUI_TEST_INT(ring.GetFirstLineNumber(), 4000);
  PLUI_TEST_STRING(ring.GetLineText(0), "line 4000");
  PLUI_TEST_STRING(ring.GetLineText(999), "line 4999");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LogLinkDetection)
{
  plUiLogLink link;

  PLUI_TEST_BOOL(plUiLogBuffer::DetectLink("C:\\src\\a.cpp(12,5): error C2065: 'x'", link));
  PLUI_TEST_STRING(link.m_sPath, "C:\\src\\a.cpp");
  PLUI_TEST_INT(link.m_uiLine, 12);
  PLUI_TEST_INT(link.m_uiColumn, 5);
  PLUI_TEST_INT(link.m_uiStart, 0);
  PLUI_TEST_INT(link.m_uiEnd, 18);

  PLUI_TEST_BOOL(plUiLogBuffer::DetectLink("  3>D:\\b.h(7): warning C4100: unused", link));
  PLUI_TEST_STRING(link.m_sPath, "D:\\b.h");
  PLUI_TEST_INT(link.m_uiLine, 7);
  PLUI_TEST_INT(link.m_uiColumn, 0);
  PLUI_TEST_INT(link.m_uiStart, 4);

  PLUI_TEST_BOOL(plUiLogBuffer::DetectLink("src/a.cpp:12:5: error: expected ';'", link));
  PLUI_TEST_STRING(link.m_sPath, "src/a.cpp");
  PLUI_TEST_INT(link.m_uiLine, 12);
  PLUI_TEST_INT(link.m_uiColumn, 5);
  PLUI_TEST_INT(link.m_uiEnd, 14);

  PLUI_TEST_BOOL(plUiLogBuffer::DetectLink("lib/x.c:9: warning: y", link));
  PLUI_TEST_STRING(link.m_sPath, "lib/x.c");
  PLUI_TEST_INT(link.m_uiLine, 9);

  PLUI_TEST_BOOL(!plUiLogBuffer::DetectLink("12:30:05: started", link));
  PLUI_TEST_BOOL(!plUiLogBuffer::DetectLink("Build succeeded.", link));
  PLUI_TEST_BOOL(!plUiLogBuffer::DetectLink("call(12): not a message", link));

  // clicking a link in the view calls back
  LogFixture f;
  f.buffer.AddLine("src/a.cpp:12:5: error: foo");
  f.buffer.AddLine("no link here");

  plUiString sPath;
  std::uint32_t uiLine = 0;
  std::uint32_t uiClicks = 0;
  f.options.m_OnLink = [&](plUiStringView sLinkPath, std::uint32_t uiLinkLine, std::uint32_t)
  {
    sPath = sLinkPath;
    uiLine = uiLinkLine;
    ++uiClicks;
  };

  f.Frame();
  f.h.MoveMouse(LogFixture::At(0, 3));
  f.Frame();
  PLUI_TEST_BOOL(f.h.Ui().GetRequestedCursor() == plUiCursor::Hand);
  f.h.Press();
  f.Frame();
  f.h.Release();
  f.Frame();
  PLUI_TEST_INT(uiClicks, 1);
  PLUI_TEST_STRING(sPath, "src/a.cpp");
  PLUI_TEST_INT(uiLine, 12);

  // past the link it is plain text
  f.h.MoveMouse(LogFixture::At(0, 20));
  f.h.Press();
  f.Frame();
  f.h.Release();
  f.Frame();
  PLUI_TEST_INT(uiClicks, 1);
  PLUI_TEST_BOOL(f.h.Ui().GetRequestedCursor() == plUiCursor::IBeam);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LogViewFollowTail)
{
  LogFixture f;
  plUiString sLine;
  for (std::uint32_t i = 0; i < 1000; ++i)
  {
    sLine = plUiString8::Format("line {}", i);
    f.buffer.AddLine(sLine);
  }

  // 1000 lines of 16 px plus 8 px padding above and below, in a 300 px view
  f.Frame();
  PLUI_TEST_BOOL(f.state.m_bFollowTail);
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), 1000.0f * 16.0f + 16.0f - 300.0f, 0.01f);

  f.buffer.AddLine("more");
  f.Frame();
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), 1001.0f * 16.0f + 16.0f - 300.0f, 0.01f);

  // scrolling up (wheel in logical px) stops following
  f.h.MoveMouse(plUiVec2(100, 100));
  f.h.Input.m_vWheel = plUiVec2(0.0f, 120.0f);
  f.Frame();
  PLUI_TEST_BOOL(!f.state.m_bFollowTail);
  const double fScroll = f.state.m_fScrollY;
  PLUI_TEST_FLOAT(static_cast<float>(fScroll), 1001.0f * 16.0f + 16.0f - 300.0f - 120.0f, 0.01f);

  f.buffer.AddLine("even more");
  f.Frame();
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), static_cast<float>(fScroll), 0.01f);

  // "Jump to end" follows again
  f.Click(plUiVec2(300, 275));
  PLUI_TEST_BOOL(f.state.m_bFollowTail);
  PLUI_TEST_FLOAT(static_cast<float>(f.state.m_fScrollY), 1002.0f * 16.0f + 16.0f - 300.0f, 0.01f);

  // scrolling back to the end by hand follows too
  f.h.Input.m_vWheel = plUiVec2(0.0f, 50.0f);
  f.Frame();
  PLUI_TEST_BOOL(!f.state.m_bFollowTail);
  f.h.Input.m_vWheel = plUiVec2(0.0f, -500.0f);
  f.Frame();
  PLUI_TEST_BOOL(f.state.m_bFollowTail);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LogViewSelectionAndFind)
{
  LogFixture f;
  f.buffer.AddLine("alpha beta");
  f.buffer.AddLine("gamma foo");
  f.buffer.AddLine("delta");
  f.buffer.AddLine("FOO end");
  f.Frame();

  // drag from line 0 to line 2 and copy
  f.h.MoveMouse(LogFixture::At(0, 6));
  f.h.Press();
  f.Frame();
  f.h.MoveMouse(LogFixture::At(2, 2));
  f.Frame();
  f.h.Release();
  f.Frame();
  f.h.Key(plUiKey::C, true);
  f.Frame();
  PLUI_TEST_STRING(f.h.Clipboard, "beta\ngamma foo\nde");

  // Shift+click extends from the anchor
  f.h.Input.m_Modifiers.m_bShift = true;
  f.Click(LogFixture::At(1, 3));
  f.h.Input.m_Modifiers = plUiModifiers();
  plUiString sSelected;
  plUiLogView::GetSelectedText(f.buffer, f.state, sSelected);
  PLUI_TEST_STRING(sSelected, "beta\ngam");

  // double-click selects a word, triple-click a line
  f.h.MoveMouse(LogFixture::At(1, 2));
  f.h.Press(plUiMouseButton::Left, 2);
  f.Frame();
  f.h.Release();
  f.Frame();
  plUiLogView::GetSelectedText(f.buffer, f.state, sSelected);
  PLUI_TEST_STRING(sSelected, "gamma");

  f.h.Press(plUiMouseButton::Left, 3);
  f.Frame();
  f.h.Release();
  f.Frame();
  plUiLogView::GetSelectedText(f.buffer, f.state, sSelected);
  PLUI_TEST_STRING(sSelected, "gamma foo");

  // Ctrl+A
  f.h.Key(plUiKey::A, true);
  f.Frame();
  plUiLogView::GetSelectedText(f.buffer, f.state, sSelected);
  PLUI_TEST_STRING(sSelected, "alpha beta\ngamma foo\ndelta\nFOO end");

  // Find walks the matches and wraps; case is ignored unless the state asks for it
  f.state.ClearSelection();
  f.state.m_SelCaret = plUiLogPosition();
  f.state.m_SelAnchor = plUiLogPosition();
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "foo"));
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiLine, 1);
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiByte, 6);
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "foo"));
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiLine, 3);
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiByte, 0);
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "foo"));
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiLine, 1);
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "foo", false));
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiLine, 3);
  PLUI_TEST_BOOL(!f.state.m_bFollowTail);
  f.state.m_bFindCaseSensitive = true;
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "FOO"));
  PLUI_TEST_INT(f.state.GetSelectionStart().m_uiLine, 3);
  PLUI_TEST_BOOL(!plUiLogView::Find(f.buffer, f.state, "Foo"));
  f.state.m_bFindCaseSensitive = false;
  PLUI_TEST_BOOL(plUiLogView::Find(f.buffer, f.state, "Foo"));
  PLUI_TEST_BOOL(!plUiLogView::Find(f.buffer, f.state, "missing"));

  // all matches are highlighted: one highlight per visible "foo" (any case), in the match colour
  plUiLogView::Find(f.buffer, f.state, "foo");
  f.Frame();
  const plUiTheme& theme = f.h.GetTheme();
  const plUiColor8 matchColor = plUiTheme::Mix(theme.m_Field, f.palette.m_Colors[(int)plUiLogColor::Warning], theme.m_bLight ? 0.28f : 0.30f);
  std::uint32_t uiMatches = 0;
  for (const plUiVertex& v : f.h.Output().m_Vertices)
  {
    if (v.m_Color == matchColor)
      ++uiMatches;
  }
  PLUI_TEST_INT(uiMatches / 4, 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LogViewDrawsOnlyVisibleLines)
{
  LogFixture f;
  for (std::uint32_t i = 0; i < 200000; ++i)
    f.buffer.AddLine("abcd");
  PLUI_TEST_INT(f.buffer.GetLineCount(), 200000);

  const plUiColor8 text = f.palette.m_Colors[(int)plUiLogColor::Default];

  // At the top, lines start at 8 + 16 i and their glyphs reach from 2 to 12 px below that: lines 0 to 18 meet the
  // 1 px inset clip of the 300 px view.
  f.state.m_bFollowTail = false;
  f.state.m_fScrollY = 0.0;
  f.Frame();
  PLUI_TEST_INT(CountGlyphQuads(f.h.Output(), text), 19 * 4);

  // Following the tail, only the last lines are drawn.
  plUiLogView::ScrollToEnd(f.state);
  f.Frame();
  const std::uint32_t uiQuads = CountGlyphQuads(f.h.Output(), text);
  PLUI_TEST_BOOL(uiQuads >= 18 * 4 && uiQuads <= 20 * 4);

  // Selecting everything and copying works on all lines.
  plUiLogView::SelectAll(f.buffer, f.state);
  plUiString sAll;
  plUiLogView::GetSelectedText(f.buffer, f.state, sAll);
  PLUI_TEST_INT(sAll.size(), 200000 * 5 - 1);
}
