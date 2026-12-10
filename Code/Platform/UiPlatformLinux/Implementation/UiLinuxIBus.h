// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiPlatformLinux/UiLinuxEventSource.h>
#include <UiPlatformLinux/UiPlatformWindow.h>

struct DBusConnection;
struct DBusMessage;

/// \brief The input method client the Linux window host uses by default: it talks to IBus, or to Fcitx 5, through the
/// org.freedesktop.portal.IBus service on the session bus, which both provide (inside a sandbox and out).
///
/// The connection is made the first time a text field that takes composed text has the focus, so programs without
/// one never touch the bus. Keys go to the input method daemon while it composes, and its preedit and committed text
/// come back through the window's SetImeComposition() and CommitText(). Without the service, or with the environment
/// variable PLUI_IME=off, every key passes straight through.
class PLUI_PLATFORM_LINUX_API plUiLinuxIBusInputMethod final : public plUiLinuxInputMethod, public plUiLinuxEventSource
{
public:
  /// What the client needs from its window besides SetImeComposition() and CommitText().
  struct Host
  {
    /// The X11 core modifier state (Shift 1, Lock 2, Control 4, Mod1 8, ...).
    plUiFunction<std::uint32_t()> m_GetModifierMask;

    /// The client area's top left corner on the screen in physical pixels.
    plUiFunction<plUiVec2()> m_GetScreenOrigin;
  };

  /// szService is the bus name of the portal; tests give the name of a stand-in.
  plUiLinuxIBusInputMethod(plUiPlatformLinuxWindow& ref_window, Host host, const char* szService = "org.freedesktop.portal.IBus");
  ~plUiLinuxIBusInputMethod() override;

  plUiLinuxIBusInputMethod(const plUiLinuxIBusInputMethod&) = delete;
  plUiLinuxIBusInputMethod& operator=(const plUiLinuxIBusInputMethod&) = delete;

  // plUiLinuxInputMethod
  bool FilterKey(std::uint32_t uiKeycode, std::uint32_t uiKeysym, bool bPressed) override;
  void SetTextInputActive(bool bActive) override;
  void SetCaretRect(const plUiRect& caretRect) override;
  void SetWindowFocused(bool bFocused) override;

  // plUiLinuxEventSource
  int GetFileDescriptor() const override;
  bool HasPendingEvents() const override;
  void Dispatch(plUiWindowEvents& ref_events) override;

  /// Whether an input context was created. False before the first text field took the focus, and when the service
  /// is not there.
  bool IsConnected() const { return !m_sContextPath.empty(); }

private:
  bool Connect();
  void Disconnect();
  void UpdateFocus();
  void SendCursorLocation();
  DBusMessage* NewContextCall(const char* szMethod) const;
  void ReadMessages();
  void HandleMessage(DBusMessage* pMessage);

  plUiPlatformLinuxWindow& m_Window;
  Host m_Host;
  plUiString m_sService;

  DBusConnection* m_pBus = nullptr;
  plUiString m_sContextPath;
  bool m_bConnectFailed = false;
  bool m_bRegistered = false;

  bool m_bWindowFocused = false;
  bool m_bTextInputActive = false;
  bool m_bFocusedIn = false;
  plUiRect m_Caret = plUiRect(0, 0, 0, 0);

  plUiImeComposition m_Preedit;
  bool m_bPreeditVisible = false;
};
