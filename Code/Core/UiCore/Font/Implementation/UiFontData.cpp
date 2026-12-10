// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiBase/UiLog.h>
#include <UiBase/UiTypes.h>
#include <UiCore/Font/UiFontData.h>

#include <algorithm>
#include <atomic>

// Foundation's stream version: a 16-bit number before the data.
static constexpr std::uint16_t s_uiUiFontDescVersion = 2;

namespace
{
  // The layout of Foundation's WriteArray / ReadArray, which fonts were saved with: a 64-bit count, then each element.
  template <typename T>
  void WriteArray(plUiByteWriter& inout_stream, const plUiArray<T>& array)
  {
    inout_stream << static_cast<std::uint64_t>(array.size());
    if constexpr (std::is_same_v<T, std::uint8_t>)
      inout_stream.WriteBytes(array.data(), array.size());
    else
    {
      for (const T& item : array)
        inout_stream << item;
    }
  }

  template <typename T>
  plUiResult ReadArray(plUiByteReader& inout_stream, plUiArray<T>& out_array)
  {
    std::uint64_t uiCount = 0;
    PLUI_SUCCEED_OR_RETURN(inout_stream.Read(uiCount));
    // A count the remaining bytes cannot hold is corrupt data; refuse it before allocating.
    const std::size_t uiMinElementSize = std::is_same_v<T, std::uint8_t> ? 1 : 4;
    if (uiCount > inout_stream.GetRemaining() / uiMinElementSize)
      return PLUI_FAILURE;
    out_array.clear();
    out_array.resize(static_cast<std::size_t>(uiCount));
    if constexpr (std::is_same_v<T, std::uint8_t>)
      return inout_stream.ReadBytes(out_array.data(), out_array.size());
    else
    {
      for (T& item : out_array)
        inout_stream >> item;
      return inout_stream.Failed() ? PLUI_FAILURE : PLUI_SUCCESS;
    }
  }
} // namespace

void plUiFontResourceDescriptor::Save(plUiByteWriter& inout_stream) const
{
  inout_stream << s_uiUiFontDescVersion;

  inout_stream << m_fBaseSize;
  inout_stream << m_fAscent;
  inout_stream << m_fDescent;
  inout_stream << m_fLineGap;
  inout_stream << m_uiAtlasWidth;
  inout_stream << m_uiAtlasHeight;

  WriteArray(inout_stream, m_AtlasData);
  WriteArray(inout_stream, m_Glyphs);
  {
    // The layout of Foundation's WriteHashTable, which older fonts were saved with: a 64-bit count, then key and value
    // pairs. Sorted, so a bake gives the same bytes everywhere.
    std::vector<std::pair<std::uint64_t, float>> kerning(m_Kerning.begin(), m_Kerning.end());
    std::sort(kerning.begin(), kerning.end());
    inout_stream << static_cast<std::uint64_t>(kerning.size());
    for (const auto& [uiKey, fValue] : kerning)
      inout_stream << uiKey << fValue;
  }

  // version 2
  inout_stream << m_fSdfSpread;
}

