// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>
#include <memory>
#include <UiCore/Rendering/UiRenderBackend.h>
#include <UiPlatformLinux/UiPlatformLinuxDLL.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiInput.h>

class plUiAccessTree;
class plUiLinuxWindowSystem;
class plUiLinuxWindowSink;
class plUiLinuxKeyboard;

/// \brief The window host uses the widget layer's key and cursor enums. These names match the Windows host.
using plUiPlatformKey = plUiKey;
using plUiPlatformCursor = plUiCursor;

/// \brief Receives the keys the Linux window host would turn into typed text, so an input method can compose text.
///
/// The host has no input method of its own beyond the compose sequences of the keyboard layout (dead keys and the
/// Compose key). An input method client, such as one speaking to IBus or Fcitx over D-Bus, implements this interface
/// and is handed to plUiPlatformLinuxWindow::SetInputMethod(). It is told where the text caret is and whether a text
/// field accepting composed text has the focus, sees every key press first, shows its composition through
/// SetImeComposition() and passes finished text back with CommitText().
class PLUI_PLATFORM_LINUX_API plUiLinuxInputMethod
{
public:
  virtual ~plUiLinuxInputMethod() = default;

  /// A key went down or up. uiKeycode is the XKB keycode, uiKeysym the keysym it gives with the current modifiers.
  /// Returning true consumes the key: it produces neither a plUiKeyEvent nor typed text.
  virtual bool FilterKey(std::uint32_t uiKeycode, std::uint32_t uiKeysym, bool bPressed) = 0;

  /// Whether a text field has the keyboard focus. Input methods only compose text while it does.
  virtual void SetTextInputActive(bool bActive) { PLUI_IGNORE_UNUSED(bActive); }

  /// The text caret in physical pixels relative to the window's client area, for placing a candidate window.
  virtual void SetCaretRect(const plUiRect& caretRect) { PLUI_IGNORE_UNUSED(caretRect); }

  /// The window gained or lost the keyboard focus.
  virtual void SetWindowFocused(bool bFocused) { PLUI_IGNORE_UNUSED(bFocused); }
};

/// \brief Linux desktop window host: input, DPI scale, an event-driven wait, cursors and clipboard, with the same calls
/// as the Windows host (plUiPlatformWin32Window), so the same app source builds for both.
///
/// The window talks to X11 through XCB, which also covers Wayland desktops through XWayland. The host splits into the
/// part every display system shares (input state, keyboard layouts through xkbcommon, click counting, the event wait)
/// and a display backend; a native Wayland backend can be added beside the X11 one without changing this class.
///
/// The scale comes from the Xft.dpi X resource that desktops set for their scaling setting (96 DPI is 1), and the
/// environment variable PLUI_SCALE overrides it. Client sizes are in physical pixels, input positions in logical pixels.
/// Closing the window only makes DispatchMessages() and PumpEvents() return false; the owner calls Destroy() once
/// anything bound to the window, such as a swap chain, has been released.
class PLUI_PLATFORM_LINUX_API plUiPlatformLinuxWindow
{
public:
  plUiPlatformLinuxWindow();
  ~plUiPlatformLinuxWindow();

  plUiPlatformLinuxWindow(const plUiPlatformLinuxWindow&) = delete;
  plUiPlatformLinuxWindow& operator=(const plUiPlatformLinuxWindow&) = delete;

  /// Opens the display named by DISPLAY and creates the window. Fails when no X server is reachable.
  plUiResult Create(const plUiWindowDesc& desc);
  void Destroy();

  // --- Event loop ---

  /// Handles pending display events and collects them into out_events. Returns false when the window is closing.
  bool PumpEvents(plUiWindowEvents& out_events);

  /// Handles pending display events without collecting them. Returns false when the window is closing.
  bool DispatchMessages();

  /// Moves the events gathered since the last call into out_events and clears the per-collection parts.
  void CollectEvents(plUiWindowEvents& out_events);

  /// Blocks until a display event arrives, Wake() is called, a registered plUiLinuxEventSource becomes readable or the
  /// timeout passes. A negative timeout waits without limit. Returns true when something arrived, false on timeout.
  bool WaitForEvents(plUiDuration timeout);

