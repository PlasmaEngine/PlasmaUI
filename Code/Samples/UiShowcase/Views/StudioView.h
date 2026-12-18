// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiShowcase/Views/ShowcaseView.h>
#include <UiWidgets/UiCodeEditor.h>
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
  void ResetLayout();
  void UpdateOutput();
  bool ApplyScript();
  float Level(std::uint32_t node, float time) const;

  plUiDockSlot m_Slots[Count] = {};
  float m_fColumns = .65f, m_fRows = .54f, m_fRightRows = .54f, m_fUpper = .78f;
  float m_fInspectorScroll = 0;
  std::uint32_t m_uiDetached = plUiInvalidIndex;
  bool m_bWindowError = false;
  bool m_bPlaying = false;
  plUiNodeGraphState m_Graph;
  plUiGraphNode m_Nodes[4] = {};
  plUiVec2 m_vGraphSize = plUiVec2::MakeZero();
  plUiArray<plUiGraphLink> m_Links;
  plUiTimelineState m_Time;
  plUiKeyframe m_Keys[2][7] = {
    {{0, 8}, {1, 38}, {2.5f, 100}, {4, 66}, {5, 80}, {6.5f, 18}, {8, 8}},
    {{0, 52}, {1.5f, 8}, {3, 24}, {4, 88}, {5.5f, 42}, {7, 100}, {8, 52}}};
  plUiTimelineTrack m_Tracks[2] = {};
  struct Fixture
  {
    plUiTextEditState m_Name;
    bool m_bEnabled = true;
    float m_fGain = 100;
    plUiSpinBoxState m_GainEdit;
  };
  Fixture m_Fixtures[4];
  plUiSpinBoxState m_KeyEdit;
  plUiCodeEditorState m_Code;
  float m_fTrim[2] = {.95f, .8f};
  bool m_bValid = true;
  bool m_bDirty = true;
  float m_Samples[3][161] = {};
};
