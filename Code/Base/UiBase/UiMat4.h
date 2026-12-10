// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiVec.h>

/// \file
/// A 4x4 float matrix for placing canvases in 3D. Elements are stored column by column (m_fElementsCM), which is the
/// layout the GPU backends upload. Vectors are columns: a transform is applied as M * v, so in A * B, B applies
/// first. PLUI_MAT4_EXTRA in the config header adds conversions to an engine's matrix type.

#ifndef PLUI_MAT4_EXTRA
#  define PLUI_MAT4_EXTRA
#endif

struct plUiMat4
{
  float m_fElementsCM[16] = {};

  /// The element in column iColumn and row iRow.
  constexpr float& Element(int iColumn, int iRow) { return m_fElementsCM[iColumn * 4 + iRow]; }
  constexpr float Element(int iColumn, int iRow) const { return m_fElementsCM[iColumn * 4 + iRow]; }

  /// A matrix from its elements written row by row, as it reads on paper.
  static constexpr plUiMat4 MakeFromRows(float c1r1, float c2r1, float c3r1, float c4r1, float c1r2, float c2r2, float c3r2, float c4r2,
    float c1r3, float c2r3, float c3r3, float c4r3, float c1r4, float c2r4, float c3r4, float c4r4)
  {
    plUiMat4 m;
    const float rows[16] = {c1r1, c2r1, c3r1, c4r1, c1r2, c2r2, c3r2, c4r2, c1r3, c2r3, c3r3, c4r3, c1r4, c2r4, c3r4, c4r4};
    for (int iRow = 0; iRow < 4; ++iRow)
      for (int iCol = 0; iCol < 4; ++iCol)
        m.Element(iCol, iRow) = rows[iRow * 4 + iCol];
    return m;
  }

  static constexpr plUiMat4 MakeZero() { return plUiMat4(); }

  static constexpr plUiMat4 MakeIdentity() { return MakeFromRows(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1); }

  static constexpr plUiMat4 MakeTranslation(const plUiVec3& v) { return MakeFromRows(1, 0, 0, v.x, 0, 1, 0, v.y, 0, 0, 1, v.z, 0, 0, 0, 1); }

  static constexpr plUiMat4 MakeScaling(const plUiVec3& v) { return MakeFromRows(v.x, 0, 0, 0, 0, v.y, 0, 0, 0, 0, v.z, 0, 0, 0, 0, 1); }

  /// A rotation about the x axis by fRadians; positive turns y towards z.
  static plUiMat4 MakeRotationX(float fRadians)
  {
    const float s = plUiMath::Sin(fRadians);
    const float c = plUiMath::Cos(fRadians);
    return MakeFromRows(1, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0, 0, 0, 0, 1);
  }

  /// A rotation about the y axis by fRadians; positive turns z towards x.
  static plUiMat4 MakeRotationY(float fRadians)
  {
    const float s = plUiMath::Sin(fRadians);
    const float c = plUiMath::Cos(fRadians);
    return MakeFromRows(c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, 0, 0, 0, 1);
  }

  /// A rotation about the z axis by fRadians; positive turns x towards y.
  static plUiMat4 MakeRotationZ(float fRadians)
  {
    const float s = plUiMath::Sin(fRadians);
    const float c = plUiMath::Cos(fRadians);
    return MakeFromRows(c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1);
  }

  constexpr plUiVec4 GetRow(int iRow) const { return plUiVec4(Element(0, iRow), Element(1, iRow), Element(2, iRow), Element(3, iRow)); }
  constexpr void SetRow(int iRow, const plUiVec4& v)
  {
    Element(0, iRow) = v.x;
    Element(1, iRow) = v.y;
    Element(2, iRow) = v.z;
    Element(3, iRow) = v.w;
  }

  constexpr plUiVec4 GetColumn(int iColumn) const { return plUiVec4(Element(iColumn, 0), Element(iColumn, 1), Element(iColumn, 2), Element(iColumn, 3)); }
  constexpr void SetColumn(int iColumn, const plUiVec4& v)
  {
    Element(iColumn, 0) = v.x;
    Element(iColumn, 1) = v.y;
    Element(iColumn, 2) = v.z;
    Element(iColumn, 3) = v.w;
  }

  constexpr plUiMat4 operator*(const plUiMat4& rhs) const
  {
    plUiMat4 r;
    for (int iCol = 0; iCol < 4; ++iCol)
      for (int iRow = 0; iRow < 4; ++iRow)
      {
        float f = 0.0f;
        for (int k = 0; k < 4; ++k)
          f += Element(k, iRow) * rhs.Element(iCol, k);
        r.Element(iCol, iRow) = f;
      }
    return r;
  }

  constexpr plUiVec4 operator*(const plUiVec4& v) const
  {
    return plUiVec4(GetRow(0).Dot(v), GetRow(1).Dot(v), GetRow(2).Dot(v), GetRow(3).Dot(v));
  }

  /// The point v moved by the matrix, without the projective divide.
  constexpr plUiVec3 TransformPosition(const plUiVec3& v) const
  {
    const plUiVec4 r = *this * plUiVec4(v.x, v.y, v.z, 1.0f);
    return plUiVec3(r.x, r.y, r.z);
  }

  constexpr bool operator==(const plUiMat4& rhs) const
  {
    for (int i = 0; i < 16; ++i)
      if (m_fElementsCM[i] != rhs.m_fElementsCM[i])
        return false;
    return true;
  }

  PLUI_MAT4_EXTRA
};
