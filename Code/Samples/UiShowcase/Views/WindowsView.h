// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiTextEdit.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Windows: on the left the window of a made-up notes app, with a title bar, a menu bar, a toolbar, a note list with a
/// context menu, closable tabs, two splitters, a board of cards in a 2D scroll area, a details pane and a status bar.
/// On the right a column of dialog launchers, tooltips, links and the layout helpers. The app's commands live in an
/// action registry, so its menus, its toolbar and the shortcuts share them.
class WindowsView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  /// Sizes the dialogs and registers the notes app's commands.
  void Initialize();
  void Draw(const plUiRect& area);
  /// The dialogs are modal over the whole window, so the app draws them after the bars.
  void DrawDialogs();

  // Page state: a made-up notes app. Notes are indices into ShowcaseSampleData::kNotes.
  static constexpr std::uint32_t kWinNoteCount = 6;
  plUiActionRegistry m_WinActions;
  plUiString m_sWinNoteTitle[kWinNoteCount]; ///< the sample titles until a note is renamed
  std::uint32_t m_uiWinSort = 0;                ///< the toolbar's sort order of the note list
  std::uint32_t m_uiWinNoteNotebook[kWinNoteCount] = {};
  std::uint32_t m_uiWinDefaultNotebook = 0;     ///< where new notes go, set in the preferences
  std::uint32_t m_uiWinOpenNote = 1;            ///< the note whose tab is selected
  std::uint32_t m_uiWinListNote = 1;            ///< the note selected in the list, which the Note menu acts on
  std::uint32_t m_uiWinCard = 1;                ///< the selected card: 0 is the note's own card, 1 to 5 its cards
  bool m_bWinNoteClosed[kWinNoteCount] = {};
  bool m_bWinNoteDeleted[kWinNoteCount] = {};
  bool m_bWinNoteDone[kWinNoteCount] = {};
  std::uint32_t m_uiWinLastDeleted = plUiInvalidIndex; ///< what Undo brings back
  std::uint32_t m_uiWinDeleteTarget = 1;             ///< the note the confirmation asks about
  std::uint32_t m_uiWinDetailsTab = 0;
  float m_fWinSidebar = -1.0f; ///< width of the note list; negative until the window is first laid out
  float m_fWinDetails = -1.0f; ///< height of the details pane; negative until the window is first laid out
  float m_fWinListScroll = 0.0f;
  static constexpr std::uint32_t kWinCardCount = 6;      ///< the note's own card and its five cards
  plUiCanvasState m_WinBoard;                        ///< where the board looks; a note opens at the home view
  plUiVec2 m_vWinCardPos[kWinNoteCount][kWinCardCount]; ///< each note's cards where they were dragged, in board units
  plUiVec2 m_vWinBoardView = plUiVec2::MakeZero();       ///< size of the board's visible part last frame
  bool m_bModalOpen = false;
  bool m_bModalWasOpen = false;
  bool m_bConfirmOpen = false;
  plUiMessageBox m_MessageBox;
  bool m_bWinMessageClosesNotes = false; ///< OK in the open message box closes the other notes
  plUiInputDialog m_InputDialog;
  std::uint32_t m_uiWinRenameTarget = 1;
  plUiSpinBoxState m_WinPrefsTextSpin;
  std::int32_t m_iWinTextSize = 13;         ///< size of the card text in the details pane
  std::int32_t m_iWinPrefsTextSize = 13;    ///< the preferences dialog's copies, written back by Apply
  std::uint32_t m_uiWinPrefsNotebook = 0;
  bool m_bWinPrefsGrid = true;
  plUiString m_sLastResult; ///< what the last command or dialog did; empty until one ran
  plUiVec2 m_vWinContextSpot = plUiVec2::MakeZero(); ///< on the selected note's row, where the context menu snapshot clicks
  plUiVec2 m_vWinTooltipSpot = plUiVec2::MakeZero(); ///< on the rich tooltip's button, where the tooltip snapshot rests

  // Cached layout for the Windows side-column link paragraph (avoids splitting/measuring every word twice per frame).
  struct WinLinkFlowItem
  {
    enum class Kind : std::uint8_t
    {
      TextDim,
      TextFaint,
      LinkGuide,
      LinkWhatsNew,
      LinkRestore,
    };

    plUiRect m_LocalRect;
    plUiStringView m_sText;
    Kind m_Kind = Kind::TextDim;
  };
  bool m_bWinLinksCacheValid = false;
  float m_fWinLinksCacheWidth = -1.0f;
  std::uint32_t m_uiWinLinksCacheDeleted = 0;
  std::uint32_t m_uiWinLinksCacheAtlasVersion = 0;
  float m_fWinLinksCacheDpi = 0.0f;
  float m_fWinLinksCacheHeight = 0.0f;
  plUiString m_sWinLinksRestoreLabel;
  plUiArray<WinLinkFlowItem> m_WinLinksItems;

  // Persistent scratch strings reused across frames to avoid per-frame heap allocations in WindowsView.
  plUiString m_sWinScratchFitted;
  plUiString m_sWinScratchTooltip;
  plUiString m_sWinScratchShortcut;

private:
  void RegisterWindowActions();
  void UpdateWindowActions();
  void DrawWindowsSideColumn(const plUiRect& column);
  void DrawSampleWindow(const plUiRect& frame);
  void DrawSampleMenus(const plUiRect& bar);
  void DrawMoveToMenu();
  void DrawSampleToolbar(const plUiRect& bar);
  void DrawNoteList(const plUiRect& pane);
  void DrawNoteTabs(const plUiRect& bar);
  void DrawNoteBoard(const plUiRect& pane);
  void DrawCardDetails(const plUiRect& pane);
  void DrawSampleStatusBar(const plUiRect& bar);
  float DrawDialogLaunchers(float x, float y, float w);
  float DrawTooltipSamples(float x, float y, float w);
  float DrawLinkSamples(float x, float y, float w, bool bDraw);
  float DrawLayoutSamples(float x, float y, float w, bool bCaption);
  void OpenNote(std::uint32_t uiNote);
  void CloseNote(std::uint32_t uiNote);
  void DeleteNote(std::uint32_t uiNote);
  void RestoreNotes();
  void SelectCard(std::uint32_t uiCard);
  void AskToDeleteNote(std::uint32_t uiNote);
  void AskToRenameNote(std::uint32_t uiNote);
  void AskToCloseOtherNotes();
  void OpenFileFromAction();
  void ChooseFolderFromAction();
};
