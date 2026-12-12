// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>
#include <UiShowcase/Content/ShowcaseSampleData.h>

// Text: every mode of the single-line text edit, a code editor specimen, spin boxes in a form layout and the log view
// with find, level filter and follow tail. Three columns of equal width sit above the log, which takes the spare height.

namespace
{
  constexpr float kTextColumnGap = 32.0f;
  constexpr float kTextLabelGap = 18.0f;   ///< field label top to field top
  constexpr float kTextFieldHeight = 30.0f;
  constexpr float kEditorLineHeight = 18.0f;

  /// A field drawn by hand in the disabled look: surface fill, hairline outline, faint text.
  void DrawKitDisabledField(plUiContext& ref_ui, const plUiRect& rect, plUiStringView sText, plUiFontSlot font = plUiFontSlot::Body, float fSize = 13.0f)
  {
    const plUiTheme& T = ref_ui.GetTheme();
    ref_ui.GetBuilder().AddRect(rect, T.m_Surface, plUiTheme::Slant(8.0f));
    ref_ui.GetBuilder().AddRectOutline(rect, T.m_Line, 1.0f, plUiTheme::Slant(8.0f));
    ref_ui.Label(font, plUiRect(rect.x + 10.0f, rect.y, rect.width - 20.0f, rect.height), sText, fSize, T.m_TextFaint);
  }

  /// A small latching text or icon-and-text button: on draws the outline and ink in the accent ink.
  bool KitToggleButton(plUiContext& ref_ui, plUiId id, const plUiRect& rect, plUiStringView sLabel, bool bOn, plUiStringView sIcon, float fRadius, plUiFontSlot font, float fSize)
  {
    const plUiTheme& T = ref_ui.GetTheme();
    bool bHovered = false;
    const bool bClicked = ref_ui.ButtonBehavior(id, rect, &bHovered);
    plUiDrawBuilder& b = ref_ui.GetBuilder();
    b.AddRect(rect, T.m_Raised, plUiTheme::Slant(fRadius));
    b.AddRectOutline(rect, bOn ? T.m_AccentInk : (bHovered ? T.m_TextFaint : T.m_LineStrong), 1.0f, plUiTheme::Slant(fRadius));

    float x = rect.x;
    float w = rect.width;
    if (!sIcon.empty())
    {
      b.AddPath(sIcon, plUiRect(rect.x + 12.0f, rect.y + rect.height * 0.5f - 6.0f, 12.0f, 12.0f), bOn ? T.m_AccentInk : T.m_TextDim);
      x += 30.0f;
      w -= 36.0f;
      ref_ui.Label(font, plUiRect(x, rect.y, w, rect.height), sLabel, fSize, T.m_Text);
    }
    else
    {
      ref_ui.Label(font, rect, sLabel, fSize, bOn ? T.m_AccentInk : T.m_TextDim, plUiTextHAlign::Center);
    }
    return bClicked;
  }

  bool IsErrorLine(plUiStringView sPlain, bool bError)
  {
    ShowcaseModel::Diagnostic diag;
    return ShowcaseModel::ParseDiagnostic(sPlain, diag) && diag.m_bError == bError;
  }
} // namespace

void TextView::Draw(const plUiRect& area)
{
  const plUiRect inner = plUiLayout::Inset(area, ShowcaseLayout::kPageMargin, 24.0f);
  const float fColW = plUiMath::Floor((inner.width - kTextColumnGap * 2.0f) / 3.0f);

  DrawTextFields(inner.x, inner.y);
  DrawTextEditor(inner.x + fColW + kTextColumnGap, inner.y, inner.y + 300.0f);
  DrawSpinForm(inner.x + (fColW + kTextColumnGap) * 2.0f, inner.y);

  const float fLogY = inner.y + 324.0f;
  DrawLogSection(plUiRect(inner.x, fLogY, inner.width, inner.y + inner.height - fLogY));
}

