// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiTypes.h>
#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiFile.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiFontFreeType/UiFontFreeType.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H

#if PLUI_PLATFORM_LINUX
#  include <fontconfig/fontconfig.h>
#endif

namespace
{
  /// Owns a FreeType library and face for the duration of one bake.
  struct FreeTypeSession
  {
    FT_Library m_Library = nullptr;
    FT_Face m_Face = nullptr;

    ~FreeTypeSession()
    {
      if (m_Face != nullptr)
        FT_Done_Face(m_Face);
      if (m_Library != nullptr)
        FT_Done_FreeType(m_Library);
    }

    /// Loads the face at uiPixelSize with the SDF renderers set to uiSpread.
    plUiResult Open(plUiSpan<const std::uint8_t> fontBytes, std::uint32_t uiPixelSize, std::uint32_t uiSpread)
    {
      if (FT_Init_FreeType(&m_Library) != 0)
        return PLUI_FAILURE;

      const FT_Int iSpread = static_cast<FT_Int>(uiSpread);
      FT_Property_Set(m_Library, "sdf", "spread", &iSpread);
      FT_Property_Set(m_Library, "bsdf", "spread", &iSpread);

      if (FT_New_Memory_Face(m_Library, fontBytes.data(), static_cast<FT_Long>(fontBytes.size()), 0, &m_Face) != 0)
        return PLUI_FAILURE;

      return FT_Set_Pixel_Sizes(m_Face, 0, uiPixelSize) == 0 ? PLUI_SUCCESS : PLUI_FAILURE;
    }
  };

  /// Renders the loaded glyph as an SDF. Glyphs without contours (such as space) keep their empty bitmap.
  bool RenderGlyphSdf(FT_Face face, FT_UInt uiGlyphIndex)
  {
    const bool bHasOutline = face->glyph->format != FT_GLYPH_FORMAT_OUTLINE || face->glyph->outline.n_contours > 0;
    if (!bHasOutline)
      return true;

    if (FT_Render_Glyph(face->glyph, FT_RENDER_MODE_SDF) == 0)
      return true;

    // The outline SDF renderer rejects some outlines. Rasterise normally and let the bitmap SDF renderer convert it.
    return FT_Load_Glyph(face, uiGlyphIndex, FT_LOAD_DEFAULT) == 0 &&
           FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) == 0 &&
           FT_Render_Glyph(face->glyph, FT_RENDER_MODE_SDF) == 0;
  }

  /// Rasterises every code point the face has a glyph for, skipping those in skip.
  void RasteriseGlyphs(FT_Face face, plUiSpan<const std::uint32_t> codepoints, const plUiFontData* pSkip, plUiArray<plUiFontGlyphBitmap>& out_bitmaps)
  {
    for (std::uint32_t cp : codepoints)
    {
      if (pSkip != nullptr && pSkip->GetGlyph(cp) != nullptr)
        continue;

      const FT_UInt uiGlyphIndex = FT_Get_Char_Index(face, cp);
      if (uiGlyphIndex == 0)
        continue;

      if (FT_Load_Glyph(face, uiGlyphIndex, FT_LOAD_DEFAULT) != 0 || !RenderGlyphSdf(face, uiGlyphIndex))
        continue;

      const FT_Bitmap& bm = face->glyph->bitmap;
      const std::uint32_t gw = bm.width;
      const std::uint32_t gh = bm.rows;

      plUiFontGlyphBitmap& bitmap = out_bitmaps.emplace_back();
      bitmap.m_Glyph.m_uiCodepoint = cp;
      bitmap.m_Glyph.m_vAtlasSize = plUiVec2U32(gw, gh);
      bitmap.m_Glyph.m_vBearing = plUiVec2(static_cast<float>(face->glyph->bitmap_left), static_cast<float>(face->glyph->bitmap_top));
      bitmap.m_Glyph.m_fAdvance = face->glyph->advance.x / 64.0f;
      bitmap.m_Pixels.resize(gw * gh);

      for (std::uint32_t row = 0; row < gh; ++row)
      {
        const std::uint8_t* pSrc = bm.pitch >= 0 ? bm.buffer + row * bm.pitch : bm.buffer + (gh - 1 - row) * (-bm.pitch);
        std::memcpy(bitmap.m_Pixels.data() + row * gw, pSrc, gw);
      }
    }
  }

  void AppendRanges(plUiSpan<const plUiCodepointRange> ranges, plUiArray<std::uint32_t>& inout_codepoints)
  {
    for (const plUiCodepointRange& range : ranges)
    {
      for (std::uint32_t cp = range.m_uiFirst; cp <= range.m_uiLast && cp <= 0x10FFFF; ++cp)
        inout_codepoints.push_back(cp);
    }
  }

