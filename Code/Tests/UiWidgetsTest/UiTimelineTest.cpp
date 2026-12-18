// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiTimeline.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>
#include <UiWidgetsTest/UiWidgetsTestPCH.h>

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TimelineAndChart)
{
  plUiWidgetsTestHarness h;
  plUiKeyframe keys[] = {{0, 0}, {2, 100}, {6, 20}};
  plUiTimelineTrack tracks[] = {{"Key", h.GetTheme().m_Accent, keys}};
  PLUI_TEST_BOOL(tracks[0].Evaluate(1) == 50 && tracks[0].Evaluate(8) == 20);
  plUiTimelineState s;
  auto draw = [&](plUiContext& ui)
  { plUiTimeline::Draw(ui, 10, {0, 0, 528, 80}, s, tracks, 8, .5f); };
  h.Click({308, 10}, draw);
  PLUI_TEST_BOOL(s.m_fTime == 4);
  h.MoveMouse({208, 52});
  h.Press();
  h.Frame(draw);
  h.MoveMouse({352, 52});
  h.Frame(draw);
  PLUI_TEST_BOOL(keys[1].m_fTime == 5 && s.m_uiKey == 1);
  h.MoveMouse({590, 52});
  h.Frame(draw);
  PLUI_TEST_BOOL(keys[1].m_fTime <= 6);
  h.Release();
  h.Frame(draw);
  float cursor = 0;
  float values[] = {1, 0, 1};
  plUiChartSeries series[] = {{"Power", h.GetTheme().m_Accent, values}};
  h.Click({252, 55}, [&](plUiContext& ui)
    { plUiChart::Draw(ui, 11, {0, 0, 464, 100}, cursor, series); });
  PLUI_TEST_BOOL(cursor == .5f);
}
