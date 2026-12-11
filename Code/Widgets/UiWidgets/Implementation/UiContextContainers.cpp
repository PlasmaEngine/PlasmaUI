// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiWidgets/UiContext.h>

// Containers and feedback: scroll areas, tree rows, badges, callouts, splitters, tab bars and status bars.

namespace
{
  constexpr float kTreeIndentPerLevel = 16.0f;
  constexpr float kScrollPadding = 4.0f; ///< inside a framed scroll area
  constexpr float kTabArrowWidth = 22.0f;
  constexpr float kTabArrowStep = 120.0f;

  /// Scrolls by the wheel in logical pixels and uses it up. Without a vertical bar, the vertical wheel scrolls sideways.
  void ApplyScrollWheel(plUiInputState& ref_input, float* pX, float* pY, bool bShowX, bool bShowY, const plUiVec2& vMax)
  {
    const plUiVec2 vWheel = ref_input.m_vWheel;
    if (pY != nullptr && bShowY)
      *pY = plUiMath::Clamp(*pY - vWheel.y, 0.0f, vMax.y);
    if (pX != nullptr && bShowX)
    {
      const float dx = (vWheel.x != 0.0f) ? vWheel.x : (!bShowY ? -vWheel.y : 0.0f);
      *pX = plUiMath::Clamp(*pX + dx, 0.0f, vMax.x);
    }
    ref_input.m_vWheel = plUiVec2::MakeZero();
    PLUI_SUPPRESS_DEPRECATED_BEGIN
    ref_input.m_fWheelDelta = 0.0f; // the deprecated copy, until it goes
    PLUI_SUPPRESS_DEPRECATED_END
  }

  /// The wheel over a canvas: vertical zooms about the mouse, horizontal (or Shift+vertical) pans sideways.
  void ApplyCanvasWheel(plUiInputState& ref_input, plUiCanvasState& ref_state, const plUiRect& view, const plUiCanvasDesc& desc)
  {
    const plUiVec2 vWheel = ref_input.m_vWheel;
    if (ref_input.m_Modifiers.m_bShift && vWheel.x == 0.0f)
    {
      ref_state.m_vPan.x -= vWheel.y / ref_state.m_fZoom;
    }
    else
    {
      ref_state.m_vPan.x += vWheel.x / ref_state.m_fZoom;
      if (vWheel.y != 0.0f)
      {
        // About 10% a notch (40 logical pixels), the same in and out.
        const float fFactor = plUiMath::Exp(vWheel.y * 0.0024f);
        plUiContext::ZoomCanvas(ref_state, ref_state.m_fZoom * fFactor, ref_input.m_vMousePos - plUiVec2(view.x, view.y), desc);
      }
    }
    ref_input.m_vWheel = plUiVec2::MakeZero();
    PLUI_SUPPRESS_DEPRECATED_BEGIN
    ref_input.m_fWheelDelta = 0.0f; // the deprecated copy, until it goes
    PLUI_SUPPRESS_DEPRECATED_END
  }
} // namespace

// --- Scroll areas ---

void plUiContext::ScrollToMakeVisible(float& ref_fScroll, float fViewSize, float fItemStart, float fItemSize)
{
  if (fItemStart < ref_fScroll)
    ref_fScroll = fItemStart;
  else if (fItemStart + fItemSize > ref_fScroll + fViewSize)
    ref_fScroll = fItemStart + fItemSize - fViewSize;
  ref_fScroll = plUiMath::Max(0.0f, ref_fScroll);
}

void plUiContext::ScrollToMakeVisible(plUiVec2& ref_vScroll, const plUiVec2& vViewSize, const plUiRect& itemInContent)
{
  ScrollToMakeVisible(ref_vScroll.x, vViewSize.x, itemInContent.x, itemInContent.width);
  ScrollToMakeVisible(ref_vScroll.y, vViewSize.y, itemInContent.y, itemInContent.height);
}

