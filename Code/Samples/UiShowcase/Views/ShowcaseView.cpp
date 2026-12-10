// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Views/ShowcaseView.h>

ShowcaseView::ShowcaseView(ShowcaseApp& ref_showcase)
  : m_Showcase(ref_showcase)
  , m_Ui(ref_showcase.m_Ui)
{
}

void ShowcaseView::KitSectionHeader(float x, float y, float w, plUiStringView sTitle, plUiStringView sCount)
{
  m_Ui.SectionHeader(x, y, w, sTitle);
  if (!sCount.empty())
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(x, y, w, 16.0f), sCount, 11.5f, m_Ui.GetTheme().m_TextFaint, plUiTextHAlign::Right);
}
