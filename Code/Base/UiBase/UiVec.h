// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiMath.h>

/// \file
/// Vectors in logical pixels and texels. An engine adds conversions to its own vector types with PLUI_VEC2_EXTRA,
/// PLUI_VEC3_EXTRA and PLUI_VEC4_EXTRA in its config header. Each expands inside its vector's struct; PLUI_VEC2_EXTRA
/// is inside the template plUiVec2T<T>, whose members are only compiled for the types that use them. For example
///
///   #define PLUI_VEC2_EXTRA                                         \
///     plUiVec2T(const MyVec2& v) : x(T(v.x)), y(T(v.y)) {}           \
///     operator MyVec2() const { return MyVec2(float(x), float(y)); }

#ifndef PLUI_VEC2_EXTRA
#  define PLUI_VEC2_EXTRA
#endif
#ifndef PLUI_VEC3_EXTRA
#  define PLUI_VEC3_EXTRA
#endif
#ifndef PLUI_VEC4_EXTRA
#  define PLUI_VEC4_EXTRA
#endif

template <typename T>
struct plUiVec2T
{
  T x = T(0);
  T y = T(0);

  constexpr plUiVec2T() = default;
  constexpr plUiVec2T(T x_, T y_)
    : x(x_)
    , y(y_)
  {
  }
  constexpr explicit plUiVec2T(T xy)
    : x(xy)
    , y(xy)
  {
  }

  static constexpr plUiVec2T MakeZero() { return plUiVec2T(T(0), T(0)); }

  constexpr plUiVec2T operator-() const { return plUiVec2T(-x, -y); }
  constexpr plUiVec2T operator+(const plUiVec2T& v) const { return plUiVec2T(x + v.x, y + v.y); }
  constexpr plUiVec2T operator-(const plUiVec2T& v) const { return plUiVec2T(x - v.x, y - v.y); }
  constexpr plUiVec2T operator*(T f) const { return plUiVec2T(x * f, y * f); }
  constexpr plUiVec2T operator/(T f) const { return plUiVec2T(x / f, y / f); }
  constexpr plUiVec2T& operator+=(const plUiVec2T& v)
  {
    x += v.x;
    y += v.y;
    return *this;
  }
  constexpr plUiVec2T& operator-=(const plUiVec2T& v)
  {
    x -= v.x;
    y -= v.y;
    return *this;
  }
  constexpr plUiVec2T& operator*=(T f)
  {
    x *= f;
    y *= f;
    return *this;
  }
  constexpr plUiVec2T& operator/=(T f)
  {
    x /= f;
    y /= f;
    return *this;
  }
  constexpr bool operator==(const plUiVec2T&) const = default;

  constexpr friend plUiVec2T operator*(T f, const plUiVec2T& v) { return v * f; }

  /// Component-wise product and quotient.
  constexpr plUiVec2T CompMul(const plUiVec2T& v) const { return plUiVec2T(x * v.x, y * v.y); }
  constexpr plUiVec2T CompDiv(const plUiVec2T& v) const { return plUiVec2T(x / v.x, y / v.y); }
  constexpr plUiVec2T CompMin(const plUiVec2T& v) const { return plUiVec2T(plUiMath::Min(x, v.x), plUiMath::Min(y, v.y)); }
  constexpr plUiVec2T CompMax(const plUiVec2T& v) const { return plUiVec2T(plUiMath::Max(x, v.x), plUiMath::Max(y, v.y)); }

  constexpr T Dot(const plUiVec2T& v) const { return x * v.x + y * v.y; }
  constexpr T GetLengthSquared() const { return x * x + y * y; }
  T GetLength() const { return static_cast<T>(std::sqrt(static_cast<double>(GetLengthSquared()))); }
  constexpr bool IsZero() const { return x == T(0) && y == T(0); }
  /// Whether both components are within fEpsilon of zero.
  constexpr bool IsZero(T fEpsilon) const { return plUiMath::Abs(x) <= fEpsilon && plUiMath::Abs(y) <= fEpsilon; }
  constexpr bool IsEqual(const plUiVec2T& v, T epsilon) const { return plUiMath::Abs(x - v.x) <= epsilon && plUiMath::Abs(y - v.y) <= epsilon; }

