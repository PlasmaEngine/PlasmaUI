// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiWidgets/UiContext.h>

// Compact display widgets: chips, key hints, sparklines, bar charts, meters, facts, split buttons and token buttons.

namespace
{
  constexpr float kChipHeight = 24.0f;
  constexpr float kChipFontSize = 12.0f;
  constexpr float kChipPadding = 10.0f;
  constexpr float kChipIconSize = 12.0f;
  constexpr float kChipGap = 6.0f;
  constexpr float kChipCountPadding = 6.0f;
  constexpr float kKeyHintFontSize = 10.5f;
  constexpr float kKeyHintHeight = 18.0f;
  constexpr float kTokenFontSize = 14.0f;
  constexpr float kTokenChevron = 8.0f;
  constexpr float kSplitChevronWidth = 32.0f;
} // namespace

// --- Chips ---

plUiVec2 plUiContext::MeasureChip(const plUiChip& chip) const
{
  float fWidth = kChipPadding * 2.0f + MeasureTextWidth(plUiFontSlot::SemiBold, chip.m_sLabel, kChipFontSize);
  if (chip.m_szIconPath != nullptr)
    fWidth += kChipIconSize + m_Theme.m_fSpacingSmall + 2.0f;
  if (!chip.m_sCount.empty())
    fWidth += m_Theme.m_fSpacingSmall + kChipCountPadding * 2.0f + MeasureTextWidth(plUiFontSlot::SemiBold, chip.m_sCount, kChipFontSize - 1.0f);
  return plUiVec2(plUiMath::Ceil(fWidth), kChipHeight);
}

bool plUiContext::Chip(plUiId id, const plUiVec2& vPos, const plUiChip& chip, bool bClickable)
{
  const plUiVec2 vSize = MeasureChip(chip);
  const plUiRect rect(vPos.x, vPos.y, vSize.x, vSize.y);
  const float fRadius = kChipHeight * 0.5f;

  bool bHot = false;
  bool bFocused = false;
  bool bClicked = false;
  if (bClickable)
  {
    bClicked = PressableBehavior(id, rect, false, &bHot, nullptr, &bFocused);
    if (bHot)
      SetCursor(plUiCursor::Hand);
    AccessPressable(id, plUiAccessRole::Button, rect, chip.m_sLabel, false).Value(chip.m_sCount).State(plUiAccessState::Pressed, chip.m_bSelected);
  }
  else
  {
    Access(id, plUiAccessRole::Text, rect).Name(chip.m_sLabel).Value(chip.m_sCount).Selected(chip.m_bSelected);
  }

  plUiColor8 fill = chip.m_bSelected ? plUiTheme::Mix(m_Theme.m_Field, m_Theme.m_Accent, m_Theme.m_bLight ? 0.16f : 0.24f) : m_Theme.m_Raised;
  if (bHot)
    fill = plUiTheme::Mix(fill, m_Theme.m_LineStrong, 0.35f);
  m_pBuilder->AddRect(rect, fill, fRadius);
  m_pBuilder->AddRectOutline(rect, chip.m_bSelected ? m_Theme.m_AccentInk : m_Theme.m_Line, 1.0f, fRadius);
  if (bFocused)
    DrawFocusRing(rect, plUiVec4(fRadius));

  const plUiColor8 ink = chip.m_bSelected ? m_Theme.m_Text : m_Theme.m_TextDim;
  float x = rect.x + kChipPadding;
  if (chip.m_szIconPath != nullptr)
  {
    m_pBuilder->AddPath(chip.m_szIconPath, plUiRect(x, rect.y + (kChipHeight - kChipIconSize) * 0.5f, kChipIconSize, kChipIconSize),
      chip.m_bSelected ? m_Theme.m_AccentInk : m_Theme.m_TextDim);
    x += kChipIconSize + m_Theme.m_fSpacingSmall + 2.0f;
  }

  const float fLabelWidth = MeasureTextWidth(plUiFontSlot::SemiBold, chip.m_sLabel, kChipFontSize);
  Label(plUiFontSlot::SemiBold, plUiRect(x, rect.y, fLabelWidth + 2.0f, kChipHeight), chip.m_sLabel, kChipFontSize, ink);
  x += fLabelWidth;

  if (!chip.m_sCount.empty())
  {
    // The count sits in a pill of its own at the right end.
    const float fCountWidth = MeasureTextWidth(plUiFontSlot::SemiBold, chip.m_sCount, kChipFontSize - 1.0f) + kChipCountPadding * 2.0f;
    const plUiRect count(x + m_Theme.m_fSpacingSmall, rect.y + 4.0f, fCountWidth, kChipHeight - 8.0f);
    m_pBuilder->AddRect(count, chip.m_bSelected ? m_Theme.m_Accent : m_Theme.m_Surface, count.height * 0.5f);
    Label(plUiFontSlot::SemiBold, count, chip.m_sCount, kChipFontSize - 1.0f, chip.m_bSelected ? m_Theme.m_OnAccent : m_Theme.m_TextDim,
      plUiTextHAlign::Center);
  }

  return bClicked;
}

