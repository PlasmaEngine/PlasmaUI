// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiColor.h>
#include <UiBase/UiMat4.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiTest/UiTest.h>

#include <limits>

PLUI_CREATE_SIMPLE_TEST_GROUP(Math);

PLUI_CREATE_SIMPLE_TEST(Math, Scalars)
{
  PLUI_TEST_INT(plUiMath::Min(3, 7), 3);
  PLUI_TEST_INT(plUiMath::Max(3, 7, 5), 7);
  PLUI_TEST_INT(plUiMath::Clamp(12, 0, 10), 10);
  PLUI_TEST_INT(plUiMath::Clamp(-2, 0, 10), 0);
  PLUI_TEST_FLOAT(plUiMath::Abs(-2.5f), 2.5f, 0.0f);
  PLUI_TEST_FLOAT(plUiMath::Lerp(10.0f, 20.0f, 0.25f), 12.5f, 1e-6f);
  PLUI_TEST_FLOAT(plUiMath::Round(7.4f, 5.0f), 5.0f, 0.0f);
  PLUI_TEST_FLOAT(plUiMath::DegToRad(180.0f), plUiMath::Pi<float>, 1e-6f);
  PLUI_TEST_INT(plUiMath::FirstBitLow(0x50u), 4);
  PLUI_TEST_INT(plUiMath::FirstBitLow(std::uint64_t(1) << 40), 40);
  PLUI_TEST_BOOL(plUiMath::IsEqual(1.0f, 1.0005f, 0.001f));
  PLUI_TEST_BOOL(!plUiMath::IsFinite(std::numeric_limits<float>::infinity()));

  int a = 1, b = 2;
  plUiMath::Swap(a, b);
  PLUI_TEST_INT(a, 2);
  PLUI_TEST_INT(b, 1);
}

PLUI_CREATE_SIMPLE_TEST(Math, ColorConversions)
{
  // Clamped, then rounded to nearest.
  PLUI_TEST_INT(plUiMath::ColorFloatToByte(-1.0f), 0);
  PLUI_TEST_INT(plUiMath::ColorFloatToByte(2.0f), 255);
  PLUI_TEST_INT(plUiMath::ColorFloatToByte(0.5f), 128);
  PLUI_TEST_FLOAT(plUiMath::ColorByteToFloat(255), 1.0f, 0.0f);

  // sRGB round trips for every byte.
  for (std::uint32_t i = 0; i < 256; ++i)
  {
    const float fLinear = plUiMath::GammaToLinear(plUiMath::ColorByteToFloat(static_cast<std::uint8_t>(i)));
    PLUI_TEST_INT(plUiMath::ColorFloatToByte(plUiMath::LinearToGamma(fLinear)), i);
  }

  const plUiColor8 accent(0x3A, 0x7B, 0xD5);
  const plUiColor linear = accent;
  PLUI_TEST_BOOL(linear.r < accent.r / 255.0f); // linear is darker than gamma in the mid range
  PLUI_TEST_BOOL(plUiColor8(linear) == accent);
  PLUI_TEST_INT(plUiColor8(1, 2, 3, 4).ToRGBA8(), 0x04030201u);
  PLUI_TEST_BOOL(plUiColor8(plUiColor::White()) == plUiColor8(255, 255, 255, 255));
}

PLUI_CREATE_SIMPLE_TEST(Math, Vectors)
{
  const plUiVec2 a(3.0f, 4.0f);
  PLUI_TEST_FLOAT(a.GetLength(), 5.0f, 1e-6f);
  PLUI_TEST_VEC2(a + plUiVec2(1.0f, 1.0f), plUiVec2(4.0f, 5.0f), 0.0f);
  PLUI_TEST_VEC2(a * 2.0f, plUiVec2(6.0f, 8.0f), 0.0f);
  PLUI_TEST_VEC2(a.CompMul(plUiVec2(2.0f, 0.5f)), plUiVec2(6.0f, 2.0f), 0.0f);
  PLUI_TEST_FLOAT(a.Dot(plUiVec2(1.0f, 0.0f)), 3.0f, 0.0f);
  PLUI_TEST_FLOAT(a.GetNormalized().GetLength(), 1.0f, 1e-6f);
  PLUI_TEST_BOOL(plUiVec2(0.0f, 0.0f).IsZero());

  const plUiVec2I32 i = plUiVec2(2.7f, -1.2f).Cast<std::int32_t>();
  PLUI_TEST_INT(i.x, 2);
  PLUI_TEST_INT(i.y, -1);

  const plUiVec3 x(1.0f, 0.0f, 0.0f), y(0.0f, 1.0f, 0.0f);
  const plUiVec3 z = x.Cross(y);
  PLUI_TEST_FLOAT(z.z, 1.0f, 0.0f);

  PLUI_TEST_BOOL(plUiVec2(0.00005f, -0.00005f).IsZero(0.0001f));
  PLUI_TEST_BOOL(!plUiVec2(0.001f, 0.0f).IsZero(0.0001f));

  const plUiVec3 n = plUiVec3(3.0f, 0.0f, 4.0f).GetNormalized();
  PLUI_TEST_FLOAT(n.x, 0.6f, 1e-6f);
  PLUI_TEST_FLOAT(n.z, 0.8f, 1e-6f);
  PLUI_TEST_BOOL(plUiVec3().GetNormalized() == plUiVec3());
  PLUI_TEST_BOOL(plUiVec3(2.0f) == plUiVec3(2.0f, 2.0f, 2.0f));
  PLUI_TEST_BOOL(plUiVec3(1.0f, 2.0f, 3.0f).GetAsVec2() == plUiVec2(1.0f, 2.0f));
}

