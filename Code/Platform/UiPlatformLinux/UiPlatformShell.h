// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiPlatformLinux/UiPlatformLinuxDLL.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiTheme.h>

/// \brief Linux desktop dialogs and shell actions, with the same calls as the Windows host's plUiPlatformShell.
///
/// File and folder dialogs, and the light or dark setting, go through the XDG desktop portal on the D-Bus session bus
/// (org.freedesktop.portal.FileChooser and .Settings), which every current desktop provides and which shows the
/// desktop's own dialog. libdbus is loaded at run time. Without a portal the dialogs fall back to zenity or kdialog
/// when installed. Message boxes use zenity or kdialog. URLs and folders open with xdg-open, and RevealInExplorer()
/// asks the file manager over org.freedesktop.FileManager1.
///
/// pOwnerWindow is the window the dialog belongs to (plUiPlatformLinuxWindow::GetNativeHandle()), or nullptr. Dialogs
/// block until the user answers, as on Windows. Paths are UTF-8 with forward slashes.
class PLUI_PLATFORM_LINUX_API plUiPlatformShell
{
public:
  /// Shows the open-file dialog. Returns false when the user cancelled or no dialog is available.
  static bool OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths);

  /// Shows the save-file dialog. Returns false when the user cancelled or no dialog is available. A name without an
  /// extension gets desc.m_sDefaultExtension.
  static bool SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Shows the folder picker. Returns false when the user cancelled or no dialog is available.
  static bool PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Opens a URL with the default browser or handler (xdg-open).
  static plUiResult OpenUrl(plUiStringView sUrl);

  /// Opens a folder in the file manager (xdg-open).
  static plUiResult OpenFolder(plUiStringView sFolderPath);

  /// Shows the file selected in the file manager, or opens its folder when the file manager cannot select it.
  static plUiResult RevealInExplorer(plUiStringView sFilePath);

  /// Whether the desktop prefers light colours: the portal's org.freedesktop.appearance color-scheme setting. True
  /// when the desktop states no preference or cannot be asked. After the first call, plUiWindowEvents::
  /// m_bSystemThemeChanged reports when the setting changes.
  static bool IsSystemLightTheme();

  /// Higher contrast and reduced motion from the desktop's settings portal (GNOME and KDE). Pass the result to
  /// plUiTheme::ResolveForSystem(). plUiWindowEvents::m_bSystemThemeChanged reports when either changes.
  static plUiDisplaySettings GetDisplaySettings();

  /// Shows a message box (zenity or kdialog) and returns the button the user chose. Without either, logs the message
  /// and returns Ok for an Ok box and the cancelling answer otherwise.
  static plUiNativeMessageBoxResult ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText,
    plUiNativeMessageBoxButtons buttons = plUiNativeMessageBoxButtons::Ok, plUiNativeMessageBoxIcon icon = plUiNativeMessageBoxIcon::Info);

  // --- Helpers, exposed for tests ---

  /// A file:// URI for an absolute path, with the bytes that need it percent-encoded.
  static plUiString PathToFileUri(plUiStringView sPath);

  /// The path of a file:// URI, or an empty string for other URIs.
  static plUiString FileUriToPath(plUiStringView sUri);
};
