// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Input/UiTouchMath.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// Controls: every plUiContext widget, laid out in three columns with plUiLayout stacks.
// Each section starts with a header and takes rows from its column's VStack top to bottom.

namespace
{
  constexpr float kColumnGap = 36.0f;
  constexpr float kRowGap = 10.0f;      ///< VStack gap between rows inside a column
  constexpr float kHeaderHeight = 22.0f;
  constexpr float kCheckRowHeight = 20.0f;
  constexpr float kListRowHeight = 30.0f;
  constexpr float kTreeRowHeight = 24.0f;

  const char* const kListItems[8] = {
    "SDF Rounded Box", "Quadratic Drop Shadow", "FreeType SDF Text Atlas", "SVG Path Tessellation",
    "DrawList Command Replay", "World-Space 3D Canvas", "Dynamic Texture Sub-Rect", "Linear-Light Gradient",
  };
} // namespace

void ControlsView::Initialize()
{
  m_NameInput.SetText("Plasma Studio");
  m_FormTitle.SetText("Plasma UI");
}

void ControlsView::Draw(const plUiRect& area)
{
  const plUiRect inner = plUiLayout::Inset(area, ShowcaseLayout::kPageMargin, 24.0f);

  // Column 1: buttons, checkboxes, radio group, switches and segmented control
  {
    plUiLayout::VStack column(plUiLayout::Column(inner, 0, 3, kColumnGap), kRowGap);
    DrawButtonsSection(column);
    column.Space(12.0f);
    DrawCheckboxSection(column);
    column.Space(12.0f);
    DrawRadioSection(column);
    column.Space(12.0f);
    DrawSwitchSection(column);
    column.Space(12.0f);
    DrawTouchStickSection(column);
  }

  // Column 2: text fields, spin box, dropdown, slider and progress bars, a form
  {
    plUiLayout::VStack column(plUiLayout::Column(inner, 1, 3, kColumnGap), kRowGap);
    DrawTextInputSection(column);
    column.Space(10.0f);
    DrawSpinBoxSection(column);
    column.Space(10.0f);
    DrawDropdownSection(column);
    column.Space(14.0f);
    DrawProgressSection(column);
    column.Space(12.0f);
    DrawFormSection(column);
  }

  // Column 3: scrollable list, tree view, badges and callout
  {
    plUiLayout::VStack column(plUiLayout::Column(inner, 2, 3, kColumnGap), kRowGap);
    DrawListSection(column);
    column.Space(8.0f);
    DrawTreeSection(column);
    column.Space(8.0f);
    DrawBadgeSection(column);
  }
}

void ControlsView::DrawSectionHeader(plUiLayout::VStack& ref_column, plUiStringView sTitle)
{
  m_Ui.SectionHeader(ref_column.m_Bounds.x, ref_column.Take(kHeaderHeight).y, ref_column.m_Bounds.width, sTitle);
}

void ControlsView::DrawButtonsSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  DrawSectionHeader(ref_column, "BUTTONS");

  plUiLayout::HStack buttons(ref_column.Take(34.0f), 10.0f);
  if (m_Ui.Button(m_Ui.GetId("ctrl.primary"), buttons.Take(118.0f), "Primary", {.m_Style = plUiButtonStyle::Primary}))
    ++m_uiButtonClicks;
  if (m_Ui.Button(m_Ui.GetId("ctrl.secondary"), buttons.Take(118.0f), "Secondary"))
    ++m_uiButtonClicks;
  if (m_Ui.Button(m_Ui.GetId("ctrl.action"), buttons.TakeRemaining(), "Action", {.m_szIconPath = ShowcaseAssets::kGlyphPaths[1]}))
    ++m_uiButtonClicks;

  plUiLayout::HStack status(ref_column.Take(32.0f), 12.0f);
  m_Ui.Button(m_Ui.GetId("ctrl.disabled"), status.Take(118.0f), "Disabled", {.m_bDisabled = true});

  char szClicks[48];
  const plUiStringView sClicks = plUiString8::FormatTo(szClicks, "Activated {} {}", m_uiButtonClicks, m_uiButtonClicks == 1 ? "time" : "times");
  m_Ui.Label(plUiFontSlot::Mono, status.TakeRemaining(), sClicks, 12.0f, T.m_TextFaint);
}

