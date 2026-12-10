// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiShowcase/Content/ShowcaseModel.h>
#include <UiShowcase/Content/ShowcaseSampleData.h>

// The model behind the UiShowcase Data and Text pages. The pages feed the table, the log view and the level filter
// from it, so these tests keep the sample's counts, sort orders and log colours from drifting.

using namespace ShowcaseModel;

PLUI_CREATE_SIMPLE_TEST_GROUP(ShowcaseModel);

PLUI_CREATE_SIMPLE_TEST(ShowcaseModel, Diagnostics)
{
  Diagnostic d;
  PLUI_TEST_BOOL(ParseDiagnostic(ShowcaseSampleData::kLog[30], d));
  PLUI_TEST_BOOL(d.m_bError);
  PLUI_TEST_STRING(d.m_sPath, "readings\\temperature\\east\\saltmarsh.csv");
  PLUI_TEST_INT(d.m_uiLine, 148);
  PLUI_TEST_INT(d.m_uiColumn, 31);
  PLUI_TEST_STRING(d.m_sCode, "E2065");
  PLUI_TEST_STRING(d.m_sMessage, "'air_temp': 'n/a' is not a number");

  // parentheses inside the message do not confuse the path
  PLUI_TEST_BOOL(ParseDiagnostic(ShowcaseSampleData::kLog[35], d));
  PLUI_TEST_INT(d.m_uiLine, 96);
  PLUI_TEST_STRING(d.m_sCode, "E2664");
  PLUI_TEST_BOOL(d.m_sMessage.starts_with("'gust (km/h)': 412"));

  PLUI_TEST_BOOL(ParseDiagnostic(ShowcaseSampleData::kLog[12], d));
  PLUI_TEST_BOOL(!d.m_bError);
  PLUI_TEST_STRING(d.m_sCode, "W4267");

  // a compiler warning without a column
  PLUI_TEST_BOOL(ParseDiagnostic("C:\\src\\app\\Containers/StaticArray.h(58): warning C4201: nonstandard extension used: nameless struct/union", d));
  PLUI_TEST_STRING(d.m_sPath, "C:\\src\\app\\Containers/StaticArray.h");
  PLUI_TEST_INT(d.m_uiLine, 58);
  PLUI_TEST_INT(d.m_uiColumn, 0);

  // notes, step lines and the summary are not problems
  PLUI_TEST_BOOL(!ParseDiagnostic(ShowcaseSampleData::kLog[36], d));
  PLUI_TEST_BOOL(!ParseDiagnostic(ShowcaseSampleData::kLog[29], d));
  PLUI_TEST_BOOL(!ParseDiagnostic(ShowcaseSampleData::kLog[57], d));

  std::uint32_t uiErrors = 0;
  std::uint32_t uiWarnings = 0;
  for (const char* szLine : ShowcaseSampleData::kLog)
  {
    if (ParseDiagnostic(szLine, d))
      ++(d.m_bError ? uiErrors : uiWarnings);
  }

  // the two "Failed steps" summary lines repeat the errors without a message, so they are not counted twice
  PLUI_TEST_INT(uiErrors, 2);
  PLUI_TEST_INT(uiWarnings, 3);
}

