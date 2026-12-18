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
  h.Key(plUiKey::End);
  h.Frame(draw);
  PLUI_TEST_BOOL(s.m_fTime == 8);
  h.MoveMouse({208, 52});
  h.Press();
  h.Frame(draw);
  h.MoveMouse({352, 52});
  h.Frame(draw);
  PLUI_TEST_BOOL(keys[1].m_fTime == 5 && s.m_uiKey == 1);
  h.MoveMouse({590, 52});
  h.Frame(draw);
  PLUI_TEST_BOOL(keys[1].m_fTime == 5.5f);
  h.Release();
  h.Frame(draw);
  float cursor = 0;
  float values[] = {1, 0, 1};
  plUiChartSeries series[] = {{"Power", h.GetTheme().m_Accent, values}};
  h.Click({252, 55}, [&](plUiContext& ui)
    { plUiChart::Draw(ui, 11, {0, 0, 464, 100}, cursor, series); });
  PLUI_TEST_BOOL(cursor == .5f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, MultiSeriesPlot)
{
  plUiWidgetsTestHarness h;
  const float rising[] = {0, 1};
  const float falling[] = {1, .5f, 0};
  const plUiChartSeries series[] = {{"A", h.GetTheme().m_Warning, rising}, {"B", h.GetTheme().m_Success, falling}, {"Empty", {}, {}}};
  float cursor = 1;
  h.Frame([&](plUiContext& ui)
  {
    plUiChart::Draw(ui, 34, {0, 0, 464, 100}, cursor, series);
  });
  for (const auto& v : h.Output().m_Vertices)
  {
    // The fill used by a single sparkline would cover the other stroke.
    for (const auto& s : series)
      PLUI_TEST_BOOL(v.m_Color != plUiTheme::Mix(h.GetTheme().m_Surface, s.m_Color, .2f));
  }
}
