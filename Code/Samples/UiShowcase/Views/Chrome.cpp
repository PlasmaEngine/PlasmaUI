// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiBase/UiBaseDLL.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// The top bar (logo, view tabs, frame statistics) and the bottom bar (adapter status, theme and accent pickers).

namespace
{
  constexpr float kBarInsetX = 22.0f; ///< left and right inset of bar content

  // Top bar
  constexpr float kTabStripX = 196.0f;
  constexpr float kTabFontSize = 13.5f;
  constexpr float kTabHitPadX = 14.0f;   ///< clickable area around each tab label
  constexpr float kTabSpacing = 34.0f;   ///< gap from the end of one tab label to the start of the next
  constexpr float kUnderlineHeight = 3.0f;
  constexpr float kStatFontSize = 12.0f;

  // Bottom bar
  constexpr float kStatusFontSize = 12.0f;
  constexpr float kThemeSwitchWidth = 112.0f;
  constexpr float kSwatchSize = 16.0f;
  constexpr float kSwatchPitch = 26.0f;
  constexpr float kSwatchGap = 24.0f;    ///< gap between the swatches and the theme switch
  constexpr float kWideLayoutWidth = 1100.0f; ///< the tagline is only shown on windows wider than this

  /// The accents the bottom bar offers. The Surface view and the A key reach every plUiAccent.
  constexpr plUiAccent kBarAccents[] = {plUiAccent::Plasma, plUiAccent::Teal, plUiAccent::Lime, plUiAccent::Plain};
} // namespace

plUiColor8 ShowcaseChrome::GetAccentSwatchColor(plUiAccent accent) const
{
  // The "Plain" accent is white, so it is shown as near-black on the light theme where it resolves to that.
  if (accent == plUiAccent::Plain && m_Showcase.m_bLight)
    return plUiColor8(17, 17, 18, 255);
  return plUiTheme::GetAccentPreset(accent).m_Fill;
}

void ShowcaseChrome::DrawTopBar(float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fBarH = ShowcaseLayout::kTopBarHeight;

  b.AddRect(plUiRect(0, 0, fWidth, fBarH), T.m_Surface);
  m_Ui.HLine(0, fBarH - 1.0f, fWidth, T.m_Line);

  // The mark spans 6.9 to 57.1 of its 64-unit grid across, so the square starts that far left of the inset.
  ShowcaseAssets::DrawLogo(b, plUiRect(kBarInsetX - 3.5f, 7.0f, 34.0f, 34.0f), T.m_Text, T.m_Accent, T.m_TextDim);
  m_Ui.Label(plUiFontSlot::Display, plUiRect(58.0f, 0.0f, 120.0f, fBarH - 1.0f), "PLASMA UI", 17.0f, T.m_Text);

  DrawTabStrip(kTabStripX, fWidth);
  DrawFrameStats(fWidth);
}

void ShowcaseChrome::DrawTabStrip(float fStartX, float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fBarH = ShowcaseLayout::kTopBarHeight;
  static_assert(PLUI_ARRAY_SIZE(ShowcaseAssets::kTabNames) == TabCount);
  static constexpr const char* kTabShortcuts[TabCount] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};

  const std::uint32_t uiAtlasVersion = m_Showcase.m_Semi.m_Font.GetAtlasVersion();
  const float fDpi = m_Showcase.m_Input.m_fDpiScale;
  if (!m_bTabWidthsValid || m_uiTabWidthsAtlasVersion != uiAtlasVersion || m_fTabWidthsDpi != fDpi)
  {
    float fStripW = 0.0f;
    for (std::uint32_t i = 0; i < TabCount; ++i)
    {
      m_fCachedTabWidths[i] = m_Ui.MeasureTextWidth(plUiFontSlot::SemiBold, ShowcaseAssets::kTabNames[i], kTabFontSize);
      fStripW += m_fCachedTabWidths[i] + kTabSpacing;
    }
    m_fCachedTabStripWidth = fStripW;
    m_uiTabWidthsAtlasVersion = uiAtlasVersion;
    m_fTabWidthsDpi = fDpi;
    m_bTabWidthsValid = true;
  }

  // Preserve the labels and compress the gaps first on systems with wider fonts.
  const float excess = plUiMath::Max(0.f, fStartX + m_fCachedTabStripWidth - fWidth);
  const float spacing = plUiMath::Max(4.f, kTabSpacing - excess / static_cast<float>(TabCount));
  const float pad = plUiMath::Min(kTabHitPadX, spacing * .5f);
  m_Ui.BeginAccessGroup(m_Ui.GetId("##ShowcasePages"), plUiAccessRole::TabList, plUiRect(fStartX - pad, 0.0f, m_fCachedTabStripWidth - excess, fBarH), "Pages");

  m_Ui.PushId("##ShowcasePage");
  float x = fStartX;
  for (std::uint32_t i = 0; i < TabCount; ++i)
  {
    const char* szName = ShowcaseAssets::kTabNames[i];
    const bool bActive = i == m_Showcase.m_uiTab;
    const float fLabelW = m_fCachedTabWidths[i];

    const plUiRect hitRect(x - pad, 0.0f, fLabelW + pad * 2.0f, fBarH);
    const plUiId tabId = m_Ui.GetId(static_cast<std::uint64_t>(i));
    m_Ui.Access(tabId, plUiAccessRole::Tab, hitRect).Name(szName).Shortcut(kTabShortcuts[i]).Selected(bActive).PosInSet(i + 1, TabCount).Actions(plUiAccessAction::Select);
    if (m_Ui.WasClicked(hitRect) || m_Ui.TakeAccessAction(tabId, plUiAccessAction::Select))
      m_Showcase.SelectTab(i);

    const plUiColor8 ink = (bActive || m_Ui.IsHot(hitRect)) ? T.m_Text : T.m_TextDim;
    m_Ui.Label(bActive ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(x, 0.0f, fLabelW + 8.0f, fBarH - 1.0f), szName, kTabFontSize, ink);
    if (bActive)
      b.AddRect(plUiRect(x, fBarH - kUnderlineHeight, fLabelW, kUnderlineHeight), T.m_Accent);

    x += fLabelW + spacing;
  }
  m_Ui.PopId();

  m_Ui.EndAccessGroup();
}

