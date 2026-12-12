// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiHash.h>
#include <UiBase/UiMath.h>
#include <UiCore/Text/UiTextLayout.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiTextEdit.h>

#include <cstring>

namespace
{
  plUiVec2 MeasureUnwrapped(const plUiFontData* pFont, plUiStringView sText, float fSize)
  {
    if (sText.empty())
      return plUiVec2::MakeZero();

    plUiTextLayoutOptions options;
    options.m_fFontSize = fSize;

    if (pFont == nullptr || pFont->GetBaseSize() <= 0.0f)
      return plUiTextLayout::Measure(pFont, sText, options);

    const char* pStart = sText.data();
    const char* pEnd = pStart + sText.size();
    const float fLineHeight = plUiTextLayout::GetLineHeight(pFont, options);
    if (std::memchr(pStart, '\n', sText.size()) == nullptr)
      return plUiVec2(plUiTextLayout::MeasureRun(pFont, sText, options), fLineHeight);

    float fWidest = 0.0f;
    std::uint32_t uiLines = 0;
    const char* pLine = pStart;
    while (pLine <= pEnd)
    {
      const char* pLineEnd = pLine < pEnd ? static_cast<const char*>(std::memchr(pLine, '\n', static_cast<std::size_t>(pEnd - pLine))) : nullptr;
      if (pLineEnd == nullptr)
        pLineEnd = pEnd;

      fWidest = plUiMath::Max(fWidest, plUiTextLayout::MeasureRun(pFont, plUiStringView(pLine, static_cast<std::size_t>(pLineEnd - pLine)), options));
      ++uiLines;
      if (pLineEnd == pEnd)
        break;
      pLine = pLineEnd + 1;
    }
    return plUiVec2(fWidest, uiLines * fLineHeight);
  }
} // namespace

// Frame lifecycle, IDs, layers, focus, hit testing and typography.
// Popups and tooltips live in UiContextOverlays.cpp, menus and actions in UiContextMenus.cpp, controls in
// UiContextControls.cpp, and containers in UiContextContainers.cpp.

plUiContext::plUiContext() = default;
plUiContext::~plUiContext() = default;

void plUiContext::SetFont(plUiFontSlot slot, const plUiFontData* pFont, plUiTextureId uiTextureId)
{
  const std::uint32_t idx = static_cast<std::uint32_t>(slot);
  if (idx < static_cast<std::uint32_t>(plUiFontSlot::Count))
  {
    m_Fonts[idx].m_pFont = pFont;
    m_Fonts[idx].m_uiTextureId = uiTextureId;
  }
}

const plUiContext::FontEntry& plUiContext::GetFontEntry(plUiFontSlot slot) const
{
  const std::uint32_t idx = static_cast<std::uint32_t>(slot);
  if (idx < static_cast<std::uint32_t>(plUiFontSlot::Count) && m_Fonts[idx].m_pFont != nullptr)
    return m_Fonts[idx];
  return m_Fonts[static_cast<std::uint32_t>(plUiFontSlot::Body)];
}

void plUiContext::SetViewport(const plUiRect& viewport)
{
  m_bViewportSet = viewport.width > 0.0f && viewport.height > 0.0f;
  if (m_bViewportSet)
    m_Viewport = viewport;
}

void plUiContext::BeginFrame(plUiDrawBuilder& ref_builder, const plUiTheme& theme, const plUiInputState& input, float fTimeSeconds, const plUiRect& viewport)
{
  SetViewport(viewport);
  BeginFrame(ref_builder, theme, input, fTimeSeconds);
}

