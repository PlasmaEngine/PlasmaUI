// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiString.h>

/// \file
/// A small client for the D-Bus session bus on top of libdbus-1, which is loaded at run time: every desktop has it,
/// and loading it keeps it out of the build requirements. Only what the shell and the portal need is declared.

struct DBusConnection;
struct DBusMessage;

namespace plUiDBus
{
  using Bool = std::uint32_t;

  struct Error
  {
    const char* m_szName = nullptr;
    const char* m_szMessage = nullptr;
    unsigned int m_uiDummy : 5 = 0;
    void* m_pPadding = nullptr;
  };

  /// Matches libdbus's DBusMessageIter, which callers allocate; it is 72 bytes on 64-bit systems.
  struct Iter
  {
    alignas(8) unsigned char m_Data[128] = {};
  };

  enum Type : int
  {
    Invalid = 0,
    Byte = 'y',
    Boolean = 'b',
    UInt32 = 'u',
    Int32 = 'i',
    String = 's',
    ObjectPath = 'o',
    Array = 'a',
    Variant = 'v',
    Struct = 'r',
    DictEntry = 'e',
  };

  /// The libdbus functions, or nullptr when libdbus-1.so.3 is not installed.
  struct Api
  {
    void (*error_init)(Error*);
    void (*error_free)(Error*);
    Bool (*error_is_set)(const Error*);
    DBusConnection* (*bus_get_private)(int, Error*);
    void (*connection_set_exit_on_disconnect)(DBusConnection*, Bool);
    void (*connection_close)(DBusConnection*);
    void (*connection_unref)(DBusConnection*);
    const char* (*bus_get_unique_name)(DBusConnection*);
    void (*bus_add_match)(DBusConnection*, const char*, Error*);
    void (*bus_remove_match)(DBusConnection*, const char*, Error*);
    DBusMessage* (*message_new_method_call)(const char*, const char*, const char*, const char*);
    void (*message_unref)(DBusMessage*);
    DBusMessage* (*connection_send_with_reply_and_block)(DBusConnection*, DBusMessage*, int, Error*);
    Bool (*connection_read_write)(DBusConnection*, int);
    DBusMessage* (*connection_pop_message)(DBusConnection*);
    int (*connection_get_dispatch_status)(DBusConnection*);
    Bool (*connection_get_unix_fd)(DBusConnection*, int*);
    Bool (*connection_get_is_connected)(DBusConnection*);
    void (*connection_flush)(DBusConnection*);
    Bool (*connection_send)(DBusConnection*, DBusMessage*, std::uint32_t*);
    Bool (*message_is_signal)(DBusMessage*, const char*, const char*);
    const char* (*message_get_path)(DBusMessage*);
    Bool (*message_iter_init)(DBusMessage*, Iter*);
    void (*message_iter_init_append)(DBusMessage*, Iter*);
    Bool (*message_iter_append_basic)(Iter*, int, const void*);
    Bool (*message_iter_open_container)(Iter*, int, const char*, Iter*);
    Bool (*message_iter_close_container)(Iter*, Iter*);
    Bool (*message_iter_append_fixed_array)(Iter*, int, const void*, int);
    int (*message_iter_get_arg_type)(Iter*);
    void (*message_iter_get_basic)(Iter*, void*);
    Bool (*message_iter_next)(Iter*);
    void (*message_iter_recurse)(Iter*, Iter*);
  };

  /// libdbus, loaded on first use. nullptr when it is not installed.
  const Api* GetApi();

  /// The process's private session bus connection, opened on first use. nullptr without a session bus.
  DBusConnection* GetSessionBus();

  /// Opens another private session bus connection, for a client that reads its own messages (such as the input
  /// method), so it neither takes the portal's messages nor loses its own to it. The caller closes and unrefs it.
  DBusConnection* OpenSessionBus();

  /// Calls a method and waits for the reply. Returns nullptr on failure and puts the D-Bus error name, such as
  /// org.freedesktop.DBus.Error.ServiceUnknown, into out_sError. The caller unrefs the reply.
  DBusMessage* Call(DBusMessage* pMessage, int iTimeoutMs, plUiString* out_pErrorName = nullptr);

  /// Call() on another connection.
  DBusMessage* Call(DBusConnection* pBus, DBusMessage* pMessage, int iTimeoutMs, plUiString* out_pErrorName = nullptr);

  /// Sends a method call without waiting for its reply, and unrefs it.
  void Send(DBusConnection* pBus, DBusMessage* pMessage);

  // Appending, for building method calls.
  void AppendString(Iter& ref_iter, const char* szValue);
  void AppendObjectPath(Iter& ref_iter, const char* szValue);
  void AppendUInt32(Iter& ref_iter, std::uint32_t uiValue);
  void AppendInt32(Iter& ref_iter, std::int32_t iValue);
  void AppendBool(Iter& ref_iter, bool bValue);

  /// One {sv} entry of an a{sv} dictionary whose value is built by writeValue into the open variant.
  void AppendDictEntry(Iter& ref_dict, const char* szKey, const char* szSignature, plUiFunction<void(Iter&)> writeValue);
  void AppendDictString(Iter& ref_dict, const char* szKey, const char* szValue);
  void AppendDictBool(Iter& ref_dict, const char* szKey, bool bValue);

  /// A byte string with its terminating zero, as the portal wants paths ("ay").
  void AppendDictByteString(Iter& ref_dict, const char* szKey, const char* szValue);

  // Reading.

  /// Steps into variants until a value of another type comes; returns the iterator at that value.
  Iter UnwrapVariants(Iter iter);
  bool ReadString(Iter& ref_iter, plUiString& out_sValue);
  bool ReadUInt32(Iter& ref_iter, std::uint32_t& out_uiValue);
  bool ReadBool(Iter& ref_iter, bool& out_bValue);

  /// Calls visit for each key of an a{sv} dictionary with the iterator at the variant.
  void ForEachDictEntry(Iter& ref_dict, plUiFunction<void(const char*, Iter&)> visit);

  /// Calls onSignal for every message waiting on the session bus without blocking.
  void DispatchPending(plUiFunction<void(DBusMessage*)> onMessage);
} // namespace plUiDBus
