// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiProfile.h>

#include <atomic>
#include <cstring>
#include <mutex>

namespace
{
  struct ZoneSlot
  {
    const char* m_szName = nullptr;
    std::int64_t m_iTicks = 0;
    std::uint32_t m_uiCalls = 0;
  };

  struct ZoneTable
  {
    std::mutex m_Mutex; ///< guards registration only; the totals belong to the UI thread
    ZoneSlot m_Slots[plUiProfiler::kMaxZones];
    std::uint32_t m_uiCount = 0;
  };

  ZoneTable& GetZones()
  {
    static ZoneTable s_Zones;
    return s_Zones;
  }
} // namespace

namespace plUiProfiler
{
  bool g_bEnabled = false;

  // Incremented by plUiAllocate() in UiBase.cpp.
  std::atomic<std::uint64_t> g_uiAllocationCount{0};

  void SetEnabled(bool bEnabled)
  {
    g_bEnabled = bEnabled;
  }

  std::uint32_t RegisterZone(const char* szName)
  {
    ZoneTable& zones = GetZones();
    std::lock_guard<std::mutex> lock(zones.m_Mutex);
    for (std::uint32_t i = 0; i < zones.m_uiCount; ++i)
    {
      if (std::strcmp(zones.m_Slots[i].m_szName, szName) == 0)
        return i;
    }

    if (zones.m_uiCount == kMaxZones)
      return kMaxZones - 1;

    zones.m_Slots[zones.m_uiCount].m_szName = szName;
    return zones.m_uiCount++;
  }

  void AddZoneTime(std::uint32_t uiZone, std::int64_t iTicks)
  {
    ZoneSlot& slot = GetZones().m_Slots[uiZone];
    slot.m_iTicks += iTicks;
    ++slot.m_uiCalls;
  }

  std::uint32_t GetZoneCount()
  {
    return GetZones().m_uiCount;
  }

  const char* GetZoneName(std::uint32_t uiZone)
  {
    return uiZone < GetZones().m_uiCount ? GetZones().m_Slots[uiZone].m_szName : "";
  }

  double GetZoneMilliseconds(std::uint32_t uiZone)
  {
    return uiZone < kMaxZones ? plUiTime::ToMilliseconds(plUiDuration(GetZones().m_Slots[uiZone].m_iTicks)) : 0.0;
  }

  std::uint32_t GetZoneCalls(std::uint32_t uiZone)
  {
    return uiZone < kMaxZones ? GetZones().m_Slots[uiZone].m_uiCalls : 0;
  }

  void ResetZones()
  {
    for (ZoneSlot& slot : GetZones().m_Slots)
    {
      slot.m_iTicks = 0;
      slot.m_uiCalls = 0;
    }
  }

  std::uint64_t GetAllocationCount()
  {
    return g_uiAllocationCount.load(std::memory_order_relaxed);
  }
} // namespace plUiProfiler
