// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiDebugOverlay.h>
#include <UiWidgets/UiTheme.h>

#include <algorithm>

namespace
{
  const char* const kFlagNames[] = {"bounds", "ids", "focus", "hover", "active", "stats"};
  const char* const kChipLabels[] = {"Bounds", "IDs", "Focus", "Hover", "Active", "Stats"};
  static_assert(PLUI_ARRAY_SIZE(kFlagNames) == plUiDebugOverlayFlags::Count);
  static_assert(PLUI_ARRAY_SIZE(kChipLabels) == plUiDebugOverlayFlags::Count);

  constexpr plUiStringView kOptionName = "--debug-overlay";
  constexpr plUiStringView kDot = " \xC2\xB7 "; // middle dot, one of the code points every font bakes

  constexpr float kMargin = 16.0f;      ///< panels from the edge of the panel area
  constexpr float kPad = 10.0f;         ///< inside a panel
  constexpr float kTextSize = 12.0f;
  constexpr float kSmallTextSize = 11.0f;
  constexpr float kLineHeight = 18.0f;
  constexpr float kSubLineHeight = 16.0f;
  constexpr float kLabelTextSize = 10.0f;
  constexpr float kLabelHeight = 13.0f;
  constexpr float kStatsWidth = 284.0f;
  constexpr float kSparkHeight = 34.0f;
  constexpr float kToggleBarHeight = 30.0f;

  /// The role groups the outlines are coloured by.
  enum class RoleGroup
  {
    Command,   ///< something to press or pick
    Value,     ///< something that holds a value
    Container, ///< something that holds other nodes
    Text,      ///< text and images
  };

  RoleGroup GetRoleGroup(plUiAccessRole role)
  {
    switch (role)
    {
      case plUiAccessRole::Button:
      case plUiAccessRole::SplitButton:
      case plUiAccessRole::ListItem:
      case plUiAccessRole::ColumnHeader:
      case plUiAccessRole::TreeItem:
      case plUiAccessRole::MenuItem:
      case plUiAccessRole::Tab:
      case plUiAccessRole::Link:
        return RoleGroup::Command;

      case plUiAccessRole::Switch:
      case plUiAccessRole::CheckBox:
      case plUiAccessRole::RadioButton:
      case plUiAccessRole::Slider:
      case plUiAccessRole::SpinButton:
      case plUiAccessRole::ComboBox:
      case plUiAccessRole::TextField:
      case plUiAccessRole::ProgressBar:
        return RoleGroup::Value;

      case plUiAccessRole::Cell:
      case plUiAccessRole::Separator:
      case plUiAccessRole::Tooltip:
      case plUiAccessRole::Status:
      case plUiAccessRole::Alert:
      case plUiAccessRole::Image:
      case plUiAccessRole::Text:
        return RoleGroup::Text;

      default:
        return RoleGroup::Container;
    }
  }

  plUiColor8 GetGroupColor(const plUiTheme& T, RoleGroup group)
  {
    switch (group)
    {
      case RoleGroup::Command: return T.m_AnsiBlue;
      case RoleGroup::Value: return T.m_AnsiCyan;
      case RoleGroup::Text: return T.m_TextDim;
      default: return T.m_TextFaint;
    }
  }

  /// Dark or light text, whichever reads on fill.
  plUiColor8 GetInkOn(const plUiColor8& fill)
  {
    const float fLuma = 0.299f * fill.r + 0.587f * fill.g + 0.114f * fill.b;
    return fLuma > 140.0f ? plUiColor8(17, 17, 18, 255) : plUiColor8(243, 243, 245, 255);
  }

  void AddLabel(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, plUiFontSlot slot, const plUiRect& rect, plUiStringView sText, float fSize, const plUiColor8& color,
    plUiTextHAlign hAlign = plUiTextHAlign::Left)
  {
    const plUiFontData* pFont = ref_ui.GetFont(slot);
    if (pFont == nullptr || sText.empty())
      return;

    plUiTextStyle style;
    style.m_fFontSize = fSize;
    style.m_Color = color;
    style.m_HAlign = hAlign;
    style.m_VAlign = plUiTextVAlign::Center;
    ref_builder.AddText(*pFont, ref_ui.GetFontTexture(slot), rect, sText, style);
  }

  float Measure(const plUiContext& ui, plUiFontSlot slot, plUiStringView sText, float fSize)
  {
    return ui.GetFont(slot) != nullptr ? ui.MeasureTextWidth(slot, sText, fSize) : 0.0f;
  }

  /// A dashed outline on the inside of rect, like AddRectOutline() draws a solid one.
  void AddDashedOutline(plUiDrawBuilder& ref_builder, const plUiRect& rect, const plUiColor8& color, float fDash, float fGap)
  {
    const float l = rect.x + 0.5f;
    const float t = rect.y + 0.5f;
    const float r = rect.Right() - 0.5f;
    const float b = rect.Bottom() - 0.5f;
    const plUiVec2 points[] = {plUiVec2(l, t), plUiVec2(r, t), plUiVec2(r, b), plUiVec2(l, b), plUiVec2(l, t)};
    ref_builder.AddDashedPolyline(points, color, 1.0f, fDash, fGap);
  }

