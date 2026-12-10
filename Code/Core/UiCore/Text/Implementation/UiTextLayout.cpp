// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiBase/UiString.h>
#include <UiCore/Text/UiTextLayout.h>

#include <cstring>

namespace
{
  bool IsSpace(std::uint32_t uiCodepoint)
  {
    return uiCodepoint == ' ' || uiCodepoint == 0x3000; // ideographic space
  }

  /// The advance of one character in px (letter spacing excluded).
  float GetAdvance(const plUiFontData& font, const plUiFontGlyph* pGlyph, std::uint32_t uiCodepoint, float fScale)
  {
    if (pGlyph != nullptr)
      return pGlyph->m_fAdvance * fScale;

    const float fEm = font.GetBaseSize() * fScale;
    return IsSpace(uiCodepoint) ? fEm * 0.25f : fEm * plUiTextLayout::MissingGlyphAdvance;
  }

  /// Moves the word after the last space of a too-long line to a new line (or hard-breaks without a space).
  void BreakLine(plUiArray<plUiTextLine>& ref_lines, std::int32_t iBreakGlyph, float& ref_fPen, std::uint32_t& ref_uiPrevCp)
  {
    // grow first, then take references (growth invalidates them)
    ref_lines.emplace_back();
    plUiTextLine& next = ref_lines[ref_lines.size() - 1];
    plUiTextLine& prev = ref_lines[ref_lines.size() - 2];

    if (iBreakGlyph < 1)
    {
      // no space on this line: break before the incoming glyph
      prev.m_fWidth = ref_fPen;
      ref_fPen = 0.0f;
      ref_uiPrevCp = 0;
      return;
    }

    // the line ends before its trailing space
    prev.m_fWidth = prev.m_Glyphs[iBreakGlyph - 1].m_fPenX;

    if (static_cast<std::uint32_t>(iBreakGlyph) >= prev.m_Glyphs.size())
    {
      ref_fPen = 0.0f;
      ref_uiPrevCp = 0;
      return;
    }

    // the started word moves on, re-based to pen 0; kerning continues inside it
    const float fBasePen = prev.m_Glyphs[iBreakGlyph].m_fPenX;
    for (std::uint32_t g = iBreakGlyph; g < prev.m_Glyphs.size(); ++g)
    {
      plUiTextGlyph& moved = next.m_Glyphs.emplace_back();
      moved = prev.m_Glyphs[g];
      moved.m_fPenX -= fBasePen;
    }

    prev.m_Glyphs.resize(iBreakGlyph);
    ref_fPen -= fBasePen;
  }

  plUiVec2 MeasureWithDebugFont(plUiStringView sText, const plUiTextLayoutOptions& options)
  {
    const float fAdvance = options.m_fFontSize * plUiTextLayout::DebugFontAdvance + options.m_fLetterSpacing;
    const float fLineHeight = options.m_fFontSize * plUiTextLayout::DebugFontLineHeight * options.m_fLineHeightScale;
    const std::uint32_t uiPerLine = options.m_fWrapWidth > 0.0f && fAdvance > 0.0f ? plUiMath::Max(1u, static_cast<std::uint32_t>(options.m_fWrapWidth / fAdvance)) : 0xFFFFFFFFu;

    std::uint32_t uiLines = 1;
    std::uint32_t uiColumn = 0;
    std::uint32_t uiWidest = 0;

    for (const char32_t cChar : plUiUtf8::Characters(sText))
    {
      if (cChar == '\n' || uiColumn == uiPerLine)
      {
        ++uiLines;
        uiColumn = 0;

        if (cChar == '\n')
          continue;
      }

      ++uiColumn;
      uiWidest = plUiMath::Max(uiWidest, uiColumn);
    }

    return plUiVec2(uiWidest * fAdvance, uiLines * fLineHeight);
  }
} // namespace

