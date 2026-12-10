// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiTypes.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#if PLUI_PLATFORM_WINDOWS
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <malloc.h>
#  include <windows.h>
#endif

// --- Allocation ---

namespace
{
  void* DefaultAlloc(std::size_t uiSize, std::size_t uiAlignment, void*)
  {
    if (uiAlignment < alignof(std::max_align_t))
      uiAlignment = alignof(std::max_align_t);
#if PLUI_PLATFORM_WINDOWS
    return _aligned_malloc(uiSize == 0 ? 1 : uiSize, uiAlignment);
#else
    // aligned_alloc wants the size to be a multiple of the alignment.
    const std::size_t uiRounded = ((uiSize == 0 ? 1 : uiSize) + uiAlignment - 1) / uiAlignment * uiAlignment;
    return std::aligned_alloc(uiAlignment, uiRounded);
#endif
  }

  void DefaultFree(void* pPtr, void*)
  {
#if PLUI_PLATFORM_WINDOWS
    _aligned_free(pPtr);
#else
    std::free(pPtr);
#endif
  }

  struct Allocator
  {
    plUiAllocFunc m_fnAlloc = &DefaultAlloc;
    plUiFreeFunc m_fnFree = &DefaultFree;
    void* m_pUserData = nullptr;
  };

  Allocator& GetAllocator()
  {
    static Allocator s_Allocator;
    return s_Allocator;
  }
} // namespace

void plUiSetAllocator(plUiAllocFunc fnAlloc, plUiFreeFunc fnFree, void* pUserData)
{
  Allocator& a = GetAllocator();
  if (fnAlloc == nullptr || fnFree == nullptr)
  {
    a = Allocator();
    return;
  }
  a.m_fnAlloc = fnAlloc;
  a.m_fnFree = fnFree;
  a.m_pUserData = pUserData;
}

namespace plUiProfiler
{
  extern std::atomic<std::uint64_t> g_uiAllocationCount; // UiProfile.cpp
}

void* plUiAllocate(std::size_t uiSize, std::size_t uiAlignment)
{
  plUiProfiler::g_uiAllocationCount.fetch_add(1, std::memory_order_relaxed);
  const Allocator& a = GetAllocator();
  return a.m_fnAlloc(uiSize, uiAlignment, a.m_pUserData);
}

void plUiDeallocate(void* pPtr)
{
  if (pPtr == nullptr)
    return;
  const Allocator& a = GetAllocator();
  a.m_fnFree(pPtr, a.m_pUserData);
}

void plUiOutOfMemory(std::size_t uiSize)
{
  char szText[96];
  std::snprintf(szText, sizeof(szText), "Out of memory: an allocation of %zu bytes failed.", uiSize);
  plUiLogMessage(plUiLogLevel::Error, szText);
  std::abort();
}

// --- Logging ---

namespace
{
  void DefaultLogHandler(plUiLogLevel level, plUiStringView sMessage, void*)
  {
    static const char* const kPrefixes[] = {"Debug: ", "", "", "Warning: ", "Error: "};
    const char* szPrefix = kPrefixes[static_cast<int>(level)];
    std::FILE* pOut = level >= plUiLogLevel::Warning ? stderr : stdout;
    std::fprintf(pOut, "%s%.*s\n", szPrefix, static_cast<int>(sMessage.size()), sMessage.data());
    std::fflush(pOut);

#if PLUI_PLATFORM_WINDOWS
    std::string sLine(szPrefix);
    sLine.append(sMessage);
    sLine.push_back('\n');
    OutputDebugStringA(sLine.c_str());
#endif
  }

  struct LogState
  {
    std::mutex m_Mutex;
    plUiLogHandler m_fnHandler = &DefaultLogHandler;
    void* m_pUserData = nullptr;
  };

  LogState& GetLogState()
  {
    static LogState s_State;
    return s_State;
  }
} // namespace

void plUiSetLogHandler(plUiLogHandler fnHandler, void* pUserData)
{
  LogState& s = GetLogState();
  std::lock_guard<std::mutex> lock(s.m_Mutex);
  s.m_fnHandler = fnHandler != nullptr ? fnHandler : &DefaultLogHandler;
  s.m_pUserData = fnHandler != nullptr ? pUserData : nullptr;
}

void plUiLogMessage(plUiLogLevel level, plUiStringView sMessage)
{
  LogState& s = GetLogState();
  plUiLogHandler fnHandler;
  void* pUserData;
  {
    std::lock_guard<std::mutex> lock(s.m_Mutex);
    fnHandler = s.m_fnHandler;
    pUserData = s.m_pUserData;
  }
  fnHandler(level, sMessage, pUserData);
}

// --- Asserts ---

void plUiAssertFailed(const char* szExpression, const char* szFile, int iLine, const char* szMessage)
{
  std::string sText = "Assert failed: ";
  sText += szExpression;
  if (szMessage != nullptr && szMessage[0] != '\0')
  {
    sText += " (";
    sText += szMessage;
    sText += ")";
  }
  sText += " at ";
  sText += szFile;
  sText += "(";
  sText += std::to_string(iLine);
  sText += ")";
  plUiLogMessage(plUiLogLevel::Error, sText);

#if PLUI_PLATFORM_WINDOWS
  if (IsDebuggerPresent())
  {
    DebugBreak();
    return;
  }
#endif
  std::abort();
}