  /// Ends a WaitForEvents() early. Safe to call from any thread.
  void Wake();

  /// Kept for parity with the Windows host. X11 window managers resize windows without a modal loop on the app's
  /// thread, so the callback is never needed and never called.
  void SetLiveRenderCallback(plUiFunction<void()> callback) { m_OnLiveRender = callback; }

  bool IsInSizeMove() const { return false; }

  // --- Window state ---

  void RequestClose();
  bool IsOpen() const;

  /// A plUiNativeWindow describing the display connection and window, for plUiBackendVulkan::CreateSwapChain().
  void* GetNativeHandle() const;

  /// Client size in physical pixels.
  plUiSizeU32 GetClientSize() const { return m_ClientSize; }

  /// Logical to physical pixel scale (1 at 96 DPI).
  float GetDpiScale() const { return m_fDpiScale; }

  void Show(bool bMaximized = false);
  void SetTitle(plUiStringView sTitle);

  /// Asks the window manager to mark the window as wanting attention (a highlighted task bar entry) until it is
  /// focused. Does nothing while the window has the focus.
  void RequestAttention();
  void CancelAttention();

  /// Sets the window icon from an .ico file. Only icons stored as 32-bit bitmaps are read; entries stored as PNG are
  /// skipped. Fails when the file holds no usable image.
  plUiResult SetIconFromFile(plUiStringView sIcoPath);

  /// Fails: Linux executables carry no icon resources. Use SetIconFromFile() or SetIconFromPixels().
  plUiResult SetIconFromResource(std::uint32_t uiResourceId);

  /// Sets the window icon from straight RGBA8 pixels, row by row. Several sizes can be set by calling it once per size
  /// with bReplace false after the first.
  plUiResult SetIconFromPixels(std::uint32_t uiWidth, std::uint32_t uiHeight, const std::uint8_t* pRgba, bool bReplace = true);

  void Maximize();
  void Minimize();
  void Restore();
  bool IsMaximized() const;
  bool IsMinimized() const;

  /// The client area's rectangle on the desktop in physical pixels while the window is not maximised, and whether it is.
  bool GetPlacement(plUiWindowPlacement& out_placement) const;

  /// Applies a saved placement. Fails, and leaves the window as it is, when the rectangle is on no connected monitor.
  /// A hidden window only takes the rectangle and stays hidden; Show(placement.m_bMaximized) then shows it.
  plUiResult SetPlacement(const plUiWindowPlacement& placement);

  void SetCursor(plUiCursor cursor);

  // --- Text input, for input methods ---

  /// Hands key presses to an input method first, in place of the default one, and does not own it. nullptr removes
  /// any input method, the default one included.
  ///
  /// By default Create() sets up a client for IBus and Fcitx 5 (through the org.freedesktop.portal.IBus service), which
  /// connects the first time a text field that takes composed text has the focus. PLUI_IME=off in the environment
  /// leaves it out.
  void SetInputMethod(plUiLinuxInputMethod* pInputMethod);

  /// Applies plUiContext::GetTextInputRequest() after a frame, as plUiPlatformWin32Window::SetTextInput() does: the
  /// input method composes only while a text field that accepts composed text has the focus, and is told where its
  /// caret is (in physical pixels). Does nothing while the request stays the same, so the owner may call it every frame.
  void SetTextInput(const plUiTextInputRequest& request);

  /// For the input method: the composition (preedit) it shows, which the focused text field draws inline. Held until
  /// it changes; an empty composition ends it. Reported as plUiInputState::m_Ime and m_bImeChanged.
  void SetImeComposition(const plUiImeComposition& composition);

  /// For the input method: adds finished text to the typed characters of the next collection.
  void CommitText(plUiStringView sText);

  // --- Screen readers ---

  /// Screen readers on Linux (AT-SPI) are not served yet: these keep the same calls as the other hosts and do nothing.
  /// IsAccessibilityActive() is false, so the tree stays off unless the program turns it on itself.
  void EnableAccessibility(plUiAccessTree* pTree, plUiFunction<void()> onActivate, plUiFunction<void()> onWake)
  {
    PLUI_IGNORE_UNUSED(pTree);
    PLUI_IGNORE_UNUSED(onActivate);
    PLUI_IGNORE_UNUSED(onWake);
  }

