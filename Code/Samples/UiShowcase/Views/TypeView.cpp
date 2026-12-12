// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>

// Type: a display specimen sized by a slider, a ladder of sizes from one atlas, the five font faces,
// SDF outline and drop shadow effects, and wrapped paragraph alignment.

namespace
{
  constexpr float kRightColumnWidth = 400.0f;
  constexpr float kFaceRowHeight = 42.0f;
  constexpr float kSectionGap = 26.0f;

  struct FaceRow
  {
    plUiFontSlot m_Slot;
    const char* m_szSample;
    const char* m_szRole;
  };

  constexpr FaceRow kFaces[5] = {
    {plUiFontSlot::Light, "Segoe UI Light", "large text"},
    {plUiFontSlot::Body, "Segoe UI", "body"},
    {plUiFontSlot::SemiBold, "Segoe UI Semibold", "controls"},
    {plUiFontSlot::Display, "SEGOE UI BLACK ITALIC", "headings"},
    {plUiFontSlot::Mono, "Consolas 0123456789", "figures"},
  };

  constexpr float kLadderSizes[8] = {9.0f, 11.0f, 13.0f, 16.0f, 20.0f, 26.0f, 34.0f, 44.0f};
} // namespace

void TypeView::Draw(const plUiRect& area)
{
  const float x = ShowcaseLayout::kPageMargin;
  const float fRightX = area.x + area.width - ShowcaseLayout::kPageMargin - kRightColumnWidth;

  // Left: the specimen is clipped so large sizes never run into the right column.
  DrawDisplaySpecimen(plUiRect(x - 8.0f, area.y, fRightX - x - 32.0f, area.height), x, area.y + 36.0f);
  DrawSizeLadder(x, area.y + 286.0f, fRightX - x - 56.0f);

  // Right: one column stacked top to bottom.
  plUiLayout::VStack column(plUiRect(fRightX, area.y + 40.0f, kRightColumnWidth, area.height - 40.0f), 0.0f);
  m_Ui.Slider(WidgetDisplaySize, column.Take(44.0f), "Display size", m_fDisplaySize, 28.0f, 116.0f, "px");
  column.Space(28.0f);

  DrawFaceList(column);
  column.Space(kSectionGap);

  DrawOutlineAndShadow(column.Take(92.0f));
  column.Space(kSectionGap);

  DrawParagraphAlignment(column);
}

void TypeView::DrawDisplaySpecimen(const plUiRect& clip, float fX, float fTop)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fSize = m_fDisplaySize;

  // Display type is nudged left by its side bearing, and the two lines overlap slightly for a tight leading.
  b.PushClip(clip);
  m_Ui.Label(plUiFontSlot::Display, plUiRect(fX - fSize * 0.04f, fTop, 900.0f, fSize), "SHARP AT", fSize, T.m_Text);
  m_Ui.Label(plUiFontSlot::Display, plUiRect(fX - fSize * 0.04f, fTop + fSize * 0.96f, 900.0f, fSize), "ANY SIZE", fSize, T.m_AccentInk);
  b.PopClip();
}

void TypeView::DrawSizeLadder(float fX, float fTop, float fWidth)
{
  const plUiTheme& T = m_Ui.GetTheme();

  float y = fTop;
  m_Ui.HLine(fX, y - 10.0f, fWidth, T.m_Line);
  for (float fStep : kLadderSizes)
  {
    const float fRowH = plUiMath::Round(fStep * 1.42f + 6.0f);
    const bool bLarge = fStep >= 26.0f;

    char szStep[16];
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fX, y, 26.0f, fRowH), plUiString8::FormatTo(szStep, "{:.0f}", fStep), 11.0f, T.m_TextFaint, plUiTextHAlign::Right);
    m_Ui.Label(bLarge ? plUiFontSlot::Light : plUiFontSlot::Body, plUiRect(fX + 46.0f, y, 620.0f, fRowH),
      "One atlas, every size.", fStep, bLarge ? T.m_Text : T.m_TextDim);
    y += fRowH;
  }
}

void TypeView::DrawFaceList(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fWidth = ref_column.m_Bounds.width;

  // Sample on the left in its own face, role right-aligned, hairlines between rows.
  for (const FaceRow& face : kFaces)
  {
    const plUiRect row = ref_column.Take(kFaceRowHeight);
    m_Ui.HLine(row.x, row.y, fWidth, T.m_Line);
    m_Ui.Label(face.m_Slot, plUiRect(row.x, row.y, 320.0f, row.height), face.m_szSample, 21.0f, T.m_Text);
    m_Ui.Label(plUiFontSlot::Body, row, face.m_szRole, 12.0f, T.m_TextFaint, plUiTextHAlign::Right);
  }
  m_Ui.HLine(ref_column.m_Bounds.x, ref_column.m_fCursorY, fWidth, T.m_Line);
}

