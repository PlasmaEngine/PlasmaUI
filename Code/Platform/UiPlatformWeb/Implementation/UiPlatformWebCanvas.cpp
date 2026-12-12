// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiPlatformWeb/UiPlatformWebCanvas.h>

#include <UiBase/UiLog.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiString.h>
#include <UiBase/UiLock.h>

#include <cstdlib>
#include <emscripten/emscripten.h>

// UiPlatformWeb.lib.js
extern "C"
{
  int plUiWeb_Install(const char* szSelector);
  void plUiWeb_Uninstall();
  void plUiWeb_RequestFrame(double fDelayMs);
  void plUiWeb_SetCursor(int iCursor);
  void plUiWeb_SetTextInput(int iActive, int iAllowIme, double fX, double fY, double fWidth, double fHeight);
  void plUiWeb_SetTitle(const char* szTitle);
  int plUiWeb_IsHidden();
  int plUiWeb_WriteClipboard(const char* szText);
  void plUiWeb_ReportFatalError(const char* szMessage);
  char* plUiWeb_ReadClipboard();
  void plUiWeb_AccessInstall();
  void plUiWeb_AccessUninstall();
  void plUiWeb_AccessSync(const char* szJson);
}

plUiPlatformWebCanvas* plUiPlatformWebCanvas::s_pInstance = nullptr;

namespace
{
  struct KeyByCode
  {
    const char* m_szCode;
    plUiKey m_Key;
  };

  // Physical keys by KeyboardEvent.code. Letters and digits are matched by KeyboardEvent.key first.
  constexpr KeyByCode kKeysByCode[] = {
    {"Escape", plUiKey::Escape},
    {"Enter", plUiKey::Enter},
    {"NumpadEnter", plUiKey::Enter},
    {"Tab", plUiKey::Tab},
    {"Backspace", plUiKey::Backspace},
    {"Delete", plUiKey::Delete},
    {"Insert", plUiKey::Insert},
    {"Space", plUiKey::Space},
    {"ArrowLeft", plUiKey::Left},
    {"ArrowRight", plUiKey::Right},
    {"ArrowUp", plUiKey::Up},
    {"ArrowDown", plUiKey::Down},
    {"Home", plUiKey::Home},
    {"End", plUiKey::End},
    {"PageUp", plUiKey::PageUp},
    {"PageDown", plUiKey::PageDown},
    {"F1", plUiKey::F1},
    {"F2", plUiKey::F2},
    {"F3", plUiKey::F3},
    {"F4", plUiKey::F4},
    {"F5", plUiKey::F5},
    {"F6", plUiKey::F6},
    {"F7", plUiKey::F7},
    {"F8", plUiKey::F8},
    {"F9", plUiKey::F9},
    {"F10", plUiKey::F10},
    {"F11", plUiKey::F11},
    {"F12", plUiKey::F12},
    {"Minus", plUiKey::Minus},
    {"NumpadSubtract", plUiKey::Minus},
    {"Equal", plUiKey::Equals},
    {"Comma", plUiKey::Comma},
    {"Period", plUiKey::Period},
    {"Slash", plUiKey::Slash},
    {"NumpadDivide", plUiKey::Slash},
    {"Pause", plUiKey::Pause},
    {"Backquote", plUiKey::Grave},
  };
} // namespace

// --- Exported to the DOM event handlers ---

