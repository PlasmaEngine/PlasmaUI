// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTypes.h>
#include <UiWidgets/UiInput.h>
#include <UiWidgets/UiWidgetsDLL.h>

class plUiContext;
class plUiDrawBuilder;
struct plUiAccessNode;

/// \brief What the debug overlay shows (plUiDebugOverlay::SetFlags()).
struct plUiDebugOverlayFlags
{
  enum Enum : std::uint32_t
  {
    None = 0,
    Bounds = PLUI_BIT(0), ///< an outline around every accessibility node, coloured by role
    Ids = PLUI_BIT(1),    ///< each outline's plUiId, where it fits, and the ID line under the node panel
    Focus = PLUI_BIT(2),  ///< the node with the keyboard focus
    Hover = PLUI_BIT(3),  ///< the smallest node under the mouse
    Active = PLUI_BIT(4), ///< the node the mouse is pressing or dragging (plUiContext::GetActiveId())
    Stats = PLUI_BIT(5),  ///< the frame statistics panel

    Count = 6,
    All = PLUI_BIT(Count) - 1,
    TreeFlags = Bounds | Ids | Focus | Hover | Active ///< the flags that need the accessibility tree
  };

  /// The command line name of one flag, such as "bounds". Empty for anything but a single known flag.
  PLUI_WIDGETS_API static plUiStringView GetName(std::uint32_t uiFlag);

  /// Reads a comma separated list of names, such as "bounds,ids,stats". "all" and an empty list give All. Returns false,
  /// and out_uiFlags unchanged, when a name is unknown.
  PLUI_WIDGETS_API static bool Parse(plUiStringView sList, std::uint32_t& out_uiFlags);

  /// Looks for --debug-overlay or --debug-overlay=<list> in a program's arguments. Returns the flags it asks for, All
  /// without a list, and None when the option is missing or its list has an unknown name.
  PLUI_WIDGETS_API static std::uint32_t FromCommandLine(int argc, const char* const* argv);
};

/// \brief Frame figures for the overlay's stats panel. The host fills what it measures and leaves the rest at 0.
/// plUiApp fills all of it from plUiAppStats.
struct plUiDebugOverlayStats
{
  std::uint64_t m_uiFrame = 0; ///< frames drawn so far; the history takes one sample each time it changes
  std::uint64_t m_uiWaits = 0; ///< times the loop went to sleep
  std::uint32_t m_uiFontBakes = 0;

  float m_fBuildMs = 0.0f;      ///< begin frame + widgets + end frame
  float m_fBeginFrameMs = 0.0f;
  float m_fWidgetsMs = 0.0f;
  float m_fEndFrameMs = 0.0f;
  float m_fSubmitMs = 0.0f;
  float m_fPresentMs = 0.0f; ///< mostly waiting for the back buffer: shown apart from the CPU cost
  float m_fDeltaSeconds = 0.0f; ///< since the frame before; 0 when unknown
  float m_fMaxDeltaSeconds = 0.1f; ///< the host's clamp: a delta this long means the app was idle in between
};

/// \brief A debug overlay over the whole UI: widget bounds and IDs from the accessibility tree, the focused, hovered
/// and active widget, and a frame statistics panel. A hotkey (F12 by default) shows and hides it, Shift with the
/// hotkey collapses the stats panel, and a toggle bar at the bottom switches each part.
///
/// The host calls HandleInput() before plUiContext::BeginFrame() and Draw() after plUiContext::EndFrame(), into the
/// same builder. plUiApp does both. Drawn after EndFrame(), the overlay covers popups and tooltips, adds no
/// accessibility nodes of its own, and reads the tree the frame just published, so the boxes never lag a frame.
///
/// Only widgets that add accessibility nodes get a box: a custom-drawn canvas without one is invisible to it. The tree
/// is built only while plUiContext::IsAccessibilityEnabled(), so a host turns it on while NeedsAccessTree() is true.
class PLUI_WIDGETS_API plUiDebugOverlay
{
public:
  plUiDebugOverlay();

  /// Shows or hides the overlay. Hidden, it draws nothing and costs nothing.
  void SetVisible(bool bVisible) { m_bVisible = bVisible; }
  bool IsVisible() const { return m_bVisible; }

  /// What the overlay shows while it is visible (plUiDebugOverlayFlags bits). All by default.
  void SetFlags(std::uint32_t uiFlags) { m_uiFlags = uiFlags & plUiDebugOverlayFlags::All; }
  std::uint32_t GetFlags() const { return m_uiFlags; }
  bool HasFlag(std::uint32_t uiFlag) const { return (m_uiFlags & uiFlag) != 0; }

