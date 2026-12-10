// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiPlatformWin32/UiPlatformWin32DLL.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiTheme.h>

/// \brief Native Windows dialogs and shell actions.
///
/// pOwnerWindow is the HWND the dialog is modal to (plUiPlatformWin32Window::GetNativeHandle()), or nullptr. Paths are
/// UTF-8 with forward slashes. The dialogs initialise COM on the calling thread for their duration.
class PLUI_PLATFORM_WIN32_API plUiPlatformShell
{
public:
  /// Shows the open-file dialog. Returns false when the user cancelled.
  static bool OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths);

  /// Shows the save-file dialog. Returns false when the user cancelled.
  static bool SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Shows the folder picker. Returns false when the user cancelled.
  static bool PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Opens a URL with the default browser or handler.
  static plUiResult OpenUrl(plUiStringView sUrl);

  /// Opens a folder in Explorer.
  static plUiResult OpenFolder(plUiStringView sFolderPath);

  /// Opens the folder that contains sFilePath in Explorer with the file selected.
  static plUiResult RevealInExplorer(plUiStringView sFilePath);

  /// Whether Windows is set to light colours for apps (Settings, Personalisation, Colours: "Choose your app mode").
  /// Apps that offer "Match the system" resolve their theme from it. True when the setting cannot be read, as Windows
  /// itself then uses light colours. plUiWindowEvents::m_bSystemThemeChanged reports when the setting changes.
  static bool IsSystemLightTheme();

  /// High contrast (with its system colours) and "Animation effects" from Settings, Accessibility. Pass the result to
  /// plUiTheme::ResolveForSystem(). plUiWindowEvents::m_bSystemThemeChanged reports when either changes.
  static plUiDisplaySettings GetDisplaySettings();

  /// Shows a native message box and returns the button the user chose.
  static plUiNativeMessageBoxResult ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText,
    plUiNativeMessageBoxButtons buttons = plUiNativeMessageBoxButtons::Ok, plUiNativeMessageBoxIcon icon = plUiNativeMessageBoxIcon::Info);
};