  void AddPanel(plUiDrawBuilder& ref_builder, const plUiTheme& T, const plUiRect& rect)
  {
    ref_builder.AddShadow(rect, T.m_Shadow, 10.0f, plUiVec2(0.0f, 3.0f), plUiTheme::Slant(6.0f));
    ref_builder.AddRect(rect, T.m_Raised, plUiTheme::Slant(6.0f));
    ref_builder.AddRectOutline(rect, T.m_LineStrong, 1.0f, plUiTheme::Slant(6.0f));
  }

  bool IsDrawable(const plUiAccessNode& node)
  {
    return (node.m_uiStates & plUiAccessState::Offscreen) == 0 && node.m_Bounds.width > 0.0f && node.m_Bounds.height > 0.0f;
  }

  std::uint32_t GetDepth(const plUiAccessFrame& frame, std::uint32_t uiIndex)
  {
    std::uint32_t uiDepth = 0;
    for (std::uint32_t i = frame.GetNode(uiIndex).m_uiParent; i != plUiInvalidIndex && uiDepth < 256; i = frame.GetNode(i).m_uiParent)
      ++uiDepth;
    return uiDepth;
  }

  std::uint32_t FlagIndex(std::uint32_t uiFlag)
  {
    for (std::uint32_t i = 0; i < plUiDebugOverlayFlags::Count; ++i)
    {
      if (uiFlag == PLUI_BIT(i))
        return i;
    }
    return plUiInvalidIndex;
  }

  bool IsSet(const plUiRect& rect)
  {
    return rect.width > 0.0f && rect.height > 0.0f;
  }

  /// Large counts read as "18.4k".
  plUiStringView FormatCount(char (&out_buf)[24], std::uint64_t uiValue)
  {
    if (uiValue >= 100000)
      return plUiString8::FormatTo(out_buf, "{:.0f}k", uiValue / 1000.0);
    if (uiValue >= 10000)
      return plUiString8::FormatTo(out_buf, "{:.1f}k", uiValue / 1000.0);
    return plUiString8::FormatTo(out_buf, "{}", uiValue);
  }

  /// Whether the host's frame delta says the app is redrawing frame after frame, rather than waking from idle.
  bool IsRedrawing(const plUiDebugOverlayStats& stats)
  {
    return stats.m_fDeltaSeconds > 0.0f && stats.m_fDeltaSeconds < stats.m_fMaxDeltaSeconds * 0.999f;
  }
} // namespace

// --- plUiDebugOverlayFlags ---

plUiStringView plUiDebugOverlayFlags::GetName(std::uint32_t uiFlag)
{
  const std::uint32_t uiIndex = FlagIndex(uiFlag);
  return uiIndex != plUiInvalidIndex ? kFlagNames[uiIndex] : plUiStringView();
}

bool plUiDebugOverlayFlags::Parse(plUiStringView sList, std::uint32_t& out_uiFlags)
{
  std::uint32_t uiFlags = 0;
  bool bAny = false;
  while (true)
  {
    const std::size_t uiComma = sList.find(',');
    plUiStringView sName = sList.substr(0, uiComma);
    while (!sName.empty() && sName.front() == ' ')
      sName.remove_prefix(1);
    while (!sName.empty() && sName.back() == ' ')
      sName.remove_suffix(1);

    if (!sName.empty())
    {
      bAny = true;
      if (plUiString8::IsEqualNoCase(sName, "all"))
        uiFlags |= All;
      else
      {
        std::uint32_t uiFound = 0;
        for (std::uint32_t i = 0; i < Count; ++i)
        {
          if (plUiString8::IsEqualNoCase(sName, kFlagNames[i]))
            uiFound = PLUI_BIT(i);
        }
        if (uiFound == 0)
          return false;
        uiFlags |= uiFound;
      }
    }

    if (uiComma == plUiStringView::npos)
      break;
    sList.remove_prefix(uiComma + 1);
  }

  out_uiFlags = bAny ? uiFlags : All;
  return true;
}

std::uint32_t plUiDebugOverlayFlags::FromCommandLine(int argc, const char* const* argv)
{
  for (int i = 1; i < argc; ++i)
  {
    const plUiStringView sArg = argv[i] != nullptr ? argv[i] : "";
    if (sArg == kOptionName)
      return All;
    if (sArg.size() > kOptionName.size() && plUiString8::StartsWith(sArg, kOptionName) && sArg[kOptionName.size()] == '=')
    {
      std::uint32_t uiFlags = None;
      return Parse(sArg.substr(kOptionName.size() + 1), uiFlags) ? uiFlags : None;
    }
  }
  return None;
}

// --- plUiDebugOverlay ---

plUiDebugOverlay::plUiDebugOverlay() = default;

plUiRect plUiDebugOverlay::GetChipRect(std::uint32_t uiFlag) const
{
  const std::uint32_t uiIndex = FlagIndex(uiFlag);
  return uiIndex != plUiInvalidIndex ? m_ChipRects[uiIndex] : plUiRect(0, 0, 0, 0);
}

