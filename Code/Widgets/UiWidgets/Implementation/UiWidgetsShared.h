// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Text/UiTextLayout.h>
#include <UiWidgets/UiContext.h>

/// Helpers shared by the text and data widgets (text edit, log view, table, tree). Internal to UiWidgets.
namespace plUiWidgetsShared
{
  /// A font slot resolved for drawing at one size.
  struct TextFont
  {
    const plUiFontData* m_pFont = nullptr;
    plUiTextureId m_uiTexture = plUiInvalidTextureId;
    float m_fSize = 13.0f;

    bool CanDraw() const { return m_pFont != nullptr && m_uiTexture != plUiInvalidTextureId; }
    plUiTextLayoutOptions Options() const
    {
      plUiTextLayoutOptions o;
      o.m_fFontSize = m_fSize;
      return o;
    }
  };

  TextFont GetTextFont(const plUiContext& ui, plUiFontSlot slot, float fSize);

  /// The line height of f in px.
  float GetLineHeight(const TextFont& f);

  /// The advance of sText in px.
  float Measure(const TextFont& f, plUiStringView sText);

  /// Draws sText as one line with its top-left at vTopLeft. Returns the pen x after it.
  float DrawRun(plUiContext& ui, const TextFont& f, const plUiVec2& vTopLeft, plUiStringView sText, const plUiColor8& color, std::uint32_t* inout_pPrevCodepoint = nullptr);

  /// Draws sText vertically centred in rect, aligned by hAlign, cut with an ellipsis when it is wider than rect.
  void DrawTextFitted(plUiContext& ui, const TextFont& f, const plUiRect& rect, plUiStringView sText, const plUiColor8& color, plUiTextHAlign::Enum hAlign = plUiTextHAlign::Left);

  /// \name UTF-8 navigation on byte offsets. Offsets are clamped to the text and land on character boundaries.
  ///@{
  bool IsWordChar(std::uint32_t uiCodepoint);
  std::uint32_t PrevCharOffset(plUiStringView sText, std::uint32_t uiOffset);
  std::uint32_t NextCharOffset(plUiStringView sText, std::uint32_t uiOffset);
  std::uint32_t CodepointAt(plUiStringView sText, std::uint32_t uiOffset);

  /// Ctrl+Left: to the start of the word before uiOffset.
  std::uint32_t PrevWordOffset(plUiStringView sText, std::uint32_t uiOffset);

  /// Ctrl+Right: past the word at uiOffset and the spaces after it.
  std::uint32_t NextWordOffset(plUiStringView sText, std::uint32_t uiOffset);

  /// The word (or run of non-word characters) around uiOffset, for double-click selection.
  void WordAt(plUiStringView sText, std::uint32_t uiOffset, std::uint32_t& out_uiStart, std::uint32_t& out_uiEnd);
  ///@}

  /// Draws a scrollbar in track and lets the user drag its thumb or click the track to page. ref_fScroll is in content
  /// px from 0 to fContent - fView. ref_fGrab keeps the grab offset of a drag between frames. Returns whether the
  /// scroll position changed. Nothing is drawn when the content fits.
  bool Scrollbar(plUiContext& ui, plUiId id, const plUiRect& track, bool bVertical, double fContent, double fView, double& ref_fScroll, float& ref_fGrab);

  /// Thickness of a scrollbar track in px.
  constexpr float kScrollbarSize = 10.0f;

  /// Fill colours of the data views.
  plUiColor8 SelectionFill(const plUiTheme& theme, bool bFocused);
  plUiColor8 TextSelectionFill(const plUiTheme& theme, bool bFocused);
  plUiColor8 HoverFill(const plUiTheme& theme);
  plUiColor8 AltRowFill(const plUiTheme& theme);

  /// Whether the left button went down this frame over rect while nothing else holds the mouse.
  inline bool PressedOver(const plUiContext& ui, const plUiRect& rect, plUiMouseButton button = plUiMouseButton::Left)
  {
    return ui.GetInput().WasButtonPressed(button) && ui.IsHot(rect);
  }
} // namespace plUiWidgetsShared
