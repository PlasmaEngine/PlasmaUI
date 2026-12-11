// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiContext.h>

// Interactive controls: buttons, sliders, toggles, checkboxes, radios, text entry, steppers, dropdowns, icon buttons,
// links and progress bars.

namespace
{
  std::uint64_t AddressKey(const void* p)
  {
    return reinterpret_cast<std::uint64_t>(p);
  }
} // namespace

namespace
{
  plUiButtonOptions MakeButtonOptions(plUiButtonStyle style, const char* szIconPath, bool bDisabled, const plUiColor8* pIconColor = nullptr)
  {
    plUiButtonOptions options;
    options.m_Style = style;
    options.m_szIconPath = szIconPath;
    options.m_bDisabled = bDisabled;
    if (pIconColor != nullptr)
      options.m_IconColor = *pIconColor;
    return options;
  }
} // namespace

bool plUiContext::Button(const plUiRect& rect, plUiStringView sLabel, bool bPrimary, const char* szIconPath, bool bDisabled)
{
  return Button(GetId(sLabel), rect, sLabel, MakeButtonOptions(bPrimary ? plUiButtonStyle::Primary : plUiButtonStyle::Secondary, szIconPath, bDisabled));
}

bool plUiContext::Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool bPrimary, const char* szIconPath, bool bDisabled)
{
  return Button(id, rect, sLabel, MakeButtonOptions(bPrimary ? plUiButtonStyle::Primary : plUiButtonStyle::Secondary, szIconPath, bDisabled));
}

bool plUiContext::Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, plUiButtonStyle style, const char* szIconPath, bool bDisabled, const plUiColor8* pIconColor)
{
  return Button(id, rect, sLabel, MakeButtonOptions(style, szIconPath, bDisabled, pIconColor));
}

bool plUiContext::Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, const plUiButtonOptions& options)
{
  const plUiButtonStyle style = options.m_Style;
  const char* szIconPath = options.m_szIconPath;
  const bool bDisabled = options.m_bDisabled;
  const plUiColor8* pIconColor = options.m_IconColor.has_value() ? &*options.m_IconColor : nullptr;

  bool bHot = false;
  bool bHeld = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(id, rect, bDisabled, &bHot, &bHeld, &bFocused);
  if (!bDisabled)
    Tooltip(id, options.m_sTooltip);
  const plUiRect r(rect.x, rect.y + (bHeld ? 1.0f : 0.0f), rect.width, rect.height);
  AccessPressable(id, plUiAccessRole::Button, rect, sLabel, bDisabled);

  if (style == plUiButtonStyle::Quiet)
  {
    // Text (and icon) only, with a soft fill while hovered.
    if (bHot && !bDisabled)
      m_pBuilder->AddRect(r, bHeld ? m_Theme.m_Surface : m_Theme.m_RowHover, plUiTheme::Slant(8.0f));
    if (bFocused)
      DrawFocusRing(r, plUiTheme::Slant(8.0f));

    const plUiColor8 quietInk = bDisabled ? m_Theme.m_TextFaint : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim);
    float fQuietX = r.x;
    float fQuietW = r.width;
    if (szIconPath != nullptr)
    {
      // An icon without a label sits in the middle of the button.
      const float fIconX = sLabel.empty() ? r.x + (r.width - 11.0f) * 0.5f : r.x + 12.0f;
      m_pBuilder->AddPath(szIconPath, plUiRect(fIconX, r.y + r.height * 0.5f - 5.5f, 11.0f, 11.0f), (pIconColor != nullptr && !bDisabled) ? *pIconColor : quietInk);
      fQuietX += 20.0f;
      fQuietW -= 20.0f;
    }

    Label(plUiFontSlot::SemiBold, plUiRect(fQuietX, r.y - 1.0f, fQuietW, r.height), sLabel, 13.5f, quietInk, plUiTextHAlign::Center);
    return bClicked;
  }

  // Primary and danger buttons are filled; the secondary one is raised with an outline.
  const bool bFilled = style != plUiButtonStyle::Secondary;
  const plUiColor8 baseFill = style == plUiButtonStyle::Primary ? m_Theme.m_Accent : (style == plUiButtonStyle::Danger ? m_Theme.m_Error : m_Theme.m_Raised);
  plUiColor8 fill = bDisabled ? m_Theme.m_Surface : baseFill;
  if (bHot && !bDisabled)
    fill = plUiTheme::Mix(fill, bFilled ? m_Theme.m_Text : m_Theme.m_LineStrong, bHeld ? 0.10f : (bFilled ? 0.22f : 0.45f));

  const plUiColor8 onFill = style == plUiButtonStyle::Primary ? m_Theme.m_OnAccent : (style == plUiButtonStyle::Danger ? m_Theme.m_OnError : m_Theme.m_Text);
  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : onFill;

  if (style == plUiButtonStyle::Primary && !bHeld && !bDisabled)
    m_pBuilder->AddShadow(r, m_Theme.m_Shadow, 10.0f, plUiVec2(0.0f, 4.0f), plUiTheme::Slant(10.0f));

  m_pBuilder->AddRect(r, fill, plUiTheme::Slant(10.0f));
  if (!bFilled || bDisabled)
    m_pBuilder->AddRectOutline(r, bDisabled ? m_Theme.m_Line : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), 1.0f, plUiTheme::Slant(10.0f));
  if (bFocused)
    DrawFocusRing(r, plUiTheme::Slant(10.0f));

  float fTextX = r.x;
  float fTextW = r.width;
  if (szIconPath != nullptr)
  {
    const plUiColor8 iconInk = (pIconColor != nullptr && !bDisabled) ? *pIconColor : ink;
    const float fIconX = sLabel.empty() ? r.x + (r.width - 11.0f) * 0.5f : r.x + 14.0f;
    m_pBuilder->AddPath(szIconPath, plUiRect(fIconX, r.y + r.height * 0.5f - 5.5f, 11.0f, 11.0f), iconInk);
    fTextX += 20.0f;
    fTextW -= 20.0f;
  }

  Label(plUiFontSlot::SemiBold, plUiRect(fTextX, r.y - 1.0f, fTextW, r.height), sLabel, 13.5f, ink, plUiTextHAlign::Center);
  return bClicked;
}

