// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiPlatformLinux/Implementation/UiLinuxDBus.h>
#include <UiPlatformLinux/Implementation/UiLinuxIBus.h>

#include <cmath>

namespace
{
  constexpr const char* kPortalPath = "/org/freedesktop/IBus";
  constexpr const char* kPortalInterface = "org.freedesktop.IBus.Portal";
  constexpr const char* kContextInterface = "org.freedesktop.IBus.InputContext";
  constexpr const char* kServiceInterface = "org.freedesktop.IBus.Service";

  // Starting the daemon through bus activation can take a moment; after that, calls are quick.
  constexpr int kCreateTimeoutMs = 1500;

  // Keys wait for the daemon's answer. A hung daemon must not freeze typing for long.
  constexpr int kKeyTimeoutMs = 300;

  constexpr std::uint32_t kCapPreeditText = 1u << 0;
  constexpr std::uint32_t kCapFocus = 1u << 3;
  constexpr std::uint32_t kReleaseMask = 1u << 30;
  constexpr std::uint32_t kAttrBackground = 3;

  // X11 keycodes start at 8; IBus counts from the evdev code.
  constexpr std::uint32_t kXKeycodeOffset = 8;

  /// The byte offset of the character at index uiChar, as IBus counts positions in characters.
  std::uint32_t CharToByteOffset(plUiStringView sText, std::uint32_t uiChar)
  {
    std::size_t uiOffset = 0;
    for (std::uint32_t i = 0; i < uiChar && uiOffset < sText.size(); ++i)
      plUiUtf8::DecodeNext(sText, uiOffset);
    return static_cast<std::uint32_t>(uiOffset);
  }

  /// Steps into the struct at the iterator (after any variants). False when there is none.
  bool EnterStruct(plUiDBus::Iter iter, plUiDBus::Iter& out_fields)
  {
    const plUiDBus::Api* pApi = plUiDBus::GetApi();
    iter = plUiDBus::UnwrapVariants(iter);
    if (pApi->message_iter_get_arg_type(&iter) != plUiDBus::Struct)
      return false;
    pApi->message_iter_recurse(&iter, &out_fields);
    return true;
  }

  /// Reads an IBusText, serialised as (sa{sv}sv): its name, attachments, the text and an IBusAttrList (sa{sv}av),
  /// whose entries are IBusAttribute (sa{sv}uuuu): name, attachments, type, value, start and end in characters.
  /// The background attribute marks the clause being converted.
  bool ReadText(plUiDBus::Iter iter, plUiString& out_sText, std::uint32_t& out_uiTargetStart, std::uint32_t& out_uiTargetEnd)
  {
    const plUiDBus::Api* pApi = plUiDBus::GetApi();
    out_uiTargetStart = 0;
    out_uiTargetEnd = 0;

    plUiDBus::Iter fields;
    if (!EnterStruct(iter, fields))
      return false;

    pApi->message_iter_next(&fields); // name
    pApi->message_iter_next(&fields); // attachments
    if (!plUiDBus::ReadString(fields, out_sText))
      return false;
    pApi->message_iter_next(&fields);

    plUiDBus::Iter attrList;
    if (!EnterStruct(fields, attrList))
      return true;

    pApi->message_iter_next(&attrList); // name
    pApi->message_iter_next(&attrList); // attachments
    if (pApi->message_iter_get_arg_type(&attrList) != plUiDBus::Array)
      return true;

    plUiDBus::Iter attrs;
    pApi->message_iter_recurse(&attrList, &attrs);
    while (pApi->message_iter_get_arg_type(&attrs) != plUiDBus::Invalid)
    {
      plUiDBus::Iter attr;
      if (EnterStruct(attrs, attr))
      {
        std::uint32_t values[4] = {};
        pApi->message_iter_next(&attr); // name
        pApi->message_iter_next(&attr); // attachments
        bool bOk = true;
        for (std::uint32_t& ref_uiValue : values)
        {
          bOk = bOk && plUiDBus::ReadUInt32(attr, ref_uiValue);
          pApi->message_iter_next(&attr);
        }

        if (bOk && values[0] == kAttrBackground && values[3] > values[2])
        {
          out_uiTargetStart = CharToByteOffset(out_sText, values[2]);
          out_uiTargetEnd = CharToByteOffset(out_sText, values[3]);
          break;
        }
      }
      pApi->message_iter_next(&attrs);
    }
    return true;
  }
} // namespace

