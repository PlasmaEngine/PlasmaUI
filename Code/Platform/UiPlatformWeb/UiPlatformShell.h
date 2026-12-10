// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiPlatformWeb/UiPlatformWebDLL.h>
#include <UiWidgets/UiHostTypes.h>
#include <UiWidgets/UiTheme.h>

/// \brief Dialogs and shell actions in the browser, with the same calls as the Windows host's plUiPlatformShell.
///
/// A page cannot show a file system dialog and wait for its answer, and the program's virtual file system is not the
/// user's disk, so the file and folder dialogs return false (as if cancelled) and log why. OpenUrl() opens a new tab.
/// OpenFolder() and RevealInExplorer() fail. ShowMessageBox() uses the browser's own modal window.alert() and
/// window.confirm(): Ok/Cancel and Yes/No map to confirm's two buttons, and Yes/No/Cancel has no Cancel.
///
/// pOwnerWindow is ignored.
class PLUI_PLATFORM_WEB_API plUiPlatformShell
{
public:
  /// Returns false: browsers offer no blocking file dialog.
  static bool OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths);

  /// Returns false: browsers offer no blocking file dialog.
  static bool SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Returns false: browsers offer no blocking folder dialog.
  static bool PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath);

  /// Whether the browser prefers light colours (prefers-color-scheme). The canvas reports a change as
  /// plUiWindowEvents::m_bSystemThemeChanged.
  static bool IsSystemLightTheme();

  /// High contrast (forced-colors or prefers-contrast: more), the forced colours themselves and prefers-reduced-motion.
  /// Pass the result to plUiTheme::ResolveForSystem(). The canvas reports a change as m_bSystemThemeChanged.
  static plUiDisplaySettings GetDisplaySettings();

  /// Opens the URL in a new tab. Fails when the browser blocks the pop-up.
  static plUiResult OpenUrl(plUiStringView sUrl);

  /// Fails: a page cannot open the user's folders.
  static plUiResult OpenFolder(plUiStringView sFolderPath);

  /// Fails: a page cannot open the user's folders.
  static plUiResult RevealInExplorer(plUiStringView sFilePath);

  /// Shows window.alert() or window.confirm() and returns the button the user chose.
  static plUiNativeMessageBoxResult ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText,
    plUiNativeMessageBoxButtons buttons = plUiNativeMessageBoxButtons::Ok, plUiNativeMessageBoxIcon icon = plUiNativeMessageBoxIcon::Info);
};