float plUiDebugOverlay::GetHistorySample(std::uint32_t uiIndex) const
{
  if (uiIndex >= m_uiHistoryCount)
    return 0.0f;
  return m_History[(m_uiHistoryNext + kHistorySize - m_uiHistoryCount + uiIndex) % kHistorySize];
}

bool plUiDebugOverlay::HandleInput(plUiInputState& ref_input)
{
  bool bChanged = false;

  // The hotkey shows and hides the overlay, also while a text field has the focus; with Shift it collapses the stats.
  // Its presses never reach the widgets.
  if (m_Hotkey != plUiKey::None)
  {
    for (std::uint32_t i = 0; i < ref_input.m_KeyEvents.size();)
    {
      const plUiKeyEvent& e = ref_input.m_KeyEvents[i];
      if (e.m_Key != m_Hotkey || e.m_Modifiers.m_bCtrl || e.m_Modifiers.m_bAlt)
      {
        ++i;
        continue;
      }

      if (!e.m_bRepeat)
      {
        if (!e.m_Modifiers.m_bShift)
          m_bVisible = !m_bVisible;
        else if (!m_bVisible)
        {
          m_bVisible = true;
          m_bStatsCollapsed = false;
        }
        else
          m_bStatsCollapsed = !m_bStatsCollapsed;
        bChanged = true;
      }
      ref_input.m_KeyEvents.erase(ref_input.m_KeyEvents.begin() + i);
    }
  }

  if (!m_bVisible)
  {
    m_bMouseCaptured = false;
    return bChanged;
  }

  // The toggle bar and the stats panel take the mouse: the widgets under them see neither hover nor clicks. A drag
  // that started on a widget keeps going over them.
  bool bAnyDown = false;
  bool bAnyPressed = false;
  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
  {
    bAnyDown |= ref_input.m_ButtonDown[i];
    bAnyPressed |= ref_input.m_ButtonPressed[i];
  }

  const plUiVec2 vMouse = ref_input.m_vMousePos;
  const bool bOver = (IsSet(m_ToggleBarRect) && m_ToggleBarRect.Contains(vMouse)) || (IsSet(m_StatsRect) && m_StatsRect.Contains(vMouse));
  if (!m_bMouseCaptured && !(bOver && (!bAnyDown || bAnyPressed)))
    return bChanged;

  if (bOver && ref_input.WasButtonPressed(plUiMouseButton::Left))
  {
    for (std::uint32_t i = 0; i < plUiDebugOverlayFlags::Count; ++i)
    {
      if (IsSet(m_ChipRects[i]) && m_ChipRects[i].Contains(vMouse))
      {
        m_uiFlags ^= PLUI_BIT(i);
        bChanged = true;
      }
    }
    if (IsSet(m_StatsToggleRect) && m_StatsToggleRect.Contains(vMouse))
    {
      m_bStatsCollapsed = !m_bStatsCollapsed;
      bChanged = true;
    }
  }

  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
  {
    ref_input.m_ButtonDown[i] = false;
    ref_input.m_ButtonPressed[i] = false;
    if (m_bMouseCaptured)
      ref_input.m_ButtonReleased[i] = false;
  }
  ref_input.m_uiClickCount = 0;
  ref_input.m_vWheel = plUiVec2::MakeZero();
  ref_input.m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
  m_bMouseCaptured = bAnyDown;
  return bChanged;
}

void plUiDebugOverlay::AddSample(const plUiDebugOverlayStats& stats)
{
  // One sample per drawn frame. A host that counts no frames gets one per Draw().
  if (stats.m_uiFrame != 0 && stats.m_uiFrame == m_uiLastSampledFrame)
    return;
  m_uiLastSampledFrame = stats.m_uiFrame;

  m_History[m_uiHistoryNext] = stats.m_fBuildMs + stats.m_fSubmitMs;
  m_uiHistoryNext = (m_uiHistoryNext + 1) % kHistorySize;
  m_uiHistoryCount = plUiMath::Min(m_uiHistoryCount + 1, kHistorySize);
}

void plUiDebugOverlay::Draw(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& client, const plUiDebugOverlayStats& stats)
{
  const plUiRect area = m_bHasPanelArea ? m_PanelArea : client;
  m_bHasPanelArea = false;

  m_ToggleBarRect = plUiRect(0, 0, 0, 0);
  m_StatsRect = plUiRect(0, 0, 0, 0);
  m_StatsToggleRect = plUiRect(0, 0, 0, 0);
  m_NodePanelRect = plUiRect(0, 0, 0, 0);
  for (plUiRect& r : m_ChipRects)
    r = plUiRect(0, 0, 0, 0);
  m_uiHoveredNode = plUiInvalidIndex;
  m_uiFocusedNode = plUiInvalidIndex;
  m_uiActiveNode = plUiInvalidIndex;
  m_uiLabelCount = 0;

  if (!m_bVisible)
    return;

  // The frame's own draw counts, before the overlay adds to them.
  if (const plUiDrawOutput* pOut = ref_builder.GetOutput())
  {
    m_uiAppVertices = static_cast<std::uint32_t>(pOut->m_Vertices.size());
    m_uiAppBatches = static_cast<std::uint32_t>(pOut->m_Batches.size());
  }
  AddSample(stats);

  // The overlay covers the whole window, whatever clip the frame left behind.
  ref_builder.PushBaseClip();

  if ((m_uiFlags & plUiDebugOverlayFlags::TreeFlags) != 0)
    DrawNodes(ref_ui, ref_builder, client);

  const float fToggleTop = DrawToggleBar(ref_ui, ref_builder, area);

  if ((m_uiFlags & plUiDebugOverlayFlags::TreeFlags) != 0)
  {
    // The node panel goes left of the toggle bar, or above it when the window is too narrow for both side by side.
    const float fBesideWidth = m_ToggleBarRect.x - kMargin - (area.x + kMargin);
    if (fBesideWidth >= 280.0f)
      DrawNodePanel(ref_ui, ref_builder, area, area.Bottom() - kMargin, fBesideWidth);
    else
      DrawNodePanel(ref_ui, ref_builder, area, fToggleTop - 8.0f, area.width - kMargin * 2.0f);
  }

  if (HasFlag(plUiDebugOverlayFlags::Stats))
    DrawStats(ref_ui, ref_builder, area, stats);

  ref_builder.PopClip();
}

