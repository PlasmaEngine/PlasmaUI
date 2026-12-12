// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiTypes.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiApp/UiAppPlatform.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>
#include <UiShowcase/Content/ShowcaseSampleData.h>

// Windows: on the left the window of a made-up notes app, with a title bar, a menu bar, a toolbar, a note list with a
// context menu, closable tabs, two splitters, a board of cards in a 2D scroll area, a details pane and a status bar.
// On the right a column of dialog launchers, tooltips, links and the layout helpers. The app's commands live in an
// action registry, so its menus, its toolbar and the shortcuts share them.

namespace
{
  using ShowcaseSampleData::kNotebooks;
  using ShowcaseSampleData::kNotes;

  static_assert(PLUI_ARRAY_SIZE(ShowcaseSampleData::kNotes) == WindowsView::kWinNoteCount);

  constexpr std::uint32_t kWinNoteCount = WindowsView::kWinNoteCount;
  constexpr std::uint32_t kWinInboxNote = 0; ///< stays open and cannot be deleted
  constexpr std::uint32_t kWinCardCount = WindowsView::kWinCardCount;

  // Page
  constexpr float kWinColumnGap = 40.0f;
  constexpr float kWinSectionBody = 32.0f; ///< from the top of a section header to the section's content
  constexpr float kWinCaptionGap = 10.0f;
  constexpr float kWinCaptionHeight = 16.0f;
  constexpr float kWinSectionGapMin = 12.0f;
  constexpr float kWinSectionGapMax = 30.0f;

  // The sample window
  constexpr float kWinTitleHeight = 28.0f;
  constexpr float kWinMenuHeight = 28.0f;
  constexpr float kWinToolbarHeight = 36.0f;
  constexpr float kWinTabBarHeight = 32.0f;
  constexpr float kWinStatusHeight = 24.0f;
  constexpr float kWinListHeaderHeight = 34.0f;
  constexpr float kWinNoteRowHeight = 44.0f;
  constexpr float kWinDetailsTabHeight = 28.0f;
  constexpr float kWinSidebarMin = 150.0f;
  constexpr float kWinSidebarMax = 220.0f; ///< the widest the note list starts at
  constexpr float kWinDocumentMin = 240.0f;
  constexpr float kWinBoardMin = 96.0f;
  constexpr float kWinDetailsMin = 96.0f;
  constexpr float kWinDetailsDefault = 132.0f;

  // The board is an endless canvas, as in a node editor: the note's card on the left, three cards beside it and two
  // more behind those, each draggable. A note opens at the home view, unzoomed with the board's origin at the pane's
  // top-left.
  const plUiVec2 kWinCardSize(148.0f, 56.0f);
  const plUiVec2 kWinCardPos[kWinCardCount] = {
    plUiVec2(24.0f, 146.0f),
    plUiVec2(220.0f, 36.0f),
    plUiVec2(220.0f, 146.0f),
    plUiVec2(220.0f, 256.0f),
    plUiVec2(440.0f, 36.0f),
    plUiVec2(440.0f, 256.0f),
  };
  const std::uint32_t kWinCardParent[kWinCardCount] = {0, 0, 0, 0, 1, 3};
  constexpr float kWinGridPitch = 24.0f;
  constexpr float kWinZoomStep = 1.25f; ///< what Zoom in and Zoom out multiply or divide by

  plUiCanvasDesc WinBoardDesc(bool bGrid)
  {
    plUiCanvasDesc desc;
    desc.m_fMinZoom = 0.25f;
    desc.m_fMaxZoom = 3.0f;
    desc.m_fGridPitch = bGrid ? kWinGridPitch : 0.0f;
    return desc;
  }

  // The side column: heights of the sections whose content does not depend on the width.
  constexpr float kWinButtonHeight = 30.0f;
  constexpr float kWinDialogsHeight = kWinSectionBody + kWinButtonHeight * 3.0f + 16.0f + 10.0f + 16.0f;
  constexpr float kWinTooltipsHeight = kWinSectionBody + kWinButtonHeight + 8.0f + 16.0f;
  constexpr float kWinLayoutCell = 22.0f;
  constexpr float kWinLayoutGap = 6.0f;
  constexpr float kWinLayoutBlockGap = 12.0f;
  constexpr float kWinLayoutsHeight = kWinSectionBody + kWinLayoutCell * 5.0f + kWinLayoutGap * 2.0f + kWinLayoutBlockGap * 2.0f;
  constexpr float kWinLayoutsCaption = 26.0f;

  const char* const kWinSorts[] = {"Recent first", "A to Z"};

  plUiStringView WinCardTitle(const WindowsView& view, std::uint32_t uiNote, std::uint32_t uiCard)
  {
    if (uiCard == 0)
      return view.m_sWinNoteTitle[uiNote];
    return kNotes[uiNote].m_Cards[uiCard - 1].m_szTitle;
  }

  /// A card's rect on the board, where it was last dragged to.
  plUiRect WinCardRect(const WindowsView& view, std::uint32_t uiNote, std::uint32_t uiCard)
  {
    const plUiVec2 v = view.m_vWinCardPos[uiNote][uiCard];
    return plUiRect(v.x, v.y, kWinCardSize.x, kWinCardSize.y);
  }

  /// The rect around all of a note's cards, on the board.
  plUiRect WinCardBounds(const WindowsView& view, std::uint32_t uiNote)
  {
    plUiRect bounds = WinCardRect(view, uiNote, 0);
    for (std::uint32_t uiCard = 1; uiCard < kWinCardCount; ++uiCard)
      bounds.ExpandToInclude(WinCardRect(view, uiNote, uiCard));
    return bounds;
  }

  /// The accent mixed into the surface behind it: fStrength 1 for a selected row, less for quieter marks.
  plUiColor8 WinAccentTint(const plUiTheme& T, const plUiColor8& behind, float fStrength = 1.0f)
  {
    return plUiTheme::Mix(behind, T.m_Accent, (T.m_bLight ? 0.14f : 0.22f) * fStrength);
  }

  /// A layout demo cell. Fixed cells are quiet boxes; cells that stretch or span carry the accent.
  void DrawWinLayoutCell(plUiContext& ref_ui, const plUiRect& rect, plUiStringView sLabel, bool bFlexible)
  {
    const plUiTheme& T = ref_ui.GetTheme();
    plUiDrawBuilder& b = ref_ui.GetBuilder();
    if (bFlexible)
    {
      b.AddRect(rect, WinAccentTint(T, T.m_Field, 0.6f), plUiTheme::Slant(5.0f));
    }
    else
    {
      b.AddRect(rect, T.m_Surface, plUiTheme::Slant(5.0f));
      b.AddRectOutline(rect, T.m_Line, 1.0f, plUiTheme::Slant(5.0f));
    }
    ref_ui.Label(plUiFontSlot::Mono, rect, sLabel, 11.0f, bFlexible ? T.m_AccentInk : T.m_TextFaint, plUiTextHAlign::Center);
  }

  /// Lays text and links out as one paragraph, word by word, into cached local items wrapped at w.
  struct WinTextFlow
  {
    WinTextFlow(plUiContext& ref_ui, float w, plUiArray<WindowsView::WinLinkFlowItem>& out_items)
      : m_Ui(ref_ui)
      , m_Items(out_items)
      , m_fRight(w)
    {
      m_Items.clear();
      m_fSpace = ref_ui.MeasureTextWidth(plUiFontSlot::Body, "a a", kSize) - ref_ui.MeasureTextWidth(plUiFontSlot::Body, "aa", kSize);
    }

    void Text(plUiStringView sText, WindowsView::WinLinkFlowItem::Kind kind)
    {
      m_bSpace |= sText.starts_with(" ");

      plUiSmallArray<plUiStringView, 16> words;
      plUiSplit(std::string_view(sText.data(), sText.size()), words, {" "});
      for (std::uint32_t i = 0; i < words.size(); ++i)
      {
        const plUiRect r = Place(m_Ui.MeasureTextWidth(plUiFontSlot::Body, words[i], kSize));
        m_Items.push_back({r, words[i], kind});
        m_bSpace = i + 1 < words.size();
      }

      m_bSpace |= sText.ends_with(" ");
    }

    /// A link, kept on one line.
    void Link(plUiStringView sText, WindowsView::WinLinkFlowItem::Kind kind)
    {
      const plUiRect r = Place(m_Ui.MeasureTextWidth(plUiFontSlot::Body, sText, kSize) + 1.0f);
      m_Items.push_back({r, sText, kind});
    }

    void NewLine(float fGap = 0.0f)
    {
      m_fX = 0.0f;
      m_fY += kLineHeight + fGap;
      m_bSpace = false;
    }

    float GetHeight() const { return m_fY + kLineHeight; }

    static constexpr float kSize = 13.0f;
    static constexpr float kLineHeight = 20.0f;

  private:
    plUiRect Place(float fWidth)
    {
      const float fSpace = m_bSpace && m_fX > 0.0f ? m_fSpace : 0.0f;
      if (m_fX > 0.0f && m_fX + fSpace + fWidth > m_fRight)
        NewLine();
      else
        m_fX += fSpace;

      const plUiRect r(m_fX, m_fY, fWidth, kLineHeight);
      m_fX += fWidth;
      m_bSpace = false;
      return r;
    }

