// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiPlatformWeb/UiPlatformShell.h>

#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>

// UiPlatformWeb.lib.js
extern "C"
{
  int plUiWeb_OpenUrl(const char* szUrl);
  void plUiWeb_Alert(const char* szText);
  int plUiWeb_Confirm(const char* szText);
  int plUiWeb_IsSystemLight();
  int plUiWeb_GetDisplaySettings();
  int plUiWeb_GetSystemColor(const char* szName);
}

namespace
{
  void LogNoFileDialog(plUiStringView sKind, const plUiFileDialogDesc& desc)
  {
    plUiLog::Info("plUiPlatformShell: The browser has no {} dialog a program can wait for ('{}' was not shown).", sKind, desc.m_sTitle);
  }
} // namespace

bool plUiPlatformShell::OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths)
{
  PLUI_IGNORE_UNUSED(pOwnerWindow);
  out_paths.clear();
  LogNoFileDialog("open-file", desc);
  return false;
}

bool plUiPlatformShell::SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  PLUI_IGNORE_UNUSED(pOwnerWindow);
  out_sPath.clear();
  LogNoFileDialog("save-file", desc);
  return false;
}

bool plUiPlatformShell::PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  PLUI_IGNORE_UNUSED(pOwnerWindow);
  out_sPath.clear();
  LogNoFileDialog("folder", desc);
  return false;
}

bool plUiPlatformShell::IsSystemLightTheme()
{
  return plUiWeb_IsSystemLight() != 0;
}

plUiDisplaySettings plUiPlatformShell::GetDisplaySettings()
{
  // Bits from UiPlatformWeb.lib.js: 1 high contrast, 2 reduced motion, 4 forced colours.
  const int iBits = plUiWeb_GetDisplaySettings();

  plUiDisplaySettings s;
  s.m_bHighContrast = (iBits & 1) != 0;
  s.m_bReducedMotion = (iBits & 2) != 0;

  if ((iBits & 4) != 0)
  {
    bool bAll = true;
    auto sysColor = [&](const char* szName, plUiColor8& out_color)
    {
      const int iRgb = plUiWeb_GetSystemColor(szName);
      if (iRgb < 0)
      {
        bAll = false;
        return;
      }
      out_color = plUiColor8(static_cast<std::uint8_t>(iRgb >> 16), static_cast<std::uint8_t>(iRgb >> 8), static_cast<std::uint8_t>(iRgb), 255);
    };
    plUiSystemColors c;
    sysColor("Canvas", c.m_Window);
    sysColor("CanvasText", c.m_WindowText);
    sysColor("Highlight", c.m_Highlight);
    sysColor("HighlightText", c.m_HighlightText);
    sysColor("GrayText", c.m_GrayText);
    sysColor("LinkText", c.m_Hotlight);
    sysColor("ButtonFace", c.m_ButtonFace);
    sysColor("ButtonText", c.m_ButtonText);
    if (bAll)
    {
      s.m_bHasSystemColors = true;
      s.m_Colors = c;
    }
  }
  return s;
}

plUiResult plUiPlatformShell::OpenUrl(plUiStringView sUrl)
{
  return plUiWeb_OpenUrl(plUiString(sUrl).c_str()) != 0 ? PLUI_SUCCESS : PLUI_FAILURE;
}

plUiResult plUiPlatformShell::OpenFolder(plUiStringView sFolderPath)
{
  PLUI_IGNORE_UNUSED(sFolderPath);
  return PLUI_FAILURE;
}

plUiResult plUiPlatformShell::RevealInExplorer(plUiStringView sFilePath)
{
  PLUI_IGNORE_UNUSED(sFilePath);
  return PLUI_FAILURE;
}

plUiNativeMessageBoxResult plUiPlatformShell::ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText, plUiNativeMessageBoxButtons buttons, plUiNativeMessageBoxIcon icon)
{
  PLUI_IGNORE_UNUSED(pOwnerWindow);
  PLUI_IGNORE_UNUSED(icon);

  // Browser dialogs have no title bar of their own, so the title leads the text.
  plUiString sMessage;
  if (!sTitle.empty())
    sMessage.append(sTitle).append("\n\n");
  sMessage.append(sText);

  switch (buttons)
  {
    case plUiNativeMessageBoxButtons::Ok:
      plUiWeb_Alert(sMessage.c_str());
      return plUiNativeMessageBoxResult::Ok;

    case plUiNativeMessageBoxButtons::OkCancel:
      return plUiWeb_Confirm(sMessage.c_str()) != 0 ? plUiNativeMessageBoxResult::Ok : plUiNativeMessageBoxResult::Cancel;

    case plUiNativeMessageBoxButtons::YesNo:
    case plUiNativeMessageBoxButtons::YesNoCancel:
      return plUiWeb_Confirm(sMessage.c_str()) != 0 ? plUiNativeMessageBoxResult::Yes : plUiNativeMessageBoxResult::No;
  }

  return plUiNativeMessageBoxResult::Cancel;
}
