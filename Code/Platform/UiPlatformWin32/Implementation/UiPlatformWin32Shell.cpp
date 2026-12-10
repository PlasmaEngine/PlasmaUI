// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiWindows.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiPlatformWin32/UiPlatformShell.h>

#include <ShlObj.h>
#include <shellapi.h>
#include <shobjidl.h>


namespace
{
  /// Initialises COM (single-threaded apartment) for a scope and balances it on exit.
  struct ComScope
  {
    ComScope()
    {
      const HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
      m_bUninitialize = SUCCEEDED(hr);
    }

    ~ComScope()
    {
      if (m_bUninitialize)
        ::CoUninitialize();
    }

    bool m_bUninitialize = false;
  };

  template <typename T>
  void SafeRelease(T*& ref_pObject)
  {
    if (ref_pObject != nullptr)
    {
      ref_pObject->Release();
      ref_pObject = nullptr;
    }
  }

  std::wstring ToNativePath(plUiStringView sPath)
  {
    plUiString sNative(sPath);
    plUiPath::MakeClean(sNative);
    plUiString8::ReplaceAll(sNative, "/", "\\");
    return plUiUtf8::ToWide(sNative);
  }

  plUiString FromNativePath(const wchar_t* szPath)
  {
    plUiString sPath(plUiUtf8::FromWide(szPath));
    plUiPath::MakeClean(sPath);
    return sPath;
  }

  bool GetItemPath(IShellItem* pItem, plUiString& out_sPath)
  {
    PWSTR szPath = nullptr;
    if (FAILED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &szPath)) || szPath == nullptr)
      return false;

    out_sPath = FromNativePath(szPath);
    ::CoTaskMemFree(szPath);
    return true;
  }

  /// Applies the title, start folder, file name and type filters shared by every dialog kind.
  void ConfigureDialog(IFileDialog* pDialog, const plUiFileDialogDesc& desc, bool bUseFilters)
  {
    if (!desc.m_sTitle.empty())
      pDialog->SetTitle(plUiUtf8::ToWide(desc.m_sTitle).c_str());

    if (!desc.m_sInitialFolder.empty())
    {
      IShellItem* pFolder = nullptr;
      if (SUCCEEDED(::SHCreateItemFromParsingName(ToNativePath(desc.m_sInitialFolder).c_str(), nullptr, IID_PPV_ARGS(&pFolder))))
      {
        pDialog->SetFolder(pFolder);
        pFolder->Release();
      }
    }

    if (!desc.m_sDefaultFileName.empty())
      pDialog->SetFileName(plUiUtf8::ToWide(desc.m_sDefaultFileName).c_str());

    if (!desc.m_sDefaultExtension.empty())
      pDialog->SetDefaultExtension(plUiUtf8::ToWide(desc.m_sDefaultExtension).c_str());

    if (bUseFilters && !desc.m_Filters.empty())
    {
      // COMDLG_FILTERSPEC points into the wide strings, so they stay alive until SetFileTypes has copied them.
      plUiArray<std::wstring> names;
      plUiArray<std::wstring> patterns;
      plUiArray<COMDLG_FILTERSPEC> specs;
      names.reserve(desc.m_Filters.size());
      patterns.reserve(desc.m_Filters.size());

      for (const plUiFileFilter& filter : desc.m_Filters)
      {
        names.push_back(plUiUtf8::ToWide(filter.m_sName));
        patterns.push_back(plUiUtf8::ToWide(filter.m_sPattern));
      }

      for (std::uint32_t i = 0; i < names.size(); ++i)
        specs.push_back({names[i].c_str(), patterns[i].c_str()});

      pDialog->SetFileTypes(specs.size(), specs.data());
      pDialog->SetFileTypeIndex(1);
    }
  }

  plUiResult ShellOpen(const wchar_t* szTarget)
  {
    // ShellExecuteW returns a value above 32 on success.
    const INT_PTR iResult = reinterpret_cast<INT_PTR>(::ShellExecuteW(nullptr, L"open", szTarget, nullptr, nullptr, SW_SHOWNORMAL));
    return iResult > 32 ? PLUI_SUCCESS : PLUI_FAILURE;
  }
} // namespace

bool plUiPlatformShell::OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths)
{
  out_paths.clear();
  ComScope com;

  IFileOpenDialog* pDialog = nullptr;
  if (FAILED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
    return false;

  FILEOPENDIALOGOPTIONS options = 0;
  pDialog->GetOptions(&options);
  options |= FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST;
  if (desc.m_bMultiSelect)
    options |= FOS_ALLOWMULTISELECT;
  pDialog->SetOptions(options);

  ConfigureDialog(pDialog, desc, true);

  if (SUCCEEDED(pDialog->Show(static_cast<HWND>(pOwnerWindow))))
  {
    IShellItemArray* pItems = nullptr;
    if (SUCCEEDED(pDialog->GetResults(&pItems)))
    {
      DWORD uiCount = 0;
      pItems->GetCount(&uiCount);
      for (DWORD i = 0; i < uiCount; ++i)
      {
        IShellItem* pItem = nullptr;
        if (SUCCEEDED(pItems->GetItemAt(i, &pItem)))
        {
          plUiString sPath;
          if (GetItemPath(pItem, sPath))
            out_paths.push_back(sPath);
          pItem->Release();
        }
      }
      pItems->Release();
    }
  }

  SafeRelease(pDialog);
  return !out_paths.empty();
}

bool plUiPlatformShell::SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  out_sPath.clear();
  ComScope com;

  IFileSaveDialog* pDialog = nullptr;
  if (FAILED(::CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
    return false;

  FILEOPENDIALOGOPTIONS options = 0;
  pDialog->GetOptions(&options);
  pDialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST);

  ConfigureDialog(pDialog, desc, true);

  bool bResult = false;
  if (SUCCEEDED(pDialog->Show(static_cast<HWND>(pOwnerWindow))))
  {
    IShellItem* pItem = nullptr;
    if (SUCCEEDED(pDialog->GetResult(&pItem)))
    {
      bResult = GetItemPath(pItem, out_sPath);
      pItem->Release();
    }
  }

  SafeRelease(pDialog);
  return bResult;
}

bool plUiPlatformShell::PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  out_sPath.clear();
  ComScope com;

  IFileOpenDialog* pDialog = nullptr;
  if (FAILED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
    return false;

  FILEOPENDIALOGOPTIONS options = 0;
  pDialog->GetOptions(&options);
  pDialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);

  ConfigureDialog(pDialog, desc, false);

  bool bResult = false;
  if (SUCCEEDED(pDialog->Show(static_cast<HWND>(pOwnerWindow))))
  {
    IShellItem* pItem = nullptr;
    if (SUCCEEDED(pDialog->GetResult(&pItem)))
    {
      bResult = GetItemPath(pItem, out_sPath);
      pItem->Release();
    }
  }

  SafeRelease(pDialog);
  return bResult;
}