    plUiContext& m_Ui;
    plUiArray<WindowsView::WinLinkFlowItem>& m_Items;
    float m_fRight;
    float m_fX = 0.0f;
    float m_fY = 0.0f;
    float m_fSpace = 4.0f;
    bool m_bSpace = false;
  };
} // namespace

// --- commands ---

void WindowsView::RegisterWindowActions()
{
  for (std::uint32_t i = 0; i < kWinNoteCount; ++i)
  {
    m_sWinNoteTitle[i] = kNotes[i].m_szTitle;
    for (std::uint32_t uiCard = 0; uiCard < kWinCardCount; ++uiCard)
      m_vWinCardPos[i][uiCard] = kWinCardPos[uiCard];
  }

  auto report = [this](const char* szText) { return plUiFunction<void()>([this, szText]() { m_sLastResult = szText; }); };

  // File
  m_WinActions.Add("note.new", "New note", plUiShortcut(plUiKey::N, plUiModifiers::Ctrl()), report("New note"));
  m_WinActions.Add("note.open", "Open...", plUiShortcut(plUiKey::O, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() { OpenFileFromAction(); }));
  m_WinActions.Add("note.folder", "Choose notes folder...", plUiShortcut(plUiKey::O, plUiModifiers::Ctrl() | plUiModifiers::Shift()), plUiFunction<void()>([this]() { ChooseFolderFromAction(); }));
  m_WinActions.Add("note.close", "Close note", plUiShortcut(plUiKey::W, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() { CloseNote(m_uiWinOpenNote); }));
  m_WinActions.Add("note.closeothers", "Close other notes...", plUiShortcut(), plUiFunction<void()>([this]() { AskToCloseOtherNotes(); }));

  // Edit
  m_WinActions.Add("edit.undo", "Undo delete", plUiShortcut(plUiKey::Z, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() {
    if (m_uiWinLastDeleted == plUiInvalidIndex)
      return;
    const std::uint32_t uiNote = m_uiWinLastDeleted;
    m_bWinNoteDeleted[uiNote] = false;
    m_uiWinLastDeleted = plUiInvalidIndex;
    OpenNote(uiNote);
    m_sLastResult = plUiString8::Format("Brought back {}", m_sWinNoteTitle[uiNote]);
  }));
  m_WinActions.Add("edit.copy", "Copy title", plUiShortcut(plUiKey::C, plUiModifiers::Ctrl() | plUiModifiers::Shift()), plUiFunction<void()>([this]() {
    m_Ui.GetPlatformServices().SetClipboardText(m_sWinNoteTitle[m_uiWinListNote]);
    m_sLastResult = plUiString8::Format("Copied the title {}", m_sWinNoteTitle[m_uiWinListNote]);
  }));
  m_WinActions.Add("edit.find", "Find in notes", plUiShortcut(plUiKey::F, plUiModifiers::Ctrl()), report("Find in notes"));

  // View
  plUiAction& details = m_WinActions.Add("view.details", "Details pane", plUiShortcut(plUiKey::Grave, plUiModifiers::Ctrl()));
  details.m_bCheckable = true;
  details.m_bChecked = true;
  plUiAction& grid = m_WinActions.Add("view.grid", "Dot grid");
  grid.m_bCheckable = true;
  grid.m_bChecked = true;
  m_WinActions.Add("view.reset", "Reset layout", plUiShortcut(), plUiFunction<void()>([this]() {
    m_fWinSidebar = -1.0f;
    m_fWinDetails = -1.0f;
    m_sLastResult = "Layout reset";
  }));

  // Zooming from the menu or keys keeps the middle of the board still; the wheel zooms about the mouse instead.
  auto zoomBy = [this](float fFactor) {
    return plUiFunction<void()>([this, fFactor]() {
      plUiContext::ZoomCanvas(m_WinBoard, m_WinBoard.m_fZoom * fFactor, m_vWinBoardView * 0.5f, WinBoardDesc(false));
    });
  };
  m_WinActions.Add("view.zoomin", "Zoom in", plUiShortcut(plUiKey::Equals, plUiModifiers::Ctrl()), zoomBy(kWinZoomStep));
  m_WinActions.Add("view.zoomout", "Zoom out", plUiShortcut(plUiKey::Minus, plUiModifiers::Ctrl()), zoomBy(1.0f / kWinZoomStep));
  m_WinActions.Add("view.actual", "Actual size", plUiShortcut(plUiKey::Key0, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() {
    plUiContext::ZoomCanvas(m_WinBoard, 1.0f, m_vWinBoardView * 0.5f, WinBoardDesc(false));
  }));
  m_WinActions.Add("view.fit", "Fit cards", plUiShortcut(plUiKey::Key1, plUiModifiers::Shift()), plUiFunction<void()>([this]() {
    plUiContext::FrameCanvas(m_WinBoard, WinCardBounds(*this, m_uiWinOpenNote), m_vWinBoardView, 32.0f, WinBoardDesc(false));
  }));
  m_WinActions.Add("view.arrange", "Arrange cards", plUiShortcut(), plUiFunction<void()>([this]() {
    for (std::uint32_t uiCard = 0; uiCard < kWinCardCount; ++uiCard)
      m_vWinCardPos[m_uiWinOpenNote][uiCard] = kWinCardPos[uiCard];
    m_sLastResult = "Cards back in their places";
  }));

  // Note
  m_WinActions.Add("note.done", "Mark as done", plUiShortcut(plUiKey::D, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() {
    m_bWinNoteDone[m_uiWinListNote] = m_WinActions.Find("note.done")->m_bChecked;
    m_sLastResult = m_bWinNoteDone[m_uiWinListNote] ? plUiString8::Format("Marked {} as done", m_sWinNoteTitle[m_uiWinListNote]) : plUiString8::Format("Marked {} as open", m_sWinNoteTitle[m_uiWinListNote]);
  })).m_bCheckable = true;
  m_WinActions.Add("note.rename", "Rename...", plUiShortcut(plUiKey::F2), plUiFunction<void()>([this]() { AskToRenameNote(m_uiWinListNote); }));
  m_WinActions.Add("card.next", "Next card", plUiShortcut(plUiKey::F8), plUiFunction<void()>([this]() { SelectCard((m_uiWinCard + 1) % kWinCardCount); }));
  m_WinActions.Add("card.previous", "Previous card", plUiShortcut(plUiKey::F8, plUiModifiers::Shift()), plUiFunction<void()>([this]() { SelectCard((m_uiWinCard + kWinCardCount - 1) % kWinCardCount); }));
  m_WinActions.Add("note.preferences", "Preferences...", plUiShortcut(plUiKey::Comma, plUiModifiers::Ctrl()), plUiFunction<void()>([this]() { m_bModalOpen = true; }));
  m_WinActions.Add("note.delete", "Delete note...", plUiShortcut(plUiKey::Delete), plUiFunction<void()>([this]() { AskToDeleteNote(m_uiWinListNote); }));

  // Help
  m_WinActions.Add("help.keys", "Keyboard shortcuts", plUiShortcut(plUiKey::F1), report("Keyboard shortcuts"));
  m_WinActions.Add("help.about", "About Notes", plUiShortcut(), plUiFunction<void()>([this]() {
    m_bWinMessageClosesNotes = false;
    m_MessageBox.Open("About Notes", "Notes is a made-up app. Its window, menus and dialogs are drawn with Plasma UI.", plUiMessageBoxButtons::Ok);
  }));
}

void WindowsView::UpdateWindowActions()
{
  // The Inbox stays: it cannot be closed or deleted.
  m_WinActions.Find("note.close")->m_bEnabled = m_uiWinOpenNote != kWinInboxNote;
  m_WinActions.Find("note.delete")->m_bEnabled = m_uiWinListNote != kWinInboxNote;
  m_WinActions.Find("edit.undo")->m_bEnabled = m_uiWinLastDeleted != plUiInvalidIndex;
  m_WinActions.Find("note.done")->m_bChecked = m_bWinNoteDone[m_uiWinListNote];
}

void WindowsView::OpenNote(std::uint32_t uiNote)
{
  if (m_bWinNoteDeleted[uiNote])
    return;

  m_bWinNoteClosed[uiNote] = false;
  m_uiWinListNote = uiNote;
  if (m_uiWinOpenNote == uiNote)
    return;

  // Another note shows its board from the start.
  m_uiWinOpenNote = uiNote;
  m_uiWinCard = 1;
  m_WinBoard = plUiCanvasState();
}

void WindowsView::CloseNote(std::uint32_t uiNote)
{
  if (uiNote == kWinInboxNote)
    return;

  m_bWinNoteClosed[uiNote] = true;
  if (m_uiWinOpenNote != uiNote)
    return;

  // The nearest open note before it takes over; the Inbox is always there.
  for (std::uint32_t i = uiNote; i-- > 0;)
  {
    if (!m_bWinNoteClosed[i] && !m_bWinNoteDeleted[i])
    {
      OpenNote(i);
      return;
    }
  }
}

void WindowsView::DeleteNote(std::uint32_t uiNote)
{
  if (uiNote == kWinInboxNote)
    return;

  CloseNote(uiNote);
  m_bWinNoteDeleted[uiNote] = true;
  m_uiWinLastDeleted = uiNote;
  if (m_uiWinListNote == uiNote)
    m_uiWinListNote = m_uiWinOpenNote;
  m_sLastResult = plUiString8::Format("Deleted {}. Undo brings it back.", m_sWinNoteTitle[uiNote]);
}