plUiLinuxIBusInputMethod::plUiLinuxIBusInputMethod(plUiPlatformLinuxWindow& ref_window, Host host, const char* szService)
  : m_Window(ref_window)
  , m_Host(std::move(host))
  , m_sService(szService)
{
}

plUiLinuxIBusInputMethod::~plUiLinuxIBusInputMethod()
{
  Disconnect();
}

bool plUiLinuxIBusInputMethod::Connect()
{
  if (m_pBus != nullptr)
    return true;
  if (m_bConnectFailed)
    return false;

  // Whatever happens, one attempt: a desktop without the service should not pay for a call on every focus change.
  m_bConnectFailed = true;

  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  if (pApi == nullptr)
    return false;

  m_pBus = plUiDBus::OpenSessionBus();
  if (m_pBus == nullptr)
    return false;

  DBusMessage* pCall = pApi->message_new_method_call(m_sService.c_str(), kPortalPath, kPortalInterface, "CreateInputContext");
  plUiDBus::Iter args;
  pApi->message_iter_init_append(pCall, &args);
  plUiDBus::AppendString(args, "PlasmaUI");

  plUiString sError;
  DBusMessage* pReply = plUiDBus::Call(m_pBus, pCall, kCreateTimeoutMs, &sError);
  pApi->message_unref(pCall);
  if (pReply == nullptr)
  {
    plUiLog::Debug("UiPlatformLinux: No input method service {} ({}); keys go straight to the window.", m_sService, sError);
    Disconnect();
    return false;
  }

  plUiDBus::Iter result;
  if (pApi->message_iter_init(pReply, &result))
    plUiDBus::ReadString(result, m_sContextPath);
  pApi->message_unref(pReply);

  if (m_sContextPath.empty())
  {
    Disconnect();
    return false;
  }

  // The portal sends the context's signals to us alone, but a match also lets through a daemon that broadcasts them.
  const plUiString sMatch = plUiString8::Format("type='signal',interface='{}',path='{}'", kContextInterface, m_sContextPath);
  plUiDBus::Error error;
  pApi->error_init(&error);
  pApi->bus_add_match(m_pBus, sMatch.c_str(), &error);
  if (pApi->error_is_set(&error))
    pApi->error_free(&error);

  DBusMessage* pCaps = NewContextCall("SetCapabilities");
  pApi->message_iter_init_append(pCaps, &args);
  plUiDBus::AppendUInt32(args, kCapPreeditText | kCapFocus);
  plUiDBus::Send(m_pBus, pCaps);
  pApi->connection_flush(m_pBus);

  m_bConnectFailed = false;
  plUiLinuxEventSource::Register(this);
  m_bRegistered = true;
  return true;
}

void plUiLinuxIBusInputMethod::Disconnect()
{
  if (m_bRegistered)
  {
    plUiLinuxEventSource::Unregister(this);
    m_bRegistered = false;
  }

  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  if (m_pBus != nullptr && pApi != nullptr)
  {
    if (!m_sContextPath.empty())
    {
      plUiDBus::Send(m_pBus, pApi->message_new_method_call(m_sService.c_str(), m_sContextPath.c_str(), kServiceInterface, "Destroy"));
      pApi->connection_flush(m_pBus);
    }
    pApi->connection_close(m_pBus);
    pApi->connection_unref(m_pBus);
  }

  m_pBus = nullptr;
  m_sContextPath.clear();
  m_bFocusedIn = false;
}