float plUiContext::ChipList(plUiId id, const plUiRect& rect, plUiSpan<const plUiChip> chips, std::uint32_t* out_pClicked, bool bClickable)
{
  if (out_pClicked != nullptr)
    *out_pClicked = plUiInvalidIndex;
  if (chips.empty())
    return 0.0f;

  PushId(id);
  float x = rect.x;
  float y = rect.y;
  for (std::uint32_t i = 0; i < chips.size(); ++i)
  {
    const plUiVec2 vSize = MeasureChip(chips[i]);
    if (x > rect.x && x + vSize.x > rect.Right())
    {
      x = rect.x;
      y += kChipHeight + kChipGap;
    }

    if (Chip(GetId(static_cast<std::uint64_t>(i)), plUiVec2(x, y), chips[i], bClickable) && out_pClicked != nullptr)
      *out_pClicked = i;
    x += vSize.x + kChipGap;
  }
  PopId();

  return y - rect.y + kChipHeight;
}

// --- Key hints ---

float plUiContext::MeasureKeyHint(plUiStringView sKeys) const
{
  return plUiMath::Ceil(MeasureTextWidth(plUiFontSlot::Mono, sKeys, kKeyHintFontSize) + 10.0f);
}

float plUiContext::KeyHint(float x, float fCenterY, plUiStringView sKeys, const plUiColor8* pColor)
{
  const float fWidth = MeasureKeyHint(sKeys);
  const plUiRect rect(x, plUiMath::Round(fCenterY - kKeyHintHeight * 0.5f), fWidth, kKeyHintHeight);
  const plUiColor8 ink = pColor != nullptr ? *pColor : m_Theme.m_TextDim;
  m_pBuilder->AddRectOutline(rect, plUiTheme::Fade(ink, 0.45f), 1.0f, 3.0f);
  Label(plUiFontSlot::Mono, rect, sKeys, kKeyHintFontSize, ink, plUiTextHAlign::Center);
  return fWidth;
}

// --- Charts ---

