// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiBaseDLL.h>

// Child processes need the platform's process support, which the web does not have.
#if PLUI_SUPPORTS_PROCESSES

#  include <UiApp/UiProcess.h>
#  include <UiApp/UiTaskQueue.h>
#  include <UiBase/UiLog.h>

#  include <mutex>
#  include <thread>

#  if PLUI_PLATFORM_WINDOWS
#    include <UiBase/UiWindows.h>
#  else
#    include <cerrno>
#    include <csignal>
#    include <fcntl.h>
#    include <spawn.h>
#    include <sys/wait.h>
#    include <unistd.h>

extern char** environ;
#  endif

namespace
{
#  if PLUI_PLATFORM_WINDOWS
  using NativePipe = HANDLE;
  constexpr NativePipe kNoPipe = nullptr;

  void ClosePipe(NativePipe& ref_pipe)
  {
    if (ref_pipe != kNoPipe)
      ::CloseHandle(ref_pipe);
    ref_pipe = kNoPipe;
  }

  /// Reads up to uiSize bytes. Returns 0 at the end of the output.
  std::size_t ReadPipe(NativePipe pipe, char* pBuffer, std::size_t uiSize)
  {
    DWORD uiRead = 0;
    if (::ReadFile(pipe, pBuffer, static_cast<DWORD>(uiSize), &uiRead, nullptr) == FALSE)
      return 0; // ERROR_BROKEN_PIPE: every writer has closed its end
    return uiRead;
  }
#  else
  using NativePipe = int;
  constexpr NativePipe kNoPipe = -1;

  void ClosePipe(NativePipe& ref_pipe)
  {
    if (ref_pipe != kNoPipe)
      ::close(ref_pipe);
    ref_pipe = kNoPipe;
  }

  std::size_t ReadPipe(NativePipe pipe, char* pBuffer, std::size_t uiSize)
  {
    while (true)
    {
      const ssize_t iRead = ::read(pipe, pBuffer, uiSize);
      if (iRead >= 0)
        return static_cast<std::size_t>(iRead);
      if (errno != EINTR)
        return 0;
    }
  }
#  endif
} // namespace

/// State shared by plUiProcess, its reader threads and the tasks they post.
///
/// Tasks hold a reference, so it outlives the plUiProcess when tasks are still queued; m_pOwner is cleared when the
/// plUiProcess goes away and tasks then do nothing. m_pOwner is only touched on the UI thread.
struct plUiProcessShared : public std::enable_shared_from_this<plUiProcessShared>
{
  explicit plUiProcessShared(plUiTaskQueue& ref_queue)
    : m_Queue(ref_queue)
  {
  }

  ~plUiProcessShared()
  {
    ClosePipe(m_StdOut);
    ClosePipe(m_StdErr);
#  if PLUI_PLATFORM_WINDOWS
    if (m_hProcess != nullptr)
      ::CloseHandle(m_hProcess);
    // Closing the job kills anything that is still running in it.
    if (m_hJob != nullptr)
      ::CloseHandle(m_hJob);
#  endif
  }

  void PostLine(plUiString&& sLine, bool bStdErr)
  {
    if (sLine.ends_with('\r'))
      sLine.pop_back();

    m_Queue.Post([pSelf = shared_from_this(), sText = std::move(sLine), bStdErr]() {
      if (pSelf->m_pOwner != nullptr)
        pSelf->m_pOwner->OnLineDelivered(sText, bStdErr);
    });
  }

  /// Reads one pipe to its end and posts each line.
  void ReadLines(NativePipe pipe, bool bStdErr)
  {
    plUiString sPending;
    char buffer[4096];
    while (const std::size_t uiRead = ReadPipe(pipe, buffer, sizeof(buffer)))
    {
      std::size_t uiStart = 0;
      for (std::size_t i = 0; i < uiRead; ++i)
      {
        if (buffer[i] != '\n')
          continue;
        sPending.append(buffer + uiStart, i - uiStart);
        PostLine(std::move(sPending), bStdErr);
        sPending.clear();
        uiStart = i + 1;
      }
      sPending.append(buffer + uiStart, uiRead - uiStart);
    }

    if (!sPending.empty())
      PostLine(std::move(sPending), bStdErr);
  }

