// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiLayout.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Type: a display specimen sized by a slider, a ladder of sizes from one atlas, the five font faces,
/// SDF outline and drop shadow effects, and wrapped paragraph alignment.
class TypeView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void Draw(const plUiRect& area);

  // Page state
  float m_fDisplaySize = 92.0f;
  std::uint32_t m_uiParagraphAlign = 0;

private:
  void DrawDisplaySpecimen(const plUiRect& clip, float fX, float fTop);
  void DrawSizeLadder(float fX, float fTop, float fWidth);
  void DrawFaceList(plUiLayout::VStack& ref_column);
  void DrawOutlineAndShadow(const plUiRect& well);
  void DrawParagraphAlignment(plUiLayout::VStack& ref_column);
  void DrawColouredRuns(plUiLayout::VStack& ref_column);
};
