// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiWidgets/UiToast.h>

namespace
{
  constexpr float kToastFontSize = 13.0f;
  constexpr float kToastTextX = 40.0f;     ///< from the toast's left edge
  constexpr float kToastCloseWidth = 34.0f; ///< the close button and its margin at the right
  constexpr float kToastPaddingY = 13.0f;
  constexpr float kToastMinHeight = 46.0f;

  float ActionWidth(const plUiContext& ui, plUiStringView sAction)
  {
    return sAction.empty() ? 0.0f : ui.MeasureTextWidth(plUiFontSlot::Body, sAction, kToastFontSize) + 12.0f;
  }

  plUiStringView KindIcon(plUiToastKind kind)
  {
    switch (kind)
    {
      case plUiToastKind::Success: return plUiIcons::kSuccess;
      case plUiToastKind::Warning: return plUiIcons::kWarning;
      case plUiToastKind::Error: return plUiIcons::kError;
      default: return plUiIcons::kInfo;
    }
  }

  plUiColor8 KindColor(const plUiTheme& theme, plUiToastKind kind)
  {
    switch (kind)
    {
      case plUiToastKind::Success: return theme.m_Success;
      case plUiToastKind::Warning: return theme.m_Warning;
      case plUiToastKind::Error: return theme.m_Error;
      default: return theme.m_AccentInk;
    }
  }
} // namespace

std::uint32_t plUiToastStack::Show(const plUiToastDesc& desc)
{
  plUiToast& toast = m_Toasts.emplace_back();
  toast.m_uiId = m_uiNextId++;
  toast.m_Kind = desc.m_Kind;
  toast.m_sText = desc.m_sText;
  toast.m_sAction = desc.m_sAction;
  toast.m_OnAction = desc.m_OnAction;
  toast.m_fDuration = desc.m_fDuration;

  while (m_uiMaxCount > 0 && m_Toasts.size() > m_uiMaxCount)
    m_Toasts.pop_front();

  return toast.m_uiId;
}

std::uint32_t plUiToastStack::Show(plUiStringView sText, plUiToastKind kind)
{
  plUiToastDesc desc;
  desc.m_sText = sText;
  desc.m_Kind = kind;
  return Show(desc);
}

bool plUiToastStack::Dismiss(std::uint32_t uiId)
{
  for (std::uint32_t i = 0; i < m_Toasts.size(); ++i)
  {
    if (m_Toasts[i].m_uiId == uiId)
    {
      m_Toasts.erase(m_Toasts.begin() + i);
      return true;
    }
  }
  return false;
}

float plUiToastStack::MeasureToastHeight(const plUiContext& ui, plUiStringView sText, plUiStringView sAction) const
{
  const float fTextWidth = m_fWidth - kToastTextX - kToastCloseWidth - ActionWidth(ui, sAction);
  const float fTextHeight = ui.MeasureTextHeight(plUiFontSlot::Body, sText, kToastFontSize, plUiMath::Max(fTextWidth, 1.0f));
  return plUiMath::Ceil(plUiMath::Max(kToastMinHeight, fTextHeight + kToastPaddingY * 2.0f));
}