  /// Waits for the process to end and returns its exit code. Linux: the process is reaped under m_Mutex, so Cancel()
  /// never signals a process group whose leader has been reaped (and whose id may be reused).
  std::int32_t WaitForExit()
  {
#  if PLUI_PLATFORM_WINDOWS
    ::WaitForSingleObject(m_hProcess, INFINITE);
    DWORD uiCode = 0;
    ::GetExitCodeProcess(m_hProcess, &uiCode);
    return static_cast<std::int32_t>(uiCode);
#  else
    siginfo_t info = {};
    while (::waitid(P_PID, static_cast<id_t>(m_Pid), &info, WEXITED | WNOWAIT) != 0 && errno == EINTR)
    {
    }

    int iStatus = 0;
    {
      std::lock_guard lock(m_Mutex);
      while (::waitpid(m_Pid, &iStatus, 0) < 0 && errno == EINTR)
      {
      }
      m_bReaped = true;
    }

    if (WIFEXITED(iStatus))
      return WEXITSTATUS(iStatus);
    if (WIFSIGNALED(iStatus))
      return -WTERMSIG(iStatus);
    return -1;
#  endif
  }

  /// The worker thread's body: reads both pipes to their end, then waits for the exit, so every line is posted before
  /// the finish. The thread only reaches the shared state through this object, which outlives it: the owner joins the
  /// thread before letting go of its reference.
  void Run()
  {
    std::thread errReader([this]() { ReadLines(m_StdErr, true); });
    ReadLines(m_StdOut, false);
    errReader.join();

    const std::int32_t iExitCode = WaitForExit();
    m_Queue.Post([pSelf = shared_from_this(), iExitCode]() {
      if (pSelf->m_pOwner != nullptr)
        pSelf->m_pOwner->OnFinishedDelivered(iExitCode);
    });
  }

  void Kill()
  {
#  if PLUI_PLATFORM_WINDOWS
    if (m_hJob != nullptr)
      ::TerminateJobObject(m_hJob, 1);
    else
      ::TerminateProcess(m_hProcess, 1);
#  else
    std::lock_guard lock(m_Mutex);
    if (!m_bReaped)
      ::kill(-m_Pid, SIGKILL); // the child leads its own process group, which holds the processes it starts
#  endif
  }

  void Join()
  {
    if (m_Worker.joinable())
      m_Worker.join();
  }

  plUiTaskQueue& m_Queue;
  plUiProcess* m_pOwner = nullptr;
  NativePipe m_StdOut = kNoPipe;
  NativePipe m_StdErr = kNoPipe;
#  if PLUI_PLATFORM_WINDOWS
  HANDLE m_hProcess = nullptr;
  HANDLE m_hJob = nullptr;
#  else
  pid_t m_Pid = -1;
  std::mutex m_Mutex;
  bool m_bReaped = false;
#  endif
  std::thread m_Worker;
};

namespace
{
#  if PLUI_PLATFORM_WINDOWS
  /// Appends sArg quoted so CommandLineToArgvW and the C runtime read it back unchanged: backslashes are only special
  /// before a quote, where they are doubled.
  void AppendQuotedArgument(std::wstring& ref_sCmd, const std::wstring& sArg)
  {
    if (!sArg.empty() && sArg.find_first_of(L" \t\n\v\"") == std::wstring::npos)
    {
      ref_sCmd += sArg;
      return;
    }

    ref_sCmd += L'"';
    std::size_t uiBackslashes = 0;
    for (const wchar_t c : sArg)
    {
      if (c == L'\\')
      {
        ++uiBackslashes;
        continue;
      }
      // Backslashes before a quote are doubled, and the quote itself escaped.
      ref_sCmd.append(c == L'"' ? uiBackslashes * 2 + 1 : uiBackslashes, L'\\');
      uiBackslashes = 0;
      ref_sCmd += c;
    }
    // Backslashes before the closing quote are doubled so they do not escape it.
    ref_sCmd.append(uiBackslashes * 2, L'\\');
    ref_sCmd += L'"';
  }

  std::wstring BuildWideCommandLine(const plUiProcessOptions& options)
  {
    std::wstring sCmd;
    AppendQuotedArgument(sCmd, plUiUtf8::ToWide(options.m_sProcess));
    for (const plUiString& sArg : options.m_Arguments)
    {
      sCmd += L' ';
      AppendQuotedArgument(sCmd, plUiUtf8::ToWide(sArg));
    }
    return sCmd;
  }

