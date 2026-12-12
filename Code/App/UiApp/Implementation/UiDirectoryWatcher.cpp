// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiBaseDLL.h>

// Directory watching needs the platform's watcher, which the web does not have.
#if PLUI_SUPPORTS_DIRECTORY_WATCHER

#  include <UiApp/UiDirectoryWatcher.h>
#  include <UiApp/UiTaskQueue.h>
#  include <UiBase/UiFile.h>
#  include <UiBase/UiLog.h>
#  include <UiBase/UiTime.h>

#  include <algorithm>
#  include <atomic>
#  include <thread>

#  if PLUI_PLATFORM_WINDOWS
#    include <UiBase/UiWindows.h>
#  else
#    include <cerrno>
#    include <poll.h>
#    include <sys/eventfd.h>
#    include <sys/inotify.h>
#    include <unistd.h>
#  endif

namespace
{
  /// How long a batch keeps collecting once the first change arrived: changes in a burst (a save that writes a temporary
  /// file and renames it, a folder being copied) arrive together, up to this long after the first.
  constexpr plUiDuration kBatchWindow = plUiTime::Milliseconds(50);
  constexpr plUiDuration kMaxBatchTime = plUiTime::Milliseconds(250);

  bool IsWanted(plUiDirectoryChangeAction action, plUiDirectoryWatch::Flags flags)
  {
    switch (action)
    {
      case plUiDirectoryChangeAction::Added:
        return (flags & plUiDirectoryWatch::Creates) != 0;
      case plUiDirectoryChangeAction::Removed:
        return (flags & plUiDirectoryWatch::Deletes) != 0;
      case plUiDirectoryChangeAction::Modified:
        return (flags & plUiDirectoryWatch::Writes) != 0;
      case plUiDirectoryChangeAction::RenamedOldName:
      case plUiDirectoryChangeAction::RenamedNewName:
        return (flags & plUiDirectoryWatch::Renames) != 0;
    }
    return false;
  }

#  if PLUI_PLATFORM_WINDOWS

  /// ReadDirectoryChangesExW on an overlapped folder handle, with an event that Interrupt() sets to end a wait.
  class NativeWatch
  {
  public:
    ~NativeWatch() { Close(); }

