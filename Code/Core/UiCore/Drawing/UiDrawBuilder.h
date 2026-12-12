// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiVec.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Drawing/UiDrawList.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/Geometry/UiPathGeometry.h>
#include <UiCore/Text/UiTextLayout.h>
#include <UiCore/UiCoreDLL.h>

/// \brief How plUiDrawBuilder::AddText() draws its text. Every field has a default, so a caller sets only what it needs.
struct plUiTextStyle
{
  float m_fFontSize = 16.0f; ///< px
  plUiColor8 m_Color = plUiColor8(255, 255, 255, 255);
  plUiTextHAlign m_HAlign = plUiTextHAlign::Left;
  plUiTextVAlign m_VAlign = plUiTextVAlign::Top;
  bool m_bWrap = false;           ///< break lines at the rect's width
  float m_fOutlineWidthPx = 0.0f; ///< an outline around every glyph; 0 = none
  plUiColor8 m_OutlineColor = plUiColor8(0, 0, 0, 0);
  plUiVec2 m_vShadowOffset = plUiVec2::MakeZero(); ///< a drop shadow behind the text, drawn while m_ShadowColor is not transparent
  float m_fShadowSoftnessPx = 0.0f;
  plUiColor8 m_ShadowColor = plUiColor8(0, 0, 0, 0);
};

/// \brief Engine-agnostic builder that emits plUiVertex / plUiDrawBatch payloads into a plUiDrawOutput.
///
/// The SDF rounded-box, border, shadow, vector-path, SDF-text and draw-list conventions it writes are the ones every
/// backend's shape and text shaders read, and it has no renderer dependencies.
class PLUI_CORE_API plUiDrawBuilder
{
public:
  plUiDrawBuilder();
  ~plUiDrawBuilder();

  /// Resets the output and initializes the base clip rect and scale (logical units -> viewport pixels).
  void Begin(plUiDrawOutput& ref_output, const plUiRectU32& baseClip, float fScale = 1.0f, const plUiVec2& vOrigin = plUiVec2::MakeZero(), const plUiVec2& vScissorOrigin = plUiVec2::MakeZero());

  /// Clips the following draws to logicalRect (logical units, like every draw) within the current clip, until the
  /// matching PopClip().
  void PushClip(const plUiRect& logicalRect);
  void PopClip();

  /// The current clip rect in logical units (the inverse of the mapping PushClip applies).
  plUiRect GetCurrentClip() const;

  /// The current clip rect in viewport pixels, as the draw batches' scissor rects hold it.
  plUiRectU32 GetCurrentClipPixels() const;

  /// Pushes the base clip rect from Begin(), so the following draws ignore every enclosing PushClip() until the
  /// matching PopClip(). Overlays such as popups use it to draw outside the region that requested them.
  void PushBaseClip()
  {
    if (!m_ClipStack.empty())
      m_ClipStack.push_back(m_ClipStack[0]);
  }

  /// The output Begin() bound, or nullptr before Begin().
  plUiDrawOutput* GetOutput() { return m_pOutput; }
  const plUiDrawOutput* GetOutput() const { return m_pOutput; }

  /// Width in viewport px of the antialiased edge AddPolyline, AddPath and AddArrowhead draw. 0 (the default) emits hard
  /// edges, except for AddBezier and AddCurve, which antialias over kDefaultCurveFeatherPx then. With a feather, polylines
  /// also get mitered joins. The edge straddles the true outline (half covered on it, fading out over half the feather
  /// outside and reaching full colour half the feather inside), so shapes keep their size and stroke weight and holes
  /// stay open.
  void SetGeometryFeather(float fFeatherPx) { m_fGeometryFeather = plUiMath::Max(fFeatherPx, 0.0f); }
  float GetGeometryFeather() const { return m_fGeometryFeather; }

  /// Solid or SDF rounded rectangle (fRadius == 0 emits a plain quad; > 0 uses SDF mode 1).
  void AddRect(const plUiRect& rect, const plUiColor8& color, const plUiVec4& vCornerRadii = plUiVec4::MakeZero());
  void AddRect(const plUiRect& rect, const plUiColor8& color, float fCornerRadius);

  /// SDF rounded rectangle border (SDF mode 2).
  void AddRectOutline(const plUiRect& rect, const plUiColor8& borderColor, float fBorderWidth, const plUiVec4& vCornerRadii = plUiVec4::MakeZero());
  void AddRectOutline(const plUiRect& rect, const plUiColor8& borderColor, float fBorderWidth, float fCornerRadius);

  /// Soft quadratic drop shadow (SDF mode 3).
  void AddShadow(const plUiRect& rect, const plUiColor8& shadowColor, float fSoftness, const plUiVec2& vOffset = plUiVec2::MakeZero(), const plUiVec4& vCornerRadii = plUiVec4::MakeZero());

