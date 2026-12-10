// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiPlatformLinux/Implementation/UiLinuxDBus.h>

#include <cstring>
#include <dlfcn.h>

namespace
{
  constexpr int kBusSession = 0;

  template <typename Fn>
  bool Load(void* pLibrary, Fn& out_fn, const char* szName)
  {
    out_fn = reinterpret_cast<Fn>(dlsym(pLibrary, szName));
    return out_fn != nullptr;
  }

  const plUiDBus::Api* LoadApi()
  {
    void* pLib = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if (pLib == nullptr)
      return nullptr;

    static plUiDBus::Api s_Api;
    plUiDBus::Api& a = s_Api;
    bool bOk = true;
    bOk &= Load(pLib, a.error_init, "dbus_error_init");
    bOk &= Load(pLib, a.error_free, "dbus_error_free");
    bOk &= Load(pLib, a.error_is_set, "dbus_error_is_set");
    bOk &= Load(pLib, a.bus_get_private, "dbus_bus_get_private");
    bOk &= Load(pLib, a.connection_set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect");
    bOk &= Load(pLib, a.connection_close, "dbus_connection_close");
    bOk &= Load(pLib, a.connection_unref, "dbus_connection_unref");
    bOk &= Load(pLib, a.bus_get_unique_name, "dbus_bus_get_unique_name");
    bOk &= Load(pLib, a.bus_add_match, "dbus_bus_add_match");
    bOk &= Load(pLib, a.bus_remove_match, "dbus_bus_remove_match");
    bOk &= Load(pLib, a.message_new_method_call, "dbus_message_new_method_call");
    bOk &= Load(pLib, a.message_unref, "dbus_message_unref");
    bOk &= Load(pLib, a.connection_send_with_reply_and_block, "dbus_connection_send_with_reply_and_block");
    bOk &= Load(pLib, a.connection_read_write, "dbus_connection_read_write");
    bOk &= Load(pLib, a.connection_pop_message, "dbus_connection_pop_message");
    bOk &= Load(pLib, a.connection_get_dispatch_status, "dbus_connection_get_dispatch_status");
    bOk &= Load(pLib, a.connection_get_unix_fd, "dbus_connection_get_unix_fd");
    bOk &= Load(pLib, a.connection_get_is_connected, "dbus_connection_get_is_connected");
    bOk &= Load(pLib, a.connection_flush, "dbus_connection_flush");
    bOk &= Load(pLib, a.connection_send, "dbus_connection_send");
    bOk &= Load(pLib, a.message_is_signal, "dbus_message_is_signal");
    bOk &= Load(pLib, a.message_get_path, "dbus_message_get_path");
    bOk &= Load(pLib, a.message_iter_init, "dbus_message_iter_init");
    bOk &= Load(pLib, a.message_iter_init_append, "dbus_message_iter_init_append");
    bOk &= Load(pLib, a.message_iter_append_basic, "dbus_message_iter_append_basic");
    bOk &= Load(pLib, a.message_iter_open_container, "dbus_message_iter_open_container");
    bOk &= Load(pLib, a.message_iter_close_container, "dbus_message_iter_close_container");
    bOk &= Load(pLib, a.message_iter_append_fixed_array, "dbus_message_iter_append_fixed_array");
    bOk &= Load(pLib, a.message_iter_get_arg_type, "dbus_message_iter_get_arg_type");
    bOk &= Load(pLib, a.message_iter_get_basic, "dbus_message_iter_get_basic");
    bOk &= Load(pLib, a.message_iter_next, "dbus_message_iter_next");
    bOk &= Load(pLib, a.message_iter_recurse, "dbus_message_iter_recurse");

    if (!bOk)
    {
      plUiLog::Warning("UiPlatformLinux: libdbus-1 lacks functions the desktop portal client needs.");
      return nullptr;
    }

    // The library stays loaded for the life of the process.
    return &s_Api;
  }
} // namespace

const plUiDBus::Api* plUiDBus::GetApi()
{
  static const Api* s_pApi = LoadApi();
  return s_pApi;
}

DBusConnection* plUiDBus::OpenSessionBus()
{
  const Api* pApi = GetApi();
  if (pApi == nullptr)
    return nullptr;

  // A private connection: its messages are ours alone, so other libraries in the process using the shared session
  // connection do not take our signals from it, nor the other way round.
  Error error;
  pApi->error_init(&error);
  DBusConnection* pConnection = pApi->bus_get_private(kBusSession, &error);
  if (pApi->error_is_set(&error))
  {
    plUiLog::Debug("UiPlatformLinux: No D-Bus session bus ({}).", error.m_szMessage);
    pApi->error_free(&error);
    return nullptr;
  }

  pApi->connection_set_exit_on_disconnect(pConnection, 0);
  return pConnection;
}

DBusConnection* plUiDBus::GetSessionBus()
{
  static DBusConnection* s_pConnection = OpenSessionBus();

  if (s_pConnection != nullptr && !GetApi()->connection_get_is_connected(s_pConnection))
    return nullptr;

  return s_pConnection;
}

DBusMessage* plUiDBus::Call(DBusMessage* pMessage, int iTimeoutMs, plUiString* out_pErrorName)
{
  return Call(GetSessionBus(), pMessage, iTimeoutMs, out_pErrorName);
}

DBusMessage* plUiDBus::Call(DBusConnection* pBus, DBusMessage* pMessage, int iTimeoutMs, plUiString* out_pErrorName)
{
  const Api* pApi = GetApi();
  if (pApi == nullptr || pBus == nullptr || pMessage == nullptr)
    return nullptr;

  Error error;
  pApi->error_init(&error);
  DBusMessage* pReply = pApi->connection_send_with_reply_and_block(pBus, pMessage, iTimeoutMs, &error);
  if (pApi->error_is_set(&error))
  {
    if (out_pErrorName != nullptr)
      *out_pErrorName = error.m_szName;
    pApi->error_free(&error);
    return nullptr;
  }
  return pReply;
}

void plUiDBus::Send(DBusConnection* pBus, DBusMessage* pMessage)
{
  const Api* pApi = GetApi();
  if (pApi == nullptr || pMessage == nullptr)
    return;

  if (pBus != nullptr)
    pApi->connection_send(pBus, pMessage, nullptr);
  pApi->message_unref(pMessage);
}

void plUiDBus::AppendString(Iter& ref_iter, const char* szValue)
{
  GetApi()->message_iter_append_basic(&ref_iter, String, &szValue);
}

void plUiDBus::AppendObjectPath(Iter& ref_iter, const char* szValue)
{
  GetApi()->message_iter_append_basic(&ref_iter, ObjectPath, &szValue);
}

void plUiDBus::AppendUInt32(Iter& ref_iter, std::uint32_t uiValue)
{
  GetApi()->message_iter_append_basic(&ref_iter, UInt32, &uiValue);
}

void plUiDBus::AppendInt32(Iter& ref_iter, std::int32_t iValue)
{
  GetApi()->message_iter_append_basic(&ref_iter, Int32, &iValue);
}

void plUiDBus::AppendBool(Iter& ref_iter, bool bValue)
{
  const Bool b = bValue ? 1 : 0;
  GetApi()->message_iter_append_basic(&ref_iter, Boolean, &b);
}

void plUiDBus::AppendDictEntry(Iter& ref_dict, const char* szKey, const char* szSignature, plUiFunction<void(Iter&)> writeValue)
{
  const Api* pApi = GetApi();
  Iter entry;
  Iter variant;
  pApi->message_iter_open_container(&ref_dict, DictEntry, nullptr, &entry);
  AppendString(entry, szKey);
  pApi->message_iter_open_container(&entry, Variant, szSignature, &variant);
  writeValue(variant);
  pApi->message_iter_close_container(&entry, &variant);
  pApi->message_iter_close_container(&ref_dict, &entry);
}

void plUiDBus::AppendDictString(Iter& ref_dict, const char* szKey, const char* szValue)
{
  AppendDictEntry(ref_dict, szKey, "s", [szValue](Iter& v)
    { AppendString(v, szValue); });
}

void plUiDBus::AppendDictBool(Iter& ref_dict, const char* szKey, bool bValue)
{
  AppendDictEntry(ref_dict, szKey, "b", [bValue](Iter& v)
    { AppendBool(v, bValue); });
}

void plUiDBus::AppendDictByteString(Iter& ref_dict, const char* szKey, const char* szValue)
{
  AppendDictEntry(ref_dict, szKey, "ay", [szValue](Iter& v)
    {
    const Api* pApi = GetApi();
    Iter bytes;
    pApi->message_iter_open_container(&v, Array, "y", &bytes);
    const char* pData = szValue;
    pApi->message_iter_append_fixed_array(&bytes, Byte, &pData, static_cast<int>(std::strlen(szValue) + 1));
    pApi->message_iter_close_container(&v, &bytes); });
}

plUiDBus::Iter plUiDBus::UnwrapVariants(Iter iter)
{
  const Api* pApi = GetApi();
  while (pApi->message_iter_get_arg_type(&iter) == Variant)
  {
    Iter inner;
    pApi->message_iter_recurse(&iter, &inner);
    iter = inner;
  }
  return iter;
}

bool plUiDBus::ReadString(Iter& ref_iter, plUiString& out_sValue)
{
  const int iType = GetApi()->message_iter_get_arg_type(&ref_iter);
  if (iType != String && iType != ObjectPath)
    return false;

  const char* szValue = nullptr;
  GetApi()->message_iter_get_basic(&ref_iter, &szValue);
  out_sValue = szValue;
  return true;
}

bool plUiDBus::ReadUInt32(Iter& ref_iter, std::uint32_t& out_uiValue)
{
  if (GetApi()->message_iter_get_arg_type(&ref_iter) != UInt32)
    return false;

  GetApi()->message_iter_get_basic(&ref_iter, &out_uiValue);
  return true;
}

bool plUiDBus::ReadBool(Iter& ref_iter, bool& out_bValue)
{
  if (GetApi()->message_iter_get_arg_type(&ref_iter) != Boolean)
    return false;

  Bool b = 0;
  GetApi()->message_iter_get_basic(&ref_iter, &b);
  out_bValue = b != 0;
  return true;
}

void plUiDBus::ForEachDictEntry(Iter& ref_dict, plUiFunction<void(const char*, Iter&)> visit)
{
  const Api* pApi = GetApi();
  if (pApi->message_iter_get_arg_type(&ref_dict) != Array)
    return;

  Iter entries;
  pApi->message_iter_recurse(&ref_dict, &entries);
  while (pApi->message_iter_get_arg_type(&entries) == DictEntry)
  {
    Iter entry;
    pApi->message_iter_recurse(&entries, &entry);

    const char* szKey = nullptr;
    if (pApi->message_iter_get_arg_type(&entry) == String)
    {
      pApi->message_iter_get_basic(&entry, &szKey);
      pApi->message_iter_next(&entry);
      visit(szKey, entry);
    }

    pApi->message_iter_next(&entries);
  }
}

void plUiDBus::DispatchPending(plUiFunction<void(DBusMessage*)> onMessage)
{
  const Api* pApi = GetApi();
  DBusConnection* pBus = GetSessionBus();
  if (pApi == nullptr || pBus == nullptr)
    return;

  pApi->connection_read_write(pBus, 0);
  while (DBusMessage* pMessage = pApi->connection_pop_message(pBus))
  {
    onMessage(pMessage);
    pApi->message_unref(pMessage);
  }
}