void TextView::DrawTextFields(float x, float y)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const float fColW = plUiMath::Floor((m_Ui.GetViewport().width - ShowcaseLayout::kPageMargin * 2.0f - kTextColumnGap * 2.0f) / 3.0f);
  const float fSubW = plUiMath::Floor((fColW - 12.0f) * 0.5f);
  const float x2 = x + fSubW + 12.0f;

  m_Ui.SectionHeader(x, y, fColW, "TEXT FIELDS");

  auto label = [&](float lx, float ly, plUiStringView sText) { m_Ui.Label(plUiFontSlot::Body, plUiRect(lx, ly, fSubW, 16.0f), sText, 12.0f, T.m_TextDim); };

  // single line, focused with "Weather" selected
  const plUiId singleId = m_Ui.GetId("TextSingle");
  if (!m_bTextFocusSeeded && m_Ui.GetFocusId() == 0)
  {
    // the specimen opens focused with "Weather" selected, as the reference shows it
    m_bTextFocusSeeded = true;
    m_Ui.SetFocus(singleId);
  }
  label(x, y + 32.0f, "Single line, focused");
  plUiTextEdit::Draw(m_Ui, singleId, plUiRect(x, y + 32.0f + kTextLabelGap, fSubW, kTextFieldHeight), m_TextSingle);

  label(x2, y + 32.0f, "Placeholder");
  plUiTextEditOptions placeholder;
  placeholder.m_sPlaceholder = "Enter dataset name";
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("TextPlaceholder"), plUiRect(x2, y + 32.0f + kTextLabelGap, fSubW, kTextFieldHeight), m_TextPlaceholder, placeholder);

  // password, with a link that shows the characters
  label(x, y + 92.0f, "Password");
  plUiTextEditOptions password;
  password.m_bPassword = !m_bShowPassword;
  const plUiRect passwordRect(x, y + 92.0f + kTextLabelGap, fSubW, kTextFieldHeight);
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("TextPassword"), passwordRect, m_TextPassword, password);
  const char* szShow = m_bShowPassword ? "Hide" : "Show";
  const float fShowW = m_Ui.MeasureTextWidth(plUiFontSlot::Body, szShow, 12.0f) + 2.0f;
  if (m_Ui.Link(m_Ui.GetId("TextShow"), plUiRect(passwordRect.x + passwordRect.width - 8.0f - fShowW, passwordRect.y + 6.0f, fShowW, passwordRect.height - 12.0f), szShow))
    m_bShowPassword = !m_bShowPassword;

  label(x2, y + 92.0f, "Read only");
  plUiTextEditOptions readOnly;
  readOnly.m_bReadOnly = true;
  readOnly.m_Font = plUiFontSlot::Mono;
  readOnly.m_fFontSize = 12.5f;
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("TextReadOnly"), plUiRect(x2, y + 92.0f + kTextLabelGap, fSubW, kTextFieldHeight), m_TextReadOnly, readOnly);

  label(x, y + 152.0f, "Disabled");
  DrawKitDisabledField(m_Ui, plUiRect(x, y + 152.0f + kTextLabelGap, fSubW, kTextFieldHeight), m_TextDisabled.m_sText);

  // invalid: the field's outline turns to the error colour and a message sits under it
  label(x2, y + 152.0f, "Invalid");
  const plUiRect invalidRect(x2, y + 152.0f + kTextLabelGap, fSubW, kTextFieldHeight);
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("TextInvalid"), invalidRect, m_TextInvalid);
  const bool bInvalid = m_TextInvalid.m_sText.find(" ") != plUiStringView::npos;
  if (bInvalid)
  {
    m_Ui.GetBuilder().AddRectOutline(invalidRect, T.m_Error, 1.0f, plUiTheme::Slant(8.0f));
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x2, invalidRect.y + invalidRect.height + 3.0f, fSubW, 14.0f), "Names cannot contain spaces", 11.5f, T.m_Error);
  }

  // search with a result count and the clear button
  m_Ui.Label(plUiFontSlot::Body, plUiRect(x, y + 224.0f, fColW, 16.0f), "Search with clear button", 12.0f, T.m_TextDim);
  plUiTextEditOptions search;
  search.m_bSearch = true;
  const plUiRect searchRect(x, y + 242.0f, fColW, kTextFieldHeight);
  plUiTextEdit::Draw(m_Ui, m_Ui.GetId("TextSearch"), searchRect, m_TextSearch, search);
  if (!m_TextSearch.m_sText.empty())
  {
    if (!m_bTextSearchCacheValid || m_sTextSearchCachedQuery != m_TextSearch.m_sText)
    {
      std::uint32_t uiResults = 0;
      for (const char* szLine : ShowcaseSampleData::kLog)
        uiResults += plUiString8::FindNoCase(plUiStringView(szLine), m_TextSearch.m_sText) != plUiStringView::npos ? 1 : 0;
      m_sTextSearchCachedQuery = m_TextSearch.m_sText;
      m_uiTextSearchResultCount = uiResults;
      m_bTextSearchCacheValid = true;
    }
    char szResults[32];
    const plUiStringView sResults = plUiString8::FormatTo(szResults, "{} {}", m_uiTextSearchResultCount, m_uiTextSearchResultCount == 1 ? "result" : "results");
    m_Ui.Label(plUiFontSlot::Body, plUiRect(searchRect.x, searchRect.y, searchRect.width - 40.0f, searchRect.height), sResults, 12.0f, T.m_TextFaint, plUiTextHAlign::Right);
  }
}