void plUiTextLayout::Layout(const plUiFontData& font, plUiStringView sText, const plUiTextLayoutOptions& options, plUiArray<plUiTextLine>& out_lines)
{
  out_lines.clear();
  out_lines.emplace_back();

  const float fScale = options.m_fFontSize / font.GetBaseSize();
  const bool bWrap = options.m_fWrapWidth > 0.0f;

  std::uint32_t uiPrevCp = 0;
  float fPen = 0.0f;
  std::int32_t iBreakGlyph = -1; // first glyph index after the last space of the current line

  for (const char32_t cChar : plUiUtf8::Characters(sText))
  {
    const std::uint32_t uiCp = cChar;

    if (uiCp == '\n')
    {
      out_lines.back().m_fWidth = fPen;
      out_lines.emplace_back();
      fPen = 0.0f;
      uiPrevCp = 0;
      iBreakGlyph = -1;
      continue;
    }

    if (uiCp < 32)
      continue;

    const plUiFontGlyph* pGlyph = font.GetGlyph(uiCp);
    const float fAdvance = GetAdvance(font, pGlyph, uiCp, fScale) + options.m_fLetterSpacing;
    float fKern = (uiPrevCp != 0 && pGlyph != nullptr) ? font.GetKerning(uiPrevCp, uiCp) * fScale : 0.0f;

    // the incoming glyph would exceed the width: break at the last space if any
    if (bWrap && !IsSpace(uiCp) && !out_lines.back().m_Glyphs.empty() && fPen + fKern + fAdvance > options.m_fWrapWidth)
    {
      BreakLine(out_lines, iBreakGlyph, fPen, uiPrevCp);
      iBreakGlyph = -1;
      fKern = (uiPrevCp != 0 && pGlyph != nullptr) ? font.GetKerning(uiPrevCp, uiCp) * fScale : 0.0f;
    }

    fPen += fKern;

    plUiTextGlyph& glyph = out_lines.back().m_Glyphs.emplace_back();
    glyph.m_pGlyph = pGlyph;
    glyph.m_uiCodepoint = uiCp;
    glyph.m_fPenX = fPen;

    fPen += fAdvance;

    if (IsSpace(uiCp))
      iBreakGlyph = static_cast<std::int32_t>(out_lines.back().m_Glyphs.size());

    uiPrevCp = uiCp;
  }

  out_lines.back().m_fWidth = fPen;
}

namespace
{
  /// The per-thread cache of LayoutCached(): a few long texts with their lines, the least recently used one replaced.
  struct LayoutCache
  {
    struct Entry
    {
      plUiString m_sText;
      std::uint64_t m_uiFontRevision = 0;
      float m_fFontSize = 0.0f;
      float m_fWrapWidth = 0.0f;
      float m_fLetterSpacing = 0.0f;
      std::uint64_t m_uiLastUse = 0;
      plUiArray<plUiTextLine> m_Lines;
    };

    static constexpr std::uint32_t EntryCount = 32;
    Entry m_Entries[EntryCount];
    std::uint64_t m_uiUseCounter = 0;
  };
} // namespace

const plUiArray<plUiTextLine>& plUiTextLayout::LayoutLongCached(const plUiFontData& font, plUiStringView sText, const plUiTextLayoutOptions& options)
{
  thread_local LayoutCache cache;
  const std::uint64_t uiFontRevision = font.GetRevision();
  const std::uint64_t uiUse = ++cache.m_uiUseCounter;

  LayoutCache::Entry* pOldest = &cache.m_Entries[0];
  for (LayoutCache::Entry& entry : cache.m_Entries)
  {
    // a fresh entry has font revision 0, which no font has
    if (entry.m_uiFontRevision == uiFontRevision && entry.m_fFontSize == options.m_fFontSize && entry.m_fWrapWidth == options.m_fWrapWidth &&
        entry.m_fLetterSpacing == options.m_fLetterSpacing && entry.m_sText.size() == sText.size() &&
        std::memcmp(entry.m_sText.data(), sText.data(), sText.size()) == 0)
    {
      entry.m_uiLastUse = uiUse;
      return entry.m_Lines;
    }

    if (entry.m_uiLastUse < pOldest->m_uiLastUse)
      pOldest = &entry;
  }

  pOldest->m_sText.assign(sText.data(), sText.size());
  pOldest->m_uiFontRevision = uiFontRevision;
  pOldest->m_fFontSize = options.m_fFontSize;
  pOldest->m_fWrapWidth = options.m_fWrapWidth;
  pOldest->m_fLetterSpacing = options.m_fLetterSpacing;
  pOldest->m_uiLastUse = uiUse;
  Layout(font, sText, options, pOldest->m_Lines);
  return pOldest->m_Lines;
}

