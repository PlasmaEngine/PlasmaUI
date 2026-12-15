// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCoreTest/UiCoreTestPCH.h>

#include <UiBase/UiBytes.h>
#include <UiBase/UiHash.h>
#include <UiBase/UiProfile.h>
#include <UiCore/Animation/UiAnimationClip.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Drawing/UiDrawList.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/Geometry/UiPathGeometry.h>
#include <UiCore/Input/UiTouchMath.h>
#include <UiCore/Text/UiTextLayout.h>
#include <UiCore/Types/UiTypes.h>

#include <algorithm>
#include <cstring>

namespace
{
  plUiFontResourceDescriptor MakeTestFontDescriptor()
  {
    plUiFontResourceDescriptor desc;
    desc.m_fBaseSize = 48.0f;
    desc.m_fAscent = 36.0f;
    desc.m_fDescent = -12.0f;
    desc.m_fLineGap = 4.0f;
    desc.m_fSdfSpread = 8.0f;
    desc.m_uiAtlasWidth = 64;
    desc.m_uiAtlasHeight = 64;
    desc.m_AtlasData.resize(64 * 64, 128);

    const char* szChars = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.";
    for (std::uint32_t i = 0; szChars[i] != '\0'; ++i)
    {
      plUiFontGlyph glyph;
      glyph.m_uiCodepoint = static_cast<std::uint32_t>(szChars[i]);
      glyph.m_vAtlasPos = plUiVec2U32(i % 8, i / 8);
      glyph.m_vAtlasSize = (szChars[i] == ' ') ? plUiVec2U32::MakeZero() : plUiVec2U32(20, 32);
      glyph.m_vBearing = plUiVec2(2.0f, 30.0f);
      glyph.m_fAdvance = (szChars[i] == ' ') ? 12.0f : 24.0f;
      desc.m_Glyphs.push_back(glyph);
    }

    // Add a kerning pair for 'A' + 'V'
    desc.m_Kerning.insert_or_assign((static_cast<std::uint64_t>('A') << 32) | static_cast<std::uint64_t>('V'), -6.0f);
    return desc;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST_GROUP(UiCore);

PLUI_CREATE_SIMPLE_TEST(UiCore, FontDataAndTextLayout)
{
  plUiFontResourceDescriptor desc = MakeTestFontDescriptor();

  plUiArray<std::uint8_t> bytes;
  {
    plUiByteWriter writer(bytes);
    desc.Save(writer);
  }

  // Foundation's layout: a 16-bit version, six 4-byte metrics, then 64-bit counts before the atlas, the 32-byte glyphs
  // and the 12-byte kerning pairs, and the 4-byte SDF spread.
  PLUI_TEST_INT(bytes.size(), 2 + 6 * 4 + 8 + desc.m_AtlasData.size() + 8 + desc.m_Glyphs.size() * 32 + 8 + desc.m_Kerning.size() * 12 + 4);

  plUiFontResourceDescriptor loaded;
  {
    plUiByteReader reader(bytes);
    PLUI_TEST_BOOL(loaded.Load(reader).Succeeded());
    PLUI_TEST_INT(reader.GetRemaining(), 0);
  }

  // Cut short anywhere, the data fails to load instead of reading past the end.
  for (std::size_t uiCut : {std::size_t(1), std::size_t(10), bytes.size() / 2, bytes.size() - 1})
  {
    plUiFontResourceDescriptor partial;
    plUiByteReader reader(plUiSpan<const std::uint8_t>(bytes.data(), uiCut));
    PLUI_TEST_BOOL(partial.Load(reader).Failed());
  }

  PLUI_TEST_FLOAT(loaded.m_fBaseSize, 48.0f, 0.001f);
  PLUI_TEST_FLOAT(loaded.m_fSdfSpread, 8.0f, 0.001f);
  PLUI_TEST_INT(loaded.m_Glyphs.size(), desc.m_Glyphs.size());

  plUiFontData font;
  font.SetDescriptor(std::move(loaded));
  PLUI_TEST_BOOL(font.HasGlyphs());
  PLUI_TEST_BOOL(font.GetGlyph('A') != nullptr);
  PLUI_TEST_BOOL(font.GetGlyph(0x2603) == nullptr);
  PLUI_TEST_FLOAT(font.GetKerning('A', 'V'), -6.0f, 0.001f);
  PLUI_TEST_FLOAT(font.GetLineHeight(), 52.0f, 0.001f);

  // Measure kerning effect at base size (48px): 'A' (24) + kern (-6) + 'V' (24) = 42
  plUiTextLayoutOptions opts;
  opts.m_fFontSize = 48.0f;
  const plUiVec2 vKerned = plUiTextLayout::Measure(&font, "AV", opts);
  PLUI_TEST_FLOAT(vKerned.x, 42.0f, 0.01f);
  PLUI_TEST_FLOAT(vKerned.y, 52.0f, 0.01f);

  // Word wrapping at 24px (scale 0.5 -> glyph advance 12px, space 6px)
  opts.m_fFontSize = 24.0f;
  opts.m_fWrapWidth = 70.0f;
  plUiArray<plUiTextLine> lines;
  plUiTextLayout::Layout(font, "Hello World", opts, lines);
  PLUI_TEST_INT(lines.size(), 2);
  PLUI_TEST_FLOAT(lines[0].m_fWidth, 60.0f, 0.01f); // "Hello" = 5 * 12
  PLUI_TEST_FLOAT(lines[1].m_fWidth, 60.0f, 0.01f); // "World" = 5 * 12

  // Missing glyphs
  plUiHashSet<std::uint32_t> missing;
  plUiTextLayout::CollectMissingGlyphs(font, "A \xE2\x98\x83 B", missing);
  PLUI_TEST_INT(missing.size(), 1);
  PLUI_TEST_BOOL(missing.contains(0x2603));

  // Shrink sizing
  opts.m_fFontSize = 48.0f;
  opts.m_fWrapWidth = 0.0f;
  const plUiShrinkResult shrunk = plUiTextLayout::ComputeShrinkSize(&font, "HelloWorld", opts, plUiVec2(120.0f, 60.0f), 8.0f);
  PLUI_TEST_BOOL(shrunk.m_bFits);
  PLUI_TEST_FLOAT(shrunk.m_fFontSize, 24.0f, 0.01f);

  // Wrapping comes from the options: wrapped at 120 px, "Hello World" fits two lines at a larger size than on one.
  opts.m_fWrapWidth = 120.0f;
  const plUiShrinkResult wrapped = plUiTextLayout::ComputeShrinkSize(&font, "Hello World", opts, plUiVec2(120.0f, 60.0f), 8.0f);
  PLUI_TEST_BOOL(wrapped.m_bFits);
  PLUI_TEST_BOOL(wrapped.m_fFontSize > shrunk.m_fFontSize);

  // Text that fits at no size reports so, at the minimum size.
  opts.m_fWrapWidth = 0.0f;
  const plUiShrinkResult tooLong = plUiTextLayout::ComputeShrinkSize(&font, "HelloWorldHelloWorldHelloWorld", opts, plUiVec2(20.0f, 60.0f), 8.0f);
  PLUI_TEST_BOOL(!tooLong.m_bFits);
  PLUI_TEST_FLOAT(tooLong.m_fFontSize, 8.0f, 0.01f);

  // Pseudo-localization
  plUiString sPseudo;
  plUiPseudoLocalize("Options", 0.4f, sPseudo);
  PLUI_TEST_BOOL(sPseudo.starts_with("["));
  PLUI_TEST_BOOL(sPseudo.ends_with("~~~]"));
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawListRoundTrip)
{
  plUiDrawListWriter writer;
  writer.AddRect(plUiRect(10, 20, 100, 50), plUiColor8(24, 26, 31, 255), 6.0f);
  writer.AddRectOutline(plUiRect(15, 25, 90, 40), plUiColor8(120, 130, 140, 200), 2.5f, 4.0f);
  const plUiVec2 polyPoints[] = {plUiVec2(1, 2), plUiVec2(3, 4), plUiVec2(5.5f, 6.5f)};
  writer.AddPolyline(std::span(polyPoints), plUiColor8(10, 20, 30, 255), 1.5f, 4.0f, 2.0f);
  const plUiVec2 triPoints[] = {plUiVec2(0, 0), plUiVec2(10, 0), plUiVec2(5, 10)};
  writer.AddTriangles(std::span(triPoints), plUiColor8(255, 128, 64, 192));
  writer.AddHorizontalGradient(plUiRect(2, 4, 80, 16), plUiColor8(1, 2, 3, 255), plUiColor8(4, 5, 6, 128));
  writer.PushClip(plUiRect(0, 0, 200, 100));
  writer.AddText(plUiRect(12, 22, 80, 20), "UiCore", plUiColor8(230, 235, 240, 255), 14.0f, plUiTextHAlign::Center, plUiTextVAlign::Center, true);
  writer.AddImage(plUiRect(30, 40, 64, 32), "Icons/Logo", plUiColor8(255, 250, 245, 255));
  writer.PopClip();

  // Degenerate commands must emit nothing.
  const std::size_t uiSizeBeforeNoOps = writer.GetData().size();
  writer.AddRect(plUiRect(0, 0, 10, 10), plUiColor8(255, 255, 255, 0));
  writer.AddRect(plUiRect(0, 0, 0, 10), plUiColor8(255, 255, 255, 255));
  writer.AddRectOutline(plUiRect(0, 0, 10, 10), plUiColor8(255, 255, 255, 255), 0.0f);
  writer.AddPolyline(plUiSpan<const plUiVec2>(polyPoints, 1), plUiColor8(255, 255, 255, 255), 1.0f);
  writer.AddTriangles(plUiSpan<const plUiVec2>(triPoints, 2), plUiColor8(255, 255, 255, 255));
  writer.AddHorizontalGradient(plUiRect(0, 0, 10, 10), plUiColor8(0, 0, 0, 0), plUiColor8(0, 0, 0, 0));
  writer.AddText(plUiRect(0, 0, 10, 10), "", plUiColor8(255, 255, 255, 255), 12.0f);
  writer.AddText(plUiRect(0, 0, 10, 10), "x", plUiColor8(255, 255, 255, 255), 0.0f);
  writer.AddImage(plUiRect(0, 0, 10, 10), "", plUiColor8(255, 255, 255, 255));
  PLUI_TEST_INT(writer.GetData().size(), uiSizeBeforeNoOps);

  // Exact byte layout size across every command type.
  const std::size_t uiExpectedBytes =
    1 +                    // version
    25 +                   // Rect
    29 +                   // RectOutline
    (21 + 3 * 8) +         // Polyline (3 points)
    (9 + 3 * 8) +          // Triangles (3 points)
    25 +                   // HorizontalGradient
    17 +                   // PushClip
    (32 + 6) +             // Text ("UiCore")
    (25 + 10) +            // Image ("Icons/Logo")
    1;                     // PopClip
  PLUI_TEST_INT(writer.GetData().size(), uiExpectedBytes);

  // Publish takes any store with SetEntryValue(name, bytes), so UiCore never links a host's blackboard.
  struct TestStore
  {
    void SetEntryValue(const plUiString& sName, plUiSpan<const std::uint8_t> value)
    {
      m_sName = sName;
      m_Value.assign(value.begin(), value.end());
    }

    plUiString m_sName;
    plUiArray<std::uint8_t> m_Value;
  };

  TestStore store;
  const plUiString sKey(plUiString("Ui.DrawList"));
  writer.Publish(store, sKey);

  PLUI_TEST_BOOL(store.m_sName == sKey);
  if (!PLUI_TEST_BOOL(std::ranges::equal(store.m_Value, writer.GetData())))
    return;

  PLUI_TEST_INT(store.m_Value[0], plUiDrawListWriter::kVersion);
  plUiDrawListReader reader(store.m_Value);
  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::Rect);
  const plUiRect rect = reader.ReadRect();
  PLUI_TEST_FLOAT(rect.x, 10.0f, 0.001f);
  PLUI_TEST_FLOAT(rect.y, 20.0f, 0.001f);
  PLUI_TEST_FLOAT(rect.width, 100.0f, 0.001f);
  PLUI_TEST_FLOAT(rect.height, 50.0f, 0.001f);
  const plUiColor8 rectColor = reader.ReadColor();
  PLUI_TEST_INT(rectColor.r, 24);
  PLUI_TEST_INT(rectColor.g, 26);
  PLUI_TEST_INT(rectColor.b, 31);
  PLUI_TEST_INT(rectColor.a, 255);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 6.0f, 0.001f);

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::RectOutline);
  const plUiRect outlineRect = reader.ReadRect();
  PLUI_TEST_FLOAT(outlineRect.x, 15.0f, 0.001f);
  PLUI_TEST_FLOAT(outlineRect.height, 40.0f, 0.001f);
  const plUiColor8 outlineColor = reader.ReadColor();
  PLUI_TEST_INT(outlineColor.r, 120);
  PLUI_TEST_INT(outlineColor.a, 200);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 4.0f, 0.001f);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 2.5f, 0.001f);

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::Polyline);
  const plUiColor8 polyColor = reader.ReadColor();
  PLUI_TEST_INT(polyColor.g, 20);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 1.5f, 0.001f);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 4.0f, 0.001f);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 2.0f, 0.001f);
  PLUI_TEST_INT(reader.ReadU32(), 3u);
  for (const plUiVec2& expected : polyPoints)
  {
    PLUI_TEST_FLOAT(reader.ReadFloat(), expected.x, 0.001f);
    PLUI_TEST_FLOAT(reader.ReadFloat(), expected.y, 0.001f);
  }

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::Triangles);
  const plUiColor8 triColor = reader.ReadColor();
  PLUI_TEST_INT(triColor.r, 255);
  PLUI_TEST_INT(triColor.a, 192);
  PLUI_TEST_INT(reader.ReadU32(), 3u);
  for (const plUiVec2& expected : triPoints)
  {
    PLUI_TEST_FLOAT(reader.ReadFloat(), expected.x, 0.001f);
    PLUI_TEST_FLOAT(reader.ReadFloat(), expected.y, 0.001f);
  }

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::HorizontalGradient);
  PLUI_TEST_FLOAT(reader.ReadRect().width, 80.0f, 0.001f);
  PLUI_TEST_INT(reader.ReadColor().b, 3);
  PLUI_TEST_INT(reader.ReadColor().a, 128);

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::PushClip);
  PLUI_TEST_FLOAT(reader.ReadRect().width, 200.0f, 0.001f);

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::Text);
  PLUI_IGNORE_UNUSED(reader.ReadRect());
  PLUI_TEST_INT(reader.ReadColor().r, 230);
  PLUI_TEST_FLOAT(reader.ReadFloat(), 14.0f, 0.001f);
  PLUI_TEST_INT(reader.ReadU8(), plUiTextHAlign::Center);
  PLUI_TEST_INT(reader.ReadU8(), plUiTextVAlign::Center);
  PLUI_TEST_INT(reader.ReadU8(), 1);
  PLUI_TEST_STRING(reader.ReadString(), "UiCore");

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::Image);
  const plUiRect imgRect = reader.ReadRect();
  PLUI_TEST_FLOAT(imgRect.x, 30.0f, 0.001f);
  PLUI_TEST_FLOAT(imgRect.width, 64.0f, 0.001f);
  PLUI_TEST_INT(reader.ReadColor().g, 250);
  PLUI_TEST_STRING(reader.ReadString(), "Icons/Logo");

  PLUI_TEST_INT(reader.ReadCommand(), plUiDrawCommand::PopClip);
  PLUI_TEST_BOOL(reader.IsAtEnd());

  // Clear and reuse keeps the same byte stream.
  const plUiArray<std::uint8_t> firstBytes(writer.GetData().begin(), writer.GetData().end());
  writer.Clear();
  PLUI_TEST_BOOL(writer.IsEmpty());
  writer.AddRect(plUiRect(10, 20, 100, 50), plUiColor8(24, 26, 31, 255), 6.0f);
  PLUI_TEST_INT(writer.GetData().size(), 26u);
  PLUI_TEST_BOOL(std::memcmp(writer.GetData().data(), firstBytes.data(), 26) == 0);

  // Data of another format version reads as empty.
  plUiArray<std::uint8_t> otherVersion = firstBytes;
  otherVersion[0] = plUiDrawListWriter::kVersion + 1;
  PLUI_TEST_BOOL(plUiDrawListReader(otherVersion).IsAtEnd());
  PLUI_TEST_BOOL(plUiDrawListReader(plUiSpan<const std::uint8_t>()).IsAtEnd());
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawListReplayMatchesBuilder)
{
  // A replayed line keeps its dash pattern, as plUiDrawBuilder::AddDashedPolyline() draws it.
  auto countReplayVertices = [](float fDashLength, float fGapLength)
  {
    plUiDrawListWriter writer;
    writer.AddLine(plUiVec2(0.0f, 10.0f), plUiVec2(100.0f, 10.0f), plUiColor8(255, 255, 255, 255), 2.0f, fDashLength, fGapLength);

    plUiDrawOutput output;
    plUiDrawBuilder builder;
    builder.Begin(output, plUiRectU32(0, 0, 200, 100));
    builder.ReplayDrawList(writer.GetData(), plUiRect(0.0f, 0.0f, 200.0f, 100.0f));
    return output.m_Vertices.size();
  };

  auto countBuilderVertices = [](float fDashLength, float fGapLength)
  {
    const plUiVec2 points[] = {plUiVec2(0.0f, 10.0f), plUiVec2(100.0f, 10.0f)};
    plUiDrawOutput output;
    plUiDrawBuilder builder;
    builder.Begin(output, plUiRectU32(0, 0, 200, 100));
    builder.PushClip(plUiRect(0.0f, 0.0f, 200.0f, 100.0f));
    builder.AddDashedPolyline(points, plUiColor8(255, 255, 255, 255), 2.0f, fDashLength, fGapLength);
    builder.PopClip();
    return output.m_Vertices.size();
  };

  PLUI_TEST_INT(countReplayVertices(0.0f, 0.0f), countBuilderVertices(0.0f, 0.0f));
  PLUI_TEST_INT(countReplayVertices(10.0f, 10.0f), countBuilderVertices(10.0f, 10.0f));
  PLUI_TEST_BOOL(countReplayVertices(10.0f, 10.0f) > countReplayVertices(0.0f, 0.0f));
}

