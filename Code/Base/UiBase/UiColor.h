// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiMath.h>

/// \file
/// Colours. plUiColor8 is what themes and vertices hold: 8-bit sRGB (gamma) channels and linear alpha, as designers
/// write them. plUiColor is linear float RGBA, for blending maths and clear colours. Converting between them applies
/// the sRGB transfer function. PLUI_COLOR_EXTRA and PLUI_COLOR8_EXTRA in the config header add conversions to an
/// engine's own colour types.

#ifndef PLUI_COLOR_EXTRA
#  define PLUI_COLOR_EXTRA
#endif
#ifndef PLUI_COLOR8_EXTRA
#  define PLUI_COLOR8_EXTRA
#endif

struct plUiColor8;

/// Linear RGBA in floats.
struct plUiColor
{
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;

  constexpr plUiColor() = default;
  constexpr plUiColor(float r_, float g_, float b_, float a_ = 1.0f)
    : r(r_)
    , g(g_)
    , b(b_)
    , a(a_)
  {
  }

  /// The linear colour of an sRGB byte colour.
  plUiColor(const plUiColor8& c);

  static constexpr plUiColor Black() { return plUiColor(0.0f, 0.0f, 0.0f, 1.0f); }
  static constexpr plUiColor White() { return plUiColor(1.0f, 1.0f, 1.0f, 1.0f); }
  static constexpr plUiColor Transparent() { return plUiColor(0.0f, 0.0f, 0.0f, 0.0f); }

  constexpr bool operator==(const plUiColor&) const = default;

  PLUI_COLOR_EXTRA
};

/// sRGB (gamma) RGB and linear alpha in bytes.
struct plUiColor8
{
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;
  std::uint8_t a = 255;

  constexpr plUiColor8() = default;
  constexpr plUiColor8(std::uint8_t r_, std::uint8_t g_, std::uint8_t b_, std::uint8_t a_ = 255)
    : r(r_)
    , g(g_)
    , b(b_)
    , a(a_)
  {
  }

  /// The sRGB bytes of a linear colour, rounded to nearest.
  explicit plUiColor8(const plUiColor& c)
    : r(plUiMath::ColorFloatToByte(plUiMath::LinearToGamma(c.r)))
    , g(plUiMath::ColorFloatToByte(plUiMath::LinearToGamma(c.g)))
    , b(plUiMath::ColorFloatToByte(plUiMath::LinearToGamma(c.b)))
    , a(plUiMath::ColorFloatToByte(c.a))
  {
  }

  constexpr bool operator==(const plUiColor8&) const = default;

  /// The colour as 0xAABBGGRR, the byte order of a vertex colour in memory.
  constexpr std::uint32_t ToRGBA8() const { return std::uint32_t(r) | (std::uint32_t(g) << 8) | (std::uint32_t(b) << 16) | (std::uint32_t(a) << 24); }

  PLUI_COLOR8_EXTRA
};

inline plUiColor::plUiColor(const plUiColor8& c)
  : r(plUiMath::GammaToLinear(plUiMath::ColorByteToFloat(c.r)))
  , g(plUiMath::GammaToLinear(plUiMath::ColorByteToFloat(c.g)))
  , b(plUiMath::GammaToLinear(plUiMath::ColorByteToFloat(c.b)))
  , a(plUiMath::ColorByteToFloat(c.a))
{
}