void WindowsView::RestoreNotes()
{
  std::uint32_t uiRestored = 0;
  for (bool& bDeleted : m_bWinNoteDeleted)
  {
    uiRestored += bDeleted ? 1 : 0;
    bDeleted = false;
  }
  m_uiWinLastDeleted = plUiInvalidIndex;
  m_sLastResult = uiRestored == 1 ? plUiString8::Format("Restored {} note", uiRestored) : plUiString8::Format("Restored {} notes", uiRestored);
}

void WindowsView::SelectCard(std::uint32_t uiCard)
{
  m_uiWinCard = uiCard;
  m_uiWinDetailsTab = 0;

  // The board pans the least it must to show the card with some room around it.
  plUiRect card = WinCardRect(*this, m_uiWinOpenNote, uiCard);
  card.Grow(20.0f / m_WinBoard.m_fZoom);
  plUiContext::PanCanvasToShow(m_WinBoard, card, m_vWinBoardView);
}

void WindowsView::AskToDeleteNote(std::uint32_t uiNote)
{
  // The Inbox cannot go, so a launcher falls back to the first note that can.
  if (uiNote == kWinInboxNote || m_bWinNoteDeleted[uiNote])
  {
    uiNote = plUiInvalidIndex;
    for (std::uint32_t i = kWinInboxNote + 1; i < kWinNoteCount && uiNote == plUiInvalidIndex; ++i)
    {
      if (!m_bWinNoteDeleted[i])
        uiNote = i;
    }
  }

  if (uiNote == plUiInvalidIndex)
  {
    m_sLastResult = "Only the Inbox is left, and it cannot be deleted";
    return;
  }

  m_uiWinDeleteTarget = uiNote;
  m_bConfirmOpen = true;
}

void WindowsView::AskToRenameNote(std::uint32_t uiNote)
{
  m_uiWinRenameTarget = uiNote;
  m_InputDialog.Open("Rename note", "Title", m_sWinNoteTitle[uiNote]);
}

void WindowsView::AskToCloseOtherNotes()
{
  std::uint32_t uiOthers = 0;
  for (std::uint32_t i = kWinInboxNote + 1; i < kWinNoteCount; ++i)
    uiOthers += (i != m_uiWinOpenNote && !m_bWinNoteClosed[i] && !m_bWinNoteDeleted[i]) ? 1 : 0;

  m_bWinMessageClosesNotes = uiOthers > 0;
  if (uiOthers == 0)
  {
    m_MessageBox.Open("No other notes are open", "Open a note from the list, then close the others from here.", plUiMessageBoxButtons::Ok);
    return;
  }

  plUiString sText;
  sText = uiOthers == 1 ? plUiString8::Format("{} note closes. It stays in the list, so you can open it again.", uiOthers) : plUiString8::Format("{} notes close. They stay in the list, so you can open them again.", uiOthers);
  m_MessageBox.Open("Close the other notes?", sText, plUiMessageBoxButtons::OkCancel);
}

void WindowsView::OpenFileFromAction()
{
  // Snapshots and headless runs never show the operating system's dialogs.
  if (m_Showcase.m_bHeadless)
  {
    m_sLastResult = "Open file is skipped in a snapshot";
    return;
  }

  const plUiFileFilter filters[] = {{"Notes", "*.note"}, {"Text files", "*.txt;*.md"}, {"All files", "*.*"}};
  plUiFileDialogDesc desc;
  desc.m_sTitle = "Open a note";
  desc.m_Filters = std::span(filters);

  plUiArray<plUiString> paths;
  if (plUiPlatformShell::OpenFileDialog(m_Showcase.m_App.GetWindow().GetNativeHandle(), desc, paths) && !paths.empty())
    m_sLastResult = plUiString8::Format("Chose the file {}", plUiPath::GetFileNameAndExtension(paths[0]));
  else
    m_sLastResult = "Open file cancelled";
}

void WindowsView::ChooseFolderFromAction()
{
  if (m_Showcase.m_bHeadless)
  {
    m_sLastResult = "Choose folder is skipped in a snapshot";
    return;
  }

  plUiFileDialogDesc desc;
  desc.m_sTitle = "Choose the notes folder";

  plUiString sPath;
  if (plUiPlatformShell::PickFolderDialog(m_Showcase.m_App.GetWindow().GetNativeHandle(), desc, sPath))
    m_sLastResult = plUiString8::Format("Chose the folder {}", sPath);
  else
    m_sLastResult = "Choose folder cancelled";
}

// --- the page ---

void WindowsView::Draw(const plUiRect& area)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const plUiRect inner = plUiLayout::Inset(area, ShowcaseLayout::kPageMargin, 24.0f);

  // The side column takes about a third; the window gets the rest.
  const float fSideW = plUiMath::Clamp(plUiMath::Round(inner.width * 0.3f), 300.0f, 360.0f);
  const plUiRect side(inner.Right() - fSideW, inner.y, fSideW, inner.height);
  const float fWindowW = side.x - kWinColumnGap - inner.x;

  // The app's commands answer their shortcuts while the page is shown and no dialog is up.
  UpdateWindowActions();
  if (!m_Ui.IsAnyPopupOpen())
    m_Ui.ProcessShortcuts(m_WinActions);

  // Snapshot overlays: the dialogs open on the first frame. The menus open where they are drawn.
  if (m_Showcase.m_uiOverlayFrame == 0)
  {
    switch (m_Showcase.m_Overlay)
    {
      case ShowcaseOverlay::Modal: m_bModalOpen = true; break;
      case ShowcaseOverlay::Confirm: AskToDeleteNote(m_uiWinListNote); break;
      case ShowcaseOverlay::Message: AskToCloseOtherNotes(); break;
      case ShowcaseOverlay::Input: AskToRenameNote(m_uiWinListNote); break;
      default: break;
    }
  }

  m_Ui.SectionHeader(inner.x, inner.y, fWindowW, "SAMPLE WINDOW");
  const plUiRect frame(inner.x, inner.y + kWinSectionBody, fWindowW, inner.height - kWinSectionBody - kWinCaptionGap - kWinCaptionHeight);
  DrawSampleWindow(frame);

  // What to try, in as many words as fit on the line.
  const char* const szHints[] = {
    "Drag the board to pan it, the wheel to zoom, a card to move it. Double-click a splitter to reset it. Right-click a note. Alt opens the menus.",
    "Drag the board to pan, the wheel to zoom, a card to move it. Drag a splitter. Right-click a note.",
    "Drag to pan, wheel to zoom, drag cards. Right-click a note.",
  };
  plUiStringView sHint = szHints[PLUI_ARRAY_SIZE(szHints) - 1];
  for (const char* szHint : szHints)
  {
    if (m_Ui.MeasureTextWidth(plUiFontSlot::Body, szHint, 12.0f) <= fWindowW)
    {
      sHint = szHint;
      break;
    }
  }
  m_Ui.Label(plUiFontSlot::Body, plUiRect(inner.x, frame.Bottom() + kWinCaptionGap, fWindowW, kWinCaptionHeight), sHint, 12.0f, T.m_TextFaint);

  DrawWindowsSideColumn(side);
}

void WindowsView::DrawWindowsSideColumn(const plUiRect& column)
{
  // The four sections share the spare height as even gaps. A short window drops the layouts' caption first, then
  // tightens the gaps, and hides the layouts when they would not fit at all.
  const float fLinksH = DrawLinkSamples(column.x, column.y, column.width, false);
  const float fContent = kWinDialogsHeight + kWinTooltipsHeight + fLinksH + kWinLayoutsHeight;
  const bool bCaption = column.height >= fContent + kWinLayoutsCaption + kWinSectionGapMin * 3.0f * 1.5f;
  const float fGap = plUiMath::Clamp((column.height - fContent - (bCaption ? kWinLayoutsCaption : 0.0f)) / 3.0f, kWinSectionGapMin, kWinSectionGapMax);

  float y = column.y;
  y += DrawDialogLaunchers(column.x, y, column.width) + fGap;
  y += DrawTooltipSamples(column.x, y, column.width) + fGap;
  y += DrawLinkSamples(column.x, y, column.width, true) + fGap;
  if (y + kWinLayoutsHeight <= column.Bottom() + 0.5f)
    DrawLayoutSamples(column.x, y, column.width, bCaption);
}

// --- the sample window ---

