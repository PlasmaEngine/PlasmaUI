// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiString.h>
#include <UiPlatformLinux/Implementation/UiLinuxKeyboard.h>
#include <UiPlatformLinux/UiPlatformWindow.h>

#include <cstdlib>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

namespace
{
  const char* GetComposeLocale()
  {
    for (const char* szName : {"LC_ALL", "LC_CTYPE", "LANG"})
    {
      const char* szValue = std::getenv(szName);
      if (szValue != nullptr && szValue[0] != '\0')
        return szValue;
    }
    return "C";
  }
} // namespace

plUiLinuxKeyboard::plUiLinuxKeyboard()
{
  m_pContext = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
  if (m_pContext == nullptr)
    return;

  // Without a compose table for the locale (a minimal system), dead keys still give their own keysym's text.
  m_pComposeTable = xkb_compose_table_new_from_locale(m_pContext, GetComposeLocale(), XKB_COMPOSE_COMPILE_NO_FLAGS);
  if (m_pComposeTable != nullptr)
    m_pComposeState = xkb_compose_state_new(m_pComposeTable, XKB_COMPOSE_STATE_NO_FLAGS);
}

plUiLinuxKeyboard::~plUiLinuxKeyboard()
{
  SetKeymap(nullptr, nullptr);
  if (m_pComposeState != nullptr)
    xkb_compose_state_unref(m_pComposeState);
  if (m_pComposeTable != nullptr)
    xkb_compose_table_unref(m_pComposeTable);
  if (m_pContext != nullptr)
    xkb_context_unref(m_pContext);
}

void plUiLinuxKeyboard::SetKeymap(xkb_keymap* pKeymap, xkb_state* pState)
{
  if (m_pState != nullptr)
    xkb_state_unref(m_pState);
  if (m_pKeymap != nullptr)
    xkb_keymap_unref(m_pKeymap);

  m_pKeymap = pKeymap;
  m_pState = pState;
  ResetCompose();
}

void plUiLinuxKeyboard::UpdateMask(std::uint32_t uiDepressedMods, std::uint32_t uiLatchedMods, std::uint32_t uiLockedMods, std::uint32_t uiDepressedLayout, std::uint32_t uiLatchedLayout, std::uint32_t uiLockedLayout)
{
  if (m_pState != nullptr)
    xkb_state_update_mask(m_pState, uiDepressedMods, uiLatchedMods, uiLockedMods, uiDepressedLayout, uiLatchedLayout, uiLockedLayout);
}

void plUiLinuxKeyboard::UpdateKey(std::uint32_t uiKeycode, bool bPressed)
{
  if (m_pState != nullptr)
    xkb_state_update_key(m_pState, uiKeycode, bPressed ? XKB_KEY_DOWN : XKB_KEY_UP);
}

std::uint32_t plUiLinuxKeyboard::GetKeysym(std::uint32_t uiKeycode) const
{
  return m_pState != nullptr ? xkb_state_key_get_one_sym(m_pState, uiKeycode) : XKB_KEY_NoSymbol;
}

plUiKey plUiLinuxKeyboard::GetUiKey(std::uint32_t uiKeycode) const
{
  if (m_pState == nullptr)
    return plUiKey::None;

  const plUiKey key = plUiPlatformLinuxWindow::TranslateKeysym(GetKeysym(uiKeycode));
  if (key != plUiKey::None)
    return key;

  // The unshifted keysym of each layout, for keys whose current symbol is not one plUiKey knows (Cyrillic letters).
  const xkb_layout_index_t uiLayouts = xkb_keymap_num_layouts_for_key(m_pKeymap, uiKeycode);
  for (xkb_layout_index_t uiLayout = 0; uiLayout < uiLayouts; ++uiLayout)
  {
    const xkb_keysym_t* pSyms = nullptr;
    const int iCount = xkb_keymap_key_get_syms_by_level(m_pKeymap, uiKeycode, uiLayout, 0, &pSyms);
    for (int i = 0; i < iCount; ++i)
    {
      const plUiKey layoutKey = plUiPlatformLinuxWindow::TranslateKeysym(pSyms[i]);
      if (layoutKey != plUiKey::None)
        return layoutKey;
    }
  }

  return plUiKey::None;
}

plUiModifiers plUiLinuxKeyboard::GetModifiers() const
{
  plUiModifiers mods;
  if (m_pState != nullptr)
  {
    mods.m_bCtrl = xkb_state_mod_name_is_active(m_pState, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0;
    mods.m_bShift = xkb_state_mod_name_is_active(m_pState, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0;
    mods.m_bAlt = xkb_state_mod_name_is_active(m_pState, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0;
  }
  return mods;
}

std::uint32_t plUiLinuxKeyboard::GetModifierMask() const
{
  // XKB keeps the core modifiers at their X11 bit positions, so the serialised mask is the core state.
  return m_pState != nullptr ? xkb_state_serialize_mods(m_pState, XKB_STATE_MODS_EFFECTIVE) : 0;
}

void plUiLinuxKeyboard::GetTypedText(std::uint32_t uiKeycode, plUiSmallArray<std::uint32_t, 16>& out_codePoints)
{
  if (m_pState == nullptr)
    return;

  // Ctrl and Alt combinations are shortcuts. AltGr is a separate modifier (ISO_Level3_Shift), so it still types.
  const plUiModifiers mods = GetModifiers();
  if (mods.m_bCtrl || mods.m_bAlt)
    return;

  const xkb_keysym_t keysym = xkb_state_key_get_one_sym(m_pState, uiKeycode);
  if (m_pComposeState != nullptr && xkb_compose_state_feed(m_pComposeState, keysym) == XKB_COMPOSE_FEED_ACCEPTED)
  {
    switch (xkb_compose_state_get_status(m_pComposeState))
    {
      case XKB_COMPOSE_COMPOSING:
        return;

      case XKB_COMPOSE_CANCELLED:
        xkb_compose_state_reset(m_pComposeState);
        return;

      case XKB_COMPOSE_COMPOSED:
      {
        char szUtf8[64] = {};
        xkb_compose_state_get_utf8(m_pComposeState, szUtf8, sizeof(szUtf8));
        xkb_compose_state_reset(m_pComposeState);

        const char* pText = szUtf8;
        while (*pText != '\0')
        {
          const std::uint32_t uiCodePoint = plUiUtf8::DecodeNext(pText, pText + std::strlen(pText));
          if (plUiPlatformLinuxWindow::IsTypedCodePoint(uiCodePoint))
            out_codePoints.push_back(uiCodePoint);
        }
        return;
      }

      case XKB_COMPOSE_NOTHING:
        break;
    }
  }

  const std::uint32_t uiCodePoint = xkb_state_key_get_utf32(m_pState, uiKeycode);
  if (plUiPlatformLinuxWindow::IsTypedCodePoint(uiCodePoint))
    out_codePoints.push_back(uiCodePoint);
}

void plUiLinuxKeyboard::ResetCompose()
{
  if (m_pComposeState != nullptr)
    xkb_compose_state_reset(m_pComposeState);
}

bool plUiLinuxKeyboard::KeyRepeats(std::uint32_t uiKeycode) const
{
  return m_pKeymap != nullptr && xkb_keymap_key_repeats(m_pKeymap, uiKeycode) != 0;
}
