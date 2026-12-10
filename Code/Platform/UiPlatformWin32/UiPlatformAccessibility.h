// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiPlatformWin32/UiPlatformWin32DLL.h>
#include <UiWidgets/UiAccessibility.h>

/// \brief Serves a plUiAccessTree to Windows screen readers (Narrator, NVDA, JAWS) through UI Automation.
///
/// The window answers WM_GETOBJECT with the bridge's root provider. The first time a client asks, the bridge calls the
/// activate callback, and the owner turns the context's tree on (plUiContext::SetAccessibilityEnabled()). From then on:
/// - clients read the last published frame from their own threads, under the tree's mutex;
/// - their actions (Invoke, Toggle, SetValue, Select, Expand, SetFocus, ...) become plUiAccessRequest entries in the
///   tree's queue, and the wake callback asks the owner for a frame, which carries them out;
/// - after each frame the owner calls RaiseEvents() on the UI thread, which turns the frame's events into UI
///   Automation events: structure changes, property changes, focus changes and notifications for announcements.
///
/// Node bounds are logical pixels in the client area; the bridge scales them by the window's DPI and moves them to
/// the screen.
class PLUI_PLATFORM_WIN32_API plUiPlatformWin32Accessibility
{
  PLUI_DISALLOW_COPY_AND_ASSIGN(plUiPlatformWin32Accessibility);

public:
  plUiPlatformWin32Accessibility();
  ~plUiPlatformWin32Accessibility();

  /// Serves pTree for the window pHwnd (an HWND; nullptr for tests, which then get no screen coordinates).
  void Attach(void* pHwnd, plUiAccessTree* pTree);

  /// Stops serving: every provider a client still holds reports its element as gone.
  void Detach();

  /// Called on the UI thread when a client first asks for the window's tree.
  void SetActivateCallback(plUiFunction<void()> callback);

  /// Called from the client's thread after an action was queued, so the owner draws a frame. It must be thread safe.
  void SetWakeCallback(plUiFunction<void()> callback);

  /// Whether a client has asked for the tree since Attach().
  bool IsActive() const { return m_bActive; }

  /// Answers WM_GETOBJECT. Returns true with out_iResult set when the message asked for the UI Automation root.
  bool HandleGetObject(std::uint64_t uiWParam, std::int64_t iLParam, std::int64_t& out_iResult);

  /// Raises the UI Automation events for the frame the tree last published. Call on the UI thread after each frame.
  void RaiseEvents();

  /// The provider of the node with id (plUiAccessTree::kRootId for the root) as an IRawElementProviderSimple* the
  /// caller releases, or nullptr while detached. For tests and tools.
  void* GetProvider(plUiId id);

  /// Shared with the providers, which can outlive the bridge. Internal.
  struct State;

private:
  State* m_pState = nullptr;
  plUiFunction<void()> m_OnActivate;
  std::uint64_t m_uiRaisedSerial = 0;
  bool m_bActive = false;
};
