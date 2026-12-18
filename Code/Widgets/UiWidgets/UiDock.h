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