void ControlsView::DrawCheckboxSection(plUiLayout::VStack& ref_column)
{
  DrawSectionHeader(ref_column, "CHECKBOXES");

  m_Ui.Checkbox(m_Ui.GetId("ctrl.snap"), ref_column.Take(kCheckRowHeight), "Snap widgets to pixel grid", m_bCheckSnap);
  m_Ui.Checkbox(m_Ui.GetId("ctrl.bounds"), ref_column.Take(kCheckRowHeight), "Draw clip & scissor bounds", m_bCheckBounds);

  bool bLocked = true;
  m_Ui.Checkbox(m_Ui.GetId("ctrl.locked"), ref_column.Take(kCheckRowHeight), "Locked read-only option", bLocked, {.m_bDisabled = true});
}

void ControlsView::DrawRadioSection(plUiLayout::VStack& ref_column)
{
  DrawSectionHeader(ref_column, "RADIO GROUP");

  m_Ui.Radio(m_Ui.GetId("ctrl.radio.hardware"), ref_column.Take(kCheckRowHeight), ShowcasePlatform::kHardwareOption, 0, m_uiRadioBackend);
  m_Ui.Radio(m_Ui.GetId("ctrl.radio.software"), ref_column.Take(kCheckRowHeight), ShowcasePlatform::kSoftwareOption, 1, m_uiRadioBackend);
  m_Ui.Radio(m_Ui.GetId("ctrl.radio.headless"), ref_column.Take(kCheckRowHeight), "Headless Offscreen Readback", 2, m_uiRadioBackend);
}

void ControlsView::DrawSwitchSection(plUiLayout::VStack& ref_column)
{
  static constexpr plUiStringView kQualities[4] = {"Low", "Med", "High", "Ultra"};

  DrawSectionHeader(ref_column, "SWITCHES & SEGMENTED");

  m_Ui.Toggle(m_Ui.GetId("ctrl.vsync"), ref_column.Take(kCheckRowHeight), "Vertical sync (Present 1)", m_bToggleVSync);
  m_Ui.Toggle(m_Ui.GetId("ctrl.srgb"), ref_column.Take(kCheckRowHeight), "Exact sRGB render target", m_bToggleSrgb);
  m_Ui.Toggle(m_Ui.GetId("ctrl.reduced"), ref_column.Take(kCheckRowHeight), "Reduced motion", m_bToggleReduced);

  ref_column.Space(4.0f);
  m_Ui.Segmented(m_Ui.GetId("ctrl.quality"), ref_column.Take(32.0f), kQualities, m_uiQualitySeg);
}

void ControlsView::DrawTouchStickSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  DrawSectionHeader(ref_column, "TOUCH STICK");

  // A floating virtual stick, as a touch screen game pad has it: the base centres where the finger lands (kept inside
  // the pad), the knob follows it up to the base's radius, and plUiTouchMath turns the offset into a stick value with
  // a dead zone. A mouse drag stands in for the finger.
  constexpr float kRadius = 30.0f;
  constexpr float kDeadZone = 0.15f;
  const plUiRect row = ref_column.Take(80.0f);
  const plUiRect pad(row.x, row.y, plUiMath::Min(row.width * 0.55f, 220.0f), row.height);

  if (m_Showcase.m_Input.WasButtonPressed(plUiMouseButton::Left) && m_Ui.IsHot(pad))
  {
    m_Ui.BeginDrag(WidgetTouchStick);
    m_vStickCenter = plUiTouchMath::ComputeStickCenter(pad, m_Showcase.m_Input.m_vMousePos, true, kRadius);
  }

  const bool bHeld = m_Ui.IsDragging(WidgetTouchStick) && m_Showcase.m_Input.IsButtonDown(plUiMouseButton::Left);
  const plUiVec2 vCenter = bHeld ? m_vStickCenter : plUiTouchMath::ComputeStickCenter(pad, plUiVec2::MakeZero(), false, kRadius);
  const plUiVec2 vOffset = bHeld ? m_Showcase.m_Input.m_vMousePos - vCenter : plUiVec2::MakeZero();
  const plUiVec2 vKnob = vCenter + plUiTouchMath::ClampToRadius(vOffset, kRadius);
  m_vStickValue = plUiTouchMath::ComputeStickValue(vOffset, kRadius, kDeadZone);

  b.AddRect(pad, T.m_Surface, plUiTheme::Slant(8.0f));
  b.AddRectOutline(pad, T.m_Line, 1.0f, plUiTheme::Slant(8.0f));
  b.AddRect(plUiRect(vCenter.x - kRadius, vCenter.y - kRadius, kRadius * 2.0f, kRadius * 2.0f), T.m_Raised, kRadius);
  b.AddRectOutline(plUiRect(vCenter.x - kRadius, vCenter.y - kRadius, kRadius * 2.0f, kRadius * 2.0f), T.m_LineStrong, 1.0f, kRadius);
  const float fDead = kRadius * kDeadZone;
  b.AddRectOutline(plUiRect(vCenter.x - fDead, vCenter.y - fDead, fDead * 2.0f, fDead * 2.0f), T.m_TextFaint, 1.0f, fDead);
  b.AddRect(plUiRect(vKnob.x - 12.0f, vKnob.y - 12.0f, 24.0f, 24.0f), bHeld ? T.m_Accent : T.m_TextDim, 12.0f);

  const float fTextX = pad.Right() + 14.0f;
  char szValue[48];
  const plUiStringView sValue = plUiString8::FormatTo(szValue, "x {:.2f}  y {:.2f}", m_vStickValue.x, m_vStickValue.y);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(fTextX, row.y + 8.0f, row.Right() - fTextX, 18.0f), sValue, 12.0f, bHeld ? T.m_Text : T.m_TextDim);
  m_Ui.Label(plUiFontSlot::Body, plUiRect(fTextX, row.y + 30.0f, row.Right() - fTextX, 44.0f), "Press anywhere in the pad and drag. The inner ring is the dead zone.", 11.5f,
    T.m_TextFaint, plUiTextHAlign::Left, plUiTextVAlign::Top, true);
}