  /// Procedural dot grid rendered as a single quad in the pixel shader (SDF mode 4). Dots sit on the lattice
  /// vOrigin + (i, j) * fPitch with radius fDotRadius (all in logical units), clipped to rect.
  void AddDotGrid(const plUiRect& rect, const plUiVec2& vOrigin, float fPitch, float fDotRadius, const plUiColor8& color);

  /// Horizontal or vertical two-stop gradient rectangle.
  void AddHorizontalGradient(const plUiRect& rect, const plUiColor8& left, const plUiColor8& right, const plUiVec4& vCornerRadii = plUiVec4::MakeZero());
  void AddVerticalGradient(const plUiRect& rect, const plUiColor8& top, const plUiColor8& bottom, const plUiVec4& vCornerRadii = plUiVec4::MakeZero());

  /// Textured rectangle (optionally rounded via SDF mode 1).
  void AddTexturedRect(const plUiRect& rect, plUiTextureId uiTextureId, const plUiColor8& tint = plUiColor8(255, 255, 255, 255), const plUiVec2& vUvMin = plUiVec2::MakeZero(), const plUiVec2& vUvMax = plUiVec2(1.0f, 1.0f), const plUiVec4& vCornerRadii = plUiVec4::MakeZero());

  /// Untextured filled triangles (consecutive triples of logical-space points).
  void AddTriangles(plUiSpan<const plUiVec2> points, const plUiColor8& color);

  /// Stroked polyline built as mitered/beveled line segments.
  void AddPolyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth);

  /// A polyline drawn in dashes of fDashLength with gaps of fGapLength (logical units), measured along the line so the
  /// pattern runs on across its corners. A dash length of 0 draws the line solid.
  void AddDashedPolyline(plUiSpan<const plUiVec2> points, const plUiColor8& color, float fWidth, float fDashLength, float fGapLength);

  /// Appends the points of the cubic Bezier from vStart to vEnd with control points vControl1 and vControl2 to
  /// out_points, both ends included. uiSegments 0 picks a count from the curve's length (8 to 64 segments).
  static void FlattenBezier(const plUiVec2& vStart, const plUiVec2& vControl1, const plUiVec2& vControl2, const plUiVec2& vEnd, plUiArray<plUiVec2>& out_points,
    std::uint32_t uiSegments = 0);

  /// The feather AddBezier and AddCurve use while SetGeometryFeather() is 0, so curves are smooth by default.
  static constexpr float kDefaultCurveFeatherPx = 1.0f;

  /// Strokes a cubic Bezier, solid or (with fDashLength > 0) dashed. It is always antialiased: with the geometry
  /// feather, or kDefaultCurveFeatherPx while that is 0.
  void AddBezier(const plUiVec2& vStart, const plUiVec2& vControl1, const plUiVec2& vControl2, const plUiVec2& vEnd, const plUiColor8& color, float fWidth,
    float fDashLength = 0.0f, float fGapLength = 0.0f);

  /// A connector from vStart to vEnd that leaves and arrives horizontally, as edges in node graphs do: a cubic Bezier
  /// whose control points sit half the horizontal distance (at least 24 units) beside each end. With fArrowSize > 0
  /// the curve stops short of vEnd and an arrowhead of that length points into it. Antialiased like AddBezier.
  void AddCurve(const plUiVec2& vStart, const plUiVec2& vEnd, const plUiColor8& color, float fWidth, float fDashLength = 0.0f, float fGapLength = 0.0f,
    float fArrowSize = 0.0f);

  /// A filled triangular arrowhead with its tip at vTip, pointing along vDirection, fLength long and as wide.
  void AddArrowhead(const plUiVec2& vTip, const plUiVec2& vDirection, float fLength, const plUiColor8& color);

  /// Tessellates and draws an SVG/XAML path mapped into rect.
  void AddPath(plUiStringView sPathData, const plUiRect& rect, const plUiColor8& fillColor, plUiPathFillRule fillRule = plUiPathFillRule::EvenOdd, plUiPathStretch stretch = plUiPathStretch::Uniform);

  /// Lays out sText in rect and emits SDF glyph quads (plus the style's optional outline and drop shadow) using the
  /// font's atlas, uploaded as uiAtlasTextureId.
  ///
  /// Lines and glyphs entirely outside the current clip rect are skipped. Without wrapping, lines outside the clip are
  /// not even laid out, so drawing a text of 100k lines costs about as much as drawing the lines that are visible.
  void AddText(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiRect& rect, plUiStringView sText, const plUiTextStyle& style = {});

  /// Draws sText as one line (it ends at the first '\n') without laying it out first: the pen starts at vTopLeft.x and
  /// the line's top is vTopLeft.y. Glyphs outside the current clip rect are skipped. Returns the pen x after the run.
  ///
  /// Runs of different colours chain: pass the returned x as the next run's start and the same ref_pPrevCodepoint,
  /// which carries the last code point across runs for kerning. The result matches plUiTextLayout::MeasureRun().
  float AddTextRun(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiVec2& vTopLeft, plUiStringView sText, float fFontSize, const plUiColor8& color,
    float fLetterSpacing = 0.0f, std::uint32_t* ref_pPrevCodepoint = nullptr);

  /// Draws one line produced by plUiTextLayout::Layout() at the same font size, with its top-left at vTopLeft.
  void AddTextLine(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiVec2& vTopLeft, const plUiTextLine& line, float fFontSize, const plUiColor8& color);

  /// Replays a plUiDrawListWriter drawing (plUiDrawListWriter::GetData()) relative to originRect and clipped to it.
  /// Text commands draw with pFont, or pMonoFont when they ask for monospace and it is set; without a font they are
  /// skipped.
  void ReplayDrawList(plUiSpan<const std::uint8_t> data, const plUiRect& originRect,
    const plUiFontData* pFont = nullptr, plUiTextureId uiAtlasTextureId = plUiInvalidTextureId,
    const plUiFontData* pMonoFont = nullptr, plUiTextureId uiMonoAtlasTextureId = plUiInvalidTextureId);

