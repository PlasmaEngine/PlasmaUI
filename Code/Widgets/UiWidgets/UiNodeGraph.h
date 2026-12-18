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
  std::uint32_t m_uiInputType = 0, m_uiOutputType = 0; ///< Zero accepts any type.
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
  bool m_bFromOutput = true;
};

/// A completed wire gesture on unoccupied canvas. The host owns any picker and creation transaction.
struct plUiGraphDrop
{
  std::uint32_t m_uiNode = plUiInvalidIndex;
  bool m_bFromOutput = true;
  std::uint32_t m_uiType = 0;
  plUiVec2 m_vCanvas = plUiVec2::MakeZero(), m_vScreen = plUiVec2::MakeZero();
};

struct plUiNodeGraphResult
{
  bool m_bMoved = false;
  bool m_bLinksChanged = false;
  plUiGraphDrop m_Drop;
};

/// Indices refer to the caller's stable node order. Drag an output to an input to toggle a link.
class PLUI_WIDGETS_API plUiNodeGraph
{
public:
  static plUiNodeGraphResult Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiNodeGraphState& ref_state,
    plUiSpan<plUiGraphNode> nodes, plUiArray<plUiGraphLink>& ref_links, plUiVec2 vNodeSize = {148, 60});
};
