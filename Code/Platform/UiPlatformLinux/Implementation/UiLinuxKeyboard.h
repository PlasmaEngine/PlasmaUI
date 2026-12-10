// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiSmallArray.h>
#include <UiWidgets/UiInput.h>

struct xkb_context;
struct xkb_keymap;
struct xkb_state;
struct xkb_compose_table;
struct xkb_compose_state;

/// The keyboard layout state every Linux display system shares: X11 and Wayland both describe keys as XKB keycodes
/// with an XKB keymap. Turns key presses into keysyms, plUiKeys, modifiers and typed text, including the layout's
/// compose sequences (dead keys and the Compose key).
class plUiLinuxKeyboard
{
public:
  plUiLinuxKeyboard();
  ~plUiLinuxKeyboard();

  xkb_context* GetContext() const { return m_pContext; }

  /// Takes ownership of a new keymap and state, for example after the layout changed.
  void SetKeymap(xkb_keymap* pKeymap, xkb_state* pState);
  bool HasKeymap() const { return m_pState != nullptr; }

  /// Applies a modifier and layout state reported by the display server.
  void UpdateMask(std::uint32_t uiDepressedMods, std::uint32_t uiLatchedMods, std::uint32_t uiLockedMods, std::uint32_t uiDepressedLayout, std::uint32_t uiLatchedLayout, std::uint32_t uiLockedLayout);

  /// Tracks a key in the state machine itself, for display systems that do not report modifier state (X11 core events
  /// without the XKB extension).
  void UpdateKey(std::uint32_t uiKeycode, bool bPressed);

  /// The keysym the key gives with the current modifiers and layout.
  std::uint32_t GetKeysym(std::uint32_t uiKeycode) const;

  /// The plUiKey of a key. Keys of non-Latin layouts fall back to the first layout that gives a known key, so that
  /// shortcuts such as Ctrl+C work with a Cyrillic layout as they do on Windows.
  plUiKey GetUiKey(std::uint32_t uiKeycode) const;

  plUiModifiers GetModifiers() const;

  /// The effective modifiers as an X11 core state mask (Shift 1, Lock 2, Control 4, Mod1 8 and so on), as input
  /// method daemons want them.
  std::uint32_t GetModifierMask() const;

  /// Feeds a key press to the compose state and appends the text it completes to out_codePoints. Returns nothing while
  /// a compose sequence is in progress, and nothing when Ctrl or Alt are held (those are shortcuts, not text).
  void GetTypedText(std::uint32_t uiKeycode, plUiSmallArray<std::uint32_t, 16>& out_codePoints);

  /// Drops a half-finished compose sequence, for example when the window loses the focus.
  void ResetCompose();

  /// Whether the key repeats when held, per the keymap (modifiers do not).
  bool KeyRepeats(std::uint32_t uiKeycode) const;

private:
  xkb_context* m_pContext = nullptr;
  xkb_keymap* m_pKeymap = nullptr;
  xkb_state* m_pState = nullptr;
  xkb_compose_table* m_pComposeTable = nullptr;
  xkb_compose_state* m_pComposeState = nullptr;
};
