// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiWidgets/UiLogView.h>
#include <UiWidgets/UiTextEdit.h>
#include <UiShowcase/Views/ShowcaseView.h>

/// Text: every mode of the single-line text edit, a code editor specimen, spin boxes in a form layout and the log view
/// with find, level filter and follow tail. Three columns of equal width sit above the log, which takes the spare height.
class TextView : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  /// Fills the fields and the log with the sample text.
  void Initialize();
  void Draw(const plUiRect& area);

  // Page state
  plUiTextEditState m_TextSingle;
  plUiTextEditState m_TextPlaceholder;
  plUiTextEditState m_TextPassword;
  plUiTextEditState m_TextReadOnly;
  plUiTextEditState m_TextDisabled;
  plUiTextEditState m_TextInvalid;
  plUiTextEditState m_TextSearch;
  bool m_bShowPassword = false;
  bool m_bTextFocusSeeded = false;
  bool m_bWrap = true;
  plUiSpinBoxState m_SpinJobs;
  plUiSpinBoxState m_SpinTimeout;
  plUiSpinBoxState m_SpinUnity;
  plUiSpinBoxState m_SpinCache;
  plUiSpinBoxState m_SpinRetries;
  std::int32_t m_iMaxJobs = 16;
  double m_fTimeout = 2.5;
  std::int32_t m_iUnityFiles = 24;
  std::int32_t m_iCacheLimit = 64;
  std::int32_t m_iRetries = 0;
  std::uint32_t m_uiExecutor = 2;
  bool m_bStopOnError = true;
  plUiLogBuffer m_LogAll;      ///< the 60 sample lines
  plUiLogBuffer m_LogFiltered; ///< what the level filter shows
  plUiLogViewState m_LogState;
  plUiTextEditState m_LogFind;
  std::uint32_t m_uiLogLevel = 0;
  std::uint32_t m_uiShownLogLevel = 0xFFFFFFFF;
  std::uint32_t m_uiLogMatch = 0;   ///< 1-based current match, 0 for none
  std::uint32_t m_uiLogMatchCount = 0;
  bool m_bTextSearchCacheValid = false;
  plUiString m_sTextSearchCachedQuery;
  std::uint32_t m_uiTextSearchResultCount = 0;
  bool m_bLogCountsCached = false;
  std::uint32_t m_uiLogTotalErrors = 0;
  std::uint32_t m_uiLogTotalWarnings = 0;

private:
  void DrawTextFields(float x, float y);
  void DrawTextEditor(float x, float y, float fBottom);
  void DrawSpinForm(float x, float y);
  void DrawLogSection(const plUiRect& rect);
  void RefreshLogFilter();
  void FindInLog(bool bForward);
};
