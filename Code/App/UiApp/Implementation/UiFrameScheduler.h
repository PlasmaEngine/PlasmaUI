// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiApp/UiAppDLL.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiTime.h>

/// \brief Decides when an on-demand UI loop draws a frame and how long it may sleep in between.
///
/// Nothing is drawn unless something asks for it: input, a change from outside (a task, a timer, a resize) or a
/// redraw request with a due time. After input one extra frame is drawn so hover state settles. When nothing is
/// pending GetWaitTimeout() is negative and the loop sleeps until the next event.
///
/// Internal to plUiApp: not part of the public API.
class plUiFrameScheduler
{
public:
  /// Input arrived: draw now and once more after that.
  void NotifyInput()
  {
    m_bDrawNow = true;
    m_uiSettleFrames = 1;
  }

  /// Something other than input changed what the UI shows: draw now.
  void NotifyChange() { m_bDrawNow = true; }

  /// A frame is wanted fDelaySeconds after now. The earliest of several requests wins.
  void RequestRedraw(plUiTimePoint now, float fDelaySeconds)
  {
    const plUiTimePoint due = now + plUiTime::Seconds(plUiMath::Max(fDelaySeconds, 0.0f));
    if (!m_bHasRedraw || due < m_NextRedraw)
    {
      m_NextRedraw = due;
      m_bHasRedraw = true;
    }
  }

  bool ShouldDraw(plUiTimePoint now) const { return m_bDrawNow || m_uiSettleFrames > 0 || (m_bHasRedraw && m_NextRedraw <= now); }

  /// Called right before a frame is built. Consumes what made this frame due; redraw requests made while the frame
  /// is built stay for the next one.
  void BeginFrame(plUiTimePoint now)
  {
    if (m_bDrawNow)
      m_bDrawNow = false;
    else if (m_uiSettleFrames > 0)
      --m_uiSettleFrames;

    if (m_bHasRedraw && m_NextRedraw <= now)
      m_bHasRedraw = false;

    ++m_uiFramesDrawn;
  }

  /// How long the loop may sleep before the next frame is due: zero when one is due now, negative when nothing is
  /// pending at all.
  plUiDuration GetWaitTimeout(plUiTimePoint now) const
  {
    if (ShouldDraw(now))
      return plUiDuration::zero();

    if (m_bHasRedraw)
      return m_NextRedraw - now;

    return plUiTime::Seconds(-1.0);
  }

  /// Drops pending redraw requests, for example while the window is minimised.
  void ClearRedrawRequests() { m_bHasRedraw = false; }

  bool HasRedrawRequest() const { return m_bHasRedraw; }
  std::uint64_t GetFramesDrawn() const { return m_uiFramesDrawn; }

private:
  bool m_bDrawNow = true;
  std::uint32_t m_uiSettleFrames = 0;
  bool m_bHasRedraw = false;
  plUiTimePoint m_NextRedraw;
  std::uint64_t m_uiFramesDrawn = 0;
};
