// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiShowcase/Views/ShowcaseView.h>
#include <UiWidgets/UiCodeEditor.h>
#include <UiWidgets/UiCommandPalette.h>
#include <UiWidgets/UiDock.h>
#include <UiWidgets/UiNodeGraph.h>
#include <UiWidgets/UiTimeline.h>

class StudioView : public ShowcaseView
{
public:
  explicit StudioView(ShowcaseApp& ref_app);
  void Draw(const plUiRect& area, float fDeltaSeconds);
  void TogglePlayback() { m_bPlaying = !m_bPlaying; }

private:
  enum Panel : std::uint32_t
  {
    Patch,
    Inspector,
    Levels,
    Script,
    Cues,
    Count
  };
  void PanelBody(plUiContext& ui, std::uint32_t panel, plUiRect rect);
  void Detach(std::uint32_t panel);
#if PLUI_PLATFORM_WINDOWS
  void UpdateFloat(plUiDockWorkspace::Event event, std::uint32_t panel);
#endif
  void ResetLayout();
  void UpdateOutput();
  bool ApplyScript();
  float Level(std::uint32_t node, float time) const;
  void PickNode(plUiContext& ui, const plUiGraphDrop& drop);
  void DrawLanes(plUiContext& ui, plUiRect r, bool solo);
  void SaveKeys(std::uint32_t track, const plUiKeyframe* previous = nullptr);
  void Undo();

  plUiDockWorkspace m_Dock;
  plUiVec2 m_vOrigin = plUiVec2::MakeZero(), m_vGrab = plUiVec2::MakeZero();
  bool m_bTransient = false;
  float m_fInspectorScroll = 0;
  std::uint32_t m_uiDetached = plUiInvalidIndex;
  bool m_bWindowError = false;
  bool m_bPlaying = false;
  plUiNodeGraphState m_Graph;
  plUiArray<plUiGraphNode> m_Nodes = plUiArray<plUiGraphNode>(4);
  plUiGraphDrop m_Drop;
  plUiCommandPaletteState m_Picker;
  plUiVec2 m_vGraphSize = plUiVec2::MakeZero();
  plUiArray<plUiGraphLink> m_Links;
  plUiTimelineState m_Time;
  plUiArray<plUiKeyframe> m_Keys[2] = {
    {{0, 8}, {1, 38}, {2.5f, 100}, {4, 66}, {5, 80}, {6.5f, 18}, {8, 8}},
    {{0, 52}, {1.5f, 8}, {3, 24}, {4, 88}, {5.5f, 42}, {7, 100}, {8, 52}}};
  plUiTimelineTrack m_Tracks[4] = {};
  plUiTimelineClip m_Shots[3] = {{"01   Pier wide", 0, 2.3f}, {"02   Lead close", 2.5f, 5}, {"03   Crane rise", 5.3f, 8}};
  float m_Peaks[512] = {};
  plUiTimelineClip m_Audio[1] = {{"Simulated pulse", .25f, 7.75f, m_Peaks, 8.f / 512, .25f}};
  bool m_bTelemetry = false, m_bInline = false;
  std::uint32_t m_uiCurve = 0;
  struct Change
  {
    enum Kind
    {
      Node,
      Keys,
      Clip
    } m_Kind;
    std::uint32_t m_uiTrack = 0, m_uiItem = 0;
    plUiArray<plUiKeyframe> m_Keys = {};
    plUiTimelineClip m_Clip = {};
  };
  plUiArray<Change> m_History;
  enum Mode
  {
    Sum,
    Constant,
    Invert,
    Threshold,
    Relay
  };
  struct Fixture
  {
    plUiTextEditState m_Name;
    bool m_bEnabled = true;
    float m_fGain = 100;
    plUiSpinBoxState m_GainEdit;
    Mode m_Mode = Sum;
    char m_Detail[48] = {};
  };
  plUiArray<Fixture> m_Fixtures = plUiArray<Fixture>(4);
  plUiSpinBoxState m_KeyEdit, m_TimeEdit;
  plUiCodeEditorState m_Code;
  float m_fTrim[2] = {.95f, .8f};
  bool m_bValid = true;
  bool m_bDirty = true;
  float m_Samples[3][161] = {};
};
