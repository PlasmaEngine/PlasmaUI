// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiCore/Input/UiTouchMath.h>

namespace
{
  float ClampCenterAxis(float fTouch, float fZoneStart, float fZoneSize, float fRadius)
  {
    const float fMin = fZoneStart + fRadius;
    const float fMax = fZoneStart + fZoneSize - fRadius;

    if (fMin > fMax)
      return fZoneStart + fZoneSize * 0.5f;

    return plUiMath::Clamp(fTouch, fMin, fMax);
  }
} // namespace

plUiVec2 plUiTouchMath::ComputeStickValue(const plUiVec2& vOffset, float fRadius, float fDeadZone)
{
  const float fLength = vOffset.GetLength();
  if (fRadius <= 0.0f || fLength <= 0.0f)
    return plUiVec2::MakeZero();

  const float fDead = plUiMath::Clamp(fDeadZone, 0.0f, 0.99f);
  const float fDistance = plUiMath::Min(fLength / fRadius, 1.0f);
  if (fDistance <= fDead)
    return plUiVec2::MakeZero();

  const float fStrength = (fDistance - fDead) / (1.0f - fDead);
  return plUiVec2(vOffset.x, -vOffset.y) * (fStrength / fLength);
}

plUiVec2 plUiTouchMath::ClampToRadius(const plUiVec2& vOffset, float fRadius)
{
  const float fLength = vOffset.GetLength();
  if (fLength <= fRadius || fLength <= 0.0f)
    return vOffset;

  return vOffset * (plUiMath::Max(fRadius, 0.0f) / fLength);
}

plUiVec2 plUiTouchMath::ComputeStickCenter(const plUiRect& zone, const plUiVec2& vTouch, bool bFloating, float fRadius)
{
  if (!bFloating)
    return plUiVec2(zone.x + zone.width * 0.5f, zone.y + zone.height * 0.5f);

  return plUiVec2(ClampCenterAxis(vTouch.x, zone.x, zone.width, fRadius), ClampCenterAxis(vTouch.y, zone.y, zone.height, fRadius));
}
