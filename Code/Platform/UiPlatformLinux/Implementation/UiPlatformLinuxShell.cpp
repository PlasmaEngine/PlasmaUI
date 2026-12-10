// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiBase/UiFile.h>
#include <atomic>
#include <UiPlatformLinux/Implementation/UiLinuxDBus.h>
#include <UiPlatformLinux/UiLinuxEventSource.h>
#include <UiPlatformLinux/UiPlatformShell.h>
#include <UiPlatformLinux/UiPlatformWindow.h>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace
{
  constexpr const char* kPortalBus = "org.freedesktop.portal.Desktop";
  constexpr const char* kPortalPath = "/org/freedesktop/portal/desktop";
  constexpr int kPortalCallTimeoutMs = 3000;

  // --- Child processes ---

  bool IsExecutableInPath(plUiStringView sName)
  {
    plUiString sPathList(plUiEnvironment::GetVariable("PATH", "/usr/bin:/bin"));
    plUiSmallArray<plUiStringView, 16> dirs;
    plUiSplit(std::string_view(sPathList.c_str(), sPathList.size()), dirs, {":"});
    for (plUiStringView sDir : dirs)
    {
      plUiString sCandidate(sDir);
      plUiPath::Append(sCandidate, sName);
      if (access(sCandidate.c_str(), X_OK) == 0)
        return true;
    }
    return false;
  }

  /// Builds a null-terminated argv whose strings live as long as the object.
  struct ArgList
  {
    plUiSmallArray<plUiString, 16> m_Args;
    plUiSmallArray<char*, 17> m_Pointers;

    ArgList& Add(plUiStringView sArg)
    {
      m_Args.emplace_back(sArg);
      return *this;
    }

    char** Get()
    {
      m_Pointers.clear();
      for (plUiString& s : m_Args)
        m_Pointers.push_back(const_cast<char*>(s.c_str()));
      m_Pointers.push_back(nullptr);
      return m_Pointers.data();
    }
  };

  /// Runs a program, waits for it and returns its exit code, or -1 when it could not start. Collects its standard
  /// output into out_sOutput when given.
  int RunAndWait(ArgList& ref_args, plUiString* out_pOutput)
  {
    int pipeFds[2] = {-1, -1};
    if (out_pOutput != nullptr && pipe2(pipeFds, O_CLOEXEC) != 0)
      return -1;

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    if (out_pOutput != nullptr)
      posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

    pid_t pid = 0;
    const int iSpawn = posix_spawnp(&pid, ref_args.m_Args[0].c_str(), &actions, nullptr, ref_args.Get(), environ);
    posix_spawn_file_actions_destroy(&actions);

    if (out_pOutput != nullptr)
    {
      close(pipeFds[1]);
      if (iSpawn == 0)
      {
        char buffer[4096];
        ssize_t iRead = 0;
        while ((iRead = read(pipeFds[0], buffer, sizeof(buffer))) > 0 || (iRead < 0 && errno == EINTR))
        {
          if (iRead > 0)
            out_pOutput->append(plUiStringView(buffer, static_cast<std::uint32_t>(iRead)));
        }
      }
      close(pipeFds[0]);
    }

    if (iSpawn != 0)
      return -1;

    int iStatus = 0;
    while (waitpid(pid, &iStatus, 0) < 0 && errno == EINTR)
    {
    }
    return WIFEXITED(iStatus) ? WEXITSTATUS(iStatus) : -1;
  }

  /// Starts a program that outlives the call, such as xdg-open handing a URL to a browser. Its intermediate parent
  /// exits at once, so no zombie is left behind.
  plUiResult SpawnDetached(ArgList& ref_args)
  {
    if (!IsExecutableInPath(ref_args.m_Args[0]))
      return PLUI_FAILURE;

    char** ppArgv = ref_args.Get();
    const pid_t pid = fork();
    if (pid < 0)
      return PLUI_FAILURE;

    if (pid == 0)
    {
      // Only async-signal-safe calls between fork and exec.
      setsid();
      if (fork() == 0)
      {
        const int iNull = open("/dev/null", O_RDWR);
        if (iNull >= 0)
        {
          dup2(iNull, STDIN_FILENO);
          dup2(iNull, STDOUT_FILENO);
          dup2(iNull, STDERR_FILENO);
        }
        execvp(ppArgv[0], ppArgv);
      }
      _exit(0);
    }

    int iStatus = 0;
    while (waitpid(pid, &iStatus, 0) < 0 && errno == EINTR)
    {
    }
    return PLUI_SUCCESS;
  }

  // --- Portal ---

  /// The portal's settings and request signals arrive on the session bus. This source puts the bus into every window's
  /// event wait and reports colour scheme changes to the windows.
  class PortalEvents final : public plUiLinuxEventSource
  {
  public:
    static PortalEvents& Get()
    {
      static PortalEvents s_Events;
      return s_Events;
    }

    /// Subscribes to SettingChanged once, then keeps the bus in the windows' waits.
    void Start()
    {
      if (m_bStarted)
        return;
      m_bStarted = true;

      const plUiDBus::Api* pApi = plUiDBus::GetApi();
      DBusConnection* pBus = plUiDBus::GetSessionBus();
      if (pApi == nullptr || pBus == nullptr)
        return;

      plUiDBus::Error error;
      pApi->error_init(&error);
      pApi->bus_add_match(pBus, "type='signal',interface='org.freedesktop.portal.Settings',member='SettingChanged'", &error);
      if (pApi->error_is_set(&error))
      {
        pApi->error_free(&error);
        return;
      }

      plUiLinuxEventSource::Register(this);
    }

    int GetFileDescriptor() const override
    {
      DBusConnection* pBus = plUiDBus::GetSessionBus();
      int iFd = -1;
      if (pBus == nullptr || !plUiDBus::GetApi()->connection_get_unix_fd(pBus, &iFd))
        return -1;
      return iFd;
    }

    bool HasPendingEvents() const override
    {
      DBusConnection* pBus = plUiDBus::GetSessionBus();
      return pBus != nullptr && plUiDBus::GetApi()->connection_get_dispatch_status(pBus) == 0; // DBUS_DISPATCH_DATA_REMAINS
    }

    void Dispatch(plUiWindowEvents& ref_events) override
    {
      plUiDBus::DispatchPending(std::bind_front(&PortalEvents::HandleMessage, this));

      // Every window hears of a change once.
      if (m_uiThemeSerial != 0 && !plUiContains(m_Notified, &ref_events))
      {
        m_Notified.push_back(&ref_events);
        ref_events.m_bSystemThemeChanged = true;
      }
    }

    /// Handles a message taken off the bus, wherever it was read.
    void HandleMessage(DBusMessage* pMessage)
    {
      const plUiDBus::Api* pApi = plUiDBus::GetApi();
      if (!pApi->message_is_signal(pMessage, "org.freedesktop.portal.Settings", "SettingChanged"))
        return;

      plUiDBus::Iter args;
      if (!pApi->message_iter_init(pMessage, &args))
        return;

      plUiString sNamespace;
      plUiString sKey;
      if (!plUiDBus::ReadString(args, sNamespace) || !pApi->message_iter_next(&args) || !plUiDBus::ReadString(args, sKey) || !pApi->message_iter_next(&args))
        return;

      // Contrast and animations change what GetDisplaySettings() returns, so they count as a theme change too.
      const bool bContrast = sNamespace == "org.freedesktop.appearance" && sKey == "contrast";
      const bool bAnimations = sNamespace == "org.gnome.desktop.interface" && sKey == "enable-animations";
      if (bContrast || bAnimations)
      {
        ++m_uiThemeSerial;
        m_Notified.clear();
        return;
      }

      if (sNamespace != "org.freedesktop.appearance" || sKey != "color-scheme")
        return;

      plUiDBus::Iter value = plUiDBus::UnwrapVariants(args);
      std::uint32_t uiScheme = 0;
      if (plUiDBus::ReadUInt32(value, uiScheme))
      {
        m_uiColorScheme = uiScheme;
        m_bKnown = true;
        ++m_uiThemeSerial;
        m_Notified.clear();
      }
    }

    bool m_bStarted = false;
    bool m_bKnown = false;
    std::uint32_t m_uiColorScheme = 0; ///< 0 no preference, 1 dark, 2 light
    std::uint32_t m_uiThemeSerial = 0;
    plUiSmallArray<plUiWindowEvents*, 4> m_Notified;
  };

  /// Reads one value of the settings portal into fnRead; false when there is no portal or no such setting.
  template <typename Fn>
  bool ReadPortalSetting(const char* szNamespace, const char* szKey, Fn fnRead)
  {
    const plUiDBus::Api* pApi = plUiDBus::GetApi();
    if (pApi == nullptr || plUiDBus::GetSessionBus() == nullptr)
      return false;

    // ReadOne (version 2) returns the value; the older Read wraps it in a second variant. UnwrapVariants takes both.
    for (const char* szMethod : {"ReadOne", "Read"})
    {
      DBusMessage* pCall = pApi->message_new_method_call(kPortalBus, kPortalPath, "org.freedesktop.portal.Settings", szMethod);
      plUiDBus::Iter args;
      pApi->message_iter_init_append(pCall, &args);
      plUiDBus::AppendString(args, szNamespace);
      plUiDBus::AppendString(args, szKey);

      plUiString sError;
      DBusMessage* pReply = plUiDBus::Call(pCall, kPortalCallTimeoutMs, &sError);
      pApi->message_unref(pCall);
      if (pReply == nullptr)
      {
        if (sError == "org.freedesktop.DBus.Error.UnknownMethod")
          continue;
        return false;
      }

      bool bOk = false;
      plUiDBus::Iter result;
      if (pApi->message_iter_init(pReply, &result))
      {
        plUiDBus::Iter value = plUiDBus::UnwrapVariants(result);
        bOk = fnRead(value);
      }
      pApi->message_unref(pReply);
      return bOk;
    }
    return false;
  }

  bool ReadColorScheme(std::uint32_t& out_uiScheme)
  {
    return ReadPortalSetting("org.freedesktop.appearance", "color-scheme", [&](plUiDBus::Iter& value) { return plUiDBus::ReadUInt32(value, out_uiScheme); });
  }

  plUiString GetParentWindowId(void* pOwnerWindow)
  {
    // The portal places its dialog over the owner: "x11:<window id in hex>" for X11 windows.
    const plUiNativeWindow* pNative = static_cast<const plUiNativeWindow*>(pOwnerWindow);
    if (pNative == nullptr || pNative->m_Kind != plUiNativeWindow::Kind::Xcb || pNative->m_uiWindow == 0)
      return plUiString();

    plUiString sId;
    sId = plUiString8::Format("x11:{:1x}", pNative->m_uiWindow);
    return sId;
  }

  void SplitPatterns(plUiStringView sPattern, plUiSmallArray<plUiString, 8>& out_patterns)
  {
    plUiSmallArray<plUiStringView, 8> parts;
    plUiSplit(std::string_view(sPattern.data(), sPattern.size()), parts, {";", " "});
    for (plUiStringView sPart : parts)
      out_patterns.emplace_back(sPart == "*.*" ? plUiStringView("*") : sPart);
  }

  enum class DialogKind
  {
    Open,
    Save,
    Folder,
  };

  enum class PortalResult
  {
    Chosen,
    Cancelled,
    Unavailable,
  };

  /// Shows a FileChooser portal dialog and waits for its Response signal.
  PortalResult RunPortalDialog(DialogKind kind, void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_uris)
  {
    const plUiDBus::Api* pApi = plUiDBus::GetApi();
    DBusConnection* pBus = plUiDBus::GetSessionBus();
    if (pApi == nullptr || pBus == nullptr)
      return PortalResult::Unavailable;

    PortalEvents::Get().Start();

    // The request object's path is known in advance from the token, so the Response signal cannot be missed.
    static std::atomic<std::int32_t> s_iToken;
    plUiString sToken;
    sToken = plUiString8::Format("plasmaui{}", ++s_iToken);

    plUiString sSender(pApi->bus_get_unique_name(pBus));
    if (sSender.starts_with(':'))
      sSender.erase(0, 1);
    plUiString8::ReplaceAll(sSender, ".", "_");

    plUiString sHandle;
    sHandle = plUiString8::Format("/org/freedesktop/portal/desktop/request/{}/{}", sSender, sToken);

    plUiString sMatch;
    sMatch = plUiString8::Format("type='signal',interface='org.freedesktop.portal.Request',member='Response',path='{}'", sHandle);
    plUiDBus::Error error;
    pApi->error_init(&error);
    pApi->bus_add_match(pBus, sMatch.c_str(), &error);
    if (pApi->error_is_set(&error))
    {
      pApi->error_free(&error);
      return PortalResult::Unavailable;
    }

    DBusMessage* pCall = pApi->message_new_method_call(kPortalBus, kPortalPath, "org.freedesktop.portal.FileChooser", kind == DialogKind::Save ? "SaveFile" : "OpenFile");
    plUiDBus::Iter args;
    pApi->message_iter_init_append(pCall, &args);

    const plUiString sParent(GetParentWindowId(pOwnerWindow));
    plUiDBus::AppendString(args, sParent.c_str());

    plUiString sTitle(desc.m_sTitle);
    if (sTitle.empty())
      sTitle = kind == DialogKind::Save ? "Save" : (kind == DialogKind::Folder ? "Choose a Folder" : "Open");
    plUiDBus::AppendString(args, sTitle.c_str());

    plUiDBus::Iter options;
    pApi->message_iter_open_container(&args, plUiDBus::Array, "{sv}", &options);
    plUiDBus::AppendDictString(options, "handle_token", sToken.c_str());
    plUiDBus::AppendDictBool(options, "modal", true);
    if (kind == DialogKind::Open)
      plUiDBus::AppendDictBool(options, "multiple", desc.m_bMultiSelect);
    if (kind == DialogKind::Folder)
      plUiDBus::AppendDictBool(options, "directory", true);

    if (!desc.m_sInitialFolder.empty())
    {
      const plUiString sFolder(desc.m_sInitialFolder);
      plUiDBus::AppendDictByteString(options, "current_folder", sFolder.c_str());
    }

    if (kind == DialogKind::Save && !desc.m_sDefaultFileName.empty())
    {
      plUiString sName(desc.m_sDefaultFileName);
      if (plUiPath::GetFileExtension(sName).empty() && !desc.m_sDefaultExtension.empty())
        plUiPath::ChangeFileExtension(sName, desc.m_sDefaultExtension);
      plUiDBus::AppendDictString(options, "current_name", sName.c_str());
    }

    // filters: a(sa(us)), each pattern a (0, glob) pair.
    if (kind != DialogKind::Folder && !desc.m_Filters.empty())
    {
      plUiDBus::AppendDictEntry(options, "filters", "a(sa(us))", [&](plUiDBus::Iter& value)
        {
        plUiDBus::Iter filters;
        pApi->message_iter_open_container(&value, plUiDBus::Array, "(sa(us))", &filters);
        for (const plUiFileFilter& filter : desc.m_Filters)
        {
          plUiDBus::Iter entry;
          pApi->message_iter_open_container(&filters, plUiDBus::Struct, nullptr, &entry);
          const plUiString sName(filter.m_sName);
          plUiDBus::AppendString(entry, sName.c_str());

          plUiDBus::Iter patterns;
          pApi->message_iter_open_container(&entry, plUiDBus::Array, "(us)", &patterns);
          plUiSmallArray<plUiString, 8> globs;
          SplitPatterns(filter.m_sPattern, globs);
          for (const plUiString& sGlob : globs)
          {
            plUiDBus::Iter pattern;
            pApi->message_iter_open_container(&patterns, plUiDBus::Struct, nullptr, &pattern);
            plUiDBus::AppendUInt32(pattern, 0);
            plUiDBus::AppendString(pattern, sGlob.c_str());
            pApi->message_iter_close_container(&patterns, &pattern);
          }
          pApi->message_iter_close_container(&entry, &patterns);
          pApi->message_iter_close_container(&filters, &entry);
        }
        pApi->message_iter_close_container(&value, &filters); });
    }

    pApi->message_iter_close_container(&args, &options);

    plUiString sError;
    DBusMessage* pReply = plUiDBus::Call(pCall, kPortalCallTimeoutMs, &sError);
    pApi->message_unref(pCall);

    auto removeMatch = [&]()
    {
      pApi->error_init(&error);
      pApi->bus_remove_match(pBus, sMatch.c_str(), &error);
      if (pApi->error_is_set(&error))
        pApi->error_free(&error);
    };

    if (pReply == nullptr)
    {
      plUiLog::Debug("UiPlatformLinux: The FileChooser portal is not available ({}).", sError);
      removeMatch();
      return PortalResult::Unavailable;
    }

    // Portals older than version 0.9 ignore handle_token; the returned path is the one to listen on then.
    plUiString sReturnedHandle;
    plUiDBus::Iter replyArgs;
    if (pApi->message_iter_init(pReply, &replyArgs))
      plUiDBus::ReadString(replyArgs, sReturnedHandle);
    pApi->message_unref(pReply);
    if (!sReturnedHandle.empty())
      sHandle = sReturnedHandle;

    // The dialog is modal to the owner. Wait for the answer, keeping other portal signals flowing.
    bool bAnswered = false;
    std::uint32_t uiResponse = 2;
    while (!bAnswered && pApi->connection_read_write(pBus, 200))
    {
      while (DBusMessage* pMessage = pApi->connection_pop_message(pBus))
      {
        const char* szPath = pApi->message_get_path(pMessage);
        if (pApi->message_is_signal(pMessage, "org.freedesktop.portal.Request", "Response") && szPath != nullptr && sHandle == szPath)
        {
          bAnswered = true;
          plUiDBus::Iter response;
          if (pApi->message_iter_init(pMessage, &response) && plUiDBus::ReadUInt32(response, uiResponse) && uiResponse == 0 && pApi->message_iter_next(&response))
          {
            plUiDBus::ForEachDictEntry(response, [&](const char* szKey, plUiDBus::Iter& value)
              {
              if (std::strcmp(szKey, "uris") != 0)
                return;

              plUiDBus::Iter uris = plUiDBus::UnwrapVariants(value);
              if (pApi->message_iter_get_arg_type(&uris) != plUiDBus::Array)
                return;

              plUiDBus::Iter uri;
              pApi->message_iter_recurse(&uris, &uri);
              plUiString sUri;
              while (plUiDBus::ReadString(uri, sUri))
              {
                out_uris.push_back(sUri);
                if (!pApi->message_iter_next(&uri))
                  break;
              } });
          }
        }
        else
        {
          PortalEvents::Get().HandleMessage(pMessage);
        }
        pApi->message_unref(pMessage);
      }
    }

    removeMatch();
    return (bAnswered && uiResponse == 0 && !out_uris.empty()) ? PortalResult::Chosen : PortalResult::Cancelled;
  }

  /// zenity or kdialog, for desktops without a FileChooser portal. Returns the chosen paths, one per line.
  PortalResult RunFallbackDialog(DialogKind kind, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths)
  {
    plUiString sStart(desc.m_sInitialFolder);
    if (kind == DialogKind::Save && !desc.m_sDefaultFileName.empty())
      plUiPath::Append(sStart, desc.m_sDefaultFileName);
    else if (!sStart.empty())
      sStart.append("/");

    ArgList args;
    if (IsExecutableInPath("zenity"))
    {
      args.Add("zenity").Add("--file-selection");
      if (!desc.m_sTitle.empty())
        args.Add(plUiString8::Concat("--title=", desc.m_sTitle));
      if (kind == DialogKind::Save)
        args.Add("--save").Add("--confirm-overwrite");
      if (kind == DialogKind::Folder)
        args.Add("--directory");
      if (kind == DialogKind::Open && desc.m_bMultiSelect)
        args.Add("--multiple").Add("--separator=\n");
      if (!sStart.empty())
        args.Add(plUiString8::Concat("--filename=", sStart));
      for (const plUiFileFilter& filter : desc.m_Filters)
      {
        plUiSmallArray<plUiString, 8> globs;
        SplitPatterns(filter.m_sPattern, globs);
        plUiString sArg = plUiString8::Concat("--file-filter=", filter.m_sName, " |");
        for (const plUiString& sGlob : globs)
          sArg.append(" ").append(sGlob);
        args.Add(sArg);
      }
    }
    else if (IsExecutableInPath("kdialog"))
    {
      args.Add("kdialog");
      if (!desc.m_sTitle.empty())
        args.Add("--title").Add(desc.m_sTitle);
      args.Add(kind == DialogKind::Save ? "--getsavefilename" : (kind == DialogKind::Folder ? "--getexistingdirectory" : "--getopenfilename"));
      args.Add(sStart.empty() ? plUiStringView(".") : plUiStringView(sStart));
      if (kind != DialogKind::Folder && !desc.m_Filters.empty())
      {
        plUiString sFilter;
        for (const plUiFileFilter& filter : desc.m_Filters)
        {
          plUiSmallArray<plUiString, 8> globs;
          SplitPatterns(filter.m_sPattern, globs);
          if (!sFilter.empty())
            sFilter.append("|");
          sFilter.append(filter.m_sName).append(" (");
          for (std::uint32_t i = 0; i < globs.size(); ++i)
            sFilter.append(i > 0 ? " " : "").append(globs[i]);
          sFilter.append(")");
        }
        args.Add(sFilter);
      }
      if (kind == DialogKind::Open && desc.m_bMultiSelect)
        args.Add("--multiple").Add("--separate-output");
    }
    else
    {
      plUiLog::Warning("UiPlatformLinux: No file dialog: the desktop has no FileChooser portal and neither zenity nor kdialog is installed.");
      return PortalResult::Unavailable;
    }

    plUiString sOutput;
    if (RunAndWait(args, &sOutput) != 0)
      return PortalResult::Cancelled;

    plUiSmallArray<plUiStringView, 8> lines;
    plUiSplit(std::string_view(sOutput.c_str(), sOutput.size()), lines, {"\n"});
    for (plUiStringView sLine : lines)
      out_paths.emplace_back(sLine);
    return out_paths.empty() ? PortalResult::Cancelled : PortalResult::Chosen;
  }

  bool RunDialog(DialogKind kind, void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths)
  {
    out_paths.clear();

    plUiArray<plUiString> uris;
    PortalResult result = RunPortalDialog(kind, pOwnerWindow, desc, uris);
    if (result == PortalResult::Chosen)
    {
      for (const plUiString& sUri : uris)
      {
        const plUiString sPath(plUiPlatformShell::FileUriToPath(sUri));
        if (!sPath.empty())
          out_paths.push_back(sPath);
      }
      return !out_paths.empty();
    }

    if (result == PortalResult::Unavailable)
      result = RunFallbackDialog(kind, desc, out_paths);

    return result == PortalResult::Chosen;
  }
} // namespace