void plUiContext::Sparkline(const plUiRect& rect, plUiSpan<const float> values, float fMin, float fMax, const plUiColor8* pColor)
{
  if (values.empty() || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  if (fMin == fMax)
  {
    fMin = fMax = values[0];
    for (float f : values)
    {
      fMin = plUiMath::Min(fMin, f);
      fMax = plUiMath::Max(fMax, f);
    }
  }

  // A flat series sits in the middle.
  const float fRange = fMax - fMin;
  auto pointAt = [&](std::uint32_t i)
  {
    const float fT = values.size() > 1 ? static_cast<float>(i) / static_cast<float>(values.size() - 1) : 1.0f;
    const float fV = fRange != 0.0f ? plUiMath::Clamp((values[i] - fMin) / fRange, 0.0f, 1.0f) : 0.5f;
    return plUiVec2(rect.x + fT * rect.width, rect.Bottom() - fV * rect.height);
  };

  const plUiColor8 color = pColor != nullptr ? *pColor : m_Theme.m_AccentInk;

  // A soft fill under the line, as one quad (two triangles) per segment.
  plUiSmallArray<plUiVec2, 192> fill;
  for (std::uint32_t i = 0; i + 1 < values.size(); ++i)
  {
    const plUiVec2 a = pointAt(i);
    const plUiVec2 b = pointAt(i + 1);
    fill.push_back(a);
    fill.push_back(b);
    fill.push_back(plUiVec2(b.x, rect.Bottom()));
    fill.push_back(a);
    fill.push_back(plUiVec2(b.x, rect.Bottom()));
    fill.push_back(plUiVec2(a.x, rect.Bottom()));
  }
  m_pBuilder->AddTriangles(fill, plUiTheme::Mix(m_Theme.m_Surface, color, m_Theme.m_bLight ? 0.14f : 0.20f));

  plUiSmallArray<plUiVec2, 64> line;
  for (std::uint32_t i = 0; i < values.size(); ++i)
    line.push_back(pointAt(i));
  m_pBuilder->AddPolyline(line, color, 1.5f);

  const plUiVec2 vLast = line.back();
  m_pBuilder->AddRect(plUiRect(vLast.x - 2.5f, vLast.y - 2.5f, 5.0f, 5.0f), color, 2.5f);
}

void plUiContext::BarChart(const plUiRect& rect, plUiSpan<const float> values, float fMax, const plUiColor8* pColor)
{
  if (values.empty() || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  constexpr float kGap = 2.0f;
  constexpr float kMinBar = 2.0f;
  const std::uint32_t uiFit = plUiMath::Max(1u, static_cast<std::uint32_t>((rect.width + kGap) / (kMinBar + kGap)));
  const std::uint32_t uiCount = plUiMath::Min(static_cast<std::uint32_t>(values.size()), uiFit);
  const std::uint32_t uiFirst = values.size() - uiCount;

  if (fMax <= 0.0f)
  {
    for (std::uint32_t i = uiFirst; i < values.size(); ++i)
      fMax = plUiMath::Max(fMax, values[i]);
  }

  const plUiColor8 color = pColor != nullptr ? *pColor : m_Theme.m_AccentInk;
  const float fBar = (rect.width + kGap) / static_cast<float>(uiCount) - kGap;
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const float fValue = fMax > 0.0f ? plUiMath::Clamp(values[uiFirst + i] / fMax, 0.0f, 1.0f) : 0.0f;
    // Every bar shows at least a sliver, so a zero still reads as a sample.
    const float fHeight = plUiMath::Max(1.5f, rect.height * fValue);
    m_pBuilder->AddRect(plUiRect(rect.x + i * (fBar + kGap), rect.Bottom() - fHeight, fBar, fHeight), color, plUiMath::Min(1.0f, fBar * 0.5f));
  }
}

void plUiContext::Meter(const plUiRect& rect, plUiSpan<const float> fractions, plUiSpan<const plUiColor8> colors)
{
  const float fRadius = rect.height * 0.5f;
  m_pBuilder->AddRect(rect, m_Theme.m_Surface, fRadius);
  m_pBuilder->AddRectOutline(rect, m_Theme.m_Line, 1.0f, fRadius);

  // Each part is clipped to the track, so the rounded ends stay round.
  m_pBuilder->PushClip(rect);
  float x = rect.x;
  for (std::uint32_t i = 0; i < fractions.size() && i < colors.size(); ++i)
  {
    const float fWidth = plUiMath::Min(rect.width * plUiMath::Clamp(fractions[i], 0.0f, 1.0f), rect.Right() - x);
    if (fWidth <= 0.0f)
      continue;

    // The first part keeps the track's left rounding, the last one its right rounding when it reaches the end.
    const bool bFirst = x <= rect.x;
    const bool bLast = x + fWidth >= rect.Right() - 0.5f;
    m_pBuilder->AddRect(plUiRect(x, rect.y, fWidth, rect.height), colors[i],
      plUiVec4(bFirst ? fRadius : 0.0f, bLast ? fRadius : 0.0f, bLast ? fRadius : 0.0f, bFirst ? fRadius : 0.0f));
    x += fWidth;
  }
  m_pBuilder->PopClip();
}

float plUiContext::Fact(const plUiRect& rect, plUiStringView sLabel, plUiStringView sValue)
{
  Label(plUiFontSlot::Body, plUiRect(rect.x, rect.y, rect.width, 18.0f), sLabel, 12.0f, m_Theme.m_TextDim);

  // Screen readers get the whole value, not the elided one.
  Access(GetId(sLabel), plUiAccessRole::Text, plUiRect(rect.x, rect.y, rect.width, 40.0f)).Name(sLabel).Value(sValue);

  plUiString sFitted;
  ElideText(plUiFontSlot::SemiBold, sValue, m_Theme.m_fFontSize, rect.width, sFitted);
  Label(plUiFontSlot::SemiBold, plUiRect(rect.x, rect.y + 18.0f, rect.width, 20.0f), sFitted, m_Theme.m_fFontSize, m_Theme.m_Text);
  return 40.0f;
}

// --- Split and token buttons ---

plUiSplitButtonResult plUiContext::SplitButton(plUiId id, const plUiRect& rect, plUiStringView sLabel, plUiButtonStyle style, const char* szIconPath, bool bDisabled,
  plUiStringView sKeyHint)
{
  plUiButtonOptions options;
  options.m_Style = style;
  options.m_szIconPath = szIconPath;
  options.m_bDisabled = bDisabled;
  options.m_sKeyHint = sKeyHint;
  return SplitButton(id, rect, sLabel, options);
}

plUiSplitButtonResult plUiContext::SplitButton(plUiId id, const plUiRect& rect, plUiStringView sLabel, const plUiButtonOptions& options)
{
  const plUiButtonStyle style = options.m_Style;
  const char* szIconPath = options.m_szIconPath;
  const bool bDisabled = options.m_bDisabled;
  const plUiStringView sKeyHint = options.m_sKeyHint;
  const plUiRect main(rect.x, rect.y, rect.width - kSplitChevronWidth, rect.height);
  const plUiRect chevron(main.Right(), rect.y, kSplitChevronWidth, rect.height);
  const plUiId chevronId = MakeSubId(id, "##chevron");
  const plUiId menuId = MakeSubId(id, "##menu");

  bool bMainHot = false;
  bool bMainHeld = false;
  bool bMainFocused = false;
  const bool bMain = PressableBehavior(id, main, bDisabled, &bMainHot, &bMainHeld, &bMainFocused);

  // The menu stays usable while the main action is disabled (it may hold other actions, such as cancel).
  bool bMenuHot = false;
  bool bMenuHeld = false;
  bool bMenuFocused = false;
  const bool bMenu = PressableBehavior(chevronId, chevron, false, &bMenuHot, &bMenuHeld, &bMenuFocused);
  if (bMenu)
  {
    if (IsPopupOpen(menuId))
      ClosePopup(menuId);
    else
      OpenPopup(menuId);
  }

  // A split button node holding its two buttons, as UI Automation models it.
  {
    const bool bPushed = PushAccessParent(Access(MakeSubId(id, "##split"), plUiAccessRole::SplitButton, rect).Name(sLabel).Disabled(bDisabled));
    AccessPressable(id, plUiAccessRole::Button, main, sLabel, bDisabled).Shortcut(sKeyHint);
    AccessPressable(chevronId, plUiAccessRole::Button, chevron, "More options", false)
      .Expanded(IsPopupOpen(menuId))
      .State(plUiAccessState::HasPopup)
      .Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
    PopAccessParent(bPushed);
  }

  const bool bFilled = style == plUiButtonStyle::Primary || style == plUiButtonStyle::Danger;
  const plUiColor8 base = style == plUiButtonStyle::Primary ? m_Theme.m_Accent : (style == plUiButtonStyle::Danger ? m_Theme.m_Error : m_Theme.m_Raised);
  const plUiColor8 onFill = style == plUiButtonStyle::Primary ? m_Theme.m_OnAccent : (style == plUiButtonStyle::Danger ? m_Theme.m_OnError : m_Theme.m_Text);
  auto fillFor = [&](bool bHot, bool bHeld, bool bPartDisabled)
  {
    plUiColor8 fill = bPartDisabled ? m_Theme.m_Surface : base;
    if (bHot && !bPartDisabled)
      fill = plUiTheme::Mix(fill, bFilled ? m_Theme.m_Text : m_Theme.m_LineStrong, bHeld ? 0.10f : (bFilled ? 0.22f : 0.45f));
    return fill;
  };

  const float fRadius = 8.0f;
  m_pBuilder->AddRect(main, fillFor(bMainHot, bMainHeld, bDisabled), plUiVec4(2.0f, 0.0f, 0.0f, fRadius));
  m_pBuilder->AddRect(chevron, fillFor(bMenuHot || IsPopupOpen(menuId), bMenuHeld, false), plUiVec4(0.0f, fRadius, 2.0f, 0.0f));
  if (!bFilled || bDisabled)
    m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(fRadius));

  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : onFill;
  const plUiColor8 chevronInk = (bDisabled && !bFilled) ? m_Theme.m_TextDim : (bDisabled ? m_Theme.m_Text : onFill);
  VLine(chevron.x, chevron.y + 1.0f, chevron.height - 2.0f, plUiTheme::Fade(bFilled && !bDisabled ? onFill : m_Theme.m_LineStrong, 0.35f));

  float x = main.x + 14.0f;
  if (szIconPath != nullptr)
  {
    m_pBuilder->AddPath(szIconPath, plUiRect(x, main.y + main.height * 0.5f - 6.0f, 12.0f, 12.0f), ink);
    x += 20.0f;
  }

  const float fHintWidth = sKeyHint.empty() ? 0.0f : MeasureKeyHint(sKeyHint);
  Label(plUiFontSlot::SemiBold, plUiRect(x, main.y - 1.0f, main.Right() - x - fHintWidth - 8.0f, main.height), sLabel, 13.5f, ink);
  if (!sKeyHint.empty())
    KeyHint(main.Right() - fHintWidth - 10.0f, main.y + main.height * 0.5f, sKeyHint, &ink);

  m_pBuilder->AddPath(plUiIcons::kChevronDown, plUiRect(chevron.x + (chevron.width - 10.0f) * 0.5f, chevron.y + chevron.height * 0.5f - 4.0f, 10.0f, 10.0f),
    chevronInk);

  if (bMainFocused)
    DrawFocusRing(main, plUiVec4(2.0f, 0.0f, 0.0f, fRadius));
  if (bMenuFocused)
    DrawFocusRing(chevron, plUiVec4(0.0f, fRadius, 2.0f, 0.0f));

  if (bMain && !bDisabled)
    return plUiSplitButtonResult::Main;
  return bMenu ? plUiSplitButtonResult::Menu : plUiSplitButtonResult::None;
}