void plUiContext::BeginFrame(plUiDrawBuilder& ref_builder, const plUiTheme& theme, const plUiInputState& input, float fTimeSeconds)
{
  m_pBuilder = &ref_builder;
  m_Theme = theme;
  m_Input = input;

  // Keeps the deprecated shorthands right for programs that still read them, whatever the host did.
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  m_Input.UpdateShorthands();
  PLUI_SUPPRESS_DEPRECATED_END
  m_fDeltaTime = m_uiFrame == 0 ? 0.0f : plUiMath::Clamp(fTimeSeconds - m_fTime, 0.0f, 0.25f);
  m_fTime = fTimeSeconds;
  ++m_uiFrame;

  if (!m_bViewportSet)
  {
    const plUiRectU32 clip = ref_builder.GetCurrentClipPixels();
    const float fScale = m_Input.m_fDpiScale > 0.0f ? m_Input.m_fDpiScale : 1.0f;
    m_Viewport = plUiRect(clip.x / fScale, clip.y / fScale, clip.width / fScale, clip.height / fScale);
  }

  BeginAccessFrame();

  m_bMouseMoved = m_Input.m_vMousePos != m_vPrevMousePos;
  m_RequestedCursor = plUiCursor::Arrow;
  m_TextInputRequest = plUiTextInputRequest();
  m_IdStack.clear();
  m_PrevTabStops = m_TabStops;
  m_TabStops.clear();
  m_HitClipStack.clear();
  m_PopupScopes.clear();
  m_PopupDraws.clear();
  m_ClosedThisFrame.clear();
  m_MenuScopes.clear();
  m_ScrollStack.clear();
  m_PrevRadios = m_Radios;
  m_Radios.clear();
  m_iCurrentLayer = -1;
  m_uiHoveredId = 0;
  m_uiLastItemId = 0;
  m_uiActivatedThisFrame = 0;
  m_uiShownTooltipOwner = 0;
  m_ShownTooltipRect = plUiRect(0, 0, 0, 0);
  m_bTooltipSeen = false;
  m_uiPrevWheelTarget = m_uiWheelTarget;
  m_uiWheelTarget = 0;
  m_uiBarId = 0;

  bool bAnyPress = false;
  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    bAnyPress |= m_Input.m_ButtonPressed[i];

  // Alt pressed and released with nothing else in between toggles the menu bar.
  m_bAltTapped = false;
  if (m_Input.m_Modifiers.m_bAlt)
  {
    if (!m_bAltHeld)
    {
      m_bAltHeld = true;
      m_bAltSpoiled = false;
    }
    if (!m_Input.m_KeyEvents.empty() || bAnyPress)
      m_bAltSpoiled = true;
  }
  else if (m_bAltHeld)
  {
    m_bAltHeld = false;
    m_bAltTapped = !m_bAltSpoiled && m_Input.m_KeyEvents.empty() && !bAnyPress;
  }

  // A host that sees the whole tap (press and release can arrive within one frame) reports it directly.
  m_bAltTapped |= m_Input.m_bAltTapped;

  if (bAnyPress)
    m_bFocusVisible = false;

  if (!m_PopupStack.empty())
  {
    // Escape closes the topmost popup only, and is used up by it.
    if (m_Input.WasKeyPressed(plUiKey::Escape, false))
    {
      ClosePopupsFrom(m_PopupStack.size() - 1);
      ConsumeKey(plUiKey::Escape);
    }

    // A press outside the topmost popups closes them up to the one under the mouse (or up to a modal), and is used up.
    if (bAnyPress && !m_PopupStack.empty())
    {
      const std::int32_t iTrap = GetTopModalLayer();
      std::int32_t iUnder = -1;
      for (std::int32_t i = GetTopLayer(); i >= plUiMath::Max(iTrap, 0); --i)
      {
        if (Hit(m_PopupStack[i].m_Rect, m_Input.m_vMousePos))
        {
          iUnder = i;
          break;
        }
      }

      std::int32_t iFirstToClose = GetTopLayer() + 1;
      for (std::int32_t i = GetTopLayer(); i > iUnder && !m_PopupStack[i].m_bModal; --i)
        iFirstToClose = i;

      if (iFirstToClose <= GetTopLayer())
      {
        ClosePopupsFrom(static_cast<std::uint32_t>(iFirstToClose));
        ConsumeMousePresses();
      }
    }
  }

  m_bHasOpenOverlay = !m_PopupStack.empty();
  UpdateHoverLayer();

  if (m_Input.WasKeyPressed(plUiKey::Escape))
    m_uiFocusedInputId = 0;

  // Tab and Shift+Tab move the focus along last frame's Tab order, inside the topmost modal while one is open.
  const std::int32_t iTrapLayer = GetTopModalLayer();
  plUiSmallArray<plUiId, 64> order;
  for (const TabStop& stop : m_PrevTabStops)
  {
    if (stop.m_iLayer >= iTrapLayer)
      order.push_back(stop.m_Id);
  }

  for (const plUiKeyEvent& e : m_Input.m_KeyEvents)
  {
    if (e.m_Key == plUiKey::Left || e.m_Key == plUiKey::Right || e.m_Key == plUiKey::Up || e.m_Key == plUiKey::Down)
      m_bFocusVisible = true;

    if (e.m_Key != plUiKey::Tab || e.m_Modifiers.m_bCtrl || e.m_Modifiers.m_bAlt || order.empty())
      continue;

    m_bFocusVisible = true;
    const std::uint32_t uiCount = order.size();
    const auto itFocused = std::find(order.begin(), order.end(), m_uiFocusedInputId);
    std::uint32_t uiIndex = itFocused != order.end() ? static_cast<std::uint32_t>(itFocused - order.begin()) : plUiInvalidIndex;
    if (uiIndex == plUiInvalidIndex)
      uiIndex = e.m_Modifiers.m_bShift ? 0 : uiCount - 1;
    uiIndex = e.m_Modifiers.m_bShift ? (uiIndex + uiCount - 1) % uiCount : (uiIndex + 1) % uiCount;
    m_uiFocusedInputId = order[uiIndex];
  }

  RouteAccessRequests();
}

