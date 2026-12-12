// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiLogView.h>
#include <UiWidgets/UiTable.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiTheme.h>
#include <UiWidgets/UiTree.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// High contrast themes, reduced motion and focus rings.

namespace
{
  float DisplayLuminance(const plUiColor8& c)
  {
    auto channel = [](std::uint8_t v)
    {
      const float f = v / 255.0f;
      return f <= 0.04045f ? f / 12.92f : plUiMath::Pow((f + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * channel(c.r) + 0.7152f * channel(c.g) + 0.0722f * channel(c.b);
  }

  float DisplayContrast(const plUiColor8& a, const plUiColor8& b)
  {
    const float fA = DisplayLuminance(a);
    const float fB = DisplayLuminance(b);
    return (plUiMath::Max(fA, fB) + 0.05f) / (plUiMath::Min(fA, fB) + 0.05f);
  }

  void CheckHighContrastTheme(const plUiTheme& t, const char* szName)
  {
    PLUI_TEST_BOOL_MSG(t.m_bHighContrast, "{} is high contrast", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_Text, t.m_Field) >= 7.0f, "{} text", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_TextDim, t.m_Field) >= 7.0f, "{} dim text", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_TextFaint, t.m_Field) >= 4.5f, "{} faint text", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_LineStrong, t.m_Field) >= 3.0f, "{} control outlines", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_FocusRing, t.m_Field) >= 3.0f, "{} focus ring", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_OnAccent, t.m_Accent) >= 4.5f, "{} text on the highlight", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_Error, t.m_Field) >= 4.5f, "{} error", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_Warning, t.m_Field) >= 4.5f, "{} warning", szName);
    PLUI_TEST_BOOL_MSG(DisplayContrast(t.m_Success, t.m_Field) >= 4.5f, "{} success", szName);
    PLUI_TEST_BOOL_MSG(t.m_fFocusRingWidth >= 2.0f, "{} focus ring width", szName);
    PLUI_TEST_BOOL_MSG(t.m_Shadow.a == 0, "{} has no shadows", szName);
  }

  std::uint32_t CountColorVertices(const plUiDrawOutput& output, const plUiColor8& color)
  {
    std::uint32_t uiCount = 0;
    for (const plUiVertex& v : output.m_Vertices)
    {
      if (v.m_Color == color)
        ++uiCount;
    }
    return uiCount;
  }

  /// Outlines are white quads that carry their colour in m_ColorB.
  std::uint32_t CountRingOutlines(const plUiDrawOutput& output, const plUiColor8& color)
  {
    std::uint32_t uiCount = 0;
    for (const plUiVertex& v : output.m_Vertices)
    {
      if (v.m_SdfCoord.z == 2.0f && v.m_ColorB == color)
        ++uiCount;
    }
    return uiCount;
  }

  /// A theme whose focus ring has a colour nothing else uses, so the ring's vertices can be counted.
  plUiTheme MakeFocusRingTheme()
  {
    plUiTheme t = plUiTheme::Resolve(false);
    t.m_FocusRing = plUiColor8(1, 2, 3, 255);
    return t;
  }

  /// Draws a frame, tabs to the only widget, and returns the focus ring vertices of the frame after.
  template <typename FUNC>
  std::uint32_t TabAndCountFocusRing(plUiWidgetsTestHarness& ref_h, FUNC draw)
  {
    ref_h.SetTheme(MakeFocusRingTheme());
    ref_h.Frame(draw);
    ref_h.Key(plUiKey::Tab);
    ref_h.Frame(draw);
    ref_h.Frame(draw);
    return CountRingOutlines(ref_h.Output(), ref_h.GetTheme().m_FocusRing);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, HighContrastThemesAreReadable)
{
  CheckHighContrastTheme(plUiTheme::ResolveHighContrast(false), "built-in dark");
  CheckHighContrastTheme(plUiTheme::ResolveHighContrast(true), "built-in light");
  PLUI_TEST_BOOL(!plUiTheme::ResolveHighContrast(false).m_bLight);
  PLUI_TEST_BOOL(plUiTheme::ResolveHighContrast(true).m_bLight);

  // The system's own colours are used as they are.
  plUiSystemColors c;
  c.m_Window = plUiColor8(255, 250, 239, 255);
  c.m_WindowText = plUiColor8(61, 61, 61, 255);
  c.m_Highlight = plUiColor8(144, 57, 18, 255);
  c.m_HighlightText = plUiColor8(255, 245, 227, 255);
  c.m_GrayText = plUiColor8(96, 96, 96, 255);
  c.m_ButtonFace = plUiColor8(255, 250, 239, 255);
  c.m_ButtonText = plUiColor8(32, 32, 32, 255);
  const plUiTheme t = plUiTheme::ResolveHighContrast(c);
  CheckHighContrastTheme(t, "system");
  PLUI_TEST_BOOL(t.m_bLight);
  PLUI_TEST_BOOL(t.m_Field == c.m_Window);
  PLUI_TEST_BOOL(t.m_Text == c.m_WindowText);
  PLUI_TEST_BOOL(t.m_Accent == c.m_Highlight);
  PLUI_TEST_BOOL(t.m_OnAccent == c.m_HighlightText);
  PLUI_TEST_BOOL(t.m_FocusRing == c.m_Highlight);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ResolveForSystemFollowsDisplaySettings)
{
  plUiDisplaySettings settings;
  plUiTheme t = plUiTheme::ResolveForSystem(true, plUiAccent::Teal, settings);
  PLUI_TEST_BOOL(!t.m_bHighContrast && !t.m_bReducedMotion && t.m_bLight);
  PLUI_TEST_BOOL(t.m_Accent == plUiTheme::Resolve(true, plUiAccent::Teal).m_Accent);

  settings.m_bReducedMotion = true;
  t = plUiTheme::ResolveForSystem(false, plUiAccent::Teal, settings);
  PLUI_TEST_BOOL(!t.m_bHighContrast && t.m_bReducedMotion && !t.m_bLight);

  // Without system colours, the built-in high contrast theme follows the light setting.
  settings.m_bHighContrast = true;
  t = plUiTheme::ResolveForSystem(true, plUiAccent::Teal, settings);
  PLUI_TEST_BOOL(t.m_bHighContrast && t.m_bReducedMotion && t.m_bLight);
  PLUI_TEST_BOOL(t.m_Field == plUiColor8(255, 255, 255, 255));

  // With them, the system's colours win over the light setting.
  settings.m_bHasSystemColors = true;
  settings.m_bReducedMotion = false;
  t = plUiTheme::ResolveForSystem(true, plUiAccent::Teal, settings);
  PLUI_TEST_BOOL(t.m_bHighContrast && !t.m_bReducedMotion && !t.m_bLight);
  PLUI_TEST_BOOL(t.m_Field == settings.m_Colors.m_Window);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ReducedMotionHoldsTheCaretStill)
{
  for (bool bReduced : {false, true})
  {
    plUiWidgetsTestHarness h;
    plUiTheme theme = plUiTheme::Resolve(false);
    theme.m_AccentInk = plUiColor8(1, 2, 3, 255); // the caret's colour, used by nothing else here
    theme.m_bReducedMotion = bReduced;
    h.SetTheme(theme);

    plUiTextEditState state;
    plUiTextEditOptions options;
    auto draw = [&](plUiContext& ui) { plUiTextEdit::Draw(ui, ui.GetId("Edit"), plUiRect(10, 10, 300, 30), state, options); };
    h.Click(plUiVec2(50, 25), draw);
    PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Edit")));

    // Two seconds of frames: the caret blinks and asks for frames, or stays on and asks for none.
    h.RedrawRequests = 0;
    std::uint32_t uiFramesWithCaret = 0;
    for (std::uint32_t i = 0; i < 120; ++i)
    {
      h.Frame(draw);
      if (CountColorVertices(h.Output(), theme.m_AccentInk) > 0)
        ++uiFramesWithCaret;
    }

    if (bReduced)
    {
      PLUI_TEST_INT(uiFramesWithCaret, 120);
      PLUI_TEST_INT(h.RedrawRequests, 0);
    }
    else
    {
      PLUI_TEST_BOOL(uiFramesWithCaret > 0 && uiFramesWithCaret < 120);
      PLUI_TEST_BOOL(h.RedrawRequests > 0);
    }
  }
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ReducedMotionHoldsProgressStill)
{
  for (bool bReduced : {false, true})
  {
    plUiWidgetsTestHarness h;
    plUiTheme theme = plUiTheme::Resolve(false);
    theme.m_bReducedMotion = bReduced;
    h.SetTheme(theme);

    plUiTableState state;
    plUiTableColumn column;
    column.m_sLabel = "Progress";
    column.m_bStretch = true;
    auto draw = [&](plUiContext& ui)
    {
      plUiTable::Draw(ui, ui.GetId("Table"), plUiRect(0, 0, 300, 100), plUiSpan<const plUiTableColumn>(&column, 1), 1,
        {.m_DrawCell = [](std::uint32_t, std::uint32_t, const plUiRect&, plUiTableCellContext& ctx) { ctx.ProgressBar(-1.0f, plUiColor8(1, 2, 3, 255)); }}, state);
    };

    h.RedrawRequests = 0;
    plUiSmallArray<float, 8> stripeX;
    for (std::uint32_t i = 0; i < 4; ++i)
    {
      for (std::uint32_t j = 0; j < 10; ++j)
        h.Frame(draw);
      float fMinX = 1e9f;
      for (const plUiVertex& v : h.Output().m_Vertices)
      {
        if (v.m_Color == plUiColor8(1, 2, 3, 255))
          fMinX = plUiMath::Min(fMinX, v.m_Position.x);
      }
      stripeX.push_back(fMinX);
    }

    const bool bMoved = stripeX[0] != stripeX[1] || stripeX[1] != stripeX[2] || stripeX[2] != stripeX[3];
    PLUI_TEST_BOOL(bMoved != bReduced);
    PLUI_TEST_BOOL((h.RedrawRequests == 0) == bReduced);
  }
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, FocusRingsOnDataWidgets)
{
  // An empty table has no row to outline, so the ring goes round the table.
  {
    plUiWidgetsTestHarness h;
    plUiTableState state;
    plUiTableColumn column;
    column.m_sLabel = "Name";
    column.m_bStretch = true;
    const std::uint32_t uiRing = TabAndCountFocusRing(h, [&](plUiContext& ui)
      { plUiTable::Draw(ui, ui.GetId("Table"), plUiRect(10, 10, 300, 200), plUiSpan<const plUiTableColumn>(&column, 1), 0, {}, state); });
    PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Table")));
    PLUI_TEST_BOOL(uiRing > 0);
  }

  // So does an empty tree.
  {
    plUiWidgetsTestHarness h;
    plUiTreeState state;
    plUiTreeModel model;
    model.m_GetChildCount = [](std::uint64_t) -> std::uint32_t { return 0; };
    model.m_GetChild = [](std::uint64_t, std::uint32_t) -> std::uint64_t { return 0; };
    const std::uint32_t uiRing = TabAndCountFocusRing(h, [&](plUiContext& ui)
      { plUiTree::Draw(ui, ui.GetId("Tree"), plUiRect(10, 10, 300, 200), {}, model, state); });
    PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Tree")));
    PLUI_TEST_BOOL(uiRing > 0);
  }

  // The log view shows focus with the ring, not just a fainter outline.
  {
    plUiWidgetsTestHarness h;
    plUiLogBuffer buffer;
    buffer.AddLine("one");
    plUiLogViewState state;
    plUiLogViewOptions options;
    const std::uint32_t uiRing = TabAndCountFocusRing(h, [&](plUiContext& ui) { plUiLogView::Draw(ui, ui.GetId("Log"), plUiRect(10, 10, 300, 200), buffer, state, options); });
    PLUI_TEST_BOOL(h.Ui().HasFocus(h.Ui().GetId("Log")));
    PLUI_TEST_BOOL(uiRing > 0);

    // Clicking focuses without showing the ring: it is for keyboard users.
    plUiWidgetsTestHarness h2;
    h2.SetTheme(MakeFocusRingTheme());
    auto draw = [&](plUiContext& ui) { plUiLogView::Draw(ui, ui.GetId("Log"), plUiRect(10, 10, 300, 200), buffer, state, options); };
    h2.Click(plUiVec2(50, 50), draw);
    h2.Frame(draw);
    PLUI_TEST_BOOL(h2.Ui().HasFocus(h2.Ui().GetId("Log")));
    PLUI_TEST_INT(CountRingOutlines(h2.Output(), h2.GetTheme().m_FocusRing), 0);
  }
}