bool plUiContext::Slider(plUiId id, const plUiRect& rect, plUiStringView sLabel, float& ref_fValue, float fMin, float fMax, plUiStringView sUnit)
{
  // Layout: an 18 px label row, then the track centred 31 px below the top. The hit area pads the track generously.
  const float x = rect.x;
  const float y = rect.y;
  const float w = rect.width;
  const plUiRect hitRect(x - 8.0f, y + 18.0f, w + 16.0f, 26.0f);
  const float fTrackY = y + 31.0f;
  if (id == 0)
    id = GetId(sLabel);

  bool bFocused = FocusTabStop(id);
  bool bHovered = false;
  bool bHeld = false;
  ButtonBehavior(id, hitRect, &bHovered, &bHeld);
  if (WasPressedOn(id))
  {
    SetFocus(id);
    bFocused = true;
  }

  const float fBefore = ref_fValue;
  if (bHeld && w > 0.0f)
    ref_fValue = fMin + plUiMath::Clamp((m_Input.m_vMousePos.x - x) / w, 0.0f, 1.0f) * (fMax - fMin);

  // Arrows step by 1 % of the range, PageUp/PageDown by 10 %, Home/End jump to the ends.
  if (bFocused && IsKeyboardLayer())
  {
    const float fStep = (fMax - fMin) * 0.01f;
    if (KeyPressed(plUiKey::Left) || KeyPressed(plUiKey::Down))
      ref_fValue -= fStep;
    if (KeyPressed(plUiKey::Right) || KeyPressed(plUiKey::Up))
      ref_fValue += fStep;
    if (KeyPressed(plUiKey::PageDown))
      ref_fValue -= fStep * 10.0f;
    if (KeyPressed(plUiKey::PageUp))
      ref_fValue += fStep * 10.0f;
    if (KeyPressed(plUiKey::Home))
      ref_fValue = fMin;
    if (KeyPressed(plUiKey::End))
      ref_fValue = fMax;
    if (ref_fValue != fBefore)
      ref_fValue = plUiMath::Clamp(ref_fValue, plUiMath::Min(fMin, fMax), plUiMath::Max(fMin, fMax));
  }

  // A screen reader steps like the arrow keys, or sets the value outright.
  plUiAccessRequest request;
  if (TakeAccessRequest(id, plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue, request))
  {
    if (request.m_Action == plUiAccessAction::SetValue)
    {
      if (request.m_bHasNumber)
        ref_fValue = static_cast<float>(request.m_fValue);
      else if (const std::optional<double> fTyped = plUiString8::ParseDouble(request.m_sValue))
        ref_fValue = static_cast<float>(*fTyped);
    }
    else
    {
      const float fStep = (fMax - fMin) * 0.01f;
      ref_fValue += request.m_Action == plUiAccessAction::Increment ? fStep : -fStep;
    }
    ref_fValue = plUiMath::Clamp(ref_fValue, plUiMath::Min(fMin, fMax), plUiMath::Max(fMin, fMax));
  }

  const float fRange = plUiMath::Max(fMax - fMin, 0.0001f);
  const float t = plUiMath::Clamp((ref_fValue - fMin) / fRange, 0.0f, 1.0f);
  const bool bHot = bHeld || bHovered;

  plUiString sValue;
  if (!sUnit.empty())
    sValue = plUiString8::Format("{:.0f} {}", ref_fValue, sUnit);
  else
    sValue = plUiString8::Format("{:.0f}", ref_fValue);

  Access(id, plUiAccessRole::Slider, plUiRect(x, y, w, 44.0f))
    .Name(sLabel)
    .Value(sValue)
    .Range(ref_fValue, fMin, fMax, (fMax - fMin) * 0.01f)
    .Focusable()
    .Actions(plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue | plUiAccessAction::Focus);

  Label(plUiFontSlot::Body, plUiRect(x, y, w, 18.0f), sLabel, 13.0f, m_Theme.m_TextDim);
  Label(plUiFontSlot::Mono, plUiRect(x, y, w, 18.0f), sValue, 12.5f, bHot ? m_Theme.m_Text : m_Theme.m_TextDim, plUiTextHAlign::Right);

  m_pBuilder->AddRect(plUiRect(x, fTrackY - 1.5f, w, 3.0f), m_Theme.m_LineStrong, 1.5f);
  m_pBuilder->AddRect(plUiRect(x, fTrackY - 1.5f, w * t, 3.0f), m_Theme.m_Accent, 1.5f);

  const float fThumb = bHeld ? 16.0f : 14.0f;
  const plUiRect thumb(x + w * t - fThumb * 0.5f, fTrackY - fThumb * 0.5f, fThumb, fThumb);
  if (bHot)
    m_pBuilder->AddRect(plUiRect(thumb.x - 5.0f, thumb.y - 5.0f, fThumb + 10.0f, fThumb + 10.0f), plUiTheme::Fade(m_Theme.m_Accent, 0.22f), fThumb);
  m_pBuilder->AddShadow(thumb, m_Theme.m_Shadow, 5.0f, plUiVec2(0.0f, 2.0f), plUiVec4(fThumb * 0.5f));
  m_pBuilder->AddRect(thumb, m_Theme.m_Text, fThumb * 0.5f);
  m_pBuilder->AddRect(plUiRect(thumb.x + fThumb * 0.5f - 2.0f, thumb.y + fThumb * 0.5f - 2.0f, 4.0f, 4.0f), m_Theme.m_Field, 2.0f);
  if (bFocused)
    DrawFocusRing(thumb, plUiVec4(fThumb * 0.5f));

  return ref_fValue != fBefore;
}

namespace
{
  // Toggles, checkboxes and radios are 20 high, at the left of their rect and centred in its height.
  constexpr float kToggleRowHeight = 20.0f;

  plUiVec2 ToggleOrigin(const plUiRect& rect)
  {
    return plUiVec2(rect.x, rect.y + plUiMath::Max(0.0f, (rect.height - kToggleRowHeight) * 0.5f));
  }

  plUiRect ToggleRowAt(float x, float y) { return plUiRect(x, y, 0.0f, kToggleRowHeight); }
} // namespace

bool plUiContext::Toggle(float x, float y, plUiStringView sLabel, bool& ref_bValue)
{
  return Toggle(GetId(sLabel), ToggleRowAt(x, y), sLabel, ref_bValue);
}

bool plUiContext::Toggle(plUiId id, float x, float y, plUiStringView sLabel, bool& ref_bValue)
{
  return Toggle(id, ToggleRowAt(x, y), sLabel, ref_bValue);
}

