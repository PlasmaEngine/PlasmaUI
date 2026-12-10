// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/Rendering/UiRenderBackend.h>
#include <UiFontFreeType/UiFontFreeTypeDLL.h>

/// \brief An inclusive range of Unicode code points.
struct plUiCodepointRange
{
  std::uint32_t m_uiFirst = 0;
  std::uint32_t m_uiLast = 0;
};

/// \brief Code point ranges a tool UI commonly needs beyond printable ASCII.
namespace plUiCodepointRanges
{
  inline constexpr plUiCodepointRange Latin1Supplement = {0x00A0, 0x00FF}; ///< accented Western letters, (c), degree, nbsp
  inline constexpr plUiCodepointRange LatinExtendedA = {0x0100, 0x017F};   ///< Central European letters
  inline constexpr plUiCodepointRange GeneralPunctuation = {0x2000, 0x206F}; ///< dashes, quotes, bullet, ellipsis
  inline constexpr plUiCodepointRange Arrows = {0x2190, 0x21FF};
  inline constexpr plUiCodepointRange BoxDrawing = {0x2500, 0x257F};       ///< tree and table lines in compiler output
  inline constexpr plUiCodepointRange BlockElements = {0x2580, 0x259F};    ///< progress bars in console output

  /// Every range above, for tool UIs that show compiler output and file paths.
  inline constexpr plUiCodepointRange ToolText[] = {Latin1Supplement, LatinExtendedA, GeneralPunctuation, Arrows, BoxDrawing, BlockElements};
} // namespace plUiCodepointRanges

/// \brief Parameters for baking an R8 SDF font atlas with FreeType.
struct plUiFontBakeOptions
{
  std::uint32_t m_uiBaseSize = 48;
  std::uint32_t m_uiAtlasSize = 1024;    ///< the atlas starts at this size
  std::uint32_t m_uiMaxAtlasSize = 4096; ///< it doubles up to this size when the glyphs do not fit
  std::uint32_t m_uiSdfSpread = 8;
  std::uint32_t m_uiPadding = 2;
  /// Extra codepoints appended beyond printable ASCII (32..126).
  plUiSpan<const std::uint32_t> m_ExtraCodepoints;
  /// Extra code point ranges, such as plUiCodepointRanges::ToolText. Code points the font has no glyph for are skipped.
  plUiSpan<const plUiCodepointRange> m_ExtraRanges;
};

/// \brief A baked SDF font paired with its uploaded backend texture handle.
///
/// m_uiUploadedAtlasVersion is the plUiFontData::GetAtlasVersion() the texture was created from. When glyphs are added
/// later (plUiFontFreeType::AddCodepoints()), the version changes and the host calls plUiFontFreeType::RefreshTexture()
/// before drawing, which replaces the texture.
struct plUiBakedFont
{
  plUiFontData m_Font;
  plUiTextureId m_uiTextureId = plUiInvalidTextureId;
  std::uint32_t m_uiUploadedAtlasVersion = 0;

  bool IsValid() const { return m_Font.HasGlyphs() && m_uiTextureId != plUiInvalidTextureId; }

  /// Whether the atlas changed since it was uploaded.
  bool IsTextureStale() const { return m_Font.GetAtlasVersion() != m_uiUploadedAtlasVersion; }
};

/// \brief Replaceable FreeType SDF font rasterizer.
///
/// Produces standard plUiFontResourceDescriptor payloads consumed by UiCore.
/// Engines can replace this with msdfgen, DirectWrite, CoreText, or pre-baked font assets.
class PLUI_FONT_FREETYPE_API plUiFontFreeType
{
public:
  /// Bakes an R8 SDF font descriptor from in-memory TrueType/OpenType bytes. The atlas grows (doubling up to
  /// m_uiMaxAtlasSize) instead of dropping glyphs that do not fit.
  static plUiResult BakeFromMemory(plUiSpan<const std::uint8_t> fontBytes, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor);

  /// Bakes an R8 SDF font descriptor from a font file path on disk.
  static plUiResult BakeFromFile(plUiStringView sFilePath, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor);

  /// Bakes an R8 SDF font descriptor from a system font: a file name in %WINDIR%/Fonts on Windows (e.g. "segoeui.ttf"),
  /// and on Linux an installed font file name ("DejaVuSans.ttf"), a fontconfig pattern ("sans-serif:weight=semibold")
  /// matched to the closest installed font, or an absolute path.
  static plUiResult BakeSystemFont(plUiStringView sFontFileName, const plUiFontBakeOptions& options, plUiFontResourceDescriptor& out_descriptor);

  /// Rasterises the code points in ranges that inout_font does not have yet and adds them to its atlas, which grows as
  /// needed (see plUiFontData::AddGlyphs()). fontBytes must be the font inout_font was baked from; its base size and
  /// SDF spread are reused, and options only supplies the padding and the maximum atlas size. When anything was added,
  /// the font's atlas version changes and the host must upload the atlas again (see plUiFontData).
  static plUiResult AddCodepoints(plUiSpan<const std::uint8_t> fontBytes, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font);

  /// AddCodepoints() with the font read from a file.
  static plUiResult AddCodepointsFromFile(plUiStringView sFilePath, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font);

  /// AddCodepoints() with a system font, named as for BakeSystemFont().
  static plUiResult AddSystemFontCodepoints(plUiStringView sFontFileName, plUiSpan<const plUiCodepointRange> ranges, const plUiFontBakeOptions& options, plUiFontData& inout_font);

  /// Uploads a baked descriptor's R8 atlas to a plUiDrawBackend and populates out_font.
  static plUiResult UploadToBackend(plUiDrawBackend& ref_backend, plUiFontResourceDescriptor&& descriptor, plUiBakedFont& out_font);

  /// When ref_font's atlas changed since its upload, creates a new texture from it, destroys the old one and updates
  /// m_uiTextureId. Code that holds the old texture id (such as plUiContext::SetFont()) must be given the new one.
  /// Returns whether the texture was replaced.
  static bool RefreshTexture(plUiDrawBackend& ref_backend, plUiBakedFont& ref_font);

  /// Convenience helper: bakes a system font and uploads it to ref_backend in one step.
  static bool BakeAndUploadSystemFont(plUiDrawBackend& ref_backend, plUiStringView sFontFileName, const plUiFontBakeOptions& options, plUiBakedFont& out_font);

  // --- DPI re-bake helpers ---

  /// The bake resolution step for a DPI scale: 1 up to 1.25, then the scale rounded up to the next half (1.5, 2, 2.5, ...),
  /// at most 4. A font only needs re-baking when this value changes.
  static float GetBakeScaleForDpi(float fDpiScale);

  /// options with base size, SDF spread and padding multiplied by fBakeScale, and the atlas edge grown to the next power
  /// of two that keeps the same glyph capacity, at most 4096.
  static plUiFontBakeOptions ScaleBakeOptions(const plUiFontBakeOptions& options, float fBakeScale);

  /// Destroys ref_font's atlas texture on ref_backend and resets ref_font.
  static void Release(plUiDrawBackend& ref_backend, plUiBakedFont& ref_font);
};