bool plUiPlatformShell::OpenFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiArray<plUiString>& out_paths)
{
  if (!RunDialog(DialogKind::Open, pOwnerWindow, desc, out_paths))
    return false;

  if (!desc.m_bMultiSelect && out_paths.size() > 1)
    out_paths.resize(1);
  return true;
}

bool plUiPlatformShell::SaveFileDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  plUiArray<plUiString> paths;
  if (!RunDialog(DialogKind::Save, pOwnerWindow, desc, paths))
    return false;

  plUiString sPath(paths[0]);
  if (plUiPath::GetFileExtension(sPath).empty() && !desc.m_sDefaultExtension.empty())
    plUiPath::ChangeFileExtension(sPath, desc.m_sDefaultExtension);
  out_sPath = sPath;
  return true;
}

bool plUiPlatformShell::PickFolderDialog(void* pOwnerWindow, const plUiFileDialogDesc& desc, plUiString& out_sPath)
{
  plUiArray<plUiString> paths;
  if (!RunDialog(DialogKind::Folder, pOwnerWindow, desc, paths))
    return false;

  out_sPath = paths[0];
  return true;
}

plUiResult plUiPlatformShell::OpenUrl(plUiStringView sUrl)
{
  ArgList args;
  args.Add("xdg-open").Add(sUrl);
  if (SpawnDetached(args).Succeeded())
    return PLUI_SUCCESS;

  ArgList gio;
  gio.Add("gio").Add("open").Add(sUrl);
  if (SpawnDetached(gio).Succeeded())
    return PLUI_SUCCESS;

  plUiLog::Warning("UiPlatformLinux: Cannot open '{}': neither xdg-open nor gio is installed.", sUrl);
  return PLUI_FAILURE;
}

