// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiLayout.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Controls: every plUiContext widget, laid out in three columns with plUiLayout stacks.
/// Each section starts with a header and takes rows from its column's VStack top to bottom.
class ControlsView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  /// Fills the text fields with their sample text.
  void Initialize();
  void Draw(const plUiRect& area);

  // Page state
  std::uint32_t m_uiButtonClicks = 0;
  bool m_bCheckSnap = true;
  bool m_bCheckBounds = false;
  std::uint32_t m_uiRadioBackend = 0;
  bool m_bToggleVSync = true;
  bool m_bToggleSrgb = true;
  bool m_bToggleReduced = false;
  std::uint32_t m_uiQualitySeg = 2;
  plUiTextEditState m_NameInput;
  plUiTextEditState m_SearchInput;
  plUiSpinBoxState m_SpinRefresh;
  std::int32_t m_iSpinValue = 120;
  std::uint32_t m_uiComboIndex = 1;
  float m_fOpacity = 76.0f;
  std::uint32_t m_uiSelectedListRow = 1;
  float m_fListScroll = 0.0f;
  bool m_bTreeOpenCore = true;
  bool m_bTreeOpenBackend = true;
  std::uint32_t m_uiSelectedTreeNode = 2;
  bool m_bShowCallout = true;
  std::uint32_t m_uiBadgeDetails = 0;                          ///< the badge whose popover is open
  plUiRect m_BadgeAnchor = plUiRect(0, 0, 0, 0);    ///< where that badge is
  plUiTextEditState m_FormTitle;
  std::uint32_t m_uiFormScale = 1;
  plUiVec2 m_vStickCenter = plUiVec2::MakeZero();             ///< where the touch stick's base centred when pressed
  plUiVec2 m_vStickValue = plUiVec2::MakeZero();

private:
  void DrawSectionHeader(plUiLayout::VStack& ref_column, plUiStringView sTitle);
  void DrawButtonsSection(plUiLayout::VStack& ref_column);
  void DrawCheckboxSection(plUiLayout::VStack& ref_column);
  void DrawRadioSection(plUiLayout::VStack& ref_column);
  void DrawSwitchSection(plUiLayout::VStack& ref_column);
  void DrawTouchStickSection(plUiLayout::VStack& ref_column);
  void DrawTextInputSection(plUiLayout::VStack& ref_column);
  void DrawSpinBoxSection(plUiLayout::VStack& ref_column);
  void DrawDropdownSection(plUiLayout::VStack& ref_column);
  void DrawProgressSection(plUiLayout::VStack& ref_column);
  void DrawFormSection(plUiLayout::VStack& ref_column);
  void DrawListSection(plUiLayout::VStack& ref_column);
  void DrawTreeSection(plUiLayout::VStack& ref_column);
  void DrawBadgeSection(plUiLayout::VStack& ref_column);
};