void TextView::DrawTextEditor(float x, float y, float fBottom)
{
  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fColW = plUiMath::Floor((m_Ui.GetViewport().width - ShowcaseLayout::kPageMargin * 2.0f - kTextColumnGap * 2.0f) / 3.0f);
  PLUI_IGNORE_UNUSED(fBottom);

  m_Ui.SectionHeader(x, y, fColW, "TEXT EDIT");
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(x, y, fColW, 16.0f), "14 lines", 11.5f, T.m_TextFaint, plUiTextHAlign::Right);

  // toolbar: undo, redo, a divider, copy and the wrap toggle
  m_Ui.IconButton(m_Ui.GetId("EditUndo"), plUiRect(x, y + 32.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kUndo, .m_sTooltip = "Undo (Ctrl+Z)"});
  m_Ui.IconButton(m_Ui.GetId("EditRedo"), plUiRect(x + 28.0f, y + 32.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kRedo, .m_bDisabled = true, .m_sTooltip = "Redo (Ctrl+Y)"});
  m_Ui.VLine(x + 60.0f, y + 38.0f, 14.0f, T.m_Line);
  m_Ui.IconButton(m_Ui.GetId("EditCopy"), plUiRect(x + 66.0f, y + 32.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kCopy, .m_sTooltip = "Copy (Ctrl+C)"});
  if (KitToggleButton(m_Ui, m_Ui.GetId("EditWrap"), plUiRect(x + fColW - 64.0f, y + 32.0f, 64.0f, 26.0f), "Wrap", m_bWrap, plUiStringView(), 5.0f, plUiFontSlot::Body, 12.0f))
    m_bWrap = !m_bWrap;

  // the editor: a line-number gutter and the dataset settings, with a selection from 8:1 to 10:19 and the caret at 10:19
  const plUiRect editor(x, y + 64.0f, fColW, 214.0f);
  b.AddRect(editor, T.m_Raised, plUiTheme::Slant(8.0f));
  b.AddRect(plUiRect(editor.x, editor.y, 36.0f, editor.height), T.m_Surface, plUiVec4(2.0f, 0.0f, 0.0f, 8.0f));
  m_Ui.VLine(editor.x + 36.0f, editor.y, editor.height, T.m_Line);

  plUiSmallArray<plUiStringView, 16> lines;
  plUiSplit(ShowcaseSampleData::kDatasetSettings, lines, {"\n"}, true);
  if (!lines.empty() && lines.back().empty())
    lines.pop_back(); // the text ends with a newline

  const std::uint32_t uiSelFirst = 7;
  const std::uint32_t uiSelFirstCol = 0;
  const std::uint32_t uiSelLast = 9;
  const std::uint32_t uiSelLastCol = 18;
  const plUiColor8 selection = plUiTheme::Mix(T.m_Field, T.m_Accent, T.m_bLight ? 0.26f : 0.38f);
  const float fTextX = editor.x + 44.0f;
  const float fTextR = editor.x + editor.width - 12.0f;

  b.PushClip(plUiRect(editor.x + 1.0f, editor.y + 1.0f, editor.width - 2.0f, editor.height - 2.0f));
  char szNumber[16];
  for (std::uint32_t i = 0; i < lines.size(); ++i)
  {
    const float ly = editor.y + 6.0f + i * kEditorLineHeight;
    if (ly > editor.y + editor.height)
      break;

    const plUiStringView sNumber = plUiString8::FormatTo(szNumber, "{}", i + 1);
    m_Ui.Label(plUiFontSlot::Mono, plUiRect(editor.x, ly, 30.0f, kEditorLineHeight), sNumber, 11.5f, i == uiSelLast ? T.m_Text : T.m_TextFaint, plUiTextHAlign::Right);

    const plUiStringView sLine = lines[i];
    if (i >= uiSelFirst && i <= uiSelLast)
    {
      const std::uint32_t uiFrom = i == uiSelFirst ? uiSelFirstCol : 0;
      const std::uint32_t uiTo = i == uiSelLast ? uiSelLastCol : sLine.size();
      const float x0 = m_Ui.MeasureTextWidth(plUiFontSlot::Mono, plUiStringView(sLine.data(), uiFrom), 12.5f);
      float x1 = m_Ui.MeasureTextWidth(plUiFontSlot::Mono, plUiStringView(sLine.data(), plUiMath::Min(uiTo, static_cast<std::uint32_t>(sLine.size()))), 12.5f);
      if (i < uiSelLast)
        x1 += 4.0f;
      b.AddRect(plUiRect(fTextX + x0, ly, plUiMath::Min(x1, fTextR - fTextX) - x0, kEditorLineHeight), selection);
      if (i == uiSelLast)
        b.AddRect(plUiRect(fTextX + x1, ly + 1.0f, 1.5f, kEditorLineHeight - 2.0f), T.m_AccentInk);
    }

    m_Ui.Label(plUiFontSlot::Mono, plUiRect(fTextX, ly, fTextR - fTextX, kEditorLineHeight), sLine, 12.5f, T.m_Text);
  }
  b.PopClip();

  // a vertical scrollbar thumb for the 14 lines of which 11 show
  const float fTrackH = editor.height - 8.0f;
  b.AddRect(plUiRect(editor.x + editor.width - 9.0f, editor.y + 4.0f, 6.0f, plUiMath::Round(fTrackH * 11.0f / 14.0f)), T.m_LineStrong, 3.0f);
  b.AddRectOutline(editor, T.m_AccentInk, 1.5f, plUiTheme::Slant(8.0f));

  m_Ui.Label(plUiFontSlot::Mono, plUiRect(x, editor.y + editor.height + 6.0f, fColW, 16.0f), "Ln 10, Col 19  59 characters selected", 11.5f, T.m_TextFaint);
}

