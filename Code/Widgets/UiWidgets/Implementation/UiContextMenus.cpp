// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiHash.h>
#include <UiBase/UiMath.h>
#include <UiWidgets/UiContext.h>

// Shortcuts, actions, the menu bar, menus, submenus and context menus.
//
// A menu is a popup whose size is measured while its items are drawn. The first frame a menu opens it has no size yet,
// so it is drawn hidden and asks for a redraw; from then on it uses the size measured the frame before. Keyboard
// navigation uses the item flags recorded the frame before, so Up and Down know which items are enabled.

// --- plUiShortcut ---

bool plUiShortcut::Matches(const plUiKeyEvent& e) const
{
  return IsValid() && !e.m_bRepeat && e.m_Key == m_Key && e.m_Modifiers == m_Modifiers;
}

bool plUiShortcut::WorksWhileTyping() const
{
  return m_Modifiers.m_bCtrl || m_Modifiers.m_bAlt || (m_Key >= plUiKey::F1 && m_Key <= plUiKey::F12);
}

plUiStringView plUiShortcut::GetKeyName(plUiKey key)
{
  static const char* const kLetters[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"};
  static const char* const kDigits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
  static const char* const kFKeys[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};

  if (key >= plUiKey::A && key <= plUiKey::Z)
    return kLetters[(int)key - (int)plUiKey::A];
  if (key >= plUiKey::Key0 && key <= plUiKey::Key9)
    return kDigits[(int)key - (int)plUiKey::Key0];
  if (key >= plUiKey::F1 && key <= plUiKey::F12)
    return kFKeys[(int)key - (int)plUiKey::F1];

  switch (key)
  {
    case plUiKey::Escape: return "Esc";
    case plUiKey::Enter: return "Enter";
    case plUiKey::Tab: return "Tab";
    case plUiKey::Backspace: return "Backspace";
    case plUiKey::Delete: return "Del";
    case plUiKey::Insert: return "Ins";
    case plUiKey::Space: return "Space";
    case plUiKey::Left: return "Left";
    case plUiKey::Right: return "Right";
    case plUiKey::Up: return "Up";
    case plUiKey::Down: return "Down";
    case plUiKey::Home: return "Home";
    case plUiKey::End: return "End";
    case plUiKey::PageUp: return "PgUp";
    case plUiKey::PageDown: return "PgDn";
    case plUiKey::Minus: return "-";
    case plUiKey::Equals: return "=";
    case plUiKey::Comma: return ",";
    case plUiKey::Period: return ".";
    case plUiKey::Slash: return "/";
    case plUiKey::Pause: return "Break";
    case plUiKey::Grave: return "`";
    default: return "";
  }
}

void plUiShortcut::Format(plUiString& out_sText) const
{
  out_sText.clear();
  if (!IsValid())
    return;

  if (m_Modifiers.m_bCtrl)
    out_sText.append("Ctrl+");
  if (m_Modifiers.m_bShift)
    out_sText.append("Shift+");
  if (m_Modifiers.m_bAlt)
    out_sText.append("Alt+");
  out_sText.append(GetKeyName(m_Key));
}

// --- plUiActionRegistry ---

plUiAction& plUiActionRegistry::Add(plUiStringView sName, plUiStringView sLabel, const plUiShortcut& shortcut, plUiFunction<void()> callback)
{
  plUiAction* pAction = Find(sName);
  if (pAction == nullptr)
  {
    pAction = &m_Actions.emplace_back();
    pAction->m_sName = sName;
  }

  pAction->m_sLabel = sLabel;
  pAction->m_Shortcut = shortcut;
  pAction->m_Callback = callback;
  return *pAction;
}

plUiAction* plUiActionRegistry::Find(plUiStringView sName)
{
  for (plUiAction& a : m_Actions)
  {
    if (a.m_sName == sName)
      return &a;
  }
  return nullptr;
}

const plUiAction* plUiActionRegistry::Find(plUiStringView sName) const
{
  for (const plUiAction& a : m_Actions)
  {
    if (a.m_sName == sName)
      return &a;
  }
  return nullptr;
}

plUiAction* plUiActionRegistry::FindByShortcut(const plUiKeyEvent& e)
{
  for (plUiAction& a : m_Actions)
  {
    if (a.m_bEnabled && a.m_Shortcut.Matches(e))
      return &a;
  }
  return nullptr;
}

bool plUiAction::Trigger()
{
  if (!m_bEnabled)
    return false;

  if (m_bCheckable)
    m_bChecked = !m_bChecked;
  if (m_Callback != nullptr)
    m_Callback();
  return true;
}

bool plUiActionRegistry::Trigger(plUiStringView sName)
{
  plUiAction* pAction = Find(sName);
  return pAction != nullptr && pAction->Trigger();
}

bool plUiActionRegistry::Remove(plUiStringView sName)
{
  for (auto it = m_Actions.begin(); it != m_Actions.end(); ++it)
  {
    if (it->m_sName == sName)
    {
      m_Actions.erase(it);
      return true;
    }
  }
  return false;
}

std::uint32_t plUiActionRegistry::ProcessShortcuts(const plUiInputState& input, bool bTextFieldFocused)
{
  std::uint32_t uiCount = 0;
  for (const plUiKeyEvent& e : input.m_KeyEvents)
  {
    plUiAction* pAction = FindByShortcut(e);
    if (pAction != nullptr && (!bTextFieldFocused || pAction->m_Shortcut.WorksWhileTyping()) && pAction->Trigger())
      ++uiCount;
  }
  return uiCount;
}

std::uint32_t plUiContext::ProcessShortcuts(plUiActionRegistry& ref_actions)
{
  if (GetTopModalLayer() >= 0)
    return 0;

  const bool bTyping = IsTextInputFocused();
  std::uint32_t uiCount = 0;
  for (std::uint32_t i = 0; i < m_Input.m_KeyEvents.size();)
  {
    plUiAction* pAction = ref_actions.FindByShortcut(m_Input.m_KeyEvents[i]);
    if (pAction != nullptr && (!bTyping || pAction->m_Shortcut.WorksWhileTyping()))
    {
      pAction->Trigger();
      m_Input.m_KeyEvents.erase(m_Input.m_KeyEvents.begin() + i);
      ++uiCount;
      continue;
    }
    ++i;
  }

  PLUI_SUPPRESS_DEPRECATED_BEGIN
  if (uiCount > 0)
    m_Input.UpdateShorthands();
  PLUI_SUPPRESS_DEPRECATED_END
  return uiCount;
}

// --- Menus ---

std::uint32_t plUiContext::FindOrAddMenuState(plUiId popupId)
{
  for (std::uint32_t i = 0; i < m_MenuStates.size(); ++i)
  {
    if (m_MenuStates[i].m_PopupId == popupId)
      return i;
  }

  MenuState& st = m_MenuStates.emplace_back();
  st.m_PopupId = popupId;
  return m_MenuStates.size() - 1;
}

namespace
{
  /// The next enabled item from iFrom in direction iDir, wrapping. iFrom may be -1 or the count to start at an end.
  std::int32_t NextEnabledItem(plUiSpan<const std::uint8_t> items, std::int32_t iFrom, std::int32_t iDir, std::uint8_t uiEnabledFlag)
  {
    const std::int32_t n = static_cast<std::int32_t>(items.size());
    for (std::int32_t k = 1; k <= n; ++k)
    {
      const std::int32_t i = ((iFrom + iDir * k) % n + n) % n;
      if (items[i] & uiEnabledFlag)
        return i;
    }
    return -1;
  }
} // namespace

bool plUiContext::BeginMenuPopup(plUiId popupId, const plUiRect& anchor, plUiPopupPlacement placement, bool bBarRoot)
{
  const plUiId ownerId = m_uiNextMenuOwner;
  m_uiNextMenuOwner = 0;
  const std::uint32_t uiIndex = FindPopup(popupId);
  if (uiIndex == plUiInvalidIndex)
  {
    m_fNextMenuWidth = 0.0f;
    return false;
  }

  const std::uint32_t uiState = FindOrAddMenuState(popupId);
  {
    MenuState& st = m_MenuStates[uiState];
    st.m_PrevItems = st.m_Items;
    st.m_Items.clear();
    st.m_fNextWidth = m_fNextMenuWidth;
    m_fNextMenuWidth = 0.0f;
    st.m_bActivate = false;
    st.m_bOpenSubmenu = false;
    st.m_uiFrame = m_uiFrame;
    if (m_uiMenuKeyboardOpen == popupId)
    {
      st.m_bHighlightFirst = true;
      m_uiMenuKeyboardOpen = 0;
    }

    // Only the topmost menu takes keys.
    if (static_cast<std::int32_t>(uiIndex) == GetTopLayer() && !st.m_PrevItems.empty())
    {
      const plUiSpan<const std::uint8_t> items = st.m_PrevItems;
      const std::int32_t n = static_cast<std::int32_t>(items.size());
      std::int32_t& hl = st.m_iHighlight;
      const bool bValid = hl >= 0 && hl < n;

      if (KeyPressed(plUiKey::Down))
        hl = NextEnabledItem(items, bValid ? hl : -1, 1, ItemEnabled);
      if (KeyPressed(plUiKey::Up))
        hl = NextEnabledItem(items, bValid ? hl : n, -1, ItemEnabled);
      if (KeyPressed(plUiKey::Home))
        hl = NextEnabledItem(items, -1, 1, ItemEnabled);
      if (KeyPressed(plUiKey::End))
        hl = NextEnabledItem(items, n, -1, ItemEnabled);

      const bool bHlValid = hl >= 0 && hl < n;
      const bool bHlSubmenu = bHlValid && (items[hl] & ItemSubmenu) != 0;

      if (KeyPressed(plUiKey::Enter, false) || KeyPressed(plUiKey::Space, false))
      {
        if (bHlSubmenu)
          st.m_bOpenSubmenu = true;
        else if (bHlValid)
          st.m_bActivate = true;
      }

      if (KeyPressed(plUiKey::Right))
      {
        if (bHlSubmenu)
          st.m_bOpenSubmenu = true;
        else if (bBarRoot)
          m_iBarSwitch = 1;
      }

      if (KeyPressed(plUiKey::Left))
      {
        if (!bBarRoot && !m_MenuScopes.empty())
        {
          // Left closes a submenu and returns to its parent.
          ConsumeKey(plUiKey::Left);
          ClosePopup(popupId);
          return false;
        }
        if (bBarRoot)
          m_iBarSwitch = -1;
      }

      for (plUiKey key : {plUiKey::Up, plUiKey::Down, plUiKey::Home, plUiKey::End, plUiKey::Enter, plUiKey::Space, plUiKey::Left, plUiKey::Right})
        ConsumeKey(key);
    }
  }

  MenuState& st = m_MenuStates[uiState];
  const bool bHidden = st.m_vSize.x <= 0.0f;
  const plUiVec2 vSize = bHidden ? plUiVec2(m_Theme.m_fMenuMinWidth, 0.0f) : st.m_vSize;
  const plUiRect rect = PlacePopup(anchor, vSize, placement);

  SetNextPopupAccess(plUiAccessRole::Menu, plUiStringView(), ownerId);
  BeginPopupInternal(popupId, rect, bHidden);
  if (!bHidden)
    DrawPopupCard(rect);

  MenuScope& scope = m_MenuScopes.emplace_back();
  scope.m_PopupId = popupId;
  scope.m_uiState = uiState;
  scope.m_fCursorY = rect.y + m_Theme.m_fPopupPadding;
  scope.m_Rect = rect;
  scope.m_uiItem = 0;
  scope.m_bBarRoot = bBarRoot;
  return true;
}

plUiRect plUiContext::NextMenuRow(float fHeight)
{
  MenuScope& scope = m_MenuScopes.back();
  const float fPad = m_Theme.m_fPopupPadding;
  const plUiRect r(scope.m_Rect.x + fPad, scope.m_fCursorY, scope.m_Rect.width - fPad * 2.0f, fHeight);
  scope.m_fCursorY += fHeight;
  return r;
}

void plUiContext::EndMenu()
{
  if (m_MenuScopes.empty())
    return;

  const MenuScope scope = m_MenuScopes.back();
  m_MenuScopes.pop_back();
  MenuState& st = m_MenuStates[scope.m_uiState];

  if (st.m_bHighlightFirst && !st.m_Items.empty())
  {
    st.m_iHighlight = NextEnabledItem(st.m_Items, -1, 1, ItemEnabled);
    st.m_bHighlightFirst = false;
    RequestRedraw(0.0f);
  }

  const plUiVec2 vSize(plUiMath::Ceil(plUiMath::Max(m_Theme.m_fMenuMinWidth, st.m_fNextWidth)), scope.m_fCursorY - scope.m_Rect.y + m_Theme.m_fPopupPadding);
  if (vSize != st.m_vSize)
  {
    st.m_vSize = vSize;
    RequestRedraw(0.0f);
  }

  EndPopupInternal();
}

void plUiContext::CloseMenuChain()
{
  if (!m_MenuScopes.empty())
    ClosePopup(m_MenuScopes[0].m_PopupId);
  m_uiBarFocusId = 0;
}

bool plUiContext::MenuItemInternal(plUiStringView sLabel, plUiStringView sShortcut, bool bEnabled, bool bChecked, bool bSubmenu, plUiId subId)
{
  if (m_MenuScopes.empty())
    return false;

  const std::uint32_t uiItem = m_MenuScopes.back().m_uiItem++;
  const plUiId popupId = m_MenuScopes.back().m_PopupId;
  MenuState& st = m_MenuStates[m_MenuScopes.back().m_uiState];
  st.m_Items.push_back(static_cast<std::uint8_t>((bEnabled ? ItemEnabled : 0) | (bSubmenu ? ItemSubmenu : 0)));

  const float fSize = m_Theme.m_fFontSize;
  const float fLabelW = MeasureTextWidth(plUiFontSlot::Body, sLabel, fSize);
  const float fShortcutW = sShortcut.empty() ? 0.0f : MeasureTextWidth(plUiFontSlot::Body, sShortcut, fSize - 1.0f) + 32.0f;
  st.m_fNextWidth = plUiMath::Max(st.m_fNextWidth, 28.0f + fLabelW + fShortcutW + (bSubmenu ? 24.0f : 0.0f) + 16.0f + m_Theme.m_fPopupPadding * 2.0f);

  const plUiRect row = NextMenuRow(m_Theme.m_fMenuItemHeight);
  const plUiId itemId = plUiHash::XxHash32(&uiItem, sizeof(uiItem), popupId) | 1u;

  bool bHovered = false;
  const bool bClicked = ButtonBehavior(itemId, row, &bHovered);
  if (bHovered && (m_bMouseMoved || WasPressedOn(itemId)))
  {
    st.m_iHighlight = static_cast<std::int32_t>(uiItem);

    // Hovering another item closes a submenu opened from this menu.
    if (!bSubmenu && m_bMouseMoved && GetTopLayer() > m_iCurrentLayer && m_iCurrentLayer >= 0)
      ClosePopupsFrom(static_cast<std::uint32_t>(m_iCurrentLayer + 1));
  }

  const bool bHighlighted = st.m_iHighlight == static_cast<std::int32_t>(uiItem);
  bool bActivated = false;

  if (bSubmenu)
  {
    const bool bKeyOpen = bHighlighted && st.m_bOpenSubmenu;
    if (bEnabled && ((bHovered && m_bMouseMoved) || bClicked || WasPressedOn(itemId) || bKeyOpen) && !IsPopupOpen(subId))
    {
      OpenPopup(subId);
      if (bKeyOpen)
        m_uiMenuKeyboardOpen = subId;
    }
  }
  else
  {
    bActivated = bEnabled && (bClicked || (bHighlighted && st.m_bActivate));
  }

  {
    plUiAccessBuilder b = Access(itemId, plUiAccessRole::MenuItem, row);
    b.Name(sLabel).Shortcut(sShortcut).Disabled(!bEnabled).PosInSet(uiItem + 1, plUiMath::Max(uiItem + 1, static_cast<std::uint32_t>(st.m_PrevItems.size())));
    if (bChecked)
      b.Checked(true);
    if (bSubmenu)
    {
      b.Expanded(IsPopupOpen(subId)).State(plUiAccessState::HasPopup).Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
      m_uiNextMenuOwner = itemId;
    }
    else
    {
      b.Actions(plUiAccessAction::Press);
    }
    if (bHighlighted && bEnabled)
      SetAccessFocus(itemId);
  }

  if ((bHighlighted && bEnabled) || (bSubmenu && IsPopupOpen(subId)))
    m_pBuilder->AddRect(row, plUiTheme::Mix(m_Theme.m_Raised, m_Theme.m_Accent, m_Theme.m_bLight ? 0.14f : 0.22f), plUiTheme::Slant(5.0f));

  // icon or check mark at x 10 of the menu, label at x 30, shortcut ending 12 px from the right edge
  const plUiColor8 ink = bEnabled ? m_Theme.m_Text : m_Theme.m_TextFaint;
  const char* szIcon = m_szNextMenuIcon;
  m_szNextMenuIcon = nullptr;
  if (bChecked)
    m_pBuilder->AddPath(plUiIcons::kCheck, plUiRect(row.x + 6.0f, row.y + row.height * 0.5f - 6.0f, 12.0f, 12.0f), bEnabled ? m_Theme.m_AccentInk : m_Theme.m_TextFaint);
  else if (szIcon != nullptr)
    m_pBuilder->AddPath(szIcon, plUiRect(row.x + 6.0f, row.y + row.height * 0.5f - 6.0f, 12.0f, 12.0f), bEnabled ? m_Theme.m_TextDim : m_Theme.m_TextFaint);

  Label(plUiFontSlot::Body, plUiRect(row.x + 26.0f, row.y, row.width - 34.0f, row.height), sLabel, fSize, ink);

  const float fRightPad = bSubmenu ? 26.0f : 8.0f;
  if (!sShortcut.empty())
    Label(plUiFontSlot::Body, plUiRect(row.x, row.y, row.width - fRightPad, row.height), sShortcut, fSize - 1.0f, m_Theme.m_TextFaint, plUiTextHAlign::Right);
  if (bSubmenu)
    m_pBuilder->AddPath(plUiIcons::kChevronRight, plUiRect(row.x + row.width - 16.0f, row.y + row.height * 0.5f - 4.0f, 8.0f, 8.0f), ink);

  return bActivated;
}

bool plUiContext::MenuItem(plUiStringView sLabel, plUiStringView sShortcut, bool bEnabled, bool bChecked)
{
  return MenuItem(sLabel, {.m_sShortcut = sShortcut, .m_bEnabled = bEnabled, .m_bChecked = bChecked, .m_szIconPath = m_szNextMenuIcon});
}

bool plUiContext::MenuItem(plUiStringView sLabel, const plUiMenuItemOptions& options)
{
  if (options.m_szIconPath != nullptr)
    m_szNextMenuIcon = options.m_szIconPath;
  if (!MenuItemInternal(sLabel, options.m_sShortcut, options.m_bEnabled, options.m_bChecked, false, 0))
    return false;

  CloseMenuChain();
  return true;
}

bool plUiContext::MenuItem(plUiAction& ref_action, const char* szIconPath)
{
  plUiString sShortcut;
  ref_action.m_Shortcut.Format(sShortcut);
  if (!MenuItem(ref_action.m_sLabel,
        {.m_sShortcut = sShortcut, .m_bEnabled = ref_action.m_bEnabled, .m_bChecked = ref_action.m_bChecked, .m_szIconPath = szIconPath}))
    return false;

  ref_action.Trigger();
  return true;
}

void plUiContext::MenuSeparator()
{
  if (m_MenuScopes.empty())
    return;

  const plUiRect row = NextMenuRow(m_Theme.m_fMenuSeparatorHeight);
  const MenuScope& scope = m_MenuScopes.back();
  Access(MakeSubId(scope.m_PopupId, "##separator") ^ scope.m_uiItem, plUiAccessRole::Separator, row);
  HLine(row.x + 4.0f, plUiMath::Floor(row.y + row.height * 0.5f), row.width - 8.0f, m_Theme.m_Line);
}

bool plUiContext::BeginMenu(plUiStringView sLabel, bool bEnabled)
{
  // Inside a menu: a submenu item.
  if (!m_MenuScopes.empty())
  {
    const plUiId subId = MakeSubId(m_MenuScopes.back().m_PopupId, sLabel);
    MenuItemInternal(sLabel, plUiStringView(), bEnabled, false, true, subId);
    const MenuScope& scope = m_MenuScopes.back();
    const plUiRect row(scope.m_Rect.x, scope.m_fCursorY - m_Theme.m_fMenuItemHeight, scope.m_Rect.width, m_Theme.m_fMenuItemHeight);
    return BeginMenuPopup(subId, row, plUiPopupPlacement::Right, false);
  }

  if (m_uiBarId == 0)
  {
    m_fNextMenuWidth = 0.0f;
    return false;
  }

  // In a menu bar: a title.
  const plUiId menuId = GetId(sLabel);
  const std::int32_t iIndex = static_cast<std::int32_t>(m_BarMenuIds.size());
  m_BarMenuIds.push_back(menuId);

  const float fSize = m_Theme.m_fFontSize;
  const float fW = plUiMath::Ceil(MeasureTextWidth(plUiFontSlot::Body, sLabel, fSize)) + 20.0f;
  const plUiRect r(m_fBarCursorX, m_BarRect.y, fW, m_BarRect.height);
  m_fBarCursorX += fW;

  bool bOpen = IsPopupOpen(menuId);

  // A screen reader's press on the title opens or closes its menu.
  if (bEnabled && TakeAccessAction(MakeSubId(menuId, "##title"), plUiAccessAction::Press))
  {
    if (bOpen)
      ClosePopup(menuId);
    else
    {
      OpenPopup(menuId);
      m_uiMenuKeyboardOpen = menuId;
    }
    bOpen = !bOpen;
  }

  if (bEnabled && !bOpen)
  {
    const bool bOver = Hit(r, m_Input.m_vMousePos) && IsMouseInHitClip();
    if (m_bBarMenuOpen && bOver && m_iHoverLayer < 0 && m_iCurrentLayer == -1 && m_bMouseMoved)
    {
      // While a menu of this bar is open, hovering another title switches to it.
      OpenPopup(menuId);
      bOpen = true;
    }
    else if (IsHot(r) && m_Input.WasButtonPressed(plUiMouseButton::Left))
    {
      OpenPopup(menuId);
      bOpen = true;
    }
  }

  if (bOpen)
    m_iBarFocusIndex = iIndex;

  const bool bHot = bEnabled && IsHot(r);
  const bool bKeyFocus = m_uiBarFocusId == m_uiBarId && m_iBarFocusIndex == iIndex;
  // titles are 24 high, 2 px below the bar's top; open and hovered titles are raised
  const plUiRect bg(r.x, r.y + 2.0f, r.width, plUiMath::Min(24.0f, r.height - 4.0f));
  if (bOpen || bHot || bKeyFocus)
    m_pBuilder->AddRect(bg, m_Theme.m_Raised, plUiTheme::Slant(5.0f));
  if (bKeyFocus && !bOpen)
    m_pBuilder->AddRectOutline(bg, m_Theme.m_FocusRing, m_Theme.m_fFocusRingWidth, plUiTheme::Slant(5.0f));

  const plUiColor8 ink = !bEnabled ? m_Theme.m_TextFaint : ((bOpen || bHot || bKeyFocus) ? m_Theme.m_Text : m_Theme.m_TextDim);
  Label(plUiFontSlot::Body, bg, sLabel, fSize, ink, plUiTextHAlign::Center);

  const plUiId titleId = MakeSubId(menuId, "##title");
  Access(titleId, plUiAccessRole::MenuItem, bg)
    .Name(sLabel)
    .Disabled(!bEnabled)
    .Expanded(bOpen)
    .State(plUiAccessState::HasPopup)
    .PosInSet(static_cast<std::uint32_t>(iIndex) + 1, plUiMath::Max(static_cast<std::uint32_t>(iIndex) + 1, static_cast<std::uint32_t>(m_PrevBarMenuIds.size())))
    .Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
  if (bKeyFocus && !bOpen)
    SetAccessFocus(titleId);
  m_uiNextMenuOwner = titleId;

  return BeginMenuPopup(menuId, plUiRect(r.x, bg.y, r.width, bg.height), plUiPopupPlacement::Below, true);
}

void plUiContext::BeginMenuBar(const plUiRect& rect)
{
  m_uiBarId = GetId("##MenuBar");
  PushId("##MenuBar");
  m_BarRect = rect;
  m_fBarCursorX = rect.x + 8.0f;
  m_BarMenuIds.clear();
  m_iBarSwitch = 0;
  m_bBarMenuOpen = !m_PopupStack.empty() && std::find(m_PrevBarMenuIds.begin(), m_PrevBarMenuIds.end(), m_PopupStack[0].m_Id) != m_PrevBarMenuIds.end();

  m_pBuilder->AddRect(rect, m_Theme.m_Surface);
  HLine(rect.x, rect.y + rect.height - 1.0f, rect.width, m_Theme.m_Line);
  m_bBarAccessPushed = PushAccessParent(Access(m_uiBarId, plUiAccessRole::MenuBar, rect));

  if (m_iCurrentLayer != -1 || GetTopModalLayer() >= 0)
    return;

  // Alt alone or F10 toggles keyboard focus on the bar.
  if (m_bAltTapped || m_Input.WasShortcutPressed(plUiKey::F10))
  {
    ConsumeKey(plUiKey::F10);
    if (m_uiBarFocusId == m_uiBarId || m_bBarMenuOpen)
    {
      m_uiBarFocusId = 0;
      if (m_bBarMenuOpen)
        ClosePopupsFrom(0);
      m_bBarMenuOpen = false;
    }
    else if (!m_PrevBarMenuIds.empty())
    {
      m_uiBarFocusId = m_uiBarId;
      m_iBarFocusIndex = 0;
      m_bFocusVisible = true;
    }
  }

  if (m_uiBarFocusId != m_uiBarId || m_bBarMenuOpen || !m_PopupStack.empty() || m_PrevBarMenuIds.empty())
    return;

  bool bAnyPress = false;
  for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    bAnyPress |= m_Input.m_ButtonPressed[i];

  const std::int32_t n = static_cast<std::int32_t>(m_PrevBarMenuIds.size());
  m_iBarFocusIndex = plUiMath::Clamp(m_iBarFocusIndex, 0, n - 1);
  if (bAnyPress || KeyPressed(plUiKey::Escape, false))
  {
    m_uiBarFocusId = 0;
    ConsumeKey(plUiKey::Escape);
    return;
  }

  if (KeyPressed(plUiKey::Left))
    m_iBarFocusIndex = (m_iBarFocusIndex + n - 1) % n;
  if (KeyPressed(plUiKey::Right))
    m_iBarFocusIndex = (m_iBarFocusIndex + 1) % n;
  if (KeyPressed(plUiKey::Enter, false) || KeyPressed(plUiKey::Space, false) || KeyPressed(plUiKey::Down, false))
  {
    const plUiId menuId = m_PrevBarMenuIds[m_iBarFocusIndex];
    OpenPopup(menuId);
    m_uiMenuKeyboardOpen = menuId;
    m_bBarMenuOpen = true;
  }

  for (plUiKey key : {plUiKey::Left, plUiKey::Right, plUiKey::Up, plUiKey::Down, plUiKey::Enter, plUiKey::Space})
    ConsumeKey(key);
}

void plUiContext::EndMenuBar()
{
  // Left or Right in an open bar menu moves to the neighbouring menu.
  if (m_iBarSwitch != 0 && !m_BarMenuIds.empty())
  {
    const std::int32_t n = static_cast<std::int32_t>(m_BarMenuIds.size());
    std::int32_t iCurrent = m_iBarFocusIndex;
    if (!m_PopupStack.empty())
    {
      const auto itOpen = std::find(m_BarMenuIds.begin(), m_BarMenuIds.end(), m_PopupStack[0].m_Id);
      const std::uint32_t uiOpen = itOpen != m_BarMenuIds.end() ? static_cast<std::uint32_t>(itOpen - m_BarMenuIds.begin()) : plUiInvalidIndex;
      if (uiOpen != plUiInvalidIndex)
        iCurrent = static_cast<std::int32_t>(uiOpen);
    }

    const std::int32_t iNext = ((iCurrent + m_iBarSwitch) % n + n) % n;
    const plUiId menuId = m_BarMenuIds[iNext];
    OpenPopup(menuId);
    m_uiMenuKeyboardOpen = menuId;
    m_iBarFocusIndex = iNext;
    m_uiBarFocusId = m_uiBarId;
    RequestRedraw(0.0f);
  }
  m_iBarSwitch = 0;

  PopAccessParent(m_bBarAccessPushed);
  m_bBarAccessPushed = false;

  m_PrevBarMenuIds = m_BarMenuIds;
  PopId();
  m_uiBarId = 0;
}

bool plUiContext::BeginContextMenu(plUiId id, const plUiRect& triggerRect)
{
  if (!IsPopupOpen(id) && m_Input.WasButtonReleased(plUiMouseButton::Right) && m_uiActiveId == 0 && IsCurrentLayerHovered() &&
      Hit(triggerRect, m_Input.m_vMousePos) && IsMouseInHitClip())
  {
    OpenPopup(id);
  }

  const std::uint32_t uiIndex = FindPopup(id);
  if (uiIndex == plUiInvalidIndex)
  {
    m_fNextMenuWidth = 0.0f;
    return false;
  }

  const plUiVec2 vAnchor = m_PopupStack[uiIndex].m_vAnchor;
  return BeginMenuPopup(id, plUiRect(vAnchor.x, vAnchor.y, 0.0f, 0.0f), plUiPopupPlacement::Point, false);
}

void plUiContext::EndContextMenu()
{
  EndMenu();
}
