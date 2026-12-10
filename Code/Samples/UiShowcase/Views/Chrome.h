// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiShowcase/Views/ShowcaseView.h>

/// The top bar (logo, view tabs, frame statistics) and the bottom bar (adapter status, theme and accent pickers).
class ShowcaseChrome : public ShowcaseView
{
public:
  using ShowcaseView::ShowcaseView;

  void DrawTopBar(float fWidth);
  void DrawBottomBar(float fWidth, float fHeight);
  void SetAccessOverlay(bool bOn);
  void DrawAccessOverlay(float fWidth, float fHeight);
  plUiColor8 GetAccentSwatchColor(plUiAccent accent) const;

  // Cached chrome metrics and strings, rebuilt only when the font atlas, DPI or adapter changes.
  bool m_bTabWidthsValid = false;
  std::uint32_t m_uiTabWidthsAtlasVersion = 0;
  float m_fTabWidthsDpi = 0.0f;
  float m_fCachedTabWidths[TabCount] = {};
  float m_fCachedTabStripWidth = 0.0f;

  bool m_bAdapterStatusValid = false;
  bool m_bAdapterStatusSoftware = false;
  std::uint32_t m_uiAdapterStatusAtlasVersion = 0;
  float m_fAdapterStatusDpi = 0.0f;
  plUiString m_sAdapterStatus;
  float m_fAdapterStatusWidth = 0.0f;
  bool m_bAccessOverlay = false; ///< F12 or --access-tree: outlines every accessibility node over the page

private:
  void DrawTabStrip(float fStartX);
  void DrawFrameStats(float fWidth);
  void DrawAdapterStatus(float fWidth, float fBarY);
  void DrawThemeSwitch(float fWidth, float fBarY);
  void DrawAccentPicker(float fWidth, float fBarY);
};
