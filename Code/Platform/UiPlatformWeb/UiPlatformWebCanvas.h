// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>
#include <UiPlatformWeb/UiPlatformWebDLL.h>
#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiInput.h>

/// \brief Browser host for a UI drawn into an HTML canvas: input from DOM events, devicePixelRatio as the DPI scale,
/// CSS cursors, the clipboard and frames scheduled with requestAnimationFrame.
///
/// It offers the same calls as plUiPlatformWin32Window, so plUiApp drives both the same way. What a browser page cannot
/// do is a no-op: the page owns the window's size, position and icon, and there is no blocking wait. Instead of
/// WaitForEvents() the owner sets a frame callback and asks for frames with RequestFrame(); every input event asks
/// for one on its own.
///
/// One canvas host can exist at a time: DOM events reach it through exported C functions.
///
/// Positions are in logical pixels, which are CSS pixels. Client sizes are in physical pixels: the canvas's CSS size
/// times devicePixelRatio. The backend sizes the canvas's backing store when it configures its surface.
///
/// Clipboard: copying writes through the async Clipboard API (navigator.clipboard.writeText) and keeps a copy in the
/// page. The browser only hands clipboard text to a page in a paste event, so Ctrl+V (Cmd+V) waits for that event,
/// stores its text and then delivers the key; GetClipboardText() returns the last text copied or pasted in the page.
class PLUI_PLATFORM_WEB_API plUiPlatformWebCanvas
{
public:
  plUiPlatformWebCanvas();
  ~plUiPlatformWebCanvas();

  plUiPlatformWebCanvas(const plUiPlatformWebCanvas&) = delete;
  plUiPlatformWebCanvas& operator=(const plUiPlatformWebCanvas&) = delete;

  /// The CSS selector of the canvas the host attaches to, unless Create() is given another.
  static constexpr const char* kDefaultCanvasSelector = "#canvas";

  /// Attaches to the canvas and sets the page title from desc. The canvas keeps the size the page gives it.
  plUiResult Create(const plUiWindowDesc& desc, plUiStringView sCanvasSelector = kDefaultCanvasSelector);
  void Destroy();

  // --- Event loop ---

  /// Events arrive through DOM callbacks, so there is nothing to dispatch. Returns false once RequestClose() was called.
  bool DispatchMessages();
  bool PumpEvents(plUiWindowEvents& out_events);

  /// Moves the events gathered since the last call into out_events and clears the per-collection parts.
  void CollectEvents(plUiWindowEvents& out_events);

  /// A browser program cannot block. Returns false at once; use RequestFrame() and the frame callback instead.
  bool WaitForEvents(plUiDuration timeout);

  /// Asks for a frame as soon as the browser draws the next one.
  void Wake() { RequestFrame(plUiDuration::zero()); }

  /// Called on the browser's animation frame after RequestFrame(). Several requests before it runs give one call.
  void SetFrameCallback(plUiFunction<void()> callback) { m_OnFrame = callback; }

  /// Asks for the frame callback on the first animation frame after delay (zero: the next one).
  void RequestFrame(plUiDuration delay);

  /// Called when the canvas changes size, so the owner can draw at the new size without waiting for a frame.
  void SetLiveRenderCallback(plUiFunction<void()> callback) { m_OnLiveRender = callback; }
  bool IsInSizeMove() const { return false; }

  // --- Window state ---

  /// A page cannot close its tab. The host stops reporting itself open and the owner's loop ends.
  void RequestClose();
  bool IsOpen() const { return m_bCreated && m_bRunning; }

  /// The canvas selector as a C string, which plUiBackendWebGPU::CreateSwapChain() takes as the native handle.
  void* GetNativeHandle() const { return m_bCreated ? const_cast<char*>(m_sSelector.c_str()) : nullptr; }

  /// Canvas size in physical pixels.
  plUiSizeU32 GetClientSize() const { return m_ClientSize; }

  /// devicePixelRatio of the page.
  float GetDpiScale() const { return m_fDpiScale; }

  void Show(bool bMaximized = false);
  void SetTitle(plUiStringView sTitle);

  /// The page's favicon is set in its HTML. These fail.
  plUiResult SetIconFromFile(plUiStringView sIcoPath);
  plUiResult SetIconFromResource(std::uint32_t uiResourceId);

  /// The browser owns the window: these do nothing.
  void Maximize() {}
  void Minimize() {}
  void Restore() {}
  bool IsMaximized() const { return false; }

  /// Whether the page is hidden (another tab, a minimised browser).
  bool IsMinimized() const;

  /// The browser owns the window's placement: GetPlacement() returns false and SetPlacement() fails.
  bool GetPlacement(plUiWindowPlacement& out_placement) const;
  plUiResult SetPlacement(const plUiWindowPlacement& placement);

  /// Sets the canvas's CSS cursor.
  void SetCursor(plUiCursor cursor);

