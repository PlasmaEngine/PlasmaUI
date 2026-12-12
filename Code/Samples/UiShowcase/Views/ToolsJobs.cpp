// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiFile.h>
#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiLog.h>
#include <UiApp/UiAppPlatform.h>
#include <UiShowcase/App/ShowcaseApp.h>

// The Tools page's jobs, using the app services where a desktop tool would use them:
// - a child process: the Build button runs one and streams its output into a log view, a repeating timer counts the
//   seconds, and the taskbar button flashes when it ends while the window is in the background;
// - a worker thread and a directory watcher: the app folder is scanned off the UI thread, the result comes back
//   through the UI task queue, and the scan runs again when files in the folder change.
// The browser has no child processes, threads or file watching, so there a timer drives a stand-in job.

namespace
{
  constexpr float kTickSeconds = 0.1f;
  constexpr float kStandInStepSeconds = 0.8f; ///< one step of the browser's stand-in job

  /// Counts the files under a folder on the scan thread, then hands the result to the UI thread.
  void ScanAppFolder(ToolsView& ref_tools, plUiApp& ref_app, const plUiString& sFolder)
  {
    std::uint32_t uiFiles = 0;
    std::uint64_t uiBytes = 0;
    // error_code overloads throughout: a folder that vanishes or cannot be read mid-scan ends the scan, not the program.
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(plUiFile::ToPath(sFolder), std::filesystem::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error))
    {
      if (!it->is_regular_file(error))
        continue;
      ++uiFiles;
      uiBytes += it->file_size(error);
    }
    ref_tools.m_uiAppFolderFiles = uiFiles;
    ref_tools.m_uiAppFolderBytes = uiBytes;

    ToolsView* pTools = &ref_tools;
    ref_app.PostToUiThread([pTools]() { pTools->OnAppFolderScanned(); });
  }
} // namespace

ToolsView::ToolsView(ShowcaseApp& ref_showcase)
  : ShowcaseView(ref_showcase)
#if PLUI_SUPPORTS_PROCESSES
  , m_ToolsProcess(ref_showcase.m_App.GetTaskQueue())
#endif
#if PLUI_SUPPORTS_DIRECTORY_WATCHER
  , m_AppFolderWatcher(ref_showcase.m_App.GetTaskQueue())
#endif
{
}

void ToolsView::StartServices()
{
#if PLUI_SUPPORTS_PROCESSES
  m_ToolsProcess.SetLineCallback([this](plUiStringView sLine, bool bStdErr)
  {
    if (bStdErr)
      m_ToolsOutput.AddLine(plUiString8::Concat("\x1b[33m", sLine, "\x1b[0m"));
    else
      m_ToolsOutput.AddLine(sLine);
  });
  m_ToolsProcess.SetFinishedCallback([this](std::int32_t iExitCode, bool bCancelled) { FinishToolsJob(iExitCode, bCancelled); });
#endif

#if PLUI_SUPPORTS_DIRECTORY_WATCHER
  m_AppFolderWatcher.SetChangesCallback([this](plUiSpan<const plUiDirectoryChange> changes)
  {
    PLUI_IGNORE_UNUSED(changes);
    if (m_AppFolderScan.joinable())
      m_bAppFolderRescan = true;
    else
      StartAppFolderScan();
  });
  const plUiDirectoryWatch::Flags watch = plUiDirectoryWatch::All;
  if (m_AppFolderWatcher.Start(plUiFile::GetApplicationDirectory(), watch).Failed())
    plUiLog::Warning("UiShowcase: Could not watch the app folder.");
  StartAppFolderScan();
#endif
}

void ToolsView::StopServices()
{
#if PLUI_SUPPORTS_PROCESSES
  m_ToolsProcess.SetLineCallback({});
  m_ToolsProcess.SetFinishedCallback({});
  m_ToolsProcess.Cancel();
#endif
#if PLUI_SUPPORTS_DIRECTORY_WATCHER
  m_AppFolderWatcher.Stop();
#endif
  if (m_AppFolderScan.joinable())
    m_AppFolderScan.join();
  if (m_uiToolsTimer != 0)
  {
    m_Showcase.m_App.RemoveTimer(m_uiToolsTimer);
    m_uiToolsTimer = 0;
  }
}