void ShowcaseChrome::DrawFrameStats(float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fBarH = ShowcaseLayout::kTopBarHeight;

  // Leave room for all page labels even with wider system fonts.
  const float room = fWidth - kBarInsetX - kTabStripX - m_fCachedTabStripWidth;
  if (room < 80.0f)
    return;
  char szBuf[48];
  float fTimeRight = fWidth - kBarInsetX;
  if (room >= 300.0f)
  {
    const float fVertsRight = fWidth - kBarInsetX;
    const float fBatchesRight = fVertsRight - 110.0f;
    fTimeRight = fBatchesRight - 110.0f;

    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fVertsRight - 100.0f, 0, 100.0f, fBarH - 1.0f),
      plUiString8::FormatTo(szBuf, "{} verts", m_Showcase.m_uiVertices), kStatFontSize, T.m_TextFaint, plUiTextHAlign::Right);
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fBatchesRight - 100.0f, 0, 100.0f, fBarH - 1.0f),
      plUiString8::FormatTo(szBuf, "{} batches", m_Showcase.m_uiBatches), kStatFontSize, T.m_TextFaint, plUiTextHAlign::Right);
  }

  m_Ui.Label(plUiFontSlot::Mono, plUiRect(fTimeRight - 80.0f, 0, 80.0f, fBarH - 1.0f),
    plUiString8::FormatTo(szBuf, "{:.2f} ms", m_Showcase.m_fBuildMs), kStatFontSize, T.m_TextDim, plUiTextHAlign::Right);
}

void ShowcaseChrome::DrawBottomBar(float fWidth, float fHeight)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fBarH = ShowcaseLayout::kBottomBarHeight;
  const float fBarY = fHeight - fBarH;

  m_Ui.GetBuilder().AddRect(plUiRect(0, fBarY, fWidth, fBarH), T.m_Surface);
  m_Ui.HLine(0, fBarY, fWidth, T.m_Line);

  DrawAdapterStatus(fWidth, fBarY);
  DrawThemeSwitch(fWidth, fBarY);
  DrawAccentPicker(fWidth, fBarY);
}

void ShowcaseChrome::DrawAdapterStatus(float fWidth, float fBarY)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fBarH = ShowcaseLayout::kBottomBarHeight;
  const float fTextX = 40.0f;

  m_Ui.GetBuilder().AddRect(plUiRect(kBarInsetX, fBarY + 14.0f, 8.0f, 8.0f), T.m_Accent, 4.0f);

#if PLUI_PLATFORM_WINDOWS
  const bool bSoftware = m_Showcase.m_Backend.IsUsingWarpAdapter();
#else
  const bool bSoftware = m_Showcase.m_Backend.IsUsingSoftwareAdapter();
