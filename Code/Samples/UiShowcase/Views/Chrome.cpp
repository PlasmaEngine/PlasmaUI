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

  DrawTabStrip(kTabStripX);
  DrawFrameStats(fWidth);
}

void ShowcaseChrome::DrawTabStrip(float fStartX)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fBarH = ShowcaseLayout::kTopBarHeight;
  static constexpr const char* kTabShortcuts[TabCount] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};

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

  // Screen readers see the pages as a tab list; the keys 1 to 9 pick a page from the keyboard.
  m_Ui.BeginAccessGroup(m_Ui.GetId("##ShowcasePages"), plUiAccessRole::TabList, plUiRect(fStartX - kTabHitPadX, 0.0f, m_fCachedTabStripWidth, fBarH), "Pages");

  m_Ui.PushId("##ShowcasePage");
  float x = fStartX;
  for (std::uint32_t i = 0; i < TabCount; ++i)
  {
    const char* szName = ShowcaseAssets::kTabNames[i];
    const bool bActive = i == m_Showcase.m_uiTab;
    const float fLabelW = m_fCachedTabWidths[i];

    const plUiRect hitRect(x - kTabHitPadX, 0.0f, fLabelW + kTabHitPadX * 2.0f, fBarH);
    const plUiId tabId = m_Ui.GetId(static_cast<std::uint64_t>(i));
    m_Ui.Access(tabId, plUiAccessRole::Tab, hitRect).Name(szName).Shortcut(kTabShortcuts[i]).Selected(bActive).PosInSet(i + 1, TabCount).Actions(plUiAccessAction::Select);
    if (m_Ui.WasClicked(hitRect) || m_Ui.TakeAccessAction(tabId, plUiAccessAction::Select))
      m_Showcase.SelectTab(i);

    const plUiColor8 ink = (bActive || m_Ui.IsHot(hitRect)) ? T.m_Text : T.m_TextDim;
    m_Ui.Label(bActive ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(x, 0.0f, fLabelW + 8.0f, fBarH - 1.0f), szName, kTabFontSize, ink);
    if (bActive)
      b.AddRect(plUiRect(x, fBarH - kUnderlineHeight, fLabelW, kUnderlineHeight), T.m_Accent);

    x += fLabelW + kTabSpacing;
  }
  m_Ui.PopId();

  m_Ui.EndAccessGroup();
}

void ShowcaseChrome::DrawFrameStats(float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fBarH = ShowcaseLayout::kTopBarHeight;

  // Three right-aligned figures, placed from the right edge leftwards. Narrow windows keep only the time, so the eight
  // tab labels never run into the figures.
  char szBuf[48];
  float fTimeRight = fWidth - kBarInsetX;
  if (fWidth >= kWideLayoutWidth)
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
    m_Ui.Access(swatchId, plUiAccessRole::RadioButton, hitRect).Name(plUiTheme::GetAccentPreset(accent).m_szName).Checked(accent == m_Showcase.m_Accent).PosInSet(i + 1, uiCount).Actions(plUiAccessAction::Select);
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

void ShowcaseChrome::SetAccessOverlay(bool bOn)
{
  m_bAccessOverlay = bOn;

  // The overlay needs the tree. Turning it off leaves the tree on while a screen reader is using it.
  m_Ui.SetAccessibilityEnabled(bOn || m_Showcase.m_App.GetWindow().IsAccessibilityActive());

  // The tree is published at the end of a frame, so the first frame with the overlay has nothing to show yet.
  m_Ui.RequestRedraw();
}

void ShowcaseChrome::DrawAccessOverlay(float fWidth, float fHeight)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const plUiAccessFrame& frame = m_Ui.GetAccessTree().GetPublished();
  const plUiColor8 line = plUiTheme::Fade(T.m_AccentInk, 0.5f);

  // Every node on screen gets a thin outline. The node under the mouse (the smallest one) and the focused node stand
  // out, and the panel reads the one under the mouse, or the focused one, as a screen reader gets it.
  std::uint32_t uiHovered = plUiInvalidIndex;
  float fHoveredArea = plUiMath::MaxValue<float>();
  std::uint32_t uiFocused = plUiInvalidIndex;
  for (std::uint32_t i = 1; i < frame.GetCount(); ++i)
  {
    const plUiAccessNode& n = frame.GetNode(i);
    if (n.m_Id == frame.GetFocusId())
      uiFocused = i;
    if ((n.m_uiStates & plUiAccessState::Offscreen) != 0 || n.m_Bounds.width <= 0.0f || n.m_Bounds.height <= 0.0f)
      continue;

    b.AddRectOutline(n.m_Bounds, line, 1.0f);
    const float fArea = n.m_Bounds.width * n.m_Bounds.height;
    if (n.m_Bounds.Contains(m_Showcase.m_Input.m_vMousePos) && fArea < fHoveredArea)
    {
      uiHovered = i;
      fHoveredArea = fArea;
    }
  }

  if (uiFocused != plUiInvalidIndex)
    b.AddRectOutline(frame.GetNode(uiFocused).m_Bounds, T.m_FocusRing, 2.0f);
  if (uiHovered != plUiInvalidIndex)
  {
    b.AddRect(frame.GetNode(uiHovered).m_Bounds, plUiTheme::Fade(T.m_AccentInk, 0.12f));
    b.AddRectOutline(frame.GetNode(uiHovered).m_Bounds, T.m_AccentInk, 2.0f);
  }

  char szTitle[96];
  const plUiStringView sTitle = plUiString8::FormatTo(szTitle, "Accessibility tree: {} nodes. F12 hides it.", frame.GetCount());
  plUiString sNode;
  const std::uint32_t uiShown = uiHovered != plUiInvalidIndex ? uiHovered : uiFocused;
  if (uiShown != plUiInvalidIndex)
  {
    sNode = uiShown == uiHovered ? "Under the mouse: " : "Focused: ";
    plUiAccessFrame::DumpNode(frame.GetNode(uiShown), sNode);
  }
  else
    sNode = "Point at something, or tab to it.";

  const float fFontSize = 12.0f;
  const float fPad = 10.0f;
  const float fLineH = 18.0f;
  const float fPanelW = plUiMath::Min(fWidth - 32.0f, plUiMath::Max(m_Ui.MeasureTextWidth(plUiFontSlot::Mono, sNode, fFontSize), m_Ui.MeasureTextWidth(plUiFontSlot::Body, sTitle, fFontSize)) + fPad * 2.0f);
  const plUiRect panel(16.0f, fHeight - ShowcaseLayout::kBottomBarHeight - 16.0f - fLineH * 2.0f - fPad * 2.0f, fPanelW, fLineH * 2.0f + fPad * 2.0f);
  b.AddShadow(panel, T.m_Shadow, 10.0f, plUiVec2(0.0f, 3.0f), plUiTheme::Slant(6.0f));
  b.AddRect(panel, T.m_Raised, plUiTheme::Slant(6.0f));
  b.AddRectOutline(panel, T.m_LineStrong, 1.0f, plUiTheme::Slant(6.0f));
  b.PushClip(panel);
  m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(panel.x + fPad, panel.y + fPad, panel.width - fPad * 2.0f, fLineH), sTitle, fFontSize, T.m_Text);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(panel.x + fPad, panel.y + fPad + fLineH, panel.width - fPad * 2.0f, fLineH), sNode, fFontSize, T.m_TextDim);
  b.PopClip();
}