PLUI_CREATE_SIMPLE_TEST(UiCore, PathGeometryTessellation)
{
  // Outer square with an inner square hole
  const char* szDonut = "M 0 0 L 100 0 L 100 100 L 0 100 Z M 25 25 L 75 25 L 75 75 L 25 75 Z";

  plUiPathMesh mesh;
  PLUI_TEST_RESULT(plUiPathGeometry::Tessellate(szDonut, plUiPathFillRule::EvenOdd, mesh));
  const plUiArray<plUiVec2>& triangles = mesh.m_Triangles;
  const plUiArray<plUiPathContour>& contours = mesh.m_Contours;
  const plUiVec2 vMin = mesh.m_vMin;
  const plUiVec2 vMax = mesh.m_vMax;

  PLUI_TEST_INT(contours.size(), 2);
  PLUI_TEST_BOOL(contours[0].m_bClosed && contours[1].m_bClosed);
  PLUI_TEST_VEC2(vMin, plUiVec2(0.0f, 0.0f), 0.01f);
  PLUI_TEST_VEC2(vMax, plUiVec2(100.0f, 100.0f), 0.01f);
  PLUI_TEST_BOOL(triangles.size() >= 3 && (triangles.size() % 3) == 0);

  // Total triangulated area must equal 100*100 - 50*50 = 7500
  float fTotalArea = 0.0f;
  for (std::uint32_t i = 0; i + 2 < triangles.size(); i += 3)
  {
    const plUiVec2& a = triangles[i];
    const plUiVec2& b = triangles[i + 1];
    const plUiVec2& c = triangles[i + 2];
    fTotalArea += 0.5f * plUiMath::Abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
  }
  PLUI_TEST_FLOAT(fTotalArea, 7500.0f, 1.0f);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, PathGeometryNumberAfterClose)
{
  // Z takes no numbers. A number after it used to repeat Z forever; now parsing stops there, reports the error and
  // keeps what came before.
  plUiPathMesh mesh;
  PLUI_TEST_BOOL(plUiPathGeometry::Tessellate("M 0 0 L 10 0 L 10 10 Z 5 5 L 20 20", plUiPathFillRule::EvenOdd, mesh).Failed());

  PLUI_TEST_INT(mesh.m_Contours.size(), 1);
  PLUI_TEST_INT(mesh.m_Triangles.size(), 3);
  PLUI_TEST_VEC2(mesh.m_vMax, plUiVec2(10.0f, 10.0f), 0.01f);

  PLUI_TEST_BOOL(plUiPathGeometry::Tessellate("z-1e39", plUiPathFillRule::Separate, mesh).Failed());
  PLUI_TEST_INT(mesh.m_Contours.size(), 0);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, PathGeometryReportsBadData)
{
  plUiPathMesh mesh;

  // well-formed paths succeed, including an empty one and a XAML fill-rule prefix
  PLUI_TEST_RESULT(plUiPathGeometry::Tessellate("", plUiPathFillRule::EvenOdd, mesh));
  PLUI_TEST_RESULT(plUiPathGeometry::Tessellate("F1 M 0 0 L 10 0 L 10 10 Z", plUiPathFillRule::EvenOdd, mesh));
  PLUI_TEST_INT(mesh.m_Triangles.size(), 3);
  PLUI_TEST_RESULT(plUiPathGeometry::Tessellate("M0,0 h10 v10 c 0 5 -5 5 -10 0 q -2 -2 0 -5 a 2 2 0 0 1 1 1 z", plUiPathFillRule::Separate, mesh));

  // an unknown command fails but keeps the shape before it
  PLUI_TEST_BOOL(plUiPathGeometry::Tessellate("M 0 0 L 10 0 L 10 10 Z K 4", plUiPathFillRule::EvenOdd, mesh).Failed());
  PLUI_TEST_INT(mesh.m_Triangles.size(), 3);

  // a missing number, and a number before any command
  PLUI_TEST_BOOL(plUiPathGeometry::Tessellate("M 0 0 L 10", plUiPathFillRule::EvenOdd, mesh).Failed());
  PLUI_TEST_BOOL(plUiPathGeometry::Tessellate("5 5 L 10 10", plUiPathFillRule::EvenOdd, mesh).Failed());
  PLUI_TEST_INT(mesh.m_Contours.size(), 0);
}

