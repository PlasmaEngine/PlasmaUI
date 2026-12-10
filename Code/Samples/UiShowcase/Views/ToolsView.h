// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiApp/UiDirectoryWatcher.h>
#include <UiApp/UiProcess.h>
#include <UiWidgets/UiCommandPalette.h>
#include <UiWidgets/UiLogView.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiWidgets/UiToast.h>
#include <UiShowcase/Views/ShowcaseView.h>

#include <thread>

/// Tools: the pieces desktop tools build their chrome from. A sentence of token dropdowns with a split button, chips,
/// key hints, facts, sparklines, bar charts and meters, status icons, wrapped text, node-graph curves, and launchers for
/// the side sheet, the command palette and toasts.
class ToolsView : public ShowcaseView
{
public:
  explicit ToolsView(ShowcaseApp& ref_showcase);

  /// Hooks the build process and the app folder watcher up; the app calls these when an interactive window starts and
  /// before it shuts down.
  void StartServices();
  void StopServices();

  void OnAppFolderScanned();
  void Draw(const plUiRect& area);
  void DrawOverlays();

  // Page state
  plUiToastStack m_ToolsToasts;
  plUiCommandPaletteState m_ToolsPalette;
  bool m_bToolsSheetOpen = false;
  bool m_bToolsBusy = false;
  plUiTextEditState m_ToolsSheetName;
  std::uint32_t m_uiToolsSheetType = 0;
  std::uint32_t m_uiToolsSheetDeps = 0b0011;
  float m_fToolsSheetScroll = 0.0f;
  float m_fToolsSheetContent = 0.0f;
  std::uint32_t m_uiToolsTarget = 0;
  std::uint32_t m_uiToolsPlatform = 0;
  std::uint32_t m_uiToolsArch = 0;
  std::uint32_t m_uiToolsConfig = 1;
  std::uint32_t m_uiToolsChip = 0;

  // Jobs (Views/ToolsJobs.cpp): the Build button runs a child process, or a stand-in job on a
  // timer where there are none, and its facts include the app folder, scanned on a worker thread and watched.
  plUiLogBuffer m_ToolsOutput;
  plUiLogViewState m_ToolsOutputState;
  std::uint32_t m_uiToolsTimer = 0;           ///< the repeating timer while a job runs, 0 otherwise
  std::uint32_t m_uiToolsSteps = 0;           ///< how many steps the job runs
  std::uint32_t m_uiToolsStepsShown = 0;      ///< steps the stand-in job has printed
  float m_fToolsJobStart = 0.0f;
  float m_fToolsJobSeconds = 0.0f;
  plUiString m_sToolsLastBuild{"4.2 s, 97 of 128 cached"};
  plUiString m_sAppFolderFact;
  bool m_bAppFolderRescan = false;       ///< files changed while a scan ran
  std::uint32_t m_uiAppFolderFiles = 0;       ///< written by the scan thread before it posts its result
  std::uint64_t m_uiAppFolderBytes = 0;
  std::thread m_AppFolderScan;
#if PLUI_SUPPORTS_PROCESSES
  plUiProcess m_ToolsProcess;
#endif
#if PLUI_SUPPORTS_DIRECTORY_WATCHER
  plUiDirectoryWatcher m_AppFolderWatcher;
#endif

private:
  void DrawToolsOutput(const plUiRect& rect);
  void StartToolsJob(bool bRebuild);
  void CancelToolsJob();
  void FinishToolsJob(std::int32_t iExitCode, bool bCancelled);
  void OnToolsTick();
  void StartAppFolderScan();
};