void plUiDebugOverlay::DrawNodes(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& client)
{
  const plUiTheme& T = ref_ui.GetTheme();
  const plUiAccessFrame& frame = ref_ui.GetAccessTree().GetPublished();
  const plUiVec2 vMouse = ref_ui.GetInput().m_vMousePos;
  const plUiId activeId = ref_ui.GetActiveId();
  const bool bBounds = HasFlag(plUiDebugOverlayFlags::Bounds);

  // Node 0 is the window itself.
  float fHoveredArea = plUiMath::MaxValue<float>();
  for (std::uint32_t i = 1; i < frame.GetCount(); ++i)
  {
    const plUiAccessNode& n = frame.GetNode(i);
    if (!IsDrawable(n))
      continue;

    if (n.m_Id == frame.GetFocusId())
      m_uiFocusedNode = i;
    if (activeId != 0 && n.m_Id == activeId)
      m_uiActiveNode = i;

    const float fArea = n.m_Bounds.width * n.m_Bounds.height;
    if (n.m_Bounds.Contains(vMouse) && fArea < fHoveredArea)
    {
      m_uiHoveredNode = i;
      fHoveredArea = fArea;
    }

    if (!bBounds)
      continue;

    const RoleGroup group = GetRoleGroup(n.m_Role);
    const plUiColor8 color = GetGroupColor(T, group);
    if (group == RoleGroup::Container)
      AddDashedOutline(ref_builder, n.m_Bounds, color, 4.0f, 3.0f);
    else if (group == RoleGroup::Text)
      AddDashedOutline(ref_builder, n.m_Bounds, color, 2.0f, 2.0f);
    else
      ref_builder.AddRectOutline(n.m_Bounds, plUiTheme::Fade(color, 0.85f), 1.0f);
  }

  if (!HasFlag(plUiDebugOverlayFlags::Hover))
    m_uiHoveredNode = plUiInvalidIndex;
  if (!HasFlag(plUiDebugOverlayFlags::Focus))
    m_uiFocusedNode = plUiInvalidIndex;
  if (!HasFlag(plUiDebugOverlayFlags::Active))
    m_uiActiveNode = plUiInvalidIndex;

  // The hovered, focused and active node stand out, in the same looks the showcase's accessibility overlay used.
  if (m_uiHoveredNode != plUiInvalidIndex)
  {
    const plUiRect& r = frame.GetNode(m_uiHoveredNode).m_Bounds;
    ref_builder.AddRect(r, plUiTheme::Fade(T.m_AccentInk, 0.12f));
    ref_builder.AddRectOutline(r, T.m_AccentInk, 2.0f);
  }
  if (m_uiFocusedNode != plUiInvalidIndex)
    ref_builder.AddRectOutline(frame.GetNode(m_uiFocusedNode).m_Bounds, T.m_FocusRing, 2.0f);
  if (m_uiActiveNode != plUiInvalidIndex)
  {
    const plUiRect& r = frame.GetNode(m_uiActiveNode).m_Bounds;
    ref_builder.AddRectOutline(plUiRect(r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f), T.m_Warning, 2.0f);
  }

  // ID labels: on every node wide enough to hold one, and always on the hovered, focused and active node, which are
  // labelled last so they stay on top.
  if (HasFlag(plUiDebugOverlayFlags::Ids))
  {
    char szLabel[96];
    for (int iPass = 0; iPass < 2; ++iPass)
    {
      for (std::uint32_t i = 1; i < frame.GetCount(); ++i)
      {
        const plUiAccessNode& n = frame.GetNode(i);
        const bool bState = i == m_uiHoveredNode || i == m_uiFocusedNode || i == m_uiActiveNode;
        if (bState != (iPass == 1) || !IsDrawable(n) || (!bBounds && !bState))
          continue;

        const RoleGroup group = GetRoleGroup(n.m_Role);
        const bool bContainer = group == RoleGroup::Container;
        const plUiStringView sLabel = (bContainer || bState) ? plUiString8::FormatTo(szLabel, "{} {:08x}", plUiAccessFrame::GetRoleName(n.m_Role), n.m_Id)
                                                              : plUiString8::FormatTo(szLabel, "{:08x}", n.m_Id);
        const float fWidth = Measure(ref_ui, plUiFontSlot::Mono, sLabel, kLabelTextSize) + 8.0f;
        if (!bState && fWidth > n.m_Bounds.width)
          continue;

        // Containers are labelled just above their top edge; widgets on it, so the tag never covers their own text.
        plUiVec2 vPos = bContainer ? plUiVec2(n.m_Bounds.x, n.m_Bounds.y - kLabelHeight) : plUiVec2(n.m_Bounds.x + 4.0f, n.m_Bounds.y - 7.0f);
        if (vPos.y < client.y)
          vPos = plUiVec2(n.m_Bounds.x + 2.0f, plUiMath::Max(n.m_Bounds.y + 2.0f, client.y));
        vPos.x = plUiMath::Max(plUiMath::Min(vPos.x, client.Right() - fWidth), client.x);

        plUiColor8 fill = bContainer ? T.m_LineStrong : GetGroupColor(T, group);
        if (i == m_uiActiveNode)
          fill = T.m_Warning;
        if (i == m_uiFocusedNode)
          fill = T.m_FocusRing;
        if (i == m_uiHoveredNode)
          fill = T.m_AccentInk;

        const plUiRect rect(vPos.x, vPos.y, fWidth, kLabelHeight);
        ref_builder.AddRect(rect, fill, plUiVec4(1.0f, 3.0f, 1.0f, 3.0f));
        AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, rect, sLabel, kLabelTextSize, (bContainer && !bState) ? T.m_TextDim : GetInkOn(fill), plUiTextHAlign::Center);
        ++m_uiLabelCount;
      }
    }
  }

  // FOCUS and ACTIVE tags beside their node, or inside its right edge when there is no room on the right.
  float fFocusTagRight = 0.0f;
  auto addTag = [&](std::uint32_t uiNode, plUiStringView sTag, const plUiColor8& fill, float fGapX)
  {
    const plUiRect& r = frame.GetNode(uiNode).m_Bounds;
    const float fWidth = Measure(ref_ui, plUiFontSlot::Mono, sTag, 9.0f) + 8.0f;
    float x = r.Right() + fGapX;
    if (x + fWidth > client.Right())
      x = r.Right() - fWidth - 2.0f;
    const plUiRect tag(x, r.y + r.height * 0.5f - kLabelHeight * 0.5f, fWidth, kLabelHeight);
    ref_builder.AddRect(tag, fill, plUiVec4(1.0f, 3.0f, 1.0f, 3.0f));
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, tag, sTag, 9.0f, GetInkOn(fill), plUiTextHAlign::Center);
    return tag.Right();
  };
  if (m_uiFocusedNode != plUiInvalidIndex)
    fFocusTagRight = addTag(m_uiFocusedNode, "FOCUS", T.m_FocusRing, 6.0f);
  if (m_uiActiveNode != plUiInvalidIndex)
  {
    const float fGap = m_uiActiveNode == m_uiFocusedNode ? fFocusTagRight - frame.GetNode(m_uiActiveNode).m_Bounds.Right() + 4.0f : 8.0f;
    addTag(m_uiActiveNode, "ACTIVE", T.m_Warning, fGap);
  }
}