#if PLUI_PLATFORM_LINUX
  bool IsFontFileName(plUiStringView sName)
  {
    return plUiString8::EndsWithNoCase(sName, ".ttf") || plUiString8::EndsWithNoCase(sName, ".otf") || plUiString8::EndsWithNoCase(sName, ".ttc") || plUiString8::EndsWithNoCase(sName, ".otc");
  }

  /// Finds an installed font through fontconfig: by its file name ("DejaVuSans.ttf"), or the closest match of a
  /// fontconfig pattern ("sans-serif:weight=semibold"), which always gives some font.
  bool FindFontconfigFile(plUiStringView sName, plUiString& out_sPath)
  {
    static const bool s_bInitialised = FcInit() != FcFalse;
    if (!s_bInitialised)
      return false;

    const plUiString sNameZ(sName);
    if (IsFontFileName(sName))
    {
      FcPattern* pAll = FcPatternCreate();
      FcObjectSet* pObjects = FcObjectSetBuild(FC_FILE, nullptr);
      FcFontSet* pFonts = FcFontList(nullptr, pAll, pObjects);
      bool bFound = false;
      for (int i = 0; pFonts != nullptr && i < pFonts->nfont && !bFound; ++i)
      {
        FcChar8* szFile = nullptr;
        if (FcPatternGetString(pFonts->fonts[i], FC_FILE, 0, &szFile) == FcResultMatch &&
            plUiString8::IsEqualNoCase(plUiPath::GetFileNameAndExtension(reinterpret_cast<const char*>(szFile)), sNameZ))
        {
          out_sPath = reinterpret_cast<const char*>(szFile);
          bFound = true;
        }
      }
      if (pFonts != nullptr)
        FcFontSetDestroy(pFonts);
      FcObjectSetDestroy(pObjects);
      FcPatternDestroy(pAll);
      return bFound;
    }

    FcPattern* pPattern = FcNameParse(reinterpret_cast<const FcChar8*>(sNameZ.c_str()));
    if (pPattern == nullptr)
      return false;

    FcConfigSubstitute(nullptr, pPattern, FcMatchPattern);
    FcDefaultSubstitute(pPattern);
    FcResult result = FcResultNoMatch;
    FcPattern* pMatch = FcFontMatch(nullptr, pPattern, &result);
    bool bFound = false;
    FcChar8* szFile = nullptr;
    if (pMatch != nullptr && FcPatternGetString(pMatch, FC_FILE, 0, &szFile) == FcResultMatch)
    {
      out_sPath = reinterpret_cast<const char*>(szFile);
      bFound = true;
    }
    if (pMatch != nullptr)
      FcPatternDestroy(pMatch);
    FcPatternDestroy(pPattern);
    return bFound;
  }
#endif

  void GetSystemFontPath(plUiStringView sFontFileName, plUiString& out_sPath)
  {
#if PLUI_PLATFORM_LINUX
    // An absolute path is taken as it is; anything else is looked up through fontconfig.
    if (sFontFileName.starts_with("/") || !FindFontconfigFile(sFontFileName, out_sPath))
      out_sPath = sFontFileName;
#else
#  if PLUI_PLATFORM_WEB
    // Browsers expose no font files. A web program preloads the fonts it uses into /Fonts (UiPlatformWeb bundles a
    // set), and this is where "system fonts" are looked up.
    out_sPath = "/Fonts";
#  else
    out_sPath = plUiEnvironment::GetVariable("WINDIR", "C:/Windows");
    plUiPath::Append(out_sPath, "Fonts");
#  endif
    plUiPath::Append(out_sPath, sFontFileName);
#endif
  }

} // namespace