namespace
{
  /// Calls func(uiByteOffset, fX) for every caret stop of the first line of sLine, in order: one before every
  /// character and one at the end. func returns false to stop early.
  template <typename FUNC>
  void ForEachCaretStop(const plUiFontData* pFont, plUiStringView sLine, const plUiTextLayoutOptions& options, std::uint32_t uiPrevCp, FUNC func)
  {
    const bool bDebugFont = pFont == nullptr || pFont->GetBaseSize() <= 0.0f;
    const float fScale = bDebugFont ? 0.0f : options.m_fFontSize / pFont->GetBaseSize();
    const float fDebugAdvance = options.m_fFontSize * plUiTextLayout::DebugFontAdvance;

    const char* pStart = sLine.data();
    const char* pEnd = sLine.data() + sLine.size();
    const char* p = pStart;
    float fPen = 0.0f;

    while (p < pEnd)
    {
      const char* pChar = p;
      const std::uint32_t uiCp = plUiUtf8::DecodeNext(p, pEnd);

      const std::uint32_t uiOffset = static_cast<std::uint32_t>(pChar - pStart);

      if (uiCp == '\n')
      {
        func(uiOffset, fPen);
        return;
      }

      // control characters take no space, like in Layout()
      if (uiCp < 32)
      {
        if (!func(uiOffset, fPen))
          return;
        continue;
      }

      if (bDebugFont)
      {
        if (!func(uiOffset, fPen))
          return;
        fPen += fDebugAdvance + options.m_fLetterSpacing;
        continue;
      }

      const plUiFontGlyph* pGlyph = pFont->GetGlyph(uiCp);
      if (uiPrevCp != 0 && pGlyph != nullptr)
        fPen += pFont->GetKerning(uiPrevCp, uiCp) * fScale;

      if (!func(uiOffset, fPen))
        return;

      fPen += GetAdvance(*pFont, pGlyph, uiCp, fScale) + options.m_fLetterSpacing;
      uiPrevCp = uiCp;
    }

    func(static_cast<std::uint32_t>(pEnd - pStart), fPen);
  }
} // namespace

void plUiTextLayout::GetCaretStops(const plUiFontData* pFont, plUiStringView sLine, const plUiTextLayoutOptions& options, plUiArray<plUiTextCaretStop>& out_stops)
{
  out_stops.clear();
  ForEachCaretStop(pFont, sLine, options, 0, [&](std::uint32_t uiOffset, float fX)
    {
      out_stops.push_back({uiOffset, fX});
      return true;
    });
}

float plUiTextLayout::GetCaretX(const plUiFontData* pFont, plUiStringView sLine, std::uint32_t uiByteOffset, const plUiTextLayoutOptions& options)
{
  float fResult = 0.0f;
  ForEachCaretStop(pFont, sLine, options, 0, [&](std::uint32_t uiOffset, float fX)
    {
      if (uiOffset > uiByteOffset)
        return false;
      fResult = fX;
      return true;
    });
  return fResult;
}

std::uint32_t plUiTextLayout::GetByteOffsetAtX(const plUiFontData* pFont, plUiStringView sLine, float fX, const plUiTextLayoutOptions& options)
{
  std::uint32_t uiBest = 0;
  float fPrevX = 0.0f;
  bool bFirst = true;
  ForEachCaretStop(pFont, sLine, options, 0, [&](std::uint32_t uiOffset, float fStopX)
    {
      if (bFirst || fStopX <= fX)
      {
        uiBest = uiOffset;
        fPrevX = fStopX;
        bFirst = false;
        return true;
      }

      // fX lies between the previous stop and this one: the nearer one wins
      if (fStopX - fX < fX - fPrevX)
        uiBest = uiOffset;
      return false;
    });
  return uiBest;
}

