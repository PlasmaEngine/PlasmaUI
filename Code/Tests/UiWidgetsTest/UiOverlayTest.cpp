// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgetsTest/UiWidgetsTestHarness.h>

// Popups, modals, message boxes, input dialogs and tooltips.

namespace
{
  /// Index of the first batch that draws a vertex of color, or plUiInvalidIndex.
  std::uint32_t OverlayTestFindBatch(const plUiDrawOutput& output, const plUiColor8& color)
  {
    for (std::uint32_t b = 0; b < output.m_Batches.size(); ++b)
    {
      const plUiDrawBatch& batch = output.m_Batches[b];
      for (std::uint32_t i = batch.m_uiFirstIndex; i < batch.m_uiFirstIndex + batch.m_uiIndexCount; ++i)
      {
        if (output.m_Vertices[output.m_Indices[i]].m_Color == color)
          return b;
      }
    }
    return plUiInvalidIndex;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, PopupOutsideClickClosesAndDrawsOnTop)
{
  plUiWidgetsTestHarness h;
  const plUiId popupId = 1234;
  const plUiColor8 popupInk(1, 2, 3, 255);
  const plUiColor8 mainInk(4, 5, 6, 255);
  int iMainClicks = 0;
  int iPopupClicks = 0;

  auto frame = [&](plUiContext& ui) {
    if (ui.BeginPopup(popupId, plUiRect(100, 100, 200, 100)))
    {
      ui.GetBuilder().AddRect(plUiRect(110, 110, 20, 20), popupInk);
      if (ui.Button(ui.GetId("Inside"), plUiRect(110, 140, 100, 30), "Inside"))
        ++iPopupClicks;
      ui.EndPopup();
    }

    // Drawn after the popup in code, but it must end up below it.
    ui.GetBuilder().AddRect(plUiRect(500, 500, 20, 20), mainInk);
    if (ui.Button(ui.GetId("Main"), plUiRect(400, 400, 100, 30), "Main"))
      ++iMainClicks;
  };

  h.Frame([&](plUiContext& ui) { ui.OpenPopup(popupId); });
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsPopupOpen(popupId));
  PLUI_TEST_BOOL(OverlayTestFindBatch(h.Output(), mainInk) < OverlayTestFindBatch(h.Output(), popupInk));

  // A click inside the popup reaches its widgets and keeps it open.
  h.Click(plUiVec2(150, 150), frame);
  PLUI_TEST_INT(iPopupClicks, 1);
  PLUI_TEST_BOOL(h.Ui().IsPopupOpen(popupId));

  // A click outside closes it and is used up: the button underneath does not fire.
  h.Click(plUiVec2(420, 410), frame);
  PLUI_TEST_BOOL(!h.Ui().IsPopupOpen(popupId));
  PLUI_TEST_INT(iMainClicks, 0);

