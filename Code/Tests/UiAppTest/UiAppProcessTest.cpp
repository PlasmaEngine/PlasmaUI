// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>
#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiTime.h>

#include <UiBase/UiFile.h>
#include <thread>
#include <UiApp/UiDirectoryWatcher.h>
#include <UiApp/UiProcess.h>
#include <UiApp/UiTaskQueue.h>

namespace
{
  /// Runs the queue the way the UI thread would until bDone is set or the timeout passes. Returns whether bDone was set.
  template <typename DONE>
  bool PumpUntil(plUiTaskQueue& ref_queue, DONE isDone, plUiDuration timeout = plUiTime::Seconds(15))
  {
    const plUiTimePoint end = plUiTime::Now() + timeout;
    while (plUiTime::Now() < end)
    {
      ref_queue.RunPending();
      if (isDone())
        return true;

      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    ref_queue.RunPending();
    return isDone();
  }

  /// A command for the platform shell: cmd /c on Windows, /bin/sh -c elsewhere.
  plUiProcessOptions MakeShell(plUiStringView sWindowsCommand, plUiStringView sPosixCommand)
  {
    plUiProcessOptions opt;
#if PLUI_PLATFORM_WINDOWS
    PLUI_IGNORE_UNUSED(sPosixCommand);
    opt.m_sProcess = plUiEnvironment::GetVariable("COMSPEC", "C:/Windows/System32/cmd.exe");
    opt.m_Arguments = {"/c", plUiString(sWindowsCommand)};
#else
    PLUI_IGNORE_UNUSED(sWindowsCommand);
    opt.m_sProcess = "/bin/sh";
    opt.m_Arguments = {"-c", plUiString(sPosixCommand)};
#endif
    return opt;
  }

  /// A shell that starts a child running for 30 seconds, so cancelling has a process tree to end.
  plUiProcessOptions MakeLongRunningTree()
  {
    return MakeShell("ping -n 30 127.0.0.1", "sleep 30; echo done");
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiApp, TaskQueue)
{
  plUiTaskQueue queue;
  std::uint32_t uiWakes = 0;
  queue.SetWakeCallback([&uiWakes]() { ++uiWakes; });

  plUiSmallArray<int, 8> order;
  queue.Post([&order]() { order.push_back(1); });
  queue.Post([&order, &queue]() {
    order.push_back(2);

    // Posted while running: waits for the next RunPending().
    queue.Post([&order]() { order.push_back(3); });
  });

  PLUI_TEST_INT(uiWakes, 2);
  PLUI_TEST_BOOL(queue.HasPending());
  PLUI_TEST_INT(queue.RunPending(), 2);
  PLUI_TEST_INT(order.size(), 2);
  PLUI_TEST_BOOL(queue.HasPending());
  PLUI_TEST_INT(queue.RunPending(), 1);
  PLUI_TEST_INT(order.size(), 3);
  PLUI_TEST_INT(order[0], 1);
  PLUI_TEST_INT(order[1], 2);
  PLUI_TEST_INT(order[2], 3);
  PLUI_TEST_INT(queue.RunPending(), 0);
}

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessOutputAndExitCode)
{
  plUiTaskQueue queue;

  plUiArray<plUiString> lines;
  plUiArray<bool> fromStdErr;
  bool bFinished = false;
  std::int32_t iExitCode = -1;
  bool bCancelled = true;

  plUiProcess process(queue);
  process.SetLineCallback([&](plUiStringView sLine, bool bStdErr) {
    lines.emplace_back(sLine);
    fromStdErr.push_back(bStdErr);
  });
  process.SetFinishedCallback([&](std::int32_t iCode, bool bWasCancelled) {
    // Every line arrives before the finish.
    PLUI_TEST_INT(lines.size(), 3);
    bFinished = true;
    iExitCode = iCode;
    bCancelled = bWasCancelled;
  });

  // Nothing has finished yet.
  PLUI_TEST_BOOL(!process.HasFinished());
  PLUI_TEST_INT(process.GetExitCode(), plUiProcess::InvalidExitCode);

  PLUI_TEST_BOOL(process.Start(MakeShell("echo first&echo second&echo oops 1>&2&exit 3", "echo first; echo second; echo 'oops ' 1>&2; exit 3")).Succeeded());
  PLUI_TEST_BOOL(process.IsRunning());
  PLUI_TEST_BOOL(!process.HasFinished());

  // A second start while one runs is refused.
  PLUI_TEST_BOOL(process.Start(MakeShell("echo nope", "echo nope")).Failed());

  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return bFinished; }));
  PLUI_TEST_BOOL(!process.IsRunning());
  PLUI_TEST_BOOL(process.HasFinished());
  PLUI_TEST_INT(iExitCode, 3);
  PLUI_TEST_INT(process.GetExitCode(), 3);
  PLUI_TEST_BOOL(!bCancelled);

  // stdout lines keep their order; the stderr line is flagged. The two pipes are read separately, so the stderr line
  // is only ordered relative to other stderr lines.
  if (PLUI_TEST_INT(lines.size(), 3))
  {
    plUiSmallArray<plUiString, 4> stdOut;
    plUiString sStdErr;
    for (std::uint32_t i = 0; i < lines.size(); ++i)
    {
      if (fromStdErr[i])
        sStdErr = lines[i];
      else
        stdOut.push_back(lines[i]);
    }

    if (PLUI_TEST_INT(stdOut.size(), 2))
    {
      PLUI_TEST_STRING(stdOut[0], "first");
      PLUI_TEST_STRING(stdOut[1], "second");
    }
    PLUI_TEST_STRING(sStdErr, "oops ");
  }

  // The same object runs another process once the first finished.
  bFinished = false;
  lines.clear();
  fromStdErr.clear();
  process.SetFinishedCallback([&](std::int32_t iCode, bool) {
    bFinished = true;
    iExitCode = iCode;
  });
  PLUI_TEST_BOOL(process.Start(MakeShell("echo again", "echo again")).Succeeded());
  // A new start forgets the last exit code until this process finishes.
  PLUI_TEST_BOOL(!process.HasFinished());
  PLUI_TEST_INT(process.GetExitCode(), plUiProcess::InvalidExitCode);
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return bFinished; }));
  PLUI_TEST_BOOL(process.HasFinished());
  PLUI_TEST_INT(iExitCode, 0);
  if (PLUI_TEST_INT(lines.size(), 1))
    PLUI_TEST_STRING(lines[0], "again");
}

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessCancelKillsTree)
{
  plUiTaskQueue queue;
  bool bFinished = false;
  bool bCancelled = false;

  plUiProcess process(queue);
  process.SetFinishedCallback([&](std::int32_t, bool bWasCancelled) {
    bFinished = true;
    bCancelled = bWasCancelled;
  });

  // The shell starts ping or sleep as a child; cancelling must end both, or the output pipe would stay open and the finish never come.
  const plUiTimePoint start = plUiTime::Now();
  PLUI_TEST_BOOL(process.Start(MakeLongRunningTree()).Succeeded());
  PumpUntil(queue, []() { return false; }, plUiTime::Milliseconds(300));
  PLUI_TEST_BOOL(process.IsRunning());

  process.Cancel();
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return bFinished; }, plUiTime::Seconds(10)));
  PLUI_TEST_BOOL(bCancelled);
  PLUI_TEST_BOOL(process.WasCancelled());
  PLUI_TEST_BOOL(plUiTime::ToSeconds(plUiTime::Now() - start) < 15.0);
}

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessDestroyedWhileRunning)
{
  plUiTaskQueue queue;
  bool bCalled = false;

  {
    plUiProcess process(queue);
    process.SetLineCallback([&](plUiStringView, bool) { bCalled = true; });
    process.SetFinishedCallback([&](std::int32_t, bool) { bCalled = true; });
    PLUI_TEST_BOOL(process.Start(MakeLongRunningTree()).Succeeded());
  }

  // Tasks queued by the killed process reach nobody.
  queue.RunPending();
  PLUI_TEST_BOOL(!bCalled);
}

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessCallbacksClearedWhileRunning)
{
  plUiTaskQueue queue;
  bool bCalled = false;

  plUiProcess process(queue);
  process.SetLineCallback([&](plUiStringView, bool) { bCalled = true; });
  process.SetFinishedCallback([&](std::int32_t, bool) { bCalled = true; });
  PLUI_TEST_BOOL(process.Start(MakeLongRunningTree()).Succeeded());

  // An owner may detach while the process runs, then cancel: the finish still arrives, but reaches nobody.
  process.SetLineCallback({});
  process.SetFinishedCallback({});
  process.Cancel();
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return !process.IsRunning(); }, plUiTime::Seconds(10)));
  PLUI_TEST_BOOL(process.HasFinished());
  PLUI_TEST_BOOL(process.WasCancelled());
  PLUI_TEST_BOOL(!bCalled);
}

