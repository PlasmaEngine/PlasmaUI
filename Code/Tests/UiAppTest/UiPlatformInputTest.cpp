// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>

#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_WINDOWS

#  include <UiBase/UiWindows.h>
#  include <UiPlatformWin32/UiPlatformShell.h>
#  include <UiPlatformWin32/UiPlatformWindow.h>

#  include <imm.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(UiPlatform);

PLUI_CREATE_SIMPLE_TEST(UiPlatform, KeyMappingIsComplete)
{
  // Every key has a virtual key that maps back to it.
  for (std::uint32_t k = static_cast<std::uint32_t>(plUiKey::None) + 1; k < static_cast<std::uint32_t>(plUiKey::Count); ++k)
  {
    const plUiKey key = static_cast<plUiKey>(k);
    const std::uint32_t uiVk = plUiPlatformWin32Window::GetVirtualKey(key);
    PLUI_TEST_BOOL_MSG(uiVk != 0, "plUiKey {} has no virtual key", k);
    PLUI_TEST_BOOL_MSG(plUiPlatformWin32Window::TranslateVirtualKey(uiVk) == key, "plUiKey {} does not round-trip", k);
  }

  PLUI_TEST_INT(plUiPlatformWin32Window::GetVirtualKey(plUiKey::None), 0);
  PLUI_TEST_INT(plUiPlatformWin32Window::GetVirtualKey(plUiKey::Count), 0);

  // A few fixed Win32 codes: 'A', '7', VK_F1, VK_F12, VK_PRIOR, VK_NEXT, VK_INSERT, VK_PAUSE, VK_OEM_2.
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x41) == plUiKey::A);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x37) == plUiKey::Key7);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x70) == plUiKey::F1);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x7B) == plUiKey::F12);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x21) == plUiKey::PageUp);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x22) == plUiKey::PageDown);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x2D) == plUiKey::Insert);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x13) == plUiKey::Pause);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0xBF) == plUiKey::Slash);

  // The numeric keypad digits are aliases of the digit keys; Shift, Ctrl and Alt are modifiers, not keys.
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x63) == plUiKey::Key3);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x10) == plUiKey::None);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x11) == plUiKey::None);
  PLUI_TEST_BOOL(plUiPlatformWin32Window::TranslateVirtualKey(0x12) == plUiKey::None);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, WheelToLogicalPixels)
{
  // One notch away from the user, three lines per notch, 40 px per line.
  PLUI_TEST_FLOAT(plUiPlatformWin32Window::WheelDeltaToLogicalPixels(120, 3, 500.0f), 120.0f, 0.001f);
  PLUI_TEST_FLOAT(plUiPlatformWin32Window::WheelDeltaToLogicalPixels(-120, 3, 500.0f), -120.0f, 0.001f);

  // Precision touchpads send fractions of a notch.
  PLUI_TEST_FLOAT(plUiPlatformWin32Window::WheelDeltaToLogicalPixels(30, 3, 500.0f), 30.0f, 0.001f);
  PLUI_TEST_FLOAT(plUiPlatformWin32Window::WheelDeltaToLogicalPixels(120, 1, 500.0f), 40.0f, 0.001f);

  // WHEEL_PAGESCROLL scrolls a page per notch.
  PLUI_TEST_FLOAT(plUiPlatformWin32Window::WheelDeltaToLogicalPixels(-240, 0xFFFFFFFF, 500.0f), -1000.0f, 0.001f);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, Utf16Joining)
{
  std::uint16_t uiPending = 0;
  std::uint32_t uiCodePoint = 0;

  PLUI_TEST_BOOL(plUiPlatformWin32Window::JoinUtf16(uiPending, 'a', uiCodePoint));
  PLUI_TEST_INT(uiCodePoint, 'a');

  PLUI_TEST_BOOL(plUiPlatformWin32Window::JoinUtf16(uiPending, 0x00E9, uiCodePoint));
  PLUI_TEST_INT(uiCodePoint, 0x00E9);

  // U+1F600 arrives as the surrogate pair D83D DE00.
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0xD83D, uiCodePoint));
  PLUI_TEST_BOOL(plUiPlatformWin32Window::JoinUtf16(uiPending, 0xDE00, uiCodePoint));
  PLUI_TEST_INT(uiCodePoint, 0x1F600);
  PLUI_TEST_INT(uiPending, 0);

  // A lone low surrogate and control characters are dropped.
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0xDE00, uiCodePoint));
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0x08, uiCodePoint));  // backspace
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0x0D, uiCodePoint));  // return
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0x1B, uiCodePoint));  // escape
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0x7F, uiCodePoint));  // delete
  PLUI_TEST_BOOL(!plUiPlatformWin32Window::JoinUtf16(uiPending, 0x01, uiCodePoint));  // Ctrl+A
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, ClickCount)
{
  const plUiVec2 vMax(2.0f, 2.0f);
  const plUiVec2 vNear(1.0f, 0.0f);
  const plUiVec2 vFar(10.0f, 0.0f);

  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(0, false, 0, 500, vNear, vMax), 1);
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(1, true, 200, 500, vNear, vMax), 2);
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(2, true, 200, 500, vNear, vMax), 3);

  // After a triple click the next press starts over.
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(3, true, 200, 500, vNear, vMax), 1);

  // Too slow, too far or another button starts over.
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(1, true, 600, 500, vNear, vMax), 1);
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(1, true, 200, 500, vFar, vMax), 1);
  PLUI_TEST_INT(plUiPlatformWin32Window::NextClickCount(1, false, 200, 500, vNear, vMax), 1);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, SystemThemeAndAttention)
{
  // A theme switch counts as an event, so an idle app wakes up and redraws in the new colours.
  plUiWindowEvents events;
  PLUI_TEST_BOOL(!events.HasEvents());
  events.m_bSystemThemeChanged = true;
  PLUI_TEST_BOOL(events.HasEvents());

  // The query reads the user's setting without failing; either answer is valid on a test machine.
  const bool bLight = plUiPlatformShell::IsSystemLightTheme();
  PLUI_TEST_BOOL(bLight == plUiPlatformShell::IsSystemLightTheme());

  // Without a window, asking for attention does nothing.
  plUiPlatformWin32Window window;
  window.RequestAttention();
  window.CancelAttention();
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, ImeCompositionConversion)
{
  // ATTR_INPUT 0, ATTR_TARGET_CONVERTED 1, ATTR_CONVERTED 2, ATTR_TARGET_NOTCONVERTED 3
  plUiImeComposition c;

  // "\u65E5\u672C" (two 3-byte characters), cursor after the first, the second is the converted target
  {
    const std::uint16_t text[] = {0x65E5, 0x672C};
    const std::uint8_t attrs[] = {2, 1};
    plUiPlatformWin32Window::ConvertImeComposition(text, 1, attrs, c);
    PLUI_TEST_STRING(c.m_sText, "\xE6\x97\xA5\xE6\x9C\xAC");
    PLUI_TEST_INT(c.m_uiCaret, 3);
    PLUI_TEST_INT(c.m_uiTargetStart, 3);
    PLUI_TEST_INT(c.m_uiTargetEnd, 6);
    PLUI_TEST_BOOL(c.IsActive());
  }

  // a surrogate pair (U+1F600) is one 4-byte character; indices inside it land on its end
  {
    const std::uint16_t text[] = {'a', 0xD83D, 0xDE00, 'b'};
    const std::uint8_t attrs[] = {0, 3, 3, 0};
    plUiPlatformWin32Window::ConvertImeComposition(text, 2, attrs, c);
    PLUI_TEST_INT(c.m_sText.size(), 6);
    PLUI_TEST_INT(c.m_uiCaret, 5);
    PLUI_TEST_INT(c.m_uiTargetStart, 1);
    PLUI_TEST_INT(c.m_uiTargetEnd, 5);
  }

  // a lone surrogate becomes U+FFFD; out-of-range cursors are clamped; no target without target attributes
  {
    const std::uint16_t text[] = {0xDC00, 'x'};
    plUiPlatformWin32Window::ConvertImeComposition(text, 99, {}, c);
    PLUI_TEST_STRING(c.m_sText, "\xEF\xBF\xBDx");
    PLUI_TEST_INT(c.m_uiCaret, 4);
    PLUI_TEST_INT(c.m_uiTargetStart, 0);
    PLUI_TEST_INT(c.m_uiTargetEnd, 0);

    plUiPlatformWin32Window::ConvertImeComposition(text, -5, {}, c);
    PLUI_TEST_INT(c.m_uiCaret, 0);
  }

  // an empty composition ends it
  plUiPlatformWin32Window::ConvertImeComposition({}, 0, {}, c);
  PLUI_TEST_BOOL(!c.IsActive());

  // a composition change wakes the app like any other input
  plUiWindowEvents events;
  events.m_Input.m_bImeChanged = true;
  PLUI_TEST_BOOL(events.HasEvents());
  events.m_Input.ClearFrameTransient();
  PLUI_TEST_BOOL(!events.HasEvents());

  // without a window, text input requests are accepted and do nothing
  plUiPlatformWin32Window window;
  plUiTextInputRequest request;
  request.m_bActive = true;
  request.m_bAllowIme = true;
  window.SetTextInput(request);
}