void plUiContext::EndFrame()
{
  PLUI_ASSERT(m_pBuilder != nullptr, "plUiContext::EndFrame() called without a matching BeginFrame().");
  PLUI_ASSERT(m_PopupScopes.empty(), "plUiContext::EndFrame() inside a popup: a BeginPopup() or BeginModal() misses its End call.");
  PLUI_ASSERT(m_ScrollStack.empty(), "plUiContext::EndFrame() inside a scroll area.");

  while (!m_PopupScopes.empty())
    EndPopupInternal();

  // Popups the app stopped drawing close, except the ones opened this frame that it has not reached yet.
  for (std::uint32_t i = 0; i < m_PopupStack.size(); ++i)
  {
    const PopupEntry& e = m_PopupStack[i];
    if (e.m_uiBeginFrame != m_uiFrame && e.m_uiOpenFrame != m_uiFrame)
    {
      ClosePopupsFrom(i);
      break;
    }
  }

  // Menus whose popup closed forget their highlight.
  for (std::uint32_t i = m_MenuStates.size(); i-- > 0;)
  {
    if (!IsPopupOpen(m_MenuStates[i].m_PopupId))
      plUiRemoveAtSwap(m_MenuStates, i);
  }

  FinishPopupDraws();

  if (!m_bTooltipSeen)
    m_uiTooltipOwner = 0;

  m_bHasOpenOverlay = !m_PopupStack.empty();

  bool bAnyButtonDown = m_Input.IsButtonDown(plUiMouseButton::Left);
  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    bAnyButtonDown |= m_Input.m_ButtonDown[i];
  if (!bAnyButtonDown)
    m_uiActiveId = 0;

  m_vPrevMousePos = m_Input.m_vMousePos;
  m_pBuilder = nullptr;

  EndAccessFrame();
}

plUiId plUiContext::GetId(plUiStringView sLabel) const
{
  const std::uint32_t uiSeed = m_IdStack.empty() ? 0x9E3779B9u : m_IdStack.back();
  const plUiId id = plUiHash::XxHash32(sLabel.data(), sLabel.size(), uiSeed);
  return id != 0 ? id : 1;
}

plUiId plUiContext::GetId(std::uint64_t uiIndex) const
{
  const std::uint32_t uiSeed = m_IdStack.empty() ? 0x9E3779B9u : m_IdStack.back();
  const plUiId id = plUiHash::XxHash32(&uiIndex, sizeof(uiIndex), uiSeed);
  return id != 0 ? id : 1;
}

