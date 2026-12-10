// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>
#include <UiPlatformLinux/Implementation/UiLinuxKeyboard.h>
#include <UiPlatformLinux/Implementation/UiLinuxWindowSystem.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <poll.h>
#include <unistd.h>

#include <xcb/randr.h>
#include <xcb/xcb.h>

// xcb/xkb.h is C and names a struct member "explicit", a C++ keyword. Nothing here touches that member.
#define explicit explicit_
#include <xcb/xkb.h>
#undef explicit

#include <xkbcommon/xkbcommon-x11.h>
#include <xkbcommon/xkbcommon.h>

namespace
{
  constexpr std::uint32_t kClipboardTimeoutMs = 500;

  // ICCCM WM_STATE and WM_CHANGE_STATE values.
  constexpr std::uint32_t kIconicState = 3;

  // _NET_WM_STATE actions.
  constexpr std::uint32_t kNetWmStateRemove = 0;
  constexpr std::uint32_t kNetWmStateAdd = 1;

  // WM_SIZE_HINTS flags (ICCCM 4.1.2.3).
  constexpr std::uint32_t kHintUSPosition = 1 << 0;
  constexpr std::uint32_t kHintUSSize = 1 << 1;
  constexpr std::uint32_t kHintPMinSize = 1 << 4;
  constexpr std::uint32_t kHintPMaxSize = 1 << 5;
  constexpr std::uint32_t kHintPWinGravity = 1 << 9;
  constexpr std::uint32_t kStaticGravity = 10;

  // Glyphs of the core "cursor" font, used when libxcb-cursor (themed cursors) is not installed.
  constexpr std::uint16_t kCoreCursorGlyphs[] = {68 /*left_ptr*/, 152 /*xterm*/, 60 /*hand2*/, 108 /*sb_h_double_arrow*/, 116 /*sb_v_double_arrow*/, 52 /*fleur*/};
  constexpr const char* kThemedCursorNames[][2] = {{"default", "left_ptr"}, {"text", "xterm"}, {"pointer", "hand2"}, {"ew-resize", "sb_h_double_arrow"},
    {"ns-resize", "sb_v_double_arrow"}, {"move", "fleur"}};
  static_assert(PLUI_ARRAY_SIZE(kCoreCursorGlyphs) == static_cast<int>(plUiCursor::Count));
  static_assert(PLUI_ARRAY_SIZE(kThemedCursorNames) == static_cast<int>(plUiCursor::Count));

  enum Atom : std::uint32_t
  {
    WM_PROTOCOLS,
    WM_DELETE_WINDOW,
    WM_STATE,
    WM_CHANGE_STATE,
    WM_CLIENT_MACHINE,
    _NET_WM_PING,
    _NET_WM_PID,
    _NET_WM_NAME,
    _NET_WM_ICON_NAME,
    _NET_WM_ICON,
    _NET_WM_STATE,
    _NET_WM_STATE_MAXIMIZED_VERT,
    _NET_WM_STATE_MAXIMIZED_HORZ,
    _NET_WM_STATE_HIDDEN,
    _NET_WM_STATE_DEMANDS_ATTENTION,
    _NET_WM_WINDOW_TYPE,
    _NET_WM_WINDOW_TYPE_NORMAL,
    _NET_ACTIVE_WINDOW,
    UTF8_STRING,
    CLIPBOARD,
    TARGETS,
    TEXT,
    INCR,
    TEXT_PLAIN_UTF8,
    TEXT_PLAIN,
    PL_SELECTION,
    RESOURCE_MANAGER,
    AtomCount
  };

  constexpr const char* kAtomNames[AtomCount] = {"WM_PROTOCOLS", "WM_DELETE_WINDOW", "WM_STATE", "WM_CHANGE_STATE", "WM_CLIENT_MACHINE", "_NET_WM_PING",
    "_NET_WM_PID", "_NET_WM_NAME", "_NET_WM_ICON_NAME", "_NET_WM_ICON", "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_VERT", "_NET_WM_STATE_MAXIMIZED_HORZ",
    "_NET_WM_STATE_HIDDEN", "_NET_WM_STATE_DEMANDS_ATTENTION", "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_ACTIVE_WINDOW", "UTF8_STRING",
    "CLIPBOARD", "TARGETS", "TEXT", "INCR", "text/plain;charset=utf-8", "text/plain", "PL_SELECTION", "RESOURCE_MANAGER"};

  /// The events of the XKB extension share one X event code; the XKB event type is in the second byte.
  union XkbEvent
  {
    struct
    {
      std::uint8_t response_type;
      std::uint8_t xkbType;
      std::uint16_t sequence;
      xcb_timestamp_t time;
      std::uint8_t deviceID;
    } any;
    xcb_xkb_new_keyboard_notify_event_t new_keyboard_notify;
    xcb_xkb_map_notify_event_t map_notify;
    xcb_xkb_state_notify_event_t state_notify;
  };

  /// libxcb-cursor loads the desktop's cursor theme. It is looked up at run time so that the host also runs, with the
  /// core X cursors, where it is not installed.
  struct XcbCursorLibrary
  {
    using ContextNew = int (*)(xcb_connection_t*, xcb_screen_t*, void**);
    using LoadCursor = xcb_cursor_t (*)(void*, const char*);
    using ContextFree = void (*)(void*);

    void* m_pLibrary = nullptr;
    ContextNew m_ContextNew = nullptr;
    LoadCursor m_LoadCursor = nullptr;
    ContextFree m_ContextFree = nullptr;

    static XcbCursorLibrary& Get()
    {
      static XcbCursorLibrary s_Library = []()
      {
        XcbCursorLibrary lib;
        lib.m_pLibrary = dlopen("libxcb-cursor.so.0", RTLD_LAZY | RTLD_LOCAL);
        if (lib.m_pLibrary != nullptr)
        {
          lib.m_ContextNew = reinterpret_cast<ContextNew>(dlsym(lib.m_pLibrary, "xcb_cursor_context_new"));
          lib.m_LoadCursor = reinterpret_cast<LoadCursor>(dlsym(lib.m_pLibrary, "xcb_cursor_load_cursor"));
          lib.m_ContextFree = reinterpret_cast<ContextFree>(dlsym(lib.m_pLibrary, "xcb_cursor_context_free"));
        }
        return lib;
      }();
      return s_Library;
    }

    bool IsAvailable() const { return m_ContextNew != nullptr && m_LoadCursor != nullptr && m_ContextFree != nullptr; }
  };

  void AppendLatin1AsUtf8(plUiString& ref_sOut, const std::uint8_t* pData, std::uint32_t uiLength)
  {
    for (std::uint32_t i = 0; i < uiLength; ++i)
      plUiUtf8::Append(ref_sOut, static_cast<char32_t>(pData[i]));
  }

