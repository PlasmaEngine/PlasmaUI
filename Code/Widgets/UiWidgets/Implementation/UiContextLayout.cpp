// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiWidgets/UiLayout.h>

// Stretch-aware row and column splitting and the grid layout.

void plUiLayout::ComputeSizes(float fTotal, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<float> out_sizes)
{
  const std::uint32_t uiCount = plUiMath::Min(sizes.size(), out_sizes.size());
  if (uiCount == 0)
    return;

  // Fixed and auto slots take their (clamped) size first.
  float fRemaining = fTotal - fGap * static_cast<float>(uiCount - 1);
  float fWeights = 0.0f;
  plUiSmallArray<bool, 16> settled;
  settled.resize(uiCount);
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const plUiSize& s = sizes[i];
    if (s.m_Kind == plUiSize::Kind::Weight)
    {
      fWeights += plUiMath::Max(0.0f, s.m_fValue);
      settled[i] = false;
      continue;
    }

    const float fWanted = s.m_Kind == plUiSize::Kind::Fixed ? s.m_fValue : (s.m_Measure != nullptr ? s.m_Measure() : 0.0f);
    out_sizes[i] = plUiMath::Clamp(fWanted, s.m_fMin, plUiMath::Max(s.m_fMin, s.m_fMax));
    fRemaining -= out_sizes[i];
    settled[i] = true;
  }

  // Weighted slots share the rest. A slot its min or max holds back is settled at that limit and the share is computed
  // again for the others, until no slot hits a limit.
  for (std::uint32_t uiPass = 0; uiPass <= uiCount; ++uiPass)
  {
    bool bClamped = false;
    const float fUnit = fWeights > 0.0f ? plUiMath::Max(0.0f, fRemaining) / fWeights : 0.0f;
    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      if (settled[i])
        continue;

      const plUiSize& s = sizes[i];
      const float fWanted = plUiMath::Max(0.0f, s.m_fValue) * fUnit;
      const float fClamped = plUiMath::Clamp(fWanted, s.m_fMin, plUiMath::Max(s.m_fMin, s.m_fMax));
      out_sizes[i] = fClamped;
      if (fClamped != fWanted)
      {
        settled[i] = true;
        fRemaining -= fClamped;
        fWeights -= plUiMath::Max(0.0f, s.m_fValue);
        bClamped = true;
      }
    }

    if (!bClamped)
      break;
  }
}

void plUiLayout::SplitRow(const plUiRect& r, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<plUiRect> out_rects)
{
  const std::uint32_t uiCount = plUiMath::Min(sizes.size(), out_rects.size());
  plUiSmallArray<float, 16> widths;
  widths.resize(uiCount);
  ComputeSizes(r.width, sizes.subspan(0, uiCount), fGap, widths);

  float x = r.x;
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    out_rects[i] = plUiRect(x, r.y, widths[i], r.height);
    x += widths[i] + fGap;
  }
}

void plUiLayout::SplitColumn(const plUiRect& r, plUiSpan<const plUiSize> sizes, float fGap, plUiSpan<plUiRect> out_rects)
{
  const std::uint32_t uiCount = plUiMath::Min(sizes.size(), out_rects.size());
  plUiSmallArray<float, 16> heights;
  heights.resize(uiCount);
  ComputeSizes(r.height, sizes.subspan(0, uiCount), fGap, heights);

  float y = r.y;
  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    out_rects[i] = plUiRect(r.x, y, r.width, heights[i]);
    y += heights[i] + fGap;
  }
}

plUiLayout::Grid::Grid(const plUiRect& bounds, plUiSpan<const plUiSize> columns, float fRowHeight, float fGapX, float fGapY)
  : m_Bounds(bounds)
  , m_fRowHeight(fRowHeight)
  , m_fGapX(fGapX)
  , m_fGapY(fGapY)
{
  m_ColumnW.resize(columns.size());
  m_ColumnX.resize(columns.size());
  ComputeSizes(bounds.width, columns, fGapX, m_ColumnW);

  float x = bounds.x;
  for (std::uint32_t i = 0; i < columns.size(); ++i)
  {
    m_ColumnX[i] = x;
    x += m_ColumnW[i] + fGapX;
  }
}

void plUiLayout::Grid::SetRowHeights(plUiSpan<const float> rowHeights)
{
  m_RowHeights.clear();
  plUiAppend(m_RowHeights, rowHeights);
}

float plUiLayout::Grid::GetRowHeight(std::uint32_t uiRow) const
{
  return uiRow < m_RowHeights.size() ? m_RowHeights[uiRow] : m_fRowHeight;
}

float plUiLayout::Grid::GetRowTop(std::uint32_t uiRow) const
{
  float y = m_Bounds.y;
  for (std::uint32_t i = 0; i < uiRow; ++i)
    y += GetRowHeight(i) + m_fGapY;
  return y;
}

plUiRect plUiLayout::Grid::Cell(std::uint32_t uiRow, std::uint32_t uiColumn, std::uint32_t uiRowSpan, std::uint32_t uiColumnSpan) const
{
  if (m_ColumnX.empty())
    return plUiRect(m_Bounds.x, GetRowTop(uiRow), 0.0f, GetRowHeight(uiRow));

  const std::uint32_t uiFirst = plUiMath::Min(uiColumn, static_cast<std::uint32_t>(m_ColumnX.size()) - 1);
  const std::uint32_t uiLast = plUiMath::Min(uiFirst + plUiMath::Max(uiColumnSpan, 1u) - 1, static_cast<std::uint32_t>(m_ColumnX.size()) - 1);
  const float x = m_ColumnX[uiFirst];
  const float w = m_ColumnX[uiLast] + m_ColumnW[uiLast] - x;

  const float y = GetRowTop(uiRow);
  float h = 0.0f;
  for (std::uint32_t r = 0; r < plUiMath::Max(uiRowSpan, 1u); ++r)
    h += GetRowHeight(uiRow + r) + (r > 0 ? m_fGapY : 0.0f);
  return plUiRect(x, y, w, h);
}