extern "C"
{
  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnMouseMove(double fX, double fY)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnMouseMove(static_cast<float>(fX), static_cast<float>(fY));
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnMouseButton(int iButton, int iDown, int iClicks, double fX, double fY, int iModifiers)
  {
    plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance();
    if (pHost != nullptr && iButton >= 0 && iButton < static_cast<int>(plUiMouseButton::Count))
      pHost->OnMouseButton(static_cast<plUiMouseButton>(iButton), iDown != 0, iClicks, static_cast<float>(fX), static_cast<float>(fY), static_cast<std::uint32_t>(iModifiers));
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnMouseLeave()
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnMouseLeave();
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnWheel(double fDeltaX, double fDeltaY, int iDeltaMode)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnWheel(fDeltaX, fDeltaY, iDeltaMode);
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnKey(const char* szKey, const char* szCode, int iDown, int iRepeat, int iModifiers)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnKey(szKey, szCode, iDown != 0, iRepeat != 0, static_cast<std::uint32_t>(iModifiers));
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnChar(int iCodePoint)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnChar(static_cast<std::uint32_t>(iCodePoint));
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnComposition(const char* szText, int iCaret)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnComposition(szText, static_cast<std::uint32_t>(plUiMath::Max(iCaret, 0)));
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnFocus(int iFocused)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnFocus(iFocused != 0);
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnResize(double fCssWidth, double fCssHeight, double fDevicePixelRatio)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnResize(fCssWidth, fCssHeight, fDevicePixelRatio);
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnPaste(const char* szText)
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnPaste(szText);
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnSystemTheme()
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnSystemThemeChanged();
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnFrame()
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnFrame();
  }

  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnAccessActivate()
  {
    if (plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance())
      pHost->OnAccessActivate();
  }

  /// A screen reader acted on a mirror element. iAction is one plUiAccessAction bit; szValue is the text of SetValue;
  /// iSelStart and iSelEnd are UTF-16 offsets into it for SetTextSelection.
  EMSCRIPTEN_KEEPALIVE void plUiWeb_OnAccessAction(double fId, int iAction, const char* szValue, double fNumber, int iHasNumber, int iSelStart, int iSelEnd)
  {
    plUiPlatformWebCanvas* pHost = plUiPlatformWebCanvas::GetInstance();
    if (pHost == nullptr)
      return;

    plUiAccessRequest r;
    r.m_Id = static_cast<plUiId>(fId);
    r.m_Action = static_cast<plUiAccessAction::Enum>(iAction);
    r.m_sValue = szValue;
    r.m_fValue = fNumber;
    r.m_bHasNumber = iHasNumber != 0;
    r.m_iSelStart = iSelStart;
    r.m_iSelEnd = iSelEnd;
    pHost->OnAccessRequest(r);
  }
}

// --- plUiPlatformWebCanvas ---

plUiPlatformWebCanvas::plUiPlatformWebCanvas() = default;

plUiPlatformWebCanvas::~plUiPlatformWebCanvas()
{
  Destroy();
}

plUiResult plUiPlatformWebCanvas::Create(const plUiWindowDesc& desc, plUiStringView sCanvasSelector)
{
  if (m_bCreated)
    return PLUI_FAILURE;

  if (s_pInstance != nullptr)
  {
    plUiLog::Error("plUiPlatformWebCanvas: Only one canvas host can exist at a time.");
    return PLUI_FAILURE;
  }

  m_sSelector = sCanvasSelector;
  s_pInstance = this;

  if (plUiWeb_Install(m_sSelector.c_str()) == 0)
  {
    plUiLog::Error("plUiPlatformWebCanvas: The page has no canvas '{}'.", m_sSelector);
    s_pInstance = nullptr;
    return PLUI_FAILURE;
  }

  m_bCreated = true;
  m_bRunning = true;
  SetTitle(desc.m_sTitle);

  // plUiWeb_Install reported the canvas size, which counts as a resize the owner has not seen yet.
  m_Pending.m_bPaintRequested = true;
  return PLUI_SUCCESS;
}

void plUiPlatformWebCanvas::Destroy()
{
  if (!m_bCreated)
    return;

  if (m_pAccessTree != nullptr)
    plUiWeb_AccessUninstall();
  m_pAccessTree = nullptr;
  m_bAccessActive = false;
  m_OnAccessActivate = {};
  m_OnAccessWake = {};

  plUiWeb_Uninstall();
  m_bCreated = false;
  m_bRunning = false;
  m_OnFrame = {};
  m_OnLiveRender = {};

  if (s_pInstance == this)
    s_pInstance = nullptr;
}

bool plUiPlatformWebCanvas::DispatchMessages()
{
  return IsOpen();
}

bool plUiPlatformWebCanvas::PumpEvents(plUiWindowEvents& out_events)
{
  CollectEvents(out_events);
  return IsOpen();
}