void TextView::DrawSpinForm(float x, float y)
{
  static constexpr plUiStringView kExecutors[] = {"This computer", "Automatic", "Remote workers"};

  const plUiTheme& T = m_Ui.GetTheme();
  plUiDrawBuilder& b = m_Ui.GetBuilder();
  const float fColW = plUiMath::Floor((m_Ui.GetViewport().width - ShowcaseLayout::kPageMargin * 2.0f - kTextColumnGap * 2.0f) / 3.0f);

  m_Ui.SectionHeader(x, y, fColW, "SPIN BOXES IN A FORM LAYOUT");

  // a form with a 124 px label column, 8 px between label and field, rows of 28 on a 36 px pitch
  plUiLayout::Form form(plUiRect(x, y + 32.0f, fColW, 300.0f), 124.0f, 28.0f, 8.0f, 8.0f);
  auto row = [&](plUiStringView sLabel, bool bDisabled = false) -> plUiRect
  {
    const plUiLayout::Form::Row r = form.Next();
    m_Ui.Label(plUiFontSlot::Body, r.m_Label, sLabel, 12.5f, bDisabled ? T.m_TextFaint : T.m_TextDim);
    return r.m_Field;
  };

  plUiSpinBoxOptions jobs;
  jobs.m_fMin = 1;
  jobs.m_fMax = 128;
  jobs.m_fFontSize = 12.5f;
  plUiSpinBox::Draw(m_Ui, m_Ui.GetId("SpinJobs"), row("Parallel imports"), m_SpinJobs, m_iMaxJobs, jobs);

  plUiSpinBoxOptions timeout;
  timeout.m_fMin = 0.25;
  timeout.m_fMax = 60.0;
  timeout.m_fStep = 0.25;
  timeout.m_uiDecimals = 2;
  timeout.m_sSuffix = "s";
  timeout.m_fFontSize = 12.5f;
  plUiSpinBox::Draw(m_Ui, m_Ui.GetId("SpinTimeout"), row("Timeout"), m_SpinTimeout, m_fTimeout, timeout);

  plUiSpinBoxOptions unity;
  unity.m_fMin = 1;
  unity.m_fMax = 64;
  unity.m_sSuffix = "files";
  unity.m_fFontSize = 12.5f;
  plUiSpinBox::Draw(m_Ui, m_Ui.GetId("SpinUnity"), row("Files per batch"), m_SpinUnity, m_iUnityFiles, unity);

  plUiSpinBoxOptions cache;
  cache.m_fMin = 1;
  cache.m_fMax = 512;
  cache.m_fStep = 8;
  cache.m_sSuffix = "GB";
  cache.m_fFontSize = 12.5f;
  plUiSpinBox::Draw(m_Ui, m_Ui.GetId("SpinCache"), row("Cache limit"), m_SpinCache, m_iCacheLimit, cache);

  // disabled: the spin box look without interaction
  {
    const plUiRect field = row("Retries", true);
    char szValue[16];
    DrawKitDisabledField(m_Ui, field, plUiString8::FormatTo(szValue, "{}", m_iRetries), plUiFontSlot::Mono, 12.5f);
    const float bx = field.x + field.width - 20.0f;
    b.AddRect(plUiRect(bx, field.y + 1.0f, 1.0f, field.height - 2.0f), T.m_Line);
    b.AddRect(plUiRect(bx + 1.0f, field.y + field.height * 0.5f, 19.0f, 1.0f), T.m_Line);
    b.AddPath(plUiIcons::kChevronUp, plUiRect(bx + 6.5f, field.y + 4.0f, 7.0f, 7.0f), T.m_TextFaint);
    b.AddPath(plUiIcons::kChevronDown, plUiRect(bx + 6.5f, field.y + 17.0f, 7.0f, 7.0f), T.m_TextFaint);
  }

  m_Ui.Dropdown(m_Ui.GetId("SpinExecutor"), row("Run on"), std::span(kExecutors), m_uiExecutor);

  const plUiRect toggleRow = row("Stop on first error");
  m_Ui.Toggle(m_Ui.GetId("SpinStop"), plUiRect(toggleRow.x, toggleRow.y + 5.0f, 34.0f, 20.0f), "", m_bStopOnError);
}

