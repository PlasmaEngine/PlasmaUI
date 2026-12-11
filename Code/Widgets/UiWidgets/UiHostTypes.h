// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTypes.h>
#include <UiWidgets/UiInput.h>

/// \file
/// Plain data shared by the window hosts (UiPlatformWin32, UiPlatformWeb) and the app shell. Nothing here touches a
/// platform: each host fills these types from its own events and APIs.

/// \brief Creation parameters for a window host. Sizes are in logical pixels (96 DPI units).
///
/// A browser host draws into a canvas the page lays out, so it uses only the title.
struct plUiWindowDesc
{
  plUiStringView m_sTitle = "Plasma UI";
  plUiSizeU32 m_Size = plUiSizeU32(1280, 800);
  plUiSizeU32 m_MinSize = plUiSizeU32(640, 400);
  bool m_bResizable = true;

  /// The window is created hidden when false. Show() makes it visible, which lets the owner apply a saved placement first.
  bool m_bVisible = true;
};

/// \brief A window's restored rectangle and maximised state, in physical desktop pixels, for saving and restoring.
struct plUiWindowPlacement
{
  std::int32_t m_iX = 0;
  std::int32_t m_iY = 0;
  std::int32_t m_iWidth = 0;
  std::int32_t m_iHeight = 0;
  bool m_bMaximized = false;
};

// The deprecated fields below would warn in the implicit constructors of every program that copies the struct.
PLUI_SUPPRESS_DEPRECATED_BEGIN

/// \brief Everything a window host collected since the last CollectEvents().
///
/// m_Input holds the held buttons, modifiers and mouse position as they are now, and the presses, releases, wheel,
/// key events and typed characters that happened since the last collection. Positions are in logical pixels.
struct plUiWindowEvents
{
  plUiInputState m_Input;

  bool m_bMouseMoved = false;

  /// The client area changed size. m_NewSize is in physical pixels.
  bool m_bResized = false;
  plUiSizeU32 m_NewSize = plUiSizeU32(0, 0);

  /// The window moved to a monitor with another scale, or the monitor scale changed. m_Input.m_fDpiScale is the new
  /// scale.
  bool m_bDpiChanged = false;

  PLUI_DEPRECATED("Use m_Input.m_fDpiScale.") float m_fDpiScale = 1.0f;

  /// The window gained or lost the keyboard focus. m_Input.m_bWindowFocused says which.
  bool m_bFocusChanged = false;

  /// The host asked for the client area to be painted again, for example after the window was restored.
  bool m_bPaintRequested = false;

  /// The system switched between light and dark app colours, or changed high contrast or reduced motion.
  /// plUiPlatformShell::IsSystemLightTheme() and GetDisplaySettings() give the new settings.
  bool m_bSystemThemeChanged = false;

  /// Whether anything happened that can change what the window shows.
  bool HasEvents() const
  {
    return m_Input.HasEvents() || m_bMouseMoved || m_bResized || m_bDpiChanged || m_bFocusChanged || m_bPaintRequested || m_bSystemThemeChanged;
  }
};

PLUI_SUPPRESS_DEPRECATED_END

/// \brief One entry of a file dialog's type list, such as {"Images", "*.png;*.jpg"}.
struct plUiFileFilter
{
  plUiStringView m_sName;
  plUiStringView m_sPattern;
};

/// \brief Options for the open, save and folder dialogs of a host's plUiPlatformShell.
struct plUiFileDialogDesc
{
  plUiStringView m_sTitle;
  plUiStringView m_sInitialFolder;
  plUiStringView m_sDefaultFileName;  ///< save dialog only
  plUiStringView m_sDefaultExtension; ///< save dialog only, without the dot
  plUiSpan<const plUiFileFilter> m_Filters;
  bool m_bMultiSelect = false; ///< open dialog only
};

/// \brief Buttons of the native message box. Named apart from plUiContext's own message box types, so both headers
/// can be included together.
enum class plUiNativeMessageBoxButtons : std::uint8_t
{
  Ok,
  OkCancel,
  YesNo,
  YesNoCancel,
};

enum class plUiNativeMessageBoxIcon : std::uint8_t
{
  None,
  Info,
  Warning,
  Error,
  Question,
};

enum class plUiNativeMessageBoxResult : std::uint8_t
{
  Ok,
  Cancel,
  Yes,
  No,
};
