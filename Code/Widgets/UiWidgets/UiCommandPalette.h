// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiTextEdit.h>

/// \brief One entry of a plUiCommandPalette.
struct plUiCommand
{
  plUiStringView m_sLabel;
  plUiStringView m_sDetail;        ///< dim text on the right, such as a category; searched as well
  plUiStringView m_sShortcut;      ///< a key hint such as "Ctrl+B". Empty shows none.
  plUiStringView m_sIconPath = {}; ///< an icon (see plUiIcons) before the label. Empty shows none.
  bool m_bEnabled = true;          ///< a disabled command is listed faint and cannot run
};

/// \brief The app-owned state of a plUiCommandPalette.
struct PLUI_WIDGETS_API plUiCommandPaletteState
{
  bool m_bOpen = false;
  plUiTextEditState m_Query;
  std::uint32_t m_uiSelected = 0; ///< index into the filtered list

  /// Opens the palette with an empty query and the first command selected.
  void Open();
  void Close() { m_bOpen = false; }

private:
  friend class plUiCommandPalette;

  float m_fScroll = 0.0f;
  bool m_bJustOpened = false;
  plUiVec2 m_vLastMouse = plUiVec2::MakeZero();
};

/// \brief Options of plUiCommandPalette::Draw().
struct plUiCommandPaletteOptions
{
  plUiStringView m_sPlaceholder = "Type a command"; ///< shown in the query field while it is empty
  float m_fWidth = 620.0f;                          ///< of the palette card, in logical units
  float m_fHeight = 420.0f;
  float m_fRowHeight = 34.0f;                       ///< of one command in the list
  bool m_bDismissOutside = false;                 ///< consume a press on the scrim and close without running a command
};

/// \brief A modal command search: a text field over a filtered list of commands with their shortcuts.
///
/// Typing filters the list; every word of the query has to appear in the command's label or detail, in any case. Up
/// and Down (PageUp and PageDown by a page) move the selection, Enter runs the selected command and a click runs the
/// one under the mouse. Escape closes the palette. Set m_bDismissOutside to allow click-away.
class PLUI_WIDGETS_API plUiCommandPalette
{
public:
  /// Draws the palette while ref_state.m_bOpen, centred in the window. Returns the index into commands of the command
  /// chosen this frame (the palette closes then), or plUiInvalidIndex.
  static std::uint32_t Draw(plUiContext& ref_ui, plUiId id, plUiSpan<const plUiCommand> commands, plUiCommandPaletteState& ref_state,
    const plUiCommandPaletteOptions& options = {});

  /// Lists every action of ref_actions with its shortcut (disabled ones faint) and triggers the chosen one. Returns
  /// whether an action ran.
  static bool Draw(plUiContext& ref_ui, plUiId id, plUiActionRegistry& ref_actions, plUiCommandPaletteState& ref_state,
    const plUiCommandPaletteOptions& options = {});

  /// Whether every space-separated word of sQuery appears in sText, ignoring case. An empty query matches.
  static bool Matches(plUiStringView sText, plUiStringView sQuery);

  /// The indices of the commands that match sQuery (in their label or detail), in order.
  static void Filter(plUiSpan<const plUiCommand> commands, plUiStringView sQuery, plUiArray<std::uint32_t>& out_matches);
};
