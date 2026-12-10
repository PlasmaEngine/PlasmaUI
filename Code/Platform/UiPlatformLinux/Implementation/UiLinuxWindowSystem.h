// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiPlatformLinux/UiPlatformWindow.h>

/// What a display backend reports to the shared part of plUiPlatformLinuxWindow. Positions are physical pixels in the
/// client area, times are the display server's millisecond clock.
class plUiLinuxWindowSink
{
public:
  explicit plUiLinuxWindowSink(plUiPlatformLinuxWindow& ref_window)
    : m_Window(ref_window)
  {
  }

  void OnCloseRequested() { m_Window.m_bRunning = false; }
  void OnResized(plUiSizeU32 size) { m_Window.OnResized(size); }
  void OnPaintRequested() { m_Window.m_Pending.m_bPaintRequested = true; }
  void OnFocus(bool bFocused) { m_Window.OnFocus(bFocused); }
  void OnPointerMoved(const plUiVec2& vPhysicalPos) { m_Window.OnPointerMoved(vPhysicalPos); }
  void OnPointerLeft() { m_Window.OnPointerLeft(); }
  void OnButton(plUiMouseButton button, bool bDown, const plUiVec2& vPhysicalPos, std::uint32_t uiTimeMs) { m_Window.OnButton(button, bDown, vPhysicalPos, uiTimeMs); }

  /// Wheel steps: positive y scrolls up (away from the user), positive x scrolls right.
  void OnWheel(float fStepsX, float fStepsY) { m_Window.OnWheel(fStepsX, fStepsY); }

  void OnKey(std::uint32_t uiKeycode, bool bPressed) { m_Window.OnKey(uiKeycode, bPressed); }
  void OnScaleChanged(float fScale) { m_Window.OnScaleChanged(fScale); }
  void OnSystemThemeChanged() { m_Window.m_Pending.m_bSystemThemeChanged = true; }

  plUiLinuxKeyboard& GetKeyboard() { return *m_Window.m_pKeyboard; }

private:
  plUiPlatformLinuxWindow& m_Window;
};

/// One display system's window: X11 through XCB today, a native Wayland one later. plUiPlatformLinuxWindow owns the
/// input state, the keyboard layout state and the event wait; the backend turns its events into calls on the sink.
class plUiLinuxWindowSystem
{
public:
  virtual ~plUiLinuxWindowSystem() = default;

  /// Creates the window, hidden. physicalSize and physicalMinSize are already scaled.
  virtual plUiResult Create(const plUiWindowDesc& desc, plUiSizeU32 physicalSize, plUiSizeU32 physicalMinSize, plUiLinuxWindowSink* pSink) = 0;
  virtual void Destroy() = 0;

  /// The desktop's logical to physical scale, or 0 when the display system does not say.
  virtual float GetSystemScale() const = 0;

  /// The descriptor to wait on, and whether events were read from it already and wait in a queue.
  virtual int GetFileDescriptor() const = 0;
  virtual bool HasQueuedEvents() = 0;

  /// Sends buffered requests to the server. Called before every wait.
  virtual void Flush() = 0;

  /// Handles every event that has arrived, without blocking. Returns false when the connection to the server broke.
  virtual bool Dispatch() = 0;

  virtual void* GetNativeWindow() = 0;
  virtual plUiSizeU32 GetClientSize() const = 0;

  /// Where the client area's top left corner is on the screen, in physical pixels, for placing an input method's
  /// candidate window.
  virtual plUiVec2 GetClientScreenOrigin() const = 0;
  virtual bool IsFocused() const = 0;

  virtual void Show(bool bMaximized) = 0;
  virtual void SetTitle(plUiStringView sTitle) = 0;
  virtual void SetAttention(bool bWanted) = 0;

  /// Icon images in _NET_WM_ICON layout: width, height, then width * height ARGB pixels, repeated per size.
  virtual void SetIcon(const plUiArray<std::uint32_t>& icon) = 0;

  virtual void Maximize() = 0;
  virtual void Minimize() = 0;
  virtual void Restore() = 0;
  virtual bool IsMaximized() const = 0;
  virtual bool IsMinimized() const = 0;
  virtual bool GetPlacement(plUiWindowPlacement& out_placement) const = 0;
  virtual plUiResult SetPlacement(const plUiWindowPlacement& placement) = 0;
  virtual void SetCursor(plUiCursor cursor) = 0;

  virtual bool GetClipboardText(plUiString& out_sText) = 0;
  virtual bool SetClipboardText(plUiStringView sText) = 0;
};

/// The X11 backend. Returns nullptr when no X server can be reached.
std::unique_ptr<plUiLinuxWindowSystem> plUiCreateLinuxXcbWindowSystem();
