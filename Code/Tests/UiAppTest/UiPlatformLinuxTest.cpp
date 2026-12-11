// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>
#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_LINUX

#  include <UiBase/UiLog.h>
#  include <UiBase/UiTime.h>
#  include <UiPlatformLinux/UiPlatformShell.h>
#  include <UiPlatformLinux/UiPlatformWindow.h>

#  include <cstdlib>
#  include <atomic>
#  include <cstring>
#  include <thread>
#  include <xcb/xcb.h>
#  include <xkbcommon/xkbcommon-keysyms.h>

namespace
{
  bool HasDisplay()
  {
    const char* szDisplay = std::getenv("DISPLAY");
    return szDisplay != nullptr && szDisplay[0] != '\0';
  }

  xcb_atom_t InternAtom(xcb_connection_t* pConnection, const char* szName)
  {
    xcb_intern_atom_reply_t* pReply = xcb_intern_atom_reply(pConnection, xcb_intern_atom(pConnection, 0, static_cast<std::uint16_t>(std::strlen(szName)), szName), nullptr);
    const xcb_atom_t atom = pReply != nullptr ? pReply->atom : XCB_ATOM_NONE;
    free(pReply);
    return atom;
  }

  /// Pumps the window until done() holds or a second passes.
  template <typename DONE>
  bool PumpWindowUntil(plUiPlatformLinuxWindow& ref_window, plUiWindowEvents& out_events, DONE done)
  {
    const plUiTimePoint end = plUiTime::Now() + plUiTime::Seconds(1.0);
    plUiWindowEvents collected;
    while (plUiTime::Now() < end)
    {
      ref_window.WaitForEvents(plUiTime::Milliseconds(20));
      ref_window.DispatchMessages();

      plUiWindowEvents events;
      ref_window.CollectEvents(events);

      // Keep what happened across collections.
      plUiAppend(collected.m_Input.m_KeyEvents, events.m_Input.m_KeyEvents);
      plUiAppend(collected.m_Input.m_TypedChars, events.m_Input.m_TypedChars);
      for (int i = 0; i < static_cast<int>(plUiMouseButton::Count); ++i)
      {
        collected.m_Input.m_ButtonPressed[i] |= events.m_Input.m_ButtonPressed[i];
        collected.m_Input.m_ButtonReleased[i] |= events.m_Input.m_ButtonReleased[i];
      }
      collected.m_Input.m_vWheel += events.m_Input.m_vWheel;
      collected.m_Input.m_vMousePos = events.m_Input.m_vMousePos;
      collected.m_bPaintRequested |= events.m_bPaintRequested;
      collected.m_bMouseMoved |= events.m_bMouseMoved;

      if (done(collected))
        break;
    }
    out_events = collected;
    return done(collected);
  }

  /// Answers one request for its CLIPBOARD text, as another program would, on its own connection; Run() goes on a
  /// thread of its own.
  class ClipboardOwner
  {
  public:
    ClipboardOwner(xcb_connection_t* pConnection, xcb_window_t window, const char* szText)
      : m_pConnection(pConnection)
      , m_Window(window)
      , m_szText(szText)
    {
    }