void ControlsView::DrawTextInputSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  DrawSectionHeader(ref_column, "TEXT & SEARCH INPUTS");

  // Each input keeps its own widget ID, which is how plUiContext tracks keyboard focus.
  m_Ui.Label(plUiFontSlot::Body, ref_column.Take(16.0f), "Project name (click to type)", 12.5f, T.m_TextDim);
  plUiTextEdit::Draw(m_Ui, WidgetInputName, ref_column.Take(36.0f), m_NameInput, {.m_sPlaceholder = "Enter project name..."});
  m_Ui.Label(plUiFontSlot::Body, ref_column.Take(16.0f), "Filter list items", 12.5f, T.m_TextDim);
  plUiTextEdit::Draw(m_Ui, WidgetInputSearch, ref_column.Take(36.0f), m_SearchInput, {.m_sPlaceholder = "Search components...", .m_bSearch = true});
}

void ControlsView::DrawSpinBoxSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  DrawSectionHeader(ref_column, "SPIN BOX");

  plUiLayout::HStack row(ref_column.Take(34.0f), 12.0f);
  m_Ui.Label(plUiFontSlot::Body, row.Take(ref_column.m_Bounds.width - 170.0f), "Target refresh rate", 13.0f, T.m_TextDim);
  plUiSpinBox::DrawInt(m_Ui, m_Ui.GetId("ctrl.refresh"), row.TakeRemaining(), m_SpinRefresh, m_iSpinValue, {.m_fMin = 30.0, .m_fMax = 360.0, .m_fStep = 15.0, .m_sSuffix = "Hz"});
}

void ControlsView::DrawDropdownSection(plUiLayout::VStack& ref_column)
{
  static constexpr plUiStringView kResPresets[4] = {"1280 \xC3\x97 800  (WXGA)", "1920 \xC3\x97 1080 (Full HD)", "2560 \xC3\x97 1440 (QHD)", "3840 \xC3\x97 2160 (4K UHD)"};

  DrawSectionHeader(ref_column, "DROPDOWN / COMBOBOX");

  // The open list is drawn on the popup layer, so it sits above every other widget.
  m_Ui.Dropdown(m_Ui.GetId("ctrl.resolution"), ref_column.Take(36.0f), kResPresets, m_uiComboIndex);
}

void ControlsView::DrawProgressSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  DrawSectionHeader(ref_column, "SLIDER & PROGRESS BARS");

  // The slider drives the determinate bar below it.
  m_Ui.Slider(WidgetCtrlOpacity, ref_column.Take(44.0f), "Upload completion", m_fOpacity, 0.0f, 100.0f, "%");

  char szPercent[48];
  const plUiStringView sPercent = plUiString8::FormatTo(szPercent, "Determinate  ({:.0f}%)", m_fOpacity);
  m_Ui.Label(plUiFontSlot::Mono, ref_column.Take(16.0f), sPercent, 11.5f, T.m_TextFaint);
  m_Ui.ProgressBar(ref_column.Take(10.0f), m_fOpacity / 100.0f, false);

  m_Ui.Label(plUiFontSlot::Mono, ref_column.Take(16.0f), "Indeterminate  (streaming atlas)", 11.5f, T.m_TextFaint);
  m_Ui.ProgressBar(ref_column.Take(10.0f), 0.0f, true);
}