plUiId plUiContext::MakeSubId(plUiId parent, plUiStringView sPart)
{
  const plUiId id = plUiHash::XxHash32(sPart.data(), sPart.size(), parent ^ 0x5BD1E995u);
  return id != 0 ? id : 1;
}

void plUiContext::PushId(plUiStringView sScope)
{
  m_IdStack.push_back(GetId(sScope));
}

void plUiContext::PushId(std::uint64_t uiIndex)
{
  m_IdStack.push_back(GetId(uiIndex));
}

void plUiContext::PopId()
{
  PLUI_ASSERT(!m_IdStack.empty(), "plUiContext::PopId() without a matching PushId().");
  if (!m_IdStack.empty())
    m_IdStack.pop_back();
}

void plUiContext::SetTextInputCaret(plUiId id, const plUiRect& caretRect, bool bAllowIme)
{
  if (!HasFocus(id))
    return;

  m_TextInputRequest.m_bActive = true;
  m_TextInputRequest.m_bAllowIme = bAllowIme;
  m_TextInputRequest.m_CaretRect = caretRect;
}

bool plUiContext::FocusTabStop(plUiId id)
{
  TabStop& stop = m_TabStops.emplace_back();
  stop.m_Id = id;
  stop.m_iLayer = m_iCurrentLayer;
  return HasFocus(id);
}

bool plUiContext::IsKeyboardLayer() const
{
  if (m_iCurrentLayer != GetTopLayer())
    return false;
  return !(m_iCurrentLayer == -1 && m_uiBarFocusId != 0);
}

std::int32_t plUiContext::GetTopModalLayer() const
{
  for (std::int32_t i = GetTopLayer(); i >= 0; --i)
  {
    if (m_PopupStack[i].m_bModal)
      return i;
  }
  return -1;
}

std::int32_t plUiContext::ComputeHoverLayer() const
{
  if (m_PopupStack.empty())
    return -1;

  const std::int32_t iTrap = GetTopModalLayer();
  for (std::int32_t i = GetTopLayer(); i >= plUiMath::Max(iTrap, 0); --i)
  {
    if (Hit(m_PopupStack[i].m_Rect, m_Input.m_vMousePos))
      return i;
  }
  return -2;
}

void plUiContext::ConsumeKey(plUiKey key)
{
  for (std::uint32_t i = m_Input.m_KeyEvents.size(); i-- > 0;)
  {
    if (m_Input.m_KeyEvents[i].m_Key == key)
      m_Input.m_KeyEvents.erase(m_Input.m_KeyEvents.begin() + i);
  }
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  m_Input.UpdateShorthands();
  PLUI_SUPPRESS_DEPRECATED_END
}

void plUiContext::ConsumeMousePresses()
{
  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    m_Input.m_ButtonPressed[i] = false;
  m_Input.m_uiClickCount = 0;
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  m_Input.UpdateShorthands();
  PLUI_SUPPRESS_DEPRECATED_END
}

void plUiContext::PushHitClip(const plUiRect& rect)
{
  if (m_HitClipStack.empty())
  {
    m_HitClipStack.push_back(rect);
    return;
  }

  const plUiRect& cur = m_HitClipStack.back();
  const float x0 = plUiMath::Max(cur.x, rect.x);
  const float y0 = plUiMath::Max(cur.y, rect.y);
  const float x1 = plUiMath::Min(cur.x + cur.width, rect.x + rect.width);
  const float y1 = plUiMath::Min(cur.y + cur.height, rect.y + rect.height);
  m_HitClipStack.push_back(plUiRect(x0, y0, plUiMath::Max(0.0f, x1 - x0), plUiMath::Max(0.0f, y1 - y0)));
}

void plUiContext::PopHitClip()
{
  if (!m_HitClipStack.empty())
    m_HitClipStack.pop_back();
}

bool plUiContext::IsMouseInHitClip() const
{
  return m_HitClipStack.empty() || Hit(m_HitClipStack.back(), m_Input.m_vMousePos);
}

