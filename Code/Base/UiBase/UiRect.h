// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiVec.h>

/// \file
/// Rectangles and sizes. A rect is its top-left corner and its extent; y grows downwards. PLUI_RECT_EXTRA and
/// PLUI_SIZE_EXTRA in the config header expand inside the templates, for conversions to an engine's own types.

#ifndef PLUI_RECT_EXTRA
#  define PLUI_RECT_EXTRA
#endif
#ifndef PLUI_SIZE_EXTRA
#  define PLUI_SIZE_EXTRA
#endif

template <typename T>
struct plUiRectT
{
  T x = T(0);
  T y = T(0);
  T width = T(0);
  T height = T(0);

  constexpr plUiRectT() = default;
  constexpr plUiRectT(T x_, T y_, T width_, T height_)
    : x(x_)
    , y(y_)
    , width(width_)
    , height(height_)
  {
  }
  constexpr plUiRectT(const plUiVec2T<T>& vTopLeft, const plUiVec2T<T>& vSize)
    : x(vTopLeft.x)
    , y(vTopLeft.y)
    , width(vSize.x)
    , height(vSize.y)
  {
  }

  static constexpr plUiRectT MakeZero() { return plUiRectT(); }

  /// A rect that every ExpandToInclude() replaces: it starts far right and below, with a negative size.
  static constexpr plUiRectT MakeInvalid()
  {
    const T large = plUiMath::MaxValue<T>() / T(2);
    return plUiRectT(large, large, -large, -large);
  }

  /// The overlap of r0 and r1; its size is negative when they don't overlap.
  static constexpr plUiRectT MakeIntersection(const plUiRectT& r0, const plUiRectT& r1)
  {
    const T x1 = plUiMath::Max(r0.x, r1.x);
    const T y1 = plUiMath::Max(r0.y, r1.y);
    const T x2 = plUiMath::Min(r0.Right(), r1.Right());
    const T y2 = plUiMath::Min(r0.Bottom(), r1.Bottom());
    return plUiRectT(x1, y1, x2 - x1, y2 - y1);
  }

  /// The smallest rect around r0 and r1.
  static constexpr plUiRectT MakeUnion(const plUiRectT& r0, const plUiRectT& r1)
  {
    const T x1 = plUiMath::Min(r0.x, r1.x);
    const T y1 = plUiMath::Min(r0.y, r1.y);
    const T x2 = plUiMath::Max(r0.Right(), r1.Right());
    const T y2 = plUiMath::Max(r0.Bottom(), r1.Bottom());
    return plUiRectT(x1, y1, x2 - x1, y2 - y1);
  }

  constexpr T Left() const { return x; }
  constexpr T Top() const { return y; }
  constexpr T Right() const { return x + width; }
  constexpr T Bottom() const { return y + height; }

  constexpr plUiVec2T<T> GetTopLeft() const { return plUiVec2T<T>(x, y); }
  constexpr plUiVec2T<T> GetTopRight() const { return plUiVec2T<T>(x + width, y); }
  constexpr plUiVec2T<T> GetBottomLeft() const { return plUiVec2T<T>(x, y + height); }
  constexpr plUiVec2T<T> GetBottomRight() const { return plUiVec2T<T>(x + width, y + height); }
  constexpr plUiVec2T<T> GetCenter() const { return plUiVec2T<T>(x + width / T(2), y + height / T(2)); }
  constexpr plUiVec2T<T> GetExtents() const { return plUiVec2T<T>(width, height); }

  constexpr bool operator==(const plUiRectT&) const = default;

  /// Width and height are not negative.
  constexpr bool IsValid() const { return width >= T(0) && height >= T(0); }
  constexpr bool HasNonZeroArea() const { return width > T(0) && height > T(0); }

  /// Whether the point is inside or on the edge.
  constexpr bool Contains(const plUiVec2T<T>& v) const { return v.x >= x && v.x <= Right() && v.y >= y && v.y <= Bottom(); }

  /// Whether r lies completely inside, edges included.
  constexpr bool Contains(const plUiRectT& r) const { return r.x >= x && r.y >= y && r.Right() <= Right() && r.Bottom() <= Bottom(); }

  /// Whether the two share an area; touching edges don't count.
  constexpr bool Overlaps(const plUiRectT& r) const { return x < r.Right() && Right() > r.x && y < r.Bottom() && Bottom() > r.y; }

  /// Grows the rect by xy on every side.
  constexpr void Grow(T xy)
  {
    x -= xy;
    y -= xy;
    width += xy * T(2);
    height += xy * T(2);
  }

  /// The rect grown by xy on every side.
  constexpr plUiRectT GetGrown(T xy) const
  {
    plUiRectT r = *this;
    r.Grow(xy);
    return r;
  }

  constexpr void Translate(T dx, T dy)
  {
    x += dx;
    y += dy;
  }

  /// Grows the rect to cover r. An invalid rect (see MakeInvalid()) becomes r.
  constexpr void ExpandToInclude(const plUiRectT& r)
  {
    if (!IsValid())
    {
      *this = r;
      return;
    }
    const T right = plUiMath::Max(Right(), r.Right());
    const T bottom = plUiMath::Max(Bottom(), r.Bottom());
    x = plUiMath::Min(x, r.x);
    y = plUiMath::Min(y, r.y);
    width = right - x;
    height = bottom - y;
  }

  /// Grows the rect to cover v. An invalid rect (see MakeInvalid()) becomes a zero-size rect at v.
  constexpr void ExpandToInclude(const plUiVec2T<T>& v)
  {
    if (!IsValid())
    {
      *this = plUiRectT(v.x, v.y, T(0), T(0));
      return;
    }
    const T right = plUiMath::Max(Right(), v.x);
    const T bottom = plUiMath::Max(Bottom(), v.y);
    x = plUiMath::Min(x, v.x);
    y = plUiMath::Min(y, v.y);
    width = right - x;
    height = bottom - y;
  }

  /// Cuts the rect down to its overlap with clipRect; the size goes negative when they don't overlap.
  constexpr void Clip(const plUiRectT& clipRect) { *this = MakeIntersection(*this, clipRect); }

  /// The point moved to the nearest point inside the rect.
  constexpr plUiVec2T<T> GetClampedPoint(const plUiVec2T<T>& v) const { return plUiVec2T<T>(plUiMath::Clamp(v.x, x, Right()), plUiMath::Clamp(v.y, y, Bottom())); }

  PLUI_RECT_EXTRA
};

template <typename T>
struct plUiSizeT
{
  T width = T(0);
  T height = T(0);

  constexpr plUiSizeT() = default;
  constexpr plUiSizeT(T width_, T height_)
    : width(width_)
    , height(height_)
  {
  }

  constexpr bool operator==(const plUiSizeT&) const = default;
  constexpr bool HasNonZeroArea() const { return width > T(0) && height > T(0); }

  PLUI_SIZE_EXTRA
};

using plUiRect = plUiRectT<float>;
using plUiRectU32 = plUiRectT<std::uint32_t>;
using plUiSizeU32 = plUiSizeT<std::uint32_t>;
