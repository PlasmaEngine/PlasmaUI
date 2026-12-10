// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <deque>
#include <UiBase/UiString.h>
#include <UiWidgets/UiContext.h>

/// \brief The kind of a toast: its icon and accent colour.
enum class plUiToastKind : std::uint8_t
{
  Info,
  Success,
  Warning,
  Error
};

/// \brief One notification of a plUiToastStack.
struct plUiToast
{
  std::uint32_t m_uiId = 0;
  plUiToastKind m_Kind = plUiToastKind::Info;
  plUiString m_sText;
  plUiString m_sAction;            ///< a link after the text, such as "Show". Empty shows none.
  plUiFunction<void()> m_OnAction; ///< runs when the link is clicked; the toast closes then
  float m_fDuration = 5.0f;      ///< seconds it stays up; 0 or less keeps it until it is closed
  float m_fElapsed = 0.0f;       ///< seconds it has been shown without the mouse over it
};

/// \brief App-owned stack of timed notifications ("toasts") shown in the bottom-right corner of an area.
///
/// Show() adds a toast; Draw() draws them every frame, newest at the bottom, and removes the ones whose time ran out.
/// While the mouse is over a toast its time stands still. Each toast has a close button and optionally an action link.
/// Call Draw() after the rest of the main pass, so the toasts are on top of it.
class PLUI_WIDGETS_API plUiToastStack
{
public:
  /// Adds a toast and returns its id. Beyond m_uiMaxCount the oldest toasts are dropped.
  std::uint32_t Show(plUiStringView sText, plUiToastKind kind = plUiToastKind::Info, float fDurationSeconds = 5.0f, plUiStringView sAction = plUiStringView(),
    plUiFunction<void()> onAction = plUiFunction<void()>());

  /// Closes toast uiId. Returns whether it was shown.
  bool Dismiss(std::uint32_t uiId);
  void Clear() { m_Toasts.clear(); }

  std::uint32_t GetCount() const { return m_Toasts.size(); }
  const plUiToast& GetToast(std::uint32_t uiIndex) const { return m_Toasts[uiIndex]; }

  /// Draws the toasts stacked upwards from the bottom-right corner of area, advances their timers and removes the
  /// expired ones; it asks the host for a redraw when the next one expires. Returns the id of the toast whose action
  /// link was clicked this frame (its m_OnAction has run and it is closed), or 0.
  std::uint32_t Draw(plUiContext& ref_ui, const plUiRect& area);

  /// The height Draw() gives a toast showing sText (with sAction) at the current width.
  float MeasureToastHeight(const plUiContext& ui, plUiStringView sText, plUiStringView sAction) const;

  std::uint32_t m_uiMaxCount = 4;
  float m_fWidth = 360.0f;  ///< of each toast
  float m_fMargin = 16.0f;  ///< from the area's right and bottom edges
  float m_fSpacing = 8.0f;  ///< between toasts

private:
  std::deque<plUiToast> m_Toasts;
  std::uint32_t m_uiNextId = 1;
  float m_fLastTime = -1.0f;
};