  /// The key that shows and hides the overlay; with Shift it collapses or expands the stats panel. plUiKey::None turns
  /// the hotkey off, so only code shows the overlay. F12 by default.
  void SetHotkey(plUiKey key) { m_Hotkey = key; }
  plUiKey GetHotkey() const { return m_Hotkey; }

  /// Whether the stats panel is one line instead of the full panel.
  void SetStatsCollapsed(bool bCollapsed) { m_bStatsCollapsed = bCollapsed; }
  bool IsStatsCollapsed() const { return m_bStatsCollapsed; }

  /// Keeps the panels inside rect (logical px) in the next Draw(), for example clear of an app's title and status
  /// bars. Call it every frame, from the frame callback: Draw() goes back to the whole window afterwards. The outlines
  /// still cover the whole window.
  void SetPanelArea(const plUiRect& rect)
  {
    m_PanelArea = rect;
    m_bHasPanelArea = true;
  }

  /// Whether the overlay needs the accessibility tree: it is visible and shows bounds, IDs, focus, hover or active.
  bool NeedsAccessTree() const { return m_bVisible && (m_uiFlags & plUiDebugOverlayFlags::TreeFlags) != 0; }

  /// Call before plUiContext::BeginFrame() with the frame's input. Takes the hotkey's presses out of ref_input, and
  /// while the overlay is visible handles clicks on its toggle bar and stats panel: the mouse over those panels is
  /// taken out of ref_input too, so the widgets under them see neither the hover nor the click. Returns whether
  /// anything the overlay shows changed.
  bool HandleInput(plUiInputState& ref_input);

  /// Call after plUiContext::EndFrame(), with the builder the frame drew into. client is the window in logical px.
  /// Does nothing while hidden. The draw counts in the stats panel are the frame's, without the overlay's own.
  void Draw(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& client, const plUiDebugOverlayStats& stats);

  // --- What the last Draw() laid out, for tests ---

  /// The toggle bar, the stats panel and the node panel; empty when not drawn.
  const plUiRect& GetToggleBarRect() const { return m_ToggleBarRect; }
  const plUiRect& GetStatsRect() const { return m_StatsRect; }
  const plUiRect& GetNodePanelRect() const { return m_NodePanelRect; }

  /// The toggle bar's chip for one flag; empty when not drawn.
  plUiRect GetChipRect(std::uint32_t uiFlag) const;

  /// The nodes the last Draw() highlighted, as indices into the published access frame, or plUiInvalidIndex.
  std::uint32_t GetHoveredNodeIndex() const { return m_uiHoveredNode; }
  std::uint32_t GetFocusedNodeIndex() const { return m_uiFocusedNode; }
  std::uint32_t GetActiveNodeIndex() const { return m_uiActiveNode; }

  /// How many ID labels the last Draw() placed.
  std::uint32_t GetLabelCount() const { return m_uiLabelCount; }

  /// The last frame-time samples (build + submit ms), oldest first.
  static constexpr std::uint32_t kHistorySize = 64;
  std::uint32_t GetHistoryCount() const { return m_uiHistoryCount; }
  float GetHistorySample(std::uint32_t uiIndex) const;

private:
  void DrawNodes(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& client);
  void DrawNodePanel(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area, float fBottom, float fMaxWidth);
  void DrawStats(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area, const plUiDebugOverlayStats& stats);
  float DrawToggleBar(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area);
  void AddSample(const plUiDebugOverlayStats& stats);

  bool m_bVisible = false;
  bool m_bStatsCollapsed = false;
  bool m_bHasPanelArea = false;
  bool m_bMouseCaptured = false; ///< a press on a panel: the mouse stays the overlay's until every button is up
  std::uint32_t m_uiFlags = plUiDebugOverlayFlags::All;
  plUiKey m_Hotkey = plUiKey::F12;
  plUiRect m_PanelArea;

  // Laid out by the last Draw(); HandleInput() hit-tests them.
  plUiRect m_ToggleBarRect;
  plUiRect m_StatsRect;
  plUiRect m_StatsToggleRect; ///< the part of the stats panel that collapses or expands it
  plUiRect m_NodePanelRect;
  plUiRect m_ChipRects[plUiDebugOverlayFlags::Count];

  std::uint32_t m_uiHoveredNode = plUiInvalidIndex;
  std::uint32_t m_uiFocusedNode = plUiInvalidIndex;
  std::uint32_t m_uiActiveNode = plUiInvalidIndex;
  std::uint32_t m_uiLabelCount = 0;

  float m_History[kHistorySize] = {};
  std::uint32_t m_uiHistoryCount = 0;
  std::uint32_t m_uiHistoryNext = 0;
  std::uint64_t m_uiLastSampledFrame = 0;
  std::uint32_t m_uiAppVertices = 0;
  std::uint32_t m_uiAppBatches = 0;
};