  // With the popup gone, the same click reaches the button.
  h.Click(plUiVec2(420, 410), frame);
  PLUI_TEST_INT(iMainClicks, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, PopupClampsToViewport)
{
  plUiWidgetsTestHarness h;
  plUiRect placed;
  h.Frame([&](plUiContext& ui) { ui.OpenPopup(7); });
  h.Frame([&](plUiContext& ui) {
    if (ui.BeginPopup(7, plUiRect(700, 550, 200, 100)))
    {
      placed = ui.GetPopupRect();
      ui.EndPopup();
    }
  });
  PLUI_TEST_FLOAT(placed.x, 600.0f, 0.001f);
  PLUI_TEST_FLOAT(placed.y, 500.0f, 0.001f);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, EscapeClosesTopPopupOnly)
{
  plUiWidgetsTestHarness h;
  const plUiId outer = 10;
  const plUiId inner = 11;
  bool bOpenInner = false;

  auto frame = [&](plUiContext& ui) {
    if (ui.BeginPopup(outer, plUiRect(50, 50, 300, 300)))
    {
      if (bOpenInner)
      {
        ui.OpenPopup(inner);
        bOpenInner = false;
      }
      if (ui.BeginPopup(inner, plUiRect(400, 50, 200, 200)))
        ui.EndPopup();
      ui.EndPopup();
    }
  };

  h.Frame([&](plUiContext& ui) { ui.OpenPopup(outer); });
  bOpenInner = true;
  h.Frame(frame);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsPopupOpen(outer) && h.Ui().IsPopupOpen(inner));

  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(h.Ui().IsPopupOpen(outer));
  PLUI_TEST_BOOL(!h.Ui().IsPopupOpen(inner));

  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(!h.Ui().IsAnyPopupOpen());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, ModalBlocksWidgetsAndTrapsTab)
{
  plUiWidgetsTestHarness h;
  bool bModalOpen = false;
  int iMainClicks = 0;
  plUiId mainId = 0, okId = 0, cancelId = 0;

  auto frame = [&](plUiContext& ui) {
    mainId = ui.GetId("Main");
    if (ui.Button(mainId, plUiRect(10, 10, 100, 30), "Main"))
      ++iMainClicks;

    if (ui.BeginModal(ui.GetId("Dialog"), "Dialog", plUiVec2(300, 200), &bModalOpen))
    {
      const plUiRect c = ui.GetPopupContentRect();
      okId = ui.GetId("Ok");
      cancelId = ui.GetId("Cancel");
      ui.Button(okId, plUiRect(c.x, c.y, 80, 30), "OK");
      ui.Button(cancelId, plUiRect(c.x + 90, c.y, 80, 30), "Cancel");
      ui.EndModal();
    }
  };

  h.Frame(frame);
  bModalOpen = true;
  h.Frame(frame);
  h.Frame(frame);

  // The button under the backdrop ignores clicks, and the click outside the card keeps the modal open.
  h.Click(plUiVec2(50, 20), frame);
  PLUI_TEST_INT(iMainClicks, 0);
  PLUI_TEST_BOOL(bModalOpen);

  // Tab cycles through the modal's close button and its two buttons only.
  const plUiId closeId = plUiContext::MakeSubId(h.Ui().GetId("Dialog"), "##close");
  bool bVisitedOk = false;
  for (int i = 0; i < 6; ++i)
  {
    h.Key(plUiKey::Tab);
    h.Frame(frame);
    PLUI_TEST_BOOL(h.Ui().HasFocus(okId) || h.Ui().HasFocus(cancelId) || h.Ui().HasFocus(closeId));
    PLUI_TEST_BOOL(!h.Ui().HasFocus(mainId));
    bVisitedOk |= h.Ui().HasFocus(okId);
  }
  PLUI_TEST_BOOL(bVisitedOk);

  // Escape closes it through pOpen.
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(!bModalOpen);
  h.Click(plUiVec2(50, 20), frame);
  PLUI_TEST_INT(iMainClicks, 1);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, MessageBoxAndInputDialog)
{
  plUiWidgetsTestHarness h;
  plUiMessageBox box;
  plUiMessageBoxResult result = plUiMessageBoxResult::None;
  auto boxFrame = [&](plUiContext& ui) {
    const plUiMessageBoxResult r = ui.ShowMessageBox(box);
    if (r != plUiMessageBoxResult::None)
      result = r;
  };

  box.Open("Delete", "Delete the file?", plUiMessageBoxButtons::OkCancel);
  h.Frame(boxFrame);
  h.Frame(boxFrame);
  PLUI_TEST_BOOL(box.m_bOpen);

  // The first button has the focus, so Enter picks it, once.
  h.Key(plUiKey::Enter);
  h.Frame(boxFrame);
  PLUI_TEST_BOOL(result == plUiMessageBoxResult::Ok);
  PLUI_TEST_BOOL(!box.m_bOpen);
  result = plUiMessageBoxResult::None;
  h.Frame(boxFrame);
  PLUI_TEST_BOOL(result == plUiMessageBoxResult::None);

  // Escape gives No for a Yes/No box.
  box.Open("Save", "Save changes?", plUiMessageBoxButtons::YesNo);
  h.Frame(boxFrame);
  h.Key(plUiKey::Escape);
  h.Frame(boxFrame);
  PLUI_TEST_BOOL(result == plUiMessageBoxResult::No);

  plUiInputDialog dialog;
  plUiMessageBoxResult dialogResult = plUiMessageBoxResult::None;
  auto dialogFrame = [&](plUiContext& ui) {
    const plUiMessageBoxResult r = ui.ShowInputDialog(dialog);
    if (r != plUiMessageBoxResult::None)
      dialogResult = r;
  };

  dialog.Open("Rename", "New name", "");
  h.Frame(dialogFrame);
  h.Type("abc");
  h.Frame(dialogFrame);
  PLUI_TEST_STRING(dialog.m_sText, "abc");
  h.Key(plUiKey::Enter);
  h.Frame(dialogFrame);
  PLUI_TEST_BOOL(dialogResult == plUiMessageBoxResult::Ok);
  PLUI_TEST_BOOL(!dialog.m_bOpen);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, InputDialogCountsCodePoints)
{
  plUiWidgetsTestHarness h;
  plUiInputDialog dialog;
  dialog.m_uiMaxLength = 4;
  plUiMessageBoxResult result = plUiMessageBoxResult::None;
  auto frame = [&](plUiContext& ui) {
    const plUiMessageBoxResult r = ui.ShowInputDialog(dialog);
    if (r != plUiMessageBoxResult::None)
      result = r;
  };

  // The initial text is cut to m_uiMaxLength code points, not bytes: "\xC3\xA9t\xC3\xA9s" is four code points in six bytes.
  dialog.Open("Rename", "Name", "\xC3\xA9t\xC3\xA9s!");
  h.Frame(frame);
  PLUI_TEST_STRING(dialog.m_sText, "\xC3\xA9t\xC3\xA9s");

  // Typing counts code points too: after Backspace there is room for one more, of any length in bytes.
  h.Key(plUiKey::Backspace);
  h.Frame(frame);
  h.Type("\xE2\x82\xAC\xE2\x82\xAC");
  h.Frame(frame);
  PLUI_TEST_STRING(dialog.m_sText, "\xC3\xA9t\xC3\xA9\xE2\x82\xAC");

  // The text field is a plUiTextEdit, so it has undo.
  h.Key(plUiKey::Z, true);
  h.Frame(frame);
  PLUI_TEST_STRING(dialog.m_sText, "\xC3\xA9t\xC3\xA9");

  // Reopening starts again from the app's text.
  h.Key(plUiKey::Escape);
  h.Frame(frame);
  PLUI_TEST_BOOL(result == plUiMessageBoxResult::Cancel);
  dialog.Open("Rename", "Name", "ab");
  h.Frame(frame);
  PLUI_TEST_STRING(dialog.m_sText, "ab");
  h.Type("cdef");
  h.Frame(frame);
  PLUI_TEST_STRING(dialog.m_sText, "abcd");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, TooltipAppearsAfterDelay)
{
  plUiWidgetsTestHarness h;
  plUiId buttonId = 0;
  auto frame = [&](plUiContext& ui) {
    buttonId = ui.GetId("Help");
    ui.Button(buttonId, plUiRect(100, 100, 80, 30), "Help");
    ui.SetTooltip("Opens the manual");
  };

  h.MoveMouse(plUiVec2(120, 110));
  const std::uint32_t uiRedrawsBefore = h.RedrawRequests;
  h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);
  PLUI_TEST_BOOL(h.RedrawRequests > uiRedrawsBefore);

  // About 0.25 s later: still hidden.
  for (int i = 0; i < 15; ++i)
    h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);

  // Past 0.5 s it shows.
  for (int i = 0; i < 20; ++i)
    h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), buttonId);

  // A press hides it.
  h.Press();
  h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);
  h.Release();
  h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);

  // Leaving and coming back restarts the delay.
  h.MoveMouse(plUiVec2(500, 500));
  h.Frame(frame);
  h.MoveMouse(plUiVec2(120, 110));
  h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, RichTooltipWrapsItsBody)
{
  plUiWidgetsTestHarness h;
  plUiStringView sTitle = "Autosave";
  plUiStringView sBody = "Saves the note.";
  plUiId buttonId = 0;
  auto frame = [&](plUiContext& ui) {
    buttonId = ui.GetId("Save");
    ui.Button(buttonId, plUiRect(100, 100, 80, 30), "Save");
    ui.Tooltip(buttonId, sTitle, sBody);
  };
  auto hover = [&]() {
    h.MoveMouse(plUiVec2(500, 500));
    h.Frame(frame);
    h.MoveMouse(plUiVec2(120, 110));
    for (int i = 0; i < 40; ++i)
      h.Frame(frame);
  };

  // Without a body the title shows as a plain one-line tooltip.
  sBody = plUiStringView();
  hover();
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), buttonId);
  PLUI_TEST_FLOAT(h.Ui().GetShownTooltipRect().height, 24.0f, 0.01f);

  // A short body: the card is as wide as the body, 13 glyphs of 6 px and 2 spaces of 3 px at size 12, plus the padding.
  sBody = "Saves the note.";
  hover();
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), buttonId);
  const plUiRect shortRect = h.Ui().GetShownTooltipRect();
  PLUI_TEST_FLOAT(shortRect.width, 84.0f + 20.0f, 0.01f);
  PLUI_TEST_BOOL(shortRect.height > 24.0f);

  // A long body wraps: the card stays within the theme's width and grows taller.
  sBody = "Saves the note a moment after the last change, and again when the window loses the focus or closes.";
  hover();
  const plUiRect longRect = h.Ui().GetShownTooltipRect();
  PLUI_TEST_BOOL(longRect.width <= h.GetTheme().m_fTooltipMaxWidth + 0.01f);
  PLUI_TEST_BOOL(longRect.height > shortRect.height);

  // Leaving hides it and clears the rect.
  h.MoveMouse(plUiVec2(500, 500));
  h.Frame(frame);
  PLUI_TEST_INT(h.Ui().GetShownTooltipOwner(), 0);
  PLUI_TEST_FLOAT(h.Ui().GetShownTooltipRect().width, 0.0f, 0.01f);
}