void ControlsView::DrawFormSection(plUiLayout::VStack& ref_column)
{
  static constexpr plUiStringView kScales[4] = {"100 %", "125 %", "150 %", "200 %"};

  DrawSectionHeader(ref_column, "FORM");

  // BeginForm() sizes the label column to the widest label, and FormRow() draws a label and returns its field.
  const plUiStringView labels[] = {"Window title", "Scale", "Wait for vsync"};
  const plUiRect bounds = ref_column.Take(3.0f * 28.0f + 2.0f * 8.0f);
  plUiLayout::Form form = m_Ui.BeginForm(bounds, std::span(labels));

  plUiTextEdit::Draw(m_Ui, WidgetInputFormTitle, m_Ui.FormRow(form, labels[0]), m_FormTitle, {.m_sPlaceholder = "Untitled"});
  m_Ui.Segmented(m_Ui.GetId("ctrl.form.scale"), m_Ui.FormRow(form, labels[1]), kScales, m_uiFormScale);
  m_Ui.Toggle(m_Ui.GetId("ctrl.form.vsync"), m_Ui.FormRow(form, labels[2]), m_bToggleVSync ? "On" : "Off", m_bToggleVSync);
}

void ControlsView::DrawListSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  DrawSectionHeader(ref_column, "SCROLLABLE LIST VIEW");

  // The search field in column 2 filters this list.
  plUiSmallArray<std::uint32_t, 8> filtered;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(kListItems); ++i)
  {
    if (m_SearchInput.m_sText.empty() || plUiString8::FindNoCase(kListItems[i], m_SearchInput.m_sText) != plUiStringView::npos)
      filtered.push_back(i);
  }

  const plUiRect listBox = ref_column.Take(150.0f);
  const float fContentH = filtered.size() * kListRowHeight + 8.0f;
  const float fStartY = m_Ui.BeginScrollArea(m_Ui.GetId("ctrl.list"), listBox, fContentH, m_fListScroll).y;

  for (std::uint32_t uiRow = 0; uiRow < filtered.size(); ++uiRow)
  {
    const std::uint32_t uiItem = filtered[uiRow];
    const plUiRect row(listBox.x + 4.0f, fStartY + uiRow * kListRowHeight, listBox.width - 14.0f, kListRowHeight - 2.0f);
    const bool bSelected = (uiItem == m_uiSelectedListRow);

    // Rows scrolled out of view are clipped but still exist, so hover also requires the pointer inside the box.
    const bool bHot = m_Ui.IsHot(row) && plUiContext::Hit(listBox, m_Showcase.m_Input.m_vMousePos);
    if (bSelected)
      b.AddRect(row, plUiTheme::Fade(T.m_Accent, T.m_bLight ? 0.14f : 0.22f), plUiTheme::Slant(6.0f));
    else if (bHot)
      b.AddRect(row, T.m_Raised, plUiTheme::Slant(6.0f));

    if (bHot && m_Showcase.m_Input.WasButtonPressed(plUiMouseButton::Left))
      m_uiSelectedListRow = uiItem;

    m_Ui.Label(bSelected ? plUiFontSlot::SemiBold : plUiFontSlot::Body, plUiRect(row.x + 10.0f, row.y, row.width - 20.0f, row.height),
      kListItems[uiItem], 12.5f, (bSelected || bHot) ? T.m_Text : T.m_TextDim);
  }

  if (filtered.empty())
    m_Ui.Label(plUiFontSlot::Body, listBox, "No matching items", 12.5f, T.m_TextFaint, plUiTextHAlign::Center);

  m_Ui.EndScrollArea();
}