bool plUiContext::Toggle(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool& ref_bValue, const plUiToggleOptions& options)
{
  const plUiVec2 vOrigin = ToggleOrigin(rect);
  const float x = vOrigin.x;
  const float y = vOrigin.y;
  const bool bDisabled = options.m_bDisabled;
  const float fLabelW = MeasureTextWidth(plUiFontSlot::Body, sLabel, 13.0f);
  const plUiRect hitRect(x, y, 34.0f + 10.0f + fLabelW, 20.0f);
  bool bHot = false;
  bool bFocused = false;
  const bool bFlipped = PressableBehavior(id, hitRect, bDisabled, &bHot, nullptr, &bFocused);
  if (bFlipped)
    ref_bValue = !ref_bValue;
  Access(id, plUiAccessRole::Switch, hitRect)
    .Name(sLabel)
    .Checked(ref_bValue)
    .Focusable(!bDisabled)
    .Disabled(bDisabled)
    .Actions(plUiAccessAction::Toggle | plUiAccessAction::Focus);

  const plUiRect track(x, y + 1.0f, 34.0f, 18.0f);
  const plUiColor8 trackFill = bDisabled ? m_Theme.m_Surface : (ref_bValue ? m_Theme.m_Accent : m_Theme.m_Raised);
  m_pBuilder->AddRect(track, trackFill, 9.0f);
  if (!ref_bValue || bDisabled)
    m_pBuilder->AddRectOutline(track, bDisabled ? m_Theme.m_Line : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), 1.0f, 9.0f);
  if (bFocused)
    DrawFocusRing(track, plUiVec4(9.0f));

  const float fKnobX = ref_bValue ? track.x + 18.0f : track.x + 4.0f;
  const plUiColor8 knob = bDisabled ? m_Theme.m_TextFaint : (ref_bValue ? m_Theme.m_OnAccent : m_Theme.m_TextDim);
  m_pBuilder->AddRect(plUiRect(fKnobX, track.y + 3.0f, 12.0f, 12.0f), knob, 6.0f);
  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim);
  Label(plUiFontSlot::Body, plUiRect(x + 44.0f, y, fLabelW + 4.0f, 20.0f), sLabel, 13.0f, ink);
  return bFlipped;
}

bool plUiContext::Segmented(const plUiRect& rect, plUiSpan<const char* const> labels, std::uint32_t& ref_uiIndex)
{
  return Segmented(GetId(AddressKey(&ref_uiIndex)), rect, labels, ref_uiIndex);
}

bool plUiContext::Segmented(plUiId id, const plUiRect& rect, plUiSpan<const char* const> labels, std::uint32_t& ref_uiIndex)
{
  if (labels.empty())
    return false;

  const std::uint32_t uiCount = labels.size();
  const float fCellW = rect.width / static_cast<float>(uiCount);
  const std::uint32_t uiBefore = ref_uiIndex;
  bool bFocused = FocusTabStop(id);

  m_pBuilder->AddRect(rect, m_Theme.m_Surface, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));

  // Left and Right step through the segments, wrapping; Home and End jump to the first and the last.
  if (bFocused && IsKeyboardLayer())
  {
    if (KeyPressed(plUiKey::Left))
      ref_uiIndex = (ref_uiIndex + uiCount - 1) % uiCount;
    if (KeyPressed(plUiKey::Right))
      ref_uiIndex = (ref_uiIndex + 1) % uiCount;
    if (KeyPressed(plUiKey::Home))
      ref_uiIndex = 0;
    if (KeyPressed(plUiKey::End))
      ref_uiIndex = uiCount - 1;
  }

  // Screen readers see a radio group; while it has the focus, the selected segment is reported as focused.
  plUiAccessBuilder group = Access(id, plUiAccessRole::RadioGroup, rect).Focusable().Actions(plUiAccessAction::Focus);
  const bool bGroupPushed = PushAccessParent(group);

  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const plUiRect cell(rect.x + i * fCellW, rect.y, fCellW, rect.height);
    const plUiId cellId = MakeSubId(id, labels[i]) ^ i;
    bool bHot = false;
    if (ButtonBehavior(cellId, cell, &bHot))
      ref_uiIndex = i;
    if (WasPressedOn(cellId))
    {
      SetFocus(id);
      bFocused = true;
    }

    Access(cellId, plUiAccessRole::RadioButton, cell).Name(labels[i]).Checked(i == ref_uiIndex).PosInSet(i + 1, uiCount).Actions(plUiAccessAction::Select);
    if (bFocused && i == ref_uiIndex)
      SetAccessFocus(cellId);

    const bool bSelected = i == ref_uiIndex;
    if (bSelected)
      m_pBuilder->AddRect(plUiRect(cell.x + 3.0f, cell.y + 3.0f, cell.width - 6.0f, cell.height - 6.0f), m_Theme.m_Accent, plUiTheme::Slant(6.0f));

    const plUiColor8 ink = bSelected ? m_Theme.m_OnAccent : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim);
    Label(bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body, cell, labels[i], 12.5f, ink, plUiTextHAlign::Center);
  }
  PopAccessParent(bGroupPushed);

  if (bFocused)
    DrawFocusRing(rect, plUiTheme::Slant(8.0f));
  return ref_uiIndex != uiBefore;
}

bool plUiContext::Checkbox(float x, float y, plUiStringView sLabel, bool& ref_bChecked, bool bDisabled)
{
  return Checkbox(GetId(sLabel), ToggleRowAt(x, y), sLabel, ref_bChecked, {.m_bDisabled = bDisabled});
}

bool plUiContext::Checkbox(plUiId id, float x, float y, plUiStringView sLabel, bool& ref_bChecked, bool bDisabled)
{
  return Checkbox(id, ToggleRowAt(x, y), sLabel, ref_bChecked, {.m_bDisabled = bDisabled});
}

