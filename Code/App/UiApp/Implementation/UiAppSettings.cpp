// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiBaseDLL.h>
#include <UiApp/UiAppSettings.h>
#include <UiBase/UiFile.h>
#include <UiBase/UiJson.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiString.h>

namespace
{
  bool IsSameValue(const plUiJsonValue& a, const plUiJsonValue& b)
  {
    if (a.GetType() != b.GetType())
      return false;
    if (a.IsBool())
      return a.GetBool() == b.GetBool();
    if (a.IsNumber())
      return a.GetNumber() == b.GetNumber();
    return a.GetString() == b.GetString();
  }
} // namespace

plUiString plUiAppSettings::GetDefaultFilePath(plUiStringView sAppName, plUiStringView sFileName)
{
#if PLUI_PLATFORM_LINUX
  // The XDG base directory specification: $XDG_CONFIG_HOME, or ~/.config when it is unset or not absolute.
  plUiString sPath(plUiEnvironment::GetVariable("XDG_CONFIG_HOME"));
  if (!sPath.starts_with("/"))
  {
    sPath = plUiFile::GetUserDataFolder();
    plUiPath::Append(sPath, ".config");
  }
  plUiPath::Append(sPath, sAppName, sFileName);
#else
  plUiString sPath(plUiFile::GetUserDataFolder(sAppName));
  plUiPath::Append(sPath, sFileName);
#endif
  plUiPath::MakeClean(sPath);
  return sPath;
}

plUiResult plUiAppSettings::Load(plUiStringView sFilePath)
{
  m_sFilePath = sFilePath;
  m_Values.clear();
  m_bModified = false;

  if (!plUiFile::ExistsFile(sFilePath))
    return PLUI_SUCCESS;

  plUiString sContent;
  PLUI_SUCCEED_OR_RETURN(plUiFile::ReadText(sFilePath, sContent));

  plUiJsonValue root;
  if (plUiJsonValue::Parse(sContent, root).Failed() || !root.IsObject())
  {
    plUiLog::Warning("plUiAppSettings: '{}' is not a JSON object; starting with empty settings.", sFilePath);
    return PLUI_FAILURE;
  }

  for (const auto& [sKey, value] : root.GetMembers())
  {
    if (value.IsBool() || value.IsNumber() || value.IsString())
      m_Values.insert_or_assign(sKey, value);
  }

  return PLUI_SUCCESS;
}

plUiResult plUiAppSettings::Save()
{
  if (m_sFilePath.empty())
    return PLUI_FAILURE;

  const std::string sContent = plUiJsonValue(m_Values).ToString(2);

  const plUiStringView sFolder = plUiPath::GetParentDirectory(m_sFilePath);
  if (!sFolder.empty() && plUiFile::CreateDirectories(sFolder).Failed())
    return PLUI_FAILURE;

  // Write a temporary file next to the target and swap it in, so the old file survives a failed write.
  plUiString sTempPath(m_sFilePath);
  sTempPath.append(".tmp");
  if (plUiFile::WriteText(sTempPath, sContent).Failed())
  {
    plUiFile::RemoveFile(sTempPath).IgnoreResult();
    return PLUI_FAILURE;
  }

  if (plUiFile::ReplaceAtomically(sTempPath, m_sFilePath).Failed())
  {
    plUiFile::RemoveFile(sTempPath).IgnoreResult();
    return PLUI_FAILURE;
  }

  m_bModified = false;
  return PLUI_SUCCESS;
}

plUiResult plUiAppSettings::SaveIfModified()
{
  return m_bModified ? Save() : PLUI_SUCCESS;
}

bool plUiAppSettings::Has(plUiStringView sKey) const
{
  return m_Values.contains(sKey);
}

void plUiAppSettings::Remove(plUiStringView sKey)
{
  const auto it = m_Values.find(sKey);
  if (it == m_Values.end())
    return;
  m_Values.erase(it);
  m_bModified = true;
}

void plUiAppSettings::Clear()
{
  if (!m_Values.empty())
    m_bModified = true;

  m_Values.clear();
}

plUiString plUiAppSettings::GetString(plUiStringView sKey, plUiStringView sDefault) const
{
  const auto it = m_Values.find(sKey);
  return plUiString(it != m_Values.end() && it->second.IsString() ? it->second.GetString() : sDefault);
}

std::int64_t plUiAppSettings::GetInt(plUiStringView sKey, std::int64_t iDefault) const
{
  const auto it = m_Values.find(sKey);
  if (it == m_Values.end() || !it->second.IsNumber())
    return iDefault;

  // Round, so a value saved as 3 that reads back as 2.9999999 is still 3.
  return static_cast<std::int64_t>(plUiMath::Round(it->second.GetNumber()));
}

bool plUiAppSettings::GetBool(plUiStringView sKey, bool bDefault) const
{
  const auto it = m_Values.find(sKey);
  return it != m_Values.end() && it->second.IsBool() ? it->second.GetBool() : bDefault;
}

double plUiAppSettings::GetFloat(plUiStringView sKey, double fDefault) const
{
  const auto it = m_Values.find(sKey);
  return it != m_Values.end() && it->second.IsNumber() ? it->second.GetNumber() : fDefault;
}

void plUiAppSettings::SetString(plUiStringView sKey, plUiStringView sValue)
{
  SetValue(sKey, plUiJsonValue(sValue));
}

void plUiAppSettings::SetInt(plUiStringView sKey, std::int64_t iValue)
{
  SetValue(sKey, plUiJsonValue(iValue));
}

void plUiAppSettings::SetBool(plUiStringView sKey, bool bValue)
{
  SetValue(sKey, plUiJsonValue(bValue));
}

void plUiAppSettings::SetFloat(plUiStringView sKey, double fValue)
{
  SetValue(sKey, plUiJsonValue(fValue));
}

void plUiAppSettings::SetValue(plUiStringView sKey, plUiJsonValue value)
{
  const auto it = m_Values.find(sKey);
  if (it != m_Values.end() && IsSameValue(it->second, value))
    return;

  m_Values.insert_or_assign(std::string(sKey), std::move(value));
  m_bModified = true;
}