void ControlsView::DrawTreeSection(plUiLayout::VStack& ref_column)
{
  DrawSectionHeader(ref_column, "TREE VIEW");

  // Parent nodes pass an expanded flag and toggle it when clicked; leaves pass none.
  const plUiId treeId = m_Ui.GetId("ctrl.tree");
  auto treeRow = [&](std::uint32_t uiNodeId, std::uint32_t uiDepth, const char* szLabel, bool* pExpanded = nullptr)
  {
    const plUiId rowId = plUiContext::MakeSubId(treeId, szLabel);
    if (m_Ui.TreeNode(rowId, ref_column.Take(kTreeRowHeight), uiDepth, szLabel, m_uiSelectedTreeNode == uiNodeId, pExpanded))
      m_uiSelectedTreeNode = uiNodeId;
  };

  treeRow(0, 0, "UiCore (Essential)", &m_bTreeOpenCore);
  if (m_bTreeOpenCore)
  {
    treeRow(1, 1, "UiDrawBuilder.cpp");
    treeRow(2, 1, "UiTextLayout.cpp");
  }
  treeRow(3, 0, "Backends (Replaceable)", &m_bTreeOpenBackend);
  if (m_bTreeOpenBackend)
  {
    const plUiString sBackendFile = plUiString(ShowcasePlatform::kBackendModule) + ".cpp";
    treeRow(4, 1, sBackendFile.c_str());
    treeRow(5, 1, "UiBackendNull.cpp");
  }
}

void ControlsView::DrawBadgeSection(plUiLayout::VStack& ref_column)
{
  const plUiTheme& T = m_Ui.GetTheme();
  DrawSectionHeader(ref_column, "BADGES & CALLOUT");

  // Badge() returns its width so a row can be laid out left to right. A click on a badge opens a popover anchored
  // under it with the details.
  struct BadgeInfo
  {
    const char* m_szLabel;
    plUiColor8 m_Color;
    const char* m_szDetails;
  };
  const BadgeInfo badges[] = {
    {"STANDALONE", T.m_Accent, "Builds on its own with only the C++ standard library. A host engine can swap in its own containers, allocator and math."},
    {ShowcasePlatform::kBackendBadge, plUiColor8(11, 222, 179, 255), "The reference GPU backend for this platform. Any plUiDrawBackend can replace it."},
    {"C++20", plUiColor8(190, 242, 60, 255), "The headers need a C++20 compiler. There are no other language extensions."},
    {"sRGB", T.m_TextDim, "Colours blend in linear light and the swap chain is sRGB, so gradients and antialiasing look even."},
  };

  const plUiRect badgeRow = ref_column.Take(26.0f);
  const plUiId popoverId = m_Ui.GetId("ctrl.badge.popover");
  float x = badgeRow.x;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(badges); ++i)
  {
    const float w = m_Ui.Badge(x, badgeRow.y, badges[i].m_szLabel, badges[i].m_Color);
    const plUiRect badgeRect(x, badgeRow.y, w, 22.0f);
    if (m_Ui.WasClicked(badgeRect) || (m_Showcase.m_bHeadless && m_Showcase.m_Overlay == ShowcaseOverlay::Popover && m_Showcase.m_uiOverlayFrame == 0 && i == 1))
    {
      m_uiBadgeDetails = i;
      m_BadgeAnchor = badgeRect;
      m_Ui.OpenPopup(popoverId);
    }
    x += w + 8.0f;
  }

  if (m_Ui.BeginPopupAnchored(popoverId, m_BadgeAnchor, plUiVec2(260.0f, 96.0f), plUiPopupPlacement::Below))
  {
    const plUiRect content = m_Ui.GetPopupContentRect();
    const BadgeInfo& info = badges[m_uiBadgeDetails];
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(content.x, content.y, content.width, 18.0f), info.m_szLabel, 12.5f, T.m_Text);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(content.x, content.y + 22.0f, content.width, content.height - 22.0f), info.m_szDetails, 12.0f, T.m_TextDim,
      plUiTextHAlign::Left, plUiTextVAlign::Top, true);
    m_Ui.EndPopup();
  }

  if (m_bShowCallout)
  {
    char szCallout[128];
    const plUiStringView sCallout = plUiString8::FormatTo(szCallout, "Powered by reusable UiWidgets, {} & UiFontFreeType.", ShowcasePlatform::kPlatformModule);
    if (m_Ui.Callout(m_Ui.GetId("ctrl.callout"), ref_column.Take(54.0f), "Modular Plasma UI", sCallout))
      m_bShowCallout = false;
  }
  else if (m_Ui.Button(m_Ui.GetId("ctrl.callout.restore"), plUiRect(ref_column.m_Bounds.x, ref_column.Take(32.0f).y, 160.0f, 32.0f), "Restore callout"))
  {
    m_bShowCallout = true;
  }
}