void plUiDebugOverlay::DrawNodePanel(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area, float fBottom, float fMaxWidth)
{
  const plUiTheme& T = ref_ui.GetTheme();
  const plUiAccessFrame& frame = ref_ui.GetAccessTree().GetPublished();

  char szTitle[96];
  plUiStringView sTitle;
  if (!ref_ui.IsAccessibilityEnabled())
    sTitle = "Debug overlay: the accessibility tree is off.";
  else if (m_Hotkey != plUiKey::None)
    sTitle = plUiString8::FormatTo(szTitle, "Debug overlay: {} nodes. {} hides it.", frame.GetCount(), plUiShortcut::GetKeyName(m_Hotkey));
  else
    sTitle = plUiString8::FormatTo(szTitle, "Debug overlay: {} nodes.", frame.GetCount());

  // The node under the mouse, or else the focused one, as a screen reader gets it.
  const std::uint32_t uiShown = m_uiHoveredNode != plUiInvalidIndex ? m_uiHoveredNode : m_uiFocusedNode;
  plUiString sNode;
  plUiString sIds;
  if (uiShown != plUiInvalidIndex)
  {
    const plUiAccessNode& n = frame.GetNode(uiShown);
    sNode = uiShown == m_uiHoveredNode ? "Under the mouse: " : "Focused: ";
    plUiAccessFrame::DumpNode(n, sNode, true);

    if (HasFlag(plUiDebugOverlayFlags::Ids))
    {
      plUiString8::AppendFormat(sIds, "id {:08x}{}parent ", n.m_Id, kDot);
      const plUiAccessNode* pParent = n.m_uiParent != plUiInvalidIndex ? &frame.GetNode(n.m_uiParent) : nullptr;
      if (pParent == nullptr || n.m_uiParent == 0)
        sIds.append("window");
      else
      {
        plUiString8::AppendFormat(sIds, "{:08x} {}", pParent->m_Id, plUiAccessFrame::GetRoleName(pParent->m_Role));
        if (!pParent->m_sName.empty())
          plUiString8::AppendFormat(sIds, " \"{}\"", pParent->m_sName);
      }
      plUiString8::AppendFormat(sIds, "{}depth {}", kDot, GetDepth(frame, uiShown));
    }
  }
  else
    sNode = "Point at something, or tab to it.";

  const std::uint32_t uiLines = sIds.empty() ? 2 : 3;
  float fWidth = plUiMath::Max(Measure(ref_ui, plUiFontSlot::SemiBold, sTitle, kTextSize), Measure(ref_ui, plUiFontSlot::Mono, sNode, kTextSize));
  fWidth = plUiMath::Max(fWidth, Measure(ref_ui, plUiFontSlot::Mono, sIds, kTextSize));
  fWidth = plUiMath::Min(fWidth + kPad * 2.0f, fMaxWidth);
  const float fHeight = kLineHeight * uiLines + kPad * 2.0f;

  const plUiRect panel(area.x + kMargin, fBottom - fHeight, fWidth, fHeight);
  m_NodePanelRect = panel;
  AddPanel(ref_builder, T, panel);

  ref_builder.PushClip(panel);
  const float x = panel.x + kPad;
  const float w = panel.width - kPad * 2.0f;
  float y = panel.y + kPad;
  AddLabel(ref_ui, ref_builder, plUiFontSlot::SemiBold, plUiRect(x, y, w, kLineHeight), sTitle, kTextSize, T.m_Text);
  y += kLineHeight;
  AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(x, y, w, kLineHeight), sNode, kTextSize, T.m_TextDim);
  y += kLineHeight;
  if (!sIds.empty())
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(x, y, w, kLineHeight), sIds, kTextSize, T.m_TextFaint);
  ref_builder.PopClip();
}

