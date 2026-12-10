// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <bit>
#include <cmath>
#include <limits>

/// Small math helpers the standard library spells differently or lacks.
namespace plUiMath
{
  template <typename T>
  inline constexpr T Pi = static_cast<T>(3.14159265358979323846);

  template <typename T>
  constexpr T Min(T a, T b)
  {
    return b < a ? b : a;
  }

  template <typename T>
  constexpr T Max(T a, T b)
  {
    return a < b ? b : a;
  }

  template <typename T>
  constexpr T Min(T a, T b, T c)
  {
    return Min(Min(a, b), c);
  }

  template <typename T>
  constexpr T Max(T a, T b, T c)
  {
    return Max(Max(a, b), c);
  }

  /// value limited to [low, high]. Unlike std::clamp, a range with high < low returns low.
  template <typename T>
  constexpr T Clamp(T value, T low, T high)
  {
    return value < low ? low : (high < value ? high : value);
  }

  template <typename T>
  constexpr T Abs(T value)
  {
    return value < T(0) ? -value : value;
  }

  template <typename T>
  constexpr T Lerp(T a, T b, float t)
  {
    return static_cast<T>(a + (b - a) * t);
  }

  template <typename T>
  constexpr void Swap(T& a, T& b)
  {
    T tmp = std::move(a);
    a = std::move(b);
    b = std::move(tmp);
  }

  /// The largest value of T (for floating point the largest finite one).
  template <typename T>
  constexpr T MaxValue()
  {
    return std::numeric_limits<T>::max();
  }

  inline float Floor(float f) { return std::floor(f); }
  inline double Floor(double f) { return std::floor(f); }
  inline float Ceil(float f) { return std::ceil(f); }
  inline double Ceil(double f) { return std::ceil(f); }

  /// Rounds half away from zero, as std::round does.
  inline float Round(float f) { return std::round(f); }
  inline double Round(double f) { return std::round(f); }

  /// f rounded to the nearest multiple of fMultiple.
  inline float Round(float f, float fMultiple) { return std::round(f / fMultiple) * fMultiple; }

  inline float Sqrt(float f) { return std::sqrt(f); }
  inline double Sqrt(double f) { return std::sqrt(f); }
  inline float Pow(float f, float fExp) { return std::pow(f, fExp); }
  inline float Exp(float f) { return std::exp(f); }
  inline float Sin(float fRadians) { return std::sin(fRadians); }
  inline float Cos(float fRadians) { return std::cos(fRadians); }
  inline float Tan(float fRadians) { return std::tan(fRadians); }
  inline float ATan(float f) { return std::atan(f); }
  inline float ATan2(float y, float x) { return std::atan2(y, x); }

  /// The remainder of f / fDiv with the sign of f, as std::fmod.
  inline float Mod(float f, float fDiv) { return std::fmod(f, fDiv); }
  inline double Mod(double f, double fDiv) { return std::fmod(f, fDiv); }

  inline bool IsFinite(float f) { return std::isfinite(f); }
  inline bool IsFinite(double f) { return std::isfinite(f); }
  inline bool IsNaN(float f) { return std::isnan(f); }

  constexpr float DegToRad(float fDegrees) { return fDegrees * (Pi<float> / 180.0f); }
  constexpr float RadToDeg(float fRadians) { return fRadians * (180.0f / Pi<float>); }

  /// Whether a and b differ by at most fEpsilon.
  constexpr bool IsEqual(float a, float b, float fEpsilon) { return Abs(a - b) <= fEpsilon; }

  /// The index of the lowest set bit; uiValue must not be 0.
  constexpr std::uint32_t FirstBitLow(std::uint32_t uiValue) { return static_cast<std::uint32_t>(std::countr_zero(uiValue)); }
  constexpr std::uint32_t FirstBitLow(std::uint64_t uiValue) { return static_cast<std::uint32_t>(std::countr_zero(uiValue)); }

  /// A colour channel in [0, 1] as a byte, rounded to nearest; NaN becomes 0.
  constexpr std::uint8_t ColorFloatToByte(float f)
  {
    if (!(f > 0.0f)) // also NaN
      return 0;
    if (f >= 1.0f)
      return 255;
    return static_cast<std::uint8_t>(f * 255.0f + 0.5f);
  }

  constexpr float ColorByteToFloat(std::uint8_t ui) { return ui * (1.0f / 255.0f); }

  /// sRGB transfer functions for one channel in [0, 1].
  inline float GammaToLinear(float fGamma) { return fGamma <= 0.04045f ? fGamma / 12.92f : std::pow((fGamma + 0.055f) / 1.055f, 2.4f); }
  inline float LinearToGamma(float fLinear) { return fLinear <= 0.0031308f ? fLinear * 12.92f : 1.055f * std::pow(fLinear, 1.0f / 2.4f) - 0.055f; }
} // namespace plUiMath