bool plUiContext::BeginDrag(plUiId id, plUiMouseButton button)
{
  if (id == 0 || !m_Input.WasButtonPressed(button))
    return false;
  if (m_uiActiveId != 0 && m_uiActiveId != id)
    return false;

  m_uiActiveId = id;
  m_uiActivePressButton = static_cast<plUiId>(button);
  m_uiActivatedThisFrame = id;
  return true;
}

void plUiContext::EndDrag(plUiId id)
{
  if (id != 0 && m_uiActiveId == id)
    m_uiActiveId = 0;
}

bool plUiContext::ButtonBehavior(plUiId id, const plUiRect& rect, bool* out_pHovered, bool* out_pHeld, plUiMouseButton button)
{
  const bool bOver = Hit(rect, m_Input.m_vMousePos) && IsMouseInHitClip();
  const bool bHovered = (m_uiActiveId == id) ? bOver : IsHot(rect);

  if (bHovered && m_uiActiveId == 0 && m_Input.WasButtonPressed(button))
  {
    m_uiActiveId = id;
    m_uiActivePressButton = static_cast<plUiId>(button);
    m_uiActivatedThisFrame = id;
  }

  const bool bMine = m_uiActiveId == id && m_uiActivePressButton == static_cast<plUiId>(button);
  const bool bHeld = bMine && m_Input.IsButtonDown(button);
  bool bClicked = bMine && m_Input.WasButtonReleased(button) && bOver;

  // A screen reader's Press or Select is a left click.
  if (button == plUiMouseButton::Left && TakeAccessAction(id, plUiAccessAction::Press | plUiAccessAction::Select))
    bClicked = true;

  if (bMine && !m_Input.IsButtonDown(button))
    m_uiActiveId = 0;

  m_uiLastItemId = id;
  if (bHovered)
    m_uiHoveredId = id;

  if (out_pHovered != nullptr)
    *out_pHovered = bHovered;
  if (out_pHeld != nullptr)
    *out_pHeld = bHeld;
  return bClicked;
}

bool plUiContext::WasPressedOn(plUiId id) const
{
  return id != 0 && m_uiActivatedThisFrame == id;
}

bool plUiContext::PressableBehavior(plUiId id, const plUiRect& rect, bool bDisabled, bool* out_pHovered, bool* out_pHeld, bool* out_pFocused, bool bKeyActivate)
{
  bool bHovered = false;
  bool bHeld = false;
  bool bFocused = false;
  bool bClicked = false;

  if (!bDisabled)
  {
    bFocused = FocusTabStop(id);
    bClicked = ButtonBehavior(id, rect, &bHovered, &bHeld);

    // A press focuses the widget without showing the focus ring.
    if (WasPressedOn(id))
    {
      SetFocus(id);
      bFocused = true;
    }

    if (bKeyActivate && bFocused && IsKeyboardLayer() && (KeyPressed(plUiKey::Space, false) || KeyPressed(plUiKey::Enter, false)))
      bClicked = true;
  }

  if (out_pHovered != nullptr)
    *out_pHovered = bHovered;
  if (out_pHeld != nullptr)
    *out_pHeld = bHeld;
  if (out_pFocused != nullptr)
    *out_pFocused = bFocused;
  return bClicked;
}

bool plUiContext::Hit(const plUiRect& rect, const plUiVec2& vPoint)
{
  return vPoint.x >= rect.x && vPoint.x < rect.x + rect.width && vPoint.y >= rect.y && vPoint.y < rect.y + rect.height;
}

bool plUiContext::IsHot(const plUiRect& rect) const
{
  return m_uiActiveId == 0 && IsCurrentLayerHovered() && Hit(rect, m_Input.m_vMousePos) && IsMouseInHitClip();
}

bool plUiContext::WasClicked(const plUiRect& rect) const
{
  return m_Input.WasButtonPressed(plUiMouseButton::Left) && IsHot(rect);
}

void plUiContext::Label(plUiFontSlot slot, const plUiRect& rect, plUiStringView sText, float fSize, const plUiColor8& color,
  plUiTextHAlign hAlign, plUiTextVAlign vAlign, bool bWrap)
{
  const FontEntry& f = GetFontEntry(slot);
  if (f.m_pFont == nullptr || f.m_uiTextureId == plUiInvalidTextureId)
    return;
  m_pBuilder->AddText(*f.m_pFont, f.m_uiTextureId, rect, sText, {.m_fFontSize = fSize, .m_Color = color, .m_HAlign = hAlign, .m_VAlign = vAlign, .m_bWrap = bWrap});
}

