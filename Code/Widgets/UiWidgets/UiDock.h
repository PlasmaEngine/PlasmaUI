// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once
#include <UiWidgets/UiContext.h>

/// Arrange slots with Splitter or the application's layout. Each slot holds one stable panel index.
struct plUiDockSlot
{
  plUiRect m_Rect;
  std::uint32_t m_uiPanel;
};

struct plUiDockResult
{
  bool m_bReordered = false;
  bool m_bReturn = false;
  std::uint32_t m_uiTearOff = plUiInvalidIndex;
};

/// Widget code only reports tear-off requests. Set uiDetached once the host has opened a window.
class PLUI_WIDGETS_API plUiDock
{
public:
  static constexpr float kHeaderHeight = 32;
  static plUiRect Body(const plUiDockSlot& slot);
  static plUiDockResult Draw(plUiContext& ref_ui, plUiId id, plUiSpan<plUiDockSlot> slots, plUiSpan<const plUiStringView> titles,
    bool bCanDetach = false, std::uint32_t uiDetached = plUiInvalidIndex);
};

enum class plUiDockZone
{
  Float,
  Tab,
  Left,
  Right,
  Top,
  Bottom
};

/// Split tree with stable panel IDs. A gesture leaves the tree untouched until release.
/// Draw headers before panel contents and Preview afterwards. Feed detached title drags
/// through Track using pointer coordinates in the main workspace.
class PLUI_WIDGETS_API plUiDockWorkspace
{
public:
  using Index = std::uint32_t;
  struct Pane
  {
    plUiSmallArray<Index, 4> m_Tabs;
    Index m_uiActive = plUiInvalidIndex;
    Index m_uiFirst = plUiInvalidIndex, m_uiSecond = plUiInvalidIndex;
    bool m_bVertical = false;
    float m_fRatio = .5f, m_fHome = .5f;
    plUiRect m_Rect = {0, 0, 0, 0};
  };
  enum class Event
  {
    None,
    Started,
    Moving,
    Cancelled,
    Docked,
    Floated
  };
  Index Panel(Index panel);
  Index Split(Index first, Index second, bool vertical, float ratio = .5f);
  void Layout(plUiContext& ui, plUiId id, plUiRect rect);
  plUiDockResult Headers(plUiContext& ui, plUiSpan<const plUiStringView> names, bool native, Index detached);
  Event Track(plUiContext& ui, plUiId id, plUiVec2 pointer, bool floating);
  void Begin(Index panel, plUiVec2 pointer, bool floating);
  void Preview(plUiContext& ui, plUiSpan<const plUiStringView> names, bool native) const;
  plUiSpan<const Pane> Panes() const { return m_Panes; }
  Index Dragged() const { return m_uiDragged; }
  bool IsMoving() const { return m_bMoving; }
  bool FromTool() const { return m_bFloating; }
  plUiDockZone GetZone() const { return m_Zone; }
  void Cancel();

private:
  Index Allocate();
  Index Find(Index panel) const;
  void Place();
  void Arrange(plUiContext* ui, Index index, plUiRect rect);
  plUiArray<Pane> m_Panes;
  Index m_uiRoot = plUiInvalidIndex, m_uiDragged = plUiInvalidIndex, m_uiTarget = plUiInvalidIndex;
  plUiVec2 m_vPress = plUiVec2::MakeZero(), m_vPoint = plUiVec2::MakeZero();
  bool m_bMoving = false, m_bFloating = false;
  float m_fGap = 6;
  plUiDockZone m_Zone = plUiDockZone::Float;
};