    void Run()
    {
      const xcb_atom_t targets = InternAtom(m_pConnection, "TARGETS");
      const plUiTimePoint end = plUiTime::Now() + plUiTime::Seconds(3.0);
      while (plUiTime::Now() < end && !m_bDone)
      {
        xcb_generic_event_t* pEvent = xcb_poll_for_event(m_pConnection);
        if (pEvent == nullptr)
        {
          std::this_thread::sleep_for(std::chrono::milliseconds(2));
          continue;
        }

        if ((pEvent->response_type & 0x7F) == XCB_SELECTION_REQUEST)
        {
          const auto* pRequest = reinterpret_cast<xcb_selection_request_event_t*>(pEvent);
          xcb_selection_notify_event_t notify = {};
          notify.response_type = XCB_SELECTION_NOTIFY;
          notify.time = pRequest->time;
          notify.requestor = pRequest->requestor;
          notify.selection = pRequest->selection;
          notify.target = pRequest->target;
          notify.property = XCB_ATOM_NONE;
          if (pRequest->target != targets)
          {
            xcb_change_property(m_pConnection, XCB_PROP_MODE_REPLACE, pRequest->requestor, pRequest->property, pRequest->target, 8,
              static_cast<std::uint32_t>(std::strlen(m_szText)), m_szText);
            notify.property = pRequest->property;
            m_bDone = true;
          }
          xcb_send_event(m_pConnection, 0, pRequest->requestor, XCB_EVENT_MASK_NO_EVENT, reinterpret_cast<const char*>(&notify));
          xcb_flush(m_pConnection);
        }
        free(pEvent);
      }
    }

    xcb_connection_t* m_pConnection;
    xcb_window_t m_Window;
    const char* m_szText;
    std::atomic<bool> m_bDone{false};
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST_GROUP(UiPlatformLinux);

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, KeyMappingIsComplete)
{
  // Every key has a keysym that maps back to it.
  for (std::uint32_t k = static_cast<std::uint32_t>(plUiKey::None) + 1; k < static_cast<std::uint32_t>(plUiKey::Count); ++k)
  {
    const plUiKey key = static_cast<plUiKey>(k);
    const std::uint32_t uiKeysym = plUiPlatformLinuxWindow::GetKeysym(key);
    PLUI_TEST_BOOL_MSG(uiKeysym != 0, "plUiKey {} has no keysym", k);
    PLUI_TEST_BOOL_MSG(plUiPlatformLinuxWindow::TranslateKeysym(uiKeysym) == key, "plUiKey {} does not round-trip", k);
  }

  PLUI_TEST_INT(plUiPlatformLinuxWindow::GetKeysym(plUiKey::None), 0);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::GetKeysym(plUiKey::Count), 0);