  plUiResult Launch(const plUiProcessOptions& options, plUiProcessShared& ref_shared)
  {
    // The job kills the whole process tree on Cancel() and when its handle closes.
    ref_shared.m_hJob = ::CreateJobObjectW(nullptr, nullptr);
    if (ref_shared.m_hJob != nullptr)
    {
      JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
      info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
      ::SetInformationJobObject(ref_shared.m_hJob, JobObjectExtendedLimitInformation, &info, sizeof(info));
    }

    SECURITY_ATTRIBUTES inherit = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE hOutWrite = nullptr;
    HANDLE hErrWrite = nullptr;
    HANDLE hNul = ::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
    const bool bPipes = ::CreatePipe(&ref_shared.m_StdOut, &hOutWrite, &inherit, 0) && ::CreatePipe(&ref_shared.m_StdErr, &hErrWrite, &inherit, 0);

    auto closeChildEnds = [&]() {
      ClosePipe(hOutWrite);
      ClosePipe(hErrWrite);
      if (hNul != INVALID_HANDLE_VALUE)
        ::CloseHandle(hNul);
    };

    if (!bPipes || hNul == INVALID_HANDLE_VALUE)
    {
      closeChildEnds();
      return PLUI_FAILURE;
    }

    // Our read ends stay here.
    ::SetHandleInformation(ref_shared.m_StdOut, HANDLE_FLAG_INHERIT, 0);
    ::SetHandleInformation(ref_shared.m_StdErr, HANDLE_FLAG_INHERIT, 0);

    // The child inherits only its three standard handles, not every inheritable handle the app has open; another
    // process started at the same moment would otherwise hold these pipes open.
    HANDLE inherited[] = {hNul, hOutWrite, hErrWrite};
    SIZE_T uiAttrSize = 0;
    ::InitializeProcThreadAttributeList(nullptr, 1, 0, &uiAttrSize);
    plUiArray<std::uint8_t> attrStorage(uiAttrSize);
    auto* pAttrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrStorage.data());
    const bool bAttrs = ::InitializeProcThreadAttributeList(pAttrs, 1, 0, &uiAttrSize) &&
                        ::UpdateProcThreadAttribute(pAttrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr);

    STARTUPINFOEXW startup = {};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = hNul;
    startup.StartupInfo.hStdOutput = hOutWrite;
    startup.StartupInfo.hStdError = hErrWrite;
    startup.lpAttributeList = bAttrs ? pAttrs : nullptr;

    // Suspended, so it is in the job before it can start processes of its own.
    DWORD uiFlags = CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT;
    if (bAttrs)
      uiFlags |= EXTENDED_STARTUPINFO_PRESENT;
    if (options.m_bHideConsoleWindow)
      uiFlags |= CREATE_NO_WINDOW;

    std::wstring sCmd = BuildWideCommandLine(options);
    const std::wstring sDir = plUiUtf8::ToWide(options.m_sWorkingDirectory);
    PROCESS_INFORMATION info = {};
    const BOOL bCreated = ::CreateProcessW(nullptr, sCmd.data(), nullptr, nullptr, TRUE, uiFlags, nullptr, sDir.empty() ? nullptr : sDir.c_str(), &startup.StartupInfo, &info);

    if (bAttrs)
      ::DeleteProcThreadAttributeList(pAttrs);
    // The child has its copies; with ours closed, the pipes end when the child's do.
    closeChildEnds();

    if (bCreated == FALSE)
      return PLUI_FAILURE;

    if (ref_shared.m_hJob != nullptr && ::AssignProcessToJobObject(ref_shared.m_hJob, info.hProcess) == FALSE)
    {
      plUiLog::Warning("plUiProcess: '{}' runs outside a job; Cancel() only ends the process itself.", options.m_sProcess);
      ::CloseHandle(ref_shared.m_hJob);
      ref_shared.m_hJob = nullptr;
    }

    ref_shared.m_hProcess = info.hProcess;
    ::ResumeThread(info.hThread);
    ::CloseHandle(info.hThread);
    return PLUI_SUCCESS;
  }