bool plUiContext::Checkbox(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool& ref_bChecked, const plUiToggleOptions& options)
{
  const plUiVec2 vOrigin = ToggleOrigin(rect);
  const float x = vOrigin.x;
  const float y = vOrigin.y;
  const bool bDisabled = options.m_bDisabled;
  const float fLabelW = MeasureTextWidth(plUiFontSlot::Body, sLabel, 13.0f);
  const plUiRect hitRect(x, y, 18.0f + 10.0f + fLabelW, 20.0f);
  bool bHot = false;
  bool bFocused = false;
  const bool bToggled = PressableBehavior(id, hitRect, bDisabled, &bHot, nullptr, &bFocused);
  if (bToggled)
    ref_bChecked = !ref_bChecked;
  Access(id, plUiAccessRole::CheckBox, hitRect)
    .Name(sLabel)
    .Checked(ref_bChecked)
    .Focusable(!bDisabled)
    .Disabled(bDisabled)
    .Actions(plUiAccessAction::Toggle | plUiAccessAction::Focus);

  const plUiRect box(x, y + 1.0f, 18.0f, 18.0f);
  const plUiColor8 fill = bDisabled ? m_Theme.m_Surface : (ref_bChecked ? m_Theme.m_Accent : m_Theme.m_Raised);
  m_pBuilder->AddRect(box, fill, plUiTheme::Slant(5.0f));
  if (!ref_bChecked || bDisabled)
    m_pBuilder->AddRectOutline(box, bDisabled ? m_Theme.m_Line : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), 1.0f, plUiTheme::Slant(5.0f));
  if (ref_bChecked)
    m_pBuilder->AddPath(plUiIcons::kCheck, plUiRect(box.x + 3.5f, box.y + 3.5f, 11.0f, 11.0f), bDisabled ? m_Theme.m_TextFaint : m_Theme.m_OnAccent);
  if (bFocused)
    DrawFocusRing(box, plUiTheme::Slant(5.0f));

  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim);
  Label(plUiFontSlot::Body, plUiRect(x + 28.0f, y, fLabelW + 6.0f, 20.0f), sLabel, 13.0f, ink);
  return bToggled;
}

bool plUiContext::Radio(float x, float y, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected)
{
  return Radio(GetId(sLabel), ToggleRowAt(x, y), sLabel, uiOption, ref_uiSelected);
}

bool plUiContext::Radio(plUiId id, float x, float y, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected)
{
  return Radio(id, ToggleRowAt(x, y), sLabel, uiOption, ref_uiSelected);
}

bool plUiContext::Radio(plUiId id, const plUiRect& rect, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected, const plUiToggleOptions& options)
{
  const plUiVec2 vOrigin = ToggleOrigin(rect);
  const float x = vOrigin.x;
  const float y = vOrigin.y;
  const bool bDisabled = options.m_bDisabled;
  const std::uint64_t uiGroup = AddressKey(&ref_uiSelected);
  RadioEntry& entry = m_Radios.emplace_back();
  entry.m_uiGroup = uiGroup;
  entry.m_uiOption = uiOption;
  entry.m_Id = id;
  entry.m_bDisabled = bDisabled;

  const float fLabelW = MeasureTextWidth(plUiFontSlot::Body, sLabel, 13.0f);
  const plUiRect hitRect(x, y, 18.0f + 10.0f + fLabelW, 20.0f);
  bool bHot = false;
  bool bFocused = false;
  const std::uint32_t uiBefore = ref_uiSelected;
  if (PressableBehavior(id, hitRect, bDisabled, &bHot, nullptr, &bFocused))
    ref_uiSelected = uiOption;

  // The arrow keys move the selection and the focus to the previous or next radio of the group, as drawn last frame.
  if (bFocused && IsKeyboardLayer())
  {
    const std::int32_t iDir = (KeyPressed(plUiKey::Down) || KeyPressed(plUiKey::Right)) ? 1 : ((KeyPressed(plUiKey::Up) || KeyPressed(plUiKey::Left)) ? -1 : 0);
    if (iDir != 0)
    {
      plUiSmallArray<const RadioEntry*, 16> group;
      std::int32_t iSelf = -1;
      for (const RadioEntry& e : m_PrevRadios)
      {
        if (e.m_uiGroup != uiGroup || (e.m_bDisabled && e.m_Id != id))
          continue;
        if (e.m_Id == id)
          iSelf = static_cast<std::int32_t>(group.size());
        group.push_back(&e);
      }

      if (iSelf >= 0 && group.size() > 1)
      {
        const std::int32_t n = static_cast<std::int32_t>(group.size());
        const RadioEntry* pNext = group[((iSelf + iDir) % n + n) % n];
        ref_uiSelected = pNext->m_uiOption;
        SetFocus(pNext->m_Id);

        // The radio that receives the focus later this frame must not step again.
        for (plUiKey key : {plUiKey::Up, plUiKey::Down, plUiKey::Left, plUiKey::Right})
          ConsumeKey(key);
      }
    }
  }

  const bool bSelected = ref_uiSelected == uiOption;
  Access(id, plUiAccessRole::RadioButton, hitRect)
    .Name(sLabel)
    .Checked(bSelected)
    .Focusable(!bDisabled)
    .Disabled(bDisabled)
    .Actions(plUiAccessAction::Select | plUiAccessAction::Focus);

  const plUiRect ring(x, y + 1.0f, 18.0f, 18.0f);
  m_pBuilder->AddRect(ring, bDisabled ? m_Theme.m_Surface : m_Theme.m_Raised, 9.0f);
  const plUiColor8 ringInk = bDisabled ? m_Theme.m_Line : (bSelected ? m_Theme.m_AccentInk : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong));
  m_pBuilder->AddRectOutline(ring, ringInk, bSelected && !bDisabled ? 1.75f : 1.0f, 9.0f);
  if (bSelected)
    m_pBuilder->AddRect(plUiRect(ring.x + 5.0f, ring.y + 5.0f, 8.0f, 8.0f), bDisabled ? m_Theme.m_TextFaint : m_Theme.m_Accent, 4.0f);
  if (bFocused && HasFocus(id))
    DrawFocusRing(ring, plUiVec4(9.0f));

  const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : ((bSelected || bHot) ? m_Theme.m_Text : m_Theme.m_TextDim);
  Label(plUiFontSlot::Body, plUiRect(x + 28.0f, y, fLabelW + 6.0f, 20.0f), sLabel, 13.0f, ink);
  return ref_uiSelected != uiBefore;
}