void plUiPlatformWebCanvas::CollectEvents(plUiWindowEvents& out_events)
{
  m_Pending.m_Input.m_fDpiScale = m_fDpiScale;
  PLUI_SUPPRESS_DEPRECATED_BEGIN
  m_Pending.m_fDpiScale = m_fDpiScale; // the deprecated copy, until it goes
  PLUI_SUPPRESS_DEPRECATED_END
  out_events = m_Pending;

  // Held state (buttons down, modifiers, position, focus) carries over; everything that happened is cleared.
  m_Pending.m_Input.ClearFrameTransient();
  m_Pending.m_bMouseMoved = false;
  m_Pending.m_bResized = false;
  m_Pending.m_bDpiChanged = false;
  m_Pending.m_bFocusChanged = false;
  m_Pending.m_bPaintRequested = false;
  m_Pending.m_bSystemThemeChanged = false;
}

bool plUiPlatformWebCanvas::WaitForEvents(plUiDuration timeout)
{
  PLUI_IGNORE_UNUSED(timeout);
  return false;
}

void plUiPlatformWebCanvas::RequestFrame(plUiDuration delay)
{
  if (!m_bCreated)
    return;

  plUiWeb_RequestFrame(delay > plUiDuration::zero() ? plUiTime::ToMilliseconds(delay) : 0.0);
}

void plUiPlatformWebCanvas::RequestClose()
{
  m_bRunning = false;
  Wake();
}

void plUiPlatformWebCanvas::Show(bool bMaximized)
{
  PLUI_IGNORE_UNUSED(bMaximized);
  Wake();
}

void plUiPlatformWebCanvas::SetTitle(plUiStringView sTitle)
{
  plUiWeb_SetTitle(plUiString(sTitle).c_str());
}

plUiResult plUiPlatformWebCanvas::SetIconFromFile(plUiStringView sIcoPath)
{
  PLUI_IGNORE_UNUSED(sIcoPath);
  return PLUI_FAILURE;
}

plUiResult plUiPlatformWebCanvas::SetIconFromResource(std::uint32_t uiResourceId)
{
  PLUI_IGNORE_UNUSED(uiResourceId);
  return PLUI_FAILURE;
}

bool plUiPlatformWebCanvas::IsMinimized() const
{
  return m_bCreated && plUiWeb_IsHidden() != 0;
}

bool plUiPlatformWebCanvas::GetPlacement(plUiWindowPlacement& out_placement) const
{
  PLUI_IGNORE_UNUSED(out_placement);
  return false;
}

plUiResult plUiPlatformWebCanvas::SetPlacement(const plUiWindowPlacement& placement)
{
  PLUI_IGNORE_UNUSED(placement);
  return PLUI_FAILURE;
}

void plUiPlatformWebCanvas::SetCursor(plUiCursor cursor)
{
  if (!m_bCreated || cursor == m_CurrentCursor)
    return;

  m_CurrentCursor = cursor;
  plUiWeb_SetCursor(static_cast<int>(cursor));
}

bool plUiPlatformWebCanvas::GetClipboardText(plUiString& out_sText)
{
  char* szText = plUiWeb_ReadClipboard();
  out_sText = szText != nullptr ? szText : "";
  free(szText);
  return !out_sText.empty();
}

bool plUiPlatformWebCanvas::SetClipboardText(plUiStringView sText)
{
  return plUiWeb_WriteClipboard(plUiString(sText).c_str()) != 0;
}

void plUiPlatformWebCanvas::ReportFatalError(plUiStringView sMessage)
{
  plUiWeb_ReportFatalError(plUiString(sMessage).c_str());
}

plUiKey plUiPlatformWebCanvas::TranslateKey(plUiStringView sKey, plUiStringView sCode)
{
  // A single letter or digit names the key as the layout prints it, like the virtual keys Windows sends.
  if (sKey.size() == 1)
  {
    const char c = *sKey.data();
    if (c >= 'a' && c <= 'z')
      return static_cast<plUiKey>(static_cast<int>(plUiKey::A) + (c - 'a'));
    if (c >= 'A' && c <= 'Z')
      return static_cast<plUiKey>(static_cast<int>(plUiKey::A) + (c - 'A'));
    if (c >= '0' && c <= '9' && !sCode.starts_with("Numpad"))
      return static_cast<plUiKey>(static_cast<int>(plUiKey::Key0) + (c - '0'));
  }

  // Letters and digits typed through another layout's characters still map by their physical key.
  if (sCode.starts_with("Key") && sCode.size() == 4)
  {
    const char c = sCode.data()[3];
    if (c >= 'A' && c <= 'Z')
      return static_cast<plUiKey>(static_cast<int>(plUiKey::A) + (c - 'A'));
  }
  if (sCode.starts_with("Digit") && sCode.size() == 6)
  {
    const char c = sCode.data()[5];
    if (c >= '0' && c <= '9')
      return static_cast<plUiKey>(static_cast<int>(plUiKey::Key0) + (c - '0'));
  }

  for (const KeyByCode& entry : kKeysByCode)
  {
    if (sCode == entry.m_szCode)
      return entry.m_Key;
  }

  return plUiKey::None;
}

