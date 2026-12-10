// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>
#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_LINUX

#  include <UiBase/UiLog.h>
#  include <UiPlatformLinux/Implementation/UiLinuxIBus.h>
#  include <UiPlatformLinux/UiPlatformWindow.h>

#  include <atomic>
#  include <chrono>
#  include <dlfcn.h>
#  include <mutex>
#  include <string>
#  include <thread>
#  include <unistd.h>
#  include <vector>
#  include <xkbcommon/xkbcommon-keysyms.h>

namespace
{
  /// The libdbus functions the stand-in portal needs, loaded by the test itself, since the library's own loader is
  /// internal to UiPlatformLinux.
  struct FakeDBusApi
  {
    struct Error
    {
      const char* m_szName = nullptr;
      const char* m_szMessage = nullptr;
      unsigned int m_uiDummy : 5 = 0;
      void* m_pPadding = nullptr;
    };

    struct Iter
    {
      alignas(8) unsigned char m_Data[128] = {};
    };

    void (*error_init)(Error*) = nullptr;
    void (*error_free)(Error*) = nullptr;
    unsigned int (*error_is_set)(const Error*) = nullptr;
    DBusConnection* (*bus_get_private)(int, Error*) = nullptr;
    void (*connection_set_exit_on_disconnect)(DBusConnection*, unsigned int) = nullptr;
    int (*bus_request_name)(DBusConnection*, const char*, unsigned int, Error*) = nullptr;
    unsigned int (*connection_read_write)(DBusConnection*, int) = nullptr;
    DBusMessage* (*connection_pop_message)(DBusConnection*) = nullptr;
    int (*message_get_type)(DBusMessage*) = nullptr;
    const char* (*message_get_member)(DBusMessage*) = nullptr;
    const char* (*message_get_sender)(DBusMessage*) = nullptr;
    DBusMessage* (*message_new_method_return)(DBusMessage*) = nullptr;
    DBusMessage* (*message_new_signal)(const char*, const char*, const char*) = nullptr;
    unsigned int (*message_set_destination)(DBusMessage*, const char*) = nullptr;
    unsigned int (*connection_send)(DBusConnection*, DBusMessage*, std::uint32_t*) = nullptr;
    void (*connection_flush)(DBusConnection*) = nullptr;
    void (*message_unref)(DBusMessage*) = nullptr;
    void (*connection_close)(DBusConnection*) = nullptr;
    void (*connection_unref)(DBusConnection*) = nullptr;
    unsigned int (*message_iter_init)(DBusMessage*, Iter*) = nullptr;
    void (*message_iter_init_append)(DBusMessage*, Iter*) = nullptr;
    unsigned int (*message_iter_append_basic)(Iter*, int, const void*) = nullptr;
    unsigned int (*message_iter_open_container)(Iter*, int, const char*, Iter*) = nullptr;
    unsigned int (*message_iter_close_container)(Iter*, Iter*) = nullptr;
    int (*message_iter_get_arg_type)(Iter*) = nullptr;
    void (*message_iter_get_basic)(Iter*, void*) = nullptr;
    unsigned int (*message_iter_next)(Iter*) = nullptr;