DBusMessage* plUiLinuxIBusInputMethod::NewContextCall(const char* szMethod) const
{
  return plUiDBus::GetApi()->message_new_method_call(m_sService.c_str(), m_sContextPath.c_str(), kContextInterface, szMethod);
}

void plUiLinuxIBusInputMethod::UpdateFocus()
{
  const bool bWanted = m_bWindowFocused && m_bTextInputActive;
  if (bWanted == m_bFocusedIn)
    return;

  if (bWanted && !Connect())
    return;
  if (m_pBus == nullptr)
    return;

  m_bFocusedIn = bWanted;
  plUiDBus::Send(m_pBus, NewContextCall(bWanted ? "FocusIn" : "FocusOut"));
  if (bWanted)
    SendCursorLocation();
  plUiDBus::GetApi()->connection_flush(m_pBus);

  if (!bWanted)
  {
    // The field that showed the composition is gone; the window drops it too.
    m_Preedit.Clear();
    m_bPreeditVisible = false;
  }
}

void plUiLinuxIBusInputMethod::SendCursorLocation()
{
  if (!m_bFocusedIn)
    return;

  const plUiVec2 vOrigin = m_Host.m_GetScreenOrigin ? m_Host.m_GetScreenOrigin() : plUiVec2(0.0f, 0.0f);
  const std::int32_t values[] = {
    static_cast<std::int32_t>(std::lround(vOrigin.x + m_Caret.x)),
    static_cast<std::int32_t>(std::lround(vOrigin.y + m_Caret.y)),
    static_cast<std::int32_t>(std::lround(m_Caret.width)),
    static_cast<std::int32_t>(std::lround(m_Caret.height)),
  };

  DBusMessage* pCall = NewContextCall("SetCursorLocation");
  plUiDBus::Iter args;
  plUiDBus::GetApi()->message_iter_init_append(pCall, &args);
  for (std::int32_t iValue : values)
    plUiDBus::AppendInt32(args, iValue);
  plUiDBus::Send(m_pBus, pCall);
}

bool plUiLinuxIBusInputMethod::FilterKey(std::uint32_t uiKeycode, std::uint32_t uiKeysym, bool bPressed)
{
  // Only a focused text field composes; every other key, shortcuts included, goes straight to the window.
  if (!m_bFocusedIn || m_pBus == nullptr)
    return false;

  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  std::uint32_t uiState = m_Host.m_GetModifierMask ? m_Host.m_GetModifierMask() : 0;
  if (!bPressed)
    uiState |= kReleaseMask;

  DBusMessage* pCall = NewContextCall("ProcessKeyEvent");
  plUiDBus::Iter args;
  pApi->message_iter_init_append(pCall, &args);
  plUiDBus::AppendUInt32(args, uiKeysym);
  plUiDBus::AppendUInt32(args, uiKeycode >= kXKeycodeOffset ? uiKeycode - kXKeycodeOffset : uiKeycode);
  plUiDBus::AppendUInt32(args, uiState);

  DBusMessage* pReply = plUiDBus::Call(m_pBus, pCall, kKeyTimeoutMs);
  pApi->message_unref(pCall);

  bool bHandled = false;
  if (pReply != nullptr)
  {
    plUiDBus::Iter result;
    if (pApi->message_iter_init(pReply, &result))
      plUiDBus::ReadBool(result, bHandled);
    pApi->message_unref(pReply);
  }

  // The text the key committed or composed came before the reply; hand it over with this key, not a frame later.
  ReadMessages();
  return bHandled;
}

void plUiLinuxIBusInputMethod::SetTextInputActive(bool bActive)
{
  m_bTextInputActive = bActive;
  UpdateFocus();
}