float plUiContext::BeginScrollFrame(plUiId id, const plUiRect& rect, const plUiVec2& vContent, float* pX, float* pY, bool bFrame, plUiVec2& out_vOrigin, bool bPan)
{
  const float fBar = m_Theme.m_fScrollbarSize;

  // A bar shows for each direction the content overflows; one bar can make the other direction overflow.
  bool bShowY = pY != nullptr && vContent.y > rect.height + 0.5f;
  const bool bShowX = pX != nullptr && vContent.x > rect.width - (bShowY ? fBar : 0.0f) + 0.5f;
  if (bShowX && !bShowY && pY != nullptr)
    bShowY = vContent.y > rect.height - fBar + 0.5f;

  const float fViewW = rect.width - (bShowY ? fBar : 0.0f);
  const float fViewH = rect.height - (bShowX ? fBar : 0.0f);
  const plUiVec2 vMax(plUiMath::Max(0.0f, vContent.x - fViewW), plUiMath::Max(0.0f, vContent.y - fViewH));

  // Content that shrank below the offset glides back to the new end instead of jumping.
  const float fGlide = plUiMath::Exp(-m_fDeltaTime * 18.0f);
  for (std::uint32_t axis = 0; axis < 2; ++axis)
  {
    float* p = axis == 0 ? pX : pY;
    const float fMax = axis == 0 ? vMax.x : vMax.y;
    if (p == nullptr)
      continue;
    if (*p > fMax + 0.5f && m_fDeltaTime > 0.0f && !m_Theme.m_bReducedMotion)
    {
      *p = fMax + (*p - fMax) * fGlide;
      RequestRedraw(0.0f);
    }
    else
    {
      *p = plUiMath::Min(*p, fMax);
    }
    *p = plUiMath::Max(*p, 0.0f);
  }

  // A pan that EndScrollFrame() started follows the mouse here, before the content is placed, so it moves this frame.
  if (bPan && m_uiActiveId == MakeSubId(id, "##pan"))
  {
    if (m_Input.IsButtonDown(static_cast<plUiMouseButton>(m_uiActivePressButton)))
    {
      const plUiVec2 vDelta = m_Input.m_vMousePos - m_vPrevMousePos;
      if (pX != nullptr)
        *pX = plUiMath::Clamp(*pX - vDelta.x, 0.0f, vMax.x);
      if (pY != nullptr)
        *pY = plUiMath::Clamp(*pY - vDelta.y, 0.0f, vMax.y);
      SetCursor(plUiCursor::Move);
    }
    else
    {
      m_uiActiveId = 0;
    }
  }

  const bool bHovered = IsCurrentLayerHovered() && Hit(rect, m_Input.m_vMousePos) && IsMouseInHitClip();
  if (bHovered)
    m_uiWheelTarget = id;

  // The wheel (in logical pixels) goes to the innermost hovered area and is used up by it. The area that was innermost
  // last frame takes it here, so the content moves this frame; otherwise EndScrollFrame() hands it to the innermost
  // hovered area, because inner areas end before outer ones.
  if (bHovered && m_uiPrevWheelTarget == id && !m_Input.m_vWheel.IsZero() && (bShowX || bShowY))
    ApplyScrollWheel(m_Input, pX, pY, bShowX, bShowY, vMax);

  // Scrollbars: drag the thumb, or press the track to page towards the mouse.
  for (std::uint32_t axis = 0; axis < 2; ++axis)
  {
    const bool bVert = axis == 1;
    float* p = bVert ? pY : pX;
    if (p == nullptr || !(bVert ? bShowY : bShowX))
      continue;

    const float fMax = bVert ? vMax.y : vMax.x;
    const float fView = bVert ? fViewH : fViewW;
    const float fContent = bVert ? vContent.y : vContent.x;
    const plUiRect track = bVert ? plUiRect(rect.x + rect.width - fBar, rect.y + 2.0f, fBar, fViewH - 4.0f)
                                    : plUiRect(rect.x + 2.0f, rect.y + rect.height - fBar, fViewW - 4.0f, fBar);
    const float fTrackLen = bVert ? track.height : track.width;
    const float fThumbLen = plUiMath::Min(fTrackLen, plUiMath::Max(m_Theme.m_fScrollbarMinThumb, fTrackLen * (fView / fContent)));
    const float fThumbPos = (bVert ? track.y : track.x) + (fMax > 0.0f ? *p / fMax : 0.0f) * (fTrackLen - fThumbLen);
    const plUiRect thumb = bVert ? plUiRect(track.x, fThumbPos, track.width, fThumbLen) : plUiRect(fThumbPos, track.y, fThumbLen, track.height);

    const plUiId thumbId = MakeSubId(id, bVert ? "##vthumb" : "##hthumb");
    const plUiId trackId = MakeSubId(id, bVert ? "##vtrack" : "##htrack");
    const float fMouse = bVert ? m_Input.m_vMousePos.y : m_Input.m_vMousePos.x;

    bool bThumbHeld = false;
    ButtonBehavior(thumbId, thumb, nullptr, &bThumbHeld);
    if (WasPressedOn(thumbId))
      m_fDragOffset = fMouse - fThumbPos;
    else if (bThumbHeld && fTrackLen > fThumbLen)
      *p = plUiMath::Clamp((fMouse - m_fDragOffset - (bVert ? track.y : track.x)) / (fTrackLen - fThumbLen) * fMax, 0.0f, fMax);

    if (!Hit(thumb, m_Input.m_vMousePos))
    {
      ButtonBehavior(trackId, track);
      if (WasPressedOn(trackId))
        *p = plUiMath::Clamp(*p + (fMouse < fThumbPos ? -1.0f : 1.0f) * fView * 0.9f, 0.0f, fMax);
    }
  }

  if (bFrame)
  {
    m_pBuilder->AddRect(rect, m_Theme.m_Surface, plUiTheme::Slant(8.0f));
    m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
  }

  const float fInset = bFrame ? 2.0f : 0.0f;
  const plUiRect view(rect.x + fInset, rect.y + fInset, fViewW - fInset * 2.0f, fViewH - fInset * 2.0f);
  const bool bAccessPushed = PushAccessParent(Access(id, plUiAccessRole::ScrollArea, rect));
  m_pBuilder->PushClip(view);
  PushHitClip(view);

  ScrollFrame& frame = m_ScrollStack.emplace_back();
  frame.m_bAccessPushed = bAccessPushed;
  frame.m_Id = id;
  frame.m_Rect = rect;
  frame.m_View = view;
  frame.m_vContent = vContent;
  frame.m_vMax = vMax;
  frame.m_pX = pX;
  frame.m_pY = pY;
  frame.m_bShowX = bShowX;
  frame.m_bShowY = bShowY;
  frame.m_bFrame = bFrame;
  frame.m_bPan = bPan;

  const float fPad = bFrame ? kScrollPadding : 0.0f;
  out_vOrigin = plUiVec2(rect.x + fPad - (pX != nullptr ? *pX : 0.0f), rect.y + fPad - (pY != nullptr ? *pY : 0.0f));
  return out_vOrigin.y;
}