  plUiArray<char> Utf8ToLatin1(plUiStringView sText)
  {
    plUiArray<char> out;
    for (const char32_t c : plUiUtf8::Characters(sText))
    {
      out.push_back(c < 256 ? static_cast<char>(c) : '?');
    }
    return out;
  }

  class plUiLinuxXcbWindowSystem final : public plUiLinuxWindowSystem
  {
  public:
    ~plUiLinuxXcbWindowSystem() override { Destroy(); }

    bool Connect()
    {
      int iScreen = 0;
      m_pConnection = xcb_connect(nullptr, &iScreen);
      if (m_pConnection == nullptr || xcb_connection_has_error(m_pConnection) != 0)
      {
        if (m_pConnection != nullptr)
          xcb_disconnect(m_pConnection);
        m_pConnection = nullptr;
        return false;
      }

      xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(m_pConnection));
      for (int i = 0; i < iScreen && it.rem > 0; ++i)
        xcb_screen_next(&it);
      m_pScreen = it.data;

      // Ask for every atom at once, then collect the replies.
      xcb_intern_atom_cookie_t cookies[AtomCount];
      for (std::uint32_t i = 0; i < AtomCount; ++i)
        cookies[i] = xcb_intern_atom(m_pConnection, 0, static_cast<std::uint16_t>(std::strlen(kAtomNames[i])), kAtomNames[i]);
      for (std::uint32_t i = 0; i < AtomCount; ++i)
      {
        xcb_intern_atom_reply_t* pReply = xcb_intern_atom_reply(m_pConnection, cookies[i], nullptr);
        m_Atoms[i] = pReply != nullptr ? pReply->atom : XCB_ATOM_NONE;
        free(pReply);
      }

      m_uiMaxRequestBytes = xcb_get_maximum_request_length(m_pConnection) * 4;
      return true;
    }