  /// The vector scaled to length 1; the zero vector stays zero.
  plUiVec2T GetNormalized() const
  {
    const T fLength = GetLength();
    return fLength > T(0) ? *this / fLength : MakeZero();
  }

  void Normalize() { *this = GetNormalized(); }

  /// The vector of another component type, converted per component with static_cast.
  template <typename U>
  constexpr plUiVec2T<U> Cast() const
  {
    return plUiVec2T<U>(static_cast<U>(x), static_cast<U>(y));
  }

  PLUI_VEC2_EXTRA
};

struct plUiVec3
{
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;

  constexpr plUiVec3() = default;
  constexpr plUiVec3(float x_, float y_, float z_)
    : x(x_)
    , y(y_)
    , z(z_)
  {
  }

  constexpr explicit plUiVec3(float xyz)
    : x(xyz)
    , y(xyz)
    , z(xyz)
  {
  }

  static constexpr plUiVec3 MakeZero() { return plUiVec3(); }

  constexpr plUiVec3 operator-() const { return plUiVec3(-x, -y, -z); }
  constexpr plUiVec3 operator+(const plUiVec3& v) const { return plUiVec3(x + v.x, y + v.y, z + v.z); }
  constexpr plUiVec3 operator-(const plUiVec3& v) const { return plUiVec3(x - v.x, y - v.y, z - v.z); }
  constexpr plUiVec3 operator*(float f) const { return plUiVec3(x * f, y * f, z * f); }
  constexpr plUiVec3 operator/(float f) const { return plUiVec3(x / f, y / f, z / f); }
  constexpr bool operator==(const plUiVec3&) const = default;

  constexpr float Dot(const plUiVec3& v) const { return x * v.x + y * v.y + z * v.z; }
  constexpr plUiVec3 Cross(const plUiVec3& v) const { return plUiVec3(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x); }
  constexpr float GetLengthSquared() const { return Dot(*this); }
  float GetLength() const { return std::sqrt(GetLengthSquared()); }
  /// The x and y components, dropping z.
  constexpr plUiVec2T<float> GetAsVec2() const { return plUiVec2T<float>(x, y); }
  /// This vector scaled to length 1; the zero vector stays zero.
  plUiVec3 GetNormalized() const
  {
    const float fLength = GetLength();
    return fLength > 0.0f ? *this / fLength : plUiVec3();
  }

  PLUI_VEC3_EXTRA
};

struct plUiVec4
{
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float w = 0.0f;

  constexpr plUiVec4() = default;
  constexpr plUiVec4(float x_, float y_, float z_, float w_)
    : x(x_)
    , y(y_)
    , z(z_)
    , w(w_)
  {
  }
  constexpr explicit plUiVec4(float xyzw)
    : x(xyzw)
    , y(xyzw)
    , z(xyzw)
    , w(xyzw)
  {
  }

  static constexpr plUiVec4 MakeZero() { return plUiVec4(); }

  constexpr plUiVec4 operator+(const plUiVec4& v) const { return plUiVec4(x + v.x, y + v.y, z + v.z, w + v.w); }
  constexpr plUiVec4 operator-(const plUiVec4& v) const { return plUiVec4(x - v.x, y - v.y, z - v.z, w - v.w); }
  constexpr plUiVec4 operator*(float f) const { return plUiVec4(x * f, y * f, z * f, w * f); }
  constexpr plUiVec4 operator/(float f) const { return plUiVec4(x / f, y / f, z / f, w / f); }
  constexpr bool operator==(const plUiVec4&) const = default;

  constexpr plUiVec4 CompMin(const plUiVec4& v) const { return plUiVec4(plUiMath::Min(x, v.x), plUiMath::Min(y, v.y), plUiMath::Min(z, v.z), plUiMath::Min(w, v.w)); }
  constexpr plUiVec4 CompMax(const plUiVec4& v) const { return plUiVec4(plUiMath::Max(x, v.x), plUiMath::Max(y, v.y), plUiMath::Max(z, v.z), plUiMath::Max(w, v.w)); }
  constexpr float Dot(const plUiVec4& v) const { return x * v.x + y * v.y + z * v.z + w * v.w; }

  PLUI_VEC4_EXTRA
};

using plUiVec2 = plUiVec2T<float>;
using plUiVec2U32 = plUiVec2T<std::uint32_t>;
using plUiVec2I32 = plUiVec2T<std::int32_t>;
