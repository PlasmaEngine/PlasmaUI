// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiContext.h>
#include <UiShowcase/App/ShowcaseTypes.h>

struct ShowcaseApp;

/// Base of every showcase page and of the window chrome. A page keeps its own state and draws itself with Plasma UI
/// into the area between the top and bottom bars.
///
/// What a page needs from the app (fonts, theme, input, the headless flags) it reads through m_Showcase; everything a
/// page draws with goes through m_Ui, the widget context.
class ShowcaseView
{
public:
  explicit ShowcaseView(ShowcaseApp& ref_showcase);
  ShowcaseView(const ShowcaseView&) = delete;
  ShowcaseView& operator=(const ShowcaseView&) = delete;

protected:
  /// A section title with an optional right-aligned count, as the Data, Text and Tools pages head their panels.
  void KitSectionHeader(float x, float y, float w, plUiStringView sTitle, plUiStringView sCount = plUiStringView());

  ShowcaseApp& m_Showcase;
  plUiContext& m_Ui;
};
