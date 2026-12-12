// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>

#include <UiApp/Implementation/UiFrameScheduler.h>

namespace
{
  /// Runs the decision part of plUiApp's loop for simulated time: draw when due, otherwise sleep until the timeout.
  /// Returns how many frames were drawn between from and to. A sleep without a timeout ends the simulation.
  std::uint32_t Simulate(plUiFrameScheduler& ref_scheduler, plUiTimePoint& inout_now, plUiTimePoint until, std::uint32_t uiMaxFrames = 1000)
  {
    std::uint32_t uiFrames = 0;
    while (inout_now < until && uiFrames < uiMaxFrames)
    {
      if (ref_scheduler.ShouldDraw(inout_now))
      {
        ref_scheduler.BeginFrame(inout_now);
        ++uiFrames;
        inout_now += plUiTime::Milliseconds(1);
        continue;
      }

      const plUiDuration timeout = ref_scheduler.GetWaitTimeout(inout_now);
      if (timeout < plUiDuration::zero())
      {
        inout_now = until;
        break;
      }

      inout_now += timeout;
    }
    return uiFrames;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiApp, FrameSchedulerGoesIdle)
{
  plUiFrameScheduler scheduler;
  plUiTimePoint now = plUiTimePoint() + plUiTime::Seconds(100);

  // The first frame is drawn, then the loop sleeps without a timeout.
  PLUI_TEST_INT(Simulate(scheduler, now, now + plUiTime::Seconds(10)), 1);
  PLUI_TEST_BOOL(scheduler.GetWaitTimeout(now) < plUiDuration::zero());

  // Input draws a frame and one more so hover settles, then nothing.
  scheduler.NotifyInput();
  PLUI_TEST_INT(Simulate(scheduler, now, now + plUiTime::Seconds(10)), 2);

  // A change from outside (a task, a timer) draws exactly one frame.
  scheduler.NotifyChange();
  PLUI_TEST_INT(Simulate(scheduler, now, now + plUiTime::Seconds(10)), 1);
  PLUI_TEST_INT(scheduler.GetFramesDrawn(), 4);
}

PLUI_CREATE_SIMPLE_TEST(UiApp, FrameSchedulerDelayedRedraw)
{
  plUiFrameScheduler scheduler;
  plUiTimePoint now = plUiTimePoint() + plUiTime::Seconds(100);
  Simulate(scheduler, now, now + plUiTime::Seconds(1));

  // A caret blink asks for a frame in 0.5 s: no frame before that, one frame at that time.
  scheduler.RequestRedraw(now, 0.5f);
  PLUI_TEST_BOOL(!scheduler.ShouldDraw(now));
  PLUI_TEST_FLOAT(plUiTime::ToSeconds(scheduler.GetWaitTimeout(now)), 0.5, 0.0001);

  const plUiTimePoint start = now;
  PLUI_TEST_INT(Simulate(scheduler, now, start + plUiTime::Seconds(10)), 1);

  // The earliest request wins.
  scheduler.RequestRedraw(now, 2.0f);
  scheduler.RequestRedraw(now, 0.25f);
  PLUI_TEST_FLOAT(plUiTime::ToSeconds(scheduler.GetWaitTimeout(now)), 0.25, 0.0001);
  scheduler.ClearRedrawRequests();
  PLUI_TEST_BOOL(scheduler.GetWaitTimeout(now) < plUiDuration::zero());
}

PLUI_CREATE_SIMPLE_TEST(UiApp, FrameSchedulerAnimation)
{
  plUiFrameScheduler scheduler;
  plUiTimePoint now = plUiTimePoint() + plUiTime::Seconds(100);

  // A widget that asks for the next frame while each frame is built keeps the loop drawing; the request made during
  // a frame is not consumed by that frame.
  std::uint32_t uiFrames = 0;
  const plUiTimePoint end = now + plUiTime::Milliseconds(100);
  while (now < end)
  {
    if (!scheduler.ShouldDraw(now))
      break;

    scheduler.BeginFrame(now);
    scheduler.RequestRedraw(now, 0.0f);
    ++uiFrames;
    now += plUiTime::Milliseconds(16);
  }
  PLUI_TEST_INT(uiFrames, 7);

  // Once the widget stops asking, the loop draws the frame already requested and then goes idle.
  PLUI_TEST_INT(Simulate(scheduler, now, now + plUiTime::Seconds(10)), 1);
  PLUI_TEST_BOOL(scheduler.GetWaitTimeout(now) < plUiDuration::zero());
}