float plUiTextLayout::GetCharacterX(const plUiFontData* pFont, plUiStringView sLine, std::uint32_t uiCharIndex, const plUiTextLayoutOptions& options)
{
  float fResult = 0.0f;
  std::uint32_t uiIndex = 0;
  ForEachCaretStop(pFont, sLine, options, 0, [&](std::uint32_t, float fX)
    {
      fResult = fX;
      return uiIndex++ < uiCharIndex;
    });
  return fResult;
}

std::uint32_t plUiTextLayout::GetCharacterIndexAtX(const plUiFontData* pFont, plUiStringView sLine, float fX, const plUiTextLayoutOptions& options)
{
  std::uint32_t uiIndex = 0;
  std::uint32_t uiBest = 0;
  float fPrevX = 0.0f;
  ForEachCaretStop(pFont, sLine, options, 0, [&](std::uint32_t, float fStopX)
    {
      if (uiIndex == 0 || fStopX <= fX)
      {
        uiBest = uiIndex++;
        fPrevX = fStopX;
        return true;
      }

      if (fStopX - fX < fX - fPrevX)
        uiBest = uiIndex;
      return false;
    });
  return uiBest;
}

float plUiTextLayout::MeasureRun(const plUiFontData* pFont, plUiStringView sRun, const plUiTextLayoutOptions& options, std::uint32_t uiPrevCodepoint)
{
  float fWidth = 0.0f;
  ForEachCaretStop(pFont, sRun, options, uiPrevCodepoint, [&](std::uint32_t, float fX)
    {
      fWidth = fX;
      return true;
    });
  return fWidth;
}

plUiVec2 plUiTextLayout::Measure(const plUiFontData* pFont, plUiStringView sText, const plUiTextLayoutOptions& options)
{
  if (sText.empty())
    return plUiVec2::MakeZero();

  if (pFont == nullptr || pFont->GetBaseSize() <= 0.0f)
    return MeasureWithDebugFont(sText, options);

  // Measuring runs for most widgets every frame; a reused buffer keeps it from allocating.
  thread_local plUiArray<plUiTextLine> scratch;
  const plUiArray<plUiTextLine>& lines = LayoutCached(*pFont, sText, options, scratch);

  float fWidest = 0.0f;
  for (const plUiTextLine& line : lines)
    fWidest = plUiMath::Max(fWidest, line.m_fWidth);

  return plUiVec2(fWidest, lines.size() * GetLineHeight(pFont, options));
}

float plUiTextLayout::GetLineHeight(const plUiFontData* pFont, const plUiTextLayoutOptions& options)
{
  if (pFont == nullptr || pFont->GetBaseSize() <= 0.0f)
    return options.m_fFontSize * DebugFontLineHeight * options.m_fLineHeightScale;

  return pFont->GetLineHeight() * (options.m_fFontSize / pFont->GetBaseSize()) * options.m_fLineHeightScale;
}

float plUiTextLayout::GetBaselineOffset(const plUiFontData& font, const plUiTextLayoutOptions& options)
{
  const float fScale = options.m_fFontSize / font.GetBaseSize();
  const float fNatural = font.GetLineHeight() * fScale;
  const float fLeading = fNatural * (options.m_fLineHeightScale - 1.0f);
  return font.GetAscent() * fScale + fLeading * 0.5f;
}

void plUiTextLayout::CollectMissingGlyphs(const plUiFontData& font, plUiStringView sText, plUiHashSet<std::uint32_t>& inout_missing)
{
  for (const char32_t cChar : plUiUtf8::Characters(sText))
  {
    const std::uint32_t uiCp = cChar;

    if (uiCp < 32 || IsSpace(uiCp))
      continue;

    if (font.GetGlyph(uiCp) == nullptr)
      inout_missing.insert(uiCp);
  }
}