plUiResult plUiPlatformShell::OpenFolder(plUiStringView sFolderPath)
{
  struct stat info = {};
  const plUiString sPath(sFolderPath);
  if (stat(sPath.c_str(), &info) != 0 || !S_ISDIR(info.st_mode))
    return PLUI_FAILURE;

  return OpenUrl(PathToFileUri(sFolderPath));
}

plUiResult plUiPlatformShell::RevealInExplorer(plUiStringView sFilePath)
{
  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  if (pApi != nullptr && plUiDBus::GetSessionBus() != nullptr)
  {
    // org.freedesktop.FileManager1 is served by Files (Nautilus), Dolphin, Nemo, Thunar and others.
    DBusMessage* pCall = pApi->message_new_method_call("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItems");
    plUiDBus::Iter args;
    pApi->message_iter_init_append(pCall, &args);

    const plUiString sUri(PathToFileUri(sFilePath));
    plUiDBus::Iter uris;
    pApi->message_iter_open_container(&args, plUiDBus::Array, "s", &uris);
    plUiDBus::AppendString(uris, sUri.c_str());
    pApi->message_iter_close_container(&args, &uris);
    plUiDBus::AppendString(args, "");

    DBusMessage* pReply = plUiDBus::Call(pCall, kPortalCallTimeoutMs);
    pApi->message_unref(pCall);
    if (pReply != nullptr)
    {
      pApi->message_unref(pReply);
      return PLUI_SUCCESS;
    }
  }

  plUiString sFolder(sFilePath);
  sFolder.resize(plUiPath::GetParentDirectory(sFolder).size());
  return OpenFolder(sFolder);
}

