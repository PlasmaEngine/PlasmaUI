// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiBase/UiProfile.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Splitter, tab bar, scroll areas, dropdown, keyboard-driven controls and the layout helpers.

PLUI_CREATE_SIMPLE_TEST(UiWidgets, SplitterDragClampsToMins)
{
  plUiWidgetsTestHarness h;
  float fSplit = 200.0f;
  plUiRect a, b;
  bool bChanged = false;
  auto frame = [&](plUiContext& ui) {
    const plUiSplitterResult r =
      ui.Splitter(ui.GetId("Split"), plUiRect(0, 0, 400, 200), fSplit, {.m_bVertical = true, .m_fMinA = 50.0f, .m_fMinB = 80.0f, .m_fDefaultSplit = 120.0f});
    a = r.m_A;
    b = r.m_B;
    bChanged = r.m_bChanged;
  };

  // The 6 px handle sits at x 200..206.
  h.MoveMouse(plUiVec2(203, 100));
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().GetRequestedCursor() == plUiCursor::ResizeEW);
  PLUI_TEST_BOOL(!bChanged);
  h.Press();
  h.Frame(frame);
  h.MoveMouse(plUiVec2(10, 100));
  h.Frame(frame);
  PLUI_TEST_FLOAT(fSplit, 50.0f, 0.001f);
  PLUI_TEST_BOOL(bChanged);
  h.MoveMouse(plUiVec2(395, 100));
  h.Frame(frame);
  PLUI_TEST_FLOAT(fSplit, 400.0f - 6.0f - 80.0f, 0.001f);
  h.MoveMouse(plUiVec2(253, 100));
  h.Frame(frame);
  PLUI_TEST_FLOAT(fSplit, 250.0f, 0.001f);
  h.Release();
  h.Frame(frame);
  PLUI_TEST_FLOAT(a.width, 250.0f, 0.001f);
  PLUI_TEST_FLOAT(b.x, 256.0f, 0.001f);
  PLUI_TEST_FLOAT(b.width, 144.0f, 0.001f);

  // A double-click resets to the default.
  h.Press(plUiMouseButton::Left, 2);
  h.Frame(frame);
  h.Release();
  h.Frame(frame);
  PLUI_TEST_FLOAT(fSplit, 120.0f, 0.001f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TabBarSelectAndMiddleClickClose)
{
  plUiWidgetsTestHarness h;
  const plUiTabItem items[] = {{"Alpha", "", true}, {"Beta", "3", true}, {"Gamma", "", false}};
  std::uint32_t uiSelected = 0;
  std::uint32_t uiClosed = plUiInvalidIndex;
  auto frame = [&](plUiContext& ui) {
    std::uint32_t uiFrameClosed = plUiInvalidIndex;
    ui.TabBar(ui.GetId("Tabs"), plUiRect(0, 0, 800, 30), std::span(items), uiSelected, &uiFrameClosed);
    if (uiFrameClosed != plUiInvalidIndex)
      uiClosed = uiFrameClosed;
  };

  // At 13 px each glyph is 6.5 px wide: Alpha is 32.5 + 28 + 18 = 78.5 px wide, so Beta starts at 78.5.
  h.Frame(frame);
  h.Click(plUiVec2(90, 15), frame);
  PLUI_TEST_INT(uiSelected, 1);
  PLUI_TEST_INT(uiClosed, plUiInvalidIndex);

  h.Click(plUiVec2(90, 15), frame, plUiMouseButton::Middle);
  PLUI_TEST_INT(uiClosed, 1);

  // Gamma is not closable.
  uiClosed = plUiInvalidIndex;
  h.Click(plUiVec2(200, 15), frame, plUiMouseButton::Middle);
  PLUI_TEST_INT(uiClosed, plUiInvalidIndex);

  // Left and Right move the selection once the bar has the focus.
  h.Key(plUiKey::Right);
  h.Frame(frame);
  PLUI_TEST_INT(uiSelected, 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ScrollArea2DDragToPan)
{
  plUiWidgetsTestHarness h;
  plUiVec2 vScroll(100, 100);
  bool bCardClicked = false;
  auto frame = [&](plUiContext& ui) {
    const plUiVec2 vOrigin = ui.BeginScrollArea2D(ui.GetId("Board"), plUiRect(0, 0, 200, 100), plUiVec2(600, 400), vScroll, {.m_bFrame = false, .m_bDragToPan = true});
    // A card at content (120, 120): it takes left presses, so those do not pan.
    if (ui.ButtonBehavior(ui.GetId("Card"), plUiRect(vOrigin.x + 120, vOrigin.y + 120, 40, 20)))
      bCardClicked = true;
    ui.EndScrollArea2D();
  };

  // A left drag on empty board moves the content with the mouse.
  h.MoveMouse(plUiVec2(100, 60));
  h.Frame(frame);
  h.Press();
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().GetRequestedCursor() == plUiCursor::Move);
  h.MoveMouse(plUiVec2(70, 40));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.x, 130.0f, 0.01f);
  PLUI_TEST_FLOAT(vScroll.y, 120.0f, 0.01f);

  // The offset stays inside the content.
  h.MoveMouse(plUiVec2(500, 500));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.x, 0.0f, 0.01f);
  PLUI_TEST_FLOAT(vScroll.y, 0.0f, 0.01f);
  h.Release();
  h.Frame(frame);

  // A left press on the card clicks it and does not pan. The card is at window (30, 30) now that the offset is 90, 90.
  vScroll = plUiVec2(90, 90);
  h.Click(plUiVec2(40, 35), frame);
  PLUI_TEST_BOOL(bCardClicked);
  PLUI_TEST_FLOAT(vScroll.x, 90.0f, 0.01f);

  // The middle button pans from anywhere, also over the card.
  h.MoveMouse(plUiVec2(40, 35));
  h.Frame(frame);
  h.Press(plUiMouseButton::Middle);
  h.Frame(frame);
  h.MoveMouse(plUiVec2(30, 35));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.x, 100.0f, 0.01f);
  h.Release(plUiMouseButton::Middle);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().GetActiveId() == 0);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, CanvasPanZoomAndNodeDrag)
{
  plUiWidgetsTestHarness h;
  plUiCanvasState state;
  plUiVec2 vNode(100, 100);
  bool bNodePressed = false;
  bool bNodeDragging = false;
  auto frame = [&](plUiContext& ui) {
    ui.BeginCanvas(ui.GetId("Canvas"), plUiRect(0, 0, 400, 300), state);
    if (ui.CanvasNode(ui.GetId("Node"), vNode, plUiVec2(60, 30), nullptr, &bNodeDragging))
      bNodePressed = true;
    ui.EndCanvas();
  };

  // A left drag on empty canvas pans, with no edge to stop it.
  h.MoveMouse(plUiVec2(300, 250));
  h.Frame(frame);
  h.Press();
  h.Frame(frame);
  h.MoveMouse(plUiVec2(350, 280));
  h.Frame(frame);
  PLUI_TEST_FLOAT(state.m_vPan.x, -50.0f, 0.01f);
  PLUI_TEST_FLOAT(state.m_vPan.y, -30.0f, 0.01f);
  h.MoveMouse(plUiVec2(1000, 1000));
  h.Frame(frame);
  PLUI_TEST_FLOAT(state.m_vPan.x, -700.0f, 0.01f);
  PLUI_TEST_FLOAT(state.m_vPan.y, -750.0f, 0.01f);
  h.Release();
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().GetActiveId() == 0);

  // The wheel zooms about the mouse: the canvas point under it stays put.
  state = plUiCanvasState();
  h.MoveMouse(plUiVec2(200, 150));
  h.Input.m_vWheel = plUiVec2(0, 40);
  h.Frame(frame);
  PLUI_TEST_BOOL(state.m_fZoom > 1.09f && state.m_fZoom < 1.11f);
  PLUI_TEST_FLOAT(state.m_vPan.x + 200.0f / state.m_fZoom, 200.0f, 0.01f);
  PLUI_TEST_FLOAT(state.m_vPan.y + 150.0f / state.m_fZoom, 150.0f, 0.01f);

  // It stops at the desc's limits.
  h.Input.m_vWheel = plUiVec2(0, 4000);
  h.Frame(frame);
  PLUI_TEST_FLOAT(state.m_fZoom, 3.0f, 0.001f);
  h.Input.m_vWheel = plUiVec2(0, -8000);
  h.Frame(frame);
  PLUI_TEST_FLOAT(state.m_fZoom, 0.25f, 0.001f);

  // Shift+wheel pans sideways in canvas units.
  state.m_vPan = plUiVec2(0, 0);
  state.m_fZoom = 2.0f;
  h.Input.m_Modifiers.m_bShift = true;
  h.Input.m_vWheel = plUiVec2(0, 40);
  h.Frame(frame);
  h.Input.m_Modifiers.m_bShift = false;
  PLUI_TEST_FLOAT(state.m_vPan.x, -20.0f, 0.01f);
  PLUI_TEST_FLOAT(state.m_fZoom, 2.0f, 0.001f);

  // A press on the node selects it and does not pan. At zoom 2 the node is at window (200, 200).
  state.m_vPan = plUiVec2(0, 0);
  h.MoveMouse(plUiVec2(210, 210));
  h.Press();
  h.Frame(frame);
  PLUI_TEST_BOOL(bNodePressed);

  // A wobble under the drag threshold does not move it; past it the node follows the mouse in canvas units.
  h.MoveMouse(plUiVec2(212, 211));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vNode.x, 100.0f, 0.01f);
  PLUI_TEST_BOOL(!bNodeDragging);
  h.MoveMouse(plUiVec2(230, 220));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vNode.x, 110.0f, 0.01f);
  PLUI_TEST_FLOAT(vNode.y, 105.0f, 0.01f);
  PLUI_TEST_BOOL(bNodeDragging);
  PLUI_TEST_BOOL(h.Ui().GetRequestedCursor() == plUiCursor::Move);
  PLUI_TEST_FLOAT(state.m_vPan.x, 0.0f, 0.01f);
  h.Release();
  h.Frame(frame);

  // The helpers: zoom about a view point, frame a rect, pan to show one.
  state = plUiCanvasState();
  plUiContext::ZoomCanvas(state, 2.0f, plUiVec2(100, 100));
  PLUI_TEST_FLOAT(state.m_vPan.x, 50.0f, 0.01f);
  plUiContext::FrameCanvas(state, plUiRect(0, 0, 800, 600), plUiVec2(400, 300), 0.0f);
  PLUI_TEST_FLOAT(state.m_fZoom, 0.5f, 0.001f);
  PLUI_TEST_FLOAT(state.m_vPan.x, 0.0f, 0.01f);
  PLUI_TEST_FLOAT(state.m_vPan.y, 0.0f, 0.01f);
  plUiContext::PanCanvasToShow(state, plUiRect(900, 0, 100, 100), plUiVec2(400, 300));
  PLUI_TEST_FLOAT(state.m_vPan.x, 200.0f, 0.01f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ScrollThumbDragTrackAndWheel)
{
  plUiWidgetsTestHarness h;
  plUiVec2 vScroll(0, 0);
  auto frame = [&](plUiContext& ui) {
    ui.BeginScrollArea2D(ui.GetId("Scroll"), plUiRect(0, 0, 200, 100), plUiVec2(190, 1000), vScroll, {.m_bFrame = false});
    ui.EndScrollArea2D();
  };

  // Vertical track x 190..200, y 2..98; the thumb is 24 px tall and travels 72 px for 900 px of content.
  h.MoveMouse(plUiVec2(195, 10));
  h.Frame(frame);
  h.Press();
  h.Frame(frame);
  h.MoveMouse(plUiVec2(195, 46));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.y, 450.0f, 0.01f);
  h.MoveMouse(plUiVec2(195, 500));
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.y, 900.0f, 0.01f);
  h.Release();
  h.Frame(frame);

  // A press on the track above the thumb pages up by 90 % of the view.
  h.Click(plUiVec2(195, 10), frame);
  PLUI_TEST_FLOAT(vScroll.y, 810.0f, 0.01f);

  // The wheel scrolls by its logical pixels.
  h.MoveMouse(plUiVec2(50, 50));
  h.Input.m_vWheel = plUiVec2(0, 120);
  h.Frame(frame);
  PLUI_TEST_FLOAT(vScroll.y, 690.0f, 0.01f);

  // The old signature still works.
  float fScrollY = 0.0f;
  h.Input.m_vWheel = plUiVec2(0, -120);
  h.Frame([&](plUiContext& ui) {
    ui.BeginScrollArea(plUiRect(0, 0, 200, 100), 400.0f, fScrollY);
    ui.EndScrollArea();
  });
  PLUI_TEST_FLOAT(fScrollY, 120.0f, 0.01f);

  float fView = 0.0f;
  plUiContext::ScrollToMakeVisible(fView, 100.0f, 250.0f, 20.0f);
  PLUI_TEST_FLOAT(fView, 170.0f, 0.001f);
  plUiContext::ScrollToMakeVisible(fView, 100.0f, 40.0f, 20.0f);
  PLUI_TEST_FLOAT(fView, 40.0f, 0.001f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, DropdownKeyboardSelect)
{
  plUiWidgetsTestHarness h;
  const char* const items[] = {"Apple", "Banana", "Cherry", "Date"};
  std::uint32_t uiSelected = 0;
  bool bOpen = false;
  auto frame = [&](plUiContext& ui) { ui.Dropdown(plUiRect(10, 10, 200, 32), std::span(items), uiSelected, bOpen); };

  h.Frame(frame);
  h.Key(plUiKey::Tab);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_BOOL(bOpen);
  PLUI_TEST_INT(uiSelected, 0);

  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_INT(uiSelected, 2);
  PLUI_TEST_BOOL(!bOpen);

  // Type-to-select, then Escape keeps the selection.
  h.Key(plUiKey::Space);
  h.Frame(frame);
  h.Type("d");
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_INT(uiSelected, 3);

  h.Key(plUiKey::Enter);
  h.Frame(frame);
  h.Key(plUiKey::Up);
  h.Frame(frame);
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(!bOpen);
  PLUI_TEST_INT(uiSelected, 3);

  // Up and Down on the closed, focused trigger change the selection directly.
  h.Key(plUiKey::Up);
  h.Frame(frame);
  PLUI_TEST_INT(uiSelected, 2);

  // A click opens the list below the trigger; a click on an item picks it. The list opens 4 px below the trigger and its 28 px rows start 4 px lower, at y 50.
  h.Click(plUiVec2(50, 20), frame);
  PLUI_TEST_BOOL(bOpen);
  h.Click(plUiVec2(50, 60), frame);
  PLUI_TEST_INT(uiSelected, 0);
  PLUI_TEST_BOOL(!bOpen);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ControlsKeyboard)
{
  plUiWidgetsTestHarness h;
  bool bChecked = false;
  std::uint32_t uiRadio = 0;
  std::uint32_t uiSeg = 0;
  int iClicks = 0;
  const char* const segs[] = {"One", "Two", "Three"};
  auto frame = [&](plUiContext& ui) {
    if (ui.Button(plUiRect(10, 10, 100, 30), "Go"))
      ++iClicks;
    ui.Checkbox(10, 50, "Check", bChecked);
    ui.Radio(10, 80, "A", 0, uiRadio);
    ui.Radio(10, 100, "B", 1, uiRadio);
    ui.Radio(10, 120, "C", 2, uiRadio);
    ui.Segmented(plUiRect(10, 150, 300, 30), std::span(segs), uiSeg);
  };

  h.Frame(frame);
  h.Key(plUiKey::Tab);
  h.Frame(frame);
  h.Key(plUiKey::Space);
  h.Frame(frame);
  PLUI_TEST_INT(iClicks, 1);

  h.Key(plUiKey::Tab);
  h.Frame(frame);
  h.Key(plUiKey::Enter);
  h.Frame(frame);
  PLUI_TEST_BOOL(bChecked);

  h.Key(plUiKey::Tab);
  h.Frame(frame);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  PLUI_TEST_INT(uiRadio, 1);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  PLUI_TEST_INT(uiRadio, 2);
  h.Key(plUiKey::Down);
  h.Frame(frame);
  PLUI_TEST_INT(uiRadio, 0);

  // Tab from radio A (now focused) goes past B and C to the segmented control.
  for (int i = 0; i < 3; ++i)
  {
    h.Key(plUiKey::Tab);
    h.Frame(frame);
  }
  h.Key(plUiKey::Right);
  h.Frame(frame);
  PLUI_TEST_INT(uiSeg, 1);

  // Mouse clicks fire on release.
  h.MoveMouse(plUiVec2(50, 20));
  h.Press();
  h.Frame(frame);
  PLUI_TEST_INT(iClicks, 1);
  h.Release();
  h.Frame(frame);
  PLUI_TEST_INT(iClicks, 2);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, LayoutHelpers)
{
  const plUiSize sizes[] = {plUiSize::Fixed(100.0f), plUiSize::Weight(1.0f), plUiSize::Weight(3.0f), plUiSize::Auto([]() { return 40.0f; })};
  plUiRect rects[4];
  plUiLayout::SplitRow(plUiRect(0, 0, 590, 20), std::span(sizes), 10.0f, std::span(rects));
  PLUI_TEST_FLOAT(rects[0].width, 100.0f, 0.001f);
  PLUI_TEST_FLOAT(rects[1].width, 105.0f, 0.001f);
  PLUI_TEST_FLOAT(rects[2].width, 315.0f, 0.001f);
  PLUI_TEST_FLOAT(rects[3].width, 40.0f, 0.001f);
  PLUI_TEST_FLOAT(rects[3].x, 550.0f, 0.001f);

  // A weight held at its maximum hands the rest to the others.
  const plUiSize capped[] = {plUiSize::Weight(1.0f, 0.0f, 50.0f), plUiSize::Weight(1.0f)};
  plUiRect cols[2];
  plUiLayout::SplitColumn(plUiRect(0, 0, 100, 300), std::span(capped), 0.0f, std::span(cols));
  PLUI_TEST_FLOAT(cols[0].height, 50.0f, 0.001f);
  PLUI_TEST_FLOAT(cols[1].height, 250.0f, 0.001f);
  PLUI_TEST_FLOAT(cols[1].y, 50.0f, 0.001f);

  const plUiSize gridCols[] = {plUiSize::Weight(1.0f, 120.0f), plUiSize::Weight(1.0f)};
  plUiLayout::Grid grid(plUiRect(10, 10, 210, 500), std::span(gridCols), 30.0f, 10.0f, 5.0f);
  const plUiRect cell = grid.Cell(2, 1);
  PLUI_TEST_FLOAT(cell.x, 140.0f, 0.001f);
  PLUI_TEST_FLOAT(cell.y, 80.0f, 0.001f);
  // Spans come in the same order as the position: rows, then columns.
  PLUI_TEST_FLOAT(grid.Cell(0, 0, 1, 2).width, 210.0f, 0.001f);
  PLUI_TEST_FLOAT(grid.Cell(0, 0, 1, 2).height, 30.0f, 0.001f);
  PLUI_TEST_FLOAT(grid.Cell(0, 1, 2).width, 80.0f, 0.001f);
  PLUI_TEST_FLOAT(grid.Cell(0, 1, 2).height, 65.0f, 0.001f);

  // The form's label column fits the widest label: "Output folder" is 13 glyphs of 6.5 px (one space of 3.25 px).
  plUiWidgetsTestHarness h;
  h.Frame([&](plUiContext& ui) {
    const plUiStringView labels[] = {"Name", "Output folder"};
    plUiLayout::Form form = ui.BeginForm(plUiRect(0, 0, 400, 300), std::span(labels));
    const plUiRect field = ui.FormRow(form, "Name");
    PLUI_TEST_FLOAT(form.m_fLabelWidth, 82.0f, 0.001f);
    PLUI_TEST_FLOAT(field.x, 82.0f + 12.0f, 0.001f);
    PLUI_TEST_FLOAT(ui.FormRow(form, "Output folder").y, 36.0f, 0.001f);
  });
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ScrollAreaWithoutFrameAndTextMeasure)
{
  plUiWidgetsTestHarness h;

  // Without a frame the content starts at the region's top-left, with no padding.
  float fScrollY = 0.0f;
  float fFramedTop = 0.0f;
  float fPlainTop = 0.0f;
  h.Frame([&](plUiContext& ui) {
    fFramedTop = ui.BeginScrollArea(plUiRect(10, 20, 200, 100), 50.0f, fScrollY);
    ui.EndScrollArea();
  });
  h.Frame([&](plUiContext& ui) {
    fPlainTop = ui.BeginScrollArea(ui.GetId("plain"), plUiRect(10, 20, 200, 100), 50.0f, fScrollY, {.m_bFrame = false}).y;
    ui.EndScrollArea();
  });
  PLUI_TEST_BOOL(fFramedTop > 20.0f);
  PLUI_TEST_FLOAT(fPlainTop, 20.0f, 0.001f);

  // The plain area still scrolls with the wheel.
  h.MoveMouse(plUiVec2(50, 50));
  h.Input.m_vWheel = plUiVec2(0, -30);
  for (int i = 0; i < 2; ++i)
  {
    h.Frame([&](plUiContext& ui) {
      fPlainTop = ui.BeginScrollArea(ui.GetId("plain"), plUiRect(10, 20, 200, 100), 300.0f, fScrollY, {.m_bFrame = false}).y;
      ui.EndScrollArea();
    });
    h.Input.m_vWheel = plUiVec2(0, -30);
  }
  PLUI_TEST_BOOL(fScrollY > 0.0f);

  // Wrapped text: at size 16 every glyph is 8 px wide, a space 4 px and a line 16 px high.
  h.Frame([&](plUiContext& ui) {
    const plUiVec2 vOneLine = ui.MeasureText(plUiFontSlot::Body, "abcd efgh", 16.0f);
    PLUI_TEST_FLOAT(vOneLine.x, 68.0f, 0.01f);
    PLUI_TEST_FLOAT(vOneLine.y, 16.0f, 0.01f);
    PLUI_TEST_FLOAT(ui.MeasureTextHeight(plUiFontSlot::Body, "abcd efgh", 16.0f, 40.0f), 32.0f, 0.01f);
    PLUI_TEST_FLOAT(ui.MeasureTextHeight(plUiFontSlot::Body, "abcd efgh ijkl", 16.0f, 40.0f), 48.0f, 0.01f);
    PLUI_TEST_FLOAT(ui.MeasureTextHeight(plUiFontSlot::Body, "abcd efgh", 16.0f, 100.0f), 16.0f, 0.01f);

    plUiString sElided;
    ui.ElideText(plUiFontSlot::Body, "abcdefghij", 16.0f, 50.0f, sElided);
    PLUI_TEST_STRING(sElided, "abc...");
    ui.ElideText(plUiFontSlot::Body, "abc", 16.0f, 50.0f, sElided);
    PLUI_TEST_STRING(sElided, "abc");

    // Long (>32 glyph) strings: MeasureTextWidth, unwrapped MeasureText, and ElideText must allocate nothing into a
    // pre-sized output buffer and match plUiTextLayout::Measure() across single-line, multi-line, UTF-8 and edge cases.
    const plUiStringView sLong = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    plUiTextLayoutOptions opts;
    opts.m_fFontSize = 16.0f;
    const plUiVec2 vRefLong = plUiTextLayout::Measure(&h.Font(), sLong, opts);
    const plUiStringView sMulti = "0123456789abcdefghijklmnopqrstuvwxyz\nShort\n0123456789abcdefghijklmnopqrstuvwxyz0123456789";
    const plUiVec2 vRefMulti = plUiTextLayout::Measure(&h.Font(), sMulti, opts);

    sElided.reserve(128);
    const std::uint64_t uiAllocsBefore = plUiProfiler::GetAllocationCount();
    PLUI_TEST_FLOAT(ui.MeasureTextWidth(plUiFontSlot::Body, sLong, 16.0f), vRefLong.x, 0.001f);
    const plUiVec2 vMeasuredMulti = ui.MeasureText(plUiFontSlot::Body, sMulti, 16.0f);
    PLUI_TEST_FLOAT(vMeasuredMulti.x, vRefMulti.x, 0.001f);
    PLUI_TEST_FLOAT(vMeasuredMulti.y, vRefMulti.y, 0.001f);

    // 10 glyphs (80 px): 7 chars + "..." = 10 * 8 = 80 px.
    ui.ElideText(plUiFontSlot::Body, sLong, 16.0f, 80.0f, sElided);
    PLUI_TEST_STRING(sElided, "0123456...");
    // Too narrow even for "...": still returns "...".
    ui.ElideText(plUiFontSlot::Body, sLong, 16.0f, 10.0f, sElided);
    PLUI_TEST_STRING(sElided, "...");
    // Empty text with negative width returns "..."; with 0 width returns "".
    ui.ElideText(plUiFontSlot::Body, "", 16.0f, -1.0f, sElided);
    PLUI_TEST_STRING(sElided, "...");
    ui.ElideText(plUiFontSlot::Body, "", 16.0f, 0.0f, sElided);
    PLUI_TEST_STRING(sElided, "");
    // Self-aliasing output buffer.
    sElided = sLong;
    ui.ElideText(plUiFontSlot::Body, sElided, 16.0f, 80.0f, sElided);
    PLUI_TEST_STRING(sElided, "0123456...");
    // UTF-8 multi-byte characters do not split mid-sequence: 3 chars (24 px) + "..." (24 px) = 48 px.
    ui.ElideText(plUiFontSlot::Body, "a\xC3\xA9\xE2\x80\xA6" "bcdef", 16.0f, 48.0f, sElided);
    PLUI_TEST_BOOL(plUiUtf8::IsValid(sElided));
    PLUI_TEST_STRING(sElided, "a\xC3\xA9\xE2\x80\xA6...");
    PLUI_TEST_INT(plUiProfiler::GetAllocationCount() - uiAllocsBefore, 0);
  });

  // Verify kerning against '.' is honoured identically to plUiTextLayout::Measure().
  plUiFontResourceDescriptor kernDesc = plUiWidgetsTestHarness::MakeFontDescriptor();
  kernDesc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>('A') << 32) | static_cast<std::uint64_t>('.'), -4.0f);
  plUiFontData kernFont;
  kernFont.SetDescriptor(std::move(kernDesc));
  h.Ui().SetFont(plUiFontSlot::Body, &kernFont, 1);
  h.Frame([&](plUiContext& ui) {
    // "AAAA" = 32 px (exceeds 29 px). "AAA..." = 24 - 4 + 24 = 44; "AA..." = 16 - 4 + 24 = 36; "A..." = 8 - 4 + 24 = 28 <= 29!
    plUiString sElided;
    ui.ElideText(plUiFontSlot::Body, "AAAA", 16.0f, 29.0f, sElided);
    PLUI_TEST_STRING(sElided, "A...");
  });
}