bool plUiContext::TextInput(std::uint32_t uiInputId, const plUiRect& rect, plUiString& ref_sText, plUiStringView sPlaceholder, bool bSearch, std::uint32_t uiMaxLength)
{
  const bool bHot = IsHot(rect);
  FocusTabStop(uiInputId);
  if (bHot)
    SetCursor(plUiCursor::IBeam);

  // A click inside focuses the field and a click anywhere else unfocuses it, unless the click lands on a higher layer.
  if (m_Input.WasButtonPressed(plUiMouseButton::Left) && m_iCurrentLayer == GetTopLayer())
  {
    if (Hit(rect, m_Input.m_vMousePos) && IsMouseInHitClip())
      m_uiFocusedInputId = uiInputId;
    else if (m_uiFocusedInputId == uiInputId)
      m_uiFocusedInputId = 0;
  }

  bool bChanged = false;
  if (m_uiFocusedInputId == uiInputId)
  {
    MarkTextInput(uiInputId);

    if (m_Input.WasKeyPressed(plUiKey::Enter))
      m_uiFocusedInputId = 0;

    if (m_Input.WasKeyPressed(plUiKey::Backspace) && !ref_sText.empty())
    {
      plUiUtf8::PopBack(ref_sText);
      bChanged = true;
    }

    // Printable ASCII only, so the byte count is also the character count.
    for (std::uint32_t cp : m_Input.m_TypedChars)
    {
      if (cp >= 32 && cp <= 126 && ref_sText.size() < uiMaxLength)
      {
        char buf[2] = {static_cast<char>(cp), '\0'};
        ref_sText.append(buf);
        bChanged = true;
      }
    }
  }

  // A screen reader's SetValue replaces the text, kept to the length limit.
  plUiAccessRequest request;
  if (TakeAccessRequest(uiInputId, plUiAccessAction::SetValue, request))
  {
    ref_sText = request.m_sValue;
    if (static_cast<std::uint32_t>(plUiUtf8::CountCharacters(ref_sText)) > uiMaxLength)
      plUiUtf8::PopBack(ref_sText, plUiUtf8::CountCharacters(ref_sText) - uiMaxLength);
    bChanged = true;
  }

  const bool bFocused = (m_uiFocusedInputId == uiInputId);
  {
    // The caret is always at the end of this simple field.
    const std::int32_t iEnd = static_cast<std::int32_t>(ref_sText.size());
    Access(uiInputId, plUiAccessRole::TextField, rect)
      .Name(sPlaceholder)
      .Text(ref_sText, iEnd, iEnd, iEnd)
      .Focusable()
      .Actions(plUiAccessAction::SetValue | plUiAccessAction::Focus);
  }

  m_pBuilder->AddRect(rect, bFocused ? m_Theme.m_Raised : m_Theme.m_Surface, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, bFocused ? m_Theme.m_AccentInk : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), bFocused ? 1.5f : 1.0f, plUiTheme::Slant(8.0f));

  float fTextX = rect.x + 12.0f;
  float fTextW = rect.width - 24.0f;
  if (bSearch)
  {
    m_pBuilder->AddPath(plUiIcons::kSearch, plUiRect(rect.x + 11.0f, rect.y + rect.height * 0.5f - 6.5f, 13.0f, 13.0f), bFocused ? m_Theme.m_AccentInk : m_Theme.m_TextFaint);
    fTextX += 20.0f;
    fTextW -= 20.0f;
  }

  // The text is clipped short of the clear button when one is shown.
  const bool bEmpty = ref_sText.empty();
  m_pBuilder->PushClip(plUiRect(fTextX - 2.0f, rect.y + 2.0f, fTextW - (bSearch && !bEmpty ? 20.0f : 0.0f), rect.height - 4.0f));
  Label(plUiFontSlot::Body, plUiRect(fTextX, rect.y, fTextW, rect.height), bEmpty ? sPlaceholder : plUiStringView(ref_sText), 13.0f, bEmpty ? m_Theme.m_TextFaint : m_Theme.m_Text);

  // The caret blinks at 1 Hz: visible for the first half of every second. With reduced motion it stays on.
  if (bFocused && (m_Theme.m_bReducedMotion || (static_cast<std::uint32_t>(m_fTime * 2.0f) & 1u) == 0u))
  {
    const float fCaretX = fTextX + (bEmpty ? 0.0f : MeasureTextWidth(plUiFontSlot::Body, ref_sText, 13.0f)) + 1.0f;
    m_pBuilder->AddRect(plUiRect(fCaretX, rect.y + 8.0f, 1.5f, rect.height - 16.0f), m_Theme.m_AccentInk);
  }
  m_pBuilder->PopClip();

  // Printable ASCII only, so the IME stays off for this field.
  if (bFocused)
  {
    const float fCaretX = fTextX + (bEmpty ? 0.0f : MeasureTextWidth(plUiFontSlot::Body, ref_sText, 13.0f)) + 1.0f;
    SetTextInputCaret(uiInputId, plUiRect(fCaretX, rect.y + 8.0f, 1.5f, rect.height - 16.0f), false);
  }

  if (bSearch && !bEmpty)
  {
    const plUiRect clearBtn(rect.x + rect.width - 28.0f, rect.y + 6.0f, 22.0f, rect.height - 12.0f);
    const bool bClearHot = IsHot(clearBtn);
    if (bClearHot)
      SetCursor(plUiCursor::Arrow);
    if (WasClicked(clearBtn))
    {
      ref_sText.clear();
      bChanged = true;
    }
    m_pBuilder->AddPath(plUiIcons::kClose, plUiRect(clearBtn.x + 6.5f, clearBtn.y + clearBtn.height * 0.5f - 4.5f, 9.0f, 9.0f), bClearHot ? m_Theme.m_Text : m_Theme.m_TextFaint);
  }

  return bChanged;
}

bool plUiContext::NumericStepper(const plUiRect& rect, std::int32_t& ref_iValue, std::int32_t iMin, std::int32_t iMax, std::int32_t iStep, plUiStringView sUnit)
{
  return NumericStepper(GetId(AddressKey(&ref_iValue)), rect, ref_iValue, iMin, iMax, iStep, sUnit);
}

