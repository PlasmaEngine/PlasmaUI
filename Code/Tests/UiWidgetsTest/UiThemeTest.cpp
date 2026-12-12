// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiCore/Geometry/UiPathGeometry.h>
#include <UiWidgets/UiTheme.h>

// Accent presets: names, lookup and contrast on both themes.

namespace
{
  float RelativeLuminance(const plUiColor8& c)
  {
    auto channel = [](std::uint8_t v)
    {
      const float f = v / 255.0f;
      return f <= 0.04045f ? f / 12.92f : plUiMath::Pow((f + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * channel(c.r) + 0.7152f * channel(c.g) + 0.0722f * channel(c.b);
  }

  float ContrastRatio(const plUiColor8& a, const plUiColor8& b)
  {
    const float fA = RelativeLuminance(a);
    const float fB = RelativeLuminance(b);
    return (plUiMath::Max(fA, fB) + 0.05f) / (plUiMath::Min(fA, fB) + 0.05f);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccentPresetsHaveNamesAndFind)
{
  for (std::uint32_t i = 0; i < plUiTheme::kAccentCount; ++i)
  {
    const plUiAccent accent = static_cast<plUiAccent>(i);
    const plUiStringView sName = plUiTheme::GetAccentPreset(accent).m_sName;
    PLUI_TEST_BOOL(!sName.empty());

    plUiAccent found = plUiAccent::Count;
    PLUI_TEST_BOOL(plUiTheme::FindAccent(sName, found));
    PLUI_TEST_BOOL(found == accent);
  }

  plUiAccent found = plUiAccent::Plasma;
  PLUI_TEST_BOOL(plUiTheme::FindAccent("teal", found));
  PLUI_TEST_BOOL(found == plUiAccent::Teal);
  PLUI_TEST_BOOL(!plUiTheme::FindAccent("not a colour", found));
  PLUI_TEST_BOOL(found == plUiAccent::Teal);

  // Out-of-range values fall back to the default preset.
  PLUI_TEST_BOOL(&plUiTheme::GetAccentPreset(plUiAccent::Count) == &plUiTheme::GetAccentPreset(plUiAccent::Plasma));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccentPresetsAreReadable)
{
  for (std::uint32_t i = 0; i < plUiTheme::kAccentCount; ++i)
  {
    const plUiAccent accent = static_cast<plUiAccent>(i);

    // Accent ink is used for text and thin lines, so it keeps 4.5:1 against the window background on both themes.
    const plUiTheme dark = plUiTheme::Resolve(false, accent);
    const plUiTheme light = plUiTheme::Resolve(true, accent);
    PLUI_TEST_BOOL_MSG(ContrastRatio(dark.m_AccentInk, dark.m_Field) >= 4.5f, "{} ink on dark", plUiTheme::GetAccentPreset(accent).m_sName);
    PLUI_TEST_BOOL_MSG(ContrastRatio(light.m_AccentInk, light.m_Field) >= 4.5f, "{} ink on light", plUiTheme::GetAccentPreset(accent).m_sName);

    // Text on an accent fill picks black or white, whichever reads.
    PLUI_TEST_BOOL_MSG(ContrastRatio(dark.m_OnAccent, dark.m_Accent) >= 3.0f, "{} on-accent text, dark", plUiTheme::GetAccentPreset(accent).m_sName);
    PLUI_TEST_BOOL_MSG(ContrastRatio(light.m_OnAccent, light.m_Accent) >= 3.0f, "{} on-accent text, light", plUiTheme::GetAccentPreset(accent).m_sName);
  }

  // Plain has no colour: white on dark, near-black on light.
  PLUI_TEST_BOOL(plUiTheme::Resolve(false, plUiAccent::Plain).m_Accent == plUiColor8(255, 255, 255, 255));
  PLUI_TEST_BOOL(plUiTheme::Resolve(true, plUiAccent::Plain).m_Accent == plUiColor8(17, 17, 18, 255));
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, BuiltInIconsAreValidPaths)
{
  // Every icon parses without an error and has a fill.
  const plUiStringView icons[] = {
    plUiIcons::kPlay, plUiIcons::kCheck, plUiIcons::kChevronDown, plUiIcons::kChevronRight,
    plUiIcons::kChevronLeft, plUiIcons::kSearch, plUiIcons::kClose, plUiIcons::kChevronUp,
    plUiIcons::kSortDown, plUiIcons::kSortUp, plUiIcons::kStop, plUiIcons::kPlus,
    plUiIcons::kHome, plUiIcons::kFolder, plUiIcons::kFile, plUiIcons::kBuild,
    plUiIcons::kRefresh, plUiIcons::kTrash, plUiIcons::kNodes, plUiIcons::kWarning,
    plUiIcons::kError, plUiIcons::kInfo, plUiIcons::kSuccess, plUiIcons::kCopy,
    plUiIcons::kTail, plUiIcons::kUndo, plUiIcons::kRedo,
  };

  plUiPathMesh mesh;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(icons); ++i)
  {
    PLUI_TEST_BOOL_MSG(plUiPathGeometry::Tessellate(icons[i], plUiPathFillRule::EvenOdd, mesh).Succeeded(), "icon {}", i);
    PLUI_TEST_BOOL_MSG(!mesh.m_Triangles.empty(), "icon {} has a fill", i);
  }
}