PLUI_CREATE_SIMPLE_TEST(UiPlatform, DpiChangeMovesToTheNewScale)
{
  // A hidden window gets the message Windows sends when it moves to a monitor with another scale.
  plUiWindowDesc desc;
  desc.m_sTitle = "DPI test";
  desc.m_bVisible = false;
  plUiPlatformWin32Window window;
  if (!PLUI_TEST_BOOL(window.Create(desc).Succeeded()))
    return;

  HWND hWnd = static_cast<HWND>(window.GetNativeHandle());
  const float fOldScale = window.GetDpiScale();
  plUiWindowEvents events;
  window.CollectEvents(events);

  // A field with the IME on places the composition window at its caret, in physical pixels.
  plUiTextInputRequest request;
  request.m_bActive = true;
  request.m_bAllowIme = true;
  request.m_CaretRect = plUiRect(100.0f, 40.0f, 2.0f, 16.0f);
  window.SetTextInput(request);

  auto compositionPoint = [&](POINT& out_point)
  {
    HIMC hImc = ::ImmGetContext(hWnd);
    if (hImc == nullptr)
      return false;
    COMPOSITIONFORM form = {};
    const bool bOk = ::ImmGetCompositionWindow(hImc, &form) != FALSE;
    out_point = form.ptCurrentPos;
    ::ImmReleaseContext(hWnd, hImc);
    return bOk;
  };

  POINT before = {};
  const bool bHasIme = compositionPoint(before);
  if (bHasIme)
    PLUI_TEST_INT(before.x, static_cast<LONG>(100.0f * fOldScale));

  // Double the DPI; Windows suggests a rectangle twice the size.
  const UINT uiNewDpi = static_cast<UINT>(fOldScale * USER_DEFAULT_SCREEN_DPI * 2.0f + 0.5f);
  RECT windowRect = {};
  ::GetWindowRect(hWnd, &windowRect);
  RECT suggested = {windowRect.left, windowRect.top, windowRect.left + (windowRect.right - windowRect.left) * 2, windowRect.top + (windowRect.bottom - windowRect.top) * 2};
  ::SendMessageW(hWnd, WM_DPICHANGED, MAKEWPARAM(uiNewDpi, uiNewDpi), reinterpret_cast<LPARAM>(&suggested));

  window.CollectEvents(events);
  PLUI_TEST_BOOL(events.m_bDpiChanged);
  PLUI_TEST_FLOAT(events.m_Input.m_fDpiScale, fOldScale * 2.0f, 0.01f);
  PLUI_TEST_FLOAT(events.m_Input.m_fDpiScale, fOldScale * 2.0f, 0.01f);
  PLUI_TEST_FLOAT(window.GetDpiScale(), fOldScale * 2.0f, 0.01f);

  // The app sends the same logical request again; the composition window must follow the new scale.
  window.SetTextInput(request);
  POINT after = {};
  if (bHasIme && compositionPoint(after))
    PLUI_TEST_INT(after.x, static_cast<LONG>(100.0f * fOldScale * 2.0f));

  // The same DPI again is not a change.
  ::SendMessageW(hWnd, WM_DPICHANGED, MAKEWPARAM(uiNewDpi, uiNewDpi), reinterpret_cast<LPARAM>(&suggested));
  window.CollectEvents(events);
  PLUI_TEST_BOOL(!events.m_bDpiChanged);

  window.Destroy();
}

#endif
