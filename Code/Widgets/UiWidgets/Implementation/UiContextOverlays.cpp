// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiTextEdit.h>

// The popup stack (generic popups and modal dialogs), message boxes, input dialogs and tooltips.
//
// A popup's draws go between two sentinel batches in the main output. EndPopup() moves them out into a PopupDraw and
// EndFrame() appends every open popup's batches after the main pass in stack order, then drops the empty sentinels.
// The sentinels keep the builder from merging a popup's first draw into a batch of the main pass, or a later main-pass
// draw into the popup's last batch.

namespace
{
  constexpr std::uint64_t kSentinelTexture = 0xFFFFFFFFFFFFFFFEull;
  constexpr float kPopupGap = 4.0f;
  constexpr float kModalPadding = 18.0f;
  constexpr float kModalButtonHeight = 32.0f;
  constexpr float kModalButtonWidth = 96.0f;
} // namespace

std::uint32_t plUiContext::FindPopup(plUiId id) const
{
  for (std::uint32_t i = 0; i < m_PopupStack.size(); ++i)
  {
    if (m_PopupStack[i].m_Id == id)
      return i;
  }
  return plUiInvalidIndex;
}

bool plUiContext::IsPopupOpen(plUiId id) const
{
  return id != 0 && FindPopup(id) != plUiInvalidIndex;
}

bool plUiContext::WasPopupClosedThisFrame(plUiId id) const
{
  return std::find(m_ClosedThisFrame.begin(), m_ClosedThisFrame.end(), id) != m_ClosedThisFrame.end();
}

void plUiContext::OpenPopup(plUiId id)
{
  OpenPopupInternal(id, false);
}

void plUiContext::OpenPopupInternal(plUiId id, bool bModal)
{
  if (id == 0 || IsPopupOpen(id))
    return;

  // Opening from a layer replaces the non-modal popups above it, so sibling menus and lists switch cleanly.
  const std::uint32_t uiAbove = static_cast<std::uint32_t>(m_iCurrentLayer + 1);
  bool bModalAbove = false;
  for (std::uint32_t i = uiAbove; i < m_PopupStack.size(); ++i)
    bModalAbove |= m_PopupStack[i].m_bModal;
  if (!bModalAbove && uiAbove < m_PopupStack.size())
    ClosePopupsFrom(uiAbove);

  PopupEntry& e = m_PopupStack.emplace_back();
  e.m_Id = id;
  e.m_bModal = bModal;
  e.m_vAnchor = m_Input.m_vMousePos;
  e.m_uiOpenFrame = m_uiFrame;
  e.m_uiBeginFrame = 0;

  if (bModal)
  {
    e.m_uiRestoreFocus = m_uiFocusedInputId;
    m_uiFocusedInputId = 0;
  }

  m_bHasOpenOverlay = true;
  UpdateHoverLayer();
}

void plUiContext::ClosePopup(plUiId id)
{
  const std::uint32_t uiIndex = FindPopup(id);
  if (uiIndex != plUiInvalidIndex)
    ClosePopupsFrom(uiIndex);
}

void plUiContext::ClosePopupsFrom(std::uint32_t uiIndex)
{
  while (m_PopupStack.size() > uiIndex)
  {
    const PopupEntry e = m_PopupStack.back();
    m_PopupStack.pop_back();
    m_ClosedThisFrame.push_back(e.m_Id);
    if (e.m_bModal)
      m_uiFocusedInputId = e.m_uiRestoreFocus;
  }
  UpdateHoverLayer();
}

plUiRect plUiContext::ClampToViewport(const plUiRect& rect) const
{
  plUiRect r = rect;
  const float fRight = m_Viewport.x + m_Viewport.width;
  const float fBottom = m_Viewport.y + m_Viewport.height;
  if (r.x + r.width > fRight)
    r.x = fRight - r.width;
  if (r.y + r.height > fBottom)
    r.y = fBottom - r.height;
  r.x = plUiMath::Max(r.x, m_Viewport.x);
  r.y = plUiMath::Max(r.y, m_Viewport.y);
  return r;
}