PLUI_CREATE_SIMPLE_TEST(ShowcaseModel, FilterAndSort)
{
  ActionList list;
  for (const ShowcaseSampleData::ActionRow& row : ShowcaseSampleData::kActions)
  {
    plUiString sKey;
    sKey = plUiString8::Format("demo|{}", list.GetCount());
    Action& a = list.Ensure(sKey);
    a.m_sModule = row.m_szModule;
    a.m_sKind = row.m_szKind;
    a.m_sFile = row.m_szFile;
    a.m_State = ParseStateName(row.m_szState);
    a.m_fSeconds = row.m_fSeconds;
    a.m_sAgent = row.m_szAgent;
  }

  // the sample's running counts
  const Summary s = list.Summarize();
  PLUI_TEST_INT(s.m_uiPlanned, 40);
  PLUI_TEST_INT(s.m_uiDone, 18);
  PLUI_TEST_INT(s.m_uiCached, 9);
  PLUI_TEST_INT(s.m_uiFailed, 2);
  PLUI_TEST_INT(s.m_uiRunning, 4);
  PLUI_TEST_INT(s.m_uiPending, 7);
  PLUI_TEST_INT(s.GetPercent(), 72);

  plUiArray<std::uint32_t> rows;
  BuildView(list, "", 0, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 40);
  PLUI_TEST_INT(rows[39], 39);

  // dataset or file, ignoring case
  BuildView(list, "SALTMARSH", 0, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 1);
  PLUI_TEST_INT(rows[0], 17);

  BuildView(list, "temperature", 0, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 8);

  BuildView(list, "", 1, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 4);
  BuildView(list, "", 5, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 2);
  BuildView(list, "wind", 2, -1, true, rows);
  PLUI_TEST_INT(rows.size(), 1);
  PLUI_TEST_INT(rows[0], 25);

  BuildView(list, "saltmarshz", 0, -1, true, rows);
  PLUI_TEST_BOOL(rows.empty());

  // time descending: the 7.9 s running pollen batch first, pending rows last in run order
  BuildView(list, "", 0, ColumnTime, false, rows);
  PLUI_TEST_INT(rows[0], 30);
  PLUI_TEST_INT(rows[1], 9);
  PLUI_TEST_INT(rows[33], 20);
  PLUI_TEST_INT(rows[39], 39);

  BuildView(list, "", 0, ColumnModule, true, rows);
  PLUI_TEST_STRING(list[rows[0]].m_sModule, "Humidity");
  PLUI_TEST_INT(rows[0], 36);

  // header clicks: ascending, descending, then run order
  PLUI_TEST_INT(AdvanceSortCycle(-1, true, ColumnTime, true), ColumnTime);
  PLUI_TEST_INT(AdvanceSortCycle(ColumnTime, true, ColumnTime, false), ColumnTime);
  PLUI_TEST_INT(AdvanceSortCycle(ColumnTime, false, ColumnTime, true), -1);
  PLUI_TEST_INT(AdvanceSortCycle(ColumnTime, false, ColumnModule, true), ColumnModule);
}

PLUI_CREATE_SIMPLE_TEST(ShowcaseModel, LogColours)
{
  plUiString s;

  ColorizeLogLine(ShowcaseSampleData::kLog[10], 10, s);
  PLUI_TEST_STRING(s, "\x1b[90m[ 5/40]\x1b[0m Parse    Stations  north\\harbour.csv  \x1b[36m@worker-01\x1b[0m  2.14 s");

  ColorizeLogLine(ShowcaseSampleData::kLog[29], 29, s);
  PLUI_TEST_STRING(s, "\x1b[90m[20/40]\x1b[0m Parse    Temperature  east\\saltmarsh.csv  \x1b[36m@worker-03\x1b[0m  \x1b[31mFAILED\x1b[0m  2.91 s");

  ColorizeLogLine(ShowcaseSampleData::kLog[8], 8, s);
  PLUI_TEST_STRING(s, "\x1b[90m[ 3/40]\x1b[0m Parse    Stations  batch_1.csv  \x1b[90mcache hit\x1b[0m");

  ColorizeLogLine(ShowcaseSampleData::kLog[12], 12, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[33mreadings\\"));

  ColorizeLogLine(ShowcaseSampleData::kLog[30], 30, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[31mreadings\\"));

  ColorizeLogLine(ShowcaseSampleData::kLog[52], 52, s);
  PLUI_TEST_STRING(s, "\x1b[1;31m------ Import failed: Coastal Weather ------\x1b[0m");

  ColorizeLogLine(ShowcaseSampleData::kLog[5], 5, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[1m------ Import started"));

  ColorizeLogLine(ShowcaseSampleData::kLog[57], 57, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[1;31m2 error(s)"));

  ColorizeLogLine(ShowcaseSampleData::kLog[1], 1, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[2m"));
  ColorizeLogLine(ShowcaseSampleData::kLog[14], 14, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[2m   Wrote "));
  ColorizeLogLine(ShowcaseSampleData::kLog[0], 0, s);
  PLUI_TEST_BOOL(s.starts_with("\x1b[1mSkylark Import"));
  ColorizeLogLine(ShowcaseSampleData::kLog[56], 56, s);
  PLUI_TEST_STRING(s, ShowcaseSampleData::kLog[56]);
}
