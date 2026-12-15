// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiDebugOverlay.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// The debug overlay: flag parsing, the hotkey, clicks on its panels, and what it draws after EndFrame().

namespace
{
  constexpr plUiStringView kItems[] = {"Speakers", "Headphones", "HDMI"};

  /// Every index is drawn by exactly one batch: the batches' ranges cover the index buffer without overlapping.
  bool BatchesCoverIndices(const plUiDrawOutput& output)
  {
    plUiArray<std::uint8_t> used;
    used.resize(output.m_Indices.size(), 0);
    for (const plUiDrawBatch& b : output.m_Batches)
    {
      if (b.m_uiFirstIndex + b.m_uiIndexCount > output.m_Indices.size())
        return false;
      for (std::uint32_t i = b.m_uiFirstIndex; i < b.m_uiFirstIndex + b.m_uiIndexCount; ++i)
      {
        if (used[i]++ != 0)
          return false;
      }
    }
    for (std::uint8_t u : used)
    {
      if (u != 1)
        return false;
    }
    return true;
  }

  plUiVec2 Center(const plUiRect& r)
  {
    return plUiVec2(r.x + r.width * 0.5f, r.y + r.height * 0.5f);
  }

  /// A small settings page: two buttons, a slider and a dropdown.
  struct OverlayTestPage
  {
    float m_fVolume = 40.0f;
    std::uint32_t m_uiDevice = 0;

    void operator()(plUiContext& c)
    {
      c.Button(c.GetId("apply"), plUiRect(20, 20, 120, 32), "Apply");
      c.Button(c.GetId("reset"), plUiRect(160, 20, 120, 32), "Reset");
      c.Slider(c.GetId("volume"), plUiRect(20, 80, 260, 44), "Volume", m_fVolume, 0.0f, 100.0f, "%");
      c.Dropdown(c.GetId("device"), plUiRect(20, 140, 260, 30), kItems, m_uiDevice);
    }
  };

