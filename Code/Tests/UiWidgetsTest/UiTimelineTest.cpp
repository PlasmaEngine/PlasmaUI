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
    { plUiChart::Draw(ui, 34, {0, 0, 464, 100}, cursor, series); });
  for (const auto& v : h.Output().m_Vertices)
  {
    // The fill used by a single sparkline would cover the other stroke.
    for (const auto& s : series)
      PLUI_TEST_BOOL(v.m_Color != plUiTheme::Mix(h.GetTheme().m_Surface, s.m_Color, .2f));
  }
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CurveAndClips)
{
  plUiWidgetsTestHarness h;
  plUiKeyframe keys[] = {{0, 0}, {3, 50}, {6, 20}};
  plUiTimelineClip shots[] = {{"A", 0, 2}, {"B", 3, 4}, {"C", 5, 7}};
  plUiTimelineTrack tracks[] = {{"Cue", h.GetTheme().m_Accent, keys, plUiLane::Curve, {}, 0, 100}, {"Cuts", h.GetTheme().m_Text, {}, plUiLane::Clips, shots}};
  plUiTimelineState s;
  s.m_fZoom = 2;
  s.m_fStart = 1;
  plUiTimelineResult result;
  auto draw = [&](plUiContext& ui)
  { result = plUiTimeline::Draw(ui, 10, {0, 0, 528, 195}, s, tracks, 8, .05f); };
  auto press = [&](float x, float y)
  {h.MoveMouse({x,y});h.Press();h.Frame(draw); };
  auto move = [&](float x, float y)
  {h.MoveMouse({x,y});h.Frame(draw);PLUI_TEST_BOOL(!result.m_bCommitted); };
  auto release = [&]()
  {h.Release();h.Frame(draw); };
  press(308, 81);
  move(358, 61);
  PLUI_TEST_BOOL(keys[1].m_fTime == 3.5f && keys[1].m_fValue == 70 && tracks[0].Evaluate(1.75f) == 35);
  h.Key(plUiKey::Escape);
  h.Frame(draw);
  release();
  PLUI_TEST_BOOL(keys[1].m_fTime == 3 && keys[1].m_fValue == 50 && !result.m_bCommitted);
  press(308, 81);
  move(358, 61);
  release();
  PLUI_TEST_BOOL(result.m_bCommitted && result.m_PreviousKey.m_fTime == 3);
  keys[1] = result.m_PreviousKey;
  press(358, 160);
  move(580, 160);
  release();
  PLUI_TEST_BOOL(shots[1].m_fStart == 4 && shots[1].m_fEnd == 5 && result.m_bCommitted);
  shots[1] = result.m_PreviousClip;
  press(310, 160);
  move(110, 160);
  release();
  PLUI_TEST_BOOL(shots[1].m_fStart == 2 && shots[1].m_fEnd == 4 && result.m_bCommitted);
  shots[1] = result.m_PreviousClip;
  press(405, 160);
  move(612, 160);
  h.Input.m_bPointerCancelled = true;
  release();
  PLUI_TEST_BOOL(shots[1].m_fStart == 3 && shots[1].m_fEnd == 4 && !result.m_bCommitted);
  h.MoveMouse({308, 81});
  h.Press(plUiMouseButton::Middle);
  h.Frame(draw);
  move(208, 81);
  h.Release(plUiMouseButton::Middle);
  h.Frame(draw);
  PLUI_TEST_BOOL(s.m_fStart == 2 && keys[1].m_fTime == 3);

  // A zoom about the key keeps its screen x. Navigation and nudges reuse that selection.
  h.MoveMouse({208, 81});
  h.Input.m_vWheel.y = 40;
  h.Frame(draw);
  PLUI_TEST_BOOL(result.m_bViewChanged && s.m_fZoom == 2.5f);
  h.Click({208, 81}, draw);
  PLUI_TEST_INT(s.m_uiKey, 1);
  h.Key(plUiKey::Up);
  h.Frame(draw);
  PLUI_TEST_BOOL(keys[1].m_fValue == 51 && result.m_bCommitted && result.m_PreviousKey.m_fValue == 50);
  h.Key(plUiKey::PageDown);
  h.Frame(draw);
  PLUI_TEST_BOOL(s.m_uiKey == 2 && !result.m_bCommitted);
  h.Key(plUiKey::Delete);
  h.Frame(draw);
  PLUI_TEST_BOOL(result.m_bDeleteKey && keys[2].m_fTime == 6);

  // The first visible peak follows the source when trimmed and stays put when the block moves.
  float peaks[8] = {};
  plUiTimelineClip audio[] = {{"Drums", 1, 5, peaks, 1, 1}};
  tracks[1].m_Lane = plUiLane::Waveform;
  tracks[1].m_Clips = audio;
  s.m_fStart = 0;
  s.m_fZoom = 1;
  press(160, 160);
  move(210, 160);
  release();
  PLUI_TEST_BOOL(audio[0].m_fSourceOffset == 2 && audio[0].m_fStart == 2 && result.m_bCommitted);
  press(260, 160);
  move(310, 160);
  release();
  PLUI_TEST_BOOL(audio[0].m_fSourceOffset == 2 && audio[0].m_fStart == 3 && audio[0].m_fEnd == 6);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, BezierTangentGestures)
{
  plUiWidgetsTestHarness h;
  plUiKeyframe keys[] = {{0, 20}, {3, 50}, {6, 80}};
  plUiTimelineTrack tracks[] = {{"Cue", h.GetTheme().m_Accent, keys, plUiLane::Curve, {}, 0, 100, true}};
  auto& lane = tracks[0];
  plUiTimelineState s;
  s.m_fStart = 1;
  s.m_fZoom = 2;
  s.m_uiTrack = 0;
  s.m_uiKey = 1;
  plUiTimelineResult result;
  auto draw = [&](plUiContext& ui)
  { result = plUiTimeline::Draw(ui, 101, {0, 0, 528, 138}, s, tracks, 8, .05f); };
  auto drag = [&](plUiVec2 start, plUiVec2 end, bool cancel)
  {
    h.MoveMouse(start);
    h.Press();
    h.Frame(draw);
    h.MoveMouse(end);
    h.Frame(draw);
    PLUI_TEST_BOOL(!result.m_bCommitted);
    if (cancel)
      h.Key(plUiKey::Escape);
    h.Release();
    h.Frame(draw);
    PLUI_TEST_BOOL(result.m_bCommitted != cancel);
  };
  const auto original = keys[1];
  const auto left = lane.Evaluate(2);
  const auto right = lane.Evaluate(4);
  drag({408, 81}, {441, 45}, false);
  PLUI_TEST_BOOL(s.m_iTangent == 1 && result.m_PreviousKey == original);
  PLUI_TEST_BOOL(keys[1].m_fTime == 3 && keys[1].m_fValue == 50);
  PLUI_TEST_BOOL(lane.Evaluate(4) > right && lane.Evaluate(2) == left);
  keys[1] = result.m_PreviousKey;
  keys[1].m_bSmooth = true;
  drag({208, 81}, {185, 109}, false);
  PLUI_TEST_BOOL(s.m_iTangent == -1 && lane.Evaluate(4) > right && lane.Evaluate(2) < left);
  const auto incoming = lane.Control(1, -1), outgoing = lane.Control(1, 1);
  PLUI_TEST_FLOAT((incoming.y - 50) / (incoming.x - 3), (outgoing.y - 50) / (outgoing.x - 3), .001f);
  const auto linked = keys[1];
  drag({185, 109}, {800, -200}, true);
  PLUI_TEST_BOOL(keys[1] == linked);
  drag({185, 109}, {800, -200}, false);
  PLUI_TEST_BOOL(lane.Control(1, -1).x < 3 && lane.Control(1, 1).x > 3);
  for (int n = 0; n <= 600; ++n)
  {
    float value = lane.Evaluate(n * .01f);
    PLUI_TEST_BOOL(value >= 0 && value <= 100);
  }
  PLUI_TEST_BOOL(lane.Evaluate(3) == 50);
}
