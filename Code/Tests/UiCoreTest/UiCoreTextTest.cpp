// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCoreTest/UiCoreTestPCH.h>

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/Text/UiTextLayout.h>

namespace
{
  /// Base size 48 at which every glyph advances 24 px, with an 'A' + 'V' kerning pair of -6 px.
  plUiFontResourceDescriptor MakeCaretTestFont()
  {
    plUiFontResourceDescriptor desc;
    desc.m_fBaseSize = 48.0f;
    desc.m_fAscent = 36.0f;
    desc.m_fDescent = -12.0f;
    desc.m_fSdfSpread = 8.0f;
    desc.m_uiAtlasWidth = 64;
    desc.m_uiAtlasHeight = 64;
    desc.m_AtlasData.resize(64 * 64, 128);

    for (std::uint32_t c = 32; c < 127; ++c)
    {
      plUiFontGlyph glyph;
      glyph.m_uiCodepoint = c;
      glyph.m_vAtlasSize = (c == ' ') ? plUiVec2U32::MakeZero() : plUiVec2U32(20, 32);
      glyph.m_vBearing = plUiVec2(2.0f, 30.0f);
      glyph.m_fAdvance = 24.0f;
      desc.m_Glyphs.push_back(glyph);
    }

    desc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>('A') << 32) | static_cast<std::uint64_t>('V'), -6.0f);
    return desc;
  }

  /// Base size 16, line height 16, 8 px advance and a 6 x 10 px glyph box 2 px below the line top.
  plUiFontResourceDescriptor MakeCullTestFont()
  {
    plUiFontResourceDescriptor desc;
    desc.m_fBaseSize = 16.0f;
    desc.m_fAscent = 12.0f;
    desc.m_fDescent = -4.0f;
    desc.m_fSdfSpread = 4.0f;
    desc.m_uiAtlasWidth = 64;
    desc.m_uiAtlasHeight = 64;
    desc.m_AtlasData.resize(64 * 64, 128);

    for (std::uint32_t c = 32; c < 127; ++c)
    {
      plUiFontGlyph glyph;
      glyph.m_uiCodepoint = c;
      glyph.m_vAtlasSize = (c == ' ') ? plUiVec2U32::MakeZero() : plUiVec2U32(6, 10);
      glyph.m_vBearing = plUiVec2(1.0f, 10.0f);
      glyph.m_fAdvance = 8.0f;
      desc.m_Glyphs.push_back(glyph);
    }
    return desc;
  }

  std::uint32_t CountQuads(const plUiDrawOutput& output) { return output.m_Vertices.size() / 4; }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiCore, TextCaretMapping)
{
  plUiFontData font;
  font.SetDescriptor(MakeCaretTestFont());

  plUiTextLayoutOptions options;
  options.m_fFontSize = 48.0f;
  options.m_fLetterSpacing = 2.0f;

  // "AVA": V is kerned 6 px towards A; every character is followed by 2 px of letter spacing.
  plUiArray<plUiTextCaretStop> stops;
  plUiTextLayout::GetCaretStops(&font, "AVA", options, stops);
  if (PLUI_TEST_INT(stops.size(), 4))
  {
    PLUI_TEST_FLOAT(stops[0].m_fX, 0.0f, 0.001f);
    PLUI_TEST_FLOAT(stops[1].m_fX, 20.0f, 0.001f);
    PLUI_TEST_FLOAT(stops[2].m_fX, 46.0f, 0.001f);
    PLUI_TEST_FLOAT(stops[3].m_fX, 72.0f, 0.001f);
    PLUI_TEST_INT(stops[3].m_uiByteOffset, 3);
  }

  PLUI_TEST_FLOAT(plUiTextLayout::GetCaretX(&font, "AVA", 1, options), 20.0f, 0.001f);
  PLUI_TEST_FLOAT(plUiTextLayout::GetCaretX(&font, "AVA", 99, options), 72.0f, 0.001f);
  PLUI_TEST_INT(plUiTextLayout::GetByteOffsetAtX(&font, "AVA", 31.0f, options), 1);
  PLUI_TEST_INT(plUiTextLayout::GetByteOffsetAtX(&font, "AVA", 40.0f, options), 2);
  PLUI_TEST_INT(plUiTextLayout::GetByteOffsetAtX(&font, "AVA", -5.0f, options), 0);
  PLUI_TEST_INT(plUiTextLayout::GetByteOffsetAtX(&font, "AVA", 1000.0f, options), 3);

  // The caret stops agree with the layout.
  plUiArray<plUiTextLine> lines;
  plUiTextLayout::Layout(font, "AVA", options, lines);
  PLUI_TEST_FLOAT(lines[0].m_Glyphs[1].m_fPenX, 20.0f, 0.001f);
  PLUI_TEST_FLOAT(lines[0].m_fWidth, 72.0f, 0.001f);

  // Runs measured one after another, kerned across the boundary, add up to the line.
  const float fFirst = plUiTextLayout::MeasureRun(&font, "A", options);
  const float fSecond = plUiTextLayout::MeasureRun(&font, "VA", options, 'A');
  PLUI_TEST_FLOAT(fFirst + fSecond, 72.0f, 0.001f);

  // UTF-8: e-acute has no glyph, takes half an em and two bytes.
  const char* szUtf8 = "A\xC3\xA9"
                       "A";
  plUiTextLayout::GetCaretStops(&font, szUtf8, options, stops);
  if (PLUI_TEST_INT(stops.size(), 4))
  {
    PLUI_TEST_INT(stops[1].m_uiByteOffset, 1);
    PLUI_TEST_INT(stops[2].m_uiByteOffset, 3);
    PLUI_TEST_FLOAT(stops[2].m_fX, 52.0f, 0.001f);
  }
  PLUI_TEST_FLOAT(plUiTextLayout::GetCharacterX(&font, szUtf8, 2, options), 52.0f, 0.001f);
  PLUI_TEST_INT(plUiTextLayout::GetCharacterIndexAtX(&font, szUtf8, 50.0f, options), 2);
  PLUI_TEST_INT(plUiTextLayout::GetByteOffsetAtX(&font, szUtf8, 50.0f, options), 3);

  // The line ends at '\n'.
  PLUI_TEST_FLOAT(plUiTextLayout::MeasureRun(&font, "AB\nCDEF", options), 52.0f, 0.001f);

  // AddTextRun places glyphs like the layout and returns the same pen position.
  plUiDrawOutput output;
  plUiDrawBuilder builder;
  builder.Begin(output, plUiRectU32(0, 0, 400, 100));

  std::uint32_t uiPrev = 0;
  float fPen = builder.AddTextRun(font, 1, plUiVec2(10.0f, 0.0f), "AV", 48.0f, plUiColor8(255, 255, 255, 255), 2.0f, &uiPrev);
  fPen = builder.AddTextRun(font, 1, plUiVec2(fPen, 0.0f), "A", 48.0f, plUiColor8(255, 0, 0, 255), 2.0f, &uiPrev);
  PLUI_TEST_FLOAT(fPen, 82.0f, 0.001f);
  PLUI_TEST_INT(CountQuads(output), 3);
  if (CountQuads(output) == 3)
  {
    // the V glyph's left edge: pen 10 + 20 + bearing 2
    PLUI_TEST_FLOAT(output.m_Vertices[4].m_Position.x, 32.0f, 0.001f);
  }

  // A run outside the clip emits nothing but still advances.
  const std::uint32_t uiBefore = CountQuads(output);
  PLUI_TEST_FLOAT(builder.AddTextRun(font, 1, plUiVec2(0.0f, 500.0f), "AVA", 48.0f, plUiColor8(255, 255, 255, 255), 2.0f), 72.0f, 0.001f);
  PLUI_TEST_INT(CountQuads(output), uiBefore);

  // AddTextLine draws a laid-out line.
  builder.Begin(output, plUiRectU32(0, 0, 400, 100));
  builder.AddTextLine(font, 1, plUiVec2(0.0f, 0.0f), lines[0], 48.0f, plUiColor8(255, 255, 255, 255));
  PLUI_TEST_INT(CountQuads(output), 3);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, TextClipCulling)
{
  plUiFontData font;
  font.SetDescriptor(MakeCullTestFont());

  // 100k lines of 4 glyphs, 16 px apart.
  constexpr std::uint32_t uiLines = 100000;
  plUiString sText;
  sText.reserve(uiLines * 5);
  for (std::uint32_t i = 0; i < uiLines; ++i)
    sText.append("abcd\n");

  plUiDrawOutput output;
  plUiDrawBuilder builder;
  builder.Begin(output, plUiRectU32(0, 0, 800, 600));

  // Line 37 starts at 592 and its glyphs reach into the 600 px view; line 38 does not.
  const plUiRect textRect(0.0f, 0.0f, 800.0f, uiLines * 16.0f);
  builder.AddText(font, 1, textRect, sText, 16.0f, plUiColor8(255, 255, 255, 255));
  PLUI_TEST_INT(CountQuads(output), 38 * 4);

  // Within a clip of 32 px from y = 160, only lines 10 and 11 have glyphs inside.
  builder.Begin(output, plUiRectU32(0, 0, 800, 600));
  builder.PushClip(plUiRect(0.0f, 160.0f, 800.0f, 32.0f));
  builder.AddText(font, 1, textRect, sText, 16.0f, plUiColor8(255, 255, 255, 255));
  builder.PopClip();
  PLUI_TEST_INT(CountQuads(output), 2 * 4);

  // Scrolled half way down and clipped to 32 px, only lines 50000 and 50001 are drawn.
  builder.Begin(output, plUiRectU32(0, 0, 800, 600));
  builder.PushClip(plUiRect(0.0f, 0.0f, 800.0f, 32.0f));
  builder.AddText(font, 1, plUiRect(0.0f, -50000.0f * 16.0f, 800.0f, textRect.height), sText, 16.0f, plUiColor8(255, 255, 255, 255));
  builder.PopClip();
  PLUI_TEST_INT(CountQuads(output), 2 * 4);

  // Glyphs left and right of the clip are skipped too: a clip 16 px wide from x = 8 holds glyphs 1 and 2 of each line.
  builder.Begin(output, plUiRectU32(0, 0, 800, 600));
  builder.PushClip(plUiRect(9.5f, 0.0f, 15.0f, 16.0f));
  builder.AddText(font, 1, textRect, sText, 16.0f, plUiColor8(255, 255, 255, 255));
  builder.PopClip();
  PLUI_TEST_INT(CountQuads(output), 2);

  // Wrapped text is culled per line as well.
  builder.Begin(output, plUiRectU32(0, 0, 800, 600));
  builder.PushClip(plUiRect(0.0f, 0.0f, 800.0f, 16.0f));
  builder.AddText(font, 1, plUiRect(0.0f, 0.0f, 40.0f, 1000.0f), "aaaa bbbb cccc dddd", 16.0f, plUiColor8(255, 255, 255, 255), plUiTextHAlign::Left, plUiTextVAlign::Top, true);
  builder.PopClip();
  PLUI_TEST_INT(CountQuads(output), 4);

  // The logical clip mirrors the scale and origin PushClip applies.
  builder.Begin(output, plUiRectU32(0, 0, 800, 600), 2.0f, plUiVec2(10.0f, 20.0f));
  builder.PushClip(plUiRect(5.0f, 5.0f, 100.0f, 50.0f));
  const plUiRect logical = builder.GetCurrentClipLogical();
  PLUI_TEST_FLOAT(logical.x, 5.0f, 0.001f);
  PLUI_TEST_FLOAT(logical.y, 5.0f, 0.001f);
  PLUI_TEST_FLOAT(logical.width, 100.0f, 0.001f);
  PLUI_TEST_FLOAT(logical.height, 50.0f, 0.001f);
  builder.PopClip();
}

