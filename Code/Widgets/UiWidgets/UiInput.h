// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiWidgetsDLL.h>

/// \brief Identifies a widget across frames. 0 means none.
using plUiId = std::uint32_t;

/// \brief Platform-independent key codes. A platform host maps its native key codes to these.
enum class plUiKey : std::uint16_t
{
  None = 0,
  Escape,
  Enter,
  Tab,
  Backspace,
  Delete,
  Insert,
  Space,
  Left,
  Right,
  Up,
  Down,
  Home,
  End,
  PageUp,
  PageDown,
  A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  Key0, Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9,
  F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
  Minus,
  Equals,
  Comma,
  Period,
  Slash,
  Pause,
  Grave, ///< the ` key left of 1 on US layouts
  Count
};

/// \brief Mouse buttons tracked by plUiInputState.
enum class plUiMouseButton : std::uint8_t
{
  Left = 0,
  Right,
  Middle,
  Count
};

/// \brief Cursor shapes a widget asks for. The host shows the shape plUiContext::GetRequestedCursor() returns after EndFrame().
enum class plUiCursor : std::uint8_t
{
  Arrow = 0,
  IBeam,
  Hand,
  ResizeEW,
  ResizeNS,
  Move, ///< while a view is dragged to pan it, or a node is dragged across a canvas
  Count
};

/// \brief Modifier keys held during a key event or a frame.
struct plUiModifiers
{
  bool m_bCtrl = false;
  bool m_bShift = false;
  bool m_bAlt = false;

  static constexpr plUiModifiers Ctrl() { return {true, false, false}; }
  static constexpr plUiModifiers Shift() { return {false, true, false}; }
  static constexpr plUiModifiers Alt() { return {false, false, true}; }

  /// Combines modifiers: plUiModifiers::Ctrl() | plUiModifiers::Shift().
  constexpr plUiModifiers operator|(const plUiModifiers& rhs) const { return {m_bCtrl || rhs.m_bCtrl, m_bShift || rhs.m_bShift, m_bAlt || rhs.m_bAlt}; }

  bool IsNone() const { return !m_bCtrl && !m_bShift && !m_bAlt; }

  bool operator==(const plUiModifiers&) const = default;
};

/// \brief One key press. Auto-repeat sends further events with m_bRepeat set.
struct plUiKeyEvent
{
  plUiKey m_Key = plUiKey::None;
  plUiModifiers m_Modifiers;
  bool m_bRepeat = false;
};

/// \brief Text an input method (IME) is composing and the user has not committed yet.
///
/// While the user composes, for example typing kana that are then converted to kanji, the host fills this from the IME
/// and the focused text field draws it inline at its caret, underlined, without changing its text. Committing ends the
/// composition: the host clears it and delivers the result as plUiInputState::m_TypedChars. Offsets are bytes into
/// m_sText and lie on UTF-8 character boundaries.
struct plUiImeComposition
{
  plUiString m_sText;               ///< UTF-8; empty while nothing is being composed
  std::uint32_t m_uiCaret = 0;         ///< the IME's cursor inside m_sText
  std::uint32_t m_uiTargetStart = 0;   ///< the clause being converted, drawn with a heavier underline; none when start == end
  std::uint32_t m_uiTargetEnd = 0;

  bool IsActive() const { return !m_sText.empty(); }

  void Clear()
  {
    m_sText.clear();
    m_uiCaret = 0;
    m_uiTargetStart = 0;
    m_uiTargetEnd = 0;
  }

  bool operator==(const plUiImeComposition& rhs) const
  {
    return m_sText == rhs.m_sText && m_uiCaret == rhs.m_uiCaret && m_uiTargetStart == rhs.m_uiTargetStart && m_uiTargetEnd == rhs.m_uiTargetEnd;
  }
};