#endif
  const std::uint32_t uiAtlasVersion = m_Showcase.m_Body.m_Font.GetAtlasVersion();
  const float fDpi = m_Showcase.m_Input.m_fDpiScale;
  if (!m_bAdapterStatusValid || m_bAdapterStatusSoftware != bSoftware || m_uiAdapterStatusAtlasVersion != uiAtlasVersion || m_fAdapterStatusDpi != fDpi)
  {
    m_sAdapterStatus = plUiString8::Format("{}, {}", ShowcasePlatform::kGraphicsApi, bSoftware ? "software adapter" : "hardware adapter");
    m_fAdapterStatusWidth = m_Ui.MeasureTextWidth(plUiFontSlot::Body, m_sAdapterStatus, kStatusFontSize);
    m_bAdapterStatusSoftware = bSoftware;
    m_uiAdapterStatusAtlasVersion = uiAtlasVersion;
    m_fAdapterStatusDpi = fDpi;
    m_bAdapterStatusValid = true;
  }

  m_Ui.Label(plUiFontSlot::Body, plUiRect(fTextX, fBarY, 260.0f, fBarH), m_sAdapterStatus, kStatusFontSize, T.m_TextDim);

  if (fWidth > kWideLayoutWidth)
  {
    const float fTaglineX = fTextX + m_fAdapterStatusWidth + 28.0f;
    m_Ui.Label(plUiFontSlot::Body, plUiRect(fTaglineX, fBarY, 480.0f, fBarH),
      ShowcasePlatform::kTagline, kStatusFontSize, T.m_TextFaint);
  }
}

void ShowcaseChrome::DrawThemeSwitch(float fWidth, float fBarY)
{
  static constexpr plUiStringView kThemeNames[2] = {"Dark", "Light"};

  std::uint32_t uiTheme = m_Showcase.m_bLight ? 1 : 0;
  const plUiRect switchRect(fWidth - kBarInsetX - kThemeSwitchWidth, fBarY + 6.0f, kThemeSwitchWidth, 24.0f);
  if (m_Ui.Segmented(m_Ui.GetId("chrome.theme"), switchRect, kThemeNames, uiTheme))
    m_Showcase.m_bLight = (uiTheme == 1);
}

void ShowcaseChrome::DrawAccentPicker(float fWidth, float fBarY)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fBarH = ShowcaseLayout::kBottomBarHeight;

  // The swatch row sits to the left of the theme switch.
  const float x = fWidth - kBarInsetX - kThemeSwitchWidth - kSwatchGap - PLUI_ARRAY_SIZE(kBarAccents) * kSwatchPitch;
  m_Ui.Label(plUiFontSlot::Body, plUiRect(x - 70.0f, fBarY, 60.0f, fBarH), "Accent", kStatusFontSize, T.m_TextFaint, plUiTextHAlign::Right);

  const std::uint32_t uiCount = PLUI_ARRAY_SIZE(kBarAccents);
  m_Ui.BeginAccessGroup(m_Ui.GetId("##ShowcaseAccents"), plUiAccessRole::RadioGroup, plUiRect(x - 5.0f, fBarY, uiCount * kSwatchPitch, fBarH), "Accent");

  m_Ui.PushId("##ShowcaseAccent");
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const plUiAccent accent = kBarAccents[i];
    const plUiRect swatch(x + i * kSwatchPitch, fBarY + 10.0f, kSwatchSize, kSwatchSize);
    const plUiRect hitRect(swatch.x - 5.0f, fBarY, kSwatchPitch, fBarH);
    const plUiId swatchId = m_Ui.GetId(static_cast<std::uint64_t>(i));
    m_Ui.Access(swatchId, plUiAccessRole::RadioButton, hitRect).Name(plUiTheme::GetAccentPreset(accent).m_sName).Checked(accent == m_Showcase.m_Accent).PosInSet(i + 1, uiCount).Actions(plUiAccessAction::Select);
    if (m_Ui.WasClicked(hitRect) || m_Ui.TakeAccessAction(swatchId, plUiAccessAction::Select))
      m_Showcase.m_Accent = accent;

    b.AddRect(swatch, GetAccentSwatchColor(accent), plUiTheme::Slant(6.0f));

    const plUiRect ring(swatch.x - 3.0f, swatch.y - 3.0f, kSwatchSize + 6.0f, kSwatchSize + 6.0f);
    if (accent == m_Showcase.m_Accent)
      b.AddRectOutline(ring, T.m_Text, 1.5f, plUiTheme::Slant(8.0f));
    else if (m_Ui.IsHot(hitRect))
      b.AddRectOutline(ring, T.m_TextFaint, 1.0f, plUiTheme::Slant(8.0f));
  }
  m_Ui.PopId();

  m_Ui.EndAccessGroup();
}

