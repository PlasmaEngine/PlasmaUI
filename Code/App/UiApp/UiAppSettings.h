// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiJson.h>
#include <UiBase/UiString.h>
#include <UiApp/UiAppDLL.h>

/// \brief A small persistent key/value store saved as a flat JSON object.
///
/// Values are strings, integers, booleans or floats. Numbers are stored as doubles, so integers are exact up to 2^53.
/// Load() remembers the file path, Save() writes back to it through a temporary file, so a crash while saving leaves the
/// previous file intact. Keys are written sorted.
class PLUI_APP_API plUiAppSettings
{
public:
  /// %APPDATA%/sAppName/sFileName on Windows, $XDG_CONFIG_HOME/sAppName/sFileName (~/.config by default) on Linux,
  /// with forward slashes.
  static plUiString GetDefaultFilePath(plUiStringView sAppName, plUiStringView sFileName = "Settings.json");

  /// Reads sFilePath and remembers it for Save(). A missing file is not an error and leaves the store empty.
  plUiResult Load(plUiStringView sFilePath);

  /// Writes the store to the remembered path, creating its folder.
  plUiResult Save();

  /// Saves only when a value changed since the last Load() or Save().
  plUiResult SaveIfModified();

  void SetFilePath(plUiStringView sFilePath) { m_sFilePath = sFilePath; }
  plUiStringView GetFilePath() const { return m_sFilePath; }
  bool IsModified() const { return m_bModified; }

  bool Has(plUiStringView sKey) const;
  void Remove(plUiStringView sKey);
  void Clear();

  plUiString GetString(plUiStringView sKey, plUiStringView sDefault = {}) const;
  std::int64_t GetInt(plUiStringView sKey, std::int64_t iDefault = 0) const;
  bool GetBool(plUiStringView sKey, bool bDefault = false) const;
  double GetFloat(plUiStringView sKey, double fDefault = 0.0) const;

  void SetString(plUiStringView sKey, plUiStringView sValue);
  void SetInt(plUiStringView sKey, std::int64_t iValue);
  void SetBool(plUiStringView sKey, bool bValue);
  void SetFloat(plUiStringView sKey, double fValue);

private:
  void SetValue(plUiStringView sKey, plUiJsonValue value);

  plUiString m_sFilePath;
  plUiJsonValue::ObjectType m_Values;
  bool m_bModified = false;
};
