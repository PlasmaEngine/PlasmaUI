// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>
#include <UiBase/UiTypes.h>
#include <UiBase/UiVec.h>
#include <UiPlatformWin32/UiPlatformAccessibility.h>
#include <UiPlatformWin32/UiPlatformWin32DLL.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiInput.h>

/// \brief The window host uses the widget layer's key and cursor enums. These names remain for older callers.
using plUiPlatformKey = plUiKey;
using plUiPlatformCursor = plUiCursor;

/// \brief Replaceable Win32 desktop window host: input, per-monitor DPI, an event-driven wait, cursors and clipboard.
///
/// The process is made per-monitor DPI aware (v2) when the first window is created. Closing the window only makes
/// DispatchMessages() and PumpEvents() return false; the owner calls Destroy() once anything bound to the window, such
/// as a swap chain, has been released. Client sizes are in physical pixels, input positions in logical pixels.
class PLUI_PLATFORM_WIN32_API plUiPlatformWin32Window
{
public:
  plUiPlatformWin32Window();
  ~plUiPlatformWin32Window();

  plUiPlatformWin32Window(const plUiPlatformWin32Window&) = delete;
  plUiPlatformWin32Window& operator=(const plUiPlatformWin32Window&) = delete;

  plUiResult Create(const plUiWindowDesc& desc);
  void Destroy();

  // --- Event loop ---

  /// Dispatches pending Win32 messages and collects the events into out_events. Returns false when the window is closing.
  bool PumpEvents(plUiWindowEvents& out_events);

  /// Dispatches pending Win32 messages without collecting them. Returns false when the window is closing.
  bool DispatchMessages();

  /// Moves the events gathered since the last call into out_events and clears the per-collection parts.
  void CollectEvents(plUiWindowEvents& out_events);

  /// Blocks until a message arrives, Wake() is called or the timeout passes. A negative timeout waits without limit.
  /// Returns true when a message or a wake arrived, false on timeout.
  bool WaitForEvents(plUiDuration timeout);

  /// Ends a WaitForEvents() early. Safe to call from any thread.
  void Wake();

  /// Called while Windows runs its own modal loop for sizing or moving the window: on every size change and on a
  /// timer while the loop lasts. The owner draws a frame from it, so the window keeps updating while it is dragged.
  void SetLiveRenderCallback(plUiFunction<void()> callback) { m_OnLiveRender = callback; }

  bool IsInSizeMove() const { return m_bInSizeMove; }

  // --- Window state ---

  void RequestClose();
  bool IsOpen() const { return m_pHwnd != nullptr && m_bRunning; }
  void* GetNativeHandle() const { return m_pHwnd; }

  /// Client size in physical pixels.
  plUiSizeU32 GetClientSize() const { return m_ClientSize; }

  /// Logical to physical pixel scale of the monitor the window is on (1 at 96 DPI).
  float GetDpiScale() const { return m_fDpiScale; }

  void Show(bool bMaximized = false);

  /// Drag a tool without stealing capture from its owner. Positions are physical desktop pixels.
  void EnableDockCaption(plUiPlatformWin32Window& owner);
  plUiVec2 GetPointerScreen() const { return m_vPointerScreen; }
  plUiVec2 ScreenToLogical(plUiVec2 screen) const;
  plUiVec2 GetFrameOrigin() const;
  void HideTool();
  void MoveTool(plUiVec2 origin, bool constrain = false);
  void SetTitle(plUiStringView sTitle);

  /// Flashes the taskbar button to ask for the user's attention, for example when a long task finished, until the
  /// window comes to the front. Does nothing while the window is in the foreground.
  void RequestAttention();

  /// Stops a flashing taskbar button.
  void CancelAttention();

  /// Sets the big and small window icons from an .ico file.
  plUiResult SetIconFromFile(plUiStringView sIcoPath);

  /// Sets the big and small window icons from an icon resource of the executable.
  plUiResult SetIconFromResource(std::uint32_t uiResourceId);

  void Maximize();
  void Minimize();
  void Restore();
  bool IsMaximized() const;
  bool IsMinimized() const;

  bool GetPlacement(plUiWindowPlacement& out_placement) const;

  /// Applies a saved placement. Fails, and leaves the window as it is, when the rectangle is on no connected monitor.
  /// A hidden window only takes the rectangle and stays hidden; Show(placement.m_bMaximized) then shows it.
  plUiResult SetPlacement(const plUiWindowPlacement& placement);

  void SetCursor(plUiCursor cursor);

  // --- Text input and IME ---

  /// Applies plUiContext::GetTextInputRequest() after a frame: turns the IME on only while a text field that accepts
  /// composed text has the focus, and places the IME's candidate window at its caret. Does nothing while the request
  /// stays the same, so the owner may call it every frame.
  ///
  /// Compositions arrive through IMM as plUiInputState::m_Ime, and the committed text as m_TypedChars. The IME's own
  /// composition window stays hidden because the text field draws the composition inline.
  void SetTextInput(const plUiTextInputRequest& request);

  // --- Screen readers ---