void TypeView::DrawOutlineAndShadow(const plUiRect& well)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  // Both effects come from the same SDF glyphs: the outline widens the distance threshold, the shadow
  // samples the field again with an offset and a soft edge.
  const plUiColor8 shadowColor = T.m_bLight ? plUiColor8(17, 17, 18, 90) : plUiColor8(0, 0, 0, 230);

  b.AddRect(well, T.m_Surface, plUiTheme::Slant(14.0f));
  b.AddText(m_Showcase.m_Display.m_Font, m_Showcase.m_Display.m_uiTextureId, plUiRect(well.x, well.y, 200.0f, well.height), "OUTLINE",
    {.m_fFontSize = 36.0f, .m_Color = T.m_Surface, .m_HAlign = plUiTextHAlign::Center, .m_VAlign = plUiTextVAlign::Center, .m_fOutlineWidthPx = 1.6f, .m_OutlineColor = T.m_AccentInk});
  b.AddText(m_Showcase.m_Display.m_Font, m_Showcase.m_Display.m_uiTextureId, plUiRect(well.x + 196.0f, well.y, 200.0f, well.height), "SHADOW",
    {.m_fFontSize = 36.0f,
      .m_Color = T.m_Text,
      .m_HAlign = plUiTextHAlign::Center,
      .m_VAlign = plUiTextVAlign::Center,
      .m_vShadowOffset = plUiVec2(0.0f, 5.0f),
      .m_fShadowSoftnessPx = 5.0f,
      .m_ShadowColor = shadowColor});
}

void TypeView::DrawParagraphAlignment(plUiLayout::VStack& ref_column)
{
  static constexpr plUiStringView kAlignNames[3] = {"Left", "Centre", "Right"};
  static const plUiTextHAlign kAligns[3] = {plUiTextHAlign::Left, plUiTextHAlign::Center, plUiTextHAlign::Right};

  const plUiTheme& T = m_Ui.GetTheme();

  const plUiRect row = ref_column.Take(26.0f);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(row.x, row.y, 200.0f, row.height), "Paragraph alignment", 13.0f, T.m_TextDim);
  m_Ui.Segmented(m_Ui.GetId("type.align"), plUiRect(row.x + row.width - 192.0f, row.y, 192.0f, row.height), kAlignNames, m_uiParagraphAlign);
  ref_column.Space(14.0f);

  m_Ui.Label(plUiFontSlot::Body, ref_column.Take(80.0f),
    "Text wraps to the box it is given and aligns to either edge or the centre. Layout runs once on the CPU, "
    "so the GPU only ever sees quads.",
    14.0f, T.m_Text, kAligns[plUiMath::Min(m_uiParagraphAlign, 2u)], plUiTextVAlign::Top, true);

  DrawColouredRuns(ref_column);
}

void TypeView::DrawColouredRuns(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();

  // A status line in several colours without laying it out first: each run starts where the last one ended, and the
  // previous code point carries over so the pair across a colour change still kerns.
  struct Run
  {
    const char* m_szText;
    plUiColor8 m_Color;
  };
  const Run runs[] = {
    {"Import ", T.m_Text},
    {"finished", T.m_Success},
    {" with ", T.m_TextDim},
    {"3 warnings", T.m_Warning},
    {" and ", T.m_TextDim},
    {"2 errors", T.m_Error},
    {" in 02:07.", T.m_TextDim},
  };

  m_Ui.HLine(ref_column.m_Bounds.x, ref_column.m_fCursorY, ref_column.m_Bounds.width, T.m_Line);
  ref_column.Space(12.0f);
  const plUiRect line = ref_column.Take(22.0f);
  float fPen = line.x;
  std::uint32_t uiPrevCodepoint = 0;
  for (const Run& run : runs)
    fPen = b.AddTextRun(m_Showcase.m_Body.m_Font, m_Showcase.m_Body.m_uiTextureId, plUiVec2(fPen, line.y), run.m_szText, 15.0f, run.m_Color, 0.0f, &uiPrevCodepoint);

  m_Ui.Label(plUiFontSlot::Body, ref_column.Take(18.0f), "Seven text runs, one per colour, chained by their pen position.", 12.0f, T.m_TextFaint);
}