void plUiContext::EndScrollFrame()
{
  if (m_ScrollStack.empty())
    return;

  const ScrollFrame frame = m_ScrollStack.back();
  m_ScrollStack.pop_back();
  PopHitClip();
  m_pBuilder->PopClip();
  PopAccessParent(frame.m_bAccessPushed);

  // A pan starts on a middle press anywhere in the view, or a left press no widget inside took. The content has run
  // by now, so a widget that wanted the press already owns it.
  if (frame.m_bPan && m_uiActiveId == 0 && IsCurrentLayerHovered() && Hit(frame.m_View, m_Input.m_vMousePos) && IsMouseInHitClip())
  {
    for (const plUiMouseButton button : {plUiMouseButton::Middle, plUiMouseButton::Left})
    {
      if (m_Input.WasButtonPressed(button))
      {
        m_uiActiveId = MakeSubId(frame.m_Id, "##pan");
        m_uiActivePressButton = static_cast<plUiId>(button);
        SetCursor(plUiCursor::Move);
        break;
      }
    }
  }

  if (!m_Input.m_vWheel.IsZero() && IsCurrentLayerHovered() && Hit(frame.m_Rect, m_Input.m_vMousePos) && IsMouseInHitClip() && (frame.m_bShowX || frame.m_bShowY))
  {
    ApplyScrollWheel(m_Input, frame.m_pX, frame.m_pY, frame.m_bShowX, frame.m_bShowY, frame.m_vMax);
    RequestRedraw(0.0f);
  }

  // Thumbs: thin, and wider with a stronger ink while hovered or dragged.
  const float fBar = m_Theme.m_fScrollbarSize;
  const plUiRect& rect = frame.m_Rect;
  for (std::uint32_t axis = 0; axis < 2; ++axis)
  {
    const bool bVert = axis == 1;
    const float* p = bVert ? frame.m_pY : frame.m_pX;
    if (p == nullptr || !(bVert ? frame.m_bShowY : frame.m_bShowX))
      continue;

    const float fViewH = rect.height - (frame.m_bShowX ? fBar : 0.0f);
    const float fViewW = rect.width - (frame.m_bShowY ? fBar : 0.0f);
    const float fMax = bVert ? frame.m_vMax.y : frame.m_vMax.x;
    const float fView = bVert ? fViewH : fViewW;
    const float fContent = bVert ? frame.m_vContent.y : frame.m_vContent.x;
    const plUiRect track = bVert ? plUiRect(rect.x + rect.width - fBar, rect.y + 2.0f, fBar, fViewH - 4.0f)
                                    : plUiRect(rect.x + 2.0f, rect.y + rect.height - fBar, fViewW - 4.0f, fBar);
    const float fTrackLen = bVert ? track.height : track.width;
    const float fThumbLen = plUiMath::Min(fTrackLen, plUiMath::Max(m_Theme.m_fScrollbarMinThumb, fTrackLen * (fView / fContent)));
    const float fThumbPos = (bVert ? track.y : track.x) + (fMax > 0.0f ? *p / fMax : 0.0f) * (fTrackLen - fThumbLen);

    const plUiId thumbId = MakeSubId(frame.m_Id, bVert ? "##vthumb" : "##hthumb");
    const bool bActive = m_uiActiveId == thumbId;
    const bool bOver = bActive || (IsCurrentLayerHovered() && Hit(track, m_Input.m_vMousePos) && IsMouseInHitClip());
    const float fThick = bOver ? 6.0f : 3.0f;
    const float fOffset = fBar - fThick - 2.0f;
    const plUiRect thumb = bVert ? plUiRect(track.x + fOffset, fThumbPos, fThick, fThumbLen) : plUiRect(fThumbPos, track.y + fOffset, fThumbLen, fThick);
    m_pBuilder->AddRect(thumb, bActive ? m_Theme.m_AccentInk : (bOver ? m_Theme.m_TextFaint : m_Theme.m_LineStrong), fThick * 0.5f);
  }
}

float plUiContext::BeginScrollArea(const plUiRect& rect, float fContentHeight, float& ref_fScrollY, bool bFrame)
{
  return BeginScrollArea(GetId(reinterpret_cast<std::uint64_t>(&ref_fScrollY)), rect, fContentHeight, ref_fScrollY, {.m_bFrame = bFrame}).y;
}

float plUiContext::BeginScrollArea(plUiId id, const plUiRect& rect, float fContentHeight, float& ref_fScrollY, bool bFrame)
{
  return BeginScrollArea(id, rect, fContentHeight, ref_fScrollY, {.m_bFrame = bFrame}).y;
}

plUiVec2 plUiContext::BeginScrollArea(plUiId id, const plUiRect& rect, float fContentHeight, float& ref_fScrollY, const plUiScrollAreaOptions& options)
{
  plUiVec2 vOrigin;
  BeginScrollFrame(id, rect, plUiVec2(0.0f, fContentHeight), nullptr, &ref_fScrollY, options.m_bFrame, vOrigin, options.m_bDragToPan);
  return vOrigin;
}

void plUiContext::EndScrollArea()
{
  EndScrollFrame();
}

void plUiContext::EndScrollArea(const plUiRect& rect, float fContentHeight, float fScrollY)
{
  PLUI_IGNORE_UNUSED(rect);
  PLUI_IGNORE_UNUSED(fContentHeight);
  PLUI_IGNORE_UNUSED(fScrollY);
  EndScrollFrame();
}

plUiVec2 plUiContext::BeginScrollArea2D(plUiId id, const plUiRect& rect, const plUiVec2& vContentSize, plUiVec2& ref_vScroll, bool bFrame, bool bDragToPan)
{
  return BeginScrollArea2D(id, rect, vContentSize, ref_vScroll, {.m_bFrame = bFrame, .m_bDragToPan = bDragToPan});
}

plUiVec2 plUiContext::BeginScrollArea2D(plUiId id, const plUiRect& rect, const plUiVec2& vContentSize, plUiVec2& ref_vScroll, const plUiScrollAreaOptions& options)
{
  plUiVec2 vOrigin;
  BeginScrollFrame(id, rect, vContentSize, &ref_vScroll.x, &ref_vScroll.y, options.m_bFrame, vOrigin, options.m_bDragToPan);
  return vOrigin;
}

void plUiContext::EndScrollArea2D()
{
  EndScrollFrame();
}

// --- Canvas ---

plUiCanvas plUiContext::BeginCanvas(plUiId id, const plUiRect& rect, plUiCanvasState& ref_state, const plUiCanvasDesc& desc)
{
  ref_state.m_fZoom = plUiMath::Clamp(ref_state.m_fZoom, desc.m_fMinZoom, desc.m_fMaxZoom);

  const float fInset = desc.m_bFrame ? 2.0f : 0.0f;
  const plUiRect view(rect.x + fInset, rect.y + fInset, plUiMath::Max(0.0f, rect.width - fInset * 2.0f), plUiMath::Max(0.0f, rect.height - fInset * 2.0f));

  // A pan that EndCanvas() started follows the mouse here, before the content is placed, so it moves this frame.
  if (m_uiActiveId == MakeSubId(id, "##pan"))
  {
    if (m_Input.IsButtonDown(static_cast<plUiMouseButton>(m_uiActivePressButton)))
    {
      ref_state.m_vPan -= (m_Input.m_vMousePos - m_vPrevMousePos) / ref_state.m_fZoom;
      SetCursor(plUiCursor::Move);
    }
    else
    {
      m_uiActiveId = 0;
    }
  }

  // The wheel goes to the innermost hovered area, as for scroll areas: the canvas that took it last frame takes it here.
  const bool bHovered = IsCurrentLayerHovered() && Hit(view, m_Input.m_vMousePos) && IsMouseInHitClip();
  if (bHovered)
    m_uiWheelTarget = id;
  if (bHovered && m_uiPrevWheelTarget == id && !m_Input.m_vWheel.IsZero())
    ApplyCanvasWheel(m_Input, ref_state, view, desc);

  if (desc.m_bFrame)
  {
    m_pBuilder->AddRect(rect, m_Theme.m_Surface, plUiTheme::Slant(8.0f));
    m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
  }

  m_pBuilder->PushClip(view);
  PushHitClip(view);

  plUiCanvas canvas;
  canvas.m_View = view;
  canvas.m_vPan = ref_state.m_vPan;
  canvas.m_fZoom = ref_state.m_fZoom;

  // Grid dots on multiples of the pitch. Zoomed out, the pitch doubles until the dots are at least 16 pixels apart.
  if (desc.m_fGridPitch > 0.0f)
  {
    float fPitch = desc.m_fGridPitch;
    for (std::uint32_t i = 0; i < 16 && fPitch * canvas.m_fZoom < 16.0f; ++i)
      fPitch *= 2.0f;

    const float fStep = fPitch * canvas.m_fZoom;
    const float fDot = plUiMath::Clamp(2.0f * canvas.m_fZoom, 1.0f, 3.0f);
    const plUiVec2 vFirst = canvas.ToScreen(plUiVec2(plUiMath::Floor(canvas.m_vPan.x / fPitch) * fPitch, plUiMath::Floor(canvas.m_vPan.y / fPitch) * fPitch));
    m_pBuilder->AddDotGrid(view, vFirst, fStep, fDot * 0.5f, m_Theme.m_Line);
  }

  CanvasFrame& frame = m_CanvasStack.emplace_back();
  frame.m_Id = id;
  frame.m_View = view;
  frame.m_pState = &ref_state;
  frame.m_Desc = desc;
  frame.m_Canvas = canvas;
  frame.m_bAccessPushed = PushAccessParent(Access(id, plUiAccessRole::Canvas, view));
  return canvas;
}