float plUiPlatformWebCanvas::WheelDeltaToLogicalPixels(double fDelta, std::int32_t iDeltaMode, float fPagePixels)
{
  switch (iDeltaMode)
  {
    case 1:
      return static_cast<float>(fDelta) * kWheelLinePixels;
    case 2:
      return static_cast<float>(fDelta) * fPagePixels;
    default:
      return static_cast<float>(fDelta);
  }
}

std::uint8_t plUiPlatformWebCanvas::ClickCountFromDetail(std::int32_t iDetail)
{
  if (iDetail <= 0)
    return 1;

  return static_cast<std::uint8_t>(((iDetail - 1) % 3) + 1);
}

void plUiPlatformWebCanvas::SetModifiers(std::uint32_t uiModifiers)
{
  plUiModifiers& mods = m_Pending.m_Input.m_Modifiers;
  mods.m_bCtrl = (uiModifiers & 1) != 0;
  mods.m_bShift = (uiModifiers & 2) != 0;
  mods.m_bAlt = (uiModifiers & 4) != 0;
}

void plUiPlatformWebCanvas::ReleaseAllButtons()
{
  plUiInputState& input = m_Pending.m_Input;
  for (int i = 0; i < static_cast<int>(plUiMouseButton::Count); ++i)
  {
    if (input.m_ButtonDown[i])
    {
      input.m_ButtonDown[i] = false;
      input.m_ButtonReleased[i] = true;
    }
  }
}

void plUiPlatformWebCanvas::OnMouseMove(float fX, float fY)
{
  const plUiVec2 vPos(fX, fY);
  if (vPos != m_Pending.m_Input.m_vMousePos)
  {
    m_Pending.m_Input.m_vMousePos = vPos;
    m_Pending.m_bMouseMoved = true;
    Wake();
  }
}

void plUiPlatformWebCanvas::OnMouseButton(plUiMouseButton button, bool bDown, std::int32_t iClicks, float fX, float fY, std::uint32_t uiModifiers)
{
  plUiInputState& input = m_Pending.m_Input;
  const int iButton = static_cast<int>(button);

  const plUiVec2 vPos(fX, fY);
  if (vPos != input.m_vMousePos)
  {
    input.m_vMousePos = vPos;
    m_Pending.m_bMouseMoved = true;
  }

  SetModifiers(uiModifiers);
  m_bAltAlone = false;

  if (bDown)
  {
    input.m_ButtonDown[iButton] = true;
    input.m_ButtonPressed[iButton] = true;
    input.m_uiClickCount = ClickCountFromDetail(iClicks);
  }
  else if (input.m_ButtonDown[iButton])
  {
    input.m_ButtonDown[iButton] = false;
    input.m_ButtonReleased[iButton] = true;
  }

  Wake();
}

void plUiPlatformWebCanvas::OnMouseLeave()
{
  // Like Windows' WM_MOUSELEAVE: hover ends when the pointer leaves the canvas without a button held.
  m_Pending.m_Input.m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
  m_Pending.m_bMouseMoved = true;
  Wake();
}

void plUiPlatformWebCanvas::OnWheel(double fDeltaX, double fDeltaY, std::int32_t iDeltaMode)
{
  // DOM deltas are positive towards the user and to the right; the UI's y is positive away from the user.
  const float fPageW = m_ClientSize.width / m_fDpiScale;
  const float fPageH = m_ClientSize.height / m_fDpiScale;
  m_Pending.m_Input.m_vWheel.x += WheelDeltaToLogicalPixels(fDeltaX, iDeltaMode, fPageW);
  m_Pending.m_Input.m_vWheel.y -= WheelDeltaToLogicalPixels(fDeltaY, iDeltaMode, fPageH);
  Wake();
}