bool plUiContext::BeginSplitButtonMenu(plUiId id, const plUiRect& rect)
{
  m_uiNextMenuOwner = MakeSubId(id, "##chevron");
  return BeginMenuPopup(MakeSubId(id, "##menu"), rect, plUiPopupPlacement::Below, false);
}

float plUiContext::MeasureTokenButton(plUiStringView sValue) const
{
  return plUiMath::Ceil(MeasureTextWidth(plUiFontSlot::SemiBold, sValue, kTokenFontSize) + 6.0f + kTokenChevron + 4.0f);
}

bool plUiContext::TokenButton(plUiId id, const plUiRect& rect, plUiStringView sValue, bool bDisabled)
{
  bool bHot = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(id, rect, bDisabled, &bHot, nullptr, &bFocused);
  if (bHot && !bDisabled)
    SetCursor(plUiCursor::Hand);
  AccessPressable(id, plUiAccessRole::Button, rect, sValue, bDisabled).State(plUiAccessState::HasPopup);

  const float fTextWidth = MeasureTextWidth(plUiFontSlot::SemiBold, sValue, kTokenFontSize);
  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : m_Theme.m_Text;
  Label(plUiFontSlot::SemiBold, plUiRect(rect.x, rect.y, fTextWidth + 4.0f, rect.height), sValue, kTokenFontSize, ink);
  m_pBuilder->AddPath(plUiIcons::kChevronDown,
    plUiRect(rect.x + fTextWidth + 6.0f, rect.y + rect.height * 0.5f - kTokenChevron * 0.5f + 1.0f, kTokenChevron, kTokenChevron),
    bDisabled ? m_Theme.m_TextFaint : m_Theme.m_TextDim);

  // The underline marks the word as a choice; it lights up on hover.
  const plUiColor8 underline = bDisabled ? m_Theme.m_Line : ((bHot || bFocused) ? m_Theme.m_AccentInk : m_Theme.m_LineStrong);
  m_pBuilder->AddRect(plUiRect(rect.x, plUiMath::Round(rect.y + rect.height * 0.5f + kTokenFontSize * 0.5f + 4.0f), rect.width, 1.0f), underline);
  if (bFocused)
    DrawFocusRing(rect, plUiVec4(3.0f));

  return bClicked && !bDisabled;
}