bool plUiPlatformShell::IsSystemLightTheme()
{
  PortalEvents& events = PortalEvents::Get();
  if (!events.m_bKnown)
  {
    std::uint32_t uiScheme = 0;
    if (ReadColorScheme(uiScheme))
    {
      events.m_uiColorScheme = uiScheme;
      events.m_bKnown = true;
    }
    events.Start();
  }

  if (events.m_bKnown && events.m_uiColorScheme != 0)
    return events.m_uiColorScheme != 1;

  // No preference stated: GTK_THEME names a dark variant on some setups ("Adwaita:dark").
  plUiString sGtkTheme(plUiEnvironment::GetVariable("GTK_THEME", ""));
  return plUiString8::FindNoCase(sGtkTheme, "dark") == plUiStringView::npos;
}

plUiDisplaySettings plUiPlatformShell::GetDisplaySettings()
{
  plUiDisplaySettings settings;

  // The settings portal: "contrast" is 1 for higher contrast (GNOME's high contrast, KDE's colour schemes that ask
  // for it). Desktops without the key leave the default.
  std::uint32_t uiContrast = 0;
  if (ReadPortalSetting("org.freedesktop.appearance", "contrast", [&](plUiDBus::Iter& value) { return plUiDBus::ReadUInt32(value, uiContrast); }))
    settings.m_bHighContrast = uiContrast == 1;

  // GNOME's "Reduce animation" switch, which the portal serves from its settings.
  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  std::uint32_t uiAnimations = 1;
  if (ReadPortalSetting("org.gnome.desktop.interface", "enable-animations", [&](plUiDBus::Iter& value)
        {
          if (pApi->message_iter_get_arg_type(&value) != plUiDBus::Boolean)
            return false;
          pApi->message_iter_get_basic(&value, &uiAnimations); // D-Bus booleans are 32 bits
          return true;
        }))
  {
    settings.m_bReducedMotion = uiAnimations == 0;
  }

  // The desktop's own high contrast colours are not exposed; the built-in high contrast themes are used.
  return settings;
}