void plUiContext::EndCanvas()
{
  if (m_CanvasStack.empty())
    return;

  const CanvasFrame frame = m_CanvasStack.back();
  m_CanvasStack.pop_back();
  PopHitClip();
  m_pBuilder->PopClip();
  PopAccessParent(frame.m_bAccessPushed);

  const bool bHovered = IsCurrentLayerHovered() && Hit(frame.m_View, m_Input.m_vMousePos) && IsMouseInHitClip();

  // A pan starts on a middle press anywhere in the view, or a left press no node took. The content has run by now, so
  // a node that wanted the press already owns it.
  if (m_uiActiveId == 0 && bHovered)
  {
    for (const plUiMouseButton button : {plUiMouseButton::Middle, plUiMouseButton::Left})
    {
      if (m_Input.WasButtonPressed(button))
      {
        m_uiActiveId = MakeSubId(frame.m_Id, "##pan");
        m_uiActivePressButton = static_cast<plUiId>(button);
        SetCursor(plUiCursor::Move);
        break;
      }
    }
  }

  if (bHovered && !m_Input.m_vWheel.IsZero())
  {
    ApplyCanvasWheel(m_Input, *frame.m_pState, frame.m_View, frame.m_Desc);
    RequestRedraw(0.0f);
  }
}

bool plUiContext::CanvasNode(plUiId id, plUiVec2& ref_vPos, const plUiVec2& vSize, bool* out_pHovered, bool* out_pDragging)
{
  PLUI_ASSERT(!m_CanvasStack.empty(), "CanvasNode() needs a BeginCanvas()");
  const plUiCanvas& canvas = m_CanvasStack.back().m_Canvas;

  // A held node follows the mouse once it has moved a few pixels from the press, so a click does not nudge it.
  bool bDragging = false;
  if (m_uiActiveId == id && m_uiActivePressButton == static_cast<plUiId>(plUiMouseButton::Left) && m_Input.IsButtonDown(plUiMouseButton::Left))
  {
    if (!m_bCanvasNodeMoved && (m_Input.m_vMousePos - m_vCanvasNodePress).GetLengthSquared() > 9.0f)
    {
      m_bCanvasNodeMoved = true;
      ref_vPos += (m_vPrevMousePos - m_vCanvasNodePress) / canvas.m_fZoom;
    }
    if (m_bCanvasNodeMoved)
    {
      ref_vPos += (m_Input.m_vMousePos - m_vPrevMousePos) / canvas.m_fZoom;
      SetCursor(plUiCursor::Move);
    }
    bDragging = m_bCanvasNodeMoved;
  }

  const plUiRect rect = canvas.ToScreen(plUiRect(ref_vPos.x, ref_vPos.y, vSize.x, vSize.y));

  // A screen reader selects a node like a press on it (taken before ButtonBehavior() would take it as a click), and
  // scrolls it into view by panning the canvas.
  const bool bAccessSelect = TakeAccessAction(id, plUiAccessAction::Select);
  if (TakeAccessAction(id, plUiAccessAction::ScrollIntoView))
  {
    CanvasFrame& frame = m_CanvasStack.back();
    PanCanvasToShow(*frame.m_pState, plUiRect(ref_vPos.x, ref_vPos.y, vSize.x, vSize.y), plUiVec2(frame.m_View.width, frame.m_View.height));
    RequestRedraw(0.0f);
  }

  ButtonBehavior(id, rect, out_pHovered);

  // A node is a group a screen reader calls "node"; the app names it with SetNextAccessName() before this call.
  Access(id, plUiAccessRole::Group, rect).RoleDescription("node").Actions(plUiAccessAction::Select | plUiAccessAction::ScrollIntoView);

  const bool bPressed = WasPressedOn(id) || bAccessSelect;
  if (bPressed)
  {
    m_bCanvasNodeMoved = false;
    m_vCanvasNodePress = m_Input.m_vMousePos;
  }

  if (out_pDragging != nullptr)
    *out_pDragging = bDragging;
  return bPressed;
}

void plUiContext::ZoomCanvas(plUiCanvasState& ref_state, float fNewZoom, const plUiVec2& vViewPoint, const plUiCanvasDesc& desc)
{
  const float fOld = ref_state.m_fZoom;
  const float fNew = plUiMath::Clamp(fNewZoom, desc.m_fMinZoom, desc.m_fMaxZoom);
  const plUiVec2 vAnchor = ref_state.m_vPan + vViewPoint / fOld;
  ref_state.m_fZoom = fNew;
  ref_state.m_vPan = vAnchor - vViewPoint / fNew;
}

void plUiContext::FrameCanvas(plUiCanvasState& ref_state, const plUiRect& canvasRect, const plUiVec2& vViewSize, float fPadding, const plUiCanvasDesc& desc)
{
  const float fRoomX = plUiMath::Max(1.0f, vViewSize.x - fPadding * 2.0f);
  const float fRoomY = plUiMath::Max(1.0f, vViewSize.y - fPadding * 2.0f);
  float fZoom = plUiMath::Min(1.0f, plUiMath::Min(fRoomX / plUiMath::Max(1.0f, canvasRect.width), fRoomY / plUiMath::Max(1.0f, canvasRect.height)));
  fZoom = plUiMath::Clamp(fZoom, desc.m_fMinZoom, desc.m_fMaxZoom);

  // Centred in the view.
  ref_state.m_fZoom = fZoom;
  ref_state.m_vPan = plUiVec2(canvasRect.x + canvasRect.width * 0.5f, canvasRect.y + canvasRect.height * 0.5f) - vViewSize * (0.5f / fZoom);
}

