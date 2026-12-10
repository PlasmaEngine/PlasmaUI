// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiFile.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>

#include <cstdio>
#include <cstdlib>

#if PLUI_PLATFORM_WINDOWS
#  include <UiBase/UiWindows.h>
#  include <shlobj.h>
#  include <chrono>
#  include <thread>
#elif PLUI_PLATFORM_LINUX
#  include <pwd.h>
#  include <unistd.h>
#endif

std::filesystem::path plUiFile::ToPath(plUiStringView sPath)
{
#if PLUI_PLATFORM_WINDOWS
  return std::filesystem::path(plUiUtf8::ToWide(sPath));
#else
  return std::filesystem::path(std::string(sPath));
#endif
}

plUiString plUiFile::FromPath(const std::filesystem::path& path)
{
#if PLUI_PLATFORM_WINDOWS
  return plUiUtf8::FromWide(path.generic_wstring());
#else
  return plUiString(path.generic_string());
#endif
}

bool plUiFile::ExistsFile(plUiStringView sPath)
{
  std::error_code error;
  return std::filesystem::is_regular_file(ToPath(sPath), error);
}

bool plUiFile::ExistsDirectory(plUiStringView sPath)
{
  std::error_code error;
  return std::filesystem::is_directory(ToPath(sPath), error);
}

namespace
{
  std::FILE* OpenFile(plUiStringView sPath, bool bWrite)
  {
#if PLUI_PLATFORM_WINDOWS
    return _wfopen(plUiUtf8::ToWide(sPath).c_str(), bWrite ? L"wb" : L"rb");
#else
    return std::fopen(plUiString(sPath).c_str(), bWrite ? "wb" : "rb");
#endif
  }

  template <typename Container>
  plUiResult ReadAll(plUiStringView sPath, Container& out_data)
  {
    out_data.clear();
    std::FILE* pFile = OpenFile(sPath, false);
    if (pFile == nullptr)
      return PLUI_FAILURE;

    char chunk[16 * 1024];
    while (true)
    {
      const std::size_t uiRead = std::fread(chunk, 1, sizeof(chunk), pFile);
      out_data.insert(out_data.end(), chunk, chunk + uiRead);
      if (uiRead < sizeof(chunk))
        break;
    }

    const bool bFailed = std::ferror(pFile) != 0;
    std::fclose(pFile);
    return bFailed ? PLUI_FAILURE : PLUI_SUCCESS;
  }
} // namespace

plUiResult plUiFile::ReadBytes(plUiStringView sPath, plUiArray<std::uint8_t>& out_data)
{
  return ReadAll(sPath, out_data);
}

plUiResult plUiFile::ReadText(plUiStringView sPath, plUiString& out_sText)
{
  return ReadAll(sPath, out_sText);
}

plUiResult plUiFile::WriteBytes(plUiStringView sPath, const void* pData, std::size_t uiSize)
{
  std::FILE* pFile = OpenFile(sPath, true);
  if (pFile == nullptr)
    return PLUI_FAILURE;

  const bool bWritten = uiSize == 0 || std::fwrite(pData, 1, uiSize, pFile) == uiSize;
  const bool bClosed = std::fclose(pFile) == 0;
  return bWritten && bClosed ? PLUI_SUCCESS : PLUI_FAILURE;
}

plUiResult plUiFile::CreateDirectories(plUiStringView sPath)
{
  std::error_code error;
  const std::filesystem::path path = ToPath(sPath);
  std::filesystem::create_directories(path, error);
  return std::filesystem::is_directory(path, error) ? PLUI_SUCCESS : PLUI_FAILURE;
}

plUiResult plUiFile::RemoveFile(plUiStringView sPath)
{
  std::error_code error;
  std::filesystem::remove(ToPath(sPath), error);
  return error ? PLUI_FAILURE : PLUI_SUCCESS;
}

