// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiWidgetsShared.h>

namespace plUiWidgetsShared
{
  TextFont GetTextFont(const plUiContext& ui, plUiFontSlot slot, float fSize)
  {
    TextFont f;
    f.m_pFont = ui.GetFont(slot);
    f.m_uiTexture = ui.GetFontTexture(slot);
    f.m_fSize = fSize;
    return f;
  }

  float GetLineHeight(const TextFont& f)
  {
    return plUiTextLayout::GetLineHeight(f.m_pFont, f.Options());
  }

  float Measure(const TextFont& f, plUiStringView sText)
  {
    return plUiTextLayout::MeasureRun(f.m_pFont, sText, f.Options());
  }

  float DrawRun(plUiContext& ui, const TextFont& f, const plUiVec2& vTopLeft, plUiStringView sText, const plUiColor8& color, std::uint32_t* inout_pPrevCodepoint)
  {
    if (!f.CanDraw())
      return vTopLeft.x + plUiTextLayout::MeasureRun(f.m_pFont, sText, f.Options());

    return ui.GetBuilder().AddTextRun(*f.m_pFont, f.m_uiTexture, vTopLeft, sText, f.m_fSize, color, 0.0f, inout_pPrevCodepoint);
  }

  void DrawTextFitted(plUiContext& ui, const TextFont& f, const plUiRect& rect, plUiStringView sText, const plUiColor8& color, plUiTextHAlign::Enum hAlign)
  {
    if (sText.empty() || rect.width <= 0.0f)
      return;

    const float fTop = rect.y + (rect.height - GetLineHeight(f)) * 0.5f;
    const float fWidth = Measure(f, sText);

    if (fWidth <= rect.width + 0.01f)
    {
      float x = rect.x;
      if (hAlign == plUiTextHAlign::Center)
        x = rect.x + (rect.width - fWidth) * 0.5f;
      else if (hAlign == plUiTextHAlign::Right)
        x = rect.x + rect.width - fWidth;

      DrawRun(ui, f, plUiVec2(x, fTop), sText, color);
      return;
    }

    // the longest prefix that leaves room for the ellipsis
    const bool bHasEllipsis = f.m_pFont != nullptr && f.m_pFont->GetGlyph(0x2026) != nullptr;
    const plUiStringView sEllipsis = bHasEllipsis ? plUiStringView("\xE2\x80\xA6") : plUiStringView("...");
    const float fAvailable = rect.width - Measure(f, sEllipsis);

    thread_local plUiArray<plUiTextCaretStop> stops;
    plUiTextLayout::GetCaretStops(f.m_pFont, sText, f.Options(), stops);

    std::uint32_t uiCut = 0;
    for (const plUiTextCaretStop& stop : stops)
    {
      if (stop.m_fX > fAvailable)
        break;
      uiCut = stop.m_uiByteOffset;
    }

    const plUiStringView sPrefix(sText.data(), uiCut);
    std::uint32_t uiPrev = 0;
    const float x = DrawRun(ui, f, plUiVec2(rect.x, fTop), sPrefix, color, &uiPrev);
    DrawRun(ui, f, plUiVec2(x, fTop), sEllipsis, color, &uiPrev);
  }

  bool IsWordChar(std::uint32_t uiCodepoint)
  {
    if (uiCodepoint >= 128)
      return uiCodepoint != 0xA0 && uiCodepoint != 0x3000 && !(uiCodepoint >= 0x2000 && uiCodepoint <= 0x206F);

    return (uiCodepoint >= 'a' && uiCodepoint <= 'z') || (uiCodepoint >= 'A' && uiCodepoint <= 'Z') || (uiCodepoint >= '0' && uiCodepoint <= '9') || uiCodepoint == '_';
  }

  std::uint32_t PrevCharOffset(plUiStringView sText, std::uint32_t uiOffset)
  {
    const char* pStart = sText.data();
    uiOffset = plUiMath::Min(uiOffset, static_cast<std::uint32_t>(sText.size()));
    if (uiOffset == 0)
      return 0;

    --uiOffset;
    while (uiOffset > 0 && !plUiUtf8::IsStartByte(pStart[uiOffset]))
      --uiOffset;
    return uiOffset;
  }

  std::uint32_t NextCharOffset(plUiStringView sText, std::uint32_t uiOffset)
  {
    if (uiOffset >= sText.size())
      return static_cast<std::uint32_t>(sText.size());

    std::size_t uiNext = uiOffset;
    plUiUtf8::DecodeNext(sText, uiNext);
    return static_cast<std::uint32_t>(uiNext);
  }

  std::uint32_t CodepointAt(plUiStringView sText, std::uint32_t uiOffset)
  {
    if (uiOffset >= sText.size())
      return 0;

    std::size_t uiAt = uiOffset;
    return plUiUtf8::DecodeNext(sText, uiAt);
  }

  std::uint32_t PrevWordOffset(plUiStringView sText, std::uint32_t uiOffset)
  {
    // skip the non-word characters before the caret, then the word
    while (uiOffset > 0 && !IsWordChar(CodepointAt(sText, PrevCharOffset(sText, uiOffset))))
      uiOffset = PrevCharOffset(sText, uiOffset);
    while (uiOffset > 0 && IsWordChar(CodepointAt(sText, PrevCharOffset(sText, uiOffset))))
      uiOffset = PrevCharOffset(sText, uiOffset);
    return uiOffset;
  }