void ToolsView::StartToolsJob(bool bRebuild)
{
  if (m_bToolsBusy)
    return;

  m_uiToolsSteps = bRebuild ? 8 : 5;
  m_uiToolsStepsShown = 0;
  m_ToolsOutput.Clear();
  m_ToolsOutputState = plUiLogViewState();

#if PLUI_SUPPORTS_PROCESSES
  // A stand-in build: cmd.exe prints one line per step, about a second apart, and a note on stderr.
  plUiProcessOptions options;
  options.m_sProcess = plUiEnvironment::GetVariable("ComSpec", "cmd.exe");
  options.m_Arguments.push_back("/d");
  options.m_Arguments.push_back("/c");
  plUiString sScript;
  sScript = plUiString8::Format("echo {} {} units with cmd.exe & (echo note: each step waits about a second 1>&2) & "
                    "(for /l %i in (1,1,{}) do @(echo [%i/{}] Compile unit_%i.cpp & ping -n 2 127.0.0.1 >nul)) & echo Build succeeded.", bRebuild ? "Rebuilding" : "Building", m_uiToolsSteps, m_uiToolsSteps, m_uiToolsSteps);
  options.m_Arguments.push_back(sScript);

  if (m_ToolsProcess.Start(options).Failed())
  {
    m_ToolsToasts.Show({.m_sText = "Could not start cmd.exe.", .m_Kind = plUiToastKind::Error, .m_fDuration = 0.0f});
    return;
  }
#else
  plUiString sFirst;
  sFirst = plUiString8::Format("{} {} units on a timer", bRebuild ? "Rebuilding" : "Building", m_uiToolsSteps);
  m_ToolsOutput.AddLine(sFirst);
  m_ToolsOutput.AddLine("\x1b[33mnote: a browser cannot start processes, so a timer stands in for one\x1b[0m");
#endif

  m_bToolsBusy = true;
  m_fToolsJobStart = m_Showcase.m_App.GetTimeSeconds();
  m_fToolsJobSeconds = 0.0f;
  m_uiToolsTimer = m_Showcase.m_App.AddTimer(kTickSeconds, true, std::bind_front(&ToolsView::OnToolsTick, this));
}

void ToolsView::CancelToolsJob()
{
  if (!m_bToolsBusy)
    return;

#if PLUI_SUPPORTS_PROCESSES
  // The process tree ends, and the finished callback follows with bCancelled set.
  m_ToolsProcess.Cancel();
#else
  FinishToolsJob(-1, true);
#endif
}

void ToolsView::OnToolsTick()
{
  m_fToolsJobSeconds = m_Showcase.m_App.GetTimeSeconds() - m_fToolsJobStart;

#if !PLUI_SUPPORTS_PROCESSES
  while (m_uiToolsStepsShown < m_uiToolsSteps && m_fToolsJobSeconds >= (m_uiToolsStepsShown + 1) * kStandInStepSeconds)
  {
    ++m_uiToolsStepsShown;
    plUiString sLine;
    sLine = plUiString8::Format("[{}/{}] Compile unit_{}.cpp", m_uiToolsStepsShown, m_uiToolsSteps, m_uiToolsStepsShown);
    m_ToolsOutput.AddLine(sLine);
  }
  if (m_uiToolsStepsShown == m_uiToolsSteps)
  {
    m_ToolsOutput.AddLine("Build succeeded.");
    FinishToolsJob(0, false);
  }
#endif
}