  /// Serves pTree to screen readers through UI Automation (see plUiPlatformWin32Accessibility). onActivate runs on
  /// the UI thread when a screen reader first asks, and should turn the tree on; onWake may run on any thread after a
  /// screen reader asked for an action, and should make the loop draw a frame. Call after Create().
  void EnableAccessibility(plUiAccessTree* pTree, plUiFunction<void()> onActivate, plUiFunction<void()> onWake);

  /// Raises the screen reader events of the tree's last published frame. Call after each frame.
  void RaiseAccessEvents();

  /// Whether a screen reader has asked for the tree.
  bool IsAccessibilityActive() const;

  // --- Clipboard (UTF-8) ---

  static bool GetClipboardText(plUiString& out_sText);
  static bool SetClipboardText(plUiStringView sText);

  // --- Input translation, exposed for tests ---

  /// Logical pixels one wheel line scrolls.
  static constexpr float kWheelLinePixels = 40.0f;

  /// Maps a Win32 virtual-key code to a plUiKey. Unmapped codes give plUiKey::None.
  static plUiKey TranslateVirtualKey(std::uint32_t uiVirtualKey);

  /// The main Win32 virtual-key code that maps to key. Returns 0 for plUiKey::None and plUiKey::Count.
  static std::uint32_t GetVirtualKey(plUiKey key);

  /// Converts a wheel delta (120 per notch) to logical pixels. uiLinesPerNotch is the SPI_GETWHEELSCROLLLINES value;
  /// WHEEL_PAGESCROLL (0xFFFFFFFF) scrolls fPagePixels per notch.
  static float WheelDeltaToLogicalPixels(std::int32_t iWheelDelta, std::uint32_t uiLinesPerNotch, float fPagePixels);

  /// Feeds one UTF-16 unit from WM_CHAR. Returns true with out_uiCodePoint set when a printable code point is complete.
  /// A high surrogate is kept in ref_uiPendingHighSurrogate until its low surrogate arrives; control characters are dropped.
  static bool JoinUtf16(std::uint16_t& ref_uiPendingHighSurrogate, std::uint16_t uiUnit, std::uint32_t& out_uiCodePoint);

  /// How many clicks a button press continues: 1, 2 or 3. Within the double-click time and distance of the previous
  /// press of the same button the count grows, after three it starts over.
  static std::uint8_t NextClickCount(std::uint8_t uiPreviousCount, bool bSameButton, std::uint32_t uiMillisecondsSincePrevious, std::uint32_t uiDoubleClickMilliseconds, const plUiVec2& vDistancePixels, const plUiVec2& vMaxDistancePixels);

  /// Converts an IMM composition string (GCS_COMPSTR) to a plUiImeComposition. iCursor (GCS_CURSORPOS) and the
  /// attributes (GCS_COMPATTR, one per UTF-16 unit) index UTF-16 units; the clause marked ATTR_TARGET_CONVERTED or
  /// ATTR_TARGET_NOTCONVERTED becomes the target. Unpaired surrogates become U+FFFD and indices are clamped.
  static void ConvertImeComposition(plUiSpan<const std::uint16_t> text, std::int32_t iCursor, plUiSpan<const std::uint8_t> attributes, plUiImeComposition& out_composition);

private:
  void OnImeComposition(long long lParam);
  void ApplyTextInput();
  void SetImeComposition(const plUiImeComposition& composition);
  void OnButton(plUiMouseButton button, bool bDown, std::int32_t iX, std::int32_t iY);
  void ReleaseAllButtons();
  void UpdateModifiers();
  void UpdateDpiScale(std::uint32_t uiDpi);
  void ApplyMinSizeToWindow();
  void CallLiveRender();

  void* m_pHwnd = nullptr;
  void* m_pWakeEvent = nullptr;
  void* m_pBigIcon = nullptr;
  void* m_pSmallIcon = nullptr;

  plUiSizeU32 m_ClientSize = plUiSizeU32(0, 0);
  plUiSizeU32 m_MinSize = plUiSizeU32(640, 400);
  float m_fDpiScale = 1.0f;
  bool m_bRunning = false;
  bool m_bInSizeMove = false;
  bool m_bInLiveRender = false;
  bool m_bDockCaption = false;
  plUiVec2 m_vPointerScreen = plUiVec2::MakeZero();
  void RecordPointer(int x, int y);
  bool m_bTrackingMouseLeave = false;
  bool m_bAltAlone = false; ///< Alt is down and nothing else was pressed since
  plUiCursor m_CurrentCursor = plUiCursor::Arrow;
  plUiFunction<void()> m_OnLiveRender;
  plUiPlatformWin32Accessibility* m_pAccessibility = nullptr;

  // Click counting
  plUiMouseButton m_LastClickButton = plUiMouseButton::Count;
  std::uint32_t m_uiLastClickTime = 0;
  plUiVec2 m_vLastClickPos = plUiVec2::MakeZero();
  std::uint8_t m_uiLastClickCount = 0;

  std::uint16_t m_uiPendingHighSurrogate = 0;
  plUiWindowEvents m_Pending;

  plUiTextInputRequest m_TextInput;
  bool m_bTextInputApplied = false;

  friend long long __stdcall UiPlatformWin32WndProc(void* hWnd, unsigned int msg, unsigned long long wParam, long long lParam);
};