plUiRect plUiContext::PlacePopup(const plUiRect& anchor, const plUiVec2& vSize, plUiPopupPlacement placement) const
{
  const float fRight = m_Viewport.x + m_Viewport.width;
  const float fBottom = m_Viewport.y + m_Viewport.height;
  plUiRect r(anchor.x, anchor.y, vSize.x, vSize.y);

  switch (placement)
  {
    case plUiPopupPlacement::Below:
      r.y = anchor.y + anchor.height + kPopupGap;
      if (r.y + r.height > fBottom && anchor.y - kPopupGap - r.height >= m_Viewport.y)
        r.y = anchor.y - kPopupGap - r.height;
      break;

    case plUiPopupPlacement::Right:
      r.x = anchor.x + anchor.width - 2.0f;
      r.y = anchor.y - m_Theme.m_fPopupPadding;
      if (r.x + r.width > fRight && anchor.x - r.width + 2.0f >= m_Viewport.x)
        r.x = anchor.x - r.width + 2.0f;
      break;

    case plUiPopupPlacement::Point:
      if (r.x + r.width > fRight)
        r.x -= r.width;
      if (r.y + r.height > fBottom)
        r.y -= r.height;
      break;
  }

  return ClampToViewport(r);
}

void plUiContext::PushBatchSentinel()
{
  plUiDrawOutput* pOut = m_pBuilder->GetOutput();
  if (pOut == nullptr)
    return;

  plUiDrawBatch& b = pOut->m_Batches.emplace_back();
  b.m_uiFirstIndex = pOut->m_Indices.size();
  b.m_uiIndexCount = 0;
  b.m_uiTextureId = kSentinelTexture;
  b.m_bSdfText = false;
  b.m_ScissorRect = plUiRectU32(0, 0, 0, 0);
}

bool plUiContext::BeginPopupInternal(plUiId id, const plUiRect& rect, bool bHidden)
{
  const std::uint32_t uiIndex = FindPopup(id);
  if (uiIndex == plUiInvalidIndex)
    return false;

  PopupEntry& e = m_PopupStack[uiIndex];
  e.m_Rect = bHidden ? plUiRect(0, 0, 0, 0) : rect;
  e.m_uiBeginFrame = m_uiFrame;

  PopupScope& scope = m_PopupScopes.emplace_back();
  scope.m_Id = id;
  scope.m_iPrevLayer = m_iCurrentLayer;
  scope.m_Rect = rect;
  scope.m_ContentRect = plUiLayout::Inset(rect, m_Theme.m_fPopupPadding);
  scope.m_bHidden = bHidden;
  scope.m_bAccessPushed = BeginPopupAccess(id, rect, e.m_bModal, bHidden);

  PushBatchSentinel();
  plUiDrawOutput* pOut = m_pBuilder->GetOutput();
  scope.m_uiFirstBatch = pOut != nullptr ? pOut->m_Batches.size() : 0;

  // Popups ignore the clip and scroll limits of the code that opened them.
  m_pBuilder->PushBaseClip();
  m_HitClipStack.push_back(m_Viewport);
  m_iCurrentLayer = static_cast<std::int32_t>(uiIndex);
  UpdateHoverLayer();

  if (bHidden)
    RequestRedraw(0.0f);
  return true;
}

void plUiContext::EndPopupInternal()
{
  if (m_PopupScopes.empty())
    return;

  const PopupScope scope = m_PopupScopes.back();
  m_PopupScopes.pop_back();
  PopAccessParent(scope.m_bAccessPushed);
  m_pBuilder->PopClip();
  if (!m_HitClipStack.empty())
    m_HitClipStack.pop_back();
  m_iCurrentLayer = scope.m_iPrevLayer;

  plUiDrawOutput* pOut = m_pBuilder->GetOutput();
  if (pOut == nullptr)
    return;

  PopupDraw* pDraw = nullptr;
  for (PopupDraw& d : m_PopupDraws)
  {
    if (d.m_Id == scope.m_Id)
      pDraw = &d;
  }
  if (pDraw == nullptr)
  {
    pDraw = &m_PopupDraws.emplace_back();
    pDraw->m_Id = scope.m_Id;
  }
  pDraw->m_bHidden = scope.m_bHidden;

  const std::uint32_t uiFirst = plUiMath::Min(scope.m_uiFirstBatch, static_cast<std::uint32_t>(pOut->m_Batches.size()));
  for (std::uint32_t i = uiFirst; i < pOut->m_Batches.size(); ++i)
    pDraw->m_Batches.push_back(pOut->m_Batches[i]);
  pOut->m_Batches.resize(uiFirst);
  PushBatchSentinel();
}