float plUiContext::MeasureTextWidth(plUiFontSlot slot, plUiStringView sText, float fSize) const
{
  return MeasureUnwrapped(GetFontEntry(slot).m_pFont, sText, fSize).x;
}

plUiVec2 plUiContext::MeasureText(plUiFontSlot slot, plUiStringView sText, float fSize, float fWrapWidth) const
{
  const plUiFontData* pFont = GetFontEntry(slot).m_pFont;
  if (fWrapWidth <= 0.0f)
    return MeasureUnwrapped(pFont, sText, fSize);

  plUiTextLayoutOptions options;
  options.m_fFontSize = fSize;
  options.m_fWrapWidth = fWrapWidth;
  return plUiTextLayout::Measure(pFont, sText, options);
}

void plUiContext::ElideText(plUiFontSlot slot, plUiStringView sText, float fSize, float fWidth, plUiString& out_sText) const
{
  const plUiFontData* pFont = GetFontEntry(slot).m_pFont;
  const bool bSingleLineRealFont = pFont != nullptr && pFont->GetBaseSize() > 0.0f && (sText.empty() || std::memchr(sText.data(), '\n', sText.size()) == nullptr);
  if (bSingleLineRealFont)
  {
    plUiTextLayoutOptions options;
    options.m_fFontSize = fSize;
    if (plUiTextLayout::MeasureRun(pFont, sText, options) <= fWidth)
    {
      out_sText = sText;
      return;
    }

    // Single forward pass matching MeasureRun's exact arithmetic: find the longest proper prefix where prefix + "..." fits.
    const float fScale = fSize / pFont->GetBaseSize();
    const float fEm = pFont->GetBaseSize() * fScale;
    const plUiFontGlyph* pDotGlyph = pFont->GetGlyph('.');
    const float fDotAdvance = pDotGlyph != nullptr ? pDotGlyph->m_fAdvance * fScale : fEm * plUiTextLayout::kMissingGlyphAdvance;
    const float fDotDotKern = pDotGlyph != nullptr ? pFont->GetKerning('.', '.') * fScale : 0.0f;

    const char* pStart = sText.data();
    const char* pEnd = pStart + sText.size();
    const char* p = pStart;
    float fPen = 0.0f;
    std::uint32_t uiPrevCp = 0;
    std::size_t uiBestEnd = 0;

    while (p < pEnd)
    {
      const std::size_t uiOffset = static_cast<std::size_t>(p - pStart);
      float fWithEllipsis = fPen;
      if (uiPrevCp != 0 && pDotGlyph != nullptr)
        fWithEllipsis += pFont->GetKerning(uiPrevCp, '.') * fScale;
      fWithEllipsis += fDotAdvance;
      if (pDotGlyph != nullptr)
        fWithEllipsis += fDotDotKern;
      fWithEllipsis += fDotAdvance;
      if (pDotGlyph != nullptr)
        fWithEllipsis += fDotDotKern;
      fWithEllipsis += fDotAdvance;
      if (fWithEllipsis <= fWidth)
        uiBestEnd = uiOffset;

      const std::uint32_t uiCp = plUiUtf8::DecodeNext(p, pEnd);
      if (uiCp < 32)
        continue;

      const plUiFontGlyph* pGlyph = pFont->GetGlyph(uiCp);
      if (uiPrevCp != 0 && pGlyph != nullptr)
        fPen += pFont->GetKerning(uiPrevCp, uiCp) * fScale;

      if (pGlyph != nullptr)
        fPen += pGlyph->m_fAdvance * fScale;
      else
      {
        const bool bSpace = uiCp == ' ' || uiCp == 0x3000;
        fPen += bSpace ? fEm * 0.25f : fEm * plUiTextLayout::kMissingGlyphAdvance;
      }

      uiPrevCp = uiCp;
    }

    const bool bAliases = !out_sText.empty() && sText.data() >= out_sText.data() && sText.data() < out_sText.data() + out_sText.size();
    if (!bAliases)
    {
      out_sText.clear();
      out_sText.reserve(uiBestEnd + 3);
      out_sText.append(sText.data(), uiBestEnd);
      out_sText.append("...");
    }
    else
    {
      out_sText.assign(sText.data(), uiBestEnd);
      out_sText.append("...");
    }
    return;
  }

  if (MeasureTextWidth(slot, sText, fSize) <= fWidth)
  {
    out_sText = sText;
    return;
  }

  // Fallback for debug font or multi-line input: drop whole characters from the end until the text and ellipsis fit.
  out_sText = sText;
  plUiString candidate;
  candidate.reserve(out_sText.size() + 3);
  while (!out_sText.empty())
  {
    plUiUtf8::PopBack(out_sText);
    candidate.assign(out_sText.data(), out_sText.size());
    candidate.append("...");
    if (MeasureTextWidth(slot, candidate, fSize) <= fWidth)
    {
      out_sText = std::move(candidate);
      return;
    }
  }

  out_sText = "...";
}