namespace
{
  float TessellatedArea(const char* szPath)
  {
    plUiPathMesh mesh;
    PLUI_TEST_RESULT(plUiPathGeometry::Tessellate(szPath, plUiPathFillRule::EvenOdd, mesh));
    const plUiArray<plUiVec2>& triangles = mesh.m_Triangles;

    float fArea = 0.0f;
    for (std::uint32_t i = 0; i + 2 < triangles.size(); i += 3)
    {
      const plUiVec2& a = triangles[i];
      const plUiVec2& b = triangles[i + 1];
      const plUiVec2& c = triangles[i + 2];
      fArea += 0.5f * plUiMath::Abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
    }
    return fArea;
  }

  /// The alpha (0-1) the untextured triangles of output leave at p, blended one over another.
  float DrawnCoverageAt(const plUiDrawOutput& output, const plUiVec2& p)
  {
    float fCoverage = 0.0f;
    for (std::uint32_t i = 0; i + 2 < output.m_Indices.size(); i += 3)
    {
      const plUiVertex& a = output.m_Vertices[output.m_Indices[i]];
      const plUiVertex& b = output.m_Vertices[output.m_Indices[i + 1]];
      const plUiVertex& c = output.m_Vertices[output.m_Indices[i + 2]];
      const plUiVec2 va = a.m_vPosition.GetAsVec2();
      const plUiVec2 vb = b.m_vPosition.GetAsVec2();
      const plUiVec2 vc = c.m_vPosition.GetAsVec2();

      const float fArea = (vb.x - va.x) * (vc.y - va.y) - (vb.y - va.y) * (vc.x - va.x);
      if (plUiMath::Abs(fArea) < 1e-6f)
        continue;

      const float wa = ((vb.x - p.x) * (vc.y - p.y) - (vb.y - p.y) * (vc.x - p.x)) / fArea;
      const float wb = ((vc.x - p.x) * (va.y - p.y) - (vc.y - p.y) * (va.x - p.x)) / fArea;
      const float wc = 1.0f - wa - wb;
      if (wa < -1e-4f || wb < -1e-4f || wc < -1e-4f)
        continue;

      const float fAlpha = (wa * a.m_Color.a + wb * b.m_Color.a + wc * c.m_Color.a) / 255.0f;
      fCoverage += fAlpha * (1.0f - fCoverage);
    }
    return fCoverage;
  }