void plUiContext::FinishPopupDraws()
{
  plUiDrawOutput* pOut = m_pBuilder->GetOutput();
  if (pOut == nullptr)
    return;

  for (const PopupEntry& e : m_PopupStack)
  {
    for (const PopupDraw& d : m_PopupDraws)
    {
      if (d.m_Id != e.m_Id || d.m_bHidden)
        continue;

      PushBatchSentinel();
      for (const plUiDrawBatch& b : d.m_Batches)
        pOut->m_Batches.push_back(b);
    }
  }

  PushBatchSentinel();
  DrawTooltip();

  // Drop the sentinels and any other empty batch.
  std::uint32_t uiWrite = 0;
  for (std::uint32_t i = 0; i < pOut->m_Batches.size(); ++i)
  {
    if (pOut->m_Batches[i].m_uiIndexCount == 0)
      continue;
    if (uiWrite != i)
      pOut->m_Batches[uiWrite] = pOut->m_Batches[i];
    ++uiWrite;
  }
  pOut->m_Batches.resize(uiWrite);
}

void plUiContext::DrawPopupCard(const plUiRect& rect)
{
  m_pBuilder->AddShadow(rect, m_Theme.m_Shadow, 14.0f, plUiVec2(0.0f, 6.0f), plUiTheme::Slant(8.0f));
  m_pBuilder->AddRect(rect, m_Theme.m_Raised, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
}

bool plUiContext::BeginPopup(plUiId id, const plUiRect& rect)
{
  if (!IsPopupOpen(id))
    return false;

  const plUiRect r = ClampToViewport(rect);
  BeginPopupInternal(id, r, false);
  DrawPopupCard(r);
  return true;
}

bool plUiContext::BeginPopupAnchored(plUiId id, const plUiRect& anchor, const plUiVec2& vSize, plUiPopupPlacement placement)
{
  if (!IsPopupOpen(id))
    return false;

  const plUiRect r = PlacePopup(anchor, vSize, placement);
  BeginPopupInternal(id, r, false);
  DrawPopupCard(r);
  return true;
}

void plUiContext::EndPopup()
{
  EndPopupInternal();
}

plUiRect plUiContext::GetPopupRect() const
{
  return m_PopupScopes.empty() ? m_Viewport : m_PopupScopes.back().m_Rect;
}

plUiRect plUiContext::GetPopupContentRect() const
{
  return m_PopupScopes.empty() ? m_Viewport : m_PopupScopes.back().m_ContentRect;
}

bool plUiContext::BeginModal(plUiId id, plUiStringView sTitle, const plUiVec2& vSize, bool* pOpen)
{
  if (pOpen != nullptr)
  {
    if (!*pOpen)
    {
      ClosePopup(id);
      return false;
    }

    if (WasPopupClosedThisFrame(id))
    {
      *pOpen = false;
      return false;
    }

    if (!IsPopupOpen(id))
      OpenPopupInternal(id, true);
  }

  const std::uint32_t uiIndex = FindPopup(id);
  if (uiIndex == plUiInvalidIndex)
    return false;
  PopupEntry& entry = m_PopupStack[uiIndex];
  if (!entry.m_bModal)
  {
    // Opened with OpenPopup(): it becomes modal now and takes the focus away from the widgets underneath.
    entry.m_bModal = true;
    entry.m_uiRestoreFocus = m_uiFocusedInputId;
    m_uiFocusedInputId = 0;
  }

  const plUiVec2 vCard(plUiMath::Min(vSize.x, m_Viewport.width - 32.0f), plUiMath::Min(vSize.y, m_Viewport.height - 32.0f));
  const plUiRect card(plUiMath::Round(m_Viewport.x + (m_Viewport.width - vCard.x) * 0.5f), plUiMath::Round(m_Viewport.y + (m_Viewport.height - vCard.y) * 0.5f), vCard.x, vCard.y);

  SetNextPopupAccess(plUiAccessRole::Dialog, sTitle);
  BeginPopupInternal(id, card, false);
  m_pBuilder->AddRect(m_Viewport, m_Theme.m_Scrim);
  m_pBuilder->AddShadow(card, m_Theme.m_Shadow, 32.0f, plUiVec2(0.0f, 12.0f), plUiTheme::Slant(12.0f));
  m_pBuilder->AddRect(card, m_Theme.m_Raised, plUiTheme::Slant(12.0f));
  m_pBuilder->AddRectOutline(card, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(12.0f));

  // Without a title the card has no title bar and the app lays out the whole card.
  const float fTitleH = sTitle.empty() ? 0.0f : m_Theme.m_fModalTitleHeight;
  PopupScope& scope = m_PopupScopes.back();
  if (sTitle.empty())
  {
    scope.m_ContentRect = card;
  }
  else
  {
    Label(plUiFontSlot::SemiBold, plUiRect(card.x + kModalPadding, card.y, card.width - kModalPadding * 2.0f - 28.0f, fTitleH), sTitle, 14.0f, m_Theme.m_Text);
    HLine(card.x + 1.0f, card.y + fTitleH, card.width - 2.0f, m_Theme.m_Line);
    scope.m_ContentRect = plUiRect(card.x + kModalPadding, card.y + fTitleH + kModalPadding * 0.75f, card.width - kModalPadding * 2.0f,
      card.height - fTitleH - kModalPadding * 1.75f);
  }

  if (pOpen != nullptr)
  {
    const plUiId closeId = MakeSubId(id, "##close");
    const plUiRect closeRect(card.x + card.width - 34.0f, card.y + (plUiMath::Max(fTitleH, 44.0f) - 24.0f) * 0.5f, 24.0f, 24.0f);
    bool bHovered = false;
    bool bFocused = false;
    const bool bClose = PressableBehavior(closeId, closeRect, false, &bHovered, nullptr, &bFocused);
    AccessPressable(closeId, plUiAccessRole::Button, closeRect, "Close", false);
    if (bHovered)
      m_pBuilder->AddRect(closeRect, m_Theme.m_Surface, 5.0f);
    m_pBuilder->AddPath(plUiIcons::kClose, plUiRect(closeRect.x + 7.5f, closeRect.y + 7.5f, 9.0f, 9.0f), bHovered ? m_Theme.m_Text : m_Theme.m_TextDim);
    if (bFocused)
      DrawFocusRing(closeRect, plUiVec4(5.0f));

    if (bClose)
    {
      EndPopupInternal();
      ClosePopup(id);
      *pOpen = false;
      return false;
    }
  }

  return true;
}

void plUiContext::EndModal()
{
  EndPopupInternal();
}

// --- Side sheets ---

bool plUiContext::BeginSideSheet(plUiId id, plUiStringView sTitle, float fWidth, bool* pOpen, float fFooterHeight)
{
  PLUI_ASSERT(pOpen != nullptr, "A side sheet needs an open flag");
  m_SideSheetFooter = plUiRect(0, 0, 0, 0);

  if (!*pOpen)
  {
    ClosePopup(id);
    return false;
  }

  if (WasPopupClosedThisFrame(id))
  {
    *pOpen = false;
    return false;
  }

  if (!IsPopupOpen(id))
    OpenPopupInternal(id, true);

  const std::uint32_t uiIndex = FindPopup(id);
  if (uiIndex == plUiInvalidIndex)
    return false;

  // A press on the backdrop closes the sheet when it is the topmost layer. Popups opened from the sheet (menus,
  // dropdowns) close first, because they sit above it.
  const float fSheetWidth = plUiMath::Min(fWidth, m_Viewport.width);
  const plUiRect sheet(m_Viewport.Right() - fSheetWidth, m_Viewport.y, fSheetWidth, m_Viewport.height);
  if (static_cast<std::int32_t>(uiIndex) == GetTopLayer() && m_Input.WasButtonPressed(plUiMouseButton::Left) && Hit(m_Viewport, m_Input.m_vMousePos) &&
      !Hit(sheet, m_Input.m_vMousePos))
  {
    ClosePopup(id);
    ConsumeMousePresses();
    *pOpen = false;
    return false;
  }

  SetNextPopupAccess(plUiAccessRole::Dialog, sTitle);
  BeginPopupInternal(id, sheet, false);
  m_pBuilder->AddRect(m_Viewport, m_Theme.m_Scrim);
  m_pBuilder->AddShadow(sheet, m_Theme.m_Shadow, 32.0f, plUiVec2(-8.0f, 0.0f));
  m_pBuilder->AddRect(sheet, m_Theme.m_Raised);
  VLine(sheet.x, sheet.y, sheet.height, m_Theme.m_LineStrong);

  // Header: the title and a close button.
  const float fHeaderH = m_Theme.m_fModalTitleHeight + 16.0f;
  Label(plUiFontSlot::SemiBold, plUiRect(sheet.x + kModalPadding, sheet.y, sheet.width - kModalPadding * 2.0f - 32.0f, fHeaderH), sTitle, 16.0f, m_Theme.m_Text);
  HLine(sheet.x + 1.0f, sheet.y + fHeaderH, sheet.width - 1.0f, m_Theme.m_Line);

  // Footer: a row for SideSheetButtons() along the bottom.
  const float fFooterH = plUiMath::Max(fFooterHeight, 0.0f);
  if (fFooterH > 0.0f)
  {
    m_SideSheetFooter = plUiRect(sheet.x + 1.0f, sheet.Bottom() - fFooterH, sheet.width - 1.0f, fFooterH);
    HLine(m_SideSheetFooter.x, m_SideSheetFooter.y, m_SideSheetFooter.width, m_Theme.m_Line);
  }

  PopupScope& scope = m_PopupScopes.back();
  scope.m_ContentRect = plUiRect(sheet.x + kModalPadding, sheet.y + fHeaderH + kModalPadding * 0.75f, sheet.width - kModalPadding * 2.0f,
    plUiMath::Max(0.0f, sheet.height - fHeaderH - fFooterH - kModalPadding * 1.5f));

  const plUiId closeId = MakeSubId(id, "##close");
  const plUiRect closeRect(sheet.Right() - kModalPadding - 24.0f, sheet.y + (fHeaderH - 24.0f) * 0.5f, 24.0f, 24.0f);
  bool bHovered = false;
  bool bFocused = false;
  const bool bClose = PressableBehavior(closeId, closeRect, false, &bHovered, nullptr, &bFocused);
  AccessPressable(closeId, plUiAccessRole::Button, closeRect, "Close", false);
  if (bHovered)
    m_pBuilder->AddRect(closeRect, m_Theme.m_Surface, 5.0f);
  m_pBuilder->AddPath(plUiIcons::kClose, plUiRect(closeRect.x + 7.5f, closeRect.y + 7.5f, 9.0f, 9.0f), bHovered ? m_Theme.m_Text : m_Theme.m_TextDim);
  if (bFocused)
    DrawFocusRing(closeRect, plUiVec4(5.0f));

  if (bClose)
  {
    EndPopupInternal();
    ClosePopup(id);
    m_SideSheetFooter = plUiRect(0, 0, 0, 0);
    *pOpen = false;
    return false;
  }

  return true;
}

void plUiContext::EndSideSheet()
{
  m_SideSheetFooter = plUiRect(0, 0, 0, 0);
  EndPopupInternal();
}

std::uint32_t plUiContext::SideSheetButtons(plUiSpan<const plUiSheetButton> buttons)
{
  const plUiRect footer = m_SideSheetFooter;
  if (footer.width <= 0.0f || buttons.empty())
    return plUiInvalidIndex;

  const float fButtonH = plUiMath::Min(32.0f, footer.height - 16.0f);
  const float y = footer.y + (footer.height - fButtonH) * 0.5f;

  // Lay out right to left so the last button ends at the right padding.
  plUiSmallArray<plUiRect, 4> rects;
  rects.resize(buttons.size());
  float x = footer.Right() - kModalPadding;
  for (std::uint32_t i = buttons.size(); i-- > 0;)
  {
    const plUiSheetButton& button = buttons[i];
    const float fWidth = MeasureTextWidth(plUiFontSlot::SemiBold, button.m_sLabel, 13.5f) + (button.m_szIconPath != nullptr ? 52.0f : 32.0f);
    x -= fWidth;
    rects[i] = plUiRect(x, y, fWidth, fButtonH);
    x -= m_Theme.m_fSpacing;
  }

  // Drawn left to right, so the Tab order follows the reading order.
  std::uint32_t uiClicked = plUiInvalidIndex;
  for (std::uint32_t i = 0; i < buttons.size(); ++i)
  {
    const plUiSheetButton& button = buttons[i];
    if (Button(MakeSubId(GetId("##sheetbuttons"), button.m_sLabel), rects[i], button.m_sLabel, {.m_Style = button.m_Style, .m_szIconPath = button.m_szIconPath, .m_bDisabled = button.m_bDisabled}))
      uiClicked = i;
  }

  return uiClicked;
}

namespace
{
  plUiMessageBoxResult EscapeResult(plUiMessageBoxButtons buttons)
  {
    switch (buttons)
    {
      case plUiMessageBoxButtons::Ok: return plUiMessageBoxResult::Ok;
      case plUiMessageBoxButtons::YesNo: return plUiMessageBoxResult::No;
      default: return plUiMessageBoxResult::Cancel;
    }
  }
} // namespace

plUiMessageBoxResult plUiContext::ShowMessageBox(plUiMessageBox& ref_box)
{
  const plUiId id = GetId(reinterpret_cast<std::uint64_t>(&ref_box));
  const bool bWasOpen = ref_box.m_bOpen;
  const bool bJustOpened = bWasOpen && !IsPopupOpen(id);

  if (!BeginModal(id, ref_box.m_sTitle, ref_box.m_vSize, &ref_box.m_bOpen))
    return (bWasOpen && !ref_box.m_bOpen) ? EscapeResult(ref_box.m_Buttons) : plUiMessageBoxResult::None;

  const plUiRect content = GetPopupContentRect();
  const plUiRect textRect(content.x, content.y, content.width, content.height - kModalButtonHeight - 8.0f);
  Label(plUiFontSlot::Body, textRect, ref_box.m_sText, m_Theme.m_fFontSize, m_Theme.m_TextDim, plUiTextHAlign::Left, plUiTextVAlign::Top, true);

  // A message box is an alert dialog described by its text, so it is read out when it opens.
  const std::uint32_t uiNode = m_AccessTree.IsBuilding() ? m_AccessTree.FindBuilding(id) : plUiInvalidIndex;
  if (uiNode != plUiInvalidIndex)
  {
    m_AccessTree.GetBuildingNode(uiNode).m_Role = plUiAccessRole::AlertDialog;
    plUiAccessBuilder(&m_AccessTree, uiNode).Description(ref_box.m_sText);
    Access(MakeSubId(id, "##text"), plUiAccessRole::Text, textRect).Name(ref_box.m_sText);
  }

  plUiMessageBoxResult buttons[3] = {plUiMessageBoxResult::Ok, plUiMessageBoxResult::None, plUiMessageBoxResult::None};
  std::uint32_t uiButtons = 1;
  switch (ref_box.m_Buttons)
  {
    case plUiMessageBoxButtons::Ok: break;
    case plUiMessageBoxButtons::OkCancel:
      buttons[1] = plUiMessageBoxResult::Cancel;
      uiButtons = 2;
      break;
    case plUiMessageBoxButtons::YesNo:
      buttons[0] = plUiMessageBoxResult::Yes;
      buttons[1] = plUiMessageBoxResult::No;
      uiButtons = 2;
      break;
    case plUiMessageBoxButtons::YesNoCancel:
      buttons[0] = plUiMessageBoxResult::Yes;
      buttons[1] = plUiMessageBoxResult::No;
      buttons[2] = plUiMessageBoxResult::Cancel;
      uiButtons = 3;
      break;
  }

  // Buttons sit right-aligned along the bottom in reading order; the first one is the default and gets the focus.
  plUiMessageBoxResult result = plUiMessageBoxResult::None;
  const float fGap = m_Theme.m_fSpacing;
  float x = content.x + content.width - uiButtons * kModalButtonWidth - (uiButtons - 1) * fGap;
  const float y = content.y + content.height - kModalButtonHeight;
  for (std::uint32_t i = 0; i < uiButtons; ++i)
  {
    const char* szLabel = "OK";
    switch (buttons[i])
    {
      case plUiMessageBoxResult::Cancel: szLabel = "Cancel"; break;
      case plUiMessageBoxResult::Yes: szLabel = "Yes"; break;
      case plUiMessageBoxResult::No: szLabel = "No"; break;
      default: break;
    }

    const plUiId buttonId = MakeSubId(id, szLabel);
    if (bJustOpened && i == 0)
      SetFocus(buttonId);
    if (Button(buttonId, plUiRect(x, y, kModalButtonWidth, kModalButtonHeight), szLabel, {.m_Style = i == 0 ? plUiButtonStyle::Primary : plUiButtonStyle::Secondary}))
      result = buttons[i];
    x += kModalButtonWidth + fGap;
  }

  EndModal();

  if (result != plUiMessageBoxResult::None)
  {
    ref_box.m_bOpen = false;
    ClosePopup(id);
  }
  return result;
}

plUiMessageBoxResult plUiContext::ShowInputDialog(plUiInputDialog& ref_dialog)
{
  const plUiId id = GetId(reinterpret_cast<std::uint64_t>(&ref_dialog));
  const plUiId textId = MakeSubId(id, "##text");
  const bool bWasOpen = ref_dialog.m_bOpen;
  const bool bJustOpened = bWasOpen && !IsPopupOpen(id);

  if (!BeginModal(id, ref_dialog.m_sTitle, ref_dialog.m_vSize, &ref_dialog.m_bOpen))
    return (bWasOpen && !ref_dialog.m_bOpen) ? plUiMessageBoxResult::Cancel : plUiMessageBoxResult::None;

  // The text field edits its own state, which starts from m_sText cut to m_uiMaxLength code points and is copied back
  // to m_sText every frame.
  if (m_pInputDialogEdit == nullptr)
    m_pInputDialogEdit = std::make_unique<plUiTextEditState>();
  plUiTextEditState& edit = *m_pInputDialogEdit;
  edit.m_uiMaxLength = ref_dialog.m_uiMaxLength;
  if (bJustOpened || m_uiInputDialogEdit != textId)
  {
    m_uiInputDialogEdit = textId;
    plUiString sInitial = ref_dialog.m_sText;
    const std::size_t uiLength = plUiUtf8::CountCharacters(sInitial);
    if (ref_dialog.m_uiMaxLength > 0 && uiLength > ref_dialog.m_uiMaxLength)
      plUiUtf8::PopBack(sInitial, uiLength - ref_dialog.m_uiMaxLength);
    edit.SetText(sInitial);
    SetFocus(textId);
  }

  // Enter anywhere in the dialog confirms. Read it before the text field, which drops its focus on Enter.
  const bool bEnter = IsKeyboardLayer() && KeyPressed(plUiKey::Enter, false);

  const plUiRect content = GetPopupContentRect();
  Label(plUiFontSlot::Body, plUiRect(content.x, content.y, content.width, 20.0f), ref_dialog.m_sPrompt, m_Theme.m_fFontSize, m_Theme.m_TextDim);
  SetNextAccessName(ref_dialog.m_sPrompt);
  plUiTextEdit::Draw(*this, textId, plUiRect(content.x, content.y + 28.0f, content.width, 34.0f), edit);
  ref_dialog.m_sText = edit.m_sText;

  plUiMessageBoxResult result = plUiMessageBoxResult::None;
  const float y = content.y + content.height - kModalButtonHeight;
  const float x = content.x + content.width - kModalButtonWidth * 2.0f - m_Theme.m_fSpacing;
  if (Button(MakeSubId(id, "OK"), plUiRect(x, y, kModalButtonWidth, kModalButtonHeight), "OK", {.m_Style = plUiButtonStyle::Primary}) || bEnter)
    result = plUiMessageBoxResult::Ok;
  if (Button(MakeSubId(id, "Cancel"), plUiRect(x + kModalButtonWidth + m_Theme.m_fSpacing, y, kModalButtonWidth, kModalButtonHeight), "Cancel"))
    result = plUiMessageBoxResult::Cancel;

  EndModal();

  if (result != plUiMessageBoxResult::None)
  {
    ref_dialog.m_bOpen = false;
    ClosePopup(id);
    m_uiInputDialogEdit = 0;
  }
  return result;
}

void plUiContext::Tooltip(plUiId owner, plUiStringView sText)
{
  Tooltip(owner, plUiStringView(), sText);
}

void plUiContext::Tooltip(plUiId owner, plUiStringView sTitle, plUiStringView sBody)
{
  // A title alone is a plain tooltip.
  const plUiStringView sText = sBody.empty() ? sTitle : sBody;
  if (sBody.empty())
    sTitle = plUiStringView();

  if (owner == 0 || sText.empty() || m_uiHoveredId != owner)
    return;

  m_bTooltipSeen = true;
  if (m_uiTooltipOwner != owner)
  {
    m_uiTooltipOwner = owner;
    m_fTooltipStart = m_fTime;
    m_bTooltipSuppressed = false;
  }

  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    m_bTooltipSuppressed |= m_Input.m_ButtonPressed[i] || m_Input.m_ButtonDown[i];
  if (m_bTooltipSuppressed)
    return;

  const float fElapsed = m_fTime - m_fTooltipStart;
  if (fElapsed + 0.0001f >= m_Theme.m_fTooltipDelay)
  {
    m_uiShownTooltipOwner = owner;
    m_sTooltipTitle = sTitle;
    m_sTooltipText = sText;
    m_vTooltipPos = m_Input.m_vMousePos;
  }
  else
  {
    RequestRedraw(m_Theme.m_fTooltipDelay - fElapsed);
  }
}

void plUiContext::SetTooltip(plUiStringView sText)
{
  Tooltip(m_uiLastItemId, sText);
}

void plUiContext::DrawTooltip()
{
  if (m_uiShownTooltipOwner == 0)
    return;

  const float fSize = 12.0f;
  const bool bRich = !m_sTooltipTitle.empty();

  // A plain tooltip is one line; a rich one is a title over a body that wraps at the theme's width.
  constexpr float kRichPadX = 10.0f;
  constexpr float kRichPadY = 8.0f;
  constexpr float kRichTitleHeight = 16.0f;
  constexpr float kRichGap = 3.0f;
  plUiVec2 vSize;
  float fBodyW = 0.0f;
  float fBodyH = 0.0f;
  if (bRich)
  {
    const float fWrap = m_Theme.m_fTooltipMaxWidth - kRichPadX * 2.0f;
    const plUiVec2 vBody = MeasureText(plUiFontSlot::Body, m_sTooltipText, fSize, fWrap);
    fBodyW = plUiMath::Ceil(plUiMath::Min(plUiMath::Max(vBody.x, MeasureTextWidth(plUiFontSlot::SemiBold, m_sTooltipTitle, fSize)), fWrap));
    fBodyH = plUiMath::Ceil(vBody.y);
    vSize = plUiVec2(fBodyW + kRichPadX * 2.0f, kRichPadY * 2.0f + kRichTitleHeight + kRichGap + fBodyH);
  }
  else
  {
    const float fTextW = plUiMath::Min(MeasureTextWidth(plUiFontSlot::Body, m_sTooltipText, fSize), m_Theme.m_fTooltipMaxWidth);
    vSize = plUiVec2(fTextW + 16.0f, 24.0f);
  }

  // Below the cursor; above it when there is no room.
  plUiRect r(m_vTooltipPos.x, m_vTooltipPos.y + 20.0f, vSize.x, vSize.y);
  if (r.y + r.height > m_Viewport.y + m_Viewport.height)
    r.y = m_vTooltipPos.y - 8.0f - r.height;
  r = ClampToViewport(r);
  m_ShownTooltipRect = r;

  if (m_AccessTree.IsBuilding())
  {
    plUiAccessBuilder b = m_AccessTree.Add(MakeSubId(m_uiShownTooltipOwner, "##tooltip"), plUiAccessRole::Tooltip, r, 0);
    b.Owner(m_uiShownTooltipOwner);
    if (bRich)
      b.Name(m_sTooltipTitle).Description(m_sTooltipText);
    else
      b.Name(m_sTooltipText);
  }

  m_pBuilder->PushBaseClip();
  m_pBuilder->AddShadow(r, m_Theme.m_Shadow, 8.0f, plUiVec2(0.0f, 3.0f), plUiTheme::Slant(5.0f));
  m_pBuilder->AddRect(r, m_Theme.m_Raised, plUiTheme::Slant(5.0f));
  m_pBuilder->AddRectOutline(r, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(5.0f));
  m_pBuilder->PushClip(r);
  if (bRich)
  {
    Label(plUiFontSlot::SemiBold, plUiRect(r.x + kRichPadX, r.y + kRichPadY, fBodyW, kRichTitleHeight), m_sTooltipTitle, fSize, m_Theme.m_Text);
    Label(plUiFontSlot::Body, plUiRect(r.x + kRichPadX, r.y + kRichPadY + kRichTitleHeight + kRichGap, fBodyW, fBodyH), m_sTooltipText, fSize, m_Theme.m_TextDim,
      plUiTextHAlign::Left, plUiTextVAlign::Top, true);
  }
  else
  {
    Label(plUiFontSlot::Body, plUiRect(r.x + 8.0f, r.y, r.width - 16.0f, r.height), m_sTooltipText, fSize, m_Theme.m_Text);
  }
  m_pBuilder->PopClip();
  m_pBuilder->PopClip();
}