    bool Load()
    {
      void* pLib = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
      if (pLib == nullptr)
        return false;

      bool bOk = true;
      auto load = [&](auto& out_fn, const char* szName)
      {
        out_fn = reinterpret_cast<std::remove_reference_t<decltype(out_fn)>>(dlsym(pLib, szName));
        bOk = bOk && out_fn != nullptr;
      };
      load(error_init, "dbus_error_init");
      load(error_free, "dbus_error_free");
      load(error_is_set, "dbus_error_is_set");
      load(bus_get_private, "dbus_bus_get_private");
      load(connection_set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect");
      load(bus_request_name, "dbus_bus_request_name");
      load(connection_read_write, "dbus_connection_read_write");
      load(connection_pop_message, "dbus_connection_pop_message");
      load(message_get_type, "dbus_message_get_type");
      load(message_get_member, "dbus_message_get_member");
      load(message_get_sender, "dbus_message_get_sender");
      load(message_new_method_return, "dbus_message_new_method_return");
      load(message_new_signal, "dbus_message_new_signal");
      load(message_set_destination, "dbus_message_set_destination");
      load(connection_send, "dbus_connection_send");
      load(connection_flush, "dbus_connection_flush");
      load(message_unref, "dbus_message_unref");
      load(connection_close, "dbus_connection_close");
      load(connection_unref, "dbus_connection_unref");
      load(message_iter_init, "dbus_message_iter_init");
      load(message_iter_init_append, "dbus_message_iter_init_append");
      load(message_iter_append_basic, "dbus_message_iter_append_basic");
      load(message_iter_open_container, "dbus_message_iter_open_container");
      load(message_iter_close_container, "dbus_message_iter_close_container");
      load(message_iter_get_arg_type, "dbus_message_iter_get_arg_type");
      load(message_iter_get_basic, "dbus_message_iter_get_basic");
      load(message_iter_next, "dbus_message_iter_next");
      return bOk;
    }
  };

  constexpr const char* kContextPath = "/org/freedesktop/IBus/InputContext_7";
  constexpr const char* kContextInterface = "org.freedesktop.IBus.InputContext";

  /// A stand-in for the org.freedesktop.portal.IBus service under a name of its own, on a thread of its own (the
  /// client blocks on its calls). Typing "a" composes "かな" with the first character as the clause being converted,
  /// Enter commits "日本", and the daemon passes every other key through. It logs every call it gets.
  class FakeIBusPortal
  {
  public:
    ~FakeIBusPortal() { Stop(); }

    bool Start()
    {
      if (!m_Api.Load())
        return false;

      FakeDBusApi::Error error;
      m_Api.error_init(&error);
      m_pBus = m_Api.bus_get_private(0, &error);
      if (m_Api.error_is_set(&error))
      {
        m_Api.error_free(&error);
        return false;
      }
      m_Api.connection_set_exit_on_disconnect(m_pBus, 0);

      m_sName = "org.plasmaui.test.IBusPortal.p" + std::to_string(getpid());
      constexpr unsigned int kDoNotQueue = 4;
      const int iResult = m_Api.bus_request_name(m_pBus, m_sName.c_str(), kDoNotQueue, &error);
      if (m_Api.error_is_set(&error) || iResult != 1)
      {
        if (m_Api.error_is_set(&error))
          m_Api.error_free(&error);
        return false;
      }

      m_Thread = std::thread([this]()
        { Run(); });
      return true;
    }

    void Stop()
    {
      if (m_Thread.joinable())
      {
        m_bStop = true;
        m_Thread.join();
      }
      if (m_pBus != nullptr)
      {
        m_Api.connection_close(m_pBus);
        m_Api.connection_unref(m_pBus);
        m_pBus = nullptr;
      }
    }

    const char* GetName() const { return m_sName.c_str(); }

    std::vector<std::string> GetLog()
    {
      std::scoped_lock lock(m_Mutex);
      return m_Log;
    }