PLUI_CREATE_SIMPLE_TEST(UiApp, DirectoryWatcher)
{
  plUiString sFolder(plUiFile::GetTempFolder("PlasmaUiAppTest"));
  plUiPath::Append(sFolder, "Watched");
  PLUI_TEST_BOOL(plUiFile::CreateDirectories(sFolder).Succeeded());

  plUiString sFile(sFolder);
  plUiPath::Append(sFile, "Changed.txt");
  plUiFile::RemoveFile(sFile).IgnoreResult();

  plUiTaskQueue queue;
  plUiArray<plUiDirectoryChange> changes;

  plUiDirectoryWatcher watcher(queue);
  watcher.SetChangesCallback([&](plUiSpan<const plUiDirectoryChange> batch) { plUiAppend(changes, batch); });
  PLUI_TEST_BOOL(watcher.Start(sFolder, plUiDirectoryWatch::Creates | plUiDirectoryWatch::Writes | plUiDirectoryWatch::Deletes).Succeeded());
  PLUI_TEST_BOOL(watcher.IsWatching());

  PLUI_TEST_BOOL(plUiFile::WriteText(sFile, "x").Succeeded());

  auto bSawFile = [&]() {
    for (const plUiDirectoryChange& change : changes)
    {
      if (plUiString8::EndsWithNoCase(change.m_sPath, "Changed.txt"))
        return true;
    }
    return false;
  };
  PLUI_TEST_BOOL(PumpUntil(queue, bSawFile, plUiTime::Seconds(5)));

  watcher.Stop();
  PLUI_TEST_BOOL(!watcher.IsWatching());
  plUiFile::RemoveFile(sFile).IgnoreResult();
}

