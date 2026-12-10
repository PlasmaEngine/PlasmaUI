// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiApp/UiAppPlatform.h>
#include <UiShowcase/App/ShowcaseApp.h>

// Settings and the system theme: an interactive window comes back on the tab, theme and accent it was left on, and
// follows the system when it switches between light and dark or turns high contrast or reduced motion on or off. The
// Tools page's services start and stop with these.

void ShowcaseApp::StartServices()
{
  plUiAppSettings& settings = m_App.GetSettings();
  if (m_bRestoreSettings)
  {
    m_uiTab = plUiMath::Min<std::uint32_t>(static_cast<std::uint32_t>(settings.GetInt("Showcase.Tab", m_uiTab)), TabCount - 1);
    m_bLight = settings.Has("Showcase.Light") ? settings.GetBool("Showcase.Light") : plUiPlatformShell::IsSystemLightTheme();
    plUiTheme::FindAccent(settings.GetString("Showcase.Accent"), m_Accent);
  }
  m_uiSavedTab = m_uiTab;
  m_bSavedLight = m_bLight;
  m_SavedAccent = m_Accent;

  // Headless runs (snapshots, benchmarks) draw the same on every machine, so they ignore the system's display settings.
  if (!m_bHeadless)
  {
    m_DisplaySettings = plUiPlatformShell::GetDisplaySettings();
    m_bDisplaySettingsChanged = true;
  }

  m_App.SetSystemThemeCallback([this](bool bLight) {
    m_bLight = bLight;
    if (!m_bHeadless)
    {
      m_DisplaySettings = plUiPlatformShell::GetDisplaySettings();
      m_bDisplaySettingsChanged = true;
    }
  });

  m_Tools.StartServices();
}

void ShowcaseApp::StopServices()
{
  m_Tools.StopServices();
  m_App.SetSystemThemeCallback({});
}

void ShowcaseApp::SaveViewSettings()
{
  if (m_bHeadless || (m_uiSavedTab == m_uiTab && m_bSavedLight == m_bLight && m_SavedAccent == m_Accent))
    return;

  // plUiApp writes the settings file when it shuts down.
  plUiAppSettings& settings = m_App.GetSettings();
  settings.SetInt("Showcase.Tab", m_uiTab);
  settings.SetBool("Showcase.Light", m_bLight);
  settings.SetString("Showcase.Accent", plUiTheme::GetAccentPreset(m_Accent).m_szName);
  m_uiSavedTab = m_uiTab;
  m_bSavedLight = m_bLight;
  m_SavedAccent = m_Accent;
}