void plUiPlatformWebCanvas::OnKey(plUiStringView sKey, plUiStringView sCode, bool bDown, bool bRepeat, std::uint32_t uiModifiers)
{
  plUiInputState& input = m_Pending.m_Input;
  SetModifiers(uiModifiers);

  const bool bIsAlt = sKey == "Alt" || sKey == "AltGraph";
  if (bIsAlt)
  {
    // Alt pressed and released with nothing in between focuses the menu bar, as on Windows.
    if (bDown && !bRepeat)
      m_bAltAlone = true;
    else if (!bDown)
    {
      if (m_bAltAlone && sKey == "Alt")
        input.m_bAltTapped = true;
      m_bAltAlone = false;
    }
    Wake();
    return;
  }

  if (!bDown)
  {
    // Releases of Ctrl and Shift change the held modifiers, which can change what the UI shows.
    Wake();
    return;
  }

  m_bAltAlone = false;

  const plUiKey key = TranslateKey(sKey, sCode);
  if (key != plUiKey::None)
  {
    plUiKeyEvent& e = input.m_KeyEvents.emplace_back();
    e.m_Key = key;
    e.m_Modifiers = input.m_Modifiers;
    e.m_bRepeat = bRepeat;
  }

  Wake();
}

void plUiPlatformWebCanvas::OnChar(std::uint32_t uiCodePoint)
{
  if (uiCodePoint < 32 || uiCodePoint == 127)
    return;

  m_Pending.m_Input.m_TypedChars.push_back(uiCodePoint);
  Wake();
}

void plUiPlatformWebCanvas::OnComposition(plUiStringView sText, std::uint32_t uiCaret)
{
  plUiImeComposition composition;
  composition.m_sText = sText;

  // the caret comes as a byte offset; it is clamped and moved back to a character boundary
  uiCaret = plUiMath::Min(uiCaret, static_cast<std::uint32_t>(sText.size()));
  while (uiCaret > 0 && uiCaret < sText.size() && !plUiUtf8::IsStartByte(sText.data()[uiCaret]))
    --uiCaret;
  composition.m_uiCaret = uiCaret;

  plUiInputState& input = m_Pending.m_Input;
  if (input.m_Ime == composition)
    return;

  input.m_Ime = composition;
  input.m_bImeChanged = true;
  Wake();
}

void plUiPlatformWebCanvas::SetTextInput(const plUiTextInputRequest& request)
{
  if (!m_bCreated || (m_bTextInputApplied && m_TextInput == request))
    return;

  m_TextInput = request;
  m_bTextInputApplied = true;
  const plUiRect& caret = request.m_CaretRect;
  plUiWeb_SetTextInput(request.m_bActive ? 1 : 0, request.m_bAllowIme ? 1 : 0, caret.x, caret.y, caret.width, caret.height);
}

void plUiPlatformWebCanvas::OnSystemThemeChanged()
{
  m_Pending.m_bSystemThemeChanged = true;
  Wake();
}

void plUiPlatformWebCanvas::OnFocus(bool bFocused)
{
  m_Pending.m_Input.m_bWindowFocused = bFocused;
  m_Pending.m_bFocusChanged = true;

  if (!bFocused)
  {
    ReleaseAllButtons();
    m_Pending.m_Input.m_Modifiers = plUiModifiers();
    m_bAltAlone = false;

    // the browser ends a composition when its text area loses the focus
    if (m_Pending.m_Input.m_Ime.IsActive())
    {
      m_Pending.m_Input.m_Ime.Clear();
      m_Pending.m_Input.m_bImeChanged = true;
    }
  }

  Wake();
}

