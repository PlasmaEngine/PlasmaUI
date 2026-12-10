// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiFuzzTest/UiFuzzTestPCH.h>

#include <UiBase/UiFile.h>
#include <UiFontFreeType/UiFontFreeType.h>
#include <UiFuzzTest/UiFuzz.h>

#include <cstring>

namespace
{
  plUiResult LoadFont(plUiStringView sName, plUiArray<std::uint8_t>& out_bytes)
  {
    plUiString sPath(plUiFile::GetApplicationDirectory());
    plUiPath::Append(sPath, "../../Code/Platform/UiPlatformWeb/Fonts", sName);
    plUiPath::MakeClean(sPath);

    PLUI_SUCCEED_OR_RETURN(plUiFile::ReadBytes(sPath, out_bytes));
    return out_bytes.empty() ? PLUI_FAILURE : PLUI_SUCCESS;
  }

  /// Glyphs lie inside the atlas, the atlas holds width x height texels and nothing is NaN.
  bool IsDescriptorSane(const plUiFontResourceDescriptor& desc)
  {
    if (desc.m_AtlasData.size() != desc.m_uiAtlasWidth * desc.m_uiAtlasHeight)
      return false;
    for (const plUiFontGlyph& glyph : desc.m_Glyphs)
    {
      if (glyph.m_vAtlasPos.x + glyph.m_vAtlasSize.x > desc.m_uiAtlasWidth || glyph.m_vAtlasPos.y + glyph.m_vAtlasSize.y > desc.m_uiAtlasHeight)
        return false;
      if (!plUiMath::IsFinite(glyph.m_fAdvance) || !plUiMath::IsFinite(glyph.m_vBearing.x) || !plUiMath::IsFinite(glyph.m_vBearing.y))
        return false;
    }
    return plUiMath::IsFinite(desc.m_fAscent) && plUiMath::IsFinite(desc.m_fDescent) && plUiMath::IsFinite(desc.m_fLineGap);
  }

  /// Flips, overwrites, truncates or splices bytes of a valid font, so FreeType sees damaged tables.
  void Mutate(plUiFuzz& fuzz, plUiArray<std::uint8_t>& ref_bytes)
  {
    const std::uint32_t uiEdits = 1 + fuzz.Below(16);
    for (std::uint32_t e = 0; e < uiEdits && !ref_bytes.empty(); ++e)
    {
      const std::uint32_t uiAt = fuzz.Chance(50) ? fuzz.Below(plUiMath::Min(static_cast<std::uint32_t>(ref_bytes.size()), 1024u)) : fuzz.Below(static_cast<std::uint32_t>(ref_bytes.size()));
      switch (fuzz.Below(5))
      {
        case 0: ref_bytes[uiAt] ^= static_cast<std::uint8_t>(1u << fuzz.Below(8)); break;
        case 1: ref_bytes[uiAt] = static_cast<std::uint8_t>(fuzz.U32()); break;
        case 2: ref_bytes[uiAt] = fuzz.Chance(50) ? 0xFF : 0x00; break;
        case 3: ref_bytes.resize(uiAt); break;
        default:
        {
          const std::uint32_t uiFrom = fuzz.Below(ref_bytes.size());
          const std::uint32_t uiLength = plUiMath::Min(fuzz.Below(64), static_cast<std::uint32_t>(ref_bytes.size()) - plUiMath::Max(uiAt, uiFrom));
          std::memmove(ref_bytes.data() + uiAt, ref_bytes.data() + uiFrom, uiLength);
          break;
        }
      }
    }
  }

  plUiFontBakeOptions RandomOptions(plUiFuzz& fuzz, plUiArray<std::uint32_t>& ref_extra, plUiArray<plUiCodepointRange>& ref_ranges)
  {
    plUiFontBakeOptions options;
    options.m_uiBaseSize = fuzz.Chance(5) ? fuzz.Below(3) : 6 + fuzz.Below(60);
    options.m_uiAtlasSize = fuzz.Chance(5) ? fuzz.Below(16) : (1u << (6 + fuzz.Below(5)));
    options.m_uiMaxAtlasSize = fuzz.Chance(10) ? fuzz.Below(256) : (1u << (8 + fuzz.Below(4)));
    options.m_uiSdfSpread = fuzz.Below(20);
    options.m_uiPadding = fuzz.Below(8);

    ref_extra.clear();
    const std::uint32_t uiExtra = fuzz.Below(16);
    for (std::uint32_t i = 0; i < uiExtra; ++i)
      ref_extra.push_back(fuzz.CodePoint());
    options.m_ExtraCodepoints = ref_extra;

    ref_ranges.clear();
    const std::uint32_t uiRanges = fuzz.Below(3);
    for (std::uint32_t i = 0; i < uiRanges; ++i)
    {
      plUiCodepointRange& range = ref_ranges.emplace_back();
      range.m_uiFirst = fuzz.CodePoint();
      // Mostly short ranges; sometimes reversed or reaching far beyond the font.
      range.m_uiLast = fuzz.Chance(10) ? range.m_uiFirst - fuzz.Below(100) : range.m_uiFirst + (fuzz.Chance(5) ? fuzz.Below(0x20000) : fuzz.Below(64));
    }
    options.m_ExtraRanges = ref_ranges;
    return options;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Fuzz, FontBaking)
{
  plUiArray<std::uint8_t> fonts[2];
  if (!PLUI_TEST_BOOL_MSG(LoadFont("selawk.ttf", fonts[0]).Succeeded() && LoadFont("CascadiaMono-Regular.ttf", fonts[1]).Succeeded(), "test fonts not found next to the binaries"))
    return;

  plUiFuzz fuzz("FontBaking", 24);

  plUiArray<std::uint8_t> bytes;
  plUiArray<std::uint32_t> extra;
  plUiArray<plUiCodepointRange> ranges;
  std::uint32_t uiBaked = 0;

  while (fuzz.Next())
  {
    const bool bMutate = fuzz.Chance(60);
    bytes = fonts[fuzz.Below(2)];
    if (bMutate)
      Mutate(fuzz, bytes);

    const plUiFontBakeOptions options = RandomOptions(fuzz, extra, ranges);

    plUiFontResourceDescriptor desc;
    if (plUiFontFreeType::BakeFromMemory(bytes, options, desc).Failed())
      continue;
    ++uiBaked;

    if (!fuzz.Check(IsDescriptorSane(desc), "baked atlas and glyphs consistent"))
      break;

    // Grow the font with more code points, as an app does when it meets text it has no glyphs for.
    plUiFontData font;
    font.SetDescriptor(std::move(desc));
    RandomOptions(fuzz, extra, ranges);
    if (plUiFontFreeType::AddCodepoints(bytes, ranges, options, font).Succeeded())
    {
      if (!fuzz.Check(IsDescriptorSane(font.GetDescriptor()), "atlas and glyphs consistent after AddCodepoints"))
        break;
    }
  }

  plUiString sMessage;
  sMessage = plUiString8::Format("{} of {} bakes succeeded", uiBaked, fuzz.GetIteration() - 1);
  plUiFuzz::Report(sMessage);
}