void plUiContext::PanCanvasToShow(plUiCanvasState& ref_state, const plUiRect& canvasRect, const plUiVec2& vViewSize)
{
  ScrollToMakeVisible(ref_state.m_vPan, vViewSize / ref_state.m_fZoom, canvasRect);
}

plUiRect plUiContext::GetScrollViewRect() const
{
  return m_ScrollStack.empty() ? m_Viewport : m_ScrollStack.back().m_View;
}

// --- Rows and feedback ---

bool plUiContext::TreeNode(const plUiRect& rect, std::uint32_t uiDepth, plUiStringView sLabel, bool bSelected, bool* pExpanded)
{
  return TreeNode(GetId(sLabel), rect, uiDepth, sLabel, bSelected, pExpanded);
}

bool plUiContext::TreeNode(plUiId id, const plUiRect& rect, std::uint32_t uiDepth, plUiStringView sLabel, bool bSelected, bool* pExpanded)
{
  const float fIndent = static_cast<float>(uiDepth) * kTreeIndentPerLevel;
  bool bHot = false;
  bool bFocused = false;
  bool bClicked = PressableBehavior(id, rect, false, &bHot, nullptr, &bFocused);

  if (bFocused && IsKeyboardLayer() && pExpanded != nullptr)
  {
    if (KeyPressed(plUiKey::Right))
      *pExpanded = true;
    if (KeyPressed(plUiKey::Left))
      *pExpanded = false;
  }

  plUiAccessRequest request;
  if (pExpanded != nullptr && TakeAccessRequest(id, plUiAccessAction::Expand | plUiAccessAction::Collapse, request))
    *pExpanded = request.m_Action == plUiAccessAction::Expand;

  {
    // The state after this frame's click, which flips the expansion below.
    plUiAccessBuilder b = Access(id, plUiAccessRole::TreeItem, rect);
    b.Name(sLabel).Selected(bSelected).Level(uiDepth + 1).Focusable().Actions(plUiAccessAction::Select | plUiAccessAction::Focus);
    if (pExpanded != nullptr)
      b.Expanded(bClicked ? !*pExpanded : *pExpanded).Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
  }

  if (bSelected)
    m_pBuilder->AddRect(rect, plUiTheme::Mix(m_Theme.m_Field, m_Theme.m_Accent, m_Theme.m_bLight ? 0.14f : 0.22f), plUiTheme::Slant(5.0f));
  else if (bHot)
    m_pBuilder->AddRect(rect, m_Theme.m_Raised, plUiTheme::Slant(5.0f));
  if (bFocused)
    DrawFocusRing(rect, plUiTheme::Slant(5.0f));

  // Rows with children (pExpanded set) get a chevron and a heavier label.
  if (pExpanded != nullptr)
  {
    m_pBuilder->AddPath(*pExpanded ? plUiIcons::kChevronDown : plUiIcons::kChevronRight,
      plUiRect(rect.x + fIndent + 6.0f, rect.y + rect.height * 0.5f - 5.0f, 10.0f, 10.0f), m_Theme.m_TextDim);
  }

  Label(pExpanded != nullptr ? plUiFontSlot::SemiBold : plUiFontSlot::Body,
    plUiRect(rect.x + fIndent + 22.0f, rect.y, rect.width - fIndent - 28.0f, rect.height),
    sLabel, 12.5f, (bSelected || bHot) ? m_Theme.m_Text : m_Theme.m_TextDim);

  if (!bClicked)
    return false;

  if (pExpanded != nullptr)
    *pExpanded = !(*pExpanded);
  return true;
}

float plUiContext::Badge(float x, float y, plUiStringView sLabel, const plUiColor8& accentColor)
{
  const float fW = MeasureTextWidth(plUiFontSlot::SemiBold, sLabel, 11.5f) + 20.0f;
  const plUiRect r(x, y, fW, 24.0f);
  Access(GetId(sLabel), plUiAccessRole::Text, r).Name(sLabel);
  m_pBuilder->AddRect(r, plUiTheme::Fade(accentColor, m_Theme.m_bLight ? 0.14f : 0.20f), plUiTheme::Slant(6.0f));
  m_pBuilder->AddRectOutline(r, plUiTheme::Fade(accentColor, 0.55f), 1.0f, plUiTheme::Slant(6.0f));
  Label(plUiFontSlot::SemiBold, r, sLabel, 11.5f, m_Theme.m_bLight ? plUiTheme::Mix(accentColor, m_Theme.m_Text, 0.35f) : accentColor, plUiTextHAlign::Center);
  return fW;
}

bool plUiContext::Callout(const plUiRect& rect, plUiStringView sTitle, plUiStringView sBody, bool bDismissible)
{
  return Callout(GetId(sTitle), rect, sTitle, sBody, bDismissible);
}

