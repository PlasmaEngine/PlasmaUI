// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiVec.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/UiCoreDLL.h>


/// \brief One placed glyph of a laid-out text line.
///
/// m_pGlyph is nullptr for a character the font has no glyph for: it still advances by half an em and draws as an
/// outlined box, so a missing glyph is visible instead of silently leaving a gap.
struct plUiTextGlyph
{
  /// Points into the font's glyph table: valid until the font's atlas version (plUiFontData::GetAtlasVersion())
  /// changes, so a layout kept across frames must be redone after glyphs are added.
  const plUiFontGlyph* m_pGlyph = nullptr;
  std::uint32_t m_uiCodepoint = 0;
  float m_fPenX = 0.0f; ///< px from the line start
};

struct plUiTextLine
{
  plUiSmallArray<plUiTextGlyph, 32> m_Glyphs;
  float m_fWidth = 0.0f; ///< px; a wrapped line ends before its trailing space
};

/// \brief A caret position on a single line: the byte offset of a character boundary and its x in px from the line start.
struct plUiTextCaretStop
{
  std::uint32_t m_uiByteOffset = 0;
  float m_fX = 0.0f;
};

struct plUiTextLayoutOptions
{
  float m_fFontSize = 16.0f;       ///< px
  float m_fWrapWidth = 0.0f;       ///< px; 0 = only '\n' breaks lines (no wrapping)
  float m_fLetterSpacing = 0.0f;   ///< px after every character
  float m_fLineHeightScale = 1.0f; ///< multiple of the font's line height
};

/// \brief What plUiTextLayout::ComputeShrinkSize() settles on.
struct plUiShrinkResult
{
  float m_fFontSize = 0.0f; ///< px
  bool m_bFits = false;     ///< whether the text fits at that size
};

/// \brief Text layout shared by drawing, measuring (Fit content, Shrink) and the Text fit report, so all of them break
/// lines and advance glyphs identically.
///
/// Only glyph metrics are used; a font without an atlas (a test font, or one whose texture is not created
/// yet) lays out the same way.
///
/// A function that needs glyphs takes the font by reference. One that takes a pointer works without a font too
/// (nullptr): it then estimates with the debug font's metrics (kDebugFontAdvance, kDebugFontLineHeight).
class PLUI_CORE_API plUiTextLayout
{
public:
  /// Breaks sText into lines and places their glyphs.
  static void Layout(const plUiFontData& font, plUiStringView sText, const plUiTextLayoutOptions& options, plUiArray<plUiTextLine>& out_lines);

  /// Lays out sText exactly like Layout() and returns the lines.
  ///
  /// A text of kCachedLayoutMinBytes or more is kept in a small per-thread cache keyed by its bytes, the font's
  /// GetRevision() and the options, so a long text drawn or measured again unchanged is not laid out again. Shorter
  /// texts are laid out into ref_scratch. The result is valid until the next call on the same thread.
  static const plUiArray<plUiTextLine>& LayoutCached(const plUiFontData& font, plUiStringView sText, const plUiTextLayoutOptions& options, plUiArray<plUiTextLine>& ref_scratch)
  {
    // inline, so the many short labels of a frame pay nothing for the cache
    if (sText.size() < kCachedLayoutMinBytes)
    {
      Layout(font, sText, options, ref_scratch);
      return ref_scratch;
    }
    return LayoutLongCached(font, sText, options);
  }

  /// The text length from which LayoutCached() keeps results, in bytes.
  static constexpr std::uint32_t kCachedLayoutMinBytes = 256;

  /// The width of the widest line and the height of all lines, in px. Without a font (nullptr) the debug font's
  /// metrics are estimated.
  static plUiVec2 Measure(const plUiFontData* pFont, plUiStringView sText, const plUiTextLayoutOptions& options);

  /// The height of one line in px, including the line height scale.
  static float GetLineHeight(const plUiFontData* pFont, const plUiTextLayoutOptions& options);

  /// The px between a line's top and its baseline: the ascent plus half the extra leading of LineHeight.
  static float GetBaselineOffset(const plUiFontData& font, const plUiTextLayoutOptions& options);

  /// Adds every character of sText the font has no glyph for. Spaces and control characters never count.
  static void CollectMissingGlyphs(const plUiFontData& font, plUiStringView sText, plUiHashSet<std::uint32_t>& ref_missing);

  /// The font size Shrink settles on: the largest whole px size from fMinSize to options.m_fFontSize at which sText,
  /// laid out with the other options (wrapping when options.m_fWrapWidth is not 0), fits vAvailable. When it fits at
  /// no size, m_bFits is false and the size is fMinSize; the text is then drawn at that size and truncated.
  static plUiShrinkResult ComputeShrinkSize(const plUiFontData* pFont, plUiStringView sText, const plUiTextLayoutOptions& options, const plUiVec2& vAvailable, float fMinSize);

  /// \name Single-line caret mapping
  ///
  /// These treat sLine as one unwrapped line that ends at its first '\n'. Positions honour kerning and letter spacing
  /// exactly as Layout() and plUiDrawBuilder::AddTextRun() place glyphs. Byte offsets always fall on UTF-8 character
  /// boundaries. Without a font (nullptr) the debug font's metrics are used.
  ///@{

  /// One stop before every character and one after the last, in order.
  static void GetCaretStops(const plUiFontData* pFont, plUiStringView sLine, const plUiTextLayoutOptions& options, plUiArray<plUiTextCaretStop>& out_stops);

  /// The x of the caret at uiByteOffset. An offset inside a character counts as the start of that character; an offset
  /// past the line end gives the line width.
  static float GetCaretX(const plUiFontData* pFont, plUiStringView sLine, std::uint32_t uiByteOffset, const plUiTextLayoutOptions& options);

  /// The byte offset of the character boundary nearest to fX, clamped to the line.
  static std::uint32_t GetByteOffsetAtX(const plUiFontData* pFont, plUiStringView sLine, float fX, const plUiTextLayoutOptions& options);

  /// The x of the caret before the character with index uiCharIndex (in code points, not bytes).
  static float GetCharacterX(const plUiFontData* pFont, plUiStringView sLine, std::uint32_t uiCharIndex, const plUiTextLayoutOptions& options);

  /// The index (in code points) of the character boundary nearest to fX, clamped to the line.
  static std::uint32_t GetCharacterIndexAtX(const plUiFontData* pFont, plUiStringView sLine, float fX, const plUiTextLayoutOptions& options);

  /// The advance of sRun in px, kerned against uiPrevCodepoint (0 for none), so runs measured one after another add up
  /// to the width of the whole line.
  static float MeasureRun(const plUiFontData* pFont, plUiStringView sRun, const plUiTextLayoutOptions& options, std::uint32_t uiPrevCodepoint = 0);

  ///@}

  /// The advance of a character the font has no glyph for, in em.
  static constexpr float kMissingGlyphAdvance = 0.5f;

private:
  static const plUiArray<plUiTextLine>& LayoutLongCached(const plUiFontData& font, plUiStringView sText, const plUiTextLayoutOptions& options);

public:
  /// The debug font's character width and line height, in em (used when no SDF font is set).
  static constexpr float kDebugFontAdvance = 0.6f;
  static constexpr float kDebugFontLineHeight = 1.2f;
};

/// \brief Pseudo-localization: accents every letter and pads the text by fExpansion (0.4 = 40% longer), in brackets,
/// so untranslated, truncated and too-tight texts stand out: "Options" becomes "[Öþţîöñš ~~~]".
PLUI_CORE_API void plUiPseudoLocalize(plUiStringView sText, float fExpansion, plUiString& out_sResult);
