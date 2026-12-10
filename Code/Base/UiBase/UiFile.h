// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <filesystem>

/// \file
/// Whole-file reads and writes, folders and well-known locations, over std::filesystem. Paths are UTF-8 text with '/'
/// (or '\' on Windows) between parts, as everywhere in Plasma UI; ToPath and FromPath convert to and from
/// std::filesystem::path for anything else the standard library offers.
namespace plUiFile
{
  /// The std::filesystem path for UTF-8 text.
  PLUI_BASE_API std::filesystem::path ToPath(plUiStringView sPath);

  /// UTF-8 text for a std::filesystem path, with '/' between parts.
  PLUI_BASE_API plUiString FromPath(const std::filesystem::path& path);

  /// Whether sPath is an existing file (not a folder).
  PLUI_BASE_API bool ExistsFile(plUiStringView sPath);

  /// Whether sPath is an existing folder.
  PLUI_BASE_API bool ExistsDirectory(plUiStringView sPath);

  /// Replaces out_data with the whole file. Fails when it cannot be opened or read.
  PLUI_BASE_API plUiResult ReadBytes(plUiStringView sPath, plUiArray<std::uint8_t>& out_data);

  /// Replaces out_sText with the whole file, byte for byte.
  PLUI_BASE_API plUiResult ReadText(plUiStringView sPath, plUiString& out_sText);

  /// Creates or truncates the file and writes uiSize bytes to it.
  PLUI_BASE_API plUiResult WriteBytes(plUiStringView sPath, const void* pData, std::size_t uiSize);

  /// Creates or truncates the file and writes sText to it, byte for byte.
  inline plUiResult WriteText(plUiStringView sPath, plUiStringView sText) { return WriteBytes(sPath, sText.data(), sText.size()); }

  /// Creates the folder and any missing parent folders. Succeeds when it already exists.
  PLUI_BASE_API plUiResult CreateDirectories(plUiStringView sPath);

  /// Deletes the file. Succeeds when there is none. (Not "DeleteFile", which windows.h defines as a macro.)
  PLUI_BASE_API plUiResult RemoveFile(plUiStringView sPath);

  /// Moves sFrom over sTo in one step, so a reader sees either the old or the new sTo, never a partial one. Both must be
  /// on the same volume. On Windows it retries for a moment while another program has sTo open.
  PLUI_BASE_API plUiResult ReplaceAtomically(plUiStringView sFrom, plUiStringView sTo);

  /// The folder holding the running executable. "/" in the browser.
  PLUI_BASE_API plUiString GetApplicationDirectory();

  /// The per-user folder for application data, with sSubFolder appended: %APPDATA% on Windows, $HOME on Linux and
  /// "/web-app-user" in the browser (Foundation left sSubFolder off there; nothing relied on that).
  PLUI_BASE_API plUiString GetUserDataFolder(plUiStringView sSubFolder = {});

  /// The folder for temporary files (std::filesystem::temp_directory_path, "/tmp" in the browser), with sSubFolder
  /// appended. The folder is not created.
  PLUI_BASE_API plUiString GetTempFolder(plUiStringView sSubFolder = {});
} // namespace plUiFile

namespace plUiEnvironment
{
  /// The value of an environment variable, or sDefault when it is not set.
  PLUI_BASE_API plUiString GetVariable(plUiStringView sName, plUiStringView sDefault = {});
} // namespace plUiEnvironment