std::uint32_t plUiToastStack::Draw(plUiContext& ref_ui, const plUiRect& area)
{
  const float fNow = ref_ui.GetTime();
  const float fDelta = m_fLastTime >= 0.0f ? plUiMath::Max(0.0f, fNow - m_fLastTime) : 0.0f;
  m_fLastTime = fNow;

  const plUiTheme& theme = ref_ui.GetTheme();
  plUiDrawBuilder& builder = ref_ui.GetBuilder();
  const float fWidth = plUiMath::Min(m_fWidth, area.width - m_fMargin * 2.0f);

  std::uint32_t uiDismiss = 0;
  std::uint32_t uiActioned = 0;
  float fNextExpiry = -1.0f;
  float y = area.Bottom() - m_fMargin;

  for (std::uint32_t i = m_Toasts.size(); i-- > 0;)
  {
    plUiToast& toast = m_Toasts[i];
    const float fHeight = MeasureToastHeight(ref_ui, toast.m_sText, toast.m_sAction);
    const plUiRect card(area.Right() - m_fMargin - fWidth, y - fHeight, fWidth, fHeight);
    y = card.y - m_fSpacing;

    // Time stands still while the mouse is over the toast, so it does not vanish while being read.
    if (!ref_ui.IsHot(card))
      toast.m_fElapsed += fDelta;

    if (toast.m_fDuration > 0.0f)
    {
      const float fLeft = toast.m_fDuration - toast.m_fElapsed;
      if (fLeft <= 0.0f)
        continue; // expired: removed below
      fNextExpiry = fNextExpiry < 0.0f ? fLeft : plUiMath::Min(fNextExpiry, fLeft);
    }

    const plUiColor8 accent = KindColor(theme, toast.m_Kind);
    builder.AddShadow(card, theme.m_Shadow, 16.0f, plUiVec2(0.0f, 4.0f), plUiTheme::Slant(10.0f));
    builder.AddRect(card, theme.m_Raised, plUiTheme::Slant(10.0f));
    builder.AddRectOutline(card, theme.m_LineStrong, 1.0f, plUiTheme::Slant(10.0f));
    builder.AddRect(plUiRect(card.x + 1.0f, card.y + 10.0f, 3.0f, card.height - 20.0f), accent, 1.5f);
    builder.AddPath(KindIcon(toast.m_Kind), plUiRect(card.x + 14.0f, card.y + kToastPaddingY + 1.0f, 16.0f, 16.0f), accent);

    const float fActionWidth = ActionWidth(ref_ui, toast.m_sAction);
    const float fTextWidth = card.width - kToastTextX - kToastCloseWidth - fActionWidth;
    ref_ui.Label(plUiFontSlot::Body, plUiRect(card.x + kToastTextX, card.y + kToastPaddingY, fTextWidth, card.height - kToastPaddingY * 2.0f), toast.m_sText,
      kToastFontSize, theme.m_Text, plUiTextHAlign::Left, plUiTextVAlign::Top, true);

    ref_ui.PushId(static_cast<std::uint64_t>(toast.m_uiId));

    // A live region: screen readers say a toast when it appears, errors at once and the rest when they are free.
    const bool bError = toast.m_Kind == plUiToastKind::Error;
    if (ref_ui.TakeAccessAction(ref_ui.GetId("##toast"), plUiAccessAction::Dismiss))
      uiDismiss = toast.m_uiId;
    ref_ui.BeginAccessGroup(ref_ui.GetId("##toast"),bError ? plUiAccessRole::Alert : plUiAccessRole::Status, card, toast.m_sText)
      .Live(bError ? plUiAccessLive::Assertive : plUiAccessLive::Polite)
      .Actions(plUiAccessAction::Dismiss);

    if (!toast.m_sAction.empty())
    {
      const plUiRect link(card.Right() - kToastCloseWidth - fActionWidth + 4.0f, card.y + kToastPaddingY - 2.0f, fActionWidth - 8.0f, 20.0f);
      if (ref_ui.Link(ref_ui.GetId("##action"), link, toast.m_sAction))
      {
        uiActioned = toast.m_uiId;
        if (toast.m_OnAction != nullptr)
          toast.m_OnAction();
      }
    }

    ref_ui.SetNextAccessName("Close");
    if (ref_ui.IconButton(ref_ui.GetId("##close"), plUiRect(card.Right() - 30.0f, card.y + kToastPaddingY - 4.0f, 22.0f, 22.0f), {.m_sIconPath = plUiIcons::kClose}))
      uiDismiss = toast.m_uiId;
    ref_ui.EndAccessGroup();
    ref_ui.PopId();
  }

  // Drop the expired toasts (all of them, not just the first one found), then the closed or actioned one.
  for (std::uint32_t i = m_Toasts.size(); i-- > 0;)
  {
    const plUiToast& toast = m_Toasts[i];
    if (toast.m_fDuration > 0.0f && toast.m_fElapsed >= toast.m_fDuration)
      m_Toasts.erase(m_Toasts.begin() + i);
  }
  if (uiDismiss != 0)
    Dismiss(uiDismiss);
  if (uiActioned != 0)
    Dismiss(uiActioned);

  if (fNextExpiry > 0.0f)
    ref_ui.RequestRedraw(fNextExpiry);

  return uiActioned;
}