  /// The area the untextured triangles of output cover, each weighted by its alpha (which is linear across it).
  float DrawnArea(const plUiDrawOutput& output)
  {
    float fArea = 0.0f;
    for (std::uint32_t i = 0; i + 2 < output.m_Indices.size(); i += 3)
    {
      const plUiVertex& a = output.m_Vertices[output.m_Indices[i]];
      const plUiVertex& b = output.m_Vertices[output.m_Indices[i + 1]];
      const plUiVertex& c = output.m_Vertices[output.m_Indices[i + 2]];
      const plUiVec2 va = a.m_vPosition.GetAsVec2();
      const plUiVec2 vb = b.m_vPosition.GetAsVec2();
      const plUiVec2 vc = c.m_vPosition.GetAsVec2();
      const float fTriangle = 0.5f * plUiMath::Abs((vb.x - va.x) * (vc.y - va.y) - (vb.y - va.y) * (vc.x - va.x));
      fArea += fTriangle * (a.m_Color.a + b.m_Color.a + c.m_Color.a) / (3.0f * 255.0f);
    }
    return fArea;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiCore, PathGeometryTessellationSeveralHoles)
{
  // The warning icon (plUiIcons::kWarning): a triangle with a bar and a dot cut out, one above the other. Both holes
  // share their rightmost x, and the second bridge used to run along the first hole's edge, so the fill broke up and
  // only a few slivers were drawn. 0.5 * 92 * 82 - 10 * 28 - 10 * 10 = 3392.
  PLUI_TEST_FLOAT(TessellatedArea("M 50 8 L 96 90 L 4 90 Z M 45 36 L 55 36 L 55 64 L 45 64 Z M 45 70 L 55 70 L 55 80 L 45 80 Z"), 3392.0f, 1.0f);

  // The same holes wound the other way round.
  PLUI_TEST_FLOAT(TessellatedArea("M 50 8 L 4 90 L 96 90 Z M 45 36 L 45 64 L 55 64 L 55 36 Z M 45 70 L 45 80 L 55 80 L 55 70 Z"), 3392.0f, 1.0f);

  // Three holes in a column and two side by side: 100 * 100 - 3 * 10 * 10 - 2 * 20 * 10 = 9300.
  PLUI_TEST_FLOAT(TessellatedArea("M 0 0 L 100 0 L 100 100 L 0 100 Z M 45 10 L 55 10 L 55 20 L 45 20 Z M 45 40 L 55 40 L 55 50 L 45 50 Z "
                                "M 45 70 L 55 70 L 55 80 L 45 80 Z M 10 30 L 30 30 L 30 40 L 10 40 Z M 70 30 L 90 30 L 90 40 L 70 40 Z"),
    9300.0f, 1.0f);

  // A bridge that would pass exactly through another hole's corner: (6,15) lies on the line from (0,0) to (10,25).
  // 100 * 100 - 10 * 5 - 10 * 3 - 4 * 10 = 9880.
  PLUI_TEST_FLOAT(TessellatedArea("M 0 0 L 100 0 L 100 100 L 0 100 Z M 42 56 L 52 56 L 52 51 L 42 51 Z M 14 64 L 24 64 L 24 61 L 14 61 Z "
                                "M 6 25 L 10 25 L 10 15 L 6 15 Z"),
    9880.0f, 1.0f);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, CurvesDashesAndArrows)
{
  // The flattened curve starts and ends on its end points and passes through the Bezier's midpoint.
  plUiArray<plUiVec2> points;
  plUiDrawBuilder::FlattenBezier(plUiVec2(0, 0), plUiVec2(50, 0), plUiVec2(50, 100), plUiVec2(100, 100), points, 10);
  PLUI_TEST_INT(points.size(), 11);
  PLUI_TEST_VEC2(points[0], plUiVec2(0, 0), 0.001f);
  PLUI_TEST_VEC2(points[10], plUiVec2(100, 100), 0.001f);
  PLUI_TEST_VEC2(points[5], plUiVec2(50, 50), 0.001f);

  // Automatic segment counts stay within 8..64.
  points.clear();
  plUiDrawBuilder::FlattenBezier(plUiVec2(0, 0), plUiVec2(1, 0), plUiVec2(2, 0), plUiVec2(3, 0), points);
  PLUI_TEST_INT(points.size(), 9);
  points.clear();
  plUiDrawBuilder::FlattenBezier(plUiVec2(0, 0), plUiVec2(1000, 0), plUiVec2(2000, 0), plUiVec2(3000, 0), points);
  PLUI_TEST_INT(points.size(), 65);

  plUiDrawOutput output;
  plUiDrawBuilder builder;
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));

  // A solid 100-unit line is one quad (6 vertices); dashed 10 on, 10 off it is five dashes.
  const plUiVec2 line[] = {plUiVec2(0, 10), plUiVec2(100, 10)};
  builder.AddDashedPolyline(std::span(line), plUiColor8(255, 255, 255, 255), 2.0f, 0.0f, 0.0f);
  PLUI_TEST_INT(output.m_Vertices.size(), 6);
  output.Clear();
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  builder.AddDashedPolyline(std::span(line), plUiColor8(255, 255, 255, 255), 2.0f, 10.0f, 10.0f);
  PLUI_TEST_INT(output.m_Vertices.size(), 5 * 6);

  // The pattern runs on around a corner: 8 + 20 units with dashes of 10 and gaps of 5 give a dash over 0-10 that bends
  // round the corner (two quads) and one over 15-25 (one quad).
  const plUiVec2 corner[] = {plUiVec2(0, 0), plUiVec2(8, 0), plUiVec2(8, 20)};
  output.Clear();
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  builder.AddDashedPolyline(std::span(corner), plUiColor8(255, 255, 255, 255), 2.0f, 10.0f, 5.0f);
  PLUI_TEST_INT(output.m_Vertices.size(), 3 * 6);

  // An arrowhead is one triangle with its tip where it was asked.
  output.Clear();
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  builder.AddArrowhead(plUiVec2(50, 50), plUiVec2(1, 0), 8.0f, plUiColor8(255, 255, 255, 255));
  PLUI_TEST_INT(output.m_Vertices.size(), 3);
  PLUI_TEST_VEC2(output.m_Vertices[0].m_vPosition.GetAsVec2(), plUiVec2(50, 50), 0.001f);
  PLUI_TEST_FLOAT(output.m_Vertices[1].m_vPosition.x, 42.0f, 0.001f);

  // A connector with an arrow ends the stroke before the tip and adds the arrowhead after it. Curves antialias even
  // without a geometry feather, and leave the builder's feather as it was.
  output.Clear();
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  builder.AddCurve(plUiVec2(0, 0), plUiVec2(100, 50), plUiColor8(255, 255, 255, 255), 1.5f, 0.0f, 0.0f, 6.0f);
  PLUI_TEST_FLOAT(builder.GetGeometryFeather(), 0.0f, 0.0f);
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(96, 50)), 1.0f, 0.01f);  // inside the arrowhead
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(101.5f, 50)), 0.0f, 0.01f); // beyond the tip's mitered edge
  bool bHasFadedEdge = false;
  for (const plUiVertex& vertex : output.m_Vertices)
    bHasFadedEdge |= vertex.m_Color.a == 0;
  PLUI_TEST_BOOL(bHasFadedEdge);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, FeatheredPathKeepsItsShape)
{
  plUiDrawOutput output;
  plUiDrawBuilder builder;
  const plUiColor8 white(255, 255, 255, 255);

  auto drawPath = [&](const char* szPath, const plUiRect& rect, float fFeather, plUiPathFillRule fillRule)
  {
    output.Clear();
    builder.Begin(output, plUiRectU32(0, 0, 256, 256));
    builder.SetGeometryFeather(fFeather);
    builder.AddPath(szPath, rect, white, fillRule);
  };

  // A 40 x 40 square covers its area whatever the feather, and either way round for both fill rules: the edge
  // straddles the outline instead of growing the shape.
  const char* szSquares[] = {"M 0 0 L 10 0 L 10 10 L 0 10 Z", "M 0 0 L 0 10 L 10 10 L 10 0 Z"};
  const plUiPathFillRule fillRules[] = {plUiPathFillRule::EvenOdd, plUiPathFillRule::Separate};
  for (const char* szSquare : szSquares)
  {
    for (plUiPathFillRule fillRule : fillRules)
    {
      drawPath(szSquare, plUiRect(20, 20, 40, 40), 0.0f, fillRule);
      const float fHardArea = DrawnArea(output);
      PLUI_TEST_FLOAT(fHardArea, 1600.0f, 0.01f);

      for (float fFeather : {0.5f, 1.0f, 2.0f})
      {
        drawPath(szSquare, plUiRect(20, 20, 40, 40), fFeather, fillRule);
        PLUI_TEST_FLOAT(DrawnArea(output), fHardArea, 1.5f);
        PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(20.0f, 40.0f)), 0.5f, 0.02f); // on the outline
        PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(20.0f + fFeather, 40.0f)), 1.0f, 0.01f);
        PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(20.0f - fFeather * 0.5f - 0.01f, 40.0f)), 0.0f, 0.0f);
      }
    }
  }

  // A ring around a dot, as small status icons draw it, with gaps of one unit: the even-odd hole between ring and dot
  // stays open and the dot keeps its size. 400 - 144 + 100 = 356.
  const char* szRingAndDot = "M 0 0 L 20 0 L 20 20 L 0 20 Z M 4 4 L 16 4 L 16 16 L 4 16 Z M 5 5 L 15 5 L 15 15 L 5 15 Z";
  drawPath(szRingAndDot, plUiRect(0, 0, 20, 20), 0.0f, plUiPathFillRule::EvenOdd);
  PLUI_TEST_FLOAT(DrawnArea(output), 356.0f, 0.01f);

  drawPath(szRingAndDot, plUiRect(0, 0, 20, 20), 1.0f, plUiPathFillRule::EvenOdd);
  PLUI_TEST_FLOAT(DrawnArea(output), 356.0f, 1.5f);
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(4.5f, 10.0f)), 0.0f, 0.01f);  // the middle of the gap
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(4.0f, 10.0f)), 0.5f, 0.02f);  // the hole's edge
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(2.0f, 10.0f)), 1.0f, 0.01f);  // the ring
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(10.0f, 10.0f)), 1.0f, 0.01f); // the dot

  // A translucent fill is not blended twice along its edge: nothing is drawn over more than once.
  output.Clear();
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  builder.SetGeometryFeather(1.0f);
  builder.AddPath(szRingAndDot, plUiRect(0, 0, 20, 20), plUiColor8(255, 255, 255, 128));
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(8.0f, 10.5f)), 128.0f / 255.0f, 0.01f); // off the dot's diagonals
  PLUI_TEST_FLOAT(DrawnCoverageAt(output, plUiVec2(15.0f, 10.0f)), 64.0f / 255.0f, 0.02f);

  // Repeated feathered AddPath calls on a reused builder allocate nothing once warmed up (including >64-vertex curved paths).
  const char* szCurvedRing = "M 50 4 A 46 46 0 1 0 50 96 A 46 46 0 1 0 50 4 Z M 50 24 A 26 26 0 1 1 50 76 A 26 26 0 1 1 50 24 Z";
  drawPath(szCurvedRing, plUiRect(0, 0, 64, 64), 1.0f, plUiPathFillRule::EvenOdd);
  const std::uint32_t uiExpectedVerts = output.m_Vertices.size();
  const std::uint32_t uiExpectedIndices = output.m_Indices.size();
  PLUI_TEST_BOOL(uiExpectedVerts > 64);

  const std::uint64_t uiAllocsBefore = plUiProfiler::GetAllocationCount();
  for (int i = 0; i < 8; ++i)
  {
    drawPath(szCurvedRing, plUiRect(static_cast<float>(i), 0, 64, 64), 1.0f, plUiPathFillRule::EvenOdd);
    PLUI_TEST_INT(output.m_Vertices.size(), uiExpectedVerts);
    PLUI_TEST_INT(output.m_Indices.size(), uiExpectedIndices);
  }
  PLUI_TEST_INT(plUiProfiler::GetAllocationCount() - uiAllocsBefore, 0);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, TouchMathAndVertexPrecision)
{
  // Deadzone + full deflection + y-up conversion
  PLUI_TEST_VEC2(plUiTouchMath::ComputeStickValue(plUiVec2(5.0f, 0.0f), 100.0f, 0.2f), plUiVec2::MakeZero(), 0.001f);
  PLUI_TEST_VEC2(plUiTouchMath::ComputeStickValue(plUiVec2(0.0f, -100.0f), 100.0f, 0.2f), plUiVec2(0.0f, 1.0f), 0.001f);

  const plUiVec2 vClamped = plUiTouchMath::ClampToRadius(plUiVec2(200.0f, 0.0f), 80.0f);
  PLUI_TEST_VEC2(vClamped, plUiVec2(80.0f, 0.0f), 0.001f);

  const plUiVec2 vCenter = plUiTouchMath::ComputeStickCenter(plUiRect(0, 0, 200, 200), plUiVec2(10, 10), true, 40.0f);
  PLUI_TEST_VEC2(vCenter, plUiVec2(40.0f, 40.0f), 0.001f);

  // Vertex colors store sRGB plUiColor8 directly so adjacent dark theme shades never collapse
  plUiVertex v0, v1, v2;
  v0.m_Color = plUiColor8(plUiColor(plUiColor8(24, 26, 31, 255)));
  v1.m_Color = plUiColor8(plUiColor(plUiColor8(26, 28, 33, 255)));
  v2.m_Color = plUiColor8(plUiColor(plUiColor8(28, 30, 35, 255)));
  PLUI_TEST_INT(v0.m_Color.r, 24);
  PLUI_TEST_INT(v1.m_Color.r, 26);
  PLUI_TEST_INT(v2.m_Color.r, 28);
  PLUI_TEST_BOOL(v0.m_Color != v1.m_Color && v1.m_Color != v2.m_Color);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawListNonNullTerminatedText)
{
  plUiFontData font;
  font.SetDescriptor(MakeTestFontDescriptor());

  // Regression test: a non-null-terminated plUiStringView followed immediately in memory by UTF-8
  // continuation bytes (0x80..0xBF) must not be read past the view's end while decoding.
  const char rawBuf[] = {'A', 'B', 'C', static_cast<char>(0x80), static_cast<char>(0xBF), 'X', 'Y', '\0'};
  const plUiStringView sView(rawBuf, 3);

  plUiArray<plUiTextLine> lines;
  plUiTextLayoutOptions options;
  options.m_fFontSize = 16.0f;
  plUiTextLayout::Layout(font, sView, options, lines);

  PLUI_TEST_INT(lines.size(), 1);
  PLUI_TEST_INT(lines[0].m_Glyphs.size(), 3);
  PLUI_TEST_INT(lines[0].m_Glyphs[0].m_uiCodepoint, 'A');
  PLUI_TEST_INT(lines[0].m_Glyphs[2].m_uiCodepoint, 'C');

  // Same scenario through plUiDrawListWriter::AddText -> ReplayDrawList, where the serialized string
  // bytes sit directly against uninitialized buffer tail memory.
  plUiDrawListWriter writer;
  writer.AddText(plUiRect(0.0f, 0.0f, 200.0f, 24.0f), "48 kHz", plUiColor8(255, 255, 255, 255), 14.0f);
  plUiArray<std::uint8_t> buf(writer.GetData().begin(), writer.GetData().end());
  const std::uint32_t uiOrigSize = buf.size();
  buf.reserve(uiOrigSize + 4);
  buf.data()[uiOrigSize] = 0x80;
  buf.data()[uiOrigSize + 1] = 0xBF;
  buf.data()[uiOrigSize + 2] = 'Z';

  plUiDrawOutput output;
  plUiDrawBuilder builder;
  builder.Begin(output, plUiRectU32(0, 0, 256, 64));
  builder.ReplayDrawList(buf, plUiRect(0.0f, 0.0f, 256.0f, 64.0f), &font, 1);

  // "48 kHz" has 5 non-space glyphs -> 5 quads -> 20 vertices.
  PLUI_TEST_INT(output.m_Vertices.size(), 20);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawBuilderDotGrid)
{
  plUiDrawOutput output;
  plUiDrawBuilder builder;
  const plUiColor8 dotColor(40, 40, 44, 255);

  // Degenerate inputs emit nothing.
  builder.Begin(output, plUiRectU32(0, 0, 400, 300), 2.0f, plUiVec2(10.0f, 20.0f));
  builder.AddDotGrid(plUiRect(0.0f, 0.0f, 0.0f, 100.0f), plUiVec2::MakeZero(), 24.0f, 1.0f, dotColor);
  builder.AddDotGrid(plUiRect(0.0f, 0.0f, 100.0f, 100.0f), plUiVec2::MakeZero(), 0.0f, 1.0f, dotColor);
  builder.AddDotGrid(plUiRect(0.0f, 0.0f, 100.0f, 100.0f), plUiVec2::MakeZero(), 24.0f, 0.0f, dotColor);
  builder.AddDotGrid(plUiRect(0.0f, 0.0f, 100.0f, 100.0f), plUiVec2::MakeZero(), 24.0f, 1.0f, plUiColor8(40, 40, 44, 0));
  PLUI_TEST_INT(output.m_Vertices.size(), 0);
  PLUI_TEST_INT(output.m_Indices.size(), 0);
  PLUI_TEST_INT(output.m_Batches.size(), 0);

  // One dot grid emits a single untextured SDF mode 4 quad whose origin is wrapped near rect's top-left and scaled.
  builder.AddDotGrid(plUiRect(50.0f, 60.0f, 120.0f, 80.0f), plUiVec2(-1000.0f, 1000.0f), 20.0f, 1.5f, dotColor);
  PLUI_TEST_INT(output.m_Vertices.size(), 4);
  PLUI_TEST_INT(output.m_Indices.size(), 6);
  PLUI_TEST_INT(output.m_Batches.size(), 1);
  PLUI_TEST_BOOL(!output.m_Batches[0].m_bSdfText);
  PLUI_TEST_INT(output.m_Batches[0].m_uiTextureId, 0);

  // Logical origin wrapped near (50, 60) with pitch 20: (-1000 + floor(1050/20)*20) = 40, (1000 + floor(-940/20)*20) = 60.
  // Physical = logical * 2 + (10, 20) -> (90, 140), pitch = 40, radius = 3.
  for (std::uint32_t i = 0; i < 4; ++i)
  {
    const plUiVertex& v = output.m_Vertices[i];
    PLUI_TEST_FLOAT(v.m_vSdfCoord.z, 4.0f, 0.0001f);
    PLUI_TEST_FLOAT(v.m_vSdfParams.x, 90.0f, 0.001f);
    PLUI_TEST_FLOAT(v.m_vSdfParams.y, 140.0f, 0.001f);
    PLUI_TEST_FLOAT(v.m_vSdfParams.z, 40.0f, 0.001f);
    PLUI_TEST_FLOAT(v.m_vSdfParams.w, 3.0f, 0.001f);
    PLUI_TEST_BOOL(v.m_Color == dotColor);
  }
}