    /// Waits until a call shows up in the log; the client's one-way calls arrive in their own time.
    bool WaitFor(const std::string& sEntry)
    {
      const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
      while (std::chrono::steady_clock::now() < end)
      {
        for (const std::string& s : GetLog())
        {
          if (s == sEntry)
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      return false;
    }

  private:
    void Run()
    {
      while (!m_bStop)
      {
        m_Api.connection_read_write(m_pBus, 20);
        while (DBusMessage* pMessage = m_Api.connection_pop_message(m_pBus))
        {
          constexpr int kMethodCall = 1;
          if (m_Api.message_get_type(pMessage) == kMethodCall)
            HandleCall(pMessage);
          m_Api.message_unref(pMessage);
        }
      }
    }

    std::uint32_t ReadArgs(DBusMessage* pMessage, std::string& ref_sEntry, std::uint32_t* out_pFirst = nullptr)
    {
      FakeDBusApi::Iter args;
      std::uint32_t uiCount = 0;
      if (!m_Api.message_iter_init(pMessage, &args))
        return 0;
      do
      {
        const int iType = m_Api.message_iter_get_arg_type(&args);
        if (iType == 'u' || iType == 'i')
        {
          std::uint32_t uiValue = 0;
          m_Api.message_iter_get_basic(&args, &uiValue);
          ref_sEntry += " " + (iType == 'u' ? std::to_string(uiValue) : std::to_string(static_cast<std::int32_t>(uiValue)));
          if (uiCount == 0 && out_pFirst != nullptr)
            *out_pFirst = uiValue;
          ++uiCount;
        }
      } while (m_Api.message_iter_next(&args));
      return uiCount;
    }

    void Reply(DBusMessage* pCall, const char* szObjectPath = nullptr, const bool* pBool = nullptr)
    {
      DBusMessage* pReply = m_Api.message_new_method_return(pCall);
      FakeDBusApi::Iter args;
      m_Api.message_iter_init_append(pReply, &args);
      if (szObjectPath != nullptr)
        m_Api.message_iter_append_basic(&args, 'o', &szObjectPath);
      if (pBool != nullptr)
      {
        const unsigned int b = *pBool ? 1 : 0;
        m_Api.message_iter_append_basic(&args, 'b', &b);
      }
      m_Api.connection_send(m_pBus, pReply, nullptr);
      m_Api.message_unref(pReply);
      m_Api.connection_flush(m_pBus);
    }

    void AppendEmptyDict(FakeDBusApi::Iter& ref_iter)
    {
      FakeDBusApi::Iter dict;
      m_Api.message_iter_open_container(&ref_iter, 'a', "{sv}", &dict);
      m_Api.message_iter_close_container(&ref_iter, &dict);
    }

    void AppendString(FakeDBusApi::Iter& ref_iter, const char* szValue) { m_Api.message_iter_append_basic(&ref_iter, 's', &szValue); }

    /// An IBusText variant; uiTargetEnd > 0 adds a background attribute over the characters [0, uiTargetEnd).
    void AppendText(FakeDBusApi::Iter& ref_iter, const char* szText, std::uint32_t uiTargetEnd)
    {
      FakeDBusApi::Iter variant, text, attrVariant, attrList, attrs;
      m_Api.message_iter_open_container(&ref_iter, 'v', "(sa{sv}sv)", &variant);
      m_Api.message_iter_open_container(&variant, 'r', nullptr, &text);
      AppendString(text, "IBusText");
      AppendEmptyDict(text);
      AppendString(text, szText);
      m_Api.message_iter_open_container(&text, 'v', "(sa{sv}av)", &attrVariant);
      m_Api.message_iter_open_container(&attrVariant, 'r', nullptr, &attrList);
      AppendString(attrList, "IBusAttrList");
      AppendEmptyDict(attrList);
      m_Api.message_iter_open_container(&attrList, 'a', "v", &attrs);
      if (uiTargetEnd > 0)
      {
        FakeDBusApi::Iter attrEntry, attr;
        m_Api.message_iter_open_container(&attrs, 'v', "(sa{sv}uuuu)", &attrEntry);
        m_Api.message_iter_open_container(&attrEntry, 'r', nullptr, &attr);
        AppendString(attr, "IBusAttribute");
        AppendEmptyDict(attr);
        const std::uint32_t values[] = {3, 0xFFD0D0u, 0, uiTargetEnd};
        for (const std::uint32_t& uiValue : values)
          m_Api.message_iter_append_basic(&attr, 'u', &uiValue);
        m_Api.message_iter_close_container(&attrEntry, &attr);
        m_Api.message_iter_close_container(&attrs, &attrEntry);
      }
      m_Api.message_iter_close_container(&attrList, &attrs);
      m_Api.message_iter_close_container(&attrVariant, &attrList);
      m_Api.message_iter_close_container(&text, &attrVariant);
      m_Api.message_iter_close_container(&variant, &text);
      m_Api.message_iter_close_container(&ref_iter, &variant);
    }

    DBusMessage* NewSignal(DBusMessage* pCall, const char* szName)
    {
      DBusMessage* pSignal = m_Api.message_new_signal(kContextPath, kContextInterface, szName);
      m_Api.message_set_destination(pSignal, m_Api.message_get_sender(pCall));
      return pSignal;
    }

    void SendSignal(DBusMessage* pSignal)
    {
      m_Api.connection_send(m_pBus, pSignal, nullptr);
      m_Api.message_unref(pSignal);
    }

    void HandleCall(DBusMessage* pCall)
    {
      const char* szMember = m_Api.message_get_member(pCall);
      std::string sEntry = szMember != nullptr ? szMember : "";
      std::uint32_t uiKeysym = 0;
      ReadArgs(pCall, sEntry, &uiKeysym);
      {
        std::scoped_lock lock(m_Mutex);
        m_Log.push_back(sEntry);
      }

      if (sEntry == "CreateInputContext")
      {
        Reply(pCall, kContextPath);
        return;
      }

      if (sEntry.starts_with("ProcessKeyEvent"))
      {
        const bool bPressed = sEntry.find(" 1073741") == std::string::npos;
        bool bHandled = false;
        if (bPressed && uiKeysym == XKB_KEY_a)
        {
          DBusMessage* pSignal = NewSignal(pCall, "UpdatePreeditText");
          FakeDBusApi::Iter args;
          m_Api.message_iter_init_append(pSignal, &args);
          AppendText(args, "\xE3\x81\x8B\xE3\x81\xAA", 1);
          const std::uint32_t uiCursor = 2;
          const unsigned int bVisible = 1;
          m_Api.message_iter_append_basic(&args, 'u', &uiCursor);
          m_Api.message_iter_append_basic(&args, 'b', &bVisible);
          SendSignal(pSignal);
          bHandled = true;
        }
        else if (bPressed && uiKeysym == XKB_KEY_Return)
        {
          DBusMessage* pSignal = NewSignal(pCall, "CommitText");
          FakeDBusApi::Iter args;
          m_Api.message_iter_init_append(pSignal, &args);
          AppendText(args, "\xE6\x97\xA5\xE6\x9C\xAC", 0);
          SendSignal(pSignal);
          SendSignal(NewSignal(pCall, "HidePreeditText"));
          bHandled = true;
        }
        Reply(pCall, nullptr, &bHandled);
        return;
      }

      Reply(pCall);
    }

    FakeDBusApi m_Api;
    DBusConnection* m_pBus = nullptr;
    std::string m_sName;
    std::thread m_Thread;
    std::atomic<bool> m_bStop = false;
    std::mutex m_Mutex;
    std::vector<std::string> m_Log;
  };

  bool Contains(const std::vector<std::string>& log, const std::string& sEntry)
  {
    for (const std::string& s : log)
    {
      if (s == sEntry)
        return true;
    }
    return false;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, IBusPortalClient)
{
  FakeIBusPortal portal;
  if (!portal.Start())
  {
    plUiLog::Warning("No D-Bus session bus: skipping the IBus portal client test.");
    return;
  }

  // The window is only the receiver of the composition and the committed text; it need not be open.
  plUiPlatformLinuxWindow window;
  plUiLinuxIBusInputMethod::Host host;
  host.m_GetModifierMask = []()
  { return 1u; }; // Shift
  host.m_GetScreenOrigin = []()
  { return plUiVec2(100.0f, 50.0f); };
  plUiLinuxIBusInputMethod ime(window, std::move(host), portal.GetName());

  // Without a focused text field nothing reaches the daemon, and nothing connects.
  PLUI_TEST_BOOL(!ime.FilterKey(38, XKB_KEY_a, true));
  ime.SetWindowFocused(true);
  PLUI_TEST_BOOL(!ime.FilterKey(38, XKB_KEY_a, true));
  PLUI_TEST_BOOL(!ime.IsConnected());
  PLUI_TEST_INT(portal.GetLog().size(), 0);

  // A text field takes the focus: the context is made and focused, and told where the caret is on the screen.
  ime.SetCaretRect(plUiRect(10, 20, 2, 16));
  ime.SetTextInputActive(true);
  PLUI_TEST_BOOL(ime.IsConnected());

  // "a" starts a composition. IBus counts in characters; the window wants bytes.
  plUiWindowEvents events;
  PLUI_TEST_BOOL(ime.FilterKey(38, XKB_KEY_a, true));
  window.CollectEvents(events);
  PLUI_TEST_BOOL(events.m_Input.m_bImeChanged);
  PLUI_TEST_STRING(events.m_Input.m_Ime.m_sText, "\xE3\x81\x8B\xE3\x81\xAA");
  PLUI_TEST_INT(events.m_Input.m_Ime.m_uiCaret, 6);
  PLUI_TEST_INT(events.m_Input.m_Ime.m_uiTargetStart, 0);
  PLUI_TEST_INT(events.m_Input.m_Ime.m_uiTargetEnd, 3);
  PLUI_TEST_INT(events.m_Input.m_TypedChars.size(), 0);

  // The daemon lets the release through: the window handles it as usual.
  PLUI_TEST_BOOL(!ime.FilterKey(38, XKB_KEY_a, false));

  // Enter commits: the text arrives as typed characters and the composition ends, in the same collection.
  PLUI_TEST_BOOL(ime.FilterKey(36, XKB_KEY_Return, true));
  window.CollectEvents(events);
  PLUI_TEST_BOOL(events.m_Input.m_bImeChanged && !events.m_Input.m_Ime.IsActive());
  if (PLUI_TEST_INT(events.m_Input.m_TypedChars.size(), 2))
  {
    PLUI_TEST_INT(events.m_Input.m_TypedChars[0], 0x65E5);
    PLUI_TEST_INT(events.m_Input.m_TypedChars[1], 0x672C);
  }

  // The caret moves: the daemon hears of it at once.
  ime.SetCaretRect(plUiRect(30, 20, 2, 16));
  PLUI_TEST_BOOL(portal.WaitFor("SetCursorLocation 130 70 2 16"));

  // The field loses the focus: the context is unfocused, and keys pass by the daemon again.
  ime.SetTextInputActive(false);
  PLUI_TEST_BOOL(!ime.FilterKey(38, XKB_KEY_a, true));
  PLUI_TEST_BOOL(portal.WaitFor("FocusOut"));

  const std::vector<std::string> log = portal.GetLog();
  PLUI_TEST_BOOL(Contains(log, "CreateInputContext"));
  PLUI_TEST_BOOL(Contains(log, "SetCapabilities 9"));
  PLUI_TEST_BOOL(Contains(log, "FocusIn"));
  PLUI_TEST_BOOL(Contains(log, "SetCursorLocation 110 70 2 16"));
  PLUI_TEST_BOOL(Contains(log, "ProcessKeyEvent 97 30 1"));          // keysym, evdev code (X keycode - 8), Shift
  PLUI_TEST_BOOL(Contains(log, "ProcessKeyEvent 97 30 1073741825")); // the release bit
  PLUI_TEST_BOOL(Contains(log, "ProcessKeyEvent 65293 28 1"));

  // Exactly the keys pressed while composing went to the daemon.
  std::uint32_t uiKeyCalls = 0;
  for (const std::string& s : log)
    uiKeyCalls += s.starts_with("ProcessKeyEvent") ? 1 : 0;
  PLUI_TEST_INT(uiKeyCalls, 3);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, IBusPortalMissing)
{
  // A desktop without the service: one attempt, then every key passes straight through.
  plUiPlatformLinuxWindow window;
  plUiLinuxIBusInputMethod ime(window, plUiLinuxIBusInputMethod::Host(), "org.plasmaui.test.NoSuchService");
  ime.SetWindowFocused(true);
  ime.SetTextInputActive(true);
  PLUI_TEST_BOOL(!ime.IsConnected());
  PLUI_TEST_BOOL(!ime.FilterKey(38, XKB_KEY_a, true));

  ime.SetTextInputActive(false);
  ime.SetTextInputActive(true);
  PLUI_TEST_BOOL(!ime.IsConnected());
}

#endif