  std::uint32_t NextWordOffset(plUiStringView sText, std::uint32_t uiOffset)
  {
    const std::uint32_t uiCount = sText.size();
    if (uiOffset < uiCount && IsWordChar(CodepointAt(sText, uiOffset)))
    {
      while (uiOffset < uiCount && IsWordChar(CodepointAt(sText, uiOffset)))
        uiOffset = NextCharOffset(sText, uiOffset);
    }
    else if (uiOffset < uiCount && CodepointAt(sText, uiOffset) != ' ')
    {
      // punctuation counts as a word of its own
      uiOffset = NextCharOffset(sText, uiOffset);
    }

    while (uiOffset < uiCount && CodepointAt(sText, uiOffset) == ' ')
      uiOffset = NextCharOffset(sText, uiOffset);
    return uiOffset;
  }

  void WordAt(plUiStringView sText, std::uint32_t uiOffset, std::uint32_t& out_uiStart, std::uint32_t& out_uiEnd)
  {
    const std::uint32_t uiCount = sText.size();
    uiOffset = plUiMath::Min(uiOffset, uiCount);

    // at the end of a word, the word before the caret counts
    std::uint32_t uiProbe = uiOffset;
    if (uiProbe == uiCount || (!IsWordChar(CodepointAt(sText, uiProbe)) && uiProbe > 0 && IsWordChar(CodepointAt(sText, PrevCharOffset(sText, uiProbe)))))
      uiProbe = PrevCharOffset(sText, uiProbe);

    const bool bWord = IsWordChar(CodepointAt(sText, uiProbe));
    auto same = [&](std::uint32_t uiAt)
    { return IsWordChar(CodepointAt(sText, uiAt)) == bWord; };

    out_uiStart = uiProbe;
    while (out_uiStart > 0 && same(PrevCharOffset(sText, out_uiStart)))
      out_uiStart = PrevCharOffset(sText, out_uiStart);

    out_uiEnd = uiProbe;
    while (out_uiEnd < uiCount && same(out_uiEnd))
      out_uiEnd = NextCharOffset(sText, out_uiEnd);
  }

  bool Scrollbar(plUiContext& ui, plUiId id, const plUiRect& track, bool bVertical, double fContent, double fView, double& ref_fScroll, float& ref_fGrab)
  {
    const double fMaxScroll = plUiMath::Max(0.0, fContent - fView);
    if (fMaxScroll <= 0.5)
      return false;

    const float fTrackLen = bVertical ? track.height : track.width;
    const float fThumbLen = plUiMath::Clamp(static_cast<float>(fTrackLen * (fView / fContent)), plUiMath::Min(24.0f, fTrackLen), fTrackLen);
    const float fRange = plUiMath::Max(fTrackLen - fThumbLen, 1.0f);
    const float fTrackStart = bVertical ? track.y : track.x;
    const float fMouse = bVertical ? ui.GetInput().m_vMousePos.y : ui.GetInput().m_vMousePos.x;

    bool bHovered = false;
    bool bHeld = false;
    ui.ButtonBehavior(id, track, &bHovered, &bHeld);

    const double fOld = ref_fScroll;
    float fThumbStart = fTrackStart + static_cast<float>(ref_fScroll / fMaxScroll) * fRange;

    if (bHeld)
    {
      if (ui.GetInput().WasButtonPressed(plUiMouseButton::Left))
      {
        // a press on the thumb keeps its grab point; a press on the track centres the thumb under the mouse
        const bool bOnThumb = fMouse >= fThumbStart && fMouse < fThumbStart + fThumbLen;
        ref_fGrab = bOnThumb ? fMouse - fThumbStart : fThumbLen * 0.5f;
      }

      fThumbStart = plUiMath::Clamp(fMouse - ref_fGrab, fTrackStart, fTrackStart + fRange);
      ref_fScroll = (fThumbStart - fTrackStart) / fRange * fMaxScroll;
    }

    ref_fScroll = plUiMath::Clamp(ref_fScroll, 0.0, fMaxScroll);

    const plUiTheme& theme = ui.GetTheme();
    const plUiColor8 thumbColor = bHeld ? theme.m_TextFaint : (bHovered ? plUiTheme::Mix(theme.m_LineStrong, theme.m_TextFaint, 0.5f) : theme.m_LineStrong);
    const float fThickness = (bHovered || bHeld) ? 6.0f : 4.0f;
    const plUiRect thumb = bVertical
                                ? plUiRect(track.x + track.width - fThickness - 2.0f, fThumbStart, fThickness, fThumbLen)
                                : plUiRect(fThumbStart, track.y + track.height - fThickness - 2.0f, fThumbLen, fThickness);
    ui.GetBuilder().AddRect(thumb, thumbColor, fThickness * 0.5f);

    return ref_fScroll != fOld;
  }

  // The sRGB render target blends in linear space, where a translucent accent looks far stronger than the same alpha in
  // the design. The selection colours are therefore opaque mixes over the view background.

  plUiColor8 SelectionFill(const plUiTheme& theme, bool bFocused)
  {
    if (!bFocused)
      return theme.m_SelectionInactive;

    return plUiTheme::Mix(theme.m_Field, theme.m_Accent, theme.m_bLight ? 0.14f : 0.22f);
  }

  plUiColor8 TextSelectionFill(const plUiTheme& theme, bool bFocused)
  {
    if (!bFocused)
      return theme.m_SelectionInactive;

    return plUiTheme::Mix(theme.m_Field, theme.m_Accent, theme.m_bLight ? 0.26f : 0.38f);
  }

  plUiColor8 HoverFill(const plUiTheme& theme)
  {
    return theme.m_RowHover;
  }

  plUiColor8 AltRowFill(const plUiTheme& theme)
  {
    return theme.m_RowAlt;
  }
} // namespace plUiWidgetsShared
