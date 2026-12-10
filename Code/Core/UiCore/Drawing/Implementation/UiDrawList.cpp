// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiCore/Drawing/UiDrawList.h>

#include <cstddef>
#include <cstring>

namespace
{
  static_assert(sizeof(plUiVec2) == 2 * sizeof(float) && offsetof(plUiVec2, x) == 0 && offsetof(plUiVec2, y) == sizeof(float),
    "plUiVec2 must be two tightly packed floats for direct draw list serialization.");

  inline std::uint8_t* ReserveBytes(plUiArray<std::uint8_t>& ref_data, std::size_t uiBytes)
  {
    const std::size_t uiOldSize = ref_data.size();
    const std::size_t uiNewSize = uiOldSize + uiBytes;
    if (uiNewSize > ref_data.capacity())
    {
      const std::size_t uiCap = ref_data.capacity();
      const std::size_t uiGrown = uiCap == 0 ? std::size_t(256) : uiCap * 2;
      ref_data.reserve(uiGrown > uiNewSize ? uiGrown : uiNewSize);
    }
    ref_data.resize(uiNewSize);
    return ref_data.data() + uiOldSize;
  }

  inline void PutU8(std::uint8_t*& ref_p, std::uint8_t ui)
  {
    *ref_p++ = ui;
  }

  inline void PutFloat(std::uint8_t*& ref_p, float f)
  {
    std::memcpy(ref_p, &f, sizeof(float));
    ref_p += sizeof(float);
  }

  inline void PutU32(std::uint8_t*& ref_p, std::uint32_t ui)
  {
    std::memcpy(ref_p, &ui, sizeof(std::uint32_t));
    ref_p += sizeof(std::uint32_t);
  }

  inline void PutColor(std::uint8_t*& ref_p, const plUiColor8& color)
  {
    ref_p[0] = color.r;
    ref_p[1] = color.g;
    ref_p[2] = color.b;
    ref_p[3] = color.a;
    ref_p += 4;
  }

  inline void PutRect(std::uint8_t*& ref_p, const plUiRect& rect)
  {
    PutFloat(ref_p, rect.x);
    PutFloat(ref_p, rect.y);
    PutFloat(ref_p, rect.width);
    PutFloat(ref_p, rect.height);
  }
} // namespace

void plUiDrawListWriter::WriteCommand(plUiDrawCommand::Enum command)
{
  std::uint8_t* p = ReserveBytes(m_Data, 1);
  PutU8(p, static_cast<std::uint8_t>(command));
}

void plUiDrawListWriter::WriteFloat(float f)
{
  std::uint8_t* p = ReserveBytes(m_Data, sizeof(float));
  PutFloat(p, f);
}

void plUiDrawListWriter::WriteU32(std::uint32_t ui)
{
  std::uint8_t* p = ReserveBytes(m_Data, sizeof(std::uint32_t));
  PutU32(p, ui);
}

void plUiDrawListWriter::WriteColor(const plUiColor8& color)
{
  std::uint8_t* p = ReserveBytes(m_Data, 4);
  PutColor(p, color);
}

void plUiDrawListWriter::WriteRect(const plUiRect& rect)
{
  std::uint8_t* p = ReserveBytes(m_Data, 4 * sizeof(float));
  PutRect(p, rect);
}

void plUiDrawListWriter::Rect(const plUiRect& rect, const plUiColor8& color, float fRadius)
{
  if (color.a == 0 || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float) + 4 + sizeof(float));
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::Rect));
  PutRect(p, rect);
  PutColor(p, color);
  PutFloat(p, fRadius);
}

void plUiDrawListWriter::RectOutline(const plUiRect& rect, const plUiColor8& color, float fWidth, float fRadius)
{
  if (color.a == 0 || fWidth <= 0.0f || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float) + 4 + 2 * sizeof(float));
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::RectOutline));
  PutRect(p, rect);
  PutColor(p, color);
  PutFloat(p, fRadius);
  PutFloat(p, fWidth);
}

void plUiDrawListWriter::Line(const plUiVec2& a, const plUiVec2& b, const plUiColor8& color, float fWidth, float fDash, float fGap)
{
  const plUiVec2 points[] = {a, b};
  Polyline(std::span(points), color, fWidth, fDash, fGap);
}

void plUiDrawListWriter::Polyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth, float fDash, float fGap)
{
  if (color.a == 0 || points.size() < 2)
    return;

  const std::size_t uiPointBytes = points.size() * sizeof(plUiVec2);
  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 + 3 * sizeof(float) + sizeof(std::uint32_t) + uiPointBytes);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::Polyline));
  PutColor(p, color);
  PutFloat(p, fWidth);
  PutFloat(p, fDash);
  PutFloat(p, fGap);
  PutU32(p, static_cast<std::uint32_t>(points.size()));
  std::memcpy(p, points.data(), uiPointBytes);
}

void plUiDrawListWriter::Triangles(plUiSpan<const plUiVec2> points, const plUiColor8& color)
{
  if (color.a == 0 || points.size() < 3)
    return;

  const std::size_t uiPointBytes = points.size() * sizeof(plUiVec2);
  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 + sizeof(std::uint32_t) + uiPointBytes);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::Triangles));
  PutColor(p, color);
  PutU32(p, static_cast<std::uint32_t>(points.size()));
  std::memcpy(p, points.data(), uiPointBytes);
}