  /// Applies plUiContext::GetTextInputRequest() after a frame. While a text field that accepts composed text has the
  /// focus, the keyboard focus moves to a hidden text area placed at its caret, so the browser's IME composes there
  /// and shows its candidate window next to the caret; composition events arrive as plUiInputState::m_Ime. Otherwise
  /// the canvas keeps the focus. Does nothing while the request stays the same.
  void SetTextInput(const plUiTextInputRequest& request);

  /// A page has no taskbar button to flash: these do nothing.
  void RequestAttention() {}
  void CancelAttention() {}

  // --- Screen readers ---

  /// Serves pTree to screen readers through a mirror of transparent elements laid over the canvas, one per node at
  /// the node's bounds, with ARIA roles and states; text fields are real input elements. The node with the focus holds
  /// the DOM focus, so the screen reader follows it, and keys typed into the mirror reach the UI as they would on the
  /// canvas. Clicks, focus moves and edits a screen reader makes on mirror elements come back as accessibility
  /// requests.
  ///
  /// A page cannot tell whether a screen reader runs, so the mirror starts as one hidden "Turn on screen reader
  /// support" button that screen readers find first; activating it calls onActivate, which turns the tree on. A page
  /// that wants the mirror from the start sets Module.plUiAccessibility = true. onWake is called when a request was
  /// queued.
  void EnableAccessibility(plUiAccessTree* pTree, plUiFunction<void()> onActivate, plUiFunction<void()> onWake);

  /// Sends the published frame to the mirror if it changed. Call after each frame.
  void RaiseAccessEvents();

  bool IsAccessibilityActive() const { return m_bAccessActive; }

  // --- Clipboard (UTF-8) ---

  static bool GetClipboardText(plUiString& out_sText);
  static bool SetClipboardText(plUiStringView sText);

  /// Tells the page that the program cannot run, so it shows sMessage in place of the canvas. The HTML shell sets
  /// Module.plUiOnFatalError; without it the message goes to the console.
  static void ReportFatalError(plUiStringView sMessage);

  // --- Input translation, exposed for tests ---

  /// Logical pixels one wheel line scrolls, as on Windows. Pixel-mode wheel deltas are used as they are.
  static constexpr float kWheelLinePixels = 40.0f;

  /// Maps a DOM KeyboardEvent to a plUiKey: letters and digits by sKey (the layout's character, as Windows' virtual
  /// keys do), everything else by sCode (the physical key). Unmapped keys give plUiKey::None.
  static plUiKey TranslateKey(plUiStringView sKey, plUiStringView sCode);

  /// Converts a DOM WheelEvent delta to logical pixels. iDeltaMode is 0 for pixels, 1 for lines, 2 for pages.
  static float WheelDeltaToLogicalPixels(double fDelta, std::int32_t iDeltaMode, float fPagePixels);

  /// The click count of a press from MouseEvent.detail: 1, 2 or 3, and after three it starts over.
  static std::uint8_t ClickCountFromDetail(std::int32_t iDetail);

  // --- Called by the DOM event handlers (UiPlatformWeb.lib.js) ---

  void OnMouseMove(float fX, float fY);
  void OnMouseButton(plUiMouseButton button, bool bDown, std::int32_t iClicks, float fX, float fY, std::uint32_t uiModifiers);
  void OnMouseLeave();
  void OnWheel(double fDeltaX, double fDeltaY, std::int32_t iDeltaMode);
  void OnKey(plUiStringView sKey, plUiStringView sCode, bool bDown, bool bRepeat, std::uint32_t uiModifiers);
  void OnChar(std::uint32_t uiCodePoint);
  void OnComposition(plUiStringView sText, std::uint32_t uiCaret);
  void OnFocus(bool bFocused);
  void OnResize(double fCssWidth, double fCssHeight, double fDevicePixelRatio);
  void OnPaste(plUiStringView sText);
  void OnSystemThemeChanged();
  void OnFrame();
  void OnAccessActivate();
  void OnAccessRequest(const plUiAccessRequest& request);

  static plUiPlatformWebCanvas* GetInstance() { return s_pInstance; }

private:
  void SetModifiers(std::uint32_t uiModifiers);
  void ReleaseAllButtons();

  static plUiPlatformWebCanvas* s_pInstance;

  plUiString m_sSelector;
  bool m_bCreated = false;
  bool m_bRunning = false;
  plUiSizeU32 m_ClientSize = plUiSizeU32(0, 0);
  float m_fDpiScale = 1.0f;
  bool m_bAltAlone = false; ///< Alt is down and nothing else was pressed since
  plUiCursor m_CurrentCursor = plUiCursor::Count;
  plUiFunction<void()> m_OnFrame;
  plUiFunction<void()> m_OnLiveRender;
  plUiWindowEvents m_Pending;
  plUiTextInputRequest m_TextInput;
  bool m_bTextInputApplied = false;

  plUiAccessTree* m_pAccessTree = nullptr;
  plUiFunction<void()> m_OnAccessActivate;
  plUiFunction<void()> m_OnAccessWake;
  bool m_bAccessActive = false;
  std::uint64_t m_uiAccessSerial = 0;
  plUiString m_sAccessJson;
};
