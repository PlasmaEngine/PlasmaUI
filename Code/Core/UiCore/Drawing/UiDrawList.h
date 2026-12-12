// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiCore/Types/UiTypes.h>
#include <UiCore/UiCoreDLL.h>

/// \brief The commands of a draw list drawing, in the order they are stored.
/// \experimental The draw list (plUiDrawCommand, plUiDrawListWriter, plUiDrawListReader and the bytes they store) is
/// outside the semantic versioning promise: the stored format has no version yet and may change in a minor version.
struct plUiDrawCommand
{
  enum Enum : std::uint8_t
  {
    Rect,        ///< x, y, w, h, colour, corner radius
    RectOutline, ///< x, y, w, h, colour, corner radius, line width
    Polyline,    ///< colour, width, dash, gap, point count, points
    Triangles,   ///< colour, point count, points (consecutive triples)
    HGradient,   ///< x, y, w, h, left colour, right colour
    Text,        ///< x, y, w, h, colour, font size, h-align, v-align, mono, byte count, UTF-8 bytes
    PushClip,    ///< x, y, w, h
    PopClip,
    Image, ///< x, y, w, h, tint, byte count, UTF-8 texture resource id
  };
};

/// \brief Builds a retained immediate-mode UI drawing: rectangles, lines, shapes and text in px
/// relative to the element's top-left corner.
///
/// Editors that paint (time rulers, curve, gradient and track views) rebuild the drawing when
/// their view changes and write it to the blackboard entry the element binds, so the document
/// itself stays unchanged while the drawing follows every drag.
/// \experimental See plUiDrawCommand.
class PLUI_CORE_API plUiDrawListWriter
{
public:
  void Clear() { m_Data.clear(); }
  bool IsEmpty() const { return m_Data.empty(); }

  void Rect(const plUiRect& rect, const plUiColor8& color, float fRadius = 0.0f);
  void RectOutline(const plUiRect& rect, const plUiColor8& color, float fWidth = 1.0f, float fRadius = 0.0f);
  void Line(const plUiVec2& a, const plUiVec2& b, const plUiColor8& color, float fWidth = 1.0f, float fDash = 0.0f, float fGap = 0.0f);
  void Polyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth = 1.0f, float fDash = 0.0f, float fGap = 0.0f);

  /// Filled triangles, three points each.
  void Triangles(plUiSpan<const plUiVec2> points, const plUiColor8& color);

  /// A disc with an optional ring.
  void Circle(const plUiVec2& center, float fRadius, const plUiColor8& fill, const plUiColor8& ring = plUiColor8(0, 0, 0, 0), float fRingWidth = 0.0f);

  /// A square standing on its corner (timeline keys) with an optional outline.
  void Diamond(const plUiVec2& center, float fRadius, const plUiColor8& fill, const plUiColor8& outline = plUiColor8(0, 0, 0, 0), float fOutlineWidth = 0.0f);

  /// A rect blending from one colour on the left to another on the right.
  void HorizontalGradient(const plUiRect& rect, const plUiColor8& left, const plUiColor8& right);

  /// One line of text inside rect; it is cut with an ellipsis when it does not fit.
  void Text(const plUiRect& rect, plUiStringView sText, const plUiColor8& color, std::uint32_t uiFontSize, plUiTextHAlign::Enum hAlign = plUiTextHAlign::Left, plUiTextVAlign::Enum vAlign = plUiTextVAlign::Center, bool bMonospace = false);

  /// A texture (by resource id) stretched over rect and multiplied by tint.
  void Image(const plUiRect& rect, plUiStringView sTextureResource, const plUiColor8& tint = plUiColor8(255, 255, 255, 255));

  /// Commands until the matching PopClip draw only inside rect (and the outer clip).
  void PushClip(const plUiRect& rect);
  void PopClip();

  const plUiArray<std::uint8_t>& GetData() const { return m_Data; }

  /// Stores the drawing in a key/value store entry (such as a plBlackboard), where a draw list bound to it reads it.
  ///
  /// A template so that UiCore does not link the store: any type with SetEntryValue(const plUiString&, plUiSpan<const std::uint8_t>)
  /// works, and the caller includes that type's header. The bytes are only valid during the call.
  template <typename BOARD>
  void Publish(BOARD& ref_board, const plUiString& sEntry) const
  {
    ref_board.SetEntryValue(sEntry, plUiSpan<const std::uint8_t>(m_Data));
  }

private:
  void WriteCommand(plUiDrawCommand::Enum command);
  void WriteFloat(float f);
  void WriteU32(std::uint32_t ui);
  void WriteColor(const plUiColor8& color);
  void WriteRect(const plUiRect& rect);

  plUiArray<std::uint8_t> m_Data;
};

/// \brief Reads a plUiDrawListWriter drawing back, command by command.
/// \experimental See plUiDrawCommand.
class PLUI_CORE_API plUiDrawListReader
{
public:
  explicit plUiDrawListReader(const plUiArray<std::uint8_t>& data)
    : m_Data(data)
  {
  }

  bool IsAtEnd() const { return m_uiPos >= m_Data.size(); }

  plUiDrawCommand::Enum ReadCommand() { return static_cast<plUiDrawCommand::Enum>(ReadU8()); }
  std::uint8_t ReadU8() { return IsAtEnd() ? 0 : m_Data[m_uiPos++]; }
  float ReadFloat();
  std::uint32_t ReadU32();
  plUiColor8 ReadColor();
  plUiRect ReadRect();
  plUiStringView ReadString();

private:
  bool Has(std::uint32_t uiBytes) const { return m_uiPos + uiBytes <= m_Data.size(); }

  const plUiArray<std::uint8_t>& m_Data;
  std::uint32_t m_uiPos = 0;
};
