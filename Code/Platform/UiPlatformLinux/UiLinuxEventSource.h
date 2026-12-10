// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiPlatformLinux/UiPlatformLinuxDLL.h>

struct plUiWindowEvents;

/// \brief Something besides the display connection that the Linux window host's event wait watches, such as a D-Bus
/// connection to the desktop portal, an input method or the accessibility bus.
///
/// Registered sources are process wide. Every window's WaitForEvents() returns when one of their descriptors becomes
/// readable, and DispatchMessages() calls Dispatch() on each source with the window's pending events, so a source can
/// report what it saw (for example m_bSystemThemeChanged). Register and unregister on the thread that runs the windows.
class PLUI_PLATFORM_LINUX_API plUiLinuxEventSource
{
public:
  virtual ~plUiLinuxEventSource() = default;

  /// The file descriptor to wait on, or -1 while there is nothing to wait for.
  virtual int GetFileDescriptor() const = 0;

  /// Whether the source holds events that were read already and wait for Dispatch(), so no wait may block.
  virtual bool HasPendingEvents() const { return false; }

  /// Reads and handles what arrived. Called once per DispatchMessages() of every window, even when nothing arrived.
  virtual void Dispatch(plUiWindowEvents& ref_events) = 0;

  static void Register(plUiLinuxEventSource* pSource);
  static void Unregister(plUiLinuxEventSource* pSource);
};