plUiResult plUiFile::ReplaceAtomically(plUiStringView sFrom, plUiStringView sTo)
{
#if PLUI_PLATFORM_WINDOWS
  const std::wstring sFromW = plUiUtf8::ToWide(sFrom);
  const std::wstring sToW = plUiUtf8::ToWide(sTo);
  for (std::uint32_t uiAttempt = 0; uiAttempt < 20; ++uiAttempt)
  {
    if (::MoveFileExW(sFromW.c_str(), sToW.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
      return PLUI_SUCCESS;

    // A reader holding the destination open without FILE_SHARE_DELETE reports access denied, not a sharing violation.
    const DWORD uiError = ::GetLastError();
    if (uiError != ERROR_SHARING_VIOLATION && uiError != ERROR_ACCESS_DENIED)
    {
      plUiLog::Error("Could not replace '{}' with '{}' (error {}).", sTo, sFrom, static_cast<std::uint32_t>(uiError));
      return PLUI_FAILURE;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }

  plUiLog::Error("Could not replace '{}' with '{}': it stayed in use.", sTo, sFrom);
  return PLUI_FAILURE;
#else
  // rename() replaces the destination in one step on POSIX file systems.
  std::error_code error;
  std::filesystem::rename(ToPath(sFrom), ToPath(sTo), error);
  if (error)
  {
    plUiLog::Error("Could not replace '{}' with '{}': {}", sTo, sFrom, error.message());
    return PLUI_FAILURE;
  }
  return PLUI_SUCCESS;
#endif
}

plUiString plUiFile::GetApplicationDirectory()
{
#if PLUI_PLATFORM_WINDOWS
  std::wstring sPath(512, L'\0');
  while (true)
  {
    const DWORD uiLength = ::GetModuleFileNameW(nullptr, sPath.data(), static_cast<DWORD>(sPath.size()));
    if (uiLength == 0)
      return {};
    if (uiLength < sPath.size())
    {
      sPath.resize(uiLength);
      break;
    }
    sPath.resize(sPath.size() * 2);
  }
  return FromPath(std::filesystem::path(sPath).parent_path());
#elif PLUI_PLATFORM_LINUX
  std::error_code error;
  const std::filesystem::path exe = std::filesystem::read_symlink("/proc/self/exe", error);
  return error ? plUiString() : FromPath(exe.parent_path());
#else
  return "/";
#endif
}

plUiString plUiFile::GetUserDataFolder(plUiStringView sSubFolder)
{
  plUiString sPath;
#if PLUI_PLATFORM_WEB
  // The browser's in-memory file system; nothing is kept after the page closes.
  sPath = "/web-app-user";
#elif PLUI_PLATFORM_WINDOWS
  wchar_t* pPath = nullptr;
  if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT, nullptr, &pPath)))
    sPath = plUiUtf8::FromWide(pPath);
  ::CoTaskMemFree(pPath);
#else
  sPath = plUiEnvironment::GetVariable("HOME");
  if (sPath.empty())
  {
    if (const passwd* pUser = getpwuid(getuid()))
      sPath = pUser->pw_dir;
  }
#endif
  plUiPath::Append(sPath, sSubFolder);
  plUiPath::MakeClean(sPath);
  return sPath;
}

plUiString plUiFile::GetTempFolder(plUiStringView sSubFolder)
{
#if PLUI_PLATFORM_WEB
  plUiString sPath("/tmp");
#else
  std::error_code error;
  plUiString sPath(FromPath(std::filesystem::temp_directory_path(error)));
#endif
  plUiPath::Append(sPath, sSubFolder);
  plUiPath::MakeClean(sPath);
  return sPath;
}

plUiString plUiEnvironment::GetVariable(plUiStringView sName, plUiStringView sDefault)
{
#if PLUI_PLATFORM_WINDOWS
  // The wide API, so values outside the ANSI code page come through intact.
  const std::wstring sNameW = plUiUtf8::ToWide(sName);
  const DWORD uiSize = ::GetEnvironmentVariableW(sNameW.c_str(), nullptr, 0);
  if (uiSize == 0)
    return plUiString(sDefault);

  std::wstring sValue(uiSize, L'\0');
  const DWORD uiLength = ::GetEnvironmentVariableW(sNameW.c_str(), sValue.data(), uiSize);
  sValue.resize(uiLength);
  return plUiUtf8::FromWide(sValue);
#else
  const char* szValue = std::getenv(plUiString(sName).c_str());
  return szValue != nullptr ? plUiString(szValue) : plUiString(sDefault);
#endif
}