float plUiTextLayout::ComputeShrinkSize(const plUiFontData* pFont, plUiStringView sText, plUiTextLayoutOptions options, bool bWrap, const plUiVec2& vAvailable, float fMinSize, bool* out_pFits)
{
  const float fMax = plUiMath::Max(options.m_fFontSize, 1.0f);
  const float fMin = plUiMath::Clamp(fMinSize, 1.0f, fMax);
  options.m_fWrapWidth = bWrap ? vAvailable.x : 0.0f;

  auto fits = [&](float fSize)
  {
    options.m_fFontSize = fSize;
    const plUiVec2 vSize = Measure(pFont, sText, options);
    return vSize.x <= vAvailable.x + 0.5f && vSize.y <= vAvailable.y + 0.5f;
  };

  if (fits(fMax))
  {
    if (out_pFits != nullptr)
      *out_pFits = true;
    return fMax;
  }

  // whole px sizes: the largest one that fits
  std::int32_t iLow = static_cast<std::int32_t>(plUiMath::Ceil(fMin));
  std::int32_t iHigh = static_cast<std::int32_t>(plUiMath::Floor(fMax)) - 1;
  std::int32_t iBest = -1;

  while (iLow <= iHigh)
  {
    const std::int32_t iMid = (iLow + iHigh) / 2;
    if (fits(static_cast<float>(iMid)))
    {
      iBest = iMid;
      iLow = iMid + 1;
    }
    else
    {
      iHigh = iMid - 1;
    }
  }

  if (out_pFits != nullptr)
    *out_pFits = iBest >= 0;

  return iBest >= 0 ? static_cast<float>(iBest) : fMin;
}

void plUiPseudoLocalize(plUiStringView sText, float fExpansion, plUiString& out_sResult)
{
  // one accented look-alike per ASCII letter; everything else stays as it is
  static const char* s_szLower[26] = {"\xC3\xA1", "\xC6\x80", "\xC3\xA7", "\xC3\xB0", "\xC3\xA9", "\xC6\x92", "\xC4\x9D", "\xC4\xA5", "\xC3\xAE", "\xC4\xB5", "\xC4\xB7", "\xC4\xBC", "\xC9\xB1",
    "\xC3\xB1", "\xC3\xB6", "\xC3\xBE", "\xC7\xAB", "\xC5\x99", "\xC5\xA1", "\xC5\xA3", "\xC3\xBB", "\xE1\xB9\xBD", "\xC5\xB5", "\xE1\xBA\x8B", "\xC3\xBD", "\xC5\xBE"};
  static const char* s_szUpper[26] = {"\xC3\x85", "\xC6\x81", "\xC3\x87", "\xC3\x90", "\xC3\x89", "\xC6\x91", "\xC4\x9C", "\xC4\xA4", "\xC3\x8E", "\xC4\xB4", "\xC4\xB6", "\xC4\xBB", "\xE1\xB8\xBE",
    "\xC3\x91", "\xC3\x96", "\xC3\x9E", "\xC7\xAA", "\xC5\x98", "\xC5\xA0", "\xC5\xA2", "\xC3\x9B", "\xE1\xB9\xBC", "\xC5\xB4", "\xE1\xBA\x8A", "\xC3\x9D", "\xC5\xBD"};

  out_sResult.clear();
  out_sResult.append("[");

  std::uint32_t uiCharacters = 0;
  for (const char32_t cChar : plUiUtf8::Characters(sText))
  {
    const std::uint32_t uiCp = cChar;
    ++uiCharacters;

    if (uiCp >= 'a' && uiCp <= 'z')
      out_sResult.append(s_szLower[uiCp - 'a']);
    else if (uiCp >= 'A' && uiCp <= 'Z')
      out_sResult.append(s_szUpper[uiCp - 'A']);
    else
      plUiUtf8::Append(out_sResult, cChar);
  }

  const std::uint32_t uiPadding = static_cast<std::uint32_t>(plUiMath::Ceil(uiCharacters * plUiMath::Max(fExpansion, 0.0f)));
  if (uiPadding > 0)
  {
    out_sResult.append(" ");
    for (std::uint32_t i = 0; i < uiPadding; ++i)
      out_sResult.append("~");
  }

  out_sResult.append("]");
}
