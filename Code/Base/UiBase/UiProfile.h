// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTime.h>
#include <UiBase/UiTypes.h>

/// \file
/// CPU profiling zones for Plasma UI's own hot paths, and a count of the allocations Plasma UI makes.
///
/// PLUI_PROFILE_SCOPE("Name") times the rest of the enclosing block. Zones cost one predictable branch while
/// profiling is off (the default). plUiProfiler::SetEnabled(true) makes every zone add its time and call count to a
/// total per zone name, which a benchmark reads and resets once per frame. Zones are meant for the UI thread: the
/// totals are plain counters.
///
/// A host with a profiler of its own (Tracy, Superluminal or its own zones) defines PLUI_PROFILE_SCOPE(szName) in
/// its config header (see UiConfig.h) before Plasma UI is compiled, and the zones go to it instead. Defining
/// PLUI_DISABLE_PROFILING compiles them out.

namespace plUiProfiler
{
  /// The most zone names that can be registered; later names share the last slot.
  inline constexpr std::uint32_t kMaxZones = 64;

  /// Whether zones record. Read through IsEnabled().
  PLUI_BASE_API extern bool g_bEnabled;

  inline bool IsEnabled() { return g_bEnabled; }
  PLUI_BASE_API void SetEnabled(bool bEnabled);

  /// The slot for szName, which must outlive the program (a string literal). The same name always gets the same slot.
  PLUI_BASE_API std::uint32_t RegisterZone(const char* szName);

  /// Adds one call of uiTicks (plUiClock ticks) to the zone in slot uiZone.
  PLUI_BASE_API void AddZoneTime(std::uint32_t uiZone, std::int64_t iTicks);

  /// The registered zones, in registration order.
  PLUI_BASE_API std::uint32_t GetZoneCount();
  PLUI_BASE_API const char* GetZoneName(std::uint32_t uiZone);

  /// The milliseconds and calls the zone in slot uiZone added since the last ResetZones().
  PLUI_BASE_API double GetZoneMilliseconds(std::uint32_t uiZone);
  PLUI_BASE_API std::uint32_t GetZoneCalls(std::uint32_t uiZone);

  /// Clears every zone's totals; the names stay registered.
  PLUI_BASE_API void ResetZones();

  /// How many times plUiAllocate() ran since the program started, on any thread.
  PLUI_BASE_API std::uint64_t GetAllocationCount();
} // namespace plUiProfiler

/// Times its own lifetime into a zone while profiling is enabled. Use PLUI_PROFILE_SCOPE rather than this directly.
class plUiProfileScope
{
public:
  explicit plUiProfileScope(std::uint32_t uiZone)
  {
    if (plUiProfiler::IsEnabled())
    {
      m_uiZone = uiZone;
      m_iStart = plUiClock::now().time_since_epoch().count();
    }
  }

  ~plUiProfileScope()
  {
    if (m_uiZone != plUiInvalidIndex)
      plUiProfiler::AddZoneTime(m_uiZone, plUiClock::now().time_since_epoch().count() - m_iStart);
  }

  plUiProfileScope(const plUiProfileScope&) = delete;
  plUiProfileScope& operator=(const plUiProfileScope&) = delete;

private:
  std::uint32_t m_uiZone = plUiInvalidIndex;
  std::int64_t m_iStart = 0;
};

#ifndef PLUI_PROFILE_SCOPE
#  if defined(PLUI_DISABLE_PROFILING)
#    define PLUI_PROFILE_SCOPE(szName) ((void)0)
#  else
/// Times the rest of the enclosing block as the zone szName (a string literal).
#    define PLUI_PROFILE_SCOPE(szName)                                                                \
      static const std::uint32_t PLUI_CONCAT(s_uiPlUiZone, __LINE__) = plUiProfiler::RegisterZone(szName); \
      const plUiProfileScope PLUI_CONCAT(plUiZoneScope, __LINE__)(PLUI_CONCAT(s_uiPlUiZone, __LINE__))
#  endif
#endif