private:
  bool BeginBatch(plUiTextureId uiTextureId, bool bSdfText);
  void EmitQuad(const plUiRect& rect, const plUiVec2& vUvMin, const plUiVec2& vUvMax, const plUiColor8 cornerColors[4], plUiTextureId uiTextureId, bool bSdfText, plUiVertex proto);
  plUiVec4 ClampRadii(const plUiVec4& vRadii, const plUiRect& rect) const;

  /// Emits the quad of one glyph with its pen at fPenX on fBaseline, unless it lies entirely outside clip.
  void EmitGlyph(const plUiFontData& font, plUiTextureId uiAtlasTextureId, const plUiFontGlyph& glyph, float fPenX, float fBaseline, float fScale,
    const plUiRect& clip, const plUiColor8 colors[4], const plUiVertex& proto);

  /// Emits a mitered strip along points: a solid core of fHalfCore on each side of the line and a ramp to transparent
  /// over fFeather beyond it (all in logical units).
  void EmitFeatheredStrip(plUiSpan<const plUiVec2> points, bool bClosed, float fHalfCore, float fFeather, const plUiColor8& color);

  /// Fills triangles (logical units) whose vertices all lie on the given contours with an antialiased edge of the
  /// geometry feather: the fill is inset by half the feather, and a rim along every contour ramps from full colour
  /// there to clear half the feather outside the outline. Contours marked as holes are filled on their outside.
  void EmitFeatheredFill(plUiSpan<const plUiVec2> triangles, plUiSpan<const plUiVec2> contourPoints, plUiSpan<const plUiPathContour> contours,
    const plUiColor8& color);

  struct InsetTableEntry
  {
    std::uint64_t m_uiKey = 0;
    plUiVec2 m_vOffset = plUiVec2::MakeZero();
    std::uint32_t m_uiStamp = 0;
  };

  plUiDrawOutput* m_pOutput = nullptr;
  plUiSmallArray<plUiRectU32, 8> m_ClipStack;
  float m_fScale = 1.0f;
  float m_fGeometryFeather = 0.0f;
  plUiVec2 m_vOrigin = plUiVec2::MakeZero();
  plUiVec2 m_vScissorOrigin = plUiVec2::MakeZero();

  // Scratch buffers reused across calls, so drawing curves, feathered paths and text does not allocate once they have grown.
  plUiArray<plUiVec2> m_ScratchBezier;
  plUiArray<plUiVec2> m_ScratchStripPoints;
  plUiArray<plUiTextLine> m_ScratchLines;
  plUiArray<plUiTextLine> m_ScratchSingleLine;
  plUiArray<plUiVec2> m_ScratchPathTris;
  plUiArray<plUiVec2> m_ScratchPathContourPoints;
  plUiArray<plUiPathContour> m_ScratchPathContours;
  plUiArray<plUiVec2> m_ScratchRimPoints;
  plUiArray<plUiVec2> m_ScratchRimInsets;
  plUiArray<std::uint32_t> m_ScratchRimStarts;
  plUiArray<std::uint32_t> m_ScratchSourceToRim;
  plUiArray<plUiVec2> m_ScratchInsetTris;
  plUiArray<InsetTableEntry> m_ScratchInsetTable;
  std::uint32_t m_uiInsetTableStamp = 0;
};