void WindowsView::DrawSampleWindow(const plUiRect& frame)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const plUiVec4 vRadii = plUiTheme::Slant(8.0f);

  b.AddShadow(frame, T.m_Shadow, 24.0f, plUiVec2(0.0f, 8.0f), vRadii);
  b.AddRect(frame, T.m_Field, vRadii);

  const plUiRect win = plUiLayout::Inset(frame, 1.0f);
  b.PushClip(win);

  plUiLayout::VStack rows(win, 0.0f);
  const plUiRect title = rows.Take(kWinTitleHeight);
  const plUiRect menu = rows.Take(kWinMenuHeight);
  const plUiRect toolbar = rows.Take(kWinToolbarHeight);
  const plUiRect status(win.x, win.Bottom() - kWinStatusHeight, win.width, kWinStatusHeight);
  const plUiRect body(win.x, toolbar.Bottom(), win.width, plUiMath::Max(0.0f, status.y - toolbar.Bottom()));

  // Title bar: the open note and the app's name.
  {
    b.AddRect(title, T.m_Surface, plUiVec4(1.0f, 7.0f, 0.0f, 0.0f));
    b.AddPath(plUiIcons::kFile, plUiRect(title.x + 12.0f, title.y + 8.0f, 12.0f, 12.0f), T.m_AccentInk);

    char szTitle[128];
    const plUiStringView sTitle = plUiString8::FormatTo(szTitle, "{} - Notes", m_sWinNoteTitle[m_uiWinOpenNote]);
    m_Ui.ElideText(plUiFontSlot::SemiBold, sTitle, 12.0f, title.width - 44.0f, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(title.x + 32.0f, title.y + 1.0f, title.width - 44.0f, title.height), m_sWinScratchFitted, 12.0f, T.m_TextDim);
  }

  DrawSampleMenus(menu);
  DrawSampleToolbar(toolbar);

  // The note list beside the open note. The splitter keeps both wide enough to use.
  const float fSidebarDefault = plUiMath::Clamp(plUiMath::Round(body.width * 0.28f), kWinSidebarMin, kWinSidebarMax);
  if (m_fWinSidebar < 0.0f)
    m_fWinSidebar = fSidebarDefault;

  const plUiSplitterResult sidebarSplit = m_Ui.Splitter(m_Ui.GetId("WinSidebarSplit"), body, m_fWinSidebar,
    {.m_bVertical = true, .m_fMinA = kWinSidebarMin, .m_fMinB = kWinDocumentMin, .m_fDefaultSplit = fSidebarDefault});
  const plUiRect sidebar = sidebarSplit.m_A;
  const plUiRect document = sidebarSplit.m_B;

  // The list's surface runs up to the splitter's line.
  b.AddRect(plUiRect(sidebar.x, sidebar.y, sidebar.width + T.m_fSplitterThickness * 0.5f - 0.5f, sidebar.height), T.m_Surface);
  DrawNoteList(sidebar);

  // The open notes as tabs, over the board and the details pane.
  DrawNoteTabs(plUiRect(document.x, document.y, document.width, kWinTabBarHeight));
  const plUiRect content(document.x, document.y + kWinTabBarHeight, document.width, plUiMath::Max(0.0f, document.height - kWinTabBarHeight));

  if (m_WinActions.Find("view.details")->m_bChecked)
  {
    // The splitter measures the board above it. The state keeps the details pane's height instead, so a taller
    // window gives the room to the board.
    const float fAvailable = plUiMath::Max(0.0f, content.height - T.m_fSplitterThickness);
    if (m_fWinDetails < 0.0f)
      m_fWinDetails = kWinDetailsDefault;

    float fBoard = fAvailable - m_fWinDetails;
    const plUiSplitterResult split = m_Ui.Splitter(m_Ui.GetId("WinDetailsSplit"), content, fBoard,
      {.m_fMinA = kWinBoardMin, .m_fMinB = kWinDetailsMin, .m_fDefaultSplit = fAvailable - kWinDetailsDefault});
    m_fWinDetails = fAvailable - fBoard;

    DrawNoteBoard(split.m_A);
    DrawCardDetails(split.m_B);
  }
  else
  {
    DrawNoteBoard(content);
  }

  DrawSampleStatusBar(status);

  b.PopClip();
  b.AddRectOutline(frame, T.m_LineStrong, 1.0f, vRadii);
}

void WindowsView::DrawMoveToMenu()
{
  if (!m_Ui.BeginMenu("Move to"))
    return;

  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(kNotebooks); ++i)
  {
    if (m_Ui.MenuItem(kNotebooks[i], {.m_bChecked = m_uiWinNoteNotebook[m_uiWinListNote] == i}))
    {
      m_uiWinNoteNotebook[m_uiWinListNote] = i;
      m_sLastResult = plUiString8::Format("Moved {} to {}", m_sWinNoteTitle[m_uiWinListNote], kNotebooks[i]);
    }
  }
  m_Ui.EndMenu();
}

void WindowsView::DrawSampleMenus(const plUiRect& bar)
{
  if (m_Showcase.m_Overlay == ShowcaseOverlay::Menu && m_Showcase.m_uiOverlayFrame == 0)
  {
    // The bar's titles are ids under "##MenuBar".
    m_Ui.PushId("##MenuBar");
    const plUiId noteMenu = m_Ui.GetId("Note");
    m_Ui.PopId();
    m_Ui.OpenPopup(noteMenu);
  }

  auto item = [this](const char* szAction, plUiStringView sIcon = plUiStringView()) { return m_Ui.MenuItem(*m_WinActions.Find(szAction), sIcon); };

  m_Ui.BeginMenuBar(bar);
  if (m_Ui.BeginMenu("File"))
  {
    item("note.new", plUiIcons::kPlus);
    item("note.open", plUiIcons::kFolder);
    item("note.folder");
    if (m_Ui.BeginMenu("Open recent"))
    {
      for (std::uint32_t i = kWinInboxNote + 1; i < 4; ++i)
      {
        if (m_Ui.MenuItem(m_sWinNoteTitle[i], {.m_bEnabled = !m_bWinNoteDeleted[i]}))
          OpenNote(i);
      }
      m_Ui.EndMenu();
    }
    m_Ui.MenuSeparator();
    item("note.close");
    item("note.closeothers");
    m_Ui.MenuSeparator();
    m_Ui.MenuItem("Exit", {.m_sShortcut = "Alt+F4", .m_bEnabled = false});
    m_Ui.EndMenu();
  }
  if (m_Ui.BeginMenu("Edit"))
  {
    item("edit.undo", plUiIcons::kUndo);
    m_Ui.MenuSeparator();
    item("edit.copy", plUiIcons::kCopy);
    item("edit.find", plUiIcons::kSearch);
    m_Ui.EndMenu();
  }
  if (m_Ui.BeginMenu("View"))
  {
    item("view.details");
    item("view.grid");
    m_Ui.MenuSeparator();
    item("view.zoomin");
    item("view.zoomout");
    item("view.actual");
    item("view.fit");
    item("view.arrange");
    m_Ui.MenuSeparator();
    item("view.reset");
    m_Ui.EndMenu();
  }
  m_Ui.SetNextMenuWidth(236.0f);
  if (m_Ui.BeginMenu("Note"))
  {
    item("note.done");
    item("note.rename");
    DrawMoveToMenu();
    m_Ui.MenuSeparator();
    item("card.next");
    item("card.previous");
    m_Ui.MenuSeparator();
    item("note.preferences");
    item("note.delete", plUiIcons::kTrash);
    m_Ui.EndMenu();
  }
  if (m_Ui.BeginMenu("Help"))
  {
    item("help.keys");
    m_Ui.MenuSeparator();
    item("help.about", plUiIcons::kInfo);
    m_Ui.EndMenu();
  }
  m_Ui.EndMenuBar();
}

void WindowsView::DrawSampleToolbar(const plUiRect& bar)
{
  const plUiTheme& T = m_Ui.GetTheme();
  m_Ui.GetBuilder().AddRect(bar, T.m_Surface);
  m_Ui.HLine(bar.x, bar.Bottom() - 1.0f, bar.width, T.m_Line);

  // Each button runs an action and names it, with its shortcut, in the tooltip. A null action is a separator.
  struct Tool
  {
    const char* m_szAction;
    plUiStringView m_sIcon;
  };
  const Tool tools[] = {
    {"note.new", plUiIcons::kPlus},
    {"edit.copy", plUiIcons::kCopy},
    {"note.delete", plUiIcons::kTrash},
    {nullptr, plUiStringView()},
    {"edit.undo", plUiIcons::kUndo},
    {nullptr, plUiStringView()},
    {"edit.find", plUiIcons::kSearch},
  };

  float x = bar.x + 8.0f;
  for (const Tool& tool : tools)
  {
    if (tool.m_szAction == nullptr)
    {
      m_Ui.VLine(x + 4.0f, bar.y + 11.0f, 14.0f, T.m_Line);
      x += 10.0f;
      continue;
    }

    plUiAction& action = *m_WinActions.Find(tool.m_szAction);
    m_sWinScratchTooltip.assign(action.m_sLabel);
    if (m_sWinScratchTooltip.ends_with("..."))
      m_sWinScratchTooltip.resize(m_sWinScratchTooltip.size() - 3);
    action.m_Shortcut.Format(m_sWinScratchShortcut);
    if (!m_sWinScratchShortcut.empty())
      m_sWinScratchTooltip.append(" (").append(m_sWinScratchShortcut).append(")");

    if (m_Ui.IconButton(m_Ui.GetId(tool.m_szAction), plUiRect(x, bar.y + 4.0f, 28.0f, 28.0f), {.m_sIconPath = tool.m_sIcon, .m_bDisabled = !action.m_bEnabled, .m_sTooltip = m_sWinScratchTooltip}))
      action.Trigger();
    x += 30.0f;
  }

  // The sort order of the note list, when the bar has the room.
  const float fSortW = 132.0f;
  const float fSortX = bar.Right() - 8.0f - fSortW;
  if (fSortX >= x + 12.0f)
    m_Ui.Dropdown(m_Ui.GetId("WinSort"), plUiRect(fSortX, bar.y + 4.0f, fSortW, 28.0f), std::span(kWinSorts), m_uiWinSort);
}