/// \brief What the focused text field asks of the host's text input after a frame (plUiContext::GetTextInputRequest()).
///
/// The host turns the IME on only while m_bActive and m_bAllowIme are both set, and places the IME's candidate window
/// next to m_CaretRect so it does not cover the text being composed.
struct plUiTextInputRequest
{
  bool m_bActive = false;   ///< a text field holds the keyboard focus
  bool m_bAllowIme = false; ///< the field accepts composed text (not for passwords, read-only or ASCII-only fields)
  plUiRect m_CaretRect = plUiRect(0, 0, 0, 0); ///< the caret in logical pixels

  bool operator==(const plUiTextInputRequest& rhs) const { return m_bActive == rhs.m_bActive && m_bAllowIme == rhs.m_bAllowIme && m_CaretRect == rhs.m_CaretRect; }
};

// The deprecated fields below would warn in the implicit constructors of every program that copies the struct.
PLUI_SUPPRESS_DEPRECATED_BEGIN

/// \brief Platform-agnostic per-frame input snapshot consumed by plUiContext.
///
/// Positions are in logical (DPI-independent) units. The host divides physical pixels by m_fDpiScale before filling it.
struct plUiInputState
{
  plUiVec2 m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
  bool m_ButtonDown[(int)plUiMouseButton::Count] = {};
  bool m_ButtonPressed[(int)plUiMouseButton::Count] = {};
  bool m_ButtonReleased[(int)plUiMouseButton::Count] = {};

  /// 1 for a single click, 2 for a double click, 3 for a triple click. Valid on the frame the left button is pressed.
  std::uint8_t m_uiClickCount = 0;

  /// Wheel movement in logical units: positive y scrolls content up (wheel away from the user), positive x scrolls right.
  plUiVec2 m_vWheel = plUiVec2::MakeZero();

  /// Modifiers held at the end of the frame.
  plUiModifiers m_Modifiers;

  /// Key presses this frame, including auto-repeats, in order.
  plUiSmallArray<plUiKeyEvent, 16> m_KeyEvents;

  /// Unicode code points typed this frame (surrogate pairs joined, control characters removed).
  plUiSmallArray<std::uint32_t, 16> m_TypedChars;

  /// The IME composition as it is now. Held state: it stays until the IME changes or ends it.
  plUiImeComposition m_Ime;

  /// The composition changed since the last frame (started, updated or ended).
  bool m_bImeChanged = false;

  /// Alt was pressed and released this frame with no other key or button in between (focuses the menu bar).
  bool m_bAltTapped = false;

  /// Logical to physical pixel scale of the window (1 at 96 DPI).
  float m_fDpiScale = 1.0f;

  bool m_bWindowFocused = true;

  // Shorthands that copy the state above. Deprecated: a host that forgets UpdateShorthands() leaves them stale.
  PLUI_DEPRECATED("Use IsButtonDown(plUiMouseButton::Left).") bool m_bMouseDown = false;
  PLUI_DEPRECATED("Use WasButtonPressed(plUiMouseButton::Left).") bool m_bMousePressed = false;
  PLUI_DEPRECATED("Use WasButtonReleased(plUiMouseButton::Left).") bool m_bMouseReleased = false;
  PLUI_DEPRECATED("Use m_vWheel.y.") float m_fWheelDelta = 0.0f;
  PLUI_DEPRECATED("Use WasKeyPressed(plUiKey::Backspace).") bool m_bBackspacePressed = false;
  PLUI_DEPRECATED("Use WasKeyPressed(plUiKey::Enter).") bool m_bEnterPressed = false;
  PLUI_DEPRECATED("Use WasKeyPressed(plUiKey::Escape).") bool m_bEscapePressed = false;

  bool IsButtonDown(plUiMouseButton button) const { return m_ButtonDown[(int)button]; }
  bool WasButtonPressed(plUiMouseButton button) const { return m_ButtonPressed[(int)button]; }
  bool WasButtonReleased(plUiMouseButton button) const { return m_ButtonReleased[(int)button]; }