plUiNativeMessageBoxResult plUiPlatformShell::ShowMessageBox(void* pOwnerWindow, plUiStringView sTitle, plUiStringView sText, plUiNativeMessageBoxButtons buttons, plUiNativeMessageBoxIcon icon)
{
  PLUI_IGNORE_UNUSED(pOwnerWindow);

  const bool bQuestion = buttons != plUiNativeMessageBoxButtons::Ok;
  const plUiNativeMessageBoxResult cancelResult = buttons == plUiNativeMessageBoxButtons::YesNo ? plUiNativeMessageBoxResult::No
                                                  : buttons == plUiNativeMessageBoxButtons::Ok  ? plUiNativeMessageBoxResult::Ok
                                                                                                : plUiNativeMessageBoxResult::Cancel;

  ArgList args;
  if (IsExecutableInPath("zenity"))
  {
    args.Add("zenity");
    if (bQuestion)
      args.Add("--question");
    else
      args.Add(icon == plUiNativeMessageBoxIcon::Error ? "--error" : (icon == plUiNativeMessageBoxIcon::Warning ? "--warning" : "--info"));

    args.Add(plUiString8::Concat("--title=", sTitle)).Add(plUiString8::Concat("--text=", sText)).Add("--no-markup");
    switch (buttons)
    {
      case plUiNativeMessageBoxButtons::OkCancel: args.Add("--ok-label=OK").Add("--cancel-label=Cancel"); break;
      case plUiNativeMessageBoxButtons::YesNo: args.Add("--ok-label=Yes").Add("--cancel-label=No"); break;
      case plUiNativeMessageBoxButtons::YesNoCancel: args.Add("--ok-label=Yes").Add("--cancel-label=Cancel").Add("--extra-button=No"); break;
      default: break;
    }

    // zenity prints the extra button's label and exits with 1.
    plUiString sOutput;
    const int iExit = RunAndWait(args, &sOutput);
    sOutput = plUiString(plUiString8::Trim(sOutput));
    if (iExit == 0)
      return buttons == plUiNativeMessageBoxButtons::OkCancel || buttons == plUiNativeMessageBoxButtons::Ok ? plUiNativeMessageBoxResult::Ok : plUiNativeMessageBoxResult::Yes;
    if (buttons == plUiNativeMessageBoxButtons::YesNoCancel && sOutput == "No")
      return plUiNativeMessageBoxResult::No;
    return cancelResult;
  }

  if (IsExecutableInPath("kdialog"))
  {
    args.Add("kdialog").Add("--title").Add(sTitle);
    switch (buttons)
    {
      case plUiNativeMessageBoxButtons::Ok: args.Add(icon == plUiNativeMessageBoxIcon::Error ? "--error" : (icon == plUiNativeMessageBoxIcon::Warning ? "--sorry" : "--msgbox")); break;
      case plUiNativeMessageBoxButtons::OkCancel: args.Add("--warningcontinuecancel"); break;
      case plUiNativeMessageBoxButtons::YesNo: args.Add("--yesno"); break;
      case plUiNativeMessageBoxButtons::YesNoCancel: args.Add("--yesnocancel"); break;
    }
    args.Add(sText);

    // kdialog exits with 0 for OK/Yes/Continue, 1 for No (or Cancel of two-button boxes), 2 for Cancel.
    const int iExit = RunAndWait(args, nullptr);
    if (iExit == 0)
      return buttons == plUiNativeMessageBoxButtons::OkCancel || buttons == plUiNativeMessageBoxButtons::Ok ? plUiNativeMessageBoxResult::Ok : plUiNativeMessageBoxResult::Yes;
    if (iExit == 1 && buttons == plUiNativeMessageBoxButtons::YesNoCancel)
      return plUiNativeMessageBoxResult::No;
    return cancelResult;
  }

  plUiLog::Warning("UiPlatformLinux: {}: {} (no message box: neither zenity nor kdialog is installed).", sTitle, sText);
  return cancelResult;
}