void WindowsView::DrawNoteList(const plUiRect& pane)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  // The notes that are not deleted: the Inbox first, the rest in the toolbar's order.
  plUiSmallArray<std::uint32_t, kWinNoteCount> order;
  for (std::uint32_t i = 0; i < kWinNoteCount; ++i)
  {
    if (m_bWinNoteDeleted[i])
      continue;

    std::uint32_t uiAt = order.size();
    if (m_uiWinSort == 1)
    {
      while (uiAt > 1 && plUiString8::CompareNoCase(m_sWinNoteTitle[order[uiAt - 1]], m_sWinNoteTitle[i]) > 0)
        --uiAt;
    }
    order.insert(order.begin() + uiAt, i);
  }

  char szCount[16];
  m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(pane.x + 14.0f, pane.y + 2.0f, pane.width - 28.0f, kWinListHeaderHeight - 2.0f), "Notes", 12.0f, T.m_TextDim);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(pane.x + 14.0f, pane.y + 2.0f, pane.width - 28.0f, kWinListHeaderHeight - 2.0f), plUiString8::FormatTo(szCount, "{}", order.size()), 11.5f, T.m_TextFaint, plUiTextHAlign::Right);

  const plUiRect list(pane.x, pane.y + kWinListHeaderHeight, pane.width, plUiMath::Max(0.0f, pane.height - kWinListHeaderHeight));
  const float fContent = order.size() * kWinNoteRowHeight + 6.0f;
  const bool bScrolls = fContent > list.height + 0.5f;
  const float fRowX = list.x + 6.0f;
  const float fRowW = list.width - 12.0f - (bScrolls ? 6.0f : 0.0f);

  float y = m_Ui.BeginScrollArea(m_Ui.GetId("WinNoteList"), list, fContent, m_fWinListScroll, {.m_bFrame = false}).y;
  m_Ui.PushId("WinNotes");
  char szMeta[64];
  for (std::uint32_t uiNote : order)
  {
    const plUiRect row(fRowX, y, fRowW, kWinNoteRowHeight - 2.0f);
    y += kWinNoteRowHeight;

    // A click opens the note. A right press selects it, so the context menu acts on the row under the mouse.
    bool bHovered = false;
    if (m_Ui.ButtonBehavior(m_Ui.GetId(static_cast<std::uint64_t>(uiNote)), row, &bHovered))
      OpenNote(uiNote);
    if (bHovered && m_Ui.GetInput().WasButtonPressed(plUiMouseButton::Right))
      m_uiWinListNote = uiNote;

    const bool bSelected = uiNote == m_uiWinListNote;
    if (bSelected)
    {
      b.AddRect(row, WinAccentTint(T, T.m_Surface), plUiTheme::Slant(6.0f));
      m_vWinContextSpot = plUiVec2(row.x + plUiMath::Min(96.0f, row.width * 0.6f), row.y + row.height * 0.5f);
    }
    else if (bHovered)
    {
      b.AddRect(row, T.m_RowHover, plUiTheme::Slant(6.0f));
    }

    // The icon tells the Inbox, a note and a note that is done apart.
    const bool bDone = m_bWinNoteDone[uiNote];
    const plUiStringView sIcon = bDone ? plUiIcons::kCheck : (uiNote == kWinInboxNote ? plUiIcons::kHome : plUiIcons::kFile);
    b.AddPath(sIcon, plUiRect(row.x + 10.0f, row.y + 7.0f, 12.0f, 12.0f), bSelected ? T.m_AccentInk : T.m_TextFaint);

    const float fTextX = row.x + 31.0f;
    const float fTextW = plUiMath::Max(0.0f, row.Right() - 8.0f - fTextX);
    m_Ui.ElideText(bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body, m_sWinNoteTitle[uiNote], 13.0f, fTextW, m_sWinScratchFitted);
    m_Ui.Label(bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(fTextX, row.y + 3.0f, fTextW, 20.0f), m_sWinScratchFitted, 13.0f,
      bDone ? T.m_TextFaint : (bSelected ? T.m_Text : T.m_TextDim));

    const plUiStringView sMeta = plUiString8::FormatTo(szMeta, "{}, {} cards", kNotes[uiNote].m_szEdited, kWinCardCount - 1);
    m_Ui.ElideText(plUiFontSlot::Body, sMeta, 11.5f, fTextW, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(fTextX, row.y + 21.0f, fTextW, 16.0f), m_sWinScratchFitted, 11.5f, T.m_TextFaint);
  }
  m_Ui.PopId();
  m_Ui.EndScrollArea();

  // The rows' context menu.
  const plUiId contextId = m_Ui.GetId("WinNoteContext");
  if (m_Showcase.m_Overlay == ShowcaseOverlay::Context && m_Showcase.m_uiOverlayFrame == 0)
    m_Ui.OpenPopup(contextId);

  auto item = [this](const char* szAction, plUiStringView sIcon = plUiStringView()) { return m_Ui.MenuItem(*m_WinActions.Find(szAction), sIcon); };

  m_Ui.SetNextMenuWidth(224.0f);
  if (m_Ui.BeginContextMenu(contextId, plUiRect(list.x, list.y, list.width, plUiMath::Min(list.height, fContent))))
  {
    if (m_Ui.MenuItem("Open", {.m_sShortcut = "Enter", .m_sIconPath = plUiIcons::kFile}))
      OpenNote(m_uiWinListNote);
    m_Ui.MenuItem("Open in a new window", {.m_bEnabled = false});
    m_Ui.MenuSeparator();
    item("note.rename");
    item("edit.copy", plUiIcons::kCopy);
    item("note.done");
    DrawMoveToMenu();
    m_Ui.MenuSeparator();
    item("note.delete", plUiIcons::kTrash);
    m_Ui.EndContextMenu();
  }
}

void WindowsView::DrawNoteTabs(const plUiRect& bar)
{
  // The notes that are open, in list order. The Inbox carries its card count and has no close button.
  char szBadge[16];
  const plUiStringView sBadge = plUiString8::FormatTo(szBadge, "{}", kWinCardCount - 1);

  plUiSmallArray<plUiTabItem, kWinNoteCount> items;
  plUiSmallArray<std::uint32_t, kWinNoteCount> notes;
  std::uint32_t uiSelected = 0;
  for (std::uint32_t i = 0; i < kWinNoteCount; ++i)
  {
    if (m_bWinNoteClosed[i] || m_bWinNoteDeleted[i])
      continue;
    if (i == m_uiWinOpenNote)
      uiSelected = items.size();

    plUiTabItem& item = items.emplace_back();
    item.m_sLabel = m_sWinNoteTitle[i];
    item.m_bClosable = i != kWinInboxNote;
    if (i == kWinInboxNote)
      item.m_sBadge = sBadge;
    notes.push_back(i);
  }

  std::uint32_t uiClosed = plUiInvalidIndex;
  if (m_Ui.TabBar(m_Ui.GetId("WinTabs"), bar, items, uiSelected, &uiClosed))
    OpenNote(notes[uiSelected]);
  if (uiClosed != plUiInvalidIndex)
    CloseNote(notes[uiClosed]);
}