void TextView::RefreshLogFilter()
{
  if (m_uiShownLogLevel == m_uiLogLevel)
    return;

  const bool bFirst = m_uiShownLogLevel == 0xFFFFFFFF;
  m_uiShownLogLevel = m_uiLogLevel;
  m_LogFiltered.Clear();
  m_LogState = plUiLogViewState();

  plUiString sLine;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(ShowcaseSampleData::kLog); ++i)
  {
    const plUiStringView sPlain = ShowcaseSampleData::kLog[i];
    if (m_uiLogLevel == 1 && !IsErrorLine(sPlain, true))
      continue;
    if (m_uiLogLevel == 2 && !IsErrorLine(sPlain, false))
      continue;

    ShowcaseModel::ColorizeLogLine(sPlain, i, sLine);
    m_LogFiltered.AddLine(sLine);
  }

  // the reference: the second "warning" match is current, and lines 26 to 39 are in view
  if (bFirst)
  {
    FindInLog(true);
    FindInLog(true);
    m_LogState.m_bFollowTail = false;
    m_LogState.m_fScrollY = 25.0 * 18.0;
  }
  else
  {
    m_uiLogMatch = 0;
  }
}

void TextView::FindInLog(bool bForward)
{
  m_uiLogMatch = 0;
  m_uiLogMatchCount = 0;
  if (m_LogFind.m_sText.empty())
  {
    m_LogState.m_sFind.clear();
    return;
  }

  const bool bFound = plUiLogView::Find(m_LogFiltered, m_LogState, m_LogFind.m_sText, bForward);

  // the position of the selected match among all matches
  const plUiLogPosition sel = m_LogState.GetSelectionStart();
  for (std::uint32_t i = 0; i < m_LogFiltered.GetLineCount(); ++i)
  {
    const plUiStringView sLine = m_LogFiltered.GetLineText(i);
    std::size_t uiMatch = plUiString8::FindNoCase(sLine, m_LogFind.m_sText);
    while (uiMatch != plUiStringView::npos)
    {
      ++m_uiLogMatchCount;
      const plUiLogPosition pos{m_LogFiltered.GetFirstLineNumber() + i, static_cast<std::uint32_t>(uiMatch)};
      if (bFound && pos == sel)
        m_uiLogMatch = m_uiLogMatchCount;
      uiMatch = plUiString8::FindNoCase(sLine, m_LogFind.m_sText, uiMatch + m_LogFind.m_sText.size());
    }
  }
}