plUiResult plUiFontResourceDescriptor::Load(plUiByteReader& inout_stream)
{
  std::uint16_t uiVersion = 0;
  PLUI_SUCCEED_OR_RETURN(inout_stream.Read(uiVersion));
  if (uiVersion == 0 || uiVersion > s_uiUiFontDescVersion)
  {
    plUiLog::Error("plUiFontResourceDescriptor: version {} is not supported (newest is {}).", uiVersion, s_uiUiFontDescVersion);
    return PLUI_FAILURE;
  }

  inout_stream >> m_fBaseSize;
  inout_stream >> m_fAscent;
  inout_stream >> m_fDescent;
  inout_stream >> m_fLineGap;
  inout_stream >> m_uiAtlasWidth;
  inout_stream >> m_uiAtlasHeight;
  if (inout_stream.Failed())
    return PLUI_FAILURE;

  PLUI_SUCCEED_OR_RETURN(ReadArray(inout_stream, m_AtlasData));
  PLUI_SUCCEED_OR_RETURN(ReadArray(inout_stream, m_Glyphs));
  {
    std::uint64_t uiCount = 0;
    PLUI_SUCCEED_OR_RETURN(inout_stream.Read(uiCount));
    if (uiCount > inout_stream.GetRemaining() / 12)
      return PLUI_FAILURE;
    m_Kerning.clear();
    m_Kerning.reserve(static_cast<std::size_t>(uiCount));
    for (std::uint64_t i = 0; i < uiCount; ++i)
    {
      std::uint64_t uiKey = 0;
      float fValue = 0.0f;
      inout_stream >> uiKey >> fValue;
      m_Kerning.insert_or_assign(uiKey, fValue);
    }
    if (inout_stream.Failed())
      return PLUI_FAILURE;
  }

  // fonts baked before version 2 used the bake's spread of 16 px
  m_fSdfSpread = 16.0f;
  if (uiVersion >= 2)
    PLUI_SUCCEED_OR_RETURN(inout_stream.Read(m_fSdfSpread));

  return PLUI_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////

namespace
{
  struct PackItem
  {
    plUiFontGlyph m_Glyph;
    const std::uint8_t* m_pPixels = nullptr; ///< tightly packed rows, m_Glyph.m_vAtlasSize.x wide
  };

  /// Places every item on shelves in a uiSize x uiSize atlas, in order. Items that do not fit keep the atlas position
  /// (0xFFFFFFFF, 0xFFFFFFFF). Returns how many did not fit.
  std::uint32_t PackShelves(plUiArray<PackItem>& ref_items, std::uint32_t uiSize, std::uint32_t uiPad)
  {
    std::uint32_t uiPenX = uiPad;
    std::uint32_t uiPenY = uiPad;
    std::uint32_t uiRowHeight = 0;
    std::uint32_t uiFailed = 0;

    for (PackItem& item : ref_items)
    {
      const std::uint32_t w = item.m_Glyph.m_vAtlasSize.x;
      const std::uint32_t h = item.m_Glyph.m_vAtlasSize.y;

      if (w == 0 || h == 0)
      {
        item.m_Glyph.m_vAtlasPos = plUiVec2U32::MakeZero();
        continue;
      }

      if (uiPenX + w + uiPad > uiSize)
      {
        uiPenX = uiPad;
        uiPenY += uiRowHeight + uiPad;
        uiRowHeight = 0;
      }

      if (w + uiPad * 2 > uiSize || uiPenY + h + uiPad > uiSize)
      {
        item.m_Glyph.m_vAtlasPos = plUiVec2U32(0xFFFFFFFFu, 0xFFFFFFFFu);
        ++uiFailed;
        continue;
      }

      item.m_Glyph.m_vAtlasPos = plUiVec2U32(uiPenX, uiPenY);
      uiPenX += w + uiPad;
      uiRowHeight = plUiMath::Max(uiRowHeight, h);
    }

    return uiFailed;
  }
} // namespace

std::uint32_t plUiFontAtlasPacker::AddGlyphs(plUiFontResourceDescriptor& inout_descriptor, plUiSpan<const plUiFontGlyphBitmap> newGlyphs, std::uint32_t uiPadding, std::uint32_t uiMaxAtlasSize)
{
  plUiFontResourceDescriptor& desc = inout_descriptor;

  // the old glyphs' pixels are copied out of the old atlas, since the new atlas replaces it
  plUiArray<std::uint8_t> oldPixels;
  plUiArray<PackItem> items;
  plUiHashSet<std::uint32_t> known;

  std::uint32_t uiOldPixelBytes = 0;
  for (const plUiFontGlyph& g : desc.m_Glyphs)
    uiOldPixelBytes += g.m_vAtlasSize.x * g.m_vAtlasSize.y;
  oldPixels.resize(uiOldPixelBytes);

  std::uint32_t uiOffset = 0;
  for (const plUiFontGlyph& g : desc.m_Glyphs)
  {
    known.insert(g.m_uiCodepoint);

    PackItem& item = items.emplace_back();
    item.m_Glyph = g;
    item.m_pPixels = oldPixels.data() + uiOffset;

    for (std::uint32_t row = 0; row < g.m_vAtlasSize.y; ++row)
    {
      const std::uint32_t uiSrc = (g.m_vAtlasPos.y + row) * desc.m_uiAtlasWidth + g.m_vAtlasPos.x;
      if (uiSrc + g.m_vAtlasSize.x <= desc.m_AtlasData.size())
        std::memcpy(oldPixels.data() + uiOffset + row * g.m_vAtlasSize.x, desc.m_AtlasData.data() + uiSrc, g.m_vAtlasSize.x);
    }

    uiOffset += g.m_vAtlasSize.x * g.m_vAtlasSize.y;
  }

  const std::uint32_t uiOldCount = items.size();
  for (const plUiFontGlyphBitmap& bitmap : newGlyphs)
  {
    if (known.contains(bitmap.m_Glyph.m_uiCodepoint))
      continue;

    if (bitmap.m_Pixels.size() < bitmap.m_Glyph.m_vAtlasSize.x * bitmap.m_Glyph.m_vAtlasSize.y)
      continue;

    known.insert(bitmap.m_Glyph.m_uiCodepoint);
    PackItem& item = items.emplace_back();
    item.m_Glyph = bitmap.m_Glyph;
    item.m_pPixels = bitmap.m_Pixels.data();
  }

  if (items.size() == uiOldCount)
    return 0;

  // tall glyphs first keeps the shelves tight
  std::sort(items.begin(), items.end(), [](const PackItem& a, const PackItem& b)
    {
      if (a.m_Glyph.m_vAtlasSize.y != b.m_Glyph.m_vAtlasSize.y)
        return a.m_Glyph.m_vAtlasSize.y > b.m_Glyph.m_vAtlasSize.y;
      return a.m_Glyph.m_uiCodepoint < b.m_Glyph.m_uiCodepoint;
    });

  std::uint32_t uiSize = plUiMath::Max(desc.m_uiAtlasWidth, desc.m_uiAtlasHeight);
  if (uiSize == 0)
    uiSize = 256;
  uiMaxAtlasSize = plUiMath::Max(uiMaxAtlasSize, uiSize);

  std::uint32_t uiLeftOut = PackShelves(items, uiSize, uiPadding);
  while (uiLeftOut > 0 && uiSize < uiMaxAtlasSize)
  {
    uiSize = plUiMath::Min(uiSize * 2, uiMaxAtlasSize);
    uiLeftOut = PackShelves(items, uiSize, uiPadding);
  }

  desc.m_uiAtlasWidth = uiSize;
  desc.m_uiAtlasHeight = uiSize;
  desc.m_AtlasData.clear();
  desc.m_AtlasData.resize(uiSize * uiSize, 0);
  desc.m_Glyphs.clear();
  desc.m_Glyphs.reserve(items.size() - uiLeftOut);

  for (const PackItem& item : items)
  {
    const plUiFontGlyph& g = item.m_Glyph;
    if (g.m_vAtlasPos.x == 0xFFFFFFFFu)
      continue;

    desc.m_Glyphs.push_back(g);
    for (std::uint32_t row = 0; row < g.m_vAtlasSize.y; ++row)
      std::memcpy(desc.m_AtlasData.data() + (g.m_vAtlasPos.y + row) * uiSize + g.m_vAtlasPos.x, item.m_pPixels + row * g.m_vAtlasSize.x, g.m_vAtlasSize.x);
  }

  return uiLeftOut;
}

//////////////////////////////////////////////////////////////////////////

namespace
{
  std::atomic<std::uint64_t> g_uiNextFontRevision{1};
}

plUiFontData::Revision::Revision()
  : m_uiValue(g_uiNextFontRevision.fetch_add(1, std::memory_order_relaxed))
{
}

plUiFontData::Revision::Revision(const Revision&)
  : Revision()
{
}

plUiFontData::Revision& plUiFontData::Revision::operator=(const Revision&)
{
  Renew();
  return *this;
}

void plUiFontData::Revision::Renew()
{
  m_uiValue = g_uiNextFontRevision.fetch_add(1, std::memory_order_relaxed);
}

plUiFontData::plUiFontData()
{
  for (std::uint32_t& idx : m_AsciiGlyphs)
    idx = plUiInvalidIndex;
}

plUiFontData::~plUiFontData() = default;

void plUiFontData::SetDescriptor(plUiFontResourceDescriptor&& descriptor)
{
  m_Descriptor = std::move(descriptor);
  ++m_uiAtlasVersion;
  m_Revision.Renew();
  RebuildLookup();
}

std::uint32_t plUiFontData::AddGlyphs(plUiSpan<const plUiFontGlyphBitmap> newGlyphs, std::uint32_t uiPadding, std::uint32_t uiMaxAtlasSize)
{
  const std::uint32_t uiBefore = m_Descriptor.m_Glyphs.size();
  const std::uint32_t uiLeftOut = plUiFontAtlasPacker::AddGlyphs(m_Descriptor, newGlyphs, uiPadding, uiMaxAtlasSize);

  if (m_Descriptor.m_Glyphs.size() != uiBefore)
  {
    ++m_uiAtlasVersion;
    m_Revision.Renew();
    RebuildLookup();
  }

  return uiLeftOut;
}

void plUiFontData::RebuildLookup()
{
  for (std::uint32_t& idx : m_AsciiGlyphs)
    idx = plUiInvalidIndex;

  m_GlyphLookup.clear();
  m_GlyphLookup.reserve(m_Descriptor.m_Glyphs.size());
  for (std::uint32_t i = 0; i < m_Descriptor.m_Glyphs.size(); ++i)
  {
    const std::uint32_t uiCp = m_Descriptor.m_Glyphs[i].m_uiCodepoint;
    if (uiCp < 128)
      m_AsciiGlyphs[uiCp] = i;
    m_GlyphLookup.insert_or_assign(uiCp, i);
  }

  m_AsciiKerning.clear();
  if (!m_Descriptor.m_Kerning.empty())
  {
    m_AsciiKerning.resize(128 * 128, 0.0f);
    for (const auto& [uiPair, fKern] : m_Descriptor.m_Kerning)
    {
      const std::uint64_t uiFirst = uiPair >> 32;
      const std::uint64_t uiSecond = uiPair & 0xFFFFFFFFu;
      if (uiFirst < 128 && uiSecond < 128)
        m_AsciiKerning[static_cast<std::size_t>(uiFirst * 128 + uiSecond)] = fKern;
    }
  }
}

void plUiFontData::Clear()
{
  m_Descriptor = plUiFontResourceDescriptor();
  ++m_uiAtlasVersion;
  m_Revision.Renew();
  m_GlyphLookup.clear();
  m_AsciiKerning.clear();
  for (std::uint32_t& idx : m_AsciiGlyphs)
    idx = plUiInvalidIndex;
}

const plUiFontGlyph* plUiFontData::GetGlyphSlow(std::uint32_t uiCodepoint) const
{
  if (const std::uint32_t* pIndex = plUiFind(m_GlyphLookup, uiCodepoint))
  {
    return &m_Descriptor.m_Glyphs[*pIndex];
  }

  return nullptr;
}

float plUiFontData::GetKerningSlow(std::uint32_t uiFirst, std::uint32_t uiSecond) const
{
  const auto it = m_Descriptor.m_Kerning.find((static_cast<std::uint64_t>(uiFirst) << 32) | uiSecond);
  return it != m_Descriptor.m_Kerning.end() ? it->second : 0.0f;
}