  void DrawOverlay(plUiWidgetsTestHarness& ref_h, plUiDebugOverlay& ref_overlay, const plUiDebugOverlayStats& stats = {})
  {
    ref_overlay.Draw(ref_h.Ui(), ref_h.Builder(), plUiRect(0.0f, 0.0f, 800.0f, 600.0f), stats);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayFlags)
{
  std::uint32_t uiFlags = 0;
  PLUI_TEST_BOOL(plUiDebugOverlayFlags::Parse("bounds, IDS,stats", uiFlags));
  PLUI_TEST_INT(uiFlags, plUiDebugOverlayFlags::Bounds | plUiDebugOverlayFlags::Ids | plUiDebugOverlayFlags::Stats);
  PLUI_TEST_BOOL(plUiDebugOverlayFlags::Parse("", uiFlags));
  PLUI_TEST_INT(uiFlags, plUiDebugOverlayFlags::All);
  PLUI_TEST_BOOL(plUiDebugOverlayFlags::Parse("all", uiFlags));
  PLUI_TEST_INT(uiFlags, plUiDebugOverlayFlags::All);

  // An unknown name fails and leaves the flags alone.
  uiFlags = plUiDebugOverlayFlags::Hover;
  PLUI_TEST_BOOL(!plUiDebugOverlayFlags::Parse("bounds,hitclips", uiFlags));
  PLUI_TEST_INT(uiFlags, plUiDebugOverlayFlags::Hover);

  PLUI_TEST_STRING(plUiDebugOverlayFlags::GetName(plUiDebugOverlayFlags::Active), "active");
  PLUI_TEST_STRING(plUiDebugOverlayFlags::GetName(plUiDebugOverlayFlags::Bounds | plUiDebugOverlayFlags::Ids), "");

  const char* argvNone[] = {"app", "--tab", "3"};
  const char* argvAll[] = {"app", "--debug-overlay"};
  const char* argvList[] = {"app", "--light", "--debug-overlay=focus,stats"};
  const char* argvBad[] = {"app", "--debug-overlay=nope"};
  const char* argvOther[] = {"app", "--debug-overlayish"};
  PLUI_TEST_INT(plUiDebugOverlayFlags::FromCommandLine(3, argvNone), plUiDebugOverlayFlags::None);
  PLUI_TEST_INT(plUiDebugOverlayFlags::FromCommandLine(2, argvAll), plUiDebugOverlayFlags::All);
  PLUI_TEST_INT(plUiDebugOverlayFlags::FromCommandLine(3, argvList), plUiDebugOverlayFlags::Focus | plUiDebugOverlayFlags::Stats);
  PLUI_TEST_INT(plUiDebugOverlayFlags::FromCommandLine(2, argvBad), plUiDebugOverlayFlags::None);
  PLUI_TEST_INT(plUiDebugOverlayFlags::FromCommandLine(2, argvOther), plUiDebugOverlayFlags::None);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayHotkey)
{
  plUiDebugOverlay overlay;
  PLUI_TEST_BOOL(!overlay.IsVisible());
  PLUI_TEST_BOOL(!overlay.NeedsAccessTree());

  // F12 shows the overlay, and the widgets never see the key.
  plUiInputState input;
  input.m_KeyEvents.push_back({plUiKey::F12, {}, false});
  input.m_KeyEvents.push_back({plUiKey::A, {}, false});
  PLUI_TEST_BOOL(overlay.HandleInput(input));
  PLUI_TEST_BOOL(overlay.IsVisible());
  PLUI_TEST_BOOL(overlay.NeedsAccessTree());
  PLUI_TEST_INT(input.m_KeyEvents.size(), 1);
  PLUI_TEST_BOOL(input.m_KeyEvents[0].m_Key == plUiKey::A);

  // An auto-repeat is swallowed but changes nothing; Ctrl+F12 belongs to the app.
  input = {};
  input.m_KeyEvents.push_back({plUiKey::F12, {}, true});
  input.m_KeyEvents.push_back({plUiKey::F12, plUiModifiers::Ctrl(), false});
  PLUI_TEST_BOOL(!overlay.HandleInput(input));
  PLUI_TEST_BOOL(overlay.IsVisible());
  PLUI_TEST_INT(input.m_KeyEvents.size(), 1);
  PLUI_TEST_BOOL(input.m_KeyEvents[0].m_Modifiers.m_bCtrl);

  // Shift+F12 collapses and expands the stats panel; F12 hides the overlay.
  input = {};
  input.m_KeyEvents.push_back({plUiKey::F12, plUiModifiers::Shift(), false});
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(overlay.IsStatsCollapsed());
  input = {};
  input.m_KeyEvents.push_back({plUiKey::F12, {}, false});
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(!overlay.IsVisible());

  // Only the stats need no tree.
  overlay.SetVisible(true);
  overlay.SetFlags(plUiDebugOverlayFlags::Stats);
  PLUI_TEST_BOOL(!overlay.NeedsAccessTree());

  // Without a hotkey, F12 reaches the app.
  overlay.SetHotkey(plUiKey::None);
  input = {};
  input.m_KeyEvents.push_back({plUiKey::F12, {}, false});
  PLUI_TEST_BOOL(!overlay.HandleInput(input));
  PLUI_TEST_INT(input.m_KeyEvents.size(), 1);
  PLUI_TEST_BOOL(overlay.IsVisible());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayDraw)
{
  plUiWidgetsTestHarness h(800.0f, 600.0f);
  h.Ui().SetAccessibilityEnabled(true);
  OverlayTestPage page;

  plUiDebugOverlay overlay;
  overlay.SetVisible(true);

  // Hidden or not, the overlay adds nothing to the tree. Hidden, it draws nothing.
  h.MoveMouse(plUiVec2(80.0f, 36.0f));
  h.Frame(page);
  const std::uint32_t uiNodes = h.Ui().GetAccessTree().GetPublished().GetCount();
  const std::uint32_t uiVertices = static_cast<std::uint32_t>(h.Output().m_Vertices.size());
  overlay.SetVisible(false);
  DrawOverlay(h, overlay);
  PLUI_TEST_INT(h.Output().m_Vertices.size(), uiVertices);
  PLUI_TEST_BOOL(overlay.GetToggleBarRect().width == 0.0f);
  overlay.SetVisible(true);

  // The hovered node is the button under the mouse, from the tree this frame published.
  plUiDebugOverlayStats stats;
  stats.m_uiFrame = 1;
  stats.m_fBuildMs = 1.5f;
  stats.m_fSubmitMs = 0.5f;
  DrawOverlay(h, overlay, stats);
  const plUiAccessFrame& frame = h.Ui().GetAccessTree().GetPublished();
  PLUI_TEST_INT(frame.GetCount(), uiNodes);
  PLUI_TEST_BOOL(overlay.GetHoveredNodeIndex() != plUiInvalidIndex);
  PLUI_TEST_INT(frame.GetNode(overlay.GetHoveredNodeIndex()).m_Id, h.Ui().GetId("apply"));
  PLUI_TEST_BOOL(h.Output().m_Vertices.size() > uiVertices);
  PLUI_TEST_BOOL(overlay.GetLabelCount() >= 3);
  PLUI_TEST_BOOL(BatchesCoverIndices(h.Output()));

  // The panels: the toggle bar bottom right, the node panel bottom left, the stats top right.
  const plUiRect bar = overlay.GetToggleBarRect();
  const plUiRect nodes = overlay.GetNodePanelRect();
  const plUiRect statsRect = overlay.GetStatsRect();
  PLUI_TEST_FLOAT(bar.Right(), 784.0f, 0.01f);
  PLUI_TEST_FLOAT(bar.Bottom(), 584.0f, 0.01f);
  PLUI_TEST_FLOAT(nodes.x, 16.0f, 0.01f);
  PLUI_TEST_BOOL(nodes.Bottom() <= bar.y || nodes.Right() <= bar.x);
  PLUI_TEST_FLOAT(statsRect.Right(), 784.0f, 0.01f);
  PLUI_TEST_BOOL(statsRect.y < 30.0f);
  PLUI_TEST_INT(overlay.GetHistoryCount(), 1);
  PLUI_TEST_FLOAT(overlay.GetHistorySample(0), 2.0f, 0.001f);

  // A panel area keeps the panels inside it for one Draw().
  h.Frame(page);
  overlay.SetPanelArea(plUiRect(0.0f, 48.0f, 800.0f, 500.0f));
  DrawOverlay(h, overlay, stats);
  PLUI_TEST_FLOAT(overlay.GetToggleBarRect().Bottom(), 532.0f, 0.01f);
  PLUI_TEST_FLOAT(overlay.GetStatsRect().y, 60.0f, 0.01f);
  PLUI_TEST_INT(overlay.GetHistoryCount(), 1); // the same frame number: no new sample
  h.Frame(page);
  DrawOverlay(h, overlay, stats);
  PLUI_TEST_FLOAT(overlay.GetToggleBarRect().Bottom(), 584.0f, 0.01f);

  // Pressing the slider makes it the active node.
  h.MoveMouse(plUiVec2(150.0f, 110.0f));
  h.Press();
  h.Frame(page);
  DrawOverlay(h, overlay);
  PLUI_TEST_BOOL(overlay.GetActiveNodeIndex() != plUiInvalidIndex);
  PLUI_TEST_INT(h.Ui().GetAccessTree().GetPublished().GetNode(overlay.GetActiveNodeIndex()).m_Id, h.Ui().GetActiveId());
  h.Release();
  h.Frame(page);

  // With flags off, nothing is highlighted and no label is placed.
  overlay.SetFlags(plUiDebugOverlayFlags::Stats);
  h.Frame(page);
  DrawOverlay(h, overlay);
  PLUI_TEST_INT(overlay.GetHoveredNodeIndex(), plUiInvalidIndex);
  PLUI_TEST_INT(overlay.GetLabelCount(), 0);
  PLUI_TEST_BOOL(overlay.GetNodePanelRect().width == 0.0f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayOverPopups)
{
  // EndFrame() moves an open popup's batches after everything else, so the last batch can be the popup card's, whose
  // indices lie earlier in the buffer. The overlay's outlines use the same texture and clip as that card: they must
  // start a new batch rather than extend the card's over other indices.
  plUiWidgetsTestHarness h(800.0f, 600.0f);
  h.Ui().SetAccessibilityEnabled(true);
  bool bOpen = false;
  auto page = [&](plUiContext& c)
  {
    c.Button(c.GetId("apply"), plUiRect(20, 20, 120, 32), "Apply");
    const plUiId popupId = c.GetId("card");
    if (!bOpen)
    {
      c.OpenPopup(popupId);
      bOpen = true;
    }
    if (c.BeginPopup(popupId, plUiRect(200, 200, 160, 100)))
      c.EndPopup();
    c.Button(c.GetId("reset"), plUiRect(20, 80, 120, 32), "Reset");
  };
  h.Frame(page);
  h.Frame(page);
  PLUI_TEST_BOOL(h.Ui().IsAnyPopupOpen());
  PLUI_TEST_BOOL(BatchesCoverIndices(h.Output()));
  const plUiDrawBatch& last = h.Output().m_Batches.back();
  PLUI_TEST_BOOL(last.m_uiFirstIndex + last.m_uiIndexCount < h.Output().m_Indices.size());

  plUiDebugOverlay overlay;
  overlay.SetVisible(true);
  DrawOverlay(h, overlay);
  PLUI_TEST_BOOL(BatchesCoverIndices(h.Output()));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayPanelClicks)
{
  plUiWidgetsTestHarness h(800.0f, 600.0f);
  h.Ui().SetAccessibilityEnabled(true);
  OverlayTestPage page;
  plUiDebugOverlay overlay;
  overlay.SetVisible(true);
  h.Frame(page);
  DrawOverlay(h, overlay);

  // A click on a chip switches its flag. The widgets under the toggle bar see no mouse at all.
  const plUiRect chip = overlay.GetChipRect(plUiDebugOverlayFlags::Ids);
  PLUI_TEST_BOOL(chip.width > 0.0f);
  plUiInputState input;
  input.m_vMousePos = Center(chip);
  input.m_ButtonDown[0] = true;
  input.m_ButtonPressed[0] = true;
  input.m_uiClickCount = 1;
  PLUI_TEST_BOOL(overlay.HandleInput(input));
  PLUI_TEST_BOOL(!overlay.HasFlag(plUiDebugOverlayFlags::Ids));
  PLUI_TEST_BOOL(!input.WasButtonPressed(plUiMouseButton::Left));
  PLUI_TEST_BOOL(!input.IsButtonDown(plUiMouseButton::Left));
  PLUI_TEST_BOOL(input.m_vMousePos.x < -1000.0f);

  // The press stays the overlay's until the button is up, also when the mouse leaves the bar.
  input = {};
  input.m_vMousePos = plUiVec2(100.0f, 100.0f);
  input.m_ButtonDown[0] = true;
  PLUI_TEST_BOOL(!overlay.HandleInput(input));
  PLUI_TEST_BOOL(!input.IsButtonDown(plUiMouseButton::Left));
  input = {};
  input.m_vMousePos = plUiVec2(100.0f, 100.0f);
  input.m_ButtonReleased[0] = true;
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(!input.WasButtonReleased(plUiMouseButton::Left));

  // Afterwards the mouse is the widgets' again.
  input = {};
  input.m_vMousePos = plUiVec2(100.0f, 100.0f);
  overlay.HandleInput(input);
  PLUI_TEST_FLOAT(input.m_vMousePos.x, 100.0f, 0.001f);

  // A drag that started on a widget goes on over the bar.
  input = {};
  input.m_vMousePos = Center(chip);
  input.m_ButtonDown[0] = true;
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(input.IsButtonDown(plUiMouseButton::Left));
  PLUI_TEST_FLOAT(input.m_vMousePos.x, Center(chip).x, 0.001f);

  // A click on the stats header collapses the panel; one on the collapsed line expands it again.
  h.Frame(page);
  DrawOverlay(h, overlay);
  input = {};
  input.m_vMousePos = plUiVec2(overlay.GetStatsRect().x + 20.0f, overlay.GetStatsRect().y + 12.0f);
  input.m_ButtonDown[0] = true;
  input.m_ButtonPressed[0] = true;
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(overlay.IsStatsCollapsed());
  input = {};
  input.m_vMousePos = plUiVec2(0.0f, 0.0f);
  overlay.HandleInput(input);

  h.Frame(page);
  DrawOverlay(h, overlay);
  const plUiRect collapsed = overlay.GetStatsRect();
  PLUI_TEST_BOOL(collapsed.height < 40.0f);
  input = {};
  input.m_vMousePos = Center(collapsed);
  input.m_ButtonDown[0] = true;
  input.m_ButtonPressed[0] = true;
  overlay.HandleInput(input);
  PLUI_TEST_BOOL(!overlay.IsStatsCollapsed());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DebugOverlayHistory)
{
  plUiWidgetsTestHarness h(800.0f, 600.0f);
  plUiDebugOverlay overlay;
  overlay.SetVisible(true);
  overlay.SetFlags(plUiDebugOverlayFlags::Stats);

  // One sample per new frame number, the last 64 kept, oldest first.
  for (std::uint32_t i = 1; i <= 70; ++i)
  {
    h.Frame([](plUiContext&) {});
    plUiDebugOverlayStats stats;
    stats.m_uiFrame = i;
    stats.m_fBuildMs = static_cast<float>(i);
    DrawOverlay(h, overlay, stats);
  }
  PLUI_TEST_INT(overlay.GetHistoryCount(), plUiDebugOverlay::kHistorySize);
  PLUI_TEST_FLOAT(overlay.GetHistorySample(0), 7.0f, 0.001f);
  PLUI_TEST_FLOAT(overlay.GetHistorySample(plUiDebugOverlay::kHistorySize - 1), 70.0f, 0.001f);

  // Only the stats: the tree stays off and the node panel is not drawn.
  PLUI_TEST_BOOL(!h.Ui().IsAccessibilityEnabled());
  PLUI_TEST_BOOL(overlay.GetNodePanelRect().width == 0.0f);
  PLUI_TEST_BOOL(overlay.GetStatsRect().width > 0.0f);
}
