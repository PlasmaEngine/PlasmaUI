// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiTypes.h>
#include <UiWidgets/UiWidgetsDLL.h>

/// \brief How a row or column layout sizes one slot.
///
/// Fixed slots take their size in logical units. Auto slots ask m_Measure for their content size. Both are clamped to
/// [m_fMin, m_fMax] and placed first; Weight slots then share what is left in proportion to their weight, still clamped.
struct plUiSize
{
  enum class Kind : std::uint8_t
  {
    Fixed,
    Weight,
    Auto
  };

  Kind m_Kind = Kind::Weight;
  float m_fValue = 1.0f; ///< size for Fixed, share of the leftover space for Weight
  float m_fMin = 0.0f;
  float m_fMax = 1.0e9f;
  /// Content size of an Auto slot. ComputeSizes(), SplitRow() and SplitColumn() call it while they run; the size keeps
  /// it, so its captures need to live as long as the plUiSize (usually a local array built for one call).
  plUiFunction<float()> m_Measure;

  static plUiSize Fixed(float fSize)
  {
    plUiSize s;
    s.m_Kind = Kind::Fixed;
    s.m_fValue = fSize;
    return s;
  }

  static plUiSize Weight(float fWeight = 1.0f, float fMin = 0.0f, float fMax = 1.0e9f)
  {
    plUiSize s;
    s.m_Kind = Kind::Weight;
    s.m_fValue = fWeight;
    s.m_fMin = fMin;
    s.m_fMax = fMax;
    return s;
  }

  static plUiSize Auto(plUiFunction<float()> measure, float fMin = 0.0f, float fMax = 1.0e9f)
  {
    plUiSize s;
    s.m_Kind = Kind::Auto;
    s.m_Measure = measure;
    s.m_fMin = fMin;
    s.m_fMax = fMax;
    return s;
  }
};

/// \brief Lightweight, zero-allocation layout helpers for positioning Plasma UI widgets.
namespace plUiLayout
{
  /// An empty slot that soaks up leftover space, for pushing the following slots to the far end of a row or column.
  inline plUiSize Spacer(float fWeight = 1.0f)
  {
    return plUiSize::Weight(fWeight);
  }

  /// Distributes fTotal over sizes (see plUiSize) with fGap between neighbours. out_sizes must have sizes' count.
  PLUI_WIDGETS_API void ComputeSizes(float fTotal, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<float> out_sizes);

  /// Splits r left to right into one rect per entry of sizes. out_rects must have sizes' count.
  PLUI_WIDGETS_API void SplitRow(const plUiRect& r, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<plUiRect> out_rects);

  /// Splits r top to bottom into one rect per entry of sizes. out_rects must have sizes' count.
  PLUI_WIDGETS_API void SplitColumn(const plUiRect& r, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<plUiRect> out_rects);

  /// \brief Columns sized like a row layout and rows of a fixed or per-row height.
  struct PLUI_WIDGETS_API Grid
  {
    Grid(const plUiRect& bounds, plUiSpan<const plUiSize> columns, float fRowHeight, float fGapX = 8.0f, float fGapY = 8.0f);

    /// Gives each row its own height. Rows past the end of rowHeights use the default row height.
    void SetRowHeights(plUiSpan<const float> rowHeights);

    /// The rect of a cell, spanning uiRowSpan rows and uiColumnSpan columns including the gaps between them. The spans come
    /// in the same order as the position: rows first.
    plUiRect Cell(std::uint32_t uiRow, std::uint32_t uiColumn, std::uint32_t uiRowSpan = 1, std::uint32_t uiColumnSpan = 1) const;

    float GetRowTop(std::uint32_t uiRow) const;
    float GetRowHeight(std::uint32_t uiRow) const;
    std::uint32_t GetColumnCount() const { return static_cast<std::uint32_t>(m_ColumnX.size()); }

    /// The left edge and the width of column uiColumn (less than GetColumnCount()).
    float GetColumnX(std::uint32_t uiColumn) const { return m_ColumnX[uiColumn]; }
    float GetColumnWidth(std::uint32_t uiColumn) const { return m_ColumnW[uiColumn]; }

    plUiRect m_Bounds;
    float m_fRowHeight = 28.0f;
    float m_fGapX = 8.0f;
    float m_fGapY = 8.0f;

  private:
    plUiSmallArray<float, 8> m_ColumnX;
    plUiSmallArray<float, 8> m_ColumnW;
    plUiSmallArray<float, 16> m_RowHeights;
  };

  /// \brief Two-column form: a label column of fixed width and a field column taking the rest.
  ///
  /// plUiContext::BeginForm() measures the label column from the labels; plUiContext::FormRow() draws a label and
  /// returns its field rect.
  struct Form
  {
    struct Row
    {
      plUiRect m_Label;
      plUiRect m_Field;
    };

    Form() = default;