bool plUiContext::NumericStepper(plUiId id, const plUiRect& rect, std::int32_t& ref_iValue, std::int32_t iMin, std::int32_t iMax, std::int32_t iStep, plUiStringView sUnit)
{
  constexpr float fBtnW = 34.0f;
  const plUiRect minusRect(rect.x, rect.y, fBtnW, rect.height);
  const plUiRect plusRect(rect.x + rect.width - fBtnW, rect.y, fBtnW, rect.height);
  const plUiId minusId = MakeSubId(id, "-");
  const plUiId plusId = MakeSubId(id, "+");

  bool bFocused = FocusTabStop(id);
  bool bMinusHot = false;
  bool bPlusHot = false;
  const bool bMinus = ButtonBehavior(minusId, minusRect, &bMinusHot);
  const bool bPlus = ButtonBehavior(plusId, plusRect, &bPlusHot);
  if (WasPressedOn(minusId) || WasPressedOn(plusId))
  {
    SetFocus(id);
    bFocused = true;
  }

  const std::int32_t iBefore = ref_iValue;
  if (bMinus)
    ref_iValue = plUiMath::Max(iMin, ref_iValue - iStep);
  if (bPlus)
    ref_iValue = plUiMath::Min(iMax, ref_iValue + iStep);

  if (bFocused && IsKeyboardLayer())
  {
    if (KeyPressed(plUiKey::Down) || KeyPressed(plUiKey::Left))
      ref_iValue = plUiMath::Max(iMin, ref_iValue - iStep);
    if (KeyPressed(plUiKey::Up) || KeyPressed(plUiKey::Right))
      ref_iValue = plUiMath::Min(iMax, ref_iValue + iStep);
    if (KeyPressed(plUiKey::Home))
      ref_iValue = iMin;
    if (KeyPressed(plUiKey::End))
      ref_iValue = iMax;
  }

  plUiAccessRequest request;
  if (TakeAccessRequest(id, plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue, request))
  {
    if (request.m_Action == plUiAccessAction::Increment)
      ref_iValue = plUiMath::Min(iMax, ref_iValue + iStep);
    else if (request.m_Action == plUiAccessAction::Decrement)
      ref_iValue = plUiMath::Max(iMin, ref_iValue - iStep);
    else
    {
      std::int32_t iTyped = ref_iValue;
      if (request.m_bHasNumber)
        iTyped = static_cast<std::int32_t>(plUiMath::Round(request.m_fValue));
      else
      {
        if (const std::optional<std::int64_t> iParsed = plUiString8::ParseInt(request.m_sValue))
          iTyped = static_cast<std::int32_t>(plUiMath::Clamp<std::int64_t>(*iParsed, iMin, iMax));
      }
      ref_iValue = plUiMath::Clamp(iTyped, iMin, iMax);
    }
  }

  m_pBuilder->AddRect(rect, m_Theme.m_Surface, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
  if (bFocused)
    DrawFocusRing(rect, plUiTheme::Slant(8.0f));

  if (bMinusHot)
    m_pBuilder->AddRect(plUiRect(minusRect.x + 2.0f, minusRect.y + 2.0f, minusRect.width - 3.0f, minusRect.height - 4.0f), m_Theme.m_Raised, 4.0f);
  if (bPlusHot)
    m_pBuilder->AddRect(plUiRect(plusRect.x + 1.0f, plusRect.y + 2.0f, plusRect.width - 3.0f, plusRect.height - 4.0f), m_Theme.m_Raised, 4.0f);

  VLine(rect.x + fBtnW, rect.y + 6.0f, rect.height - 12.0f, m_Theme.m_Line);
  VLine(rect.x + rect.width - fBtnW, rect.y + 6.0f, rect.height - 12.0f, m_Theme.m_Line);

  Label(plUiFontSlot::SemiBold, minusRect, "-", 16.0f, bMinusHot ? m_Theme.m_Text : m_Theme.m_TextDim, plUiTextHAlign::Center);
  Label(plUiFontSlot::SemiBold, plusRect, "+", 16.0f, bPlusHot ? m_Theme.m_Text : m_Theme.m_TextDim, plUiTextHAlign::Center);

  plUiString sVal;
  if (!sUnit.empty())
    sVal = plUiString8::Format("{} {}", ref_iValue, sUnit);
  else
    sVal = plUiString8::Format("{}", ref_iValue);
  Access(id, plUiAccessRole::SpinButton, rect)
    .Value(sVal)
    .Range(ref_iValue, iMin, iMax, iStep)
    .Focusable()
    .Actions(plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue | plUiAccessAction::Focus);
  Label(plUiFontSlot::Mono, plUiRect(rect.x + fBtnW, rect.y, rect.width - fBtnW * 2.0f, rect.height), sVal, 13.0f, m_Theme.m_Text, plUiTextHAlign::Center);
  return ref_iValue != iBefore;
}

bool plUiContext::Dropdown(const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected, bool& ref_bOpen)
{
  const plUiId id = GetId(AddressKey(&ref_uiSelected));
  const plUiId popupId = MakeSubId(id, "##list");
  if (ref_bOpen && !IsPopupOpen(popupId) && !WasPopupClosedThisFrame(popupId))
  {
    OpenPopup(popupId);
    m_uiDropdownPopup = 0;
  }
  else if (!ref_bOpen && IsPopupOpen(popupId))
  {
    // The app closed it.
    ClosePopup(popupId);
  }

  Dropdown(id, rect, items, ref_uiSelected);
  ref_bOpen = IsPopupOpen(popupId);
  return ref_bOpen;
}

bool plUiContext::Dropdown(plUiId id, const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected)
{
  const plUiId popupId = MakeSubId(id, "##list");
  const std::uint32_t uiCount = items.size();
  const std::uint32_t uiBefore = ref_uiSelected;

  bool bHot = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(id, rect, false, &bHot, nullptr, &bFocused, false);

  bool bOpen = IsPopupOpen(popupId);
  bool bOpenNow = false;
  if (bClicked)
  {
    if (bOpen)
      ClosePopup(popupId);
    else
      bOpenNow = true;
  }

  // Keys on the focused, closed trigger.
  if (!bOpen && bFocused && IsKeyboardLayer() && uiCount > 0)
  {
    if (KeyPressed(plUiKey::Space, false) || KeyPressed(plUiKey::Enter, false) || KeyPressed(plUiKey::F4, false) || m_Input.WasShortcutPressed(plUiKey::Down, plUiModifiers::Alt()))
    {
      // The opening key must not also pick an item in the list drawn below.
      bOpenNow = true;
      for (plUiKey key : {plUiKey::Space, plUiKey::Enter, plUiKey::F4, plUiKey::Down})
        ConsumeKey(key);
    }
    else
    {
      if (KeyPressed(plUiKey::Down))
        ref_uiSelected = ref_uiSelected + 1 < uiCount ? ref_uiSelected + 1 : uiCount - 1;
      if (KeyPressed(plUiKey::Up))
        ref_uiSelected = (ref_uiSelected > 0 && ref_uiSelected < uiCount) ? ref_uiSelected - 1 : 0;
    }
  }

  if (bOpenNow && uiCount > 0)
  {
    OpenPopup(popupId);
    m_uiDropdownPopup = 0;
  }
  bOpen = IsPopupOpen(popupId);

  m_pBuilder->AddRect(rect, m_Theme.m_Raised, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, bOpen ? m_Theme.m_AccentInk : (bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), bOpen ? 1.5f : 1.0f, plUiTheme::Slant(8.0f));
  if (bFocused && !bOpen)
    DrawFocusRing(rect, plUiTheme::Slant(8.0f));

  const char* szLabel = (uiCount > 0 && ref_uiSelected < uiCount) ? items[ref_uiSelected] : "";
  Label(plUiFontSlot::Body, plUiRect(rect.x + 12.0f, rect.y, rect.width - 36.0f, rect.height), szLabel, 13.0f, m_Theme.m_Text);
  m_pBuilder->AddPath(plUiIcons::kChevronDown, plUiRect(rect.x + rect.width - 24.0f, rect.y + rect.height * 0.5f - 5.5f, 11.0f, 11.0f), bOpen ? m_Theme.m_AccentInk : m_Theme.m_TextDim);

  plUiAccessBuilder combo = Access(id, plUiAccessRole::ComboBox, rect)
                              .Value(szLabel)
                              .Expanded(bOpen)
                              .State(plUiAccessState::HasPopup)
                              .Focusable()
                              .Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse | plUiAccessAction::Focus);

  if (!bOpen || uiCount == 0)
    return ref_uiSelected != uiBefore;

  // The list: one row per item, scrolling beyond the maximum height.
  const float fItemH = m_Theme.m_fPopupItemHeight;
  const float fPad = m_Theme.m_fPopupPadding;
  const float fContentH = uiCount * fItemH;
  const float fListH = plUiMath::Min(fContentH, plUiMath::Max(fItemH, m_Theme.m_fDropdownMaxHeight - fPad * 2.0f));
  const float fMaxScroll = fContentH - fListH;

  if (m_uiDropdownPopup != popupId)
  {
    m_uiDropdownPopup = popupId;
    m_iDropdownHighlight = ref_uiSelected < uiCount ? static_cast<std::int32_t>(ref_uiSelected) : 0;
    m_fDropdownScroll = 0.0f;
    ScrollToMakeVisible(m_fDropdownScroll, fListH, m_iDropdownHighlight * fItemH, fItemH);
  }

  // The list box node below stands for the popup.
  SetNextPopupAccess(plUiAccessRole::None);
  if (!BeginPopupAnchored(popupId, rect, plUiVec2(rect.width, fListH + fPad * 2.0f), plUiPopupPlacement::Below))
    return ref_uiSelected != uiBefore;

  const plUiRect popup = GetPopupRect();
  const plUiRect list(popup.x + fPad, popup.y + fPad, popup.width - fPad * 2.0f, fListH);
  const std::int32_t n = static_cast<std::int32_t>(uiCount);
  bool bChoose = false;

  if (IsKeyboardLayer())
  {
    std::int32_t& hl = m_iDropdownHighlight;
    const std::int32_t iPage = plUiMath::Max(1, static_cast<std::int32_t>(fListH / fItemH) - 1);
    const std::int32_t iBefore = hl;
    if (KeyPressed(plUiKey::Down))
      hl = plUiMath::Min(n - 1, hl + 1);
    if (KeyPressed(plUiKey::Up))
      hl = plUiMath::Max(0, hl - 1);
    if (KeyPressed(plUiKey::PageDown))
      hl = plUiMath::Min(n - 1, hl + iPage);
    if (KeyPressed(plUiKey::PageUp))
      hl = plUiMath::Max(0, hl - iPage);
    if (KeyPressed(plUiKey::Home))
      hl = 0;
    if (KeyPressed(plUiKey::End))
      hl = n - 1;

    // A typed letter jumps to the next item that starts with it, wrapping around. ASCII letters match either case.
    auto lowerAscii = [](char32_t c) { return c < 0x80 ? static_cast<char32_t>(plUiString8::ToLowerAscii(static_cast<char>(c))) : c; };
    for (std::uint32_t cp : m_Input.m_TypedChars)
    {
      const char32_t uiLower = lowerAscii(static_cast<char32_t>(cp));
      for (std::int32_t k = 1; k <= n; ++k)
      {
        const std::int32_t i = (hl + k) % n;
        const char* szItem = items[i];
        if (szItem == nullptr || szItem[0] == '\0')
          continue;
        std::size_t uiOffset = 0;
        if (lowerAscii(plUiUtf8::DecodeNext(plUiStringView(szItem), uiOffset)) == uiLower)
        {
          hl = i;
          break;
        }
      }
    }

    if (hl != iBefore)
      ScrollToMakeVisible(m_fDropdownScroll, fListH, hl * fItemH, fItemH);

    if (KeyPressed(plUiKey::Enter, false) || KeyPressed(plUiKey::Space, false))
      bChoose = true;
  }

  if (Hit(list, m_Input.m_vMousePos) && IsCurrentLayerHovered() && m_Input.m_vWheel.y != 0.0f)
    m_fDropdownScroll -= m_Input.m_vWheel.y;
  m_fDropdownScroll = plUiMath::Clamp(m_fDropdownScroll, 0.0f, plUiMath::Max(0.0f, fMaxScroll));

  // The open list belongs to the combo box; its highlighted item has the screen reader's focus.
  const bool bComboPushed = PushAccessParent(combo);
  const bool bListPushed = PushAccessParent(Access(popupId, plUiAccessRole::ListBox, list).Owner(id).RowCount(n));

  m_pBuilder->PushClip(list);
  PushHitClip(list);
  const std::int32_t iFirst = static_cast<std::int32_t>(m_fDropdownScroll / fItemH);
  for (std::int32_t i = iFirst; i < n; ++i)
  {
    const plUiRect item(list.x, list.y + i * fItemH - m_fDropdownScroll, fMaxScroll > 0.0f ? list.width - 8.0f : list.width, fItemH);
    if (item.y >= list.y + list.height)
      break;

    bool bItemHot = false;
    const plUiId itemId = MakeSubId(popupId, items[i]) ^ static_cast<std::uint32_t>(i);
    if (ButtonBehavior(itemId, item, &bItemHot))
    {
      m_iDropdownHighlight = i;
      bChoose = true;
    }
    if (bItemHot && m_bMouseMoved)
      m_iDropdownHighlight = i;

    const bool bSel = static_cast<std::uint32_t>(i) == ref_uiSelected;
    Access(itemId, plUiAccessRole::ListItem, item).Name(items[i]).Selected(bSel).PosInSet(i + 1, n).Actions(plUiAccessAction::Select);
    if (i == m_iDropdownHighlight)
      SetAccessFocus(itemId);

    if (i == m_iDropdownHighlight)
      m_pBuilder->AddRect(item, bSel ? plUiTheme::Mix(m_Theme.m_Raised, m_Theme.m_Accent, m_Theme.m_bLight ? 0.22f : 0.32f) : m_Theme.m_Surface, plUiTheme::Slant(5.0f));
    else if (bSel)
      m_pBuilder->AddRect(item, plUiTheme::Mix(m_Theme.m_Raised, m_Theme.m_Accent, m_Theme.m_bLight ? 0.16f : 0.24f), plUiTheme::Slant(5.0f));

    Label(bSel ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(item.x + 10.0f, item.y, item.width - 20.0f, item.height), items[i], 12.5f,
      (bSel || i == m_iDropdownHighlight) ? m_Theme.m_Text : m_Theme.m_TextDim);
  }
  PopHitClip();
  m_pBuilder->PopClip();
  PopAccessParent(bListPushed);
  PopAccessParent(bComboPushed);

  if (fMaxScroll > 0.0f)
  {
    const float fThumbH = plUiMath::Max(m_Theme.m_fScrollbarMinThumb, fListH * (fListH / fContentH));
    const float fThumbY = list.y + (m_fDropdownScroll / fMaxScroll) * (fListH - fThumbH);
    m_pBuilder->AddRect(plUiRect(list.x + list.width - 4.0f, fThumbY, 3.0f, fThumbH), m_Theme.m_LineStrong, 1.5f);
  }

  if (bChoose && m_iDropdownHighlight >= 0 && m_iDropdownHighlight < n)
  {
    ref_uiSelected = static_cast<std::uint32_t>(m_iDropdownHighlight);
    ClosePopup(popupId);
  }

  EndPopup();
  return ref_uiSelected != uiBefore;
}