plUiString plUiPlatformShell::PathToFileUri(plUiStringView sPath)
{
  plUiString sUri("file://");
  for (const char* p = sPath.data(); p < sPath.data() + sPath.size(); ++p)
  {
    const unsigned char c = static_cast<unsigned char>(*p);
    const bool bUnreserved = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~' || c == '/';
    if (bUnreserved)
      sUri.append(plUiStringView(p, 1));
    else
      plUiString8::AppendFormat(sUri, "%{:02X}", c);
  }
  return sUri;
}

plUiString plUiPlatformShell::FileUriToPath(plUiStringView sUri)
{
  if (!sUri.starts_with("file://"))
    return plUiString();

  // file:///path, or file://localhost/path.
  plUiStringView sRest(sUri.data() + 7, sUri.data() + sUri.size());
  const std::size_t uiPath = sRest.find('/');
  if (uiPath == plUiStringView::npos)
    return plUiString();

  auto hex = [](char c) -> int
  {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  };

  plUiSmallArray<char, 256> bytes;
  for (const char* p = sRest.data() + uiPath; p < sRest.data() + sRest.size(); ++p)
  {
    if (*p == '%' && p + 2 < sRest.data() + sRest.size() && hex(p[1]) >= 0 && hex(p[2]) >= 0)
    {
      bytes.push_back(static_cast<char>(hex(p[1]) * 16 + hex(p[2])));
      p += 2;
    }
    else
    {
      bytes.push_back(*p);
    }
  }
  bytes.push_back('\0');
  return plUiString(bytes.data());
}