#  else
  plUiResult Launch(const plUiProcessOptions& options, plUiProcessShared& ref_shared)
  {
    int outPipe[2] = {-1, -1};
    int errPipe[2] = {-1, -1};
    if (::pipe2(outPipe, O_CLOEXEC) != 0 || ::pipe2(errPipe, O_CLOEXEC) != 0)
    {
      ClosePipe(outPipe[0]);
      ClosePipe(outPipe[1]);
      return PLUI_FAILURE;
    }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    // dup2 clears O_CLOEXEC on the copies, so the child keeps exactly these and the other ends close at exec.
    posix_spawn_file_actions_adddup2(&actions, outPipe[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, errPipe[1], STDERR_FILENO);
    if (!options.m_sWorkingDirectory.empty())
      posix_spawn_file_actions_addchdir_np(&actions, options.m_sWorkingDirectory.c_str());

    // A process group of its own (group id = its pid), which the processes it starts join, so Cancel() reaches them.
    posix_spawnattr_t attrs;
    posix_spawnattr_init(&attrs);
    posix_spawnattr_setflags(&attrs, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attrs, 0);

    plUiArray<char*> argv;
    argv.push_back(const_cast<char*>(options.m_sProcess.c_str()));
    for (const plUiString& sArg : options.m_Arguments)
      argv.push_back(const_cast<char*>(sArg.c_str()));
    argv.push_back(nullptr);

    pid_t pid = -1;
    const int iError = ::posix_spawnp(&pid, options.m_sProcess.c_str(), &actions, &attrs, argv.data(), environ);

    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attrs);
    ClosePipe(outPipe[1]);
    ClosePipe(errPipe[1]);

    if (iError != 0)
    {
      ClosePipe(outPipe[0]);
      ClosePipe(errPipe[0]);
      return PLUI_FAILURE;
    }

    ref_shared.m_StdOut = outPipe[0];
    ref_shared.m_StdErr = errPipe[0];
    ref_shared.m_Pid = pid;
    return PLUI_SUCCESS;
  }
#  endif
} // namespace

plUiString plUiProcess::BuildCommandLine(const plUiProcessOptions& options)
{
#  if PLUI_PLATFORM_WINDOWS
  return plUiUtf8::FromWide(BuildWideCommandLine(options));
#  else
  plUiString sCmd(options.m_sProcess);
  for (const plUiString& sArg : options.m_Arguments)
  {
    sCmd += ' ';
    sCmd += sArg;
  }
  return sCmd;
#  endif
}

plUiProcess::plUiProcess(plUiTaskQueue& ref_queue)
  : m_Queue(ref_queue)
{
}

plUiProcess::~plUiProcess()
{
  Cancel();

  if (m_pShared != nullptr)
  {
    // Tasks that are still queued keep the shared state alive but no longer reach this object.
    m_pShared->Join();
    m_pShared->m_pOwner = nullptr;
    m_pShared.reset();
  }
}

plUiResult plUiProcess::Start(const plUiProcessOptions& options)
{
  if (m_bRunning)
    return PLUI_FAILURE;

  JoinWorker();

  std::shared_ptr<plUiProcessShared> pShared = std::make_shared<plUiProcessShared>(m_Queue);
  if (Launch(options, *pShared).Failed())
  {
    plUiLog::Error("plUiProcess: Could not start '{}'.", options.m_sProcess);
    return PLUI_FAILURE;
  }

  pShared->m_pOwner = this;
  m_pShared = pShared;
  m_bRunning = true;
  m_bFinished = false;
  m_bCancelled = false;
  m_iExitCode = InvalidExitCode;

  plUiProcessShared* pRaw = pShared.get();
  pRaw->m_Worker = std::thread([pRaw]() { pRaw->Run(); });
  return PLUI_SUCCESS;
}

void plUiProcess::SetLineCallback(LineCallback onLine)
{
  PLUI_ASSERT(!m_bRunning || onLine == nullptr, "plUiProcess: set the line callback before Start(); while running it can only be cleared.");
  m_OnLine = std::move(onLine);
}

void plUiProcess::SetFinishedCallback(FinishedCallback onFinished)
{
  PLUI_ASSERT(!m_bRunning || onFinished == nullptr, "plUiProcess: set the finished callback before Start(); while running it can only be cleared.");
  m_OnFinished = std::move(onFinished);
}

void plUiProcess::Cancel()
{
  if (!m_bRunning || m_pShared == nullptr)
    return;

  m_bCancelled = true;
  m_pShared->Kill();
}

void plUiProcess::OnLineDelivered(plUiStringView sLine, bool bStdErr)
{
  if (m_OnLine != nullptr)
    m_OnLine(sLine, bStdErr);
}

void plUiProcess::OnFinishedDelivered(std::int32_t iExitCode)
{
  // The worker posted this as its last act, so joining here is short.
  m_iExitCode = iExitCode;
  m_bRunning = false;
  m_bFinished = true;
  JoinWorker();

  if (m_OnFinished != nullptr)
    m_OnFinished(iExitCode, m_bCancelled);
}

void plUiProcess::JoinWorker()
{
  if (m_pShared == nullptr)
    return;

  m_pShared->Join();

  if (!m_bRunning)
  {
    m_pShared->m_pOwner = nullptr;
    m_pShared.reset();
  }
}

#endif