void WindowsView::DrawNoteBoard(const plUiRect& pane)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const ShowcaseSampleData::Note& note = kNotes[m_uiWinOpenNote];

  const plUiCanvas canvas = m_Ui.BeginCanvas(m_Ui.GetId("WinBoard"), pane, m_WinBoard, WinBoardDesc(m_WinActions.Find("view.grid")->m_bChecked));
  m_vWinBoardView = plUiVec2(canvas.m_View.width, canvas.m_View.height);
  const float z = canvas.m_fZoom;
  plUiVec2* pCardPos = m_vWinCardPos[m_uiWinOpenNote];

  // The cards first take the mouse, top card last drawn first, so a press goes to the card on top and a drag moves it
  // this frame before anything is drawn where it was.
  m_Ui.PushId("WinCards");
  bool bHovered[kWinCardCount] = {};
  bool bDragging[kWinCardCount] = {};
  for (std::uint32_t i = kWinCardCount; i-- > 0;)
  {
    // A press selects without panning, so the card stays under the mouse for a drag.
    if (m_Ui.CanvasNode(m_Ui.GetId(static_cast<std::uint64_t>(i)), pCardPos[i], kWinCardSize, &bHovered[i], &bDragging[i]))
    {
      m_uiWinCard = i;
      m_uiWinDetailsTab = 0;
    }
  }
  m_Ui.PopId();

  // Connectors from each card to the one it hangs off. The selected card's connector takes the accent.
  for (std::uint32_t uiCard = 1; uiCard < kWinCardCount; ++uiCard)
  {
    const plUiRect from = canvas.ToScreen(WinCardRect(*this, m_uiWinOpenNote, kWinCardParent[uiCard]));
    const plUiRect to = canvas.ToScreen(WinCardRect(*this, m_uiWinOpenNote, uiCard));
    b.AddCurve(plUiVec2(from.Right(), from.y + from.height * 0.5f), plUiVec2(to.x, to.y + to.height * 0.5f), uiCard == m_uiWinCard ? T.m_AccentInk : T.m_LineStrong,
      plUiMath::Max(1.0f, 1.5f * z));
  }

  char szCards[32];
  for (std::uint32_t uiCard = 0; uiCard < kWinCardCount; ++uiCard)
  {
    const plUiRect r = canvas.ToScreen(WinCardRect(*this, m_uiWinOpenNote, uiCard));
    const bool bSelected = uiCard == m_uiWinCard;
    const plUiVec4 vRadii = plUiTheme::Slant(6.0f * z);

    // A card being dragged lifts: a deeper shadow under it.
    b.AddShadow(r, plUiTheme::Fade(T.m_Shadow, bDragging[uiCard] ? 1.0f : 0.6f), (bDragging[uiCard] ? 18.0f : 10.0f) * z, plUiVec2(0.0f, (bDragging[uiCard] ? 7.0f : 3.0f) * z), vRadii);
    b.AddRect(r, T.m_Raised, vRadii);
    if (bSelected)
      b.AddRectOutline(r, T.m_AccentInk, 1.5f, vRadii);
    else
      b.AddRectOutline(r, bHovered[uiCard] ? T.m_TextFaint : T.m_LineStrong, 1.0f, vRadii);

    // The note's own card carries an accent spine, as callouts do.
    float fTextX = r.x + 12.0f * z;
    if (uiCard == 0)
    {
      b.AddRect(plUiRect(r.x + 1.0f, r.y + 8.0f * z, plUiMath::Max(1.5f, 3.0f * z), r.height - 16.0f * z), T.m_Accent, 1.5f * z);
      fTextX += 2.0f * z;
    }
    const float fTextW = r.Right() - 12.0f * z - fTextX;

    // Zoomed far out the text would be too small to read, so the cards show bars where their lines are.
    if (z < 0.5f)
    {
      b.AddRect(plUiRect(fTextX, r.y + 13.0f * z, fTextW * 0.7f, 7.0f * z), plUiTheme::Fade(T.m_Text, 0.5f), 2.0f * z);
      b.AddRect(plUiRect(fTextX, r.y + 33.0f * z, fTextW * 0.9f, 5.0f * z), plUiTheme::Fade(T.m_TextDim, 0.4f), 2.0f * z);
      continue;
    }

    m_Ui.ElideText(plUiFontSlot::SemiBold, WinCardTitle(*this, m_uiWinOpenNote, uiCard), 12.5f * z, fTextW, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(fTextX, r.y + 9.0f * z, fTextW, 18.0f * z), m_sWinScratchFitted, 12.5f * z, T.m_Text);

    const plUiStringView sText = uiCard == 0
      ? plUiString8::FormatTo(szCards, "{} cards", kWinCardCount - 1)
      : plUiStringView(note.m_Cards[uiCard - 1].m_szText);
    m_Ui.ElideText(plUiFontSlot::Body, sText, 11.5f * z, fTextW, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(fTextX, r.y + 29.0f * z, fTextW, 16.0f * z), m_sWinScratchFitted, 11.5f * z, T.m_TextDim);
  }

  m_Ui.EndCanvas();
}

void WindowsView::DrawCardDetails(const plUiRect& pane)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const ShowcaseSampleData::Note& note = kNotes[m_uiWinOpenNote];

  static const plUiTabItem kTabs[] = {{"Card"}, {"Note"}};
  m_Ui.TabBar(m_Ui.GetId("WinDetailsTabs"), plUiRect(pane.x, pane.y, pane.width, kWinDetailsTabHeight), std::span(kTabs), m_uiWinDetailsTab);

  const plUiRect body(pane.x + 16.0f, pane.y + kWinDetailsTabHeight + 12.0f, plUiMath::Max(0.0f, pane.width - 32.0f), plUiMath::Max(0.0f, pane.height - kWinDetailsTabHeight - 12.0f));
  b.PushClip(plUiRect(pane.x, pane.y + kWinDetailsTabHeight, pane.width, plUiMath::Max(0.0f, pane.height - kWinDetailsTabHeight)));

  if (m_uiWinDetailsTab == 0)
  {
    // The selected card in full, at the text size from the preferences.
    m_Ui.ElideText(plUiFontSlot::SemiBold, WinCardTitle(*this, m_uiWinOpenNote, m_uiWinCard), 14.0f, body.width, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(body.x, body.y, body.width, 20.0f), m_sWinScratchFitted, 14.0f, T.m_Text);

    char szText[128];
    const plUiStringView sText = m_uiWinCard == 0
      ? plUiString8::FormatTo(szText, "This note has {} cards. Select one on the board to read it, or step through them with F8.", kWinCardCount - 1)
      : plUiStringView(note.m_Cards[m_uiWinCard - 1].m_szText);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(body.x, body.y + 26.0f, body.width, plUiMath::Max(0.0f, body.height - 26.0f)), sText, static_cast<float>(m_iWinTextSize), T.m_TextDim,
      plUiTextHAlign::Left, plUiTextVAlign::Top, true);
  }
  else
  {
    // Facts about the note, in one row or two.
    char szCards[16];
    const plUiStringView sCards = plUiString8::FormatTo(szCards, "{}", kWinCardCount - 1);
    const plUiStringView labels[] = {"Notebook", "Cards", "Edited", "Status"};
    const plUiStringView values[] = {kNotebooks[m_uiWinNoteNotebook[m_uiWinOpenNote]], sCards, note.m_szEdited, m_bWinNoteDone[m_uiWinOpenNote] ? "Done" : "Open"};

    const std::uint32_t uiColumns = body.width >= 400.0f ? 4 : 2;
    const float fCellW = plUiMath::Floor((body.width - 16.0f * (uiColumns - 1)) / uiColumns);
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(labels); ++i)
      m_Ui.Fact(plUiRect(body.x + (i % uiColumns) * (fCellW + 16.0f), body.y + (i / uiColumns) * 46.0f, fCellW, 0.0f), labels[i], values[i]);
  }

  b.PopClip();
}

void WindowsView::DrawSampleStatusBar(const plUiRect& bar)
{
  const float fSize = m_Ui.GetTheme().m_fFontSize - 1.0f;

  char szZoom[16], szCards[32], szInbox[32];
  const plUiStringView sZoom = plUiString8::FormatTo(szZoom, "{}%", static_cast<std::int32_t>(m_WinBoard.m_fZoom * 100.0f + 0.5f));
  const plUiStringView sCards = plUiString8::FormatTo(szCards, "{} cards", kWinCardCount - 1);
  const plUiStringView sInbox = plUiString8::FormatTo(szInbox, "{} in Inbox", kWinCardCount - 1);

  // The last command's result on the left, cut to the room the right-hand segments leave.
  plUiStatusSegment segments[] = {
    {plUiStringView()},
    {sInbox, plUiIcons::kHome, "Open the Inbox", true, true, true},
    {sCards, plUiStringView(), plUiStringView(), true},
    {sZoom, plUiStringView(), "The board's zoom. Click to fit the cards in view.", true, true, false, 52.0f},
  };

  float fRightW = 8.0f;
  for (std::uint32_t i = 1; i < PLUI_ARRAY_SIZE(segments); ++i)
  {
    const float fIconW = !segments[i].m_sIconPath.empty() ? 18.0f : 0.0f;
    fRightW += plUiMath::Max(segments[i].m_fMinWidth, plUiMath::Ceil(m_Ui.MeasureTextWidth(plUiFontSlot::Body, segments[i].m_sText, fSize)) + fIconW + 16.0f);
  }

  m_Ui.ElideText(plUiFontSlot::Body, m_sLastResult.empty() ? plUiStringView("Ready") : plUiStringView(m_sLastResult), fSize, plUiMath::Max(0.0f, bar.width - fRightW - 28.0f), m_sWinScratchFitted);
  segments[0].m_sText = m_sWinScratchFitted;

  const std::uint32_t uiClicked = m_Ui.StatusBar(bar, std::span(segments));
  if (uiClicked == 1)
    OpenNote(kWinInboxNote);
  else if (uiClicked == 3)
    m_WinActions.Trigger("view.fit");
}

// --- the side column ---

float WindowsView::DrawDialogLaunchers(float x, float y, float w)
{
  const plUiTheme& T = m_Ui.GetTheme();
  m_Ui.SectionHeader(x, y, w, "DIALOGS");

  // Two the page lays out itself, two ready-made ones, and two from the operating system.
  const char* const szLabels[] = {"Modal dialog", "Confirmation", "Message box", "Input dialog", "Open file...", "Choose folder..."};
  const float fButtonW = plUiMath::Floor((w - 8.0f) * 0.5f);
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(szLabels); ++i)
  {
    const plUiRect r(x + (i % 2) * (fButtonW + 8.0f), y + kWinSectionBody + (i / 2) * (kWinButtonHeight + 8.0f), fButtonW, kWinButtonHeight);
    if (!m_Ui.Button(m_Ui.GetId(szLabels[i]), r, szLabels[i]))
      continue;

    switch (i)
    {
      case 0: m_bModalOpen = true; break;
      case 1: AskToDeleteNote(m_uiWinListNote); break;
      case 2: AskToCloseOtherNotes(); break;
      case 3: AskToRenameNote(m_uiWinListNote); break;
      case 4: OpenFileFromAction(); break;
      default: ChooseFolderFromAction(); break;
    }
  }

  // What the last dialog or command did. The window's status bar shows the same.
  const float fLineY = y + kWinSectionBody + kWinButtonHeight * 3.0f + 16.0f + 10.0f;
  if (m_sLastResult.empty())
  {
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fLineY, w, 16.0f), "Each dialog reports its result here.", 12.0f, T.m_TextFaint);
  }
  else
  {
    const float fLabelW = m_Ui.MeasureTextWidth(plUiFontSlot::Body, "Result", 12.0f) + 8.0f;
    m_Ui.ElideText(plUiFontSlot::Body, m_sLastResult, 12.0f, w - fLabelW, m_sWinScratchFitted);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fLineY, fLabelW, 16.0f), "Result", 12.0f, T.m_TextFaint);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x + fLabelW, fLineY, w - fLabelW, 16.0f), m_sWinScratchFitted, 12.0f, T.m_Text);
  }
  return kWinDialogsHeight;
}