bool plUiContext::Callout(plUiId id, const plUiRect& rect, plUiStringView sTitle, plUiStringView sBody, bool bDismissible)
{
  m_pBuilder->AddRect(rect, m_Theme.m_Surface, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRectOutline(rect, m_Theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
  m_pBuilder->AddRect(plUiRect(rect.x + 1.0f, rect.y + 8.0f, 3.0f, rect.height - 16.0f), m_Theme.m_Accent, 1.5f);

  Label(plUiFontSlot::SemiBold, plUiRect(rect.x + 14.0f, rect.y + 8.0f, rect.width - 42.0f, 16.0f), sTitle, 12.5f, m_Theme.m_Text);
  Label(plUiFontSlot::Body, plUiRect(rect.x + 14.0f, rect.y + 26.0f, rect.width - 26.0f, 16.0f), sBody, 11.5f, m_Theme.m_TextDim);

  const bool bGroupPushed = PushAccessParent(Access(id, plUiAccessRole::Group, rect).Name(sTitle).Description(sBody));
  if (!bDismissible)
  {
    PopAccessParent(bGroupPushed);
    return false;
  }

  const plUiRect closeRect(rect.x + rect.width - 26.0f, rect.y + 8.0f, 18.0f, 18.0f);
  bool bHot = false;
  bool bFocused = false;
  const bool bClicked = PressableBehavior(MakeSubId(id, "##dismiss"), closeRect, false, &bHot, nullptr, &bFocused);
  AccessPressable(MakeSubId(id, "##dismiss"), plUiAccessRole::Button, closeRect, "Dismiss", false);
  PopAccessParent(bGroupPushed);
  m_pBuilder->AddPath(plUiIcons::kClose, plUiRect(closeRect.x + 4.5f, closeRect.y + 4.5f, 9.0f, 9.0f), bHot ? m_Theme.m_Text : m_Theme.m_TextFaint);
  if (bFocused)
    DrawFocusRing(closeRect, plUiVec4(4.0f));
  return bClicked;
}

// --- Splitter ---

bool plUiContext::Splitter(plUiId id, const plUiRect& rect, bool bVertical, float& ref_fSplit, float fMinA, float fMinB, plUiRect& out_rectA,
  plUiRect& out_rectB, float fDefaultSplit)
{
  const plUiSplitterResult result = Splitter(id, rect, ref_fSplit, {.m_bVertical = bVertical, .m_fMinA = fMinA, .m_fMinB = fMinB, .m_fDefaultSplit = fDefaultSplit});
  out_rectA = result.m_A;
  out_rectB = result.m_B;
  return result.m_bChanged;
}

plUiSplitterResult plUiContext::Splitter(plUiId id, const plUiRect& rect, float& ref_fSplit, const plUiSplitterOptions& options)
{
  const bool bVertical = options.m_bVertical;
  const float fMinA = options.m_fMinA;
  const float fMinB = options.m_fMinB;
  const float fDefaultSplit = options.m_fDefaultSplit;
  plUiSplitterResult result;
  plUiRect& out_rectA = result.m_A;
  plUiRect& out_rectB = result.m_B;
  const float fThick = m_Theme.m_fSplitterThickness;
  const float fStart = bVertical ? rect.x : rect.y;
  const float fAvail = plUiMath::Max(0.0f, (bVertical ? rect.width : rect.height) - fThick);
  const float fHi = plUiMath::Max(fMinA, fAvail - fMinB);
  auto clampSplit = [&](float v) { return plUiMath::Min(plUiMath::Max(v, fMinA), fHi); };

  const float fBefore = ref_fSplit;
  ref_fSplit = clampSplit(ref_fSplit);

  // The handle is a Tab stop. Focused, the arrows across it move it (Shift for bigger steps), Home and End push it to the
  // minimum size of either pane and Enter resets it, as the WAI-ARIA window splitter does.
  bool bFocused = FocusTabStop(id);
  if (bFocused && IsKeyboardLayer())
  {
    const float fStep = m_Input.m_Modifiers.m_bShift ? 50.0f : 10.0f;
    if (KeyPressed(bVertical ? plUiKey::Left : plUiKey::Up))
      ref_fSplit = clampSplit(ref_fSplit - fStep);
    if (KeyPressed(bVertical ? plUiKey::Right : plUiKey::Down))
      ref_fSplit = clampSplit(ref_fSplit + fStep);
    if (KeyPressed(plUiKey::Home))
      ref_fSplit = fMinA;
    if (KeyPressed(plUiKey::End))
      ref_fSplit = fHi;
    if (KeyPressed(plUiKey::Enter, false))
      ref_fSplit = clampSplit(fDefaultSplit >= 0.0f ? fDefaultSplit : fAvail * 0.5f);
  }

  const plUiRect handle = bVertical ? plUiRect(rect.x + ref_fSplit, rect.y, fThick, rect.height) : plUiRect(rect.x, rect.y + ref_fSplit, rect.width, fThick);
  bool bHovered = false;
  bool bHeld = false;
  ButtonBehavior(id, handle, &bHovered, &bHeld);

  const float fMouse = bVertical ? m_Input.m_vMousePos.x : m_Input.m_vMousePos.y;
  if (WasPressedOn(id))
  {
    SetFocus(id); // without the focus ring, like any press
    if (m_Input.m_uiClickCount >= 2)
      ref_fSplit = clampSplit(fDefaultSplit >= 0.0f ? fDefaultSplit : fAvail * 0.5f);
    m_fDragOffset = fMouse - (fStart + ref_fSplit);
  }
  else if (bHeld)
  {
    ref_fSplit = clampSplit(fMouse - fStart - m_fDragOffset);
  }

  if (bHovered || bHeld)
    SetCursor(bVertical ? plUiCursor::ResizeEW : plUiCursor::ResizeNS);

  plUiAccessRequest request;
  if (TakeAccessRequest(id, plUiAccessAction::SetValue, request) && request.m_bHasNumber)
    ref_fSplit = clampSplit(static_cast<float>(request.m_fValue));

  Access(id, plUiAccessRole::Separator, handle).Range(ref_fSplit, fMinA, fHi).Focusable().Actions(plUiAccessAction::SetValue | plUiAccessAction::Focus);

  // A hairline in the middle of the handle, a 2 px accent bar while hovered or dragged.
  const float fLine = bHovered || bHeld ? 2.0f : 1.0f;
  const plUiColor8 lineColor = bHovered || bHeld ? m_Theme.m_Accent : m_Theme.m_Line;
  const float fMid = fStart + ref_fSplit + fThick * 0.5f - fLine * 0.5f;
  if (bVertical)
    m_pBuilder->AddRect(plUiRect(fMid, rect.y, fLine, rect.height), lineColor);
  else
    m_pBuilder->AddRect(plUiRect(rect.x, fMid, rect.width, fLine), lineColor);

  if (bFocused)
    DrawFocusRing(handle, plUiVec4(0.0f));

  if (bVertical)
  {
    out_rectA = plUiRect(rect.x, rect.y, ref_fSplit, rect.height);
    out_rectB = plUiRect(rect.x + ref_fSplit + fThick, rect.y, plUiMath::Max(0.0f, rect.width - ref_fSplit - fThick), rect.height);
  }
  else
  {
    out_rectA = plUiRect(rect.x, rect.y, rect.width, ref_fSplit);
    out_rectB = plUiRect(rect.x, rect.y + ref_fSplit + fThick, rect.width, plUiMath::Max(0.0f, rect.height - ref_fSplit - fThick));
  }
  result.m_bChanged = ref_fSplit != fBefore;
  return result;
}

// --- Tab bar ---

bool plUiContext::TabBar(plUiId id, const plUiRect& rect, plUiSpan<const plUiTabItem> items, std::uint32_t& ref_uiSelected, std::uint32_t* out_pClosedIndex)
{
  std::uint32_t uiClosedDummy = plUiInvalidIndex;
  std::uint32_t& out_uiClosedIndex = out_pClosedIndex != nullptr ? *out_pClosedIndex : uiClosedDummy;
  out_uiClosedIndex = plUiInvalidIndex;
  const std::uint32_t uiCount = items.size();
  const std::uint32_t uiBefore = ref_uiSelected;
  const float fSize = m_Theme.m_fFontSize;

  m_pBuilder->AddRect(rect, m_Theme.m_Surface);
  HLine(rect.x, rect.y + rect.height - 1.0f, rect.width, m_Theme.m_Line);
  if (uiCount == 0)
    return false;

  // Tab widths: label, optional badge pill and close button, within the theme's limits.
  plUiSmallArray<float, 16> widths;
  plUiSmallArray<float, 16> badgeW;
  float fTotal = 0.0f;
  for (const plUiTabItem& item : items)
  {
    const float fBadge = item.m_sBadge.empty() ? 0.0f : MeasureTextWidth(plUiFontSlot::SemiBold, item.m_sBadge, 11.0f) + 12.0f;
    const float fW = MeasureTextWidth(plUiFontSlot::Body, item.m_sLabel, fSize) + 28.0f + (fBadge > 0.0f ? fBadge + 6.0f : 0.0f) + (item.m_bClosable ? 18.0f : 0.0f);
    widths.push_back(plUiMath::Clamp(fW, m_Theme.m_fTabMinWidth, m_Theme.m_fTabMaxWidth));
    badgeW.push_back(fBadge);
    fTotal += widths.back();
  }

  const bool bOverflow = fTotal > rect.width;
  const plUiRect strip(rect.x, rect.y, rect.width - (bOverflow ? kTabArrowWidth * 2.0f : 0.0f), rect.height);
  const float fMaxScroll = plUiMath::Max(0.0f, fTotal - strip.width);
  float& ref_fScroll = m_TabScroll[id];

  bool bFocused = FocusTabStop(id);
  if (bFocused && IsKeyboardLayer())
  {
    if (KeyPressed(plUiKey::Left))
      ref_uiSelected = (ref_uiSelected + uiCount - 1) % uiCount;
    if (KeyPressed(plUiKey::Right))
      ref_uiSelected = (ref_uiSelected + 1) % uiCount;
    if (KeyPressed(plUiKey::Home))
      ref_uiSelected = 0;
    if (KeyPressed(plUiKey::End))
      ref_uiSelected = uiCount - 1;
    // Delete closes the selected tab, as the close button would.
    if (ref_uiSelected < uiCount && items[ref_uiSelected].m_bClosable && KeyPressed(plUiKey::Delete))
      out_uiClosedIndex = ref_uiSelected;
  }

  if (IsCurrentLayerHovered() && Hit(strip, m_Input.m_vMousePos) && IsMouseInHitClip() && !m_Input.m_vWheel.IsZero())
    ref_fScroll -= m_Input.m_vWheel.y - m_Input.m_vWheel.x;

  if (bOverflow)
  {
    const plUiRect leftRect(strip.x + strip.width, rect.y, kTabArrowWidth, rect.height);
    const plUiRect rightRect(leftRect.x + kTabArrowWidth, rect.y, kTabArrowWidth, rect.height);
    bool bLeftHot = false;
    bool bRightHot = false;
    if (ButtonBehavior(MakeSubId(id, "##left"), leftRect, &bLeftHot))
      ref_fScroll -= kTabArrowStep;
    if (ButtonBehavior(MakeSubId(id, "##right"), rightRect, &bRightHot))
      ref_fScroll += kTabArrowStep;
    m_pBuilder->AddPath(plUiIcons::kChevronLeft, plUiRect(leftRect.x + 6.0f, leftRect.y + rect.height * 0.5f - 5.0f, 10.0f, 10.0f),
      ref_fScroll > 0.5f ? (bLeftHot ? m_Theme.m_Text : m_Theme.m_TextDim) : m_Theme.m_TextFaint);
    m_pBuilder->AddPath(plUiIcons::kChevronRight, plUiRect(rightRect.x + 6.0f, rightRect.y + rect.height * 0.5f - 5.0f, 10.0f, 10.0f),
      ref_fScroll < fMaxScroll - 0.5f ? (bRightHot ? m_Theme.m_Text : m_Theme.m_TextDim) : m_Theme.m_TextFaint);
  }

  const bool bListPushed = PushAccessParent(Access(id, plUiAccessRole::TabList, rect).Focusable().Actions(plUiAccessAction::Focus));
  m_pBuilder->PushClip(strip);
  PushHitClip(strip);
  PushId(id);

  float x = 0.0f;
  std::uint32_t uiNewSelection = ref_uiSelected;
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const plUiTabItem& item = items[i];
    const plUiRect r(strip.x + x - plUiMath::Clamp(ref_fScroll, 0.0f, fMaxScroll), rect.y, widths[i], rect.height);
    x += widths[i];

    const plUiId tabId = GetId(static_cast<std::uint64_t>(i));
    const plUiRect closeRect(r.x + r.width - 24.0f, r.y + r.height * 0.5f - 8.0f, 16.0f, 16.0f);

    // The close button runs first so it takes the press before the tab under it.
    bool bCloseHot = false;
    if (item.m_bClosable && ButtonBehavior(MakeSubId(tabId, "##close"), closeRect, &bCloseHot))
      out_uiClosedIndex = i;

    bool bHot = false;
    if (ButtonBehavior(tabId, r, &bHot))
      uiNewSelection = i;
    if (WasPressedOn(tabId))
    {
      SetFocus(id);
      bFocused = true;
    }

    if (ButtonBehavior(MakeSubId(tabId, "##middle"), r, nullptr, nullptr, plUiMouseButton::Middle) && item.m_bClosable)
      out_uiClosedIndex = i;

    {
      // While the tab list has the focus, the selected tab is what screen readers report as focused.
      const bool bTabPushed = PushAccessParent(
        Access(tabId, plUiAccessRole::Tab, r).Name(item.m_sLabel).Value(item.m_sBadge).Selected(i == uiNewSelection).PosInSet(i + 1, uiCount).Actions(plUiAccessAction::Select));
      if (item.m_bClosable)
      {
        plUiString sClose("Close ");
        sClose.append(item.m_sLabel);
        Access(MakeSubId(tabId, "##close"), plUiAccessRole::Button, closeRect).Name(sClose).Actions(plUiAccessAction::Press);
      }
      PopAccessParent(bTabPushed);
      if (bFocused && i == uiNewSelection)
        SetAccessFocus(tabId);
    }

    const bool bSelected = i == ref_uiSelected;
    if (bSelected)
    {
      m_pBuilder->AddRect(plUiRect(r.x, r.y, r.width, r.height - 1.0f), m_Theme.m_Field);
      m_pBuilder->AddRect(plUiRect(r.x, r.y, r.width, 2.0f), m_Theme.m_Accent);
    }
    else if (bHot || bCloseHot)
    {
      m_pBuilder->AddRect(plUiRect(r.x, r.y, r.width, r.height - 1.0f), m_Theme.m_Raised);
    }
    VLine(r.x + r.width - 1.0f, r.y + 6.0f, r.height - 12.0f, m_Theme.m_Line);

    const float fTextRight = r.x + r.width - (item.m_bClosable ? 28.0f : 12.0f) - (badgeW[i] > 0.0f ? badgeW[i] + 6.0f : 0.0f);
    Label(bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(r.x + 14.0f, r.y, plUiMath::Max(0.0f, fTextRight - r.x - 14.0f), r.height),
      item.m_sLabel, fSize, bSelected || bHot ? m_Theme.m_Text : m_Theme.m_TextDim);

    if (badgeW[i] > 0.0f)
    {
      const plUiRect pill(fTextRight + 6.0f, r.y + r.height * 0.5f - 9.0f, badgeW[i], 18.0f);
      m_pBuilder->AddRect(pill, plUiTheme::Fade(m_Theme.m_Accent, m_Theme.m_bLight ? 0.16f : 0.24f), 9.0f);
      Label(plUiFontSlot::SemiBold, pill, item.m_sBadge, 11.0f, m_Theme.m_Text, plUiTextHAlign::Center);
    }

    if (item.m_bClosable && (bSelected || bHot || bCloseHot))
    {
      if (bCloseHot)
        m_pBuilder->AddRect(closeRect, m_Theme.m_Surface, 4.0f);
      m_pBuilder->AddPath(plUiIcons::kClose, plUiRect(closeRect.x + 4.0f, closeRect.y + 4.0f, 8.0f, 8.0f), bCloseHot ? m_Theme.m_Text : m_Theme.m_TextDim);
    }

    if (bSelected && bFocused)
      DrawFocusRing(plUiLayout::Inset(r, 3.0f), plUiTheme::Slant(5.0f));
  }

  PopId();
  PopHitClip();
  m_pBuilder->PopClip();
  PopAccessParent(bListPushed);

  // A new selection scrolls into view.
  ref_uiSelected = uiNewSelection;
  if (ref_uiSelected != uiBefore && ref_uiSelected < uiCount)
  {
    float fTabX = 0.0f;
    for (std::uint32_t i = 0; i < ref_uiSelected; ++i)
      fTabX += widths[i];
    ScrollToMakeVisible(ref_fScroll, strip.width, fTabX, widths[ref_uiSelected]);
  }
  ref_fScroll = plUiMath::Clamp(ref_fScroll, 0.0f, fMaxScroll);

  return ref_uiSelected != uiBefore;
}

// --- Status bar ---

std::uint32_t plUiContext::StatusBar(const plUiRect& rect, plUiSpan<const plUiStatusSegment> segments)
{
  m_pBuilder->AddRect(rect, m_Theme.m_Surface);
  HLine(rect.x, rect.y, rect.width, m_Theme.m_Line);

  const float fSize = m_Theme.m_fFontSize - 1.0f;
  float fLeft = rect.x + 4.0f;
  float fRight = rect.x + rect.width - 4.0f;
  std::uint32_t uiClicked = plUiInvalidIndex;

  const bool bBarPushed = PushAccessParent(Access(GetId("##StatusBar"), plUiAccessRole::StatusBar, rect));
  PushId("##StatusBar");
  for (std::uint32_t i = 0; i < segments.size(); ++i)
  {
    const plUiStatusSegment& seg = segments[i];
    const float fIconW = seg.m_szIconPath != nullptr ? 18.0f : 0.0f;
    const float fW = plUiMath::Max(seg.m_fMinWidth, plUiMath::Ceil(MeasureTextWidth(plUiFontSlot::Body, seg.m_sText, fSize)) + fIconW + 16.0f);

    plUiRect r;
    if (seg.m_bRightAligned)
    {
      fRight -= fW;
      r = plUiRect(fRight, rect.y + 1.0f, fW, rect.height - 1.0f);
      VLine(fRight, rect.y + 5.0f, rect.height - 10.0f, m_Theme.m_Line);
    }
    else
    {
      r = plUiRect(fLeft, rect.y + 1.0f, fW, rect.height - 1.0f);
      fLeft += fW;
      VLine(fLeft, rect.y + 5.0f, rect.height - 10.0f, m_Theme.m_Line);
    }

    const plUiId segId = GetId(static_cast<std::uint64_t>(i));
    Access(segId, seg.m_bClickable ? plUiAccessRole::Button : plUiAccessRole::Text, r)
      .Name(seg.m_sText)
      .Description(seg.m_sTooltip)
      .Actions(seg.m_bClickable ? plUiAccessAction::Press : plUiAccessAction::None);
    bool bHot = false;
    if (seg.m_bClickable)
    {
      if (ButtonBehavior(segId, r, &bHot))
        uiClicked = i;
      if (bHot)
        m_pBuilder->AddRect(r, m_Theme.m_Raised);
    }

    const plUiColor8 ink = seg.m_bAccent ? m_Theme.m_AccentInk : (bHot ? m_Theme.m_Text : m_Theme.m_TextDim);
    if (seg.m_szIconPath != nullptr)
      m_pBuilder->AddPath(seg.m_szIconPath, plUiRect(r.x + 8.0f, r.y + r.height * 0.5f - 6.0f, 12.0f, 12.0f), ink);
    Label(plUiFontSlot::Body, plUiRect(r.x + 8.0f + fIconW, r.y, r.width - 16.0f - fIconW, r.height), seg.m_sText, fSize, ink);

    if (!seg.m_sTooltip.empty())
    {
      if (!seg.m_bClickable)
        ButtonBehavior(segId, r);
      Tooltip(segId, seg.m_sTooltip);
    }
  }
  PopId();
  PopAccessParent(bBarPushed);

  return uiClicked;
}