    Form(const plUiRect& bounds, float fLabelWidth, float fRowHeight = 28.0f, float fGap = 8.0f, float fLabelGap = 12.0f)
      : m_Bounds(bounds)
      , m_fLabelWidth(fLabelWidth)
      , m_fRowHeight(fRowHeight)
      , m_fGap(fGap)
      , m_fLabelGap(fLabelGap)
      , m_fCursorY(bounds.y)
    {
    }

    /// Allocates the next row. fHeight 0 uses the default row height.
    Row Next(float fHeight = 0.0f)
    {
      const float h = fHeight > 0.0f ? fHeight : m_fRowHeight;
      const float fLabelW = plUiMath::Min(m_fLabelWidth, m_Bounds.width);
      Row row;
      row.m_Label = plUiRect(m_Bounds.x, m_fCursorY, fLabelW, h);
      row.m_Field = plUiRect(m_Bounds.x + fLabelW + m_fLabelGap, m_fCursorY, plUiMath::Max(0.0f, m_Bounds.width - fLabelW - m_fLabelGap), h);
      m_fCursorY += h + m_fGap;
      return row;
    }

    /// Allocates a row spanning both columns, for section headers and wide controls.
    plUiRect NextFullWidth(float fHeight = 0.0f)
    {
      const float h = fHeight > 0.0f ? fHeight : m_fRowHeight;
      const plUiRect r(m_Bounds.x, m_fCursorY, m_Bounds.width, h);
      m_fCursorY += h + m_fGap;
      return r;
    }

    void Space(float fPixels) { m_fCursorY += fPixels; }
    float GetUsedHeight() const { return plUiMath::Max(0.0f, m_fCursorY - m_fGap - m_Bounds.y); }

    plUiRect m_Bounds;
    float m_fLabelWidth = 120.0f;
    float m_fRowHeight = 28.0f;
    float m_fGap = 8.0f;
    float m_fLabelGap = 12.0f;
    float m_fCursorY = 0.0f;
  };

  inline plUiRect Inset(const plUiRect& r, float fPadX, float fPadY)
  {
    return plUiRect(r.x + fPadX, r.y + fPadY, plUiMath::Max(0.0f, r.width - fPadX * 2.0f), plUiMath::Max(0.0f, r.height - fPadY * 2.0f));
  }

  inline plUiRect Inset(const plUiRect& r, float fPad)
  {
    return Inset(r, fPad, fPad);
  }

  /// Splits r horizontally into uiColumnCount equal columns separated by fGap.
  inline plUiRect Column(const plUiRect& r, std::uint32_t uiIndex, std::uint32_t uiColumnCount, float fGap)
  {
    if (uiColumnCount == 0)
      return r;
    const float fColW = (r.width - fGap * static_cast<float>(uiColumnCount - 1)) / static_cast<float>(uiColumnCount);
    return plUiRect(r.x + static_cast<float>(uiIndex) * (fColW + fGap), r.y, fColW, r.height);
  }

  /// Vertical flow cursor that allocates stacked rects top-to-bottom.
  struct VStack
  {
    plUiRect m_Bounds;
    float m_fCursorY = 0.0f;
    float m_fGap = 0.0f;

    explicit VStack(const plUiRect& bounds, float fGap = 8.0f)
      : m_Bounds(bounds)
      , m_fCursorY(bounds.y)
      , m_fGap(fGap)
    {
    }

    plUiRect Take(float fHeight)
    {
      const plUiRect out(m_Bounds.x, m_fCursorY, m_Bounds.width, fHeight);
      m_fCursorY += fHeight + m_fGap;
      return out;
    }

    void Space(float fPixels) { m_fCursorY += fPixels; }
    float GetRemainingHeight() const { return plUiMath::Max(0.0f, m_Bounds.y + m_Bounds.height - m_fCursorY); }
    plUiRect TakeRemaining()
    {
      const float h = GetRemainingHeight();
      return Take(h);
    }
  };

  /// Horizontal flow cursor that allocates side-by-side rects left-to-right.
  struct HStack
  {
    plUiRect m_Bounds;
    float m_fCursorX = 0.0f;
    float m_fGap = 0.0f;

    explicit HStack(const plUiRect& bounds, float fGap = 8.0f)
      : m_Bounds(bounds)
      , m_fCursorX(bounds.x)
      , m_fGap(fGap)
    {
    }

    plUiRect Take(float fWidth)
    {
      const plUiRect out(m_fCursorX, m_Bounds.y, fWidth, m_Bounds.height);
      m_fCursorX += fWidth + m_fGap;
      return out;
    }

    void Space(float fPixels) { m_fCursorX += fPixels; }
    float GetRemainingWidth() const { return plUiMath::Max(0.0f, m_Bounds.x + m_Bounds.width - m_fCursorX); }
    plUiRect TakeRemaining()
    {
      const float w = GetRemainingWidth();
      return Take(w);
    }
  };
} // namespace plUiLayout
