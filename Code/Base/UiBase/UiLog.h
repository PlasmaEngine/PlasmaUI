// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <format>

enum class plUiLogLevel : std::uint8_t
{
  Debug,   ///< details for whoever works on Plasma UI; off unless the handler shows them
  Info,
  Success, ///< something finished that the user waited for
  Warning,
  Error
};

/// Receives every log message. The message is valid only during the call.
using plUiLogHandler = void (*)(plUiLogLevel level, plUiStringView sMessage, void* pUserData);

/// Sends log messages to fnHandler instead of the default, which writes warnings and errors to stderr and the rest to
/// stdout (and, on Windows, everything to the debugger). nullptr restores the default. Safe from any thread, but meant
/// for startup.
PLUI_BASE_API void plUiSetLogHandler(plUiLogHandler fnHandler, void* pUserData = nullptr);

/// Sends one message to the handler. Safe from any thread.
PLUI_BASE_API void plUiLogMessage(plUiLogLevel level, plUiStringView sMessage);

/// Formats with std::format and logs:
///
///   plUiLog::Error("Could not open '{}' ({} bytes)", sPath, uiSize);
namespace plUiLog
{
  template <typename... Args>
  void Write(plUiLogLevel level, std::format_string<Args...> fmt, Args&&... args)
  {
    const std::string sText = std::format(fmt, std::forward<Args>(args)...);
    plUiLogMessage(level, sText);
  }

  template <typename... Args>
  void Debug(std::format_string<Args...> fmt, Args&&... args)
  {
    Write(plUiLogLevel::Debug, fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  void Info(std::format_string<Args...> fmt, Args&&... args)
  {
    Write(plUiLogLevel::Info, fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  void Success(std::format_string<Args...> fmt, Args&&... args)
  {
    Write(plUiLogLevel::Success, fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  void Warning(std::format_string<Args...> fmt, Args&&... args)
  {
    Write(plUiLogLevel::Warning, fmt, std::forward<Args>(args)...);
  }

  template <typename... Args>
  void Error(std::format_string<Args...> fmt, Args&&... args)
  {
    Write(plUiLogLevel::Error, fmt, std::forward<Args>(args)...);
  }
} // namespace plUiLog
