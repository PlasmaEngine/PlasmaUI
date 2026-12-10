// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiBytes.h>
#include <UiBase/UiTypes.h>
#include <UiBase/UiVec.h>
#include <UiCore/UiCoreDLL.h>

/// \brief One baked SDF glyph. All pixel values are at the font's base size.
struct plUiFontGlyph
{

  std::uint32_t m_uiCodepoint = 0;
  plUiVec2U32 m_vAtlasPos = plUiVec2U32::MakeZero();  ///< top-left in the atlas, in pixels
  plUiVec2U32 m_vAtlasSize = plUiVec2U32::MakeZero(); ///< bitmap size in pixels
  plUiVec2 m_vBearing = plUiVec2::MakeZero();         ///< x: pen to left edge; y: baseline to top edge (positive up)
  float m_fAdvance = 0.0f;
};

inline plUiByteWriter& operator<<(plUiByteWriter& inout_stream, const plUiFontGlyph& glyph)
{
  inout_stream << glyph.m_uiCodepoint;
  inout_stream << glyph.m_vAtlasPos.x << glyph.m_vAtlasPos.y;
  inout_stream << glyph.m_vAtlasSize.x << glyph.m_vAtlasSize.y;
  inout_stream << glyph.m_vBearing.x << glyph.m_vBearing.y;
  inout_stream << glyph.m_fAdvance;
  return inout_stream;
}

inline plUiByteReader& operator>>(plUiByteReader& inout_stream, plUiFontGlyph& ref_glyph)
{
  inout_stream >> ref_glyph.m_uiCodepoint;
  inout_stream >> ref_glyph.m_vAtlasPos.x >> ref_glyph.m_vAtlasPos.y;
  inout_stream >> ref_glyph.m_vAtlasSize.x >> ref_glyph.m_vAtlasSize.y;
  inout_stream >> ref_glyph.m_vBearing.x >> ref_glyph.m_vBearing.y;
  inout_stream >> ref_glyph.m_fAdvance;
  return inout_stream;
}

/// \brief Compiled data of a UI Font asset: SDF glyph atlas + metrics.
struct PLUI_CORE_API plUiFontResourceDescriptor
{
  /// Appends the descriptor to inout_stream. The layout is the one Foundation's streams wrote, so older saves still load.
  void Save(plUiByteWriter& inout_stream) const;

  /// Fails when the data is cut short, has a newer version or holds an impossible count.
  plUiResult Load(plUiByteReader& inout_stream);

  float m_fBaseSize = 48.0f;  ///< pixel size the glyphs were baked at
  float m_fAscent = 0.0f;     ///< baseline to top of line, at base size (positive)
  float m_fDescent = 0.0f;    ///< baseline to bottom of line, at base size (negative)
  float m_fLineGap = 0.0f;
  float m_fSdfSpread = 16.0f; ///< px at base size the SDF reaches either side of a glyph edge (0..1 in the atlas)

  std::uint32_t m_uiAtlasWidth = 0;
  std::uint32_t m_uiAtlasHeight = 0;
  plUiArray<std::uint8_t> m_AtlasData; ///< R8 SDF bitmap, 128 = glyph edge

  plUiArray<plUiFontGlyph> m_Glyphs;

  /// key = (first codepoint << 32) | second codepoint, value = kerning in pixels at base size
  plUiHashMap<std::uint64_t, float> m_Kerning;
};

/// \brief A rasterised glyph that is not in an atlas yet. m_Glyph.m_vAtlasPos is ignored; m_Glyph.m_vAtlasSize gives
/// the bitmap size, and m_Pixels holds its R8 rows tightly packed.
struct plUiFontGlyphBitmap
{
  plUiFontGlyph m_Glyph;
  plUiArray<std::uint8_t> m_Pixels;
};

/// \brief Shelf packing of SDF glyph bitmaps into a font atlas.
class PLUI_CORE_API plUiFontAtlasPacker
{
public:
  /// Adds newGlyphs to inout_descriptor's atlas. Code points the font already has are skipped. All glyphs, old and new,
  /// are re-packed by height; when they do not fit, the atlas doubles in both directions up to uiMaxAtlasSize. Glyphs
  /// that do not fit even then are left out. An empty atlas starts at 256 px.
  ///
  /// Returns the number of glyphs left out.
  static std::uint32_t AddGlyphs(plUiFontResourceDescriptor& inout_descriptor, plUiSpan<const plUiFontGlyphBitmap> newGlyphs, std::uint32_t uiPadding, std::uint32_t uiMaxAtlasSize = 4096);
};

