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
/// Output is read on background threads and posted to a plUiTaskQueue (plUiApp::GetTaskQueue()), so the line and finished
/// callbacks run on the thread that runs the queue, in order: every line before the finish. The process and every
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

  /// What GetExitCode() returns while no process has finished since the last Start().
  static constexpr std::int32_t InvalidExitCode = -0xFFFF;

  /// One line of output without its line break. bStdErr is true for lines from stderr.
  using LineCallback = plUiFunction<void(plUiStringView sLine, bool bStdErr)>;

  /// The process ended. bCancelled is true when Cancel() ended it. A process ended by a signal on Linux reports the
  /// negative signal number.
  using FinishedCallback = plUiFunction<void(std::int32_t iExitCode, bool bCancelled)>;

  /// Sets the callback for each line of output. Set it before Start(): while a process is running it can only be
  /// cleared (an empty function), so an owner can detach before it cancels.
  void SetLineCallback(LineCallback onLine);

  /// Sets the callback for the end of the process. Set it before Start(): while a process is running it can only be
  /// cleared (an empty function), so an owner can detach before it cancels.
  void SetFinishedCallback(FinishedCallback onFinished);

  /// Starts the process. Fails while a process is running or when the program cannot be started.
  plUiResult Start(const plUiProcessOptions& options);

  /// Kills the process and everything it started. The finished callback still follows, with bCancelled set.
  void Cancel();

  /// True from Start() until the finished callback has been delivered.
  bool IsRunning() const { return m_bRunning; }

  /// True once the process started by the last Start() has finished and GetExitCode() holds its exit code.
  bool HasFinished() const { return m_bFinished; }

  /// The exit code of the last finished process, InvalidExitCode until HasFinished().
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
  LineCallback m_OnLine;
  FinishedCallback m_OnFinished;
  bool m_bRunning = false;
  bool m_bFinished = false;
  bool m_bCancelled = false;
  std::int32_t m_iExitCode = InvalidExitCode;
};

#endif