namespace
{
  /// Runs options to the end and collects its stdout lines. Returns false when it did not start or finish in time.
  bool RunToEnd(plUiTaskQueue& ref_queue, const plUiProcessOptions& options, plUiArray<plUiString>& out_lines, std::int32_t& out_iExitCode)
  {
    bool bFinished = false;
    plUiProcess process(ref_queue);
    process.SetLineCallback([&](plUiStringView sLine, bool bStdErr) {
      if (!bStdErr)
        out_lines.emplace_back(sLine);
    });
    process.SetFinishedCallback([&](std::int32_t iCode, bool) {
      bFinished = true;
      out_iExitCode = iCode;
    });
    if (process.Start(options).Failed())
      return false;
    return PumpUntil(ref_queue, [&]() { return bFinished; });
  }

  bool HasChange(plUiSpan<const plUiDirectoryChange> changes, plUiStringView sPath, plUiDirectoryChangeAction action)
  {
    for (const plUiDirectoryChange& change : changes)
    {
      if (change.m_sPath == sPath && change.m_Action == action)
        return true;
    }
    return false;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessCommandLine)
{
  // Windows quoting, as CommandLineToArgvW splits it: quotes only where needed, backslashes doubled only before a quote.
  plUiProcessOptions options;
  options.m_sProcess = "C:/Program Files/tool.exe";
  options.m_Arguments = {"plain", "two words", "", "say \"hi\"", "C:\\dir\\", "a\\\\b"};
#if PLUI_PLATFORM_WINDOWS
  PLUI_TEST_STRING(plUiProcess::BuildCommandLine(options), "\"C:/Program Files/tool.exe\" plain \"two words\" \"\" \"say \\\"hi\\\"\" C:\\dir\\ a\\\\b");
  options.m_Arguments = {"ends in space\\"};
  PLUI_TEST_STRING(plUiProcess::BuildCommandLine(options), "\"C:/Program Files/tool.exe\" \"ends in space\\\\\"");
#else
  PLUI_TEST_STRING(plUiProcess::BuildCommandLine(options), "C:/Program Files/tool.exe plain two words  say \"hi\" C:\\dir\\ a\\\\b");
#endif
}

PLUI_CREATE_SIMPLE_TEST(UiApp, ProcessArgumentsAndFolder)
{
  plUiTaskQueue queue;

  plUiString sFolder(plUiFile::GetTempFolder("PlasmaUiAppTest"));
  plUiPath::Append(sFolder, "Work Folder");
  PLUI_TEST_BOOL(plUiFile::CreateDirectories(sFolder).Succeeded());

  // The working folder, and output whose last line has no line break.
  plUiProcessOptions options = MakeShell("cd&<nul set /p =tail", "pwd; printf tail");
  options.m_sWorkingDirectory = sFolder;
  plUiArray<plUiString> lines;
  std::int32_t iExitCode = -1;
  PLUI_TEST_BOOL(RunToEnd(queue, options, lines, iExitCode));
  if (PLUI_TEST_INT(lines.size(), 2))
  {
    plUiString sReported(lines[0]);
    plUiPath::MakeClean(sReported);
    PLUI_TEST_BOOL(plUiString8::EndsWithNoCase(sReported, "/Work Folder"));
    PLUI_TEST_STRING(lines[1], "tail");
  }

#if !PLUI_PLATFORM_WINDOWS
  // Each argument arrives as one, whatever it holds.
  lines.clear();
  options = plUiProcessOptions();
  options.m_sProcess = "sh"; // looked up on PATH
  options.m_Arguments = {"-c", "for a in \"$@\"; do echo \"[$a]\"; done", "sh", "two words", "", "say \"hi\"", "$HOME"};
  PLUI_TEST_BOOL(RunToEnd(queue, options, lines, iExitCode));
  PLUI_TEST_INT(iExitCode, 0);
  if (PLUI_TEST_INT(lines.size(), 4))
  {
    PLUI_TEST_STRING(lines[0], "[two words]");
    PLUI_TEST_STRING(lines[1], "[]");
    PLUI_TEST_STRING(lines[2], "[say \"hi\"]");
    PLUI_TEST_STRING(lines[3], "[$HOME]");
  }
#endif

  // A program that does not exist fails to start.
  plUiProcess missing(queue);
  options = plUiProcessOptions();
  options.m_sProcess = "plui-no-such-program-7f3a";
  PLUI_TEST_BOOL(missing.Start(options).Failed());
  PLUI_TEST_BOOL(!missing.IsRunning());
}

PLUI_CREATE_SIMPLE_TEST(UiApp, DirectoryWatcherSubfoldersAndRenames)
{
  plUiString sFolder(plUiFile::GetTempFolder("PlasmaUiAppTest"));
  plUiPath::Append(sFolder, "WatchedTree");
  std::error_code error;
  std::filesystem::remove_all(plUiFile::ToPath(sFolder), error);
  plUiString sSub(sFolder);
  plUiPath::Append(sSub, "Sub");
  PLUI_TEST_BOOL(plUiFile::CreateDirectories(sSub).Succeeded());

  plUiTaskQueue queue;
  plUiArray<plUiDirectoryChange> changes;
  plUiDirectoryWatcher watcher(queue);
  watcher.SetChangesCallback([&](plUiSpan<const plUiDirectoryChange> batch) { plUiAppend(changes, batch); });
  PLUI_TEST_BOOL(watcher.Start(sFolder, plUiDirectoryWatch::All).Succeeded());

  // A file in a folder that existed, then renamed.
  plUiString sOld(sSub);
  plUiPath::Append(sOld, "a.txt");
  plUiString sNew(sSub);
  plUiPath::Append(sNew, "b.txt");
  PLUI_TEST_BOOL(plUiFile::WriteText(sOld, "x").Succeeded());
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return HasChange(changes, "Sub/a.txt", plUiDirectoryChangeAction::Added); }, plUiTime::Seconds(5)));
  std::filesystem::rename(plUiFile::ToPath(sOld), plUiFile::ToPath(sNew), error);
  PLUI_TEST_BOOL(!error);
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return HasChange(changes, "Sub/b.txt", plUiDirectoryChangeAction::RenamedNewName); }, plUiTime::Seconds(5)));
  PLUI_TEST_BOOL(HasChange(changes, "Sub/a.txt", plUiDirectoryChangeAction::RenamedOldName));

  // A folder made while watching is watched too.
  plUiString sMade(sFolder);
  plUiPath::Append(sMade, "Made", "Deeper");
  PLUI_TEST_BOOL(plUiFile::CreateDirectories(sMade).Succeeded());
  plUiPath::Append(sMade, "c.txt");
  PLUI_TEST_BOOL(plUiFile::WriteText(sMade, "y").Succeeded());
  PLUI_TEST_BOOL(PumpUntil(queue, [&]() { return HasChange(changes, "Made/Deeper/c.txt", plUiDirectoryChangeAction::Added); }, plUiTime::Seconds(5)));

  bool bMadeIsFolder = false;
  for (const plUiDirectoryChange& change : changes)
    bMadeIsFolder |= change.m_sPath == "Made" && change.m_Action == plUiDirectoryChangeAction::Added && change.m_bDirectory;
  PLUI_TEST_BOOL(bMadeIsFolder);

  // Nothing arrives after Stop().
  watcher.Stop();
  changes.clear();
  plUiFile::RemoveFile(sNew).IgnoreResult();
  PumpUntil(queue, []() { return false; }, plUiTime::Milliseconds(200));
  PLUI_TEST_BOOL(changes.empty());

  std::filesystem::remove_all(plUiFile::ToPath(sFolder), error);
}