/// \brief Engine-agnostic SDF font metrics and glyph lookup table (no GPU or resource-manager dependency).
///
/// The atlas can change after the font is first used: SetDescriptor() and AddGlyphs() replace it, which may also change
/// its size. Each change increments GetAtlasVersion(). A host that uploaded the atlas to a texture compares the version
/// it uploaded with GetAtlasVersion() before drawing and, when they differ, creates a new texture of GetAtlasWidth() x
/// GetAtlasHeight() R8 texels from GetAtlasPixels() (rows are tightly packed) and passes its id to the code that draws.
/// Glyph pointers handed out before the change are invalid afterwards.
class PLUI_CORE_API plUiFontData
{
public:
  plUiFontData();
  ~plUiFontData();

  void SetDescriptor(plUiFontResourceDescriptor&& descriptor);
  void Clear();

  /// Packs newGlyphs into the atlas (see plUiFontAtlasPacker::AddGlyphs()) and increments the atlas version when
  /// anything was added. Returns the number of glyphs that did not fit.
  std::uint32_t AddGlyphs(plUiSpan<const plUiFontGlyphBitmap> newGlyphs, std::uint32_t uiPadding, std::uint32_t uiMaxAtlasSize = 4096);

  /// Starts at 0 and increments whenever the atlas pixels or size change.
  std::uint32_t GetAtlasVersion() const { return m_uiAtlasVersion; }

  /// A number no other font object shares, which changes whenever the glyphs or metrics change (a copy gets a new one).
  /// Caches of laid-out text key on it, so a result is never reused for another font or after a change.
  std::uint64_t GetRevision() const { return m_Revision.m_uiValue; }

  /// The R8 atlas, GetAtlasWidth() texels per row.
  plUiSpan<const std::uint8_t> GetAtlasPixels() const { return m_Descriptor.m_AtlasData; }

  const plUiFontResourceDescriptor& GetDescriptor() const { return m_Descriptor; }

  bool HasGlyphs() const { return !m_Descriptor.m_Glyphs.empty(); }

  const plUiFontGlyph* GetGlyph(std::uint32_t uiCodepoint) const
  {
    if (uiCodepoint < 128)
    {
      const std::uint32_t uiIndex = m_AsciiGlyphs[uiCodepoint];
      return uiIndex != plUiInvalidIndex ? &m_Descriptor.m_Glyphs[uiIndex] : nullptr;
    }
    return GetGlyphSlow(uiCodepoint);
  }

  float GetKerning(std::uint32_t uiFirst, std::uint32_t uiSecond) const
  {
    if (m_AsciiKerning.empty())
      return 0.0f;
    if (uiFirst < 128 && uiSecond < 128)
      return m_AsciiKerning[uiFirst * 128 + uiSecond];
    return GetKerningSlow(uiFirst, uiSecond);
  }

  float GetBaseSize() const { return m_Descriptor.m_fBaseSize; }
  float GetAscent() const { return m_Descriptor.m_fAscent; }
  float GetDescent() const { return m_Descriptor.m_fDescent; }
  float GetLineHeight() const { return m_Descriptor.m_fAscent - m_Descriptor.m_fDescent + m_Descriptor.m_fLineGap; }
  float GetSdfSpread() const { return m_Descriptor.m_fSdfSpread; }

  std::uint32_t GetAtlasWidth() const { return m_Descriptor.m_uiAtlasWidth; }
  std::uint32_t GetAtlasHeight() const { return m_Descriptor.m_uiAtlasHeight; }

private:
  void RebuildLookup();
  const plUiFontGlyph* GetGlyphSlow(std::uint32_t uiCodepoint) const;
  float GetKerningSlow(std::uint32_t uiFirst, std::uint32_t uiSecond) const;

  /// Takes a fresh process-wide number on construction, copy and Renew().
  struct PLUI_CORE_API Revision
  {
    Revision();
    Revision(const Revision&);
    Revision& operator=(const Revision&);
    void Renew();

    std::uint64_t m_uiValue;
  };

  plUiFontResourceDescriptor m_Descriptor;
  std::uint32_t m_uiAtlasVersion = 0;
  Revision m_Revision;
  plUiHashMap<std::uint32_t, std::uint32_t> m_GlyphLookup; ///< codepoint -> index into m_Glyphs
  std::uint32_t m_AsciiGlyphs[128];                   ///< direct O(1) lookup for ASCII codepoints (plUiInvalidIndex if absent)
  plUiArray<float> m_AsciiKerning;                    ///< 128 x 128 kerning of ASCII pairs; empty when the font has no kerning
};