PLUI_CREATE_SIMPLE_TEST(UiCore, PathCacheHandlesSetCollisions)
{
  // Find 4 distinct paths that all hash to set 0 (same low 6 bits): a direct-mapped 64-slot cache would evict on every
  // draw, whereas the 4-way set-associative cache keeps all 4 resident without re-tessellating.
  plUiArray<plUiString> collidingPaths;
  for (std::uint32_t i = 1; collidingPaths.size() < 4 && i < 10000; ++i)
  {
    const plUiString s = plUiString8::Format("M 0 0 L 10 0 L {} 10 Z", i);
    const std::uint64_t uiHash = plUiHash::XxHash64(s, static_cast<std::uint64_t>(plUiPathFillRule::EvenOdd) + 1);
    if ((uiHash & 63u) == 0)
      collidingPaths.push_back(s);
  }
  PLUI_TEST_INT(collidingPaths.size(), 4);

  plUiDrawOutput output;
  plUiDrawBuilder builder;
  const plUiColor8 white(255, 255, 255, 255);

  // Warm up cache and output buffers.
  builder.Begin(output, plUiRectU32(0, 0, 256, 256));
  for (const plUiString& sPath : collidingPaths)
    builder.AddPath(sPath, plUiRect(0, 0, 20, 20), white);
  PLUI_TEST_INT(output.m_Vertices.size(), 12);

  // Repeated passes over all 4 same-set paths must hit the cache and allocate nothing.
  const std::uint64_t uiAllocsBefore = plUiProfiler::GetAllocationCount();
  for (int iPass = 0; iPass < 4; ++iPass)
  {
    builder.Begin(output, plUiRectU32(0, 0, 256, 256));
    for (const plUiString& sPath : collidingPaths)
      builder.AddPath(sPath, plUiRect(0, 0, 20, 20), white);
    PLUI_TEST_INT(output.m_Vertices.size(), 12);
  }
  PLUI_TEST_INT(plUiProfiler::GetAllocationCount() - uiAllocsBefore, 0);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawBuilderBeginResetsPerFrameState)
{
  plUiDrawOutput output;
  plUiDrawBuilder builder;

  builder.Begin(output, plUiRectU32(0, 0, 200, 100), 2.0f, plUiVec2(10.0f, 20.0f), plUiVec2(4.0f, 6.0f));
  builder.SetGeometryFeather(1.5f);
  builder.PushClip(plUiRect(5.0f, 5.0f, 30.0f, 20.0f));
  builder.AddRect(plUiRect(0.0f, 0.0f, 50.0f, 50.0f), plUiColor8(255, 255, 255, 255));
  PLUI_TEST_FLOAT(builder.GetGeometryFeather(), 1.5f, 0.0f);
  PLUI_TEST_BOOL(!output.m_Vertices.empty());

  // Reusing the same builder for a new frame must reset feather, clip stack, transform and output.
  builder.Begin(output, plUiRectU32(0, 0, 320, 240));
  PLUI_TEST_FLOAT(builder.GetGeometryFeather(), 0.0f, 0.0f);
  PLUI_TEST_BOOL(builder.GetCurrentClipPixels() == plUiRectU32(0, 0, 320, 240));
  const plUiRect clipLogical = builder.GetCurrentClip();
  PLUI_TEST_FLOAT(clipLogical.x, 0.0f, 0.001f);
  PLUI_TEST_FLOAT(clipLogical.y, 0.0f, 0.001f);
  PLUI_TEST_FLOAT(clipLogical.width, 320.0f, 0.001f);
  PLUI_TEST_FLOAT(clipLogical.height, 240.0f, 0.001f);
  PLUI_TEST_INT(output.m_Vertices.size(), 0);
  PLUI_TEST_INT(output.m_Indices.size(), 0);
  PLUI_TEST_INT(output.m_Batches.size(), 0);
}

