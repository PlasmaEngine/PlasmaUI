// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/Font/UiFontData.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiTheme.h>

/// \brief Drives a plUiContext headlessly: a synthetic font, scripted input and one plUiDrawOutput per frame.
///
/// Usage: set up Input (or call the helpers), then Frame([&](plUiContext& ui) { ... widget calls ... }).
/// Transient input (presses, keys, typed text) is cleared after every frame; held buttons and the mouse position stay.
class plUiWidgetsTestHarness : public plUiPlatformServices
{
public:
  plUiWidgetsTestHarness(float fWidth = 800.0f, float fHeight = 600.0f)
    : m_vSize(fWidth, fHeight)
  {
    m_Font.SetDescriptor(MakeFontDescriptor());
    for (std::uint32_t i = 0; i < (std::uint32_t)plUiFontSlot::Count; ++i)
      m_Ui.SetFont((plUiFontSlot)i, &m_Font, 1);
    m_Ui.SetPlatformServices(this);
  }

  template <typename FUNC>
  void Frame(FUNC func)
  {
    m_Output.Clear();
    m_Builder.Begin(m_Output, plUiRectU32(0, 0, (std::uint32_t)m_vSize.x, (std::uint32_t)m_vSize.y));
    m_Ui.BeginFrame(m_Builder, m_Theme, Input, m_fTime);
    func(m_Ui);
    m_Ui.EndFrame();
    m_fTime += 1.0f / 60.0f;
    Input.ClearFrameTransient();
  }

  // --- scripted input ---
  void MoveMouse(const plUiVec2& vPos) { Input.m_vMousePos = vPos; }
  void Press(plUiMouseButton button = plUiMouseButton::Left, std::uint8_t uiClicks = 1)
  {
    Input.m_ButtonDown[(int)button] = true;
    Input.m_ButtonPressed[(int)button] = true;
    if (button == plUiMouseButton::Left)
      Input.m_uiClickCount = uiClicks;
  }
  void Release(plUiMouseButton button = plUiMouseButton::Left)
  {
    Input.m_ButtonDown[(int)button] = false;
    Input.m_ButtonReleased[(int)button] = true;
  }
  void Key(plUiKey key, bool bCtrl = false, bool bShift = false, bool bAlt = false)
  {
    plUiKeyEvent& e = Input.m_KeyEvents.emplace_back();
    e.m_Key = key;
    e.m_Modifiers.m_bCtrl = bCtrl;
    e.m_Modifiers.m_bShift = bShift;
    e.m_Modifiers.m_bAlt = bAlt;
    Input.m_Modifiers = e.m_Modifiers;
  }
  void Type(plUiStringView sText)
  {
    for (const char32_t cChar : plUiUtf8::Characters(sText))
      Input.m_TypedChars.push_back(cChar);
  }

  /// Runs frames that click at vPos: press, then release.
  template <typename FUNC>
  void Click(const plUiVec2& vPos, FUNC func, plUiMouseButton button = plUiMouseButton::Left)
  {
    MoveMouse(vPos);
    Press(button);
    Frame(func);
    Release(button);
    Frame(func);
  }

  // --- plUiPlatformServices ---
  bool GetClipboardText(plUiString& out_sText) override
  {
    out_sText = Clipboard;
    return !Clipboard.empty();
  }
  bool SetClipboardText(plUiStringView sText) override
  {
    Clipboard = sText;
    return true;
  }
  void RequestRedraw(float fDelaySeconds) override
  {
    ++RedrawRequests;
    PLUI_IGNORE_UNUSED(fDelaySeconds);
  }

  plUiInputState Input;
  plUiString Clipboard;
  std::uint32_t RedrawRequests = 0;

  plUiContext& Ui() { return m_Ui; }
  const plUiDrawOutput& Output() const { return m_Output; }

  /// The builder the last frame drew into, for code that draws after plUiContext::EndFrame(), such as a debug overlay.
  plUiDrawBuilder& Builder() { return m_Builder; }
  const plUiTheme& GetTheme() const { return m_Theme; }
  void SetTheme(const plUiTheme& theme) { m_Theme = theme; }
  const plUiFontData& Font() const { return m_Font; }

  /// The accessibility tree the last frame published, as plUiAccessFrame::Dump() writes it.
  plUiString DumpAccessTree(bool bBounds = false) const
  {
    plUiString s;
    m_Ui.GetAccessTree().GetPublished().Dump(s, bBounds);
    return s;
  }

  /// Every glyph advances 8 px at size 16 (spaces 4 px), so text widths are easy to compute in tests.
  static plUiFontResourceDescriptor MakeFontDescriptor()
  {
    plUiFontResourceDescriptor desc;
    desc.m_fBaseSize = 16.0f;
    desc.m_fAscent = 12.0f;
    desc.m_fDescent = -4.0f;
    desc.m_fLineGap = 0.0f;
    desc.m_fSdfSpread = 4.0f;
    desc.m_uiAtlasWidth = 64;
    desc.m_uiAtlasHeight = 64;
    desc.m_AtlasData.resize(64 * 64, 128);
    for (std::uint32_t c = 32; c < 127; ++c)
    {
      plUiFontGlyph glyph;
      glyph.m_uiCodepoint = c;
      glyph.m_vAtlasPos = plUiVec2U32(0, 0);
      glyph.m_vAtlasSize = (c == ' ') ? plUiVec2U32::MakeZero() : plUiVec2U32(6, 10);
      glyph.m_vBearing = plUiVec2(1.0f, 10.0f);
      glyph.m_fAdvance = (c == ' ') ? 4.0f : 8.0f;
      desc.m_Glyphs.push_back(glyph);
    }
    return desc;
  }

private:
  plUiVec2 m_vSize;
  plUiFontData m_Font;
  plUiTheme m_Theme;
  plUiContext m_Ui;
  plUiDrawBuilder m_Builder;
  plUiDrawOutput m_Output;
  float m_fTime = 0.0f;
};