    plUiResult Open(plUiStringView sFolder, plUiDirectoryWatch::Flags flags)
    {
      m_Flags = flags;
      m_hDir = ::CreateFileW(plUiUtf8::ToWide(sFolder).c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
      if (m_hDir == INVALID_HANDLE_VALUE)
        return PLUI_FAILURE;

      m_hStop = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
      m_Overlapped.hEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
      if (m_hStop == nullptr || m_Overlapped.hEvent == nullptr)
        return PLUI_FAILURE;

      return Issue() ? PLUI_SUCCESS : PLUI_FAILURE;
    }

    /// Waits up to timeout for changes and appends them. Returns false when nothing arrived or Interrupt() was called.
    bool Read(plUiArray<plUiDirectoryChange>& ref_changes, plUiDuration timeout)
    {
      const DWORD uiTimeout = timeout == plUiDuration::max() ? INFINITE : static_cast<DWORD>(plUiTime::ToMilliseconds(timeout) + 0.5);
      const HANDLE handles[] = {m_Overlapped.hEvent, m_hStop};
      if (::WaitForMultipleObjects(2, handles, FALSE, uiTimeout) != WAIT_OBJECT_0)
        return false;

      DWORD uiBytes = 0;
      const bool bOk = ::GetOverlappedResult(m_hDir, &m_Overlapped, &uiBytes, FALSE) != FALSE;
      m_bPending = false;
      const std::size_t uiBefore = ref_changes.size();
      // Zero bytes: more changes arrived than the buffer holds, and Windows dropped them.
      if (bOk && uiBytes > 0)
        Parse(ref_changes);
      ::ResetEvent(m_Overlapped.hEvent);
      Issue();
      return ref_changes.size() > uiBefore;
    }

    void Interrupt() { ::SetEvent(m_hStop); }

    void Close()
    {
      if (m_bPending)
      {
        // The buffer must stay valid until Windows lets go of the read.
        ::CancelIoEx(m_hDir, &m_Overlapped);
        DWORD uiBytes = 0;
        ::GetOverlappedResult(m_hDir, &m_Overlapped, &uiBytes, TRUE);
        m_bPending = false;
      }
      if (m_hDir != INVALID_HANDLE_VALUE)
        ::CloseHandle(m_hDir);
      if (m_Overlapped.hEvent != nullptr)
        ::CloseHandle(m_Overlapped.hEvent);
      if (m_hStop != nullptr)
        ::CloseHandle(m_hStop);
      m_hDir = INVALID_HANDLE_VALUE;
      m_Overlapped.hEvent = nullptr;
      m_hStop = nullptr;
    }

  private:
    bool Issue()
    {
      DWORD uiFilter = 0;
      if (m_Flags & plUiDirectoryWatch::Writes)
        uiFilter |= FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;
      if (m_Flags & (plUiDirectoryWatch::Creates | plUiDirectoryWatch::Deletes | plUiDirectoryWatch::Renames))
        uiFilter |= FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME;

      const BOOL bSubtree = (m_Flags & plUiDirectoryWatch::Subdirectories) != 0;
      m_bPending = ::ReadDirectoryChangesExW(m_hDir, m_Buffer, sizeof(m_Buffer), bSubtree, uiFilter, nullptr, &m_Overlapped, nullptr, ReadDirectoryNotifyExtendedInformation) != FALSE;
      return m_bPending;
    }

    void Parse(plUiArray<plUiDirectoryChange>& ref_changes) const
    {
      const std::uint8_t* pEntry = m_Buffer;
      while (true)
      {
        const auto* pInfo = reinterpret_cast<const FILE_NOTIFY_EXTENDED_INFORMATION*>(pEntry);

        plUiDirectoryChangeAction action = plUiDirectoryChangeAction::Modified;
        bool bKnown = true;
        switch (pInfo->Action)
        {
          case FILE_ACTION_ADDED: action = plUiDirectoryChangeAction::Added; break;
          case FILE_ACTION_REMOVED: action = plUiDirectoryChangeAction::Removed; break;
          case FILE_ACTION_MODIFIED: action = plUiDirectoryChangeAction::Modified; break;
          case FILE_ACTION_RENAMED_OLD_NAME: action = plUiDirectoryChangeAction::RenamedOldName; break;
          case FILE_ACTION_RENAMED_NEW_NAME: action = plUiDirectoryChangeAction::RenamedNewName; break;
          default: bKnown = false; break;
        }

        if (bKnown && IsWanted(action, m_Flags))
        {
          plUiDirectoryChange& change = ref_changes.emplace_back();
          change.m_sPath = plUiUtf8::FromWide(std::wstring_view(pInfo->FileName, pInfo->FileNameLength / sizeof(wchar_t)));
          std::replace(change.m_sPath.begin(), change.m_sPath.end(), '\\', '/');
          change.m_Action = action;
          change.m_bDirectory = (pInfo->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        }

        if (pInfo->NextEntryOffset == 0)
          break;
        pEntry += pInfo->NextEntryOffset;
      }
    }

    HANDLE m_hDir = INVALID_HANDLE_VALUE;
    HANDLE m_hStop = nullptr;
    OVERLAPPED m_Overlapped = {};
    bool m_bPending = false;
    plUiDirectoryWatch::Flags m_Flags = 0;
    alignas(DWORD) std::uint8_t m_Buffer[64 * 1024];
  };

#  else

  /// inotify, with one watch per folder when watching subfolders, and an eventfd that Interrupt() signals to end a wait.
  class NativeWatch
  {
  public:
    ~NativeWatch() { Close(); }

    plUiResult Open(plUiStringView sFolder, plUiDirectoryWatch::Flags flags)
    {
      m_Flags = flags;
      m_sRoot = sFolder;
      while (m_sRoot.size() > 1 && m_sRoot.ends_with('/'))
        m_sRoot.pop_back();

      m_iInotify = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
      m_iStop = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
      if (m_iInotify < 0 || m_iStop < 0)
        return PLUI_FAILURE;

      // The root itself must be watchable; folders below that cannot be read are skipped.
      return AddWatch("", nullptr) ? PLUI_SUCCESS : PLUI_FAILURE;
    }

    bool Read(plUiArray<plUiDirectoryChange>& ref_changes, plUiDuration timeout)
    {
      const int iTimeout = timeout == plUiDuration::max() ? -1 : static_cast<int>(plUiTime::ToMilliseconds(timeout) + 0.5);
      pollfd fds[2] = {{m_iInotify, POLLIN, 0}, {m_iStop, POLLIN, 0}};
      if (::poll(fds, 2, iTimeout) <= 0 || (fds[1].revents & POLLIN) != 0)
        return false;

      const std::size_t uiBefore = ref_changes.size();
      alignas(inotify_event) char buffer[16 * 1024];
      while (true)
      {
        const ssize_t iRead = ::read(m_iInotify, buffer, sizeof(buffer));
        if (iRead <= 0)
          break; // EAGAIN: drained
        for (ssize_t i = 0; i < iRead;)
        {
          const auto* pEvent = reinterpret_cast<const inotify_event*>(buffer + i);
          Handle(*pEvent, ref_changes);
          i += static_cast<ssize_t>(sizeof(inotify_event) + pEvent->len);
        }
      }
      return ref_changes.size() > uiBefore;
    }

    void Interrupt()
    {
      const std::uint64_t uiOne = 1;
      [[maybe_unused]] const ssize_t iWritten = ::write(m_iStop, &uiOne, sizeof(uiOne));
    }

    void Close()
    {
      if (m_iInotify >= 0)
        ::close(m_iInotify); // also removes every watch
      if (m_iStop >= 0)
        ::close(m_iStop);
      m_iInotify = -1;
      m_iStop = -1;
      m_Folders.clear();
    }

  private:
    std::uint32_t GetMask() const
    {
      std::uint32_t uiMask = IN_ONLYDIR;
      if (m_Flags & plUiDirectoryWatch::Writes)
        uiMask |= IN_MODIFY;
      if (m_Flags & plUiDirectoryWatch::Creates)
        uiMask |= IN_CREATE;
      if (m_Flags & plUiDirectoryWatch::Deletes)
        uiMask |= IN_DELETE;
      if (m_Flags & plUiDirectoryWatch::Renames)
        uiMask |= IN_MOVED_FROM | IN_MOVED_TO;
      // New folders must be seen to be watched too.
      if (m_Flags & plUiDirectoryWatch::Subdirectories)
        uiMask |= IN_CREATE | IN_MOVED_TO;
      return uiMask;
    }

    plUiString ToAbsolute(plUiStringView sRelative) const
    {
      plUiString sPath(m_sRoot);
      plUiPath::Append(sPath, sRelative);
      return sPath;
    }

    /// Watches the folder sRelative (and, with Subdirectories, every folder below it). Entries found below a folder that
    /// appeared while watching are reported as Added into pAdded, since they may have been created before its watch was.
    bool AddWatch(plUiStringView sRelative, plUiArray<plUiDirectoryChange>* pAdded)
    {
      const int iWatch = ::inotify_add_watch(m_iInotify, ToAbsolute(sRelative).c_str(), GetMask());
      if (iWatch < 0)
        return false;
      m_Folders.insert_or_assign(iWatch, plUiString(sRelative));

      if ((m_Flags & plUiDirectoryWatch::Subdirectories) == 0)
        return true;

      std::error_code error;
      for (std::filesystem::directory_iterator it(plUiFile::ToPath(ToAbsolute(sRelative)), error), end; !error && it != end; it.increment(error))
      {
        const bool bDirectory = it->is_directory(error) && !it->is_symlink(error);
        plUiString sChild(sRelative);
        plUiPath::Append(sChild, plUiFile::FromPath(it->path().filename()));

        if (pAdded != nullptr && IsWanted(plUiDirectoryChangeAction::Added, m_Flags))
          pAdded->push_back({sChild, plUiDirectoryChangeAction::Added, bDirectory});
        if (bDirectory)
          AddWatch(sChild, pAdded);
      }
      return true;
    }

    void Handle(const inotify_event& event, plUiArray<plUiDirectoryChange>& ref_changes)
    {
      if ((event.mask & IN_IGNORED) != 0)
      {
        m_Folders.erase(event.wd); // the folder was removed or moved away
        return;
      }

      const plUiString* pFolder = plUiFind(m_Folders, event.wd);
      if (pFolder == nullptr || event.len == 0)
        return;

      plUiString sPath(*pFolder);
      plUiPath::Append(sPath, plUiStringView(event.name));
      const bool bDirectory = (event.mask & IN_ISDIR) != 0;

      auto report = [&](plUiDirectoryChangeAction action) {
        if (IsWanted(action, m_Flags))
          ref_changes.push_back({sPath, action, bDirectory});
      };

      if (event.mask & IN_CREATE)
        report(plUiDirectoryChangeAction::Added);
      if (event.mask & IN_DELETE)
        report(plUiDirectoryChangeAction::Removed);
      if (event.mask & IN_MODIFY)
        report(plUiDirectoryChangeAction::Modified);
      if (event.mask & IN_MOVED_FROM)
        report(plUiDirectoryChangeAction::RenamedOldName);
      if (event.mask & IN_MOVED_TO)
        report(plUiDirectoryChangeAction::RenamedNewName);

      if (bDirectory && (event.mask & (IN_CREATE | IN_MOVED_TO)) != 0 && (m_Flags & plUiDirectoryWatch::Subdirectories) != 0)
        AddWatch(sPath, &ref_changes);
    }

    int m_iInotify = -1;
    int m_iStop = -1;
    plUiDirectoryWatch::Flags m_Flags = 0;
    plUiString m_sRoot;
    plUiHashMap<int, plUiString> m_Folders; ///< watch descriptor -> folder relative to the root
  };

#  endif
} // namespace

/// State shared by plUiDirectoryWatcher, its thread and the tasks it posts. m_pOwner is only touched on the UI thread
/// and is cleared when the watch stops, so queued batches then do nothing.
struct plUiDirectoryWatcherShared : public std::enable_shared_from_this<plUiDirectoryWatcherShared>
{
  explicit plUiDirectoryWatcherShared(plUiTaskQueue& ref_queue)
    : m_Queue(ref_queue)
  {
  }