plUiResult plUiPlatformShell::OpenUrl(plUiStringView sUrl)
{
  if (sUrl.empty())
    return PLUI_FAILURE;

  ComScope com;
  return ShellOpen(plUiUtf8::ToWide(sUrl).c_str());
}

plUiResult plUiPlatformShell::OpenFolder(plUiStringView sFolderPath)
{
  if (sFolderPath.empty())
    return PLUI_FAILURE;

  ComScope com;
  return ShellOpen(ToNativePath(sFolderPath).c_str());
}

plUiResult plUiPlatformShell::RevealInExplorer(plUiStringView sFilePath)
{
  if (sFilePath.empty())
    return PLUI_FAILURE;

  ComScope com;

  PIDLIST_ABSOLUTE pItem = ::ILCreateFromPathW(ToNativePath(sFilePath).c_str());
  if (pItem == nullptr)
    return PLUI_FAILURE;

  const HRESULT hr = ::SHOpenFolderAndSelectItems(pItem, 0, nullptr, 0);
  ::ILFree(pItem);
  return SUCCEEDED(hr) ? PLUI_SUCCESS : PLUI_FAILURE;
}

bool plUiPlatformShell::IsSystemLightTheme()
{
  DWORD uiValue = 1;
  DWORD uiSize = sizeof(uiValue);
  const LSTATUS status = ::RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
    RRF_RT_REG_DWORD, nullptr, &uiValue, &uiSize);
  return status != ERROR_SUCCESS || uiValue != 0;
}

plUiDisplaySettings plUiPlatformShell::GetDisplaySettings()
{
  plUiDisplaySettings s;

  HIGHCONTRASTW hc = {};
  hc.cbSize = sizeof(hc);
  if (::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0))
    s.m_bHighContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;

  // "Animation effects" in Settings, Accessibility, Visual effects.
  BOOL bAnimations = TRUE;
  if (::SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &bAnimations, 0))
    s.m_bReducedMotion = !bAnimations;

  if (s.m_bHighContrast)
  {
    auto sysColor = [](int iIndex)
    {
      const COLORREF c = ::GetSysColor(iIndex);
      return plUiColor8(GetRValue(c), GetGValue(c), GetBValue(c), 255);
    };
    s.m_bHasSystemColors = true;
    s.m_Colors.m_Window = sysColor(COLOR_WINDOW);
    s.m_Colors.m_WindowText = sysColor(COLOR_WINDOWTEXT);
    s.m_Colors.m_Highlight = sysColor(COLOR_HIGHLIGHT);
    s.m_Colors.m_HighlightText = sysColor(COLOR_HIGHLIGHTTEXT);
    s.m_Colors.m_GrayText = sysColor(COLOR_GRAYTEXT);
    s.m_Colors.m_Hotlight = sysColor(COLOR_HOTLIGHT);
    s.m_Colors.m_ButtonFace = sysColor(COLOR_BTNFACE);
    s.m_Colors.m_ButtonText = sysColor(COLOR_BTNTEXT);
  }
  return s;
}

plUiNativeMessageBoxResult plUiPlatformShell::ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText, plUiNativeMessageBoxButtons buttons, plUiNativeMessageBoxIcon icon)
{
  UINT uiType = 0;
  switch (buttons)
  {
    case plUiNativeMessageBoxButtons::OkCancel: uiType |= MB_OKCANCEL; break;
    case plUiNativeMessageBoxButtons::YesNo: uiType |= MB_YESNO; break;
    case plUiNativeMessageBoxButtons::YesNoCancel: uiType |= MB_YESNOCANCEL; break;
    default: uiType |= MB_OK; break;
  }

  switch (icon)
  {
    case plUiNativeMessageBoxIcon::Info: uiType |= MB_ICONINFORMATION; break;
    case plUiNativeMessageBoxIcon::Warning: uiType |= MB_ICONWARNING; break;
    case plUiNativeMessageBoxIcon::Error: uiType |= MB_ICONERROR; break;
    case plUiNativeMessageBoxIcon::Question: uiType |= MB_ICONQUESTION; break;
    default: break;
  }

  const int iResult = ::MessageBoxW(static_cast<HWND>(pOwnerWindow), plUiUtf8::ToWide(sText).c_str(), plUiUtf8::ToWide(sTitle).c_str(), uiType);
  switch (iResult)
  {
    case IDOK: return plUiNativeMessageBoxResult::Ok;
    case IDYES: return plUiNativeMessageBoxResult::Yes;
    case IDNO: return plUiNativeMessageBoxResult::No;
    default: return plUiNativeMessageBoxResult::Cancel;
  }
}