  // Letters in either case, shifted digits and symbols, and the keypad map like the keys they share a cap with.
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_A) == plUiKey::A);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_z) == plUiKey::Z);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_exclam) == plUiKey::Key1);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_underscore) == plUiKey::Minus);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_ISO_Left_Tab) == plUiKey::Tab);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_KP_3) == plUiKey::Key3);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_KP_Enter) == plUiKey::Enter);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_F12) == plUiKey::F12);

  // Modifiers are not keys.
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_Shift_L) == plUiKey::None);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_Control_R) == plUiKey::None);
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::TranslateKeysym(XKB_KEY_Alt_L) == plUiKey::None);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, ClickCountAndText)
{
  const plUiVec2 vMax(4.0f, 4.0f);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(0, false, 0, 400, plUiVec2(1, 0), vMax), 1);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(1, true, 200, 400, plUiVec2(1, 0), vMax), 2);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(2, true, 200, 400, plUiVec2(1, 0), vMax), 3);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(3, true, 200, 400, plUiVec2(1, 0), vMax), 1);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(1, true, 500, 400, plUiVec2(1, 0), vMax), 1);
  PLUI_TEST_INT(plUiPlatformLinuxWindow::NextClickCount(1, true, 200, 400, plUiVec2(10, 0), vMax), 1);

  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::IsTypedCodePoint('a'));
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::IsTypedCodePoint(0x00E9));
  PLUI_TEST_BOOL(plUiPlatformLinuxWindow::IsTypedCodePoint(0x1F600));
  PLUI_TEST_BOOL(!plUiPlatformLinuxWindow::IsTypedCodePoint(0x08));
  PLUI_TEST_BOOL(!plUiPlatformLinuxWindow::IsTypedCodePoint(0x0D));
  PLUI_TEST_BOOL(!plUiPlatformLinuxWindow::IsTypedCodePoint(0x7F));
  PLUI_TEST_BOOL(!plUiPlatformLinuxWindow::IsTypedCodePoint(0xD800));
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, FileUris)
{
  PLUI_TEST_STRING(plUiPlatformShell::PathToFileUri("/home/user/My File#1.txt"), "file:///home/user/My%20File%231.txt");
  PLUI_TEST_STRING(plUiPlatformShell::PathToFileUri("/tmp/\xC3\xBC"), "file:///tmp/%C3%BC");
  PLUI_TEST_STRING(plUiPlatformShell::FileUriToPath("file:///home/user/My%20File%231.txt"), "/home/user/My File#1.txt");
  PLUI_TEST_STRING(plUiPlatformShell::FileUriToPath("file://localhost/tmp/a"), "/tmp/a");
  PLUI_TEST_STRING(plUiPlatformShell::FileUriToPath("file:///tmp/%C3%BC"), "/tmp/\xC3\xBC");
  PLUI_TEST_BOOL(plUiPlatformShell::FileUriToPath("https://example.com/a").empty());
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, SystemThemeAndAttention)
{
  // The query works with or without a desktop portal; either answer is valid on a test machine.
  const bool bLight = plUiPlatformShell::IsSystemLightTheme();
  PLUI_TEST_BOOL(bLight == plUiPlatformShell::IsSystemLightTheme());

  // Without a window, these do nothing.
  plUiPlatformLinuxWindow window;
  window.RequestAttention();
  window.CancelAttention();
  PLUI_TEST_BOOL(!window.IsOpen());
  PLUI_TEST_BOOL(window.GetNativeHandle() == nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, InputMethodSeam)
{
  struct FakeInputMethod : public plUiLinuxInputMethod
  {
    bool FilterKey(std::uint32_t, std::uint32_t, bool) override { return false; }
    void SetTextInputActive(bool bActive) override
    {
      m_bActive = bActive;
      ++m_uiActiveCalls;
    }
    void SetCaretRect(const plUiRect& caretRect) override { m_Caret = caretRect; }

    bool m_bActive = false;
    std::uint32_t m_uiActiveCalls = 0;
    plUiRect m_Caret = plUiRect(0, 0, 0, 0);
  };

  plUiPlatformLinuxWindow window;
  FakeInputMethod ime;
  window.SetInputMethod(&ime);

  // A text field that takes composed text turns the input method on, with the caret in physical pixels.
  plUiTextInputRequest request;
  request.m_bActive = true;
  request.m_bAllowIme = true;
  request.m_CaretRect = plUiRect(10, 20, 1, 16);
  window.SetTextInput(request);
  PLUI_TEST_BOOL(ime.m_bActive);
  const float fScale = window.GetDpiScale();
  PLUI_TEST_FLOAT(ime.m_Caret.x, 10.0f * fScale, 0.001f);
  PLUI_TEST_FLOAT(ime.m_Caret.height, 16.0f * fScale, 0.001f);

  // The same request again changes nothing.
  const std::uint32_t uiCalls = ime.m_uiActiveCalls;
  window.SetTextInput(request);
  PLUI_TEST_INT(ime.m_uiActiveCalls, uiCalls);

  // The input method shows a composition, then commits it.
  plUiImeComposition composition;
  composition.m_sText = "\xE3\x81\x8B";
  composition.m_uiCaret = 3;
  window.SetImeComposition(composition);

  plUiWindowEvents events;
  window.CollectEvents(events);
  PLUI_TEST_BOOL(events.m_Input.m_bImeChanged);
  PLUI_TEST_STRING(events.m_Input.m_Ime.m_sText, "\xE3\x81\x8B");

  // Held: the next collection still has it, but it did not change.
  window.CollectEvents(events);
  PLUI_TEST_BOOL(!events.m_Input.m_bImeChanged);
  PLUI_TEST_BOOL(events.m_Input.m_Ime.IsActive());

  window.SetImeComposition(plUiImeComposition());
  window.CommitText("\xE6\x97\xA5");
  window.CollectEvents(events);
  PLUI_TEST_BOOL(events.m_Input.m_bImeChanged && !events.m_Input.m_Ime.IsActive());
  if (PLUI_TEST_INT(events.m_Input.m_TypedChars.size(), 1))
    PLUI_TEST_INT(events.m_Input.m_TypedChars[0], 0x65E5);

  // A password field turns it off and ends any composition.
  window.SetImeComposition(composition);
  request.m_bAllowIme = false;
  window.SetTextInput(request);
  PLUI_TEST_BOOL(!ime.m_bActive);
  window.CollectEvents(events);
  PLUI_TEST_BOOL(!events.m_Input.m_Ime.IsActive());

  window.SetInputMethod(nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatformLinux, X11Window)
{
  if (!HasDisplay())
  {
    plUiLog::Warning("DISPLAY is not set: skipping the X11 window test.");
    return;
  }

  plUiPlatformLinuxWindow window;
  plUiWindowDesc desc;
  desc.m_sTitle = "UiAppTest \xE2\x80\x93 Linux";
  desc.m_Size = plUiSizeU32(320, 200);
  desc.m_MinSize = plUiSizeU32(160, 100);
  desc.m_bVisible = false;
  if (!PLUI_TEST_BOOL(window.Create(desc).Succeeded()))
    return;

  const float fScale = window.GetDpiScale();
  PLUI_TEST_BOOL(fScale > 0.0f);
  PLUI_TEST_BOOL(window.GetClientSize() == plUiSizeU32(static_cast<std::uint32_t>(320 * fScale + 0.5f), static_cast<std::uint32_t>(200 * fScale + 0.5f)));

  const plUiNativeWindow* pNative = static_cast<const plUiNativeWindow*>(window.GetNativeHandle());
  if (!PLUI_TEST_BOOL(pNative != nullptr && pNative->m_Kind == plUiNativeWindow::Kind::Xcb && pNative->m_uiWindow != 0))
    return;

  xcb_connection_t* pConnection = static_cast<xcb_connection_t*>(pNative->m_pDisplay);
  const xcb_window_t xWindow = static_cast<xcb_window_t>(pNative->m_uiWindow);

  // Showing the window maps it; the server then asks for a paint.
  window.Show();
  plUiWindowEvents events;
  PLUI_TEST_BOOL(PumpWindowUntil(window, events, [](const plUiWindowEvents& e) { return e.m_bPaintRequested; }));

  // A synthetic key press of the key that types 'a' on the layout, as the X server would send it.
  {
    xcb_get_keyboard_mapping_reply_t* pMapping = xcb_get_keyboard_mapping_reply(pConnection,
      xcb_get_keyboard_mapping(pConnection, xcb_get_setup(pConnection)->min_keycode, static_cast<std::uint8_t>(xcb_get_setup(pConnection)->max_keycode - xcb_get_setup(pConnection)->min_keycode + 1)), nullptr);
    xcb_keycode_t keycode = 0;
    if (pMapping != nullptr)
    {
      const xcb_keysym_t* pSyms = xcb_get_keyboard_mapping_keysyms(pMapping);
      const int iCount = xcb_get_keyboard_mapping_keysyms_length(pMapping);
      for (int i = 0; i < iCount && keycode == 0; ++i)
      {
        if (pSyms[i] == XKB_KEY_a)
          keycode = static_cast<xcb_keycode_t>(xcb_get_setup(pConnection)->min_keycode + i / pMapping->keysyms_per_keycode);
      }
      free(pMapping);
    }

    if (PLUI_TEST_BOOL(keycode != 0))
    {
      for (std::uint8_t uiType : {std::uint8_t(XCB_KEY_PRESS), std::uint8_t(XCB_KEY_RELEASE)})
      {
        xcb_key_press_event_t key = {};
        key.response_type = uiType;
        key.detail = keycode;
        key.root = xcb_setup_roots_iterator(xcb_get_setup(pConnection)).data->root;
        key.event = xWindow;
        key.same_screen = 1;
        xcb_send_event(pConnection, 0, xWindow, XCB_EVENT_MASK_KEY_PRESS | XCB_EVENT_MASK_KEY_RELEASE, reinterpret_cast<const char*>(&key));
      }
      xcb_flush(pConnection);

      PLUI_TEST_BOOL(PumpWindowUntil(window, events, [](const plUiWindowEvents& e) { return !e.m_Input.m_TypedChars.empty(); }));
      if (PLUI_TEST_INT(events.m_Input.m_KeyEvents.size(), 1))
      {
        PLUI_TEST_BOOL(events.m_Input.m_KeyEvents[0].m_Key == plUiKey::A);
        PLUI_TEST_BOOL(!events.m_Input.m_KeyEvents[0].m_bRepeat);
      }
      if (PLUI_TEST_INT(events.m_Input.m_TypedChars.size(), 1))
        PLUI_TEST_INT(events.m_Input.m_TypedChars[0], 'a');
    }
  }

  // A left click and a wheel step down, positions in physical pixels.
  {
    for (std::uint8_t uiButton : {std::uint8_t(1), std::uint8_t(5)})
    {
      for (std::uint8_t uiType : {std::uint8_t(XCB_BUTTON_PRESS), std::uint8_t(XCB_BUTTON_RELEASE)})
      {
        xcb_button_press_event_t button = {};
        button.response_type = uiType;
        button.detail = uiButton;
        button.event = xWindow;
        button.event_x = static_cast<std::int16_t>(40 * fScale);
        button.event_y = static_cast<std::int16_t>(30 * fScale);
        button.time = 1000;
        button.same_screen = 1;
        xcb_send_event(pConnection, 0, xWindow, XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE, reinterpret_cast<const char*>(&button));
      }
    }
    xcb_flush(pConnection);

    PLUI_TEST_BOOL(PumpWindowUntil(window, events, [](const plUiWindowEvents& e) { return e.m_Input.m_vWheel.y != 0.0f; }));
    PLUI_TEST_BOOL(events.m_Input.WasButtonPressed(plUiMouseButton::Left));
    PLUI_TEST_BOOL(events.m_Input.WasButtonReleased(plUiMouseButton::Left));
    PLUI_TEST_FLOAT(events.m_Input.m_vMousePos.x, 40.0f, 0.5f);
    PLUI_TEST_FLOAT(events.m_Input.m_vMousePos.y, 30.0f, 0.5f);
    PLUI_TEST_FLOAT(events.m_Input.m_vWheel.y, -static_cast<float>(plUiPlatformLinuxWindow::kWheelLinesPerStep) * plUiPlatformLinuxWindow::kWheelLinePixels, 0.001f);
  }

  // Clipboard, both ways, with a second X client standing in for another program.
  {
    int iScreen = 0;
    xcb_connection_t* pOther = xcb_connect(nullptr, &iScreen);
    if (PLUI_TEST_BOOL(xcb_connection_has_error(pOther) == 0))
    {
      xcb_screen_t* pScreen = xcb_setup_roots_iterator(xcb_get_setup(pOther)).data;
      const xcb_window_t otherWindow = xcb_generate_id(pOther);
      const std::uint32_t uiMask = XCB_EVENT_MASK_PROPERTY_CHANGE;
      xcb_create_window(pOther, XCB_COPY_FROM_PARENT, otherWindow, pScreen->root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, pScreen->root_visual, XCB_CW_EVENT_MASK, &uiMask);
      const xcb_atom_t clipboard = InternAtom(pOther, "CLIPBOARD");
      const xcb_atom_t utf8 = InternAtom(pOther, "UTF8_STRING");
      const xcb_atom_t property = InternAtom(pOther, "UI_APP_TEST");

      // Our window owns the clipboard; the other client reads it while the window keeps dispatching.
      PLUI_TEST_BOOL(plUiPlatformLinuxWindow::SetClipboardText("Plasma \xE2\x9C\x93 UI"));
      xcb_convert_selection(pOther, otherWindow, clipboard, utf8, property, XCB_CURRENT_TIME);
      xcb_flush(pOther);

      plUiString sReceived;
      const plUiTimePoint end = plUiTime::Now() + plUiTime::Seconds(2.0);
      while (sReceived.empty() && plUiTime::Now() < end)
      {
        window.DispatchMessages();
        while (xcb_generic_event_t* pEvent = xcb_poll_for_event(pOther))
        {
          if ((pEvent->response_type & 0x7F) == XCB_SELECTION_NOTIFY && reinterpret_cast<xcb_selection_notify_event_t*>(pEvent)->property == property)
          {
            xcb_get_property_reply_t* pReply = xcb_get_property_reply(pOther, xcb_get_property(pOther, 1, otherWindow, property, XCB_GET_PROPERTY_TYPE_ANY, 0, 1024), nullptr);
            if (pReply != nullptr)
            {
              sReceived.append(plUiStringView(static_cast<const char*>(xcb_get_property_value(pReply)), static_cast<std::uint32_t>(xcb_get_property_value_length(pReply))));
              free(pReply);
            }
          }
          free(pEvent);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      PLUI_TEST_STRING(sReceived, "Plasma \xE2\x9C\x93 UI");

      // Now the other client owns it, and the window asks for it.
      xcb_set_selection_owner(pOther, otherWindow, clipboard, XCB_CURRENT_TIME);
      xcb_flush(pOther);
      free(xcb_get_selection_owner_reply(pOther, xcb_get_selection_owner(pOther, clipboard), nullptr));
      window.DispatchMessages(); // SelectionClear

      ClipboardOwner owner(pOther, otherWindow, "from another program");
      std::thread ownerThread([&owner]() { owner.Run(); });
      plUiString sText;
      PLUI_TEST_BOOL(plUiPlatformLinuxWindow::GetClipboardText(sText));
      PLUI_TEST_STRING(sText, "from another program");
      ownerThread.join();

      xcb_destroy_window(pOther, otherWindow);
    }
    xcb_disconnect(pOther);
  }

  // Wake() ends a wait from another thread.
  {
    window.DispatchMessages();
    const plUiTimePoint start = plUiTime::Now();
    std::thread wake([&window]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      window.Wake();
    });
    PLUI_TEST_BOOL(window.WaitForEvents(plUiTime::Seconds(10)));
    PLUI_TEST_BOOL(plUiTime::ToSeconds(plUiTime::Now() - start) < 5.0);
    wake.join();
  }

  // The window manager's close button sends WM_DELETE_WINDOW; the window only flags it.
  {
    xcb_client_message_event_t close = {};
    close.response_type = XCB_CLIENT_MESSAGE;
    close.format = 32;
    close.window = xWindow;
    close.type = InternAtom(pConnection, "WM_PROTOCOLS");
    close.data.data32[0] = InternAtom(pConnection, "WM_DELETE_WINDOW");
    xcb_send_event(pConnection, 0, xWindow, XCB_EVENT_MASK_NO_EVENT, reinterpret_cast<const char*>(&close));
    xcb_flush(pConnection);

    const plUiTimePoint end = plUiTime::Now() + plUiTime::Seconds(1.0);
    while (window.IsOpen() && plUiTime::Now() < end)
    {
      window.WaitForEvents(plUiTime::Milliseconds(20));
      window.DispatchMessages();
    }
    PLUI_TEST_BOOL(!window.IsOpen());
    PLUI_TEST_BOOL(window.GetNativeHandle() != nullptr);
  }

  window.Destroy();
  PLUI_TEST_BOOL(window.GetNativeHandle() == nullptr);
}

#endif
