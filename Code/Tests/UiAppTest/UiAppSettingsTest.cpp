// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>

#include <UiBase/UiFile.h>
#include <UiApp/UiAppSettings.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(UiApp);

PLUI_CREATE_SIMPLE_TEST(UiApp, SettingsRoundTrip)
{
  plUiString sFolder(plUiFile::GetTempFolder("PlasmaUiAppTest"));
  plUiString sPath(sFolder);
  plUiPath::Append(sPath, "Nested", "Settings.json");
  plUiFile::RemoveFile(sPath).IgnoreResult();

  {
    // A missing file is an empty store, not an error.
    plUiAppSettings settings;
    PLUI_TEST_BOOL(settings.Load(sPath).Succeeded());
    PLUI_TEST_BOOL(!settings.Has("Name"));
    PLUI_TEST_STRING(settings.GetString("Name", "fallback"), "fallback");
    PLUI_TEST_INT(settings.GetInt("Count", 7), 7);
    PLUI_TEST_BOOL(!settings.IsModified());

    settings.SetString("Name", "Plasma \"Workbench\" \xC3\xA9");
    settings.SetInt("Window.Width", 1920);
    settings.SetInt("Window.X", -1280);
    settings.SetInt("Big", 5000000000ll);
    settings.SetBool("Window.Maximized", true);
    settings.SetFloat("Zoom", 1.25);
    PLUI_TEST_BOOL(settings.IsModified());

    // Saving creates the folder.
    PLUI_TEST_BOOL(settings.Save().Succeeded());
    PLUI_TEST_BOOL(!settings.IsModified());
    PLUI_TEST_BOOL(plUiFile::ExistsFile(sPath));

    // Setting a value to what it is already does not mark the store modified.
    settings.SetInt("Window.Width", 1920);
    PLUI_TEST_BOOL(!settings.IsModified());
  }

  {
    plUiAppSettings settings;
    PLUI_TEST_BOOL(settings.Load(sPath).Succeeded());
    PLUI_TEST_STRING(settings.GetString("Name"), "Plasma \"Workbench\" \xC3\xA9");
    PLUI_TEST_INT(settings.GetInt("Window.Width"), 1920);
    PLUI_TEST_INT(settings.GetInt("Window.X"), -1280);
    PLUI_TEST_BOOL(settings.GetInt("Big") == 5000000000ll);
    PLUI_TEST_BOOL(settings.GetBool("Window.Maximized"));
    PLUI_TEST_FLOAT(settings.GetFloat("Zoom"), 1.25, 0.0001);

    // A value of another type reads as the default.
    PLUI_TEST_INT(settings.GetInt("Name", 3), 3);
    PLUI_TEST_BOOL(settings.GetBool("Zoom", true));
    PLUI_TEST_STRING(settings.GetString("Window.Width", "none"), "none");

    settings.Remove("Name");
    PLUI_TEST_BOOL(settings.IsModified());
    PLUI_TEST_BOOL(settings.SaveIfModified().Succeeded());
  }

  {
    plUiAppSettings settings;
    PLUI_TEST_BOOL(settings.Load(sPath).Succeeded());
    PLUI_TEST_BOOL(!settings.Has("Name"));
    PLUI_TEST_INT(settings.GetInt("Window.Width"), 1920);
  }

  // A file that is not a JSON object fails to load and leaves the store empty.
  PLUI_TEST_BOOL(plUiFile::WriteText(sPath, "[1, 2").Succeeded());
  {
    plUiAppSettings settings;
    PLUI_TEST_BOOL(settings.Load(sPath).Failed());
    PLUI_TEST_BOOL(!settings.Has("Window.Width"));
  }

  plUiFile::RemoveFile(sPath).IgnoreResult();
}

PLUI_CREATE_SIMPLE_TEST(UiApp, DefaultSettingsPath)
{
  const plUiString sPath(plUiAppSettings::GetDefaultFilePath("PlasmaUiAppTest", "Prefs.json"));
  PLUI_TEST_BOOL(sPath.ends_with("PlasmaUiAppTest/Prefs.json"));
  PLUI_TEST_BOOL(sPath.find("\\") == plUiStringView::npos);
}