void TextView::DrawLogSection(const plUiRect& rect)
{
  const plUiTheme& T = m_Ui.GetTheme();
  RefreshLogFilter();

  char szCount[32];
  KitSectionHeader(rect.x, rect.y, rect.width, "LOG VIEW", plUiString8::FormatTo(szCount, "{} lines", m_LogFiltered.GetLineCount()));

  const float y = rect.y + 32.0f;

  // find field, match count, previous and next
  plUiTextEditOptions find;
  find.m_bSearch = true;
  find.m_sPlaceholder = "Find in output";
  find.m_bEnterCommits = false;
  const plUiRect findRect(rect.x, y, 260.0f, 28.0f);
  const plUiTextEditResult findResult = plUiTextEdit::Draw(m_Ui, m_Ui.GetId("LogFind"), findRect, m_LogFind, find);
  if (findResult.m_bChanged)
  {
    m_LogState.ClearSelection();
    FindInLog(true);
  }
  if (m_LogFind.m_sText.empty() == false && m_uiLogMatchCount == 0)
    m_Ui.GetBuilder().AddRectOutline(findRect, T.m_Error, 1.0f, plUiTheme::Slant(8.0f));

  char szMatches[32];
  plUiStringView sMatches;
  if (m_LogFind.m_sText.empty())
    sMatches = {};
  else if (m_uiLogMatchCount == 0)
    sMatches = "No results";
  else
    sMatches = plUiString8::FormatTo(szMatches, "{} of {}", m_uiLogMatch, m_uiLogMatchCount);
  m_Ui.Label(plUiFontSlot::Mono, plUiRect(rect.x + 268.0f, y, 48.0f, 28.0f), sMatches, 12.0f, T.m_TextDim);

  if (m_Ui.IconButton(m_Ui.GetId("LogPrev"), plUiRect(rect.x + 320.0f, y + 1.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kChevronUp, .m_sTooltip = "Previous match (Shift+F3)"}))
    FindInLog(false);
  if (m_Ui.IconButton(m_Ui.GetId("LogNext"), plUiRect(rect.x + 348.0f, y + 1.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kChevronDown, .m_sTooltip = "Next match (F3)"}))
    FindInLog(true);

  // level filter with counts
  if (!m_bLogCountsCached)
  {
    m_uiLogTotalErrors = 0;
    m_uiLogTotalWarnings = 0;
    ShowcaseModel::Diagnostic diag;
    for (const char* szLine : ShowcaseSampleData::kLog)
    {
      if (ShowcaseModel::ParseDiagnostic(szLine, diag))
        ++(diag.m_bError ? m_uiLogTotalErrors : m_uiLogTotalWarnings);
    }
    m_bLogCountsCached = true;
  }
  char szAll[32], szErrors[32], szWarnings[32];
  plUiString8::FormatTo(szAll, "All {}", PLUI_ARRAY_SIZE(ShowcaseSampleData::kLog));
  plUiString8::FormatTo(szErrors, "Errors {}", m_uiLogTotalErrors);
  plUiString8::FormatTo(szWarnings, "Warnings {}", m_uiLogTotalWarnings);
  const plUiStringView levels[] = {szAll, szErrors, szWarnings};
  const float fSegW = plUiMath::Min(300.0f, rect.width - 396.0f - 200.0f);
  m_Ui.Segmented(m_Ui.GetId("LogLevel"), plUiRect(rect.x + 396.0f, y, fSegW, 28.0f), std::span(levels), m_uiLogLevel);

  // copy, clear and follow tail on the right
  const float fRight = rect.x + rect.width;
  if (m_Ui.IconButton(m_Ui.GetId("LogCopy"), plUiRect(fRight - 112.0f - 64.0f, y + 1.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kCopy, .m_sTooltip = "Copy selection (Ctrl+C)"}))
  {
    plUiString sText;
    plUiLogView::GetSelectedText(m_LogFiltered, m_LogState, sText);
    m_Ui.GetPlatformServices().SetClipboardText(sText);
  }
  if (m_Ui.IconButton(m_Ui.GetId("LogClear"), plUiRect(fRight - 112.0f - 34.0f, y + 1.0f, 26.0f, 26.0f), {.m_sIconPath = plUiIcons::kTrash, .m_sTooltip = "Clear output"}))
  {
    m_LogFiltered.Clear();
    m_LogState = plUiLogViewState();
  }
  if (KitToggleButton(m_Ui, m_Ui.GetId("LogFollow"), plUiRect(fRight - 112.0f, y, 112.0f, 28.0f), "Follow tail", m_LogState.m_bFollowTail, plUiIcons::kTail, 8.0f, plUiFontSlot::SemiBold, 12.5f))
  {
    if (m_LogState.m_bFollowTail)
      m_LogState.m_bFollowTail = false;
    else
      plUiLogView::ScrollToEnd(m_LogState);
  }
  m_Ui.Tooltip(m_Ui.GetId("LogFollow"), "Keeps the newest line in view");

  // the log: line numbers, 18 px lines, links and the find highlights
  plUiLogViewOptions options;
  options.m_fFontSize = 12.0f;
  options.m_fLineHeight = 18.0f;
  options.m_fPadding = 12.0f;
  options.m_fPaddingTop = 6.0f;
  options.m_bLineNumbers = true;
  options.m_fGutterWidth = 44.0f;
  options.m_bShowJumpButton = false;
  options.m_OnLink = [this](plUiStringView sPath, std::uint32_t uiLine, std::uint32_t uiColumn)
  {
    m_Showcase.m_Windows.m_sLastResult = plUiString8::Format("Followed the link to {}, line {}", plUiPath::GetFileNameAndExtension(sPath), uiLine);
    PLUI_IGNORE_UNUSED(uiColumn);
  };

  const plUiRect logRect(rect.x, y + 34.0f, rect.width, plUiMath::Max(40.0f, rect.y + rect.height - (y + 34.0f)));
  plUiLogView::Draw(m_Ui, m_Ui.GetId("KitLog"), logRect, m_LogFiltered, m_LogState, options);
}

void TextView::Initialize()
{
  m_TextSingle.SetText("CoastalWeather");
  m_TextSingle.m_uiAnchor = 7;
  m_TextSingle.m_uiCaret = 14;
  m_TextPassword.SetText("low-tide-0613");
  m_TextReadOnly.SetText("readings/exports");
  m_TextDisabled.SetText("Archived");
  m_TextInvalid.SetText("Sea temperature");
  m_TextSearch.SetText("harbour");
  m_LogFind.SetText("warning");

  plUiString sLine;
  for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(ShowcaseSampleData::kLog); ++i)
  {
    ShowcaseModel::ColorizeLogLine(ShowcaseSampleData::kLog[i], i, sLine);
    m_LogAll.AddLine(sLine);
  }
}