float plUiDebugOverlay::DrawToggleBar(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area)
{
  const plUiTheme& T = ref_ui.GetTheme();
  constexpr float kGap = 6.0f;
  constexpr float kChipPad = 7.0f;
  constexpr float kBox = 9.0f;
  constexpr float kChipHeight = 20.0f;

  const plUiStringView sKey = m_Hotkey != plUiKey::None ? plUiShortcut::GetKeyName(m_Hotkey) : plUiStringView();
  const float fKeyWidth = sKey.empty() ? 0.0f : Measure(ref_ui, plUiFontSlot::Mono, sKey, kSmallTextSize) + 12.0f;

  float fChipWidths[plUiDebugOverlayFlags::Count];
  float fWidth = 8.0f * 2.0f + (sKey.empty() ? 0.0f : fKeyWidth + kGap);
  for (std::uint32_t i = 0; i < plUiDebugOverlayFlags::Count; ++i)
  {
    fChipWidths[i] = kChipPad * 2.0f + kBox + 5.0f + Measure(ref_ui, plUiFontSlot::Body, kChipLabels[i], kTextSize);
    fWidth += fChipWidths[i] + (i + 1 < plUiDebugOverlayFlags::Count ? kGap : 0.0f);
  }

  const float fX = plUiMath::Max(area.Right() - kMargin - fWidth, area.x + kMargin);
  const plUiRect bar(fX, area.Bottom() - kMargin - kToggleBarHeight, fWidth, kToggleBarHeight);
  m_ToggleBarRect = bar;
  AddPanel(ref_builder, T, bar);

  float x = bar.x + 8.0f;
  const float fChipY = bar.y + (kToggleBarHeight - kChipHeight) * 0.5f;
  if (!sKey.empty())
  {
    const plUiRect key(x, fChipY + 1.0f, fKeyWidth, kChipHeight - 2.0f);
    ref_builder.AddRect(key, T.m_Field, 3.0f);
    ref_builder.AddRectOutline(key, T.m_LineStrong, 1.0f, 3.0f);
    ref_builder.AddRect(plUiRect(key.x + 1.0f, key.Bottom() - 2.0f, key.width - 2.0f, 1.0f), T.m_LineStrong);
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, key, sKey, kSmallTextSize, T.m_Text, plUiTextHAlign::Center);
    x += fKeyWidth + kGap;
  }

  for (std::uint32_t i = 0; i < plUiDebugOverlayFlags::Count; ++i)
  {
    const bool bOn = HasFlag(PLUI_BIT(i));
    const plUiRect chip(x, fChipY, fChipWidths[i], kChipHeight);
    m_ChipRects[i] = chip;

    const plUiVec4 vRadii(2.0f, 5.0f, 2.0f, 5.0f);
    if (bOn)
      ref_builder.AddRect(chip, plUiTheme::Fade(T.m_AccentInk, 0.10f), vRadii);
    ref_builder.AddRectOutline(chip, bOn ? plUiTheme::Fade(T.m_AccentInk, 0.5f) : T.m_LineStrong, 1.0f, vRadii);

    const plUiRect box(chip.x + kChipPad, chip.y + (kChipHeight - kBox) * 0.5f, kBox, kBox);
    if (bOn)
      ref_builder.AddRect(box, T.m_Accent, plUiVec4(1.0f, 3.0f, 1.0f, 3.0f));
    else
      ref_builder.AddRectOutline(box, T.m_TextFaint, 1.0f, plUiVec4(1.0f, 3.0f, 1.0f, 3.0f));

    const float fTextX = box.Right() + 5.0f;
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Body, plUiRect(fTextX, chip.y, chip.Right() - fTextX, kChipHeight), kChipLabels[i], kTextSize, bOn ? T.m_Text : T.m_TextDim);
    x += fChipWidths[i] + kGap;
  }

  return bar.y;
}