plUiResult plUiFontFreeType::BakeFromMemory(plUiSpan<const std::uint8_t> fontBytes, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor)
{
  if (fontBytes.empty() || options.m_uiBaseSize == 0 || options.m_uiAtlasSize == 0)
    return PLUI_FAILURE;

  FreeTypeSession ft;
  PLUI_SUCCEED_OR_RETURN(ft.Open(fontBytes, options.m_uiBaseSize, options.m_uiSdfSpread));

  FT_Face face = ft.m_Face;

  plUiFontResourceDescriptor desc;
  desc.m_fBaseSize = static_cast<float>(options.m_uiBaseSize);
  desc.m_fAscent = face->size->metrics.ascender / 64.0f;
  desc.m_fDescent = face->size->metrics.descender / 64.0f;
  desc.m_fLineGap = face->size->metrics.height / 64.0f - (desc.m_fAscent - desc.m_fDescent);
  desc.m_fSdfSpread = static_cast<float>(options.m_uiSdfSpread);
  desc.m_uiAtlasWidth = options.m_uiAtlasSize;
  desc.m_uiAtlasHeight = options.m_uiAtlasSize;

  plUiArray<std::uint32_t> codepoints;
  codepoints.reserve(95 + options.m_ExtraCodepoints.size());
  for (std::uint32_t cp = 32; cp <= 126; ++cp)
    codepoints.push_back(cp);
  for (std::uint32_t cp : options.m_ExtraCodepoints)
    codepoints.push_back(cp);
  AppendRanges(options.m_ExtraRanges, codepoints);

  plUiArray<plUiFontGlyphBitmap> bitmaps;
  RasteriseGlyphs(face, codepoints, nullptr, bitmaps);

  const std::uint32_t uiLeftOut = plUiFontAtlasPacker::AddGlyphs(desc, bitmaps, options.m_uiPadding, options.m_uiMaxAtlasSize);
  if (uiLeftOut > 0)
    plUiLog::Warning("UiFontFreeType: {} glyphs do not fit the {} px atlas and are missing.", uiLeftOut, desc.m_uiAtlasWidth);

  if (desc.m_Glyphs.empty())
    return PLUI_FAILURE;

  out_descriptor = std::move(desc);
  return PLUI_SUCCESS;
}

plUiResult plUiFontFreeType::BakeFromFile(plUiStringView sFilePath, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor)
{
  plUiArray<std::uint8_t> bytes;
  PLUI_SUCCEED_OR_RETURN(plUiFile::ReadBytes(sFilePath, bytes));
  return BakeFromMemory(bytes, options, out_descriptor);
}

plUiResult plUiFontFreeType::BakeSystemFont(plUiStringView sFontFileName, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor)
{
  plUiString sPath;
  GetSystemFontPath(sFontFileName, sPath);
  return BakeFromFile(sPath, options, out_descriptor);
}

plUiResult plUiFontFreeType::AddCodepoints(plUiSpan<const std::uint8_t> fontBytes, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font)
{
  if (fontBytes.empty() || inout_font.GetBaseSize() <= 0.0f)
    return PLUI_FAILURE;

  FreeTypeSession ft;
  PLUI_SUCCEED_OR_RETURN(ft.Open(fontBytes, static_cast<std::uint32_t>(inout_font.GetBaseSize() + 0.5f), static_cast<std::uint32_t>(inout_font.GetSdfSpread() + 0.5f)));

  plUiArray<std::uint32_t> codepoints;
  AppendRanges(ranges, codepoints);

  plUiArray<plUiFontGlyphBitmap> bitmaps;
  RasteriseGlyphs(ft.m_Face, codepoints, &inout_font, bitmaps);
  if (bitmaps.empty())
    return PLUI_SUCCESS;

  const std::uint32_t uiLeftOut = inout_font.AddGlyphs(bitmaps, options.m_uiPadding, options.m_uiMaxAtlasSize);
  if (uiLeftOut > 0)
    plUiLog::Warning("UiFontFreeType: {} glyphs do not fit the {} px atlas and are missing.", uiLeftOut, inout_font.GetAtlasWidth());

  return PLUI_SUCCESS;
}

plUiResult plUiFontFreeType::AddCodepointsFromFile(plUiStringView sFilePath, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font)
{
  plUiArray<std::uint8_t> bytes;
  PLUI_SUCCEED_OR_RETURN(plUiFile::ReadBytes(sFilePath, bytes));
  return AddCodepoints(bytes, ranges, options, inout_font);
}

plUiResult plUiFontFreeType::AddSystemFontCodepoints(plUiStringView sFontFileName, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font)
{
  plUiString sPath;
  GetSystemFontPath(sFontFileName, sPath);
  return AddCodepointsFromFile(sPath, ranges, options, inout_font);
}