PLUI_CREATE_SIMPLE_TEST(Math, Rects)
{
  const plUiRect r(10.0f, 20.0f, 100.0f, 50.0f);
  PLUI_TEST_FLOAT(r.Right(), 110.0f, 0.0f);
  PLUI_TEST_FLOAT(r.Bottom(), 70.0f, 0.0f);
  PLUI_TEST_VEC2(r.GetCenter(), plUiVec2(60.0f, 45.0f), 0.0f);

  // Contains includes the edges; Overlaps needs a shared area.
  PLUI_TEST_BOOL(r.Contains(plUiVec2(110.0f, 70.0f)));
  PLUI_TEST_BOOL(!r.Contains(plUiVec2(110.1f, 70.0f)));
  PLUI_TEST_BOOL(!r.Overlaps(plUiRect(110.0f, 20.0f, 10.0f, 10.0f)));
  PLUI_TEST_BOOL(r.Overlaps(plUiRect(109.0f, 20.0f, 10.0f, 10.0f)));

  plUiRect clipped = r;
  clipped.Clip(plUiRect(0.0f, 0.0f, 50.0f, 50.0f));
  PLUI_TEST_BOOL(clipped == plUiRect(10.0f, 20.0f, 40.0f, 30.0f));

  // Disjoint rects intersect to an empty rect.
  PLUI_TEST_BOOL(!plUiRect::MakeIntersection(r, plUiRect(500.0f, 500.0f, 1.0f, 1.0f)).HasNonZeroArea());

  plUiRect u = plUiRect::MakeInvalid();
  u.ExpandToInclude(plUiVec2(5.0f, 5.0f));
  u.ExpandToInclude(plUiRect(10.0f, 0.0f, 10.0f, 10.0f));
  PLUI_TEST_BOOL(u == plUiRect(5.0f, 0.0f, 15.0f, 10.0f));

  // Far from the origin on the negative side too.
  plUiRect n = plUiRect::MakeInvalid();
  n.ExpandToInclude(plUiVec2(-50.0f, -40.0f));
  PLUI_TEST_BOOL(n == plUiRect(-50.0f, -40.0f, 0.0f, 0.0f));
  n.ExpandToInclude(plUiVec2(-60.0f, -30.0f));
  PLUI_TEST_BOOL(n == plUiRect(-60.0f, -40.0f, 10.0f, 10.0f));

  PLUI_TEST_BOOL(r.GetGrown(5.0f) == plUiRect(5.0f, 15.0f, 110.0f, 60.0f));
  PLUI_TEST_VEC2(r.GetClampedPoint(plUiVec2(0.0f, 100.0f)), plUiVec2(10.0f, 70.0f), 0.0f);
}

PLUI_CREATE_SIMPLE_TEST(Math, Matrices)
{
  const plUiMat4 t = plUiMat4::MakeTranslation(plUiVec3(1.0f, 2.0f, 3.0f));
  // Column-major storage: the translation sits in the fourth column.
  PLUI_TEST_FLOAT(t.m_fElementsCM[12], 1.0f, 0.0f);
  PLUI_TEST_FLOAT(t.m_fElementsCM[13], 2.0f, 0.0f);
  PLUI_TEST_FLOAT(t.m_fElementsCM[14], 3.0f, 0.0f);

  const plUiVec3 p = t.TransformPosition(plUiVec3(1.0f, 1.0f, 1.0f));
  PLUI_TEST_FLOAT(p.x, 2.0f, 0.0f);
  PLUI_TEST_FLOAT(p.y, 3.0f, 0.0f);
  PLUI_TEST_FLOAT(p.z, 4.0f, 0.0f);

  // A quarter turn about Z takes +X to +Y.
  const plUiVec3 r = plUiMat4::MakeRotationZ(plUiMath::Pi<float> / 2.0f).TransformPosition(plUiVec3(1.0f, 0.0f, 0.0f));
  PLUI_TEST_FLOAT(r.x, 0.0f, 1e-6f);
  PLUI_TEST_FLOAT(r.y, 1.0f, 1e-6f);

  // ... and about X takes +Y to +Z, about Y takes +Z to +X.
  const plUiVec3 rx = plUiMat4::MakeRotationX(plUiMath::Pi<float> / 2.0f).TransformPosition(plUiVec3(0.0f, 1.0f, 0.0f));
  PLUI_TEST_FLOAT(rx.z, 1.0f, 1e-6f);
  const plUiVec3 ry = plUiMat4::MakeRotationY(plUiMath::Pi<float> / 2.0f).TransformPosition(plUiVec3(0.0f, 0.0f, 1.0f));
  PLUI_TEST_FLOAT(ry.x, 1.0f, 1e-6f);

  // Scale, then translate.
  const plUiMat4 m = t * plUiMat4::MakeScaling(plUiVec3(2.0f, 2.0f, 2.0f));
  const plUiVec3 q = m.TransformPosition(plUiVec3(1.0f, 1.0f, 1.0f));
  PLUI_TEST_FLOAT(q.x, 3.0f, 0.0f);
  PLUI_TEST_FLOAT(q.z, 5.0f, 0.0f);

  PLUI_TEST_BOOL(plUiMat4::MakeIdentity() * t == t);
  PLUI_TEST_FLOAT(t.GetRow(0).w, 1.0f, 0.0f);
  PLUI_TEST_FLOAT(t.GetColumn(3).y, 2.0f, 0.0f);
}