float WindowsView::DrawTooltipSamples(float x, float y, float w)
{
  const plUiTheme& T = m_Ui.GetTheme();
  m_Ui.SectionHeader(x, y, w, "TOOLTIPS");

  // An icon button names itself, a plain tooltip is one line, and a rich one has a title over wrapped text.
  const float fTop = y + kWinSectionBody;
  const float fButtonW = plUiMath::Floor((w - kWinButtonHeight - 16.0f) * 0.5f);
  m_Ui.IconButton(m_Ui.GetId("TipIcon"), plUiRect(x, fTop, kWinButtonHeight, kWinButtonHeight), {.m_sIconPath = plUiIcons::kSearch, .m_sTooltip = "Find in notes (Ctrl+F)"});

  const plUiRect plain(x + kWinButtonHeight + 8.0f, fTop, fButtonW, kWinButtonHeight);
  m_Ui.Button(m_Ui.GetId("TipPlain"), plain, "Plain tooltip", {.m_sTooltip = "One line that names the control"});

  const plUiRect rich(plain.Right() + 8.0f, fTop, fButtonW, kWinButtonHeight);
  m_Ui.Button(m_Ui.GetId("TipRich"), rich, "Rich tooltip");
  m_Ui.Tooltip(m_Ui.GetId("TipRich"), "Autosave", "Notes save a moment after you stop typing, and again when the window closes.");
  m_vWinTooltipSpot = plUiVec2(rich.x + 28.0f, rich.y + rich.height * 0.5f);

  char szDelay[64];
  const plUiStringView sDelay = plUiString8::FormatTo(szDelay, "Rest the mouse on one for {} ms.", static_cast<std::int32_t>(T.m_fTooltipDelay * 1000.0f + 0.5f));
  m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fTop + kWinButtonHeight + 8.0f, w, 16.0f), sDelay, 12.0f, T.m_TextFaint);
  return kWinTooltipsHeight;
}

float WindowsView::DrawLinkSamples(float x, float y, float w, bool bDraw)
{
  const plUiTheme& T = m_Ui.GetTheme();
  if (bDraw)
    m_Ui.SectionHeader(x, y, w, "LINKS");

  // A link with nothing to do reads as faint text and ignores the mouse. Deleting a note brings this one to life.
  std::uint32_t uiDeleted = 0;
  for (bool bDeleted : m_bWinNoteDeleted)
    uiDeleted += bDeleted ? 1 : 0;

  const std::uint32_t uiAtlasVersion = m_Showcase.m_Body.m_Font.GetAtlasVersion();
  const float fDpi = m_Showcase.m_Input.m_fDpiScale;
  if (!m_bWinLinksCacheValid || m_fWinLinksCacheWidth != w || m_uiWinLinksCacheDeleted != uiDeleted ||
      m_uiWinLinksCacheAtlasVersion != uiAtlasVersion || m_fWinLinksCacheDpi != fDpi)
  {
    using Kind = WinLinkFlowItem::Kind;
    WinTextFlow flow(m_Ui, w, m_WinLinksItems);
    flow.Text("Read the ", Kind::TextDim);
    flow.Link("widget guide", Kind::LinkGuide);
    flow.Text(" or see ", Kind::TextDim);
    flow.Link("what is new", Kind::LinkWhatsNew);
    flow.Text(".", Kind::TextDim);
    flow.NewLine(2.0f);

    if (uiDeleted == 0)
    {
      flow.Text("Restore deleted notes", Kind::TextFaint);
      flow.Text(" is off while the bin is empty.", Kind::TextDim);
    }
    else
    {
      m_sWinLinksRestoreLabel = uiDeleted == 1
        ? plUiString8::Format("Restore {} deleted note", uiDeleted)
        : plUiString8::Format("Restore {} deleted notes", uiDeleted);
      flow.Link(m_sWinLinksRestoreLabel, Kind::LinkRestore);
      flow.Text(" from the bin.", Kind::TextDim);
    }

    m_fWinLinksCacheHeight = flow.GetHeight();
    m_fWinLinksCacheWidth = w;
    m_uiWinLinksCacheDeleted = uiDeleted;
    m_uiWinLinksCacheAtlasVersion = uiAtlasVersion;
    m_fWinLinksCacheDpi = fDpi;
    m_bWinLinksCacheValid = true;
  }

  const float fFlowTop = y + kWinSectionBody - 2.0f;
  if (bDraw)
  {
    using Kind = WinLinkFlowItem::Kind;
    for (const WinLinkFlowItem& item : m_WinLinksItems)
    {
      const plUiRect r(x + item.m_LocalRect.x, fFlowTop + item.m_LocalRect.y, item.m_LocalRect.width, item.m_LocalRect.height);
      switch (item.m_Kind)
      {
        case Kind::TextDim:
          m_Ui.Label(plUiFontSlot::Body, plUiRect(r.x, r.y, r.width + 2.0f, r.height), item.m_sText, WinTextFlow::kSize, T.m_TextDim);
          break;
        case Kind::TextFaint:
          m_Ui.Label(plUiFontSlot::Body, plUiRect(r.x, r.y, r.width + 2.0f, r.height), item.m_sText, WinTextFlow::kSize, T.m_TextFaint);
          break;
        case Kind::LinkGuide:
          if (m_Ui.Link(m_Ui.GetId(item.m_sText), r, item.m_sText))
            m_sLastResult = "Followed the link to the widget guide";
          break;
        case Kind::LinkWhatsNew:
          if (m_Ui.Link(m_Ui.GetId(item.m_sText), r, item.m_sText))
            m_sLastResult = "Followed the link to what is new";
          break;
        case Kind::LinkRestore:
          if (m_Ui.Link(m_Ui.GetId(item.m_sText), r, item.m_sText))
            RestoreNotes();
          break;
      }
    }
  }

  return kWinSectionBody - 2.0f + m_fWinLinksCacheHeight;
}

float WindowsView::DrawLayoutSamples(float x, float y, float w, bool bCaption)
{
  const plUiTheme& T = m_Ui.GetTheme();
  m_Ui.SectionHeader(x, y, w, "LAYOUTS");

  // Each helper's name on the left and the rects it returns on the right.
  const float fNameW = 44.0f;
  const float fDemoX = x + fNameW;
  const float fDemoW = w - fNameW;
  float fTop = y + kWinSectionBody;
  auto name = [&](plUiStringView sName) { m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fTop, fNameW, kWinLayoutCell), sName, 12.0f, T.m_TextDim); };

  // A row: two fixed slots and two that share the rest one to two.
  {
    name("Row");
    const plUiSize sizes[] = {plUiSize::Fixed(48.0f), plUiSize::Weight(1.0f), plUiSize::Weight(2.0f), plUiSize::Fixed(36.0f)};
    const char* const szLabels[] = {"48", "1*", "2*", "36"};
    plUiRect cells[4];
    plUiLayout::SplitRow(plUiRect(fDemoX, fTop, fDemoW, kWinLayoutCell), std::span(sizes), kWinLayoutGap, std::span(cells));
    for (std::uint32_t i = 0; i < 4; ++i)
      DrawWinLayoutCell(m_Ui, cells[i], szLabels[i], sizes[i].m_Kind == plUiSize::Kind::Weight);
    fTop += kWinLayoutCell + kWinLayoutBlockGap;
  }

  // A grid: three equal columns, with one cell across two columns and one down two rows.
  {
    name("Grid");
    const plUiSize columns[] = {plUiSize::Weight(1.0f), plUiSize::Weight(1.0f), plUiSize::Weight(1.0f)};
    plUiLayout::Grid grid(plUiRect(fDemoX, fTop, fDemoW, kWinLayoutCell * 2.0f + kWinLayoutGap), std::span(columns), kWinLayoutCell, kWinLayoutGap, kWinLayoutGap);
    DrawWinLayoutCell(m_Ui, grid.Cell(0, 0, 2, 1), "2 columns", true);
    DrawWinLayoutCell(m_Ui, grid.Cell(0, 2, 1, 2), "2 rows", true);
    DrawWinLayoutCell(m_Ui, grid.Cell(1, 0), "1, 0", false);
    DrawWinLayoutCell(m_Ui, grid.Cell(1, 1), "1, 1", false);
    fTop += kWinLayoutCell * 2.0f + kWinLayoutGap + kWinLayoutBlockGap;
  }

  // A form: the label column is as wide as its longest label, the fields take the rest.
  {
    name("Form");
    const plUiStringView labels[] = {"Title", "Notebook"};
    plUiLayout::Form form(plUiRect(fDemoX, fTop, fDemoW, kWinLayoutCell * 2.0f + kWinLayoutGap), plUiMath::Ceil(m_Ui.MeasureMaxTextWidth(plUiFontSlot::Mono, std::span(labels), 11.0f)) + 16.0f,
      kWinLayoutCell, kWinLayoutGap, kWinLayoutGap);
    for (plUiStringView sLabel : labels)
    {
      const plUiLayout::Form::Row row = form.Next();
      DrawWinLayoutCell(m_Ui, row.m_Label, sLabel, false);
      DrawWinLayoutCell(m_Ui, row.m_Field, "field", true);
    }
    fTop += kWinLayoutCell * 2.0f + kWinLayoutGap;
  }

  if (!bCaption)
    return kWinLayoutsHeight;

  m_Ui.Label(plUiFontSlot::Body, plUiRect(x, fTop + 10.0f, w, 16.0f), "The helpers return plain rects to draw into.", 12.0f, T.m_TextFaint);
  return kWinLayoutsHeight + kWinLayoutsCaption;
}