PLUI_CREATE_SIMPLE_TEST(UiCore, FontAtlasGrowth)
{
  // A 64 px atlas holding two glyphs whose pixels are 11 and 22.
  plUiFontResourceDescriptor desc;
  desc.m_fBaseSize = 16.0f;
  desc.m_uiAtlasWidth = 64;
  desc.m_uiAtlasHeight = 64;
  desc.m_AtlasData.resize(64 * 64, 0);
  for (std::uint32_t i = 0; i < 2; ++i)
  {
    plUiFontGlyph& g = desc.m_Glyphs.emplace_back();
    g.m_uiCodepoint = 'a' + i;
    g.m_vAtlasPos = plUiVec2U32(2 + i * 12, 2);
    g.m_vAtlasSize = plUiVec2U32(10, 10);
    g.m_fAdvance = 8.0f;
    for (std::uint32_t y = 0; y < 10; ++y)
      for (std::uint32_t x = 0; x < 10; ++x)
        desc.m_AtlasData[(2 + y) * 64 + 2 + i * 12 + x] = static_cast<std::uint8_t>(11 * (i + 1));
  }

  plUiFontData font;
  font.SetDescriptor(std::move(desc));
  const std::uint32_t uiVersion = font.GetAtlasVersion();

  // 40 more glyphs of 20 x 20 px need a 256 px atlas with 2 px padding.
  plUiArray<plUiFontGlyphBitmap> bitmaps;
  for (std::uint32_t i = 0; i < 40; ++i)
  {
    plUiFontGlyphBitmap& b = bitmaps.emplace_back();
    b.m_Glyph.m_uiCodepoint = 0x2500 + i;
    b.m_Glyph.m_vAtlasSize = plUiVec2U32(20, 20);
    b.m_Glyph.m_fAdvance = 8.0f;
    b.m_Pixels.resize(400, static_cast<std::uint8_t>(100 + i));
  }

  // 'a' is already there and is skipped.
  plUiFontGlyphBitmap& dup = bitmaps.emplace_back();
  dup.m_Glyph.m_uiCodepoint = 'a';
  dup.m_Glyph.m_vAtlasSize = plUiVec2U32(4, 4);
  dup.m_Pixels.resize(16, 255);

  PLUI_TEST_INT(font.AddGlyphs(bitmaps, 2, 4096), 0);
  PLUI_TEST_BOOL(font.GetAtlasVersion() != uiVersion);
  PLUI_TEST_INT(font.GetAtlasWidth(), 256);
  PLUI_TEST_INT(font.GetAtlasHeight(), 256);
  PLUI_TEST_INT(font.GetDescriptor().m_Glyphs.size(), 42);
  PLUI_TEST_INT(font.GetAtlasPixels().size(), 256 * 256);

  // Every glyph's pixels moved with it.
  auto pixelAt = [&](const plUiFontGlyph* pGlyph, std::uint32_t x, std::uint32_t y)
  { return font.GetAtlasPixels()[(pGlyph->m_vAtlasPos.y + y) * font.GetAtlasWidth() + pGlyph->m_vAtlasPos.x + x]; };

  const plUiFontGlyph* pA = font.GetGlyph('a');
  const plUiFontGlyph* pB = font.GetGlyph('b');
  const plUiFontGlyph* pBox = font.GetGlyph(0x2500 + 7);
  if (PLUI_TEST_BOOL(pA != nullptr && pB != nullptr && pBox != nullptr))
  {
    PLUI_TEST_INT(pA->m_vAtlasSize.x, 10);
    PLUI_TEST_INT(pixelAt(pA, 0, 0), 11);
    PLUI_TEST_INT(pixelAt(pA, 9, 9), 11);
    PLUI_TEST_INT(pixelAt(pB, 5, 5), 22);
    PLUI_TEST_INT(pixelAt(pBox, 19, 19), 107);
  }

  // Adding nothing new keeps the version.
  const std::uint32_t uiVersion2 = font.GetAtlasVersion();
  PLUI_TEST_INT(font.AddGlyphs(bitmaps, 2, 4096), 0);
  PLUI_TEST_INT(font.GetAtlasVersion(), uiVersion2);

  // A maximum size that is too small leaves glyphs out and reports how many: four 20 px glyphs fit 64 px, and the small
  // 'a' still fits below them.
  plUiFontResourceDescriptor small;
  small.m_uiAtlasWidth = 32;
  small.m_uiAtlasHeight = 32;
  small.m_AtlasData.resize(32 * 32, 0);
  const std::uint32_t uiLeftOut = plUiFontAtlasPacker::AddGlyphs(small, bitmaps, 2, 64);
  PLUI_TEST_INT(small.m_uiAtlasWidth, 64);
  PLUI_TEST_INT(small.m_Glyphs.size() + uiLeftOut, 41);
  PLUI_TEST_INT(small.m_Glyphs.size(), 5);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, FontKerningLookup)
{
  // ASCII pairs come from a flat table, other pairs from the map; both give the descriptor's values, and 0 elsewhere.
  plUiFontResourceDescriptor desc = MakeCaretTestFont();
  desc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>('T') << 32) | static_cast<std::uint64_t>('o'), -3.0f);
  desc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>(0xE9) << 32) | static_cast<std::uint64_t>('V'), -2.0f);
  desc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>('A') << 32) | static_cast<std::uint64_t>(0x20AC), 1.5f);

  plUiFontData font;
  font.SetDescriptor(plUiFontResourceDescriptor(desc));
  PLUI_TEST_FLOAT(font.GetKerning('A', 'V'), -6.0f, 0.0f);
  PLUI_TEST_FLOAT(font.GetKerning('T', 'o'), -3.0f, 0.0f);
  PLUI_TEST_FLOAT(font.GetKerning(0xE9, 'V'), -2.0f, 0.0f);
  PLUI_TEST_FLOAT(font.GetKerning('A', 0x20AC), 1.5f, 0.0f);
  PLUI_TEST_FLOAT(font.GetKerning('V', 'A'), 0.0f, 0.0f);
  PLUI_TEST_FLOAT(font.GetKerning(0x20AC, 0x20AC), 0.0f, 0.0f);

  // ASCII and other glyph lookups
  PLUI_TEST_BOOL(font.GetGlyph('A') != nullptr && font.GetGlyph('A')->m_uiCodepoint == 'A');
  PLUI_TEST_BOOL(font.GetGlyph(0x20AC) == nullptr);
  PLUI_TEST_BOOL(font.GetGlyph(10) == nullptr);

  // a font without kerning, and a cleared font
  plUiFontResourceDescriptor plain = MakeCullTestFont();
  font.SetDescriptor(std::move(plain));
  PLUI_TEST_FLOAT(font.GetKerning('A', 'V'), 0.0f, 0.0f);
  font.Clear();
  PLUI_TEST_FLOAT(font.GetKerning('A', 'V'), 0.0f, 0.0f);
  PLUI_TEST_BOOL(font.GetGlyph('A') == nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, TextLayoutCache)
{
  plUiFontData font;
  font.SetDescriptor(MakeCaretTestFont());

  // A long wrapped text, so LayoutCached() keeps it.
  plUiString sText;
  for (std::uint32_t i = 0; i < 200; ++i)
    sText.append(i % 7 == 0 ? "AVAV wrap " : "word ");
  PLUI_TEST_BOOL(sText.size() >= plUiTextLayout::CachedLayoutMinBytes);

  plUiTextLayoutOptions options;
  options.m_fFontSize = 24.0f;
  options.m_fWrapWidth = 300.0f;

  auto sameAsLayout = [](const plUiFontData& layoutFont, plUiStringView sLayoutText, const plUiTextLayoutOptions& layoutOptions, const plUiArray<plUiTextLine>& cached)
  {
    plUiArray<plUiTextLine> fresh;
    plUiTextLayout::Layout(layoutFont, sLayoutText, layoutOptions, fresh);
    if (fresh.size() != cached.size())
      return false;

    for (std::uint32_t l = 0; l < fresh.size(); ++l)
    {
      if (fresh[l].m_fWidth != cached[l].m_fWidth || fresh[l].m_Glyphs.size() != cached[l].m_Glyphs.size())
        return false;

      for (std::uint32_t g = 0; g < fresh[l].m_Glyphs.size(); ++g)
      {
        const plUiTextGlyph& a = fresh[l].m_Glyphs[g];
        const plUiTextGlyph& b = cached[l].m_Glyphs[g];
        if (a.m_pGlyph != b.m_pGlyph || a.m_uiCodepoint != b.m_uiCodepoint || a.m_fPenX != b.m_fPenX)
          return false;
      }
    }
    return true;
  };

  plUiArray<plUiTextLine> scratch;
  const plUiArray<plUiTextLine>* pFirst = &plUiTextLayout::LayoutCached(font, sText, options, scratch);
  PLUI_TEST_BOOL(pFirst != &scratch);
  PLUI_TEST_BOOL(sameAsLayout(font, sText, options, *pFirst));

  // the same text again is the same cached result, even from a different buffer with equal bytes
  const plUiString sCopy = sText;
  PLUI_TEST_BOOL(&plUiTextLayout::LayoutCached(font, sCopy, options, scratch) == pFirst);

  // a changed byte, wrap width, size or letter spacing is laid out again
  plUiString sChanged = sText;
  sChanged[sChanged.size() / 2] = 'X';
  PLUI_TEST_BOOL(sameAsLayout(font, sChanged, options, plUiTextLayout::LayoutCached(font, sChanged, options, scratch)));

  plUiTextLayoutOptions other = options;
  other.m_fWrapWidth = 200.0f;
  PLUI_TEST_BOOL(sameAsLayout(font, sText, other, plUiTextLayout::LayoutCached(font, sText, other, scratch)));
  other = options;
  other.m_fFontSize = 30.0f;
  PLUI_TEST_BOOL(sameAsLayout(font, sText, other, plUiTextLayout::LayoutCached(font, sText, other, scratch)));
  other = options;
  other.m_fLetterSpacing = 1.0f;
  PLUI_TEST_BOOL(sameAsLayout(font, sText, other, plUiTextLayout::LayoutCached(font, sText, other, scratch)));

  // a font change (new glyph pointers and metrics) and another font object never reuse a result
  const std::uint64_t uiRevision = font.GetRevision();
  plUiFontResourceDescriptor wider = MakeCaretTestFont();
  for (plUiFontGlyph& glyph : wider.m_Glyphs)
    glyph.m_fAdvance = 30.0f;
  font.SetDescriptor(std::move(wider));
  PLUI_TEST_BOOL(font.GetRevision() != uiRevision);
  PLUI_TEST_BOOL(sameAsLayout(font, sText, options, plUiTextLayout::LayoutCached(font, sText, options, scratch)));

  plUiFontData copy = font;
  PLUI_TEST_BOOL(copy.GetRevision() != font.GetRevision());
  PLUI_TEST_BOOL(sameAsLayout(copy, sText, options, plUiTextLayout::LayoutCached(copy, sText, options, scratch)));

  // short texts go through the scratch buffer
  PLUI_TEST_BOOL(&plUiTextLayout::LayoutCached(font, "short", options, scratch) == &scratch);

  // Measure() agrees with a fresh layout
  const plUiVec2 vMeasured = plUiTextLayout::Measure(&font, sText, options);
  plUiArray<plUiTextLine> fresh;
  plUiTextLayout::Layout(font, sText, options, fresh);
  float fWidest = 0.0f;
  for (const plUiTextLine& line : fresh)
    fWidest = plUiMath::Max(fWidest, line.m_fWidth);
  PLUI_TEST_FLOAT(vMeasured.x, fWidest, 0.0f);
  PLUI_TEST_FLOAT(vMeasured.y, fresh.size() * plUiTextLayout::GetLineHeight(&font, options), 0.0f);
}
