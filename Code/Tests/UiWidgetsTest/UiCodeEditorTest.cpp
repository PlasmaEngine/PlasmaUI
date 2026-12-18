// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiCodeEditor.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>
#include <UiWidgetsTest/UiWidgetsTestPCH.h>

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CodeEditorMultiline)
{
  plUiWidgetsTestHarness h;
  plUiCodeEditorState s;
  auto draw = [&](plUiContext& ui)
  { plUiCodeEditor::Draw(ui, 19, {0, 0, 400, 100}, s); };
  h.Click({50, 12}, draw);
  h.Type("float a = 2;");
  h.Frame(draw);
  h.Key(plUiKey::Enter);
  h.Type("// line");
  h.Frame(draw);
  PLUI_TEST_STRING(s.m_Edit.m_sText, "float a = 2;\n// line");
  h.Key(plUiKey::Home);
  h.Key(plUiKey::Up);
  h.Frame(draw);
  PLUI_TEST_INT(s.m_Edit.m_uiCaret, 0);
  h.Clipboard = "x\r\ny";
  h.Key(plUiKey::A, true);
  h.Key(plUiKey::V, true);
  h.Frame(draw);
  PLUI_TEST_STRING(s.m_Edit.m_sText, "x\ny");
  h.Key(plUiKey::Z, true);
  h.Frame(draw);
  PLUI_TEST_STRING(s.m_Edit.m_sText, "float a = 2;\n// line");
}