bool plUiContext::TokenDropdown(plUiId id, const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected, bool bDisabled)
{
  const plUiId menuId = MakeSubId(id, "##menu");
  const plUiStringView sValue = ref_uiSelected < items.size() ? plUiStringView(items[ref_uiSelected]) : plUiStringView("-");
  if (TokenButton(id, rect, sValue, bDisabled || items.empty()))
    OpenPopup(menuId);

  // To screen readers the token is a combo box showing its value, not a button named after it.
  const std::uint32_t uiNode = m_AccessTree.IsBuilding() ? m_AccessTree.FindBuilding(id) : plUiInvalidIndex;
  if (uiNode != plUiInvalidIndex)
  {
    m_AccessTree.GetBuildingNode(uiNode).m_Role = plUiAccessRole::ComboBox;
    plUiAccessBuilder(&m_AccessTree, uiNode).Value(sValue).Expanded(IsPopupOpen(menuId)).Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
  }

  bool bChanged = false;
  m_uiNextMenuOwner = id;
  if (BeginMenuPopup(menuId, rect, plUiPopupPlacement::Below, false))
  {
    for (std::uint32_t i = 0; i < items.size(); ++i)
    {
      if (MenuItem(items[i], {.m_bChecked = i == ref_uiSelected}) && i != ref_uiSelected)
      {
        ref_uiSelected = i;
        bChanged = true;
      }
    }
    EndMenu();
  }

  return bChanged;
}