bool plUiContext::IconButton(plUiId id, const plUiRect& rect, const char* szIconPath, plUiStringView sTooltip, bool bToggled, bool bDisabled)
{
  plUiButtonOptions options;
  options.m_szIconPath = szIconPath;
  options.m_sTooltip = sTooltip;
  options.m_bToggled = bToggled;
  options.m_bDisabled = bDisabled;
  return IconButton(id, rect, options);
}

bool plUiContext::IconButton(plUiId id, const plUiRect& rect, const plUiButtonOptions& options)
{
  const char* szIconPath = options.m_szIconPath;
  const plUiStringView sTooltip = options.m_sTooltip;
  const bool bToggled = options.m_bToggled;
  const bool bDisabled = options.m_bDisabled;
  bool bHot = false;
  bool bHeld = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(id, rect, bDisabled, &bHot, &bHeld, &bFocused);
  AccessPressable(id, plUiAccessRole::Button, rect, sTooltip, bDisabled).State(plUiAccessState::Pressed, bToggled);

  // Toggled buttons stay latched with a raised fill and a strong outline; others only show a fill while hovered.
  const plUiVec4 vRadii = plUiTheme::Slant(5.0f);
  if (!bDisabled && bHeld)
    m_pBuilder->AddRect(rect, m_Theme.m_Surface, vRadii);
  else if (bToggled || (!bDisabled && bHot))
    m_pBuilder->AddRect(rect, m_Theme.m_Raised, vRadii);

  if (bToggled)
    m_pBuilder->AddRectOutline(rect, bHot ? m_Theme.m_TextFaint : m_Theme.m_LineStrong, 1.0f, vRadii);
  else if (!bDisabled && (bHot || bHeld))
    m_pBuilder->AddRectOutline(rect, m_Theme.m_Line, 1.0f, vRadii);

  if (bFocused)
    DrawFocusRing(rect, vRadii);

  if (szIconPath != nullptr)
  {
    const float fIcon = plUiMath::Min(rect.width, rect.height) >= 28.0f ? 14.0f : 12.0f;
    const plUiColor8 ink = bDisabled ? m_Theme.m_TextFaint : (bToggled ? m_Theme.m_AccentInk : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim));
    m_pBuilder->AddPath(szIconPath, plUiRect(rect.x + (rect.width - fIcon) * 0.5f, rect.y + (rect.height - fIcon) * 0.5f, fIcon, fIcon), ink);
  }

  if (!bDisabled)
    Tooltip(id, sTooltip);
  return bClicked;
}

