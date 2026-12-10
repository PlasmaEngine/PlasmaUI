// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLock.h>
#include <UiBase/UiProfile.h>
#include <UiBase/UiTime.h>
#include <UiTest/UiTest.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(Time);

PLUI_CREATE_SIMPLE_TEST(Time, Durations)
{
  PLUI_TEST_BOOL(plUiTime::Seconds(0.0) == plUiDuration::zero());
  PLUI_TEST_BOOL(plUiTime::Seconds(1.5) == plUiTime::Milliseconds(1500.0));
  PLUI_TEST_BOOL(plUiTime::Seconds(-0.25) < plUiDuration::zero());

  // Rounding to the nearest tick keeps decimal values exact where truncation would lose a tick.
  PLUI_TEST_BOOL(plUiTime::Seconds(0.1) == std::chrono::milliseconds(100));
  PLUI_TEST_DOUBLE(plUiTime::ToSeconds(plUiTime::Milliseconds(250.0)), 0.25, 0.0);
  PLUI_TEST_DOUBLE(plUiTime::ToMilliseconds(plUiTime::Seconds(2.0)), 2000.0, 0.0);
  PLUI_TEST_DOUBLE(plUiTime::ToSeconds(plUiTime::Seconds(-3.5)), -3.5, 0.0);
}

PLUI_CREATE_SIMPLE_TEST(Time, TimePoints)
{
  const plUiTimePoint unset;
  PLUI_TEST_BOOL(unset == plUiTimePoint());

  const plUiTimePoint a = plUiTime::Now();
  const plUiTimePoint b = plUiTime::Now();
  PLUI_TEST_BOOL(b >= a);
  PLUI_TEST_BOOL(a != unset);

  const plUiTimePoint due = a + plUiTime::Seconds(2.0);
  PLUI_TEST_DOUBLE(plUiTime::ToSeconds(due - a), 2.0, 0.0);
  PLUI_TEST_BOOL(due - plUiTime::Seconds(2.0) == a);
}

PLUI_CREATE_SIMPLE_TEST(Time, Lock)
{
  std::mutex a;
  std::mutex b;
  {
    PLUI_LOCK(a);
    PLUI_LOCK(b); // a second lock in the same scope gets its own name
    PLUI_TEST_BOOL(!a.try_lock());
    PLUI_TEST_BOOL(!b.try_lock());
  }
  PLUI_TEST_BOOL(a.try_lock());
  a.unlock();
  {
    PLUI_LOCK(a, b);
    PLUI_TEST_BOOL(!b.try_lock());
  }
  PLUI_TEST_BOOL(b.try_lock());
  b.unlock();
}

namespace
{
  void ProfiledWork(std::uint32_t& ref_uiCalls)
  {
    PLUI_PROFILE_SCOPE("Test.ProfiledWork");
    ++ref_uiCalls;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Time, ProfileZones)
{
  std::uint32_t uiCalls = 0;
  const std::uint32_t uiZone = plUiProfiler::RegisterZone("Test.ProfiledWork");
  PLUI_TEST_INT(plUiProfiler::RegisterZone("Test.ProfiledWork"), uiZone);
  PLUI_TEST_STRING(plUiProfiler::GetZoneName(uiZone), "Test.ProfiledWork");

  // Off by default: zones run but record nothing.
  plUiProfiler::ResetZones();
  ProfiledWork(uiCalls);
  PLUI_TEST_INT(plUiProfiler::GetZoneCalls(uiZone), 0);

  plUiProfiler::SetEnabled(true);
  ProfiledWork(uiCalls);
  ProfiledWork(uiCalls);
  plUiProfiler::SetEnabled(false);
  ProfiledWork(uiCalls);
  PLUI_TEST_INT(uiCalls, 4);
  PLUI_TEST_INT(plUiProfiler::GetZoneCalls(uiZone), 2);
  PLUI_TEST_BOOL(plUiProfiler::GetZoneMilliseconds(uiZone) >= 0.0);

  plUiProfiler::ResetZones();
  PLUI_TEST_INT(plUiProfiler::GetZoneCalls(uiZone), 0);
  PLUI_TEST_DOUBLE(plUiProfiler::GetZoneMilliseconds(uiZone), 0.0, 0.0);
}

PLUI_CREATE_SIMPLE_TEST(Time, AllocationCount)
{
  const std::uint64_t uiBefore = plUiProfiler::GetAllocationCount();
  plUiArray<int> values;
  values.reserve(64);
  PLUI_TEST_BOOL(plUiProfiler::GetAllocationCount() > uiBefore);
}