void ToolsView::FinishToolsJob(std::int32_t iExitCode, bool bCancelled)
{
  if (m_uiToolsTimer != 0)
  {
    m_Showcase.m_App.RemoveTimer(m_uiToolsTimer);
    m_uiToolsTimer = 0;
  }
  m_fToolsJobSeconds = m_Showcase.m_App.GetTimeSeconds() - m_fToolsJobStart;
  m_bToolsBusy = false;

  plUiString sResult;
  if (bCancelled)
  {
    m_ToolsOutput.AddLine("\x1b[2mCancelled.\x1b[0m");
    sResult = plUiString8::Format("Cancelled after {:.1f} s.", m_fToolsJobSeconds);
    m_ToolsToasts.Show({.m_sText = sResult, .m_fDuration = 4.0f});
  }
  else if (iExitCode == 0)
  {
    sResult = plUiString8::Format("Build succeeded in {:.1f} s.", m_fToolsJobSeconds);
    m_ToolsToasts.Show(sResult, plUiToastKind::Success);
  }
  else
  {
    sResult = plUiString8::Format("Build failed with exit code {}.", iExitCode);
    m_ToolsToasts.Show({.m_sText = sResult, .m_Kind = plUiToastKind::Error, .m_fDuration = 0.0f});
  }

  plUiString sLastBuild;
  sLastBuild = plUiString8::Format("{:.1f} s, {}", m_fToolsJobSeconds, bCancelled ? "cancelled" : (iExitCode == 0 ? "succeeded" : "failed"));
  m_sToolsLastBuild = sLastBuild;

  // Flashes the taskbar button if the window is in the background, so a long job can run while the user works elsewhere.
  m_Showcase.m_App.RequestAttention();
}

void ToolsView::StartAppFolderScan()
{
  PLUI_ASSERT(!m_AppFolderScan.joinable(), "One scan at a time");
  m_bAppFolderRescan = false;
  m_AppFolderScan = std::thread([this, sFolder = plUiFile::GetApplicationDirectory()]() { ScanAppFolder(*this, m_Showcase.m_App, sFolder); });
}

void ToolsView::OnAppFolderScanned()
{
  if (!m_AppFolderScan.joinable())
    return;

  // The thread posted this as its last step, so joining it is quick.
  m_AppFolderScan.join();

  plUiString sFact;
  sFact = plUiString8::Format("{} files, {:.1f} MB", m_uiAppFolderFiles, m_uiAppFolderBytes / (1024.0 * 1024.0));
  m_sAppFolderFact = sFact;

  if (m_bAppFolderRescan)
    StartAppFolderScan();
}

void ToolsView::DrawToolsOutput(const plUiRect& rect)
{
  const plUiTheme& T = m_Ui.GetTheme();

  plUiString sStatus;
  if (m_bToolsBusy)
    sStatus = plUiString8::Format("running {:.1f} s", m_fToolsJobSeconds);
  else if (m_ToolsOutput.GetLineCount() > 0)
    sStatus = plUiString8::Format("done in {:.1f} s", m_fToolsJobSeconds);
  KitSectionHeader(rect.x, rect.y, rect.width, "CHILD PROCESS OUTPUT", sStatus);

  const plUiRect logRect(rect.x, rect.y + 30.0f, rect.width, plUiMath::Max(40.0f, rect.height - 30.0f));
  if (m_ToolsOutput.GetLineCount() == 0)
  {
    m_Ui.GetBuilder().AddRect(logRect, T.m_Surface, plUiTheme::Slant(8.0f));
    m_Ui.GetBuilder().AddRectOutline(logRect, T.m_Line, 1.0f, plUiTheme::Slant(8.0f));
#if PLUI_SUPPORTS_PROCESSES
    const plUiStringView sHint = "Build runs cmd.exe as a child process. Its output streams in here line by line.";
#else
    const plUiStringView sHint = "Build runs a stand-in job on a timer here, since a browser cannot start processes.";
#endif
    m_Ui.Label(plUiFontSlot::Body, plUiLayout::Inset(logRect, 14.0f, 12.0f), sHint, 12.5f, T.m_TextFaint, plUiTextHAlign::Left, plUiTextVAlign::Top, true);
    return;
  }

  plUiLogViewOptions options;
  options.m_fFontSize = 12.0f;
  options.m_fLineHeight = 18.0f;
  options.m_fPadding = 10.0f;
  options.m_fPaddingTop = 6.0f;
  options.m_bShowJumpButton = false;
  plUiLogView::Draw(m_Ui, m_Ui.GetId("tools.output"), logRect, m_ToolsOutput, m_ToolsOutputState, options);
}