bool plUiContext::Link(const plUiRect& rect, plUiStringView sText)
{
  return Link(GetId(sText), rect, sText);
}

bool plUiContext::Link(plUiId id, const plUiRect& rect, plUiStringView sText)
{
  bool bHot = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(id, rect, false, &bHot, nullptr, &bFocused);
  if (bHot)
    SetCursor(plUiCursor::Hand);
  AccessPressable(id, plUiAccessRole::Link, rect, sText, false);

  const float fSize = m_Theme.m_fFontSize;
  Label(plUiFontSlot::Body, rect, sText, fSize, m_Theme.m_AccentInk);
  if (bHot)
  {
    const float fW = plUiMath::Min(rect.width, MeasureTextWidth(plUiFontSlot::Body, sText, fSize));
    HLine(rect.x, plUiMath::Floor(rect.y + rect.height * 0.5f + fSize * 0.5f + 1.0f), fW, m_Theme.m_AccentInk);
  }
  if (bFocused)
    DrawFocusRing(rect, plUiVec4(3.0f));
  return bClicked;
}

void plUiContext::ProgressBar(const plUiRect& rect, float fFraction, bool bIndeterminate)
{
  const float fRadius = rect.height * 0.5f;
  {
    plUiAccessBuilder b = Access(GetId("##progress"), plUiAccessRole::ProgressBar, rect);
    if (bIndeterminate)
      b.State(plUiAccessState::Busy);
    else if (b.IsActive())
    {
      const float fClamped = plUiMath::Clamp(fFraction, 0.0f, 1.0f);
      plUiString sPercent;
      sPercent = plUiString8::Format("{:.0f} %", fClamped * 100.0f);
      b.Range(fClamped, 0.0, 1.0).Value(sPercent);
    }
  }
  m_pBuilder->AddRect(rect, m_Theme.m_Surface, fRadius);
  m_pBuilder->AddRectOutline(rect, m_Theme.m_Line, 1.0f, fRadius);

  if (bIndeterminate)
  {
    // A 30 % wide segment sweeps from fully off the left edge to fully off the right edge every 1 / 0.65 s. With
    // reduced motion it rests in the middle.
    const float fPhase = m_Theme.m_bReducedMotion ? 0.5f : m_fTime * 0.65f - plUiMath::Floor(m_fTime * 0.65f);
    const float fSegW = rect.width * 0.30f;
    const float fSegX = rect.x - fSegW + fPhase * (rect.width + fSegW);
    m_pBuilder->PushClip(rect);
    m_pBuilder->AddRect(plUiRect(fSegX, rect.y, fSegW, rect.height), m_Theme.m_Accent, fRadius);
    m_pBuilder->PopClip();
  }
  else
  {
    const float fW = rect.width * plUiMath::Clamp(fFraction, 0.0f, 1.0f);
    if (fW > 0.5f)
      m_pBuilder->AddRect(plUiRect(rect.x, rect.y, fW, rect.height), m_Theme.m_Accent, fRadius);
  }
}
