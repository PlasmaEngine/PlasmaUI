// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiCore/UiCoreDLL.h>

/// \brief Pure math helpers for virtual touch joysticks (deadzone, radial clamping, floating center placement).
/// \experimental Touch controls are outside the semantic versioning promise: they may change in a minor version.
class PLUI_CORE_API plUiTouchMath
{
public:
  /// \brief The stick value of a knob offset (px, y down): 0 inside the dead zone, then rising to length 1 at the radius
  /// and clamped there. The result has y up.
  static plUiVec2 ComputeStickValue(const plUiVec2& vOffset, float fRadius, float fDeadZone);

  /// \brief The offset clamped to the radius.
  static plUiVec2 ClampToRadius(const plUiVec2& vOffset, float fRadius);

  /// \brief Where a stick centres when a finger lands at vTouch: the zone centre for a fixed stick; for a floating one the
  /// touch point, moved inwards so the base (fRadius) stays inside the zone where the zone is large enough.
  static plUiVec2 ComputeStickCenter(const plUiRect& zone, const plUiVec2& vTouch, bool bFloating, float fRadius);
};