  /// The watch thread's loop. The thread only reaches the shared state through this object, which outlives it: Stop()
  /// joins the thread before letting go of its reference.
  void Run()
  {
    plUiArray<plUiDirectoryChange> batch;
    while (!m_bStop)
    {
      if (!m_Native.Read(batch, plUiDuration::max()))
        continue;

      // Collect the rest of the burst.
      const plUiTimePoint end = plUiTime::Now() + kMaxBatchTime;
      while (!m_bStop && plUiTime::Now() < end && m_Native.Read(batch, kBatchWindow))
      {
      }

      if (!batch.empty() && !m_bStop)
      {
        m_Queue.Post([pSelf = shared_from_this(), changes = std::move(batch)]() {
          if (pSelf->m_pOwner != nullptr)
            pSelf->m_pOwner->OnChangesDelivered(changes);
        });
        batch = {};
      }
    }
    m_Native.Close();
  }

  plUiTaskQueue& m_Queue;
  plUiDirectoryWatcher* m_pOwner = nullptr;
  NativeWatch m_Native;
  std::atomic<bool> m_bStop{false};
  std::thread m_Thread;
};

plUiDirectoryWatcher::plUiDirectoryWatcher(plUiTaskQueue& ref_queue)
  : m_Queue(ref_queue)
{
}

plUiDirectoryWatcher::~plUiDirectoryWatcher()
{
  Stop();
}

plUiResult plUiDirectoryWatcher::Start(plUiStringView sAbsoluteFolder, plUiDirectoryWatch::Flags whatToWatch)
{
  Stop();

  std::shared_ptr<plUiDirectoryWatcherShared> pShared = std::make_shared<plUiDirectoryWatcherShared>(m_Queue);
  if (pShared->m_Native.Open(sAbsoluteFolder, whatToWatch).Failed())
  {
    plUiLog::Error("plUiDirectoryWatcher: Could not watch '{}'.", sAbsoluteFolder);
    return PLUI_FAILURE;
  }

  pShared->m_pOwner = this;
  pShared->m_Thread = std::thread([pState = pShared.get()]() { pState->Run(); });
  m_pShared = pShared;
  return PLUI_SUCCESS;
}

void plUiDirectoryWatcher::SetChangesCallback(ChangesCallback onChanges)
{
  PLUI_ASSERT(m_pShared == nullptr || onChanges == nullptr, "plUiDirectoryWatcher: set the changes callback before Start(); while watching it can only be cleared.");
  m_OnChanges = std::move(onChanges);
}

void plUiDirectoryWatcher::Stop()
{
  if (m_pShared == nullptr)
    return;

  m_pShared->m_bStop.store(true);
  m_pShared->m_Native.Interrupt();
  m_pShared->m_Thread.join();
  m_pShared->m_pOwner = nullptr;
  m_pShared.reset();
}

void plUiDirectoryWatcher::OnChangesDelivered(plUiSpan<const plUiDirectoryChange> changes)
{
  if (m_OnChanges != nullptr)
    m_OnChanges(changes);
}

#endif