PLUI_CREATE_SIMPLE_TEST(UiCore, DrawBuilderNeverExtendsMovedBatch)
{
  // Code that reorders batches, such as plUiContext moving popups to the end, can leave a batch last whose indices lie
  // earlier in the buffer. Drawing after that must start a new batch instead of growing that one over other indices.
  plUiDrawOutput output;
  plUiDrawBuilder builder;
  builder.Begin(output, plUiRectU32(0, 0, 400, 300));
  builder.AddRect(plUiRect(10, 10, 50, 50), plUiColor8(255, 0, 0, 255));
  builder.PushClip(plUiRect(0, 0, 100, 100));
  builder.AddRect(plUiRect(20, 20, 50, 50), plUiColor8(0, 255, 0, 255));
  builder.PopClip();
  PLUI_TEST_INT(output.m_Batches.size(), 2);

  std::swap(output.m_Batches[0], output.m_Batches[1]);
  builder.AddRect(plUiRect(30, 30, 50, 50), plUiColor8(0, 0, 255, 255));
  PLUI_TEST_INT(output.m_Batches.size(), 3);
  PLUI_TEST_INT(output.m_Batches[1].m_uiFirstIndex, 0);
  PLUI_TEST_INT(output.m_Batches[1].m_uiIndexCount, 6);
  PLUI_TEST_INT(output.m_Batches[2].m_uiFirstIndex, 12);
  PLUI_TEST_INT(output.m_Batches[2].m_uiIndexCount, 6);

  // A batch that does end at the buffer's end is still extended.
  builder.AddRect(plUiRect(40, 40, 50, 50), plUiColor8(0, 0, 255, 255));
  PLUI_TEST_INT(output.m_Batches.size(), 3);
  PLUI_TEST_INT(output.m_Batches[2].m_uiIndexCount, 12);
}
