// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once
#include <UiWidgets/UiContext.h>

/// One output and/or one input socket. Multiple sources can feed the same input.
struct plUiGraphNode
{
  plUiVec2 m_vPosition;
  plUiStringView m_sTitle;
  plUiStringView m_sDetail;
  plUiColor8 m_Color;
  bool m_bInput = true;
  bool m_bOutput = true;
};

struct plUiGraphLink
{
  std::uint32_t m_uiSource;
  std::uint32_t m_uiTarget;
};

struct plUiNodeGraphState
{
  plUiCanvasState m_Canvas;
  std::uint32_t m_uiSelected = plUiInvalidIndex;
  std::uint32_t m_uiConnecting = plUiInvalidIndex;
};

struct plUiNodeGraphResult
{
  bool m_bMoved = false;
  bool m_bLinksChanged = false;
};

/// Indices refer to the caller's stable node order. Drag an output to an input to toggle a link.
class PLUI_WIDGETS_API plUiNodeGraph
{
public:
  static plUiNodeGraphResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiNodeGraphState& ref_state,
    plUiSpan<plUiGraphNode> nodes, plUiArray<plUiGraphLink>& ref_links, plUiVec2 vNodeSize = {148, 60});
};
