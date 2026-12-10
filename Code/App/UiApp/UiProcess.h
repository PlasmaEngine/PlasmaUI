// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiString.h>
#include <UiApp/UiAppDLL.h>

#include <memory>

#if PLUI_SUPPORTS_PROCESSES

class plUiTaskQueue;
struct plUiProcessShared;

/// \brief What plUiProcess::Start runs.
struct plUiProcessOptions
{
  /// The program: a path, or a name looked up on PATH.
  plUiString m_sProcess;

  /// The arguments after the program name, each passed as one argument. On Windows they are quoted the way the C runtime
  /// splits a command line (CommandLineToArgvW), so a program that parses its command line differently, such as cmd.exe,
  /// should get its command as one argument without quotes of its own.
  plUiArray<plUiString> m_Arguments;

  /// The folder the process starts in. Empty: the app's current folder.
  plUiString m_sWorkingDirectory;

  /// Windows: starts console programs without a console window.
  bool m_bHideConsoleWindow = true;
};

/// \brief Runs a child process and delivers its output lines and its exit to the UI thread.
///
/// Output is read on background threads and posted to a plUiTaskQueue (plUiApp::GetTaskQueue()), so m_OnLine and
/// m_OnFinished run on the thread that runs the queue, in order: every line before the finish. The process and every
/// process it starts run in a Win32 job on Windows and in a process group of their own on Linux, so Cancel() ends the
/// whole tree. Destroying a running plUiProcess cancels it.
///
/// Only on platforms with child processes (PLUI_SUPPORTS_PROCESSES): not in the browser.
class PLUI_APP_API plUiProcess
{
  PLUI_DISALLOW_COPY_AND_ASSIGN(plUiProcess);

public:
  explicit plUiProcess(plUiTaskQueue& ref_queue);
  ~plUiProcess();

  /// One line of output without its line break. bStdErr is true for lines from stderr.
  plUiFunction<void(plUiStringView sLine, bool bStdErr)> m_OnLine;

  /// The process ended. bCancelled is true when Cancel() ended it. A process ended by a signal on Linux reports the
  /// negative signal number.
  plUiFunction<void(std::int32_t iExitCode, bool bCancelled)> m_OnFinished;

  /// Starts the process. Fails while a process is running or when the program cannot be started.
  plUiResult Start(const plUiProcessOptions& options);

  /// Kills the process and everything it started. m_OnFinished still follows, with bCancelled set.
  void Cancel();

  /// True from Start() until m_OnFinished has been delivered.
  bool IsRunning() const { return m_bRunning; }

  /// The exit code of the last finished process, -0xFFFF before one finished.
  std::int32_t GetExitCode() const { return m_iExitCode; }

  bool WasCancelled() const { return m_bCancelled; }

  /// The Windows command line for options: the program and each argument, quoted where needed.
  static plUiString BuildCommandLine(const plUiProcessOptions& options);

private:
  friend struct plUiProcessShared;

  void OnLineDelivered(plUiStringView sLine, bool bStdErr);
  void OnFinishedDelivered(std::int32_t iExitCode);
  void JoinWorker();

  plUiTaskQueue& m_Queue;
  std::shared_ptr<plUiProcessShared> m_pShared;
  bool m_bRunning = false;
  bool m_bCancelled = false;
  std::int32_t m_iExitCode = -0xFFFF;
};

#endif