float plUiContext::MeasureMaxTextWidth(plUiFontSlot slot, plUiSpan<const plUiStringView> texts, float fSize) const
{
  float fMax = 0.0f;
  for (const plUiStringView& s : texts)
    fMax = plUiMath::Max(fMax, MeasureTextWidth(slot, s, fSize));
  return fMax;
}

void plUiContext::HLine(float x, float y, float w, const plUiColor8& color)
{
  m_pBuilder->AddRect(plUiRect(x, y, w, 1.0f), color);
}

void plUiContext::VLine(float x, float y, float h, const plUiColor8& color)
{
  m_pBuilder->AddRect(plUiRect(x, y, 1.0f, h), color);
}

void plUiContext::SectionHeader(float x, float y, float w, plUiStringView sTitle)
{
  Label(plUiFontSlot::SemiBold, plUiRect(x, y, w, 16.0f), sTitle, 11.5f, m_Theme.m_TextFaint);
  HLine(x, y + 19.0f, w, m_Theme.m_Line);
}

void plUiContext::Separator(const plUiRect& rect, bool bVertical)
{
  if (bVertical)
    VLine(plUiMath::Floor(rect.x + rect.width * 0.5f), rect.y, rect.height, m_Theme.m_Line);
  else
    HLine(rect.x, plUiMath::Floor(rect.y + rect.height * 0.5f), rect.width, m_Theme.m_Line);
}

void plUiContext::DrawFocusRing(const plUiRect& rect, const plUiVec4& vRadii)
{
  if (!m_bFocusVisible)
    return;

  const float o = m_Theme.m_fFocusRingOffset;
  const plUiRect ring(rect.x - o, rect.y - o, rect.width + o * 2.0f, rect.height + o * 2.0f);
  m_pBuilder->AddRectOutline(ring, m_Theme.m_FocusRing, m_Theme.m_fFocusRingWidth, vRadii + plUiVec4(o));
}

plUiLayout::Form plUiContext::BeginForm(const plUiRect& bounds, plUiSpan<const plUiStringView> labels, float fRowHeight)
{
  const float fLabelW = plUiMath::Ceil(MeasureMaxTextWidth(plUiFontSlot::Body, labels, m_Theme.m_fFontSize));
  return plUiLayout::Form(bounds, fLabelW, fRowHeight, m_Theme.m_fSpacing, m_Theme.m_fSpacing * 1.5f);
}

plUiRect plUiContext::FormRow(plUiLayout::Form& ref_form, plUiStringView sLabel, float fHeight)
{
  const plUiLayout::Form::Row row = ref_form.Next(fHeight);
  Label(plUiFontSlot::Body, row.m_Label, sLabel, m_Theme.m_fFontSize, m_Theme.m_TextDim);

  // The label names the field drawn next, as a <label> does.
  if (m_AccessTree.IsBuilding())
    SetNextAccessName(sLabel);
  return row.m_Field;
}