void plUiDrawListWriter::Circle(const plUiVec2& center, float fRadius, const plUiColor8& fill, const plUiColor8& ring, float fRingWidth)
{
  const plUiRect rect(center.x - fRadius, center.y - fRadius, fRadius * 2.0f, fRadius * 2.0f);
  Rect(rect, fill, fRadius);
  RectOutline(rect, ring, fRingWidth, fRadius);
}

void plUiDrawListWriter::Diamond(const plUiVec2& center, float fRadius, const plUiColor8& fill, const plUiColor8& outline, float fOutlineWidth)
{
  const plUiVec2 top(center.x, center.y - fRadius);
  const plUiVec2 right(center.x + fRadius, center.y);
  const plUiVec2 bottom(center.x, center.y + fRadius);
  const plUiVec2 left(center.x - fRadius, center.y);

  const plUiVec2 fillPoints[] = {top, right, bottom, top, bottom, left};
  Triangles(std::span(fillPoints), fill);

  const plUiVec2 outlinePoints[] = {top, right, bottom, left, top};
  Polyline(std::span(outlinePoints), outline, fOutlineWidth);
}

void plUiDrawListWriter::HorizontalGradient(const plUiRect& rect, const plUiColor8& left, const plUiColor8& right)
{
  if ((left.a == 0 && right.a == 0) || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float) + 8);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::HGradient));
  PutRect(p, rect);
  PutColor(p, left);
  PutColor(p, right);
}

void plUiDrawListWriter::Text(const plUiRect& rect, plUiStringView sText, const plUiColor8& color, std::uint32_t uiFontSize, plUiTextHAlign::Enum hAlign, plUiTextVAlign::Enum vAlign, bool bMonospace)
{
  if (color.a == 0 || sText.empty() || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const std::size_t uiTextBytes = sText.size();
  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float) + 4 + sizeof(std::uint32_t) + 3 + sizeof(std::uint32_t) + uiTextBytes);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::Text));
  PutRect(p, rect);
  PutColor(p, color);
  PutU32(p, uiFontSize);
  PutU8(p, static_cast<std::uint8_t>(hAlign));
  PutU8(p, static_cast<std::uint8_t>(vAlign));
  PutU8(p, bMonospace ? 1 : 0);
  PutU32(p, static_cast<std::uint32_t>(uiTextBytes));
  std::memcpy(p, sText.data(), uiTextBytes);
}

void plUiDrawListWriter::Image(const plUiRect& rect, plUiStringView sTextureResource, const plUiColor8& tint)
{
  if (tint.a == 0 || sTextureResource.empty() || rect.width <= 0.0f || rect.height <= 0.0f)
    return;

  const std::size_t uiResourceBytes = sTextureResource.size();
  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float) + 4 + sizeof(std::uint32_t) + uiResourceBytes);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::Image));
  PutRect(p, rect);
  PutColor(p, tint);
  PutU32(p, static_cast<std::uint32_t>(uiResourceBytes));
  std::memcpy(p, sTextureResource.data(), uiResourceBytes);
}

void plUiDrawListWriter::PushClip(const plUiRect& rect)
{
  std::uint8_t* p = ReserveBytes(m_Data, 1 + 4 * sizeof(float));
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::PushClip));
  PutRect(p, rect);
}

void plUiDrawListWriter::PopClip()
{
  std::uint8_t* p = ReserveBytes(m_Data, 1);
  PutU8(p, static_cast<std::uint8_t>(plUiDrawCommand::PopClip));
}

//////////////////////////////////////////////////////////////////////////

float plUiDrawListReader::ReadFloat()
{
  if (!Has(sizeof(float)))
  {
    m_uiPos = m_Data.size();
    return 0.0f;
  }

  float f;
  std::memcpy(&f, m_Data.data() + m_uiPos, sizeof(float));
  m_uiPos += sizeof(float);
  return f;
}

std::uint32_t plUiDrawListReader::ReadU32()
{
  if (!Has(sizeof(std::uint32_t)))
  {
    m_uiPos = m_Data.size();
    return 0;
  }

  std::uint32_t ui;
  std::memcpy(&ui, m_Data.data() + m_uiPos, sizeof(std::uint32_t));
  m_uiPos += sizeof(std::uint32_t);
  return ui;
}

plUiColor8 plUiDrawListReader::ReadColor()
{
  if (!Has(4))
  {
    m_uiPos = m_Data.size();
    return plUiColor8(0, 0, 0, 0);
  }

  const plUiColor8 color(m_Data[m_uiPos], m_Data[m_uiPos + 1], m_Data[m_uiPos + 2], m_Data[m_uiPos + 3]);
  m_uiPos += 4;
  return color;
}

plUiRect plUiDrawListReader::ReadRect()
{
  if (Has(4 * sizeof(float)))
  {
    float v[4];
    std::memcpy(v, m_Data.data() + m_uiPos, sizeof(v));
    m_uiPos += sizeof(v);
    return plUiRect(v[0], v[1], v[2], v[3]);
  }

  const float x = ReadFloat();
  const float y = ReadFloat();
  const float w = ReadFloat();
  const float h = ReadFloat();
  return plUiRect(x, y, w, h);
}

plUiStringView plUiDrawListReader::ReadString()
{
  const std::uint32_t uiBytes = ReadU32();
  if (!Has(uiBytes))
  {
    m_uiPos = m_Data.size();
    return {};
  }

  const char* szStart = reinterpret_cast<const char*>(m_Data.data() + m_uiPos);
  m_uiPos += uiBytes;
  return plUiStringView(szStart, uiBytes);
}