void plUiDebugOverlay::DrawStats(plUiContext& ref_ui, plUiDrawBuilder& ref_builder, const plUiRect& area, const plUiDebugOverlayStats& stats)
{
  const plUiTheme& T = ref_ui.GetTheme();
  const float fCpuMs = stats.m_fBuildMs + stats.m_fSubmitMs;
  const bool bRedrawing = IsRedrawing(stats);
  char szA[64];
  char szB[64];
  char szCount[24];
  char szCount2[24];

  if (m_bStatsCollapsed)
  {
    // One line: CPU time, frame rate while redrawing, batches and vertices.
    plUiString sLine;
    plUiString8::AppendFormat(sLine, "{:.2f} ms  ", fCpuMs);
    if (bRedrawing)
      plUiString8::AppendFormat(sLine, "{:.0f} fps  ", 1.0f / stats.m_fDeltaSeconds);
    plUiString8::AppendFormat(sLine, "{} b  {} v  [+]", m_uiAppBatches, FormatCount(szCount, m_uiAppVertices));

    const float fWidth = Measure(ref_ui, plUiFontSlot::Mono, sLine, kSmallTextSize) + 20.0f;
    const plUiRect pill(area.Right() - kMargin - fWidth, area.y + 12.0f, fWidth, 26.0f);
    m_StatsRect = pill;
    m_StatsToggleRect = pill;
    AddPanel(ref_builder, T, pill);
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, pill, sLine, kSmallTextSize, T.m_Text, plUiTextHAlign::Center);
    return;
  }

  constexpr float kHeaderHeight = 22.0f;
  constexpr float kStackHeight = 12.0f;
  constexpr float kSparkBlock = kSparkHeight + 6.0f;
  constexpr float kSeparator = 13.0f;
  constexpr float kContentHeight = kHeaderHeight + kLineHeight + kStackHeight + kSubLineHeight * 4.0f + kLineHeight + kSparkBlock + kSubLineHeight + kSeparator +
                                   kLineHeight + kSubLineHeight + kSeparator + kLineHeight * 4.0f;

  const plUiRect panel(area.Right() - kMargin - kStatsWidth, area.y + 12.0f, kStatsWidth, kContentHeight + kPad * 2.0f);
  m_StatsRect = panel;
  AddPanel(ref_builder, T, panel);
  ref_builder.PushClip(panel);

  const float x = panel.x + 12.0f;
  const float w = panel.width - 24.0f;
  float y = panel.y + kPad;

  auto row = [&](plUiStringView sName, plUiStringView sValue, bool bSub)
  {
    const float h = bSub ? kSubLineHeight : kLineHeight;
    const float fSize = bSub ? kSmallTextSize : kTextSize;
    const float fIndent = bSub ? 14.0f : 0.0f;
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(x + fIndent, y, w - fIndent, h), sName, fSize, bSub ? T.m_TextFaint : T.m_TextDim);
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(x, y, w, h), sValue, fSize, bSub ? T.m_TextDim : T.m_Text, plUiTextHAlign::Right);
    y += h;
  };
  auto separator = [&]()
  {
    ref_builder.AddRect(plUiRect(x, y + kSeparator * 0.5f, w, 1.0f), plUiTheme::Fade(T.m_LineStrong, 0.6f));
    y += kSeparator;
  };

  // Header: the frame number, and the part that collapses the panel.
  const plUiRect header(panel.x, panel.y, panel.width, kPad + kHeaderHeight);
  m_StatsToggleRect = header;
  AddLabel(ref_ui, ref_builder, plUiFontSlot::SemiBold, plUiRect(x, y, w, kHeaderHeight - 4.0f), plUiString8::FormatTo(szA, "Frame #{}", stats.m_uiFrame), kTextSize, T.m_Text);
  AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(x, y, w, kHeaderHeight - 4.0f), "[-] collapse", kSmallTextSize, T.m_TextFaint, plUiTextHAlign::Right);
  y += kHeaderHeight;

  // CPU time with its parts as a stacked bar.
  row("build + submit", plUiString8::FormatTo(szA, "{:.2f} ms", fCpuMs), false);
  {
    const float fParts[] = {stats.m_fBeginFrameMs, stats.m_fWidgetsMs, stats.m_fEndFrameMs, stats.m_fSubmitMs};
    const plUiColor8 colors[] = {T.m_AnsiBlue, T.m_Accent, T.m_AnsiCyan, T.m_TextFaint};
    const plUiRect bar(x, y + 3.0f, w, 6.0f);
    ref_builder.AddRect(bar, T.m_Line, 2.0f);
    float fBarX = bar.x;
    for (std::uint32_t i = 0; i < 4; ++i)
    {
      const float fPartW = fCpuMs > 0.0f ? bar.width * fParts[i] / fCpuMs : 0.0f;
      if (fPartW > 0.0f)
        ref_builder.AddRect(plUiRect(fBarX, bar.y, plUiMath::Min(fPartW, bar.Right() - fBarX), bar.height), colors[i]);
      fBarX += fPartW;
    }
    y += kStackHeight;
  }
  row("begin frame", plUiString8::FormatTo(szA, "{:.2f} ms", stats.m_fBeginFrameMs), true);
  row("widgets", plUiString8::FormatTo(szA, "{:.2f} ms", stats.m_fWidgetsMs), true);
  row("end frame", plUiString8::FormatTo(szA, "{:.2f} ms", stats.m_fEndFrameMs), true);
  row("submit", plUiString8::FormatTo(szA, "{:.2f} ms", stats.m_fSubmitMs), true);
  row("present (wait)", plUiString8::FormatTo(szA, "{:.2f} ms", stats.m_fPresentMs), false);

  // The history: one bar per drawn frame, scaled to the slowest. Frames over twice the median stand out.
  {
    float fSorted[kHistorySize];
    float fPeak = 0.0f;
    for (std::uint32_t i = 0; i < m_uiHistoryCount; ++i)
    {
      fSorted[i] = GetHistorySample(i);
      fPeak = plUiMath::Max(fPeak, fSorted[i]);
    }
    std::sort(fSorted, fSorted + m_uiHistoryCount);
    const float fMedian = m_uiHistoryCount > 0 ? fSorted[m_uiHistoryCount / 2] : 0.0f;
    const float fP95 = m_uiHistoryCount > 0 ? fSorted[plUiMath::Min(m_uiHistoryCount - 1, (m_uiHistoryCount * 95) / 100)] : 0.0f;
    const float fScale = plUiMath::Max(fPeak * 1.15f, 1.0f);

    const plUiRect spark(x, y + 4.0f, w, kSparkHeight);
    ref_builder.AddRect(plUiRect(spark.x, spark.Bottom(), spark.width, 1.0f), T.m_LineStrong);
    const float fStep = spark.width / kHistorySize;
    for (std::uint32_t i = 0; i < m_uiHistoryCount; ++i)
    {
      const float fValue = GetHistorySample(i);
      const float fH = plUiMath::Max(spark.height * fValue / fScale, 1.0f);
      const float fBarX = spark.x + (kHistorySize - m_uiHistoryCount + i) * fStep;
      const bool bSlow = fMedian > 0.0f && fValue > fMedian * 2.0f;
      ref_builder.AddRect(plUiRect(fBarX, spark.Bottom() - fH, plUiMath::Max(fStep - 1.0f, 1.0f), fH), bSlow ? T.m_Warning : plUiTheme::Fade(T.m_Accent, 0.7f));
    }
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(spark.x, spark.y - 2.0f, spark.width, 12.0f), plUiString8::FormatTo(szB, "{:.1f} ms", fScale), 9.0f, T.m_TextFaint,
      plUiTextHAlign::Right);
    y += kSparkBlock;

    const plUiStringView sHistory = m_uiHistoryCount == kHistorySize ? plUiStringView("last 64 drawn frames") : plUiString8::FormatTo(szA, "last {} drawn frames", m_uiHistoryCount);
    const float fSaveX = x;
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(fSaveX, y, w, kSubLineHeight), sHistory, kSmallTextSize, T.m_TextFaint);
    AddLabel(ref_ui, ref_builder, plUiFontSlot::Mono, plUiRect(fSaveX, y, w, kSubLineHeight), plUiString8::FormatTo(szB, "p95 {:.2f}", fP95), kSmallTextSize, T.m_TextDim,
      plUiTextHAlign::Right);
    y += kSubLineHeight;
  }
  separator();

  // Frames are drawn on demand, so a frame rate only means something while the app redraws frame after frame.
  row("frame delta", stats.m_fDeltaSeconds > 0.0f ? plUiString8::FormatTo(szA, "{:.1f} ms", stats.m_fDeltaSeconds * 1000.0f) : plUiStringView("\xE2\x80\x94"), false);
  if (bRedrawing)
    row(plUiString8::FormatTo(szA, "~{:.0f} fps while redrawing", 1.0f / stats.m_fDeltaSeconds), "", true);
  else
    row("idle before this frame", "", true);
  separator();

  row("draw", plUiString8::FormatTo(szA, "{} v{}{} b", FormatCount(szCount, m_uiAppVertices), kDot, m_uiAppBatches), false);
  row("frames / waits", plUiString8::FormatTo(szA, "{} / {}", FormatCount(szCount, stats.m_uiFrame), FormatCount(szCount2, stats.m_uiWaits)), false);
  row("font bakes", plUiString8::FormatTo(szA, "{}", stats.m_uiFontBakes), false);
  if (ref_ui.IsAccessibilityEnabled())
    row("access nodes", plUiString8::FormatTo(szA, "{}{}{} dup", ref_ui.GetAccessTree().GetPublished().GetCount(), kDot, ref_ui.GetAccessTree().GetDuplicateIdCount()), false);
  else
    row("access nodes", "off", false);

  ref_builder.PopClip();
}