    plUiResult Create(const plUiWindowDesc& desc, plUiSizeU32 physicalSize, plUiSizeU32 physicalMinSize, plUiLinuxWindowSink* pSink) override
    {
      m_pSink = pSink;

      m_Window = xcb_generate_id(m_pConnection);
      const std::uint32_t uiEventMask = XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_FOCUS_CHANGE | XCB_EVENT_MASK_KEY_PRESS |
                                   XCB_EVENT_MASK_KEY_RELEASE | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION |
                                   XCB_EVENT_MASK_ENTER_WINDOW | XCB_EVENT_MASK_LEAVE_WINDOW | XCB_EVENT_MASK_PROPERTY_CHANGE;

      // No background: the swap chain covers the client area, and a server-drawn background would flash on resize.
      const std::uint32_t values[] = {XCB_BACK_PIXMAP_NONE, 0, uiEventMask};
      xcb_void_cookie_t cookie = xcb_create_window_checked(m_pConnection, XCB_COPY_FROM_PARENT, m_Window, m_pScreen->root, 0, 0,
        static_cast<std::uint16_t>(plUiMath::Clamp<std::uint32_t>(physicalSize.width, 1, 32767)), static_cast<std::uint16_t>(plUiMath::Clamp<std::uint32_t>(physicalSize.height, 1, 32767)), 0,
        XCB_WINDOW_CLASS_INPUT_OUTPUT, m_pScreen->root_visual, XCB_CW_BACK_PIXMAP | XCB_CW_BORDER_PIXEL | XCB_CW_EVENT_MASK, values);
      if (xcb_generic_error_t* pError = xcb_request_check(m_pConnection, cookie))
      {
        plUiLog::Error("UiPlatformLinux: xcb_create_window failed (X error {}).", pError->error_code);
        free(pError);
        m_Window = XCB_WINDOW_NONE;
        return PLUI_FAILURE;
      }

      m_ClientSize = plUiSizeU32(plUiMath::Max(physicalSize.width, 1u), plUiMath::Max(physicalSize.height, 1u));
      m_NormalPlacement.m_iWidth = static_cast<std::int32_t>(m_ClientSize.width);
      m_NormalPlacement.m_iHeight = static_cast<std::int32_t>(m_ClientSize.height);

      // The desktop scale lives in the root window's RESOURCE_MANAGER property; watch it for changes.
      const std::uint32_t uiRootMask = XCB_EVENT_MASK_PROPERTY_CHANGE;
      xcb_change_window_attributes(m_pConnection, m_pScreen->root, XCB_CW_EVENT_MASK, &uiRootMask);

      const xcb_atom_t protocols[] = {m_Atoms[WM_DELETE_WINDOW], m_Atoms[_NET_WM_PING]};
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[WM_PROTOCOLS], XCB_ATOM_ATOM, 32, 2, protocols);

      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_WINDOW_TYPE], XCB_ATOM_ATOM, 32, 1, &m_Atoms[_NET_WM_WINDOW_TYPE_NORMAL]);

      // _NET_WM_PID is only meaningful together with WM_CLIENT_MACHINE.
      const std::uint32_t uiPid = static_cast<std::uint32_t>(getpid());
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_PID], XCB_ATOM_CARDINAL, 32, 1, &uiPid);
      char szHost[256] = {};
      if (gethostname(szHost, sizeof(szHost) - 1) == 0)
        xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[WM_CLIENT_MACHINE], XCB_ATOM_STRING, 8, static_cast<std::uint32_t>(std::strlen(szHost)), szHost);

      // WM_CLASS ties the window to the program's .desktop file: instance and class, both from the executable name.
      {
        plUiString sInstance(program_invocation_short_name);
        plUiString sClass(sInstance);
        if (!sClass.empty())
        {
          sClass[0] = static_cast<char>(toupper(static_cast<unsigned char>(sClass[0])));
        }
        plUiString sWmClass;
        sWmClass.append(sInstance);
        sWmClass.append(plUiStringView("\0", 1));
        sWmClass.append(sClass);
        sWmClass.append(plUiStringView("\0", 1));
        xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 8, sWmClass.size(), sWmClass.c_str());
      }

      m_MinSize = physicalMinSize;
      m_bResizable = desc.m_bResizable;
      WriteSizeHints(false, 0, 0);
      SetTitle(desc.m_sTitle);

      SetupKeyboard();
      LoadCursors();
      m_fScale = ReadSystemScale();

      m_Native.m_Kind = plUiNativeWindow::Kind::Xcb;
      m_Native.m_pDisplay = m_pConnection;
      m_Native.m_uiWindow = m_Window;

      xcb_flush(m_pConnection);
      return PLUI_SUCCESS;
    }

    void Destroy() override
    {
      if (m_pConnection == nullptr)
        return;

      for (xcb_generic_event_t* pEvent : m_Queued)
        free(pEvent);
      m_Queued.clear();

      for (xcb_cursor_t& cursor : m_Cursors)
      {
        if (cursor != XCB_CURSOR_NONE)
          xcb_free_cursor(m_pConnection, cursor);
        cursor = XCB_CURSOR_NONE;
      }

      if (m_Window != XCB_WINDOW_NONE)
        xcb_destroy_window(m_pConnection, m_Window);
      m_Window = XCB_WINDOW_NONE;

      if (m_pSink != nullptr)
        m_pSink->GetKeyboard().SetKeymap(nullptr, nullptr);

      xcb_flush(m_pConnection);
      xcb_disconnect(m_pConnection);
      m_pConnection = nullptr;
      m_pSink = nullptr;
    }

    float GetSystemScale() const override { return ReadSystemScale(); }
    int GetFileDescriptor() const override { return m_pConnection != nullptr ? xcb_get_file_descriptor(m_pConnection) : -1; }

    bool HasQueuedEvents() override
    {
      if (!m_Queued.empty())
        return true;

      if (xcb_generic_event_t* pEvent = xcb_poll_for_queued_event(m_pConnection))
      {
        m_Queued.push_back(pEvent);
        return true;
      }
      return false;
    }

    void Flush() override
    {
      if (m_pConnection != nullptr)
        xcb_flush(m_pConnection);
    }

    bool Dispatch() override
    {
      // Events read while waiting for the clipboard go first, in their order.
      while (!m_Queued.empty())
      {
        xcb_generic_event_t* pEvent = m_Queued[0];
        m_Queued.erase(m_Queued.begin() + 0);
        HandleEvent(pEvent);
        free(pEvent);
      }

      while (xcb_generic_event_t* pEvent = xcb_poll_for_event(m_pConnection))
      {
        HandleEvent(pEvent);
        free(pEvent);
      }

      return xcb_connection_has_error(m_pConnection) == 0;
    }

    void* GetNativeWindow() override { return &m_Native; }
    plUiSizeU32 GetClientSize() const override { return m_ClientSize; }

    plUiVec2 GetClientScreenOrigin() const override
    {
      plUiVec2 vOrigin(0.0f, 0.0f);
      if (m_Window == 0)
        return vOrigin;

      xcb_translate_coordinates_reply_t* pReply = xcb_translate_coordinates_reply(m_pConnection, xcb_translate_coordinates(m_pConnection, m_Window, m_pScreen->root, 0, 0), nullptr);
      if (pReply != nullptr)
      {
        vOrigin = plUiVec2(static_cast<float>(pReply->dst_x), static_cast<float>(pReply->dst_y));
        free(pReply);
      }
      return vOrigin;
    }
    bool IsFocused() const override { return m_bFocused; }

    void Show(bool bMaximized) override
    {
      if (bMaximized)
        SetNetWmState(kNetWmStateAdd, m_Atoms[_NET_WM_STATE_MAXIMIZED_VERT], m_Atoms[_NET_WM_STATE_MAXIMIZED_HORZ]);

      xcb_map_window(m_pConnection, m_Window);
      m_bMapped = true;

      // A position from SetPlacement() before the window was mapped; window managers read it on map.
      if (m_bHasPendingPosition)
      {
        const std::int32_t values[] = {m_PendingPlacement.m_iX, m_PendingPlacement.m_iY};
        xcb_configure_window(m_pConnection, m_Window, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y, values);
        m_bHasPendingPosition = false;
      }
      xcb_flush(m_pConnection);
    }

    void SetTitle(plUiStringView sTitle) override
    {
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_NAME], m_Atoms[UTF8_STRING], 8, sTitle.size(), sTitle.data());
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_ICON_NAME], m_Atoms[UTF8_STRING], 8, sTitle.size(), sTitle.data());

      // Old window managers read the Latin-1 WM_NAME.
      const plUiArray<char> latin1 = Utf8ToLatin1(sTitle);
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, latin1.size(), latin1.data());
      xcb_flush(m_pConnection);
    }

    void SetAttention(bool bWanted) override
    {
      SetNetWmState(bWanted ? kNetWmStateAdd : kNetWmStateRemove, m_Atoms[_NET_WM_STATE_DEMANDS_ATTENTION], XCB_ATOM_NONE);
      xcb_flush(m_pConnection);
    }

    void SetIcon(const plUiArray<std::uint32_t>& icon) override
    {
      xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_ICON], XCB_ATOM_CARDINAL, 32, icon.size(), icon.data());
      xcb_flush(m_pConnection);
    }

    void Maximize() override
    {
      SetNetWmState(kNetWmStateAdd, m_Atoms[_NET_WM_STATE_MAXIMIZED_VERT], m_Atoms[_NET_WM_STATE_MAXIMIZED_HORZ]);
      xcb_flush(m_pConnection);
    }

    void Minimize() override
    {
      if (!m_bMapped)
        return;

      // ICCCM 4.1.4: a WM_CHANGE_STATE client message with IconicState asks the window manager to iconify.
      SendRootMessage(m_Atoms[WM_CHANGE_STATE], kIconicState, 0, 0, 0);
      xcb_flush(m_pConnection);
    }

    void Restore() override
    {
      if (IsMinimized())
      {
        xcb_map_window(m_pConnection, m_Window);
        SendRootMessage(m_Atoms[_NET_ACTIVE_WINDOW], 1, m_uiLastTime, 0, 0);
      }
      else if (IsMaximized())
      {
        SetNetWmState(kNetWmStateRemove, m_Atoms[_NET_WM_STATE_MAXIMIZED_VERT], m_Atoms[_NET_WM_STATE_MAXIMIZED_HORZ]);
      }
      xcb_flush(m_pConnection);
    }

    bool IsMaximized() const override
    {
      bool bVert = false;
      bool bHorz = false;
      ForEachNetWmState([&](xcb_atom_t state)
        {
        bVert |= state == m_Atoms[_NET_WM_STATE_MAXIMIZED_VERT];
        bHorz |= state == m_Atoms[_NET_WM_STATE_MAXIMIZED_HORZ]; });
      return bVert && bHorz;
    }

    bool IsMinimized() const override
    {
      bool bHidden = false;
      ForEachNetWmState([&](xcb_atom_t state)
        { bHidden |= state == m_Atoms[_NET_WM_STATE_HIDDEN]; });
      if (bHidden)
        return true;

      // Window managers without EWMH still set WM_STATE.
      xcb_get_property_reply_t* pReply = xcb_get_property_reply(m_pConnection, xcb_get_property(m_pConnection, 0, m_Window, m_Atoms[WM_STATE], m_Atoms[WM_STATE], 0, 2), nullptr);
      bool bIconic = false;
      if (pReply != nullptr && xcb_get_property_value_length(pReply) >= 4)
        bIconic = *static_cast<const std::uint32_t*>(xcb_get_property_value(pReply)) == kIconicState;
      free(pReply);
      return bIconic;
    }

    bool GetPlacement(plUiWindowPlacement& out_placement) const override
    {
      const bool bMaximized = IsMaximized();
      if (!bMaximized)
        const_cast<plUiLinuxXcbWindowSystem*>(this)->SampleNormalPlacement();

      out_placement = m_NormalPlacement;
      out_placement.m_bMaximized = bMaximized;
      return true;
    }

    plUiResult SetPlacement(const plUiWindowPlacement& placement) override
    {
      if (!IsOnAMonitor(placement))
        return PLUI_FAILURE;

      // Static gravity makes the position the client area's, as GetPlacement() reports it, not the frame's.
      WriteSizeHints(true, placement.m_iWidth, placement.m_iHeight);
      const std::uint32_t values[] = {static_cast<std::uint32_t>(placement.m_iX), static_cast<std::uint32_t>(placement.m_iY), static_cast<std::uint32_t>(placement.m_iWidth),
        static_cast<std::uint32_t>(placement.m_iHeight)};
      xcb_configure_window(m_pConnection, m_Window, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, values);

      m_NormalPlacement = placement;
      m_NormalPlacement.m_bMaximized = false;
      if (!m_bMapped)
      {
        m_PendingPlacement = placement;
        m_bHasPendingPosition = true;
      }
      else if (placement.m_bMaximized)
      {
        Maximize();
      }

      xcb_flush(m_pConnection);
      return PLUI_SUCCESS;
    }

    void SetCursor(plUiCursor cursor) override
    {
      const std::uint32_t uiCursor = m_Cursors[static_cast<int>(cursor)];
      xcb_change_window_attributes(m_pConnection, m_Window, XCB_CW_CURSOR, &uiCursor);
      xcb_flush(m_pConnection);
    }

    bool GetClipboardText(plUiString& out_sText) override;
    bool SetClipboardText(plUiStringView sText) override;

  private:
    void HandleEvent(xcb_generic_event_t* pEvent);
    void HandleXkbEvent(const XkbEvent& event);
    void HandleSelectionRequest(const xcb_selection_request_event_t& request);
    void SetupKeyboard();
    void ReloadKeymap();
    void LoadCursors();
    float ReadSystemScale() const;
    void SampleNormalPlacement();
    bool IsOnAMonitor(const plUiWindowPlacement& placement) const;
    void WriteSizeHints(bool bPosition, std::int32_t iWidth, std::int32_t iHeight);
    void SetNetWmState(std::uint32_t uiAction, xcb_atom_t first, xcb_atom_t second);
    void SendRootMessage(xcb_atom_t type, std::uint32_t d0, std::uint32_t d1, std::uint32_t d2, std::uint32_t d3);
    bool WaitForEvent(plUiTimePoint deadline, const plUiFunction<bool(xcb_generic_event_t*)>& match, xcb_generic_event_t*& out_pEvent);
    bool ReadSelectionProperty(plUiString& out_sText, xcb_atom_t& out_type);

    template <typename Callback>
    void ForEachNetWmState(Callback callback) const
    {
      xcb_get_property_reply_t* pReply = xcb_get_property_reply(m_pConnection, xcb_get_property(m_pConnection, 0, m_Window, m_Atoms[_NET_WM_STATE], XCB_ATOM_ATOM, 0, 64), nullptr);
      if (pReply != nullptr)
      {
        const xcb_atom_t* pAtoms = static_cast<const xcb_atom_t*>(xcb_get_property_value(pReply));
        const int iCount = xcb_get_property_value_length(pReply) / 4;
        for (int i = 0; i < iCount; ++i)
          callback(pAtoms[i]);
      }
      free(pReply);
    }

  public:
    xcb_connection_t* m_pConnection = nullptr;

  private:
    xcb_screen_t* m_pScreen = nullptr;
    xcb_window_t m_Window = XCB_WINDOW_NONE;
    xcb_atom_t m_Atoms[AtomCount] = {};
    xcb_cursor_t m_Cursors[static_cast<int>(plUiCursor::Count)] = {};
    plUiNativeWindow m_Native;
    plUiLinuxWindowSink* m_pSink = nullptr;
    plUiArray<xcb_generic_event_t*> m_Queued;

    plUiSizeU32 m_ClientSize = plUiSizeU32(1, 1);
    plUiSizeU32 m_MinSize = plUiSizeU32(0, 0);
    bool m_bResizable = true;
    bool m_bMapped = false;
    bool m_bFocused = false;
    float m_fScale = 0.0f;
    std::uint32_t m_uiMaxRequestBytes = 0;
    xcb_timestamp_t m_uiLastTime = XCB_CURRENT_TIME;

    plUiWindowPlacement m_NormalPlacement;
    plUiWindowPlacement m_PendingPlacement;
    bool m_bHasPendingPosition = false;

    std::uint8_t m_uiXkbEventBase = 0;
    std::int32_t m_iKeyboardDevice = -1;

    plUiString m_sClipboard;
    bool m_bOwnsClipboard = false;
  };

  void plUiLinuxXcbWindowSystem::SetupKeyboard()
  {
    plUiLinuxKeyboard& keyboard = m_pSink->GetKeyboard();
    if (keyboard.GetContext() == nullptr)
      return;

    std::uint16_t uiMajor = 0;
    std::uint16_t uiMinor = 0;
    std::uint8_t uiBaseEvent = 0;
    std::uint8_t uiBaseError = 0;
    if (!xkb_x11_setup_xkb_extension(m_pConnection, XKB_X11_MIN_MAJOR_XKB_VERSION, XKB_X11_MIN_MINOR_XKB_VERSION, XKB_X11_SETUP_XKB_EXTENSION_NO_FLAGS,
          &uiMajor, &uiMinor, &uiBaseEvent, &uiBaseError))
    {
      plUiLog::Warning("UiPlatformLinux: The X server has no XKB extension; keyboard input is not available.");
      return;
    }

    m_uiXkbEventBase = uiBaseEvent;
    m_iKeyboardDevice = xkb_x11_get_core_keyboard_device_id(m_pConnection);
    if (m_iKeyboardDevice < 0)
      return;

    ReloadKeymap();

    // Keymap and modifier changes arrive as XKB events, which keep the state machine in step with the server.
    constexpr std::uint16_t uiEvents = XCB_XKB_EVENT_TYPE_NEW_KEYBOARD_NOTIFY | XCB_XKB_EVENT_TYPE_MAP_NOTIFY | XCB_XKB_EVENT_TYPE_STATE_NOTIFY;
    constexpr std::uint16_t uiNknDetails = XCB_XKB_NKN_DETAIL_KEYCODES;
    constexpr std::uint16_t uiMapParts = XCB_XKB_MAP_PART_KEY_TYPES | XCB_XKB_MAP_PART_KEY_SYMS | XCB_XKB_MAP_PART_MODIFIER_MAP | XCB_XKB_MAP_PART_EXPLICIT_COMPONENTS |
                                    XCB_XKB_MAP_PART_KEY_ACTIONS | XCB_XKB_MAP_PART_VIRTUAL_MODS | XCB_XKB_MAP_PART_VIRTUAL_MOD_MAP;
    constexpr std::uint16_t uiStateDetails = XCB_XKB_STATE_PART_MODIFIER_BASE | XCB_XKB_STATE_PART_MODIFIER_LATCH | XCB_XKB_STATE_PART_MODIFIER_LOCK |
                                        XCB_XKB_STATE_PART_GROUP_BASE | XCB_XKB_STATE_PART_GROUP_LATCH | XCB_XKB_STATE_PART_GROUP_LOCK;
    xcb_xkb_select_events_details_t details = {};
    details.affectNewKeyboard = uiNknDetails;
    details.newKeyboardDetails = uiNknDetails;
    details.affectState = uiStateDetails;
    details.stateDetails = uiStateDetails;
    xcb_xkb_select_events_aux(m_pConnection, static_cast<xcb_xkb_device_spec_t>(m_iKeyboardDevice), uiEvents, 0, 0, uiMapParts, uiMapParts, &details);

    // Held keys then repeat as presses without releases in between, which tells repeats from new presses.
    constexpr std::uint32_t uiFlag = XCB_XKB_PER_CLIENT_FLAG_DETECTABLE_AUTO_REPEAT;
    free(xcb_xkb_per_client_flags_reply(m_pConnection, xcb_xkb_per_client_flags(m_pConnection, static_cast<xcb_xkb_device_spec_t>(m_iKeyboardDevice), uiFlag, uiFlag, 0, 0, 0), nullptr));
  }

  void plUiLinuxXcbWindowSystem::ReloadKeymap()
  {
    plUiLinuxKeyboard& keyboard = m_pSink->GetKeyboard();
    xkb_keymap* pKeymap = xkb_x11_keymap_new_from_device(keyboard.GetContext(), m_pConnection, m_iKeyboardDevice, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (pKeymap == nullptr)
    {
      plUiLog::Warning("UiPlatformLinux: Could not read the keyboard layout from the X server.");
      return;
    }

    xkb_state* pState = xkb_x11_state_new_from_device(pKeymap, m_pConnection, m_iKeyboardDevice);
    if (pState == nullptr)
    {
      xkb_keymap_unref(pKeymap);
      return;
    }

    keyboard.SetKeymap(pKeymap, pState);
  }

  void plUiLinuxXcbWindowSystem::HandleXkbEvent(const XkbEvent& event)
  {
    if (event.any.deviceID != m_iKeyboardDevice)
      return;

    switch (event.any.xkbType)
    {
      case XCB_XKB_NEW_KEYBOARD_NOTIFY:
        if (event.new_keyboard_notify.changed & XCB_XKB_NKN_DETAIL_KEYCODES)
          ReloadKeymap();
        break;

      case XCB_XKB_MAP_NOTIFY:
        ReloadKeymap();
        break;

      case XCB_XKB_STATE_NOTIFY:
        m_pSink->GetKeyboard().UpdateMask(event.state_notify.baseMods, event.state_notify.latchedMods, event.state_notify.lockedMods,
          static_cast<std::uint32_t>(event.state_notify.baseGroup), static_cast<std::uint32_t>(event.state_notify.latchedGroup), event.state_notify.lockedGroup);
        break;

      default:
        break;
    }
  }

  void plUiLinuxXcbWindowSystem::LoadCursors()
  {
    XcbCursorLibrary& lib = XcbCursorLibrary::Get();
    void* pContext = nullptr;
    if (lib.IsAvailable() && lib.m_ContextNew(m_pConnection, m_pScreen, &pContext) >= 0 && pContext != nullptr)
    {
      for (int i = 0; i < static_cast<int>(plUiCursor::Count); ++i)
      {
        for (const char* szName : kThemedCursorNames[i])
        {
          m_Cursors[i] = lib.m_LoadCursor(pContext, szName);
          if (m_Cursors[i] != XCB_CURSOR_NONE)
            break;
        }
      }
      lib.m_ContextFree(pContext);
    }

    // The core cursor font fills whatever the theme did not.
    xcb_font_t font = XCB_NONE;
    for (int i = 0; i < static_cast<int>(plUiCursor::Count); ++i)
    {
      if (m_Cursors[i] != XCB_CURSOR_NONE)
        continue;

      if (font == XCB_NONE)
      {
        font = xcb_generate_id(m_pConnection);
        xcb_open_font(m_pConnection, font, 6, "cursor");
      }

      m_Cursors[i] = xcb_generate_id(m_pConnection);
      xcb_create_glyph_cursor(m_pConnection, m_Cursors[i], font, font, kCoreCursorGlyphs[i], kCoreCursorGlyphs[i] + 1, 0, 0, 0, 0xFFFF, 0xFFFF, 0xFFFF);
    }

    if (font != XCB_NONE)
      xcb_close_font(m_pConnection, font);

    const std::uint32_t uiCursor = m_Cursors[static_cast<int>(plUiCursor::Arrow)];
    xcb_change_window_attributes(m_pConnection, m_Window, XCB_CW_CURSOR, &uiCursor);
  }

  float plUiLinuxXcbWindowSystem::ReadSystemScale() const
  {
    if (m_pConnection == nullptr)
      return 0.0f;

    // Desktops write their scaling setting as "Xft.dpi:\t144" into the root window's RESOURCE_MANAGER string.
    xcb_get_property_reply_t* pReply = xcb_get_property_reply(m_pConnection,
      xcb_get_property(m_pConnection, 0, m_pScreen->root, m_Atoms[RESOURCE_MANAGER], XCB_ATOM_STRING, 0, 16 * 1024), nullptr);
    if (pReply == nullptr)
      return 0.0f;

    float fScale = 0.0f;
    const plUiStringView sResources(static_cast<const char*>(xcb_get_property_value(pReply)), static_cast<std::uint32_t>(xcb_get_property_value_length(pReply)));
    plUiStringView sRest = sResources;
    while (!sRest.empty())
    {
      const std::size_t uiLineEnd = sRest.find('\n');
      const plUiStringView sLine = sRest.substr(0, uiLineEnd);
      sRest = uiLineEnd != plUiStringView::npos ? sRest.substr(uiLineEnd + 1) : plUiStringView();

      if (sLine.starts_with("Xft.dpi:"))
      {
        const std::optional<double> fDpi = plUiString8::ParseDouble(sLine.substr(8));
        if (fDpi && *fDpi >= 48.0 && *fDpi <= 768.0)
          fScale = static_cast<float>(*fDpi / 96.0);
        break;
      }
    }

    free(pReply);
    return fScale;
  }

  void plUiLinuxXcbWindowSystem::SampleNormalPlacement()
  {
    xcb_translate_coordinates_reply_t* pReply = xcb_translate_coordinates_reply(m_pConnection, xcb_translate_coordinates(m_pConnection, m_Window, m_pScreen->root, 0, 0), nullptr);
    if (pReply != nullptr)
    {
      m_NormalPlacement.m_iX = pReply->dst_x;
      m_NormalPlacement.m_iY = pReply->dst_y;
      free(pReply);
    }
    m_NormalPlacement.m_iWidth = static_cast<std::int32_t>(m_ClientSize.width);
    m_NormalPlacement.m_iHeight = static_cast<std::int32_t>(m_ClientSize.height);
    m_NormalPlacement.m_bMaximized = false;
  }

  bool plUiLinuxXcbWindowSystem::IsOnAMonitor(const plUiWindowPlacement& placement) const
  {
    // Half the title bar height of the client area must be on a monitor, so the window can be grabbed and moved.
    const std::int32_t iLeft = placement.m_iX;
    const std::int32_t iTop = placement.m_iY;
    const std::int32_t iRight = placement.m_iX + placement.m_iWidth;
    const std::int32_t iBottom = placement.m_iY + plUiMath::Min(placement.m_iHeight, 32);

    auto overlaps = [&](std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h)
    { return iLeft < x + w && iRight > x && iTop < y + h && iBottom > y; };

    // RandR 1.5 lists the monitors; without it the whole screen counts as one.
    bool bFound = false;
    bool bAnswered = false;
    const xcb_query_extension_reply_t* pRandr = xcb_get_extension_data(m_pConnection, &xcb_randr_id);
    if (pRandr != nullptr && pRandr->present)
    {
      xcb_randr_get_monitors_reply_t* pReply = xcb_randr_get_monitors_reply(m_pConnection, xcb_randr_get_monitors(m_pConnection, m_pScreen->root, 1), nullptr);
      if (pReply != nullptr)
      {
        bAnswered = xcb_randr_get_monitors_monitors_length(pReply) > 0;
        for (xcb_randr_monitor_info_iterator_t it = xcb_randr_get_monitors_monitors_iterator(pReply); it.rem > 0; xcb_randr_monitor_info_next(&it))
          bFound |= overlaps(it.data->x, it.data->y, it.data->width, it.data->height);
        free(pReply);
      }
    }

    if (!bAnswered)
      bFound = overlaps(0, 0, m_pScreen->width_in_pixels, m_pScreen->height_in_pixels);

    return bFound;
  }

  void plUiLinuxXcbWindowSystem::WriteSizeHints(bool bPosition, std::int32_t iWidth, std::int32_t iHeight)
  {
    // WM_SIZE_HINTS: flags, x, y, width, height, min w/h, max w/h, inc w/h, min/max aspect, base w/h, gravity.
    std::uint32_t hints[18] = {};
    hints[0] = kHintPWinGravity;
    hints[17] = kStaticGravity;

    if (bPosition)
    {
      hints[0] |= kHintUSPosition | kHintUSSize;
      hints[3] = static_cast<std::uint32_t>(iWidth);
      hints[4] = static_cast<std::uint32_t>(iHeight);
    }

    if (m_MinSize.width > 0 && m_MinSize.height > 0)
    {
      hints[0] |= kHintPMinSize;
      hints[5] = m_MinSize.width;
      hints[6] = m_MinSize.height;
    }

    if (!m_bResizable)
    {
      hints[0] |= kHintPMinSize | kHintPMaxSize;
      hints[5] = hints[7] = m_ClientSize.width;
      hints[6] = hints[8] = m_ClientSize.height;
    }

    xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, XCB_ATOM_WM_NORMAL_HINTS, XCB_ATOM_WM_SIZE_HINTS, 32, 18, hints);
  }

  void plUiLinuxXcbWindowSystem::SetNetWmState(std::uint32_t uiAction, xcb_atom_t first, xcb_atom_t second)
  {
    if (m_bMapped)
    {
      // EWMH: a mapped window asks the window manager with a client message to the root window.
      SendRootMessage(m_Atoms[_NET_WM_STATE], uiAction, first, second, 1);
      return;
    }

    // An unmapped window sets the property itself; the window manager reads it on map.
    plUiSmallArray<xcb_atom_t, 8> states;
    ForEachNetWmState([&](xcb_atom_t state)
      {
      if (state != first && state != second)
        states.push_back(state); });
    if (uiAction == kNetWmStateAdd)
    {
      states.push_back(first);
      if (second != XCB_ATOM_NONE)
        states.push_back(second);
    }
    xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, m_Window, m_Atoms[_NET_WM_STATE], XCB_ATOM_ATOM, 32, states.size(), states.data());
  }

  void plUiLinuxXcbWindowSystem::SendRootMessage(xcb_atom_t type, std::uint32_t d0, std::uint32_t d1, std::uint32_t d2, std::uint32_t d3)
  {
    xcb_client_message_event_t event = {};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = m_Window;
    event.type = type;
    event.data.data32[0] = d0;
    event.data.data32[1] = d1;
    event.data.data32[2] = d2;
    event.data.data32[3] = d3;
    xcb_send_event(m_pConnection, 0, m_pScreen->root, XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT, reinterpret_cast<const char*>(&event));
  }

  void plUiLinuxXcbWindowSystem::HandleEvent(xcb_generic_event_t* pEvent)
  {
    const std::uint8_t uiType = pEvent->response_type & 0x7F;

    // Selection and focus requests carry the time of the user action that caused them. Only the server's own events
    // give that time: another client's XSendEvent can carry any value, and an old one would make the server ignore
    // the next clipboard claim.
    const bool bServerEvent = (pEvent->response_type & 0x80) == 0;

    if (m_uiXkbEventBase != 0 && uiType == m_uiXkbEventBase)
    {
      HandleXkbEvent(*reinterpret_cast<const XkbEvent*>(pEvent));
      return;
    }

    switch (uiType)
    {
      case XCB_EXPOSE:
        if (reinterpret_cast<xcb_expose_event_t*>(pEvent)->count == 0)
          m_pSink->OnPaintRequested();
        break;

      case XCB_CONFIGURE_NOTIFY:
      {
        const auto* pConfigure = reinterpret_cast<xcb_configure_notify_event_t*>(pEvent);
        if (pConfigure->window == m_Window)
        {
          m_ClientSize = plUiSizeU32(plUiMath::Max<std::uint32_t>(pConfigure->width, 1), plUiMath::Max<std::uint32_t>(pConfigure->height, 1));
          m_pSink->OnResized(m_ClientSize);
        }
        break;
      }

      case XCB_MAP_NOTIFY:
        m_pSink->OnPaintRequested();
        break;

      case XCB_CLIENT_MESSAGE:
      {
        auto* pMessage = reinterpret_cast<xcb_client_message_event_t*>(pEvent);
        if (pMessage->type == m_Atoms[WM_PROTOCOLS])
        {
          if (pMessage->data.data32[0] == m_Atoms[WM_DELETE_WINDOW])
          {
            m_pSink->OnCloseRequested();
          }
          else if (pMessage->data.data32[0] == m_Atoms[_NET_WM_PING])
          {
            // Answering pings tells the window manager the program is not hung.
            pMessage->window = m_pScreen->root;
            xcb_send_event(m_pConnection, 0, m_pScreen->root, XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT, reinterpret_cast<const char*>(pMessage));
          }
        }
        break;
      }

      case XCB_FOCUS_IN:
      case XCB_FOCUS_OUT:
      {
        const auto* pFocus = reinterpret_cast<xcb_focus_in_event_t*>(pEvent);
        // Grabs (a window manager moving the window, a menu) and pointer focus do not move the keyboard focus.
        if (pFocus->mode == XCB_NOTIFY_MODE_GRAB || pFocus->mode == XCB_NOTIFY_MODE_UNGRAB || pFocus->detail == XCB_NOTIFY_DETAIL_POINTER)
          break;

        m_bFocused = uiType == XCB_FOCUS_IN;
        m_pSink->OnFocus(m_bFocused);
        if (m_bFocused)
          SetAttention(false);
        break;
      }

      case XCB_KEY_PRESS:
      case XCB_KEY_RELEASE:
      {
        const auto* pKey = reinterpret_cast<xcb_key_press_event_t*>(pEvent);
        if (bServerEvent)
          m_uiLastTime = pKey->time;
        m_pSink->OnKey(pKey->detail, uiType == XCB_KEY_PRESS);
        break;
      }

      case XCB_BUTTON_PRESS:
      case XCB_BUTTON_RELEASE:
      {
        const auto* pButton = reinterpret_cast<xcb_button_press_event_t*>(pEvent);
        if (bServerEvent)
          m_uiLastTime = pButton->time;
        const bool bDown = uiType == XCB_BUTTON_PRESS;
        const plUiVec2 vPos(pButton->event_x, pButton->event_y);

        // Buttons 4 to 7 are the wheel: up, down, left, right. Each step is one press and release.
        switch (pButton->detail)
        {
          case 1: m_pSink->OnButton(plUiMouseButton::Left, bDown, vPos, pButton->time); break;
          case 2: m_pSink->OnButton(plUiMouseButton::Middle, bDown, vPos, pButton->time); break;
          case 3: m_pSink->OnButton(plUiMouseButton::Right, bDown, vPos, pButton->time); break;
          case 4: if (bDown) m_pSink->OnWheel(0.0f, 1.0f); break;
          case 5: if (bDown) m_pSink->OnWheel(0.0f, -1.0f); break;
          case 6: if (bDown) m_pSink->OnWheel(-1.0f, 0.0f); break;
          case 7: if (bDown) m_pSink->OnWheel(1.0f, 0.0f); break;
          default: break;
        }
        break;
      }

      case XCB_MOTION_NOTIFY:
      {
        const auto* pMotion = reinterpret_cast<xcb_motion_notify_event_t*>(pEvent);
        if (bServerEvent)
          m_uiLastTime = pMotion->time;
        m_pSink->OnPointerMoved(plUiVec2(pMotion->event_x, pMotion->event_y));
        break;
      }

      case XCB_ENTER_NOTIFY:
      {
        const auto* pEnter = reinterpret_cast<xcb_enter_notify_event_t*>(pEvent);
        m_pSink->OnPointerMoved(plUiVec2(pEnter->event_x, pEnter->event_y));
        break;
      }

      case XCB_LEAVE_NOTIFY:
      {
        const auto* pLeave = reinterpret_cast<xcb_leave_notify_event_t*>(pEvent);
        if (pLeave->mode == XCB_NOTIFY_MODE_NORMAL)
          m_pSink->OnPointerLeft();
        break;
      }

      case XCB_PROPERTY_NOTIFY:
      {
        const auto* pProperty = reinterpret_cast<xcb_property_notify_event_t*>(pEvent);
        if (bServerEvent)
          m_uiLastTime = pProperty->time;
        if (pProperty->window == m_pScreen->root && pProperty->atom == m_Atoms[RESOURCE_MANAGER])
        {
          const float fScale = ReadSystemScale();
          if (fScale > 0.0f && fScale != m_fScale)
          {
            m_fScale = fScale;
            m_pSink->OnScaleChanged(fScale);
          }
        }
        break;
      }

      case XCB_SELECTION_REQUEST:
        HandleSelectionRequest(*reinterpret_cast<xcb_selection_request_event_t*>(pEvent));
        break;

      case XCB_SELECTION_CLEAR:
        if (reinterpret_cast<xcb_selection_clear_event_t*>(pEvent)->selection == m_Atoms[CLIPBOARD])
        {
          m_bOwnsClipboard = false;
          m_sClipboard.clear();
        }
        break;

      default:
        break;
    }
  }

  // --- Clipboard ---

  void plUiLinuxXcbWindowSystem::HandleSelectionRequest(const xcb_selection_request_event_t& request)
  {
    xcb_selection_notify_event_t notify = {};
    notify.response_type = XCB_SELECTION_NOTIFY;
    notify.time = request.time;
    notify.requestor = request.requestor;
    notify.selection = request.selection;
    notify.target = request.target;
    notify.property = XCB_ATOM_NONE;

    // Old clients leave the property empty and mean the target.
    const xcb_atom_t property = request.property != XCB_ATOM_NONE ? request.property : request.target;

    if (request.selection == m_Atoms[CLIPBOARD] && m_bOwnsClipboard)
    {
      if (request.target == m_Atoms[TARGETS])
      {
        const xcb_atom_t targets[] = {m_Atoms[TARGETS], m_Atoms[UTF8_STRING], m_Atoms[TEXT_PLAIN_UTF8], m_Atoms[TEXT], m_Atoms[TEXT_PLAIN], XCB_ATOM_STRING};
        xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, request.requestor, property, XCB_ATOM_ATOM, 32, PLUI_ARRAY_SIZE(targets), targets);
        notify.property = property;
      }
      else if (request.target == m_Atoms[UTF8_STRING] || request.target == m_Atoms[TEXT_PLAIN_UTF8] || request.target == m_Atoms[TEXT])
      {
        // Text that does not fit one request would need the INCR protocol; it is refused instead.
        if (m_sClipboard.size() + 64 < m_uiMaxRequestBytes)
        {
          const xcb_atom_t type = request.target == m_Atoms[TEXT] ? m_Atoms[UTF8_STRING] : request.target;
          xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, request.requestor, property, type, 8, m_sClipboard.size(), m_sClipboard.c_str());
          notify.property = property;
        }
      }
      else if (request.target == XCB_ATOM_STRING || request.target == m_Atoms[TEXT_PLAIN])
      {
        const plUiArray<char> latin1 = Utf8ToLatin1(m_sClipboard);
        if (latin1.size() + 64 < m_uiMaxRequestBytes)
        {
          xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, request.requestor, property, request.target, 8, latin1.size(), latin1.data());
          notify.property = property;
        }
      }
    }

    xcb_send_event(m_pConnection, 0, request.requestor, XCB_EVENT_MASK_NO_EVENT, reinterpret_cast<const char*>(&notify));
    xcb_flush(m_pConnection);
  }

  bool plUiLinuxXcbWindowSystem::SetClipboardText(plUiStringView sText)
  {
    m_sClipboard = sText;
    xcb_set_selection_owner(m_pConnection, m_Window, m_Atoms[CLIPBOARD], m_uiLastTime);

    xcb_get_selection_owner_reply_t* pReply = xcb_get_selection_owner_reply(m_pConnection, xcb_get_selection_owner(m_pConnection, m_Atoms[CLIPBOARD]), nullptr);
    m_bOwnsClipboard = pReply != nullptr && pReply->owner == m_Window;
    free(pReply);

    if (!m_bOwnsClipboard)
      m_sClipboard.clear();
    return m_bOwnsClipboard;
  }

  bool plUiLinuxXcbWindowSystem::WaitForEvent(plUiTimePoint deadline, const plUiFunction<bool(xcb_generic_event_t*)>& match, xcb_generic_event_t*& out_pEvent)
  {
    out_pEvent = nullptr;
    while (true)
    {
      while (xcb_generic_event_t* pEvent = xcb_poll_for_event(m_pConnection))
      {
        if (match(pEvent))
        {
          out_pEvent = pEvent;
          return true;
        }

        // Another program may ask for our own selection meanwhile; everything else waits for the next Dispatch().
        if ((pEvent->response_type & 0x7F) == XCB_SELECTION_REQUEST)
        {
          HandleSelectionRequest(*reinterpret_cast<xcb_selection_request_event_t*>(pEvent));
          free(pEvent);
        }
        else
        {
          m_Queued.push_back(pEvent);
        }
      }

      if (xcb_connection_has_error(m_pConnection) != 0)
        return false;

      const plUiDuration remaining = deadline - plUiTime::Now();
      if (remaining <= plUiDuration::zero())
        return false;

      pollfd fd = {xcb_get_file_descriptor(m_pConnection), POLLIN, 0};
      poll(&fd, 1, static_cast<int>(plUiTime::ToMilliseconds(remaining)) + 1);
    }
  }

  bool plUiLinuxXcbWindowSystem::ReadSelectionProperty(plUiString& out_sText, xcb_atom_t& out_type)
  {
    xcb_get_property_reply_t* pReply = xcb_get_property_reply(m_pConnection,
      xcb_get_property(m_pConnection, 1, m_Window, m_Atoms[PL_SELECTION], XCB_GET_PROPERTY_TYPE_ANY, 0, 0x1FFFFFFF), nullptr);
    if (pReply == nullptr)
      return false;

    out_type = pReply->type;
    const std::uint32_t uiLength = static_cast<std::uint32_t>(xcb_get_property_value_length(pReply));
    const std::uint8_t* pData = static_cast<const std::uint8_t*>(xcb_get_property_value(pReply));
    if (out_type == XCB_ATOM_STRING)
      AppendLatin1AsUtf8(out_sText, pData, uiLength);
    else if (out_type != m_Atoms[INCR])
      out_sText.append(plUiStringView(reinterpret_cast<const char*>(pData), uiLength));

    free(pReply);
    return true;
  }

  bool plUiLinuxXcbWindowSystem::GetClipboardText(plUiString& out_sText)
  {
    out_sText.clear();
    if (m_bOwnsClipboard)
    {
      out_sText = m_sClipboard;
      return !out_sText.empty();
    }

    const plUiTimePoint deadline = plUiTime::Now() + plUiTime::Milliseconds(kClipboardTimeoutMs);

    // UTF-8 first; programs that only offer Latin-1 answer the second request.
    for (xcb_atom_t target : {m_Atoms[UTF8_STRING], static_cast<xcb_atom_t>(XCB_ATOM_STRING)})
    {
      xcb_delete_property(m_pConnection, m_Window, m_Atoms[PL_SELECTION]);
      xcb_convert_selection(m_pConnection, m_Window, m_Atoms[CLIPBOARD], target, m_Atoms[PL_SELECTION], m_uiLastTime);
      xcb_flush(m_pConnection);

      xcb_generic_event_t* pNotify = nullptr;
      const xcb_window_t window = m_Window;
      if (!WaitForEvent(deadline, [window](xcb_generic_event_t* pEvent)
            { return (pEvent->response_type & 0x7F) == XCB_SELECTION_NOTIFY && reinterpret_cast<xcb_selection_notify_event_t*>(pEvent)->requestor == window; },
            pNotify))
        return false;

      const xcb_atom_t property = reinterpret_cast<xcb_selection_notify_event_t*>(pNotify)->property;
      free(pNotify);
      if (property == XCB_ATOM_NONE)
        continue;

      xcb_atom_t type = XCB_ATOM_NONE;
      if (!ReadSelectionProperty(out_sText, type))
        return false;

      if (type == m_Atoms[INCR])
      {
        // Large text comes in chunks: each new value of the property is the next one, an empty value ends it.
        const xcb_atom_t selectionProperty = m_Atoms[PL_SELECTION];
        while (true)
        {
          xcb_generic_event_t* pChunk = nullptr;
          if (!WaitForEvent(deadline + plUiTime::Seconds(2.0), [window, selectionProperty](xcb_generic_event_t* pEvent)
                {
                if ((pEvent->response_type & 0x7F) != XCB_PROPERTY_NOTIFY)
                  return false;
                const auto* p = reinterpret_cast<xcb_property_notify_event_t*>(pEvent);
                return p->window == window && p->atom == selectionProperty && p->state == XCB_PROPERTY_NEW_VALUE; },
                pChunk))
          {
            out_sText.clear();
            return false;
          }
          free(pChunk);

          const std::uint32_t uiBefore = out_sText.size();
          if (!ReadSelectionProperty(out_sText, type))
            return false;
          if (out_sText.size() == uiBefore)
            break;
        }
      }

      return !out_sText.empty();
    }

    return false;
  }
} // namespace

std::unique_ptr<plUiLinuxWindowSystem> plUiCreateLinuxXcbWindowSystem()
{
  auto pSystem = std::make_unique<plUiLinuxXcbWindowSystem>();
  if (!pSystem->Connect())
    return nullptr;

  return pSystem;
}