namespace
{
  plUiTextureId CreateAtlasTexture(plUiDrawBackend& ref_backend, const plUiFontResourceDescriptor& descriptor)
  {
    plUiTextureDesc texDesc;
    texDesc.m_uiWidth = descriptor.m_uiAtlasWidth;
    texDesc.m_uiHeight = descriptor.m_uiAtlasHeight;
    texDesc.m_uiMipLevels = 1;
    texDesc.m_Format = plUiTextureFormat::R8_UNORM;
    texDesc.m_bLinearFilter = true;

    plUiTextureSubresource sub;
    sub.m_pData = descriptor.m_AtlasData.data();
    sub.m_uiRowPitch = descriptor.m_uiAtlasWidth;
    sub.m_uiMipLevel = 0;

    return ref_backend.CreateTexture(texDesc, std::span(&sub, 1));
  }
} // namespace

plUiResult plUiFontFreeType::UploadToBackend(plUiDrawBackend& ref_backend, plUiFontResourceDescriptor&& descriptor, plUiBakedFont& out_font)
{
  if (descriptor.m_uiAtlasWidth == 0 || descriptor.m_uiAtlasHeight == 0 || descriptor.m_AtlasData.empty())
    return PLUI_FAILURE;

  out_font.m_uiTextureId = CreateAtlasTexture(ref_backend, descriptor);
  if (out_font.m_uiTextureId == plUiInvalidTextureId)
    return PLUI_FAILURE;

  out_font.m_Font.SetDescriptor(std::move(descriptor));
  out_font.m_uiUploadedAtlasVersion = out_font.m_Font.GetAtlasVersion();
  return PLUI_SUCCESS;
}

bool plUiFontFreeType::RefreshTexture(plUiDrawBackend& ref_backend, plUiBakedFont& ref_font)
{
  if (!ref_font.IsTextureStale() || ref_font.m_Font.GetAtlasWidth() == 0 || ref_font.m_Font.GetAtlasHeight() == 0)
    return false;

  const plUiTextureId uiNewTexture = CreateAtlasTexture(ref_backend, ref_font.m_Font.GetDescriptor());
  if (uiNewTexture == plUiInvalidTextureId)
    return false;

  if (ref_font.m_uiTextureId != plUiInvalidTextureId)
    ref_backend.DestroyTexture(ref_font.m_uiTextureId);

  ref_font.m_uiTextureId = uiNewTexture;
  ref_font.m_uiUploadedAtlasVersion = ref_font.m_Font.GetAtlasVersion();
  return true;
}

bool plUiFontFreeType::BakeAndUploadSystemFont(plUiDrawBackend& ref_backend, plUiStringView sFontFileName, const plUiFontBakeOptions& options, plUiBakedFont& out_font)
{
  plUiFontResourceDescriptor desc;
  if (BakeSystemFont(sFontFileName, options, desc).Failed())
    return false;

  return UploadToBackend(ref_backend, std::move(desc), out_font).Succeeded();
}

float plUiFontFreeType::GetBakeScaleForDpi(float fDpiScale)
{
  if (fDpiScale <= 1.25f)
    return 1.0f;

  return plUiMath::Min(plUiMath::Ceil(fDpiScale * 2.0f) * 0.5f, 4.0f);
}

plUiFontBakeOptions plUiFontFreeType::ScaleBakeOptions(const plUiFontBakeOptions& options, float fBakeScale)
{
  plUiFontBakeOptions scaled = options;
  if (fBakeScale <= 1.0f)
    return scaled;

  scaled.m_uiBaseSize = static_cast<std::uint32_t>(options.m_uiBaseSize * fBakeScale + 0.5f);
  scaled.m_uiSdfSpread = static_cast<std::uint32_t>(options.m_uiSdfSpread * fBakeScale + 0.5f);
  scaled.m_uiPadding = static_cast<std::uint32_t>(options.m_uiPadding * fBakeScale + 0.5f);

  // Glyph area grows with the square of the scale, so the atlas edge grows linearly with it.
  std::uint32_t uiAtlas = options.m_uiAtlasSize;
  const std::uint32_t uiWanted = static_cast<std::uint32_t>(options.m_uiAtlasSize * fBakeScale + 0.5f);
  while (uiAtlas < uiWanted && uiAtlas < 4096)
    uiAtlas *= 2;

  scaled.m_uiAtlasSize = uiAtlas;
  return scaled;
}

void plUiFontFreeType::Release(plUiDrawBackend& ref_backend, plUiBakedFont& ref_font)
{
  if (ref_font.m_uiTextureId != plUiInvalidTextureId)
    ref_backend.DestroyTexture(ref_font.m_uiTextureId);

  ref_font.m_uiTextureId = plUiInvalidTextureId;
  ref_font.m_Font.Clear();
}
