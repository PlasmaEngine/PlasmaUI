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
///
/// The values are part of the stored format: a new command takes a new value, and an existing one never changes.
/// \experimental The draw list (plUiDrawCommand, plUiDrawListWriter, plUiDrawListReader and the bytes they store) is
/// outside the semantic versioning promise: its stored format may change in a minor version.
enum class plUiDrawCommand : std::uint8_t
{
  Rect = 0,               ///< x, y, w, h, colour, corner radius
  RectOutline = 1,        ///< x, y, w, h, colour, corner radius, line width
  Polyline = 2,           ///< colour, width, dash length, gap length, point count, points
  Triangles = 3,          ///< colour, point count, points (consecutive triples)
  HorizontalGradient = 4, ///< x, y, w, h, left colour, right colour
  Text = 5,               ///< x, y, w, h, colour, font size (float), h-align, v-align, mono, byte count, UTF-8 bytes
  PushClip = 6,           ///< x, y, w, h
  PopClip = 7,
  Image = 8, ///< x, y, w, h, tint, byte count, UTF-8 texture resource id
};

/// \brief Builds a retained immediate-mode UI drawing: rectangles, lines, shapes and text in px
/// relative to the element's top-left corner.
///
/// Editors that paint (time rulers, curve, gradient and track views) rebuild the drawing when
/// their view changes and write it to the key/value store entry the element binds, so the document
/// itself stays unchanged while the drawing follows every drag.
///
/// The functions take the same names, parameters and defaults as the plUiDrawBuilder functions that replay them.
/// The stored bytes start with kVersion; plUiDrawListReader reads nothing from data of another version.
/// \experimental See plUiDrawCommand.
class PLUI_CORE_API plUiDrawListWriter
{
public:
  /// The format version written as the first byte of a drawing that has any commands.
  static constexpr std::uint8_t kVersion = 1;

  void Clear() { m_Data.clear(); }
  bool IsEmpty() const { return m_Data.empty(); }

  void AddRect(const plUiRect& rect, const plUiColor8& color, float fCornerRadius = 0.0f);
  void AddRectOutline(const plUiRect& rect, const plUiColor8& color, float fWidth = 1.0f, float fCornerRadius = 0.0f);
  void AddLine(const plUiVec2& vStart, const plUiVec2& vEnd, const plUiColor8& color, float fWidth = 1.0f, float fDashLength = 0.0f, float fGapLength = 0.0f);

  /// A polyline drawn in dashes of fDashLength with gaps of fGapLength, as plUiDrawBuilder::AddDashedPolyline(). A dash
  /// length of 0 draws the line solid.
  void AddPolyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth = 1.0f, float fDashLength = 0.0f, float fGapLength = 0.0f);

  /// Filled triangles, three points each.
  void AddTriangles(plUiSpan<const plUiVec2> points, const plUiColor8& color);

  /// A disc with an optional ring.
  void AddCircle(const plUiVec2& vCenter, float fRadius, const plUiColor8& fill, const plUiColor8& ring = plUiColor8(0, 0, 0, 0), float fRingWidth = 0.0f);

  /// A square standing on its corner (timeline keys) with an optional outline.
  void AddDiamond(const plUiVec2& vCenter, float fRadius, const plUiColor8& fill, const plUiColor8& outline = plUiColor8(0, 0, 0, 0), float fOutlineWidth = 0.0f);

  /// A rect blending from one colour on the left to another on the right.
  void AddHorizontalGradient(const plUiRect& rect, const plUiColor8& left, const plUiColor8& right);

  /// One line of text inside rect, fFontSize px high; it is cut with an ellipsis when it does not fit. The alignment
  /// defaults are plUiDrawBuilder::AddText()'s: left and top.
  void AddText(const plUiRect& rect, plUiStringView sText, const plUiColor8& color, float fFontSize, plUiTextHAlign hAlign = plUiTextHAlign::Left,
    plUiTextVAlign vAlign = plUiTextVAlign::Top, bool bMonospace = false);

  /// A texture (by resource id) stretched over rect and multiplied by tint.
  void AddImage(const plUiRect& rect, plUiStringView sTextureResource, const plUiColor8& tint = plUiColor8(255, 255, 255, 255));

  /// Commands until the matching PopClip draw only inside rect (and the outer clip).
  void PushClip(const plUiRect& rect);
  void PopClip();

  /// The stored drawing, valid until the next change to the writer.
  plUiSpan<const std::uint8_t> GetData() const { return m_Data; }

  /// Stores the drawing in a key/value store entry, where a draw list bound to it reads it.
  ///
  /// A template so that UiCore does not link the store: any type with SetEntryValue(const plUiString&, plUiSpan<const std::uint8_t>)
  /// works, and the caller includes that type's header. The bytes are only valid during the call.
  template <typename BOARD>
  void Publish(BOARD& ref_board, plUiStringView sEntry) const
  {
    ref_board.SetEntryValue(plUiString(sEntry), GetData());
  }

private:
  /// Appends uiBytes to the data, after the version byte when the data is empty, and returns where they start.
  std::uint8_t* Reserve(std::size_t uiBytes);

  plUiArray<std::uint8_t> m_Data;
};

/// \brief Reads a plUiDrawListWriter drawing back, command by command.
///
/// It reads the bytes in place, so they must stay valid and unchanged while the reader is used. Data of another
/// format version (see plUiDrawListWriter::kVersion) reads as empty.
/// \experimental See plUiDrawCommand.
class PLUI_CORE_API plUiDrawListReader
{
public:
  explicit plUiDrawListReader(plUiSpan<const std::uint8_t> data);

  /// A temporary array would be gone before the first read.
  explicit plUiDrawListReader(plUiArray<std::uint8_t>&& data) = delete;

  bool IsAtEnd() const { return m_uiPos >= m_Data.size(); }

  plUiDrawCommand ReadCommand() { return static_cast<plUiDrawCommand>(ReadU8()); }
  std::uint8_t ReadU8() { return IsAtEnd() ? 0 : m_Data[m_uiPos++]; }
  float ReadFloat();
  std::uint32_t ReadU32();
  plUiColor8 ReadColor();
  plUiRect ReadRect();
  plUiStringView ReadString();

private:
  bool Has(std::uint32_t uiBytes) const { return std::uint64_t(m_uiPos) + uiBytes <= m_Data.size(); }

  plUiSpan<const std::uint8_t> m_Data;
  std::uint32_t m_uiPos = 0;
};