void plUiLinuxIBusInputMethod::SetCaretRect(const plUiRect& caretRect)
{
  m_Caret = caretRect;
  if (m_bFocusedIn && m_pBus != nullptr)
  {
    SendCursorLocation();
    plUiDBus::GetApi()->connection_flush(m_pBus);
  }
}

void plUiLinuxIBusInputMethod::SetWindowFocused(bool bFocused)
{
  m_bWindowFocused = bFocused;
  UpdateFocus();
}

int plUiLinuxIBusInputMethod::GetFileDescriptor() const
{
  int iFd = -1;
  if (m_pBus == nullptr || !plUiDBus::GetApi()->connection_get_unix_fd(m_pBus, &iFd))
    return -1;
  return iFd;
}

bool plUiLinuxIBusInputMethod::HasPendingEvents() const
{
  return m_pBus != nullptr && plUiDBus::GetApi()->connection_get_dispatch_status(m_pBus) == 0; // DBUS_DISPATCH_DATA_REMAINS
}

void plUiLinuxIBusInputMethod::Dispatch(plUiWindowEvents& ref_events)
{
  // Every window's dispatch calls this; what arrives belongs to our window, which collects it itself.
  PLUI_IGNORE_UNUSED(ref_events);
  ReadMessages();
}

void plUiLinuxIBusInputMethod::ReadMessages()
{
  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  if (m_pBus == nullptr || pApi == nullptr)
    return;

  pApi->connection_read_write(m_pBus, 0);
  while (DBusMessage* pMessage = pApi->connection_pop_message(m_pBus))
  {
    HandleMessage(pMessage);
    pApi->message_unref(pMessage);
  }

  if (!pApi->connection_get_is_connected(m_pBus))
  {
    plUiLog::Warning("UiPlatformLinux: The input method service went away; keys go straight to the window.");
    m_Window.SetImeComposition(plUiImeComposition());
    Disconnect();
  }
}

void plUiLinuxIBusInputMethod::HandleMessage(DBusMessage* pMessage)
{
  const plUiDBus::Api* pApi = plUiDBus::GetApi();
  const char* szPath = pApi->message_get_path(pMessage);
  if (szPath == nullptr || m_sContextPath != szPath)
    return;

  plUiDBus::Iter args;
  const bool bHasArgs = pApi->message_iter_init(pMessage, &args) != 0;

  if (pApi->message_is_signal(pMessage, kContextInterface, "CommitText"))
  {
    plUiString sText;
    std::uint32_t uiStart = 0, uiEnd = 0;
    if (bHasArgs && ReadText(args, sText, uiStart, uiEnd))
    {
      m_Preedit.Clear();
      m_Window.SetImeComposition(plUiImeComposition());
      m_Window.CommitText(sText);
    }
  }
  else if (pApi->message_is_signal(pMessage, kContextInterface, "UpdatePreeditText"))
  {
    plUiImeComposition preedit;
    if (!bHasArgs || !ReadText(args, preedit.m_sText, preedit.m_uiTargetStart, preedit.m_uiTargetEnd))
      return;

    std::uint32_t uiCursor = 0;
    pApi->message_iter_next(&args);
    plUiDBus::ReadUInt32(args, uiCursor);
    preedit.m_uiCaret = CharToByteOffset(preedit.m_sText, uiCursor);

    bool bVisible = true;
    pApi->message_iter_next(&args);
    plUiDBus::ReadBool(args, bVisible);

    m_Preedit = preedit;
    m_bPreeditVisible = bVisible;
    m_Window.SetImeComposition(m_bPreeditVisible ? m_Preedit : plUiImeComposition());
  }
  else if (pApi->message_is_signal(pMessage, kContextInterface, "ShowPreeditText"))
  {
    m_bPreeditVisible = true;
    m_Window.SetImeComposition(m_Preedit);
  }
  else if (pApi->message_is_signal(pMessage, kContextInterface, "HidePreeditText"))
  {
    m_bPreeditVisible = false;
    m_Window.SetImeComposition(plUiImeComposition());
  }
}