void plUiPlatformWebCanvas::OnResize(double fCssWidth, double fCssHeight, double fDevicePixelRatio)
{
  const float fScale = fDevicePixelRatio > 0.0 ? static_cast<float>(fDevicePixelRatio) : 1.0f;
  const plUiSizeU32 size(static_cast<std::uint32_t>(plUiMath::Max(0.0, plUiMath::Round(fCssWidth * fScale))),
    static_cast<std::uint32_t>(plUiMath::Max(0.0, plUiMath::Round(fCssHeight * fScale))));

  if (fScale != m_fDpiScale)
  {
    m_fDpiScale = fScale;
    m_Pending.m_bDpiChanged = true;
  }

  if (!(size == m_ClientSize))
  {
    m_ClientSize = size;
    m_Pending.m_bResized = true;
    m_Pending.m_NewSize = size;
  }

  if (m_Pending.m_bResized || m_Pending.m_bDpiChanged)
  {
    if (m_OnLiveRender != nullptr)
      m_OnLiveRender();
    Wake();
  }
}

void plUiPlatformWebCanvas::OnPaste(plUiStringView sText)
{
  // The text is kept in the page by UiPlatformWeb.lib.js; the Ctrl+V key that follows reads it.
  PLUI_IGNORE_UNUSED(sText);
  Wake();
}

void plUiPlatformWebCanvas::OnFrame()
{
  if (m_OnFrame != nullptr)
    m_OnFrame();
}

// --- Screen readers ---

void plUiPlatformWebCanvas::EnableAccessibility(plUiAccessTree* pTree, plUiFunction<void()> onActivate, plUiFunction<void()> onWake)
{
  if (!m_bCreated || pTree == nullptr)
    return;

  const bool bInstalled = m_pAccessTree != nullptr;
  m_pAccessTree = pTree;
  m_OnAccessActivate = onActivate;
  m_OnAccessWake = onWake;
  m_uiAccessSerial = 0;
  if (!bInstalled)
    plUiWeb_AccessInstall(); // may activate at once when the page asked for the mirror
}

void plUiPlatformWebCanvas::OnAccessActivate()
{
  if (m_pAccessTree == nullptr || m_bAccessActive)
    return;

  m_bAccessActive = true;
  m_uiAccessSerial = 0;
  if (m_OnAccessActivate != nullptr)
    m_OnAccessActivate();
  RequestFrame(plUiDuration::zero());
}

void plUiPlatformWebCanvas::OnAccessRequest(const plUiAccessRequest& request)
{
  if (m_pAccessTree == nullptr || !m_bAccessActive)
    return;

  plUiAccessRequest r = request;

  // SetTextSelection comes in UTF-16 units of the field's text; the tree counts bytes.
  if (r.m_Action == plUiAccessAction::SetTextSelection)
  {
    plUiString sText;
    {
      const auto treeLock = m_pAccessTree->Lock();
      if (const plUiAccessNode* pNode = m_pAccessTree->GetPublished().Find(r.m_Id))
        sText = pNode->m_sValue;
    }

    auto toBytes = [&](std::int32_t iUnits) -> std::int32_t
    {
      const char* p = sText.c_str();
      const char* pEnd = p + sText.size();
      while (iUnits > 0 && p < pEnd)
      {
        const unsigned char c = static_cast<unsigned char>(*p);
        const std::int32_t iBytes = c < 0x80 ? 1 : c < 0xE0 ? 2
                                            : c < 0xF0 ? 3
                                                       : 4;
        iUnits -= iBytes == 4 ? 2 : 1;
        p += iBytes;
      }
      return static_cast<std::int32_t>(plUiMath::Min(p, pEnd) - sText.c_str());
    };
    r.m_iSelStart = toBytes(r.m_iSelStart);
    r.m_iSelEnd = toBytes(r.m_iSelEnd);
  }

  m_pAccessTree->PostRequest(r);
  if (m_OnAccessWake != nullptr)
    m_OnAccessWake();
  RequestFrame(plUiDuration::zero());
}

void plUiPlatformWebCanvas::RaiseAccessEvents()
{
  if (m_pAccessTree == nullptr || !m_bAccessActive)
    return;

  {
    const auto treeLock = m_pAccessTree->Lock();
    const plUiAccessFrame& frame = m_pAccessTree->GetPublished();
    if (frame.IsEmpty() || frame.GetSerial() == m_uiAccessSerial)
      return;
    m_uiAccessSerial = frame.GetSerial();
    frame.WriteJson(m_sAccessJson);
  }

  plUiWeb_AccessSync(m_sAccessJson.c_str());
}