// --- dialogs ---

void WindowsView::DrawDialogs()
{
  const plUiTheme& T = m_Ui.GetTheme();

  // The preferences edit copies, which Apply writes back, so Cancel and Escape change nothing.
  if (m_bModalOpen && !m_bModalWasOpen)
  {
    m_iWinPrefsTextSize = m_iWinTextSize;
    m_uiWinPrefsNotebook = m_uiWinDefaultNotebook;
    m_bWinPrefsGrid = m_WinActions.Find("view.grid")->m_bChecked;
  }
  m_bModalWasOpen = m_bModalOpen;

  // --- modal "Preferences": a form in an untitled card that lays out its own title and buttons ---
  if (m_Ui.BeginModal(m_Ui.GetId("KitModal"), "", plUiVec2(440.0f, 268.0f), &m_bModalOpen))
  {
    const plUiRect c = m_Ui.GetPopupContentRect();
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(c.x + 20.0f, c.y, 300.0f, 44.0f), "Preferences", 15.0f, T.m_Text);
    if (m_Ui.IconButton(m_Ui.GetId("ModalClose"), plUiRect(c.x + 404.0f, c.y + 10.0f, 24.0f, 24.0f), {.m_sIconPath = plUiIcons::kClose, .m_sTooltip = "Close (Esc)"}))
      m_bModalOpen = false;
    m_Ui.HLine(c.x, c.y + 44.0f, c.width, T.m_Line);

    plUiLayout::Form form(plUiRect(c.x + 20.0f, c.y + 60.0f, 400.0f, 120.0f), 120.0f, 28.0f, 8.0f, 0.0f);
    auto row = [&](plUiStringView sLabel) {
      const plUiLayout::Form::Row r = form.Next();
      m_Ui.Label(plUiFontSlot::Body, r.m_Label, sLabel, 12.5f, T.m_TextDim);
      return r.m_Field;
    };
    m_Ui.Dropdown(m_Ui.GetId("ModalNotebook"), row("New notes go to"), std::span(kNotebooks), m_uiWinPrefsNotebook);
    plUiSpinBoxOptions textSize;
    textSize.m_fMin = 11;
    textSize.m_fMax = 18;
    textSize.m_sSuffix = "px";
    textSize.m_fFontSize = 12.5f;
    plUiSpinBox::DrawInt(m_Ui, m_Ui.GetId("ModalTextSize"), row("Card text size"), m_WinPrefsTextSpin, m_iWinPrefsTextSize, textSize);
    const plUiRect toggle = row("Dot grid");
    m_Ui.Toggle(m_Ui.GetId("ModalGrid"), plUiRect(toggle.x, toggle.y + 5.0f, 34.0f, 20.0f), "", m_bWinPrefsGrid);

    m_Ui.Label(plUiFontSlot::Body, plUiRect(c.x + 20.0f, c.y + 170.0f, 400.0f, 16.0f), "Apply changes the board and the details pane.", 12.0f, T.m_TextFaint);
    m_Ui.HLine(c.x, c.y + 209.0f, c.width, T.m_Line);
    if (m_Ui.Button(m_Ui.GetId("ModalCancel"), plUiRect(c.x + 220.0f, c.y + 218.0f, 96.0f, 30.0f), "Cancel"))
      m_bModalOpen = false;
    if (m_Ui.Button(m_Ui.GetId("ModalApply"), plUiRect(c.x + 324.0f, c.y + 218.0f, 96.0f, 30.0f), "Apply", {.m_Style = plUiButtonStyle::Primary}))
    {
      m_bModalOpen = false;
      m_iWinTextSize = m_iWinPrefsTextSize;
      m_uiWinDefaultNotebook = m_uiWinPrefsNotebook;
      m_WinActions.Find("view.grid")->m_bChecked = m_bWinPrefsGrid;
      m_sLastResult = plUiString8::Format("Applied the preferences: {} px text, new notes go to {}", m_iWinTextSize, kNotebooks[m_uiWinDefaultNotebook]);
    }
    m_Ui.EndModal();
  }

  // --- confirmation: deleting a note, with the destructive button in the error colour ---
  if (m_Ui.BeginModal(m_Ui.GetId("KitConfirm"), "", plUiVec2(420.0f, 180.0f), &m_bConfirmOpen))
  {
    const plUiRect c = m_Ui.GetPopupContentRect();
    const plUiString& sNote = m_sWinNoteTitle[m_uiWinDeleteTarget];

    plUiString sTitle, sFitted, sText;
    sTitle = plUiString8::Format("Delete {}?", sNote);
    m_Ui.ElideText(plUiFontSlot::SemiBold, sTitle, 15.0f, 354.0f, sFitted);
    m_Ui.GetBuilder().AddPath(plUiIcons::kWarning, plUiRect(c.x + 20.0f, c.y + 22.0f, 16.0f, 16.0f), T.m_Warning);
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(c.x + 46.0f, c.y + 18.0f, 354.0f, 24.0f), sFitted, 15.0f, T.m_Text);

    sText = plUiString8::Format("The note and its {} cards go to the bin. Undo delete brings them back.", kWinCardCount - 1);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(c.x + 20.0f, c.y + 54.0f, 380.0f, 57.0f), sText, 13.0f, T.m_TextDim, plUiTextHAlign::Left, plUiTextVAlign::Top, true);

    if (m_Ui.Button(m_Ui.GetId("ConfirmKeep"), plUiRect(c.x + 144.0f, c.y + 130.0f, 124.0f, 30.0f), "Keep note"))
    {
      m_bConfirmOpen = false;
      m_sLastResult = plUiString8::Format("Kept {}", sNote);
    }
    if (m_Ui.Button(m_Ui.GetId("ConfirmDelete"), plUiRect(c.x + 276.0f, c.y + 130.0f, 124.0f, 30.0f), "Delete note", {.m_Style = plUiButtonStyle::Danger}))
    {
      m_bConfirmOpen = false;
      DeleteNote(m_uiWinDeleteTarget);
    }
    m_Ui.EndModal();
  }

  // --- the ready-made message box and input dialog, which return their result once ---
  switch (m_Ui.ShowMessageBox(m_MessageBox))
  {
    case plUiMessageBoxResult::Ok:
      if (m_bWinMessageClosesNotes)
      {
        std::uint32_t uiClosed = 0;
        for (std::uint32_t i = kWinInboxNote + 1; i < kWinNoteCount; ++i)
        {
          if (i == m_uiWinOpenNote || m_bWinNoteClosed[i] || m_bWinNoteDeleted[i])
            continue;
          m_bWinNoteClosed[i] = true;
          ++uiClosed;
        }
        m_sLastResult = uiClosed == 1 ? plUiString8::Format("Message box returned OK: closed {} note", uiClosed) : plUiString8::Format("Message box returned OK: closed {} notes", uiClosed);
      }
      else
      {
        m_sLastResult = "Message box returned OK";
      }
      break;
    case plUiMessageBoxResult::Cancel: m_sLastResult = "Message box returned Cancel"; break;
    default: break;
  }

  switch (m_Ui.ShowInputDialog(m_InputDialog))
  {
    case plUiMessageBoxResult::Ok:
    {
      plUiString sTitle(m_InputDialog.m_sText);
      sTitle = plUiString(plUiString8::Trim(sTitle));
      if (sTitle.empty())
      {
        m_sLastResult = "Input dialog returned an empty title, so the note keeps its name";
        break;
      }
      m_sWinNoteTitle[m_uiWinRenameTarget] = sTitle;
      m_sLastResult = plUiString8::Format("Input dialog returned {}", sTitle);
      break;
    }
    case plUiMessageBoxResult::Cancel: m_sLastResult = "Input dialog returned Cancel"; break;
    default: break;
  }
}

void WindowsView::Initialize()
{
  m_MessageBox.m_vSize = plUiVec2(400.0f, 172.0f);
  m_InputDialog.m_vSize = plUiVec2(400.0f, 184.0f);
  RegisterWindowActions();
}