  PLUI_DEPRECATED("Use IsButtonDown().") bool IsDown(plUiMouseButton button) const { return IsButtonDown(button); }
  PLUI_DEPRECATED("Use WasButtonPressed().") bool WasPressed(plUiMouseButton button) const { return WasButtonPressed(button); }
  PLUI_DEPRECATED("Use WasButtonReleased().") bool WasReleased(plUiMouseButton button) const { return WasButtonReleased(button); }

  /// Whether key was pressed this frame. Repeats count unless bAllowRepeat is false.
  bool WasKeyPressed(plUiKey key, bool bAllowRepeat = true) const
  {
    for (const plUiKeyEvent& e : m_KeyEvents)
    {
      if (e.m_Key == key && (bAllowRepeat || !e.m_bRepeat))
        return true;
    }
    return false;
  }

  /// Whether key was pressed this frame with exactly these modifiers (no repeats).
  bool WasShortcutPressed(plUiKey key, plUiModifiers modifiers = {}) const
  {
    for (const plUiKeyEvent& e : m_KeyEvents)
    {
      if (e.m_Key == key && !e.m_bRepeat && e.m_Modifiers == modifiers)
        return true;
    }
    return false;
  }

  PLUI_DEPRECATED("Use WasShortcutPressed(key, plUiModifiers).")
  bool WasShortcutPressed(plUiKey key, bool bCtrl, bool bShift = false, bool bAlt = false) const { return WasShortcutPressed(key, plUiModifiers{bCtrl, bShift, bAlt}); }

  /// Fills the deprecated shorthands from the full state. Hosts no longer need to call it.
  PLUI_DEPRECATED("The shorthands it fills are deprecated; read the full state instead.")
  void UpdateShorthands()
  {
    m_bMouseDown = m_ButtonDown[(int)plUiMouseButton::Left];
    m_bMousePressed = m_ButtonPressed[(int)plUiMouseButton::Left];
    m_bMouseReleased = m_ButtonReleased[(int)plUiMouseButton::Left];
    m_fWheelDelta = m_vWheel.y;
    m_bBackspacePressed = WasKeyPressed(plUiKey::Backspace);
    m_bEnterPressed = WasKeyPressed(plUiKey::Enter);
    m_bEscapePressed = WasKeyPressed(plUiKey::Escape);
  }

  /// Whether anything happened this frame that can change what the UI shows.
  bool HasEvents() const
  {
    for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    {
      if (m_ButtonPressed[i] || m_ButtonReleased[i])
        return true;
    }
    return !m_vWheel.IsZero() || !m_KeyEvents.empty() || !m_TypedChars.empty() || m_bAltTapped || m_bImeChanged;
  }

  void ClearFrameTransient()
  {
    for (int i = 0; i < (int)plUiMouseButton::Count; ++i)
    {
      m_ButtonPressed[i] = false;
      m_ButtonReleased[i] = false;
    }
    m_uiClickCount = 0;
    m_bAltTapped = false;
    m_bImeChanged = false;
    m_vWheel = plUiVec2::MakeZero();
    m_KeyEvents.clear();
    m_TypedChars.clear();
    UpdateShorthands();
  }

};

PLUI_SUPPRESS_DEPRECATED_END

/// \brief Services a widget needs from the host: clipboard and redraw requests. The IME position goes the other way,
/// through plUiContext::GetTextInputRequest() after each frame.
///
/// The host implements this and hands it to plUiContext::SetPlatformServices(). Every method has a safe default, so a
/// host (or a test) may leave any of them out.
class PLUI_WIDGETS_API plUiPlatformServices
{
public:
  virtual ~plUiPlatformServices() = default;

  virtual bool GetClipboardText(plUiString& out_sText)
  {
    out_sText.clear();
    return false;
  }

  virtual bool SetClipboardText(plUiStringView sText)
  {
    PLUI_IGNORE_UNUSED(sText);
    return false;
  }

  /// Asks for another frame within fDelaySeconds even without input (animations, caret blink). 0 means as soon as possible.
  virtual void RequestRedraw(float fDelaySeconds = 0.0f) { PLUI_IGNORE_UNUSED(fDelaySeconds); }
};