  /// See EnableAccessibility().
  void RaiseAccessEvents() {}

  /// Whether a screen reader has asked for the tree; always false until AT-SPI is served.
  bool IsAccessibilityActive() const { return false; }

  // --- Clipboard (UTF-8) ---

  /// Reads the CLIPBOARD selection. Needs an open window; waits up to half a second for the owning program to answer.
  static bool GetClipboardText(plUiString& out_sText);

  /// Takes the CLIPBOARD selection. The text stays available while the first open window lives.
  static bool SetClipboardText(plUiStringView sText);

  // --- Input translation, exposed for tests ---

  /// Logical pixels one wheel line scrolls, as on Windows.
  static constexpr float kWheelLinePixels = 40.0f;

  /// Lines one wheel step scrolls. X11 has no system setting for it; 3 matches the Windows default.
  static constexpr std::uint32_t kWheelLinesPerStep = 3;

  /// Maps an X keysym to a plUiKey. Letters map in either case; unmapped keysyms give plUiKey::None.
  static plUiKey TranslateKeysym(std::uint32_t uiKeysym);

  /// The main keysym that maps to key. Returns 0 for plUiKey::None and plUiKey::Count.
  static std::uint32_t GetKeysym(plUiKey key);

  /// How many clicks a button press continues: 1, 2 or 3. Within the double-click time and distance of the previous
  /// press of the same button the count grows, after three it starts over.
  static std::uint8_t NextClickCount(std::uint8_t uiPreviousCount, bool bSameButton, std::uint32_t uiMillisecondsSincePrevious, std::uint32_t uiDoubleClickMilliseconds, const plUiVec2& vDistancePixels, const plUiVec2& vMaxDistancePixels);

  /// Whether a code point from the keyboard is typed text. Control characters are not.
  static bool IsTypedCodePoint(std::uint32_t uiCodePoint);

private:
  friend class plUiLinuxWindowSink;

  void OnButton(plUiMouseButton button, bool bDown, const plUiVec2& vPhysicalPos, std::uint32_t uiTimeMs);
  void OnWheel(float fStepsX, float fStepsY);
  void OnPointerMoved(const plUiVec2& vPhysicalPos);
  void OnPointerLeft();
  void OnKey(std::uint32_t uiKeycode, bool bPressed);
  void OnFocus(bool bFocused);
  void ApplyTextInput();
  void OnResized(plUiSizeU32 size);
  void OnScaleChanged(float fScale);
  void ReleaseAllButtons();
  void UpdateModifiers();
  float GetScaleOverride() const;

  std::unique_ptr<plUiLinuxWindowSystem> m_pSystem;
  std::unique_ptr<plUiLinuxKeyboard> m_pKeyboard;
  std::unique_ptr<plUiLinuxWindowSink> m_pSink;
  plUiLinuxInputMethod* m_pInputMethod = nullptr;
  std::unique_ptr<plUiLinuxInputMethod> m_pDefaultInputMethod;
  plUiTextInputRequest m_TextInput;
  bool m_bTextInputApplied = false;
  int m_iWakeFd = -1;

  plUiSizeU32 m_ClientSize = plUiSizeU32(0, 0);
  float m_fDpiScale = 1.0f;
  bool m_bRunning = false;
  bool m_bAltAlone = false; ///< Alt is down and nothing else was pressed since
  plUiCursor m_CurrentCursor = plUiCursor::Arrow;
  plUiFunction<void()> m_OnLiveRender;

  // Click counting
  plUiMouseButton m_LastClickButton = plUiMouseButton::Count;
  std::uint32_t m_uiLastClickTime = 0;
  plUiVec2 m_vLastClickPos = plUiVec2::MakeZero();
  std::uint8_t m_uiLastClickCount = 0;

  plUiSmallArray<std::uint32_t, 8> m_PressedKeys; ///< keycodes held, to tell auto-repeat from new presses
  plUiArray<std::uint32_t> m_IconData;     ///< _NET_WM_ICON layout
  plUiWindowEvents m_Pending;
};
