// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <chrono>

/// \file
/// Time on the standard library. Time points come from std::chrono::steady_clock, which never jumps with
/// the wall clock; durations count its ticks exactly and convert to and from seconds as doubles at the edges.
/// Engines do not override these: no engine type crosses them.

using plUiClock = std::chrono::steady_clock;

/// A moment on plUiClock. A default-constructed time point (the clock's epoch) means "not set".
using plUiTimePoint = plUiClock::time_point;

/// A span of time in plUiClock ticks; negative spans are allowed.
using plUiDuration = plUiClock::duration;

namespace plUiTime
{
  inline plUiTimePoint Now() { return plUiClock::now(); }

  /// A duration of fSeconds, rounded to the nearest tick.
  constexpr plUiDuration Seconds(double fSeconds) { return std::chrono::round<plUiDuration>(std::chrono::duration<double>(fSeconds)); }
  constexpr plUiDuration Milliseconds(double fMilliseconds) { return std::chrono::round<plUiDuration>(std::chrono::duration<double, std::milli>(fMilliseconds)); }

  constexpr double ToSeconds(plUiDuration d) { return std::chrono::duration<double>(d).count(); }
  constexpr double ToMilliseconds(plUiDuration d) { return std::chrono::duration<double, std::milli>(d).count(); }
} // namespace plUiTime
