// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiFile.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiPlatformLinux/Implementation/UiLinuxIBus.h>
#include <UiPlatformLinux/Implementation/UiLinuxKeyboard.h>
#include <UiPlatformLinux/Implementation/UiLinuxWindowSystem.h>
#include <UiPlatformLinux/UiLinuxEventSource.h>

#include <cerrno>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>


namespace
{
  struct KeyMapping
  {
    std::uint32_t m_uiKeysym;
    plUiKey m_Key;
  };

  // The first entry for a key is its main keysym (GetKeysym returns it). Later entries are aliases, such as the keypad.
  constexpr KeyMapping kKeyMappings[] = {
    {XKB_KEY_Escape, plUiKey::Escape},
    {XKB_KEY_Return, plUiKey::Enter},
    {XKB_KEY_Tab, plUiKey::Tab},
    {XKB_KEY_BackSpace, plUiKey::Backspace},
    {XKB_KEY_Delete, plUiKey::Delete},
    {XKB_KEY_Insert, plUiKey::Insert},
    {XKB_KEY_space, plUiKey::Space},
    {XKB_KEY_Left, plUiKey::Left},
    {XKB_KEY_Right, plUiKey::Right},
    {XKB_KEY_Up, plUiKey::Up},
    {XKB_KEY_Down, plUiKey::Down},
    {XKB_KEY_Home, plUiKey::Home},
    {XKB_KEY_End, plUiKey::End},
    {XKB_KEY_Page_Up, plUiKey::PageUp},
    {XKB_KEY_Page_Down, plUiKey::PageDown},
    {XKB_KEY_minus, plUiKey::Minus},
    {XKB_KEY_equal, plUiKey::Equals},
    {XKB_KEY_comma, plUiKey::Comma},
    {XKB_KEY_period, plUiKey::Period},
    {XKB_KEY_slash, plUiKey::Slash},
    {XKB_KEY_Pause, plUiKey::Pause},
    {XKB_KEY_Break, plUiKey::Pause},
    {XKB_KEY_grave, plUiKey::Grave},
    {XKB_KEY_ISO_Left_Tab, plUiKey::Tab},
    {XKB_KEY_KP_Enter, plUiKey::Enter},
    {XKB_KEY_KP_Delete, plUiKey::Delete},
    {XKB_KEY_KP_Insert, plUiKey::Insert},
    {XKB_KEY_KP_Left, plUiKey::Left},
    {XKB_KEY_KP_Right, plUiKey::Right},
    {XKB_KEY_KP_Up, plUiKey::Up},
    {XKB_KEY_KP_Down, plUiKey::Down},
    {XKB_KEY_KP_Home, plUiKey::Home},
    {XKB_KEY_KP_End, plUiKey::End},
    {XKB_KEY_KP_Page_Up, plUiKey::PageUp},
    {XKB_KEY_KP_Page_Down, plUiKey::PageDown},
    {XKB_KEY_KP_Subtract, plUiKey::Minus},
    {XKB_KEY_KP_Decimal, plUiKey::Period},
    {XKB_KEY_KP_Divide, plUiKey::Slash},
    {XKB_KEY_KP_Equal, plUiKey::Equals},
    {XKB_KEY_underscore, plUiKey::Minus},
    {XKB_KEY_plus, plUiKey::Equals},
    {XKB_KEY_less, plUiKey::Comma},
    {XKB_KEY_greater, plUiKey::Period},
    {XKB_KEY_question, plUiKey::Slash},
    {XKB_KEY_asciitilde, plUiKey::Grave},
  };

  // Shifted digits on a US layout, so Ctrl+Shift+1 still reports Key1 as Windows does.
  constexpr std::uint32_t kShiftedDigits[10] = {XKB_KEY_parenright, XKB_KEY_exclam, XKB_KEY_at, XKB_KEY_numbersign, XKB_KEY_dollar, XKB_KEY_percent,
    XKB_KEY_asciicircum, XKB_KEY_ampersand, XKB_KEY_asterisk, XKB_KEY_parenleft};

  constexpr std::uint32_t kDoubleClickMilliseconds = 400;
  constexpr float kDoubleClickDistance = 4.0f;

  plUiSmallArray<plUiLinuxEventSource*, 4>& GetEventSources()
  {
    static plUiSmallArray<plUiLinuxEventSource*, 4> s_Sources;
    return s_Sources;
  }

  /// The windows that are open, oldest first. The clipboard goes through the oldest.
  plUiSmallArray<plUiPlatformLinuxWindow*, 4>& GetOpenWindows()
  {
    static plUiSmallArray<plUiPlatformLinuxWindow*, 4> s_Windows;
    return s_Windows;
  }

  void DrainEventFd(int iFd)
  {
    if (iFd < 0)
      return;

    std::uint64_t uiValue = 0;
    while (read(iFd, &uiValue, sizeof(uiValue)) > 0)
    {
    }
  }
} // namespace

void plUiLinuxEventSource::Register(plUiLinuxEventSource* pSource)
{
  if (pSource != nullptr && !plUiContains(GetEventSources(), pSource))
    GetEventSources().push_back(pSource);
}

void plUiLinuxEventSource::Unregister(plUiLinuxEventSource* pSource)
{
  plUiRemove(GetEventSources(), pSource);
}

plUiPlatformLinuxWindow::plUiPlatformLinuxWindow() = default;

plUiPlatformLinuxWindow::~plUiPlatformLinuxWindow()
{
  Destroy();

  if (m_iWakeFd >= 0)
  {
    close(m_iWakeFd);
    m_iWakeFd = -1;
  }
}

float plUiPlatformLinuxWindow::GetScaleOverride() const
{
  const plUiString sScale(plUiEnvironment::GetVariable("PLUI_SCALE"));
  const std::optional<double> fScale = plUiString8::ParseDouble(sScale);
  if (fScale && *fScale >= 0.5 && *fScale <= 8.0)
    return static_cast<float>(*fScale);
  return 0.0f;
}

plUiResult plUiPlatformLinuxWindow::Create(const plUiWindowDesc& desc)
{
  Destroy();

  if (m_iWakeFd < 0)
    m_iWakeFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

  m_Pending = plUiWindowEvents();
  m_pKeyboard = std::make_unique<plUiLinuxKeyboard>();
  m_pSink = std::make_unique<plUiLinuxWindowSink>(*this);

  m_pSystem = plUiCreateLinuxXcbWindowSystem();
  if (m_pSystem == nullptr)
  {
    plUiLog::Error("UiPlatformLinux: Cannot open the X display '{}'. A Linux desktop session (X11, or Wayland with XWayland) is needed.", plUiStringView(plUiEnvironment::GetVariable("DISPLAY", "")));
    m_pSink.reset();
    m_pKeyboard.reset();
    return PLUI_FAILURE;
  }

  float fScale = GetScaleOverride();
  if (fScale <= 0.0f)
    fScale = m_pSystem->GetSystemScale();
  m_fDpiScale = fScale > 0.0f ? fScale : 1.0f;

  const plUiSizeU32 physicalSize(static_cast<std::uint32_t>(desc.m_Size.width * m_fDpiScale + 0.5f), static_cast<std::uint32_t>(desc.m_Size.height * m_fDpiScale + 0.5f));
  const plUiSizeU32 physicalMinSize(static_cast<std::uint32_t>(desc.m_MinSize.width * m_fDpiScale + 0.5f), static_cast<std::uint32_t>(desc.m_MinSize.height * m_fDpiScale + 0.5f));

  if (m_pSystem->Create(desc, physicalSize, physicalMinSize, m_pSink.get()).Failed())
  {
    m_pSystem.reset();
    m_pSink.reset();
    m_pKeyboard.reset();
    return PLUI_FAILURE;
  }

  m_bRunning = true;
  m_ClientSize = m_pSystem->GetClientSize();
  m_Pending.m_Input.m_fDpiScale = m_fDpiScale;
  m_Pending.m_Input.m_bWindowFocused = false;
  GetOpenWindows().push_back(this);

  if (m_pInputMethod == nullptr && !plUiString8::IsEqualNoCase(plUiEnvironment::GetVariable("PLUI_IME"), "off"))
  {
    plUiLinuxIBusInputMethod::Host host;
    host.m_GetModifierMask = [this]()
    { return m_pKeyboard != nullptr ? m_pKeyboard->GetModifierMask() : 0u; };
    host.m_GetScreenOrigin = [this]()
    { return m_pSystem != nullptr ? m_pSystem->GetClientScreenOrigin() : plUiVec2(0.0f, 0.0f); };
    m_pDefaultInputMethod = std::make_unique<plUiLinuxIBusInputMethod>(*this, std::move(host));
    SetInputMethod(m_pDefaultInputMethod.get());
  }

  if (desc.m_bVisible)
    Show();

  return PLUI_SUCCESS;
}

void plUiPlatformLinuxWindow::Destroy()
{
  plUiRemove(GetOpenWindows(), this);

  if (m_pDefaultInputMethod != nullptr)
  {
    if (m_pInputMethod == m_pDefaultInputMethod.get())
      m_pInputMethod = nullptr;
    m_pDefaultInputMethod.reset();
  }

  if (m_pSystem != nullptr)
  {
    m_pSystem->Destroy();
    m_pSystem.reset();
  }

  m_pSink.reset();
  m_pKeyboard.reset();
  m_bRunning = false;
}

bool plUiPlatformLinuxWindow::IsOpen() const
{
  return m_pSystem != nullptr && m_bRunning;
}

void* plUiPlatformLinuxWindow::GetNativeHandle() const
{
  return m_pSystem != nullptr ? m_pSystem->GetNativeWindow() : nullptr;
}

bool plUiPlatformLinuxWindow::PumpEvents(plUiWindowEvents& out_events)
{
  const bool bRunning = DispatchMessages();
  CollectEvents(out_events);
  return bRunning;
}

bool plUiPlatformLinuxWindow::DispatchMessages()
{
  DrainEventFd(m_iWakeFd);

  if (m_pSystem == nullptr)
    return false;

  if (!m_pSystem->Dispatch())
  {
    plUiLog::Error("UiPlatformLinux: The connection to the display server was lost.");
    m_bRunning = false;
  }

  for (plUiLinuxEventSource* pSource : GetEventSources())
    pSource->Dispatch(m_Pending);

  m_pSystem->Flush();
  return m_bRunning;
}

void plUiPlatformLinuxWindow::CollectEvents(plUiWindowEvents& out_events)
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

bool plUiPlatformLinuxWindow::WaitForEvents(plUiDuration timeout)
{
  if (m_pSystem == nullptr)
    return false;

  m_pSystem->Flush();
  if (m_pSystem->HasQueuedEvents())
    return true;

  plUiSmallArray<pollfd, 8> fds;
  fds.push_back({m_pSystem->GetFileDescriptor(), POLLIN, 0});
  if (m_iWakeFd >= 0)
    fds.push_back({m_iWakeFd, POLLIN, 0});

  for (plUiLinuxEventSource* pSource : GetEventSources())
  {
    if (pSource->HasPendingEvents())
      return true;

    const int iFd = pSource->GetFileDescriptor();
    if (iFd >= 0)
      fds.push_back({iFd, POLLIN, 0});
  }

  int iTimeoutMs = -1;
  if (timeout >= plUiDuration::zero())
    iTimeoutMs = static_cast<int>(plUiMath::Min(plUiTime::ToMilliseconds(timeout) + 0.999, 24.0 * 3600.0 * 1000.0));

  int iResult = 0;
  do
  {
    iResult = poll(fds.data(), fds.size(), iTimeoutMs);
  } while (iResult < 0 && errno == EINTR);

  return iResult > 0;
}

void plUiPlatformLinuxWindow::Wake()
{
  if (m_iWakeFd >= 0)
  {
    const std::uint64_t uiOne = 1;
    [[maybe_unused]] const ssize_t iWritten = write(m_iWakeFd, &uiOne, sizeof(uiOne));
  }
}

void plUiPlatformLinuxWindow::RequestClose()
{
  m_bRunning = false;
  Wake();
}

void plUiPlatformLinuxWindow::Show(bool bMaximized)
{
  if (m_pSystem != nullptr)
    m_pSystem->Show(bMaximized);
}

void plUiPlatformLinuxWindow::SetTitle(plUiStringView sTitle)
{
  if (m_pSystem != nullptr)
    m_pSystem->SetTitle(sTitle);
}

void plUiPlatformLinuxWindow::RequestAttention()
{
  if (m_pSystem != nullptr && !m_pSystem->IsFocused())
    m_pSystem->SetAttention(true);
}

void plUiPlatformLinuxWindow::CancelAttention()
{
  if (m_pSystem != nullptr)
    m_pSystem->SetAttention(false);
}

plUiResult plUiPlatformLinuxWindow::SetIconFromResource(std::uint32_t uiResourceId)
{
  PLUI_IGNORE_UNUSED(uiResourceId);
  return PLUI_FAILURE;
}

plUiResult plUiPlatformLinuxWindow::SetIconFromPixels(std::uint32_t uiWidth, std::uint32_t uiHeight, const std::uint8_t* pRgba, bool bReplace)
{
  if (m_pSystem == nullptr || uiWidth == 0 || uiHeight == 0 || uiWidth > 1024 || uiHeight > 1024 || pRgba == nullptr)
    return PLUI_FAILURE;

  if (bReplace)
    m_IconData.clear();

  m_IconData.push_back(uiWidth);
  m_IconData.push_back(uiHeight);
  for (std::uint32_t i = 0; i < uiWidth * uiHeight; ++i)
  {
    const std::uint8_t* p = pRgba + i * 4;
    m_IconData.push_back((static_cast<std::uint32_t>(p[3]) << 24) | (static_cast<std::uint32_t>(p[0]) << 16) | (static_cast<std::uint32_t>(p[1]) << 8) | p[2]);
  }

  m_pSystem->SetIcon(m_IconData);
  return PLUI_SUCCESS;
}

plUiResult plUiPlatformLinuxWindow::SetIconFromFile(plUiStringView sIcoPath)
{
  if (m_pSystem == nullptr)
    return PLUI_FAILURE;

  plUiArray<std::uint8_t> file;
  if (plUiFile::ReadBytes(sIcoPath, file).Failed())
  {
    plUiLog::Warning("UiPlatformLinux: Could not open the window icon '{}'.", sIcoPath);
    return PLUI_FAILURE;
  }

  auto readU16 = [&](std::uint32_t uiOffset) -> std::uint32_t
  { return uiOffset + 2 <= file.size() ? static_cast<std::uint32_t>(file[uiOffset] | (file[uiOffset + 1] << 8)) : 0; };
  auto readU32 = [&](std::uint32_t uiOffset) -> std::uint32_t
  { return uiOffset + 4 <= file.size() ? readU16(uiOffset) | (readU16(uiOffset + 2) << 16) : 0; };

  // ICONDIR, then one 16-byte ICONDIRENTRY per image. Each image is a PNG or a BITMAPINFOHEADER with a bottom-up
  // XOR bitmap (twice the height, the AND mask below it). Only 32-bit bitmaps carry their own alpha; those are used.
  const std::uint32_t uiCount = readU16(4);
  if (readU16(2) != 1 || uiCount == 0)
  {
    plUiLog::Warning("UiPlatformLinux: '{}' is not an .ico file.", sIcoPath);
    return PLUI_FAILURE;
  }

  plUiArray<std::uint32_t> icon;
  for (std::uint32_t uiEntry = 0; uiEntry < uiCount; ++uiEntry)
  {
    const std::uint32_t uiEntryOffset = 6 + uiEntry * 16;
    const std::uint32_t uiDataSize = readU32(uiEntryOffset + 8);
    const std::uint32_t uiData = readU32(uiEntryOffset + 12);
    if (uiData + 40 > file.size() || uiData + uiDataSize > file.size() || readU32(uiData) != 40)
      continue; // PNG entries and broken ones

    const std::int32_t iWidth = static_cast<std::int32_t>(readU32(uiData + 4));
    const std::int32_t iHeight = static_cast<std::int32_t>(readU32(uiData + 8)) / 2;
    if (readU16(uiData + 14) != 32 || readU32(uiData + 16) != 0 || iWidth <= 0 || iHeight <= 0 || iWidth > 1024 || iHeight > 1024)
      continue;

    const std::uint32_t uiPixels = uiData + 40;
    if (uiPixels + static_cast<std::uint32_t>(iWidth * iHeight * 4) > file.size())
      continue;

    icon.push_back(static_cast<std::uint32_t>(iWidth));
    icon.push_back(static_cast<std::uint32_t>(iHeight));
    for (std::int32_t y = 0; y < iHeight; ++y)
    {
      const std::uint8_t* pRow = file.data() + uiPixels + static_cast<std::uint32_t>((iHeight - 1 - y) * iWidth * 4);
      for (std::int32_t x = 0; x < iWidth; ++x)
      {
        const std::uint8_t* p = pRow + x * 4; // BGRA
        icon.push_back((static_cast<std::uint32_t>(p[3]) << 24) | (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[1]) << 8) | p[0]);
      }
    }
  }

  if (icon.empty())
  {
    plUiLog::Warning("UiPlatformLinux: '{}' holds no 32-bit bitmap icon (PNG-compressed entries are not read).", sIcoPath);
    return PLUI_FAILURE;
  }

  m_IconData = std::move(icon);
  m_pSystem->SetIcon(m_IconData);
  return PLUI_SUCCESS;
}

void plUiPlatformLinuxWindow::Maximize()
{
  if (m_pSystem != nullptr)
    m_pSystem->Maximize();
}

void plUiPlatformLinuxWindow::Minimize()
{
  if (m_pSystem != nullptr)
    m_pSystem->Minimize();
}

void plUiPlatformLinuxWindow::Restore()
{
  if (m_pSystem != nullptr)
    m_pSystem->Restore();
}

bool plUiPlatformLinuxWindow::IsMaximized() const
{
  return m_pSystem != nullptr && m_pSystem->IsMaximized();
}

bool plUiPlatformLinuxWindow::IsMinimized() const
{
  return m_pSystem != nullptr && m_pSystem->IsMinimized();
}

bool plUiPlatformLinuxWindow::GetPlacement(plUiWindowPlacement& out_placement) const
{
  return m_pSystem != nullptr && m_pSystem->GetPlacement(out_placement);
}

plUiResult plUiPlatformLinuxWindow::SetPlacement(const plUiWindowPlacement& placement)
{
  if (m_pSystem == nullptr || placement.m_iWidth <= 0 || placement.m_iHeight <= 0)
    return PLUI_FAILURE;

  return m_pSystem->SetPlacement(placement);
}

void plUiPlatformLinuxWindow::SetCursor(plUiCursor cursor)
{
  if (m_CurrentCursor == cursor)
    return;

  m_CurrentCursor = cursor;
  if (m_pSystem != nullptr)
    m_pSystem->SetCursor(cursor);
}

void plUiPlatformLinuxWindow::SetInputMethod(plUiLinuxInputMethod* pInputMethod)
{
  if (m_pInputMethod == pInputMethod)
    return;

  // A composition belongs to the input method that showed it, and the one leaving stops composing.
  SetImeComposition(plUiImeComposition());
  if (m_pInputMethod != nullptr)
  {
    m_pInputMethod->SetTextInputActive(false);
    m_pInputMethod->SetWindowFocused(false);
  }

  m_pInputMethod = pInputMethod;
  if (m_pInputMethod != nullptr)
  {
    m_pInputMethod->SetWindowFocused(m_Pending.m_Input.m_bWindowFocused);
    ApplyTextInput();
  }
}

void plUiPlatformLinuxWindow::SetTextInput(const plUiTextInputRequest& request)
{
  if (m_bTextInputApplied && m_TextInput == request)
    return;

  m_TextInput = request;
  m_bTextInputApplied = true;
  ApplyTextInput();
}

void plUiPlatformLinuxWindow::ApplyTextInput()
{
  const bool bCompose = m_TextInput.m_bActive && m_TextInput.m_bAllowIme;
  if (!bCompose)
    SetImeComposition(plUiImeComposition());

  if (m_pInputMethod == nullptr)
    return;

  m_pInputMethod->SetTextInputActive(bCompose);
  if (bCompose)
  {
    const plUiRect& caret = m_TextInput.m_CaretRect;
    m_pInputMethod->SetCaretRect(plUiRect(caret.x * m_fDpiScale, caret.y * m_fDpiScale, caret.width * m_fDpiScale, caret.height * m_fDpiScale));
  }
}

void plUiPlatformLinuxWindow::SetImeComposition(const plUiImeComposition& composition)
{
  plUiInputState& input = m_Pending.m_Input;
  if (input.m_Ime == composition)
    return;

  input.m_Ime = composition;
  input.m_bImeChanged = true;
}

void plUiPlatformLinuxWindow::CommitText(plUiStringView sText)
{
  const char* pText = sText.data();
  const char* pEnd = sText.data() + sText.size();
  while (pText < pEnd)
  {
    const std::uint32_t uiCodePoint = plUiUtf8::DecodeNext(pText, pEnd);
    if (IsTypedCodePoint(uiCodePoint))
      m_Pending.m_Input.m_TypedChars.push_back(uiCodePoint);
  }
}

bool plUiPlatformLinuxWindow::GetClipboardText(plUiString& out_sText)
{
  out_sText.clear();
  for (plUiPlatformLinuxWindow* pWindow : GetOpenWindows())
  {
    if (pWindow->m_pSystem != nullptr)
      return pWindow->m_pSystem->GetClipboardText(out_sText);
  }
  return false;
}

bool plUiPlatformLinuxWindow::SetClipboardText(plUiStringView sText)
{
  for (plUiPlatformLinuxWindow* pWindow : GetOpenWindows())
  {
    if (pWindow->m_pSystem != nullptr)
      return pWindow->m_pSystem->SetClipboardText(sText);
  }
  return false;
}

// --- Input from the display backend ---

void plUiPlatformLinuxWindow::OnResized(plUiSizeU32 size)
{
  if (size.width == 0 || size.height == 0 || m_ClientSize == size)
    return;

  m_ClientSize = size;
  m_Pending.m_bResized = true;
  m_Pending.m_NewSize = size;
}

void plUiPlatformLinuxWindow::OnScaleChanged(float fScale)
{
  // An explicit PLUI_SCALE wins over the desktop setting.
  if (GetScaleOverride() > 0.0f || fScale <= 0.0f || fScale == m_fDpiScale)
    return;

  // Keep the logical mouse position on the same physical pixel.
  plUiInputState& input = m_Pending.m_Input;
  if (input.m_vMousePos.x > -10000.0f)
    input.m_vMousePos *= m_fDpiScale / fScale;

  m_fDpiScale = fScale;
  m_Pending.m_bDpiChanged = true;

  // The input method's caret rectangle is in physical pixels: the next SetTextInput() places it again at the new
  // scale, even though the logical request did not change.
  m_bTextInputApplied = false;
}

void plUiPlatformLinuxWindow::OnFocus(bool bFocused)
{
  plUiInputState& input = m_Pending.m_Input;
  if (input.m_bWindowFocused == bFocused)
    return;

  input.m_bWindowFocused = bFocused;
  m_Pending.m_bFocusChanged = true;

  if (!bFocused)
  {
    ReleaseAllButtons();
    input.m_Modifiers = plUiModifiers();
    m_bAltAlone = false;
    m_pKeyboard->ResetCompose();
    SetImeComposition(plUiImeComposition());
  }
  else
  {
    UpdateModifiers();
  }

  if (m_pInputMethod != nullptr)
    m_pInputMethod->SetWindowFocused(bFocused);
}

void plUiPlatformLinuxWindow::OnPointerMoved(const plUiVec2& vPhysicalPos)
{
  const plUiVec2 vPos = vPhysicalPos / m_fDpiScale;
  plUiInputState& input = m_Pending.m_Input;
  if (vPos != input.m_vMousePos)
  {
    input.m_vMousePos = vPos;
    m_Pending.m_bMouseMoved = true;
  }
}

void plUiPlatformLinuxWindow::OnPointerLeft()
{
  // While a button is held the pointer is grabbed and moves keep coming, so the position only goes away when nothing
  // is held.
  plUiInputState& input = m_Pending.m_Input;
  if (!input.IsButtonDown(plUiMouseButton::Left) && !input.IsButtonDown(plUiMouseButton::Right) && !input.IsButtonDown(plUiMouseButton::Middle))
  {
    input.m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
    m_Pending.m_bMouseMoved = true;
  }
}

void plUiPlatformLinuxWindow::OnButton(plUiMouseButton button, bool bDown, const plUiVec2& vPhysicalPos, std::uint32_t uiTimeMs)
{
  plUiInputState& input = m_Pending.m_Input;
  const int iButton = static_cast<int>(button);

  OnPointerMoved(vPhysicalPos);
  UpdateModifiers();

  if (bDown)
  {
    if (button == plUiMouseButton::Left)
      m_bAltAlone = false;

    input.m_ButtonDown[iButton] = true;
    input.m_ButtonPressed[iButton] = true;

    const plUiVec2 vMaxDistance(kDoubleClickDistance * m_fDpiScale, kDoubleClickDistance * m_fDpiScale);
    m_uiLastClickCount = NextClickCount(m_uiLastClickCount, m_LastClickButton == button, uiTimeMs - m_uiLastClickTime, kDoubleClickMilliseconds, vPhysicalPos - m_vLastClickPos, vMaxDistance);
    m_LastClickButton = button;
    m_uiLastClickTime = uiTimeMs;
    m_vLastClickPos = vPhysicalPos;

    input.m_uiClickCount = m_uiLastClickCount;
    return;
  }

  if (!input.m_ButtonDown[iButton])
    return;

  input.m_ButtonDown[iButton] = false;
  input.m_ButtonReleased[iButton] = true;
}

void plUiPlatformLinuxWindow::OnWheel(float fStepsX, float fStepsY)
{
  plUiInputState& input = m_Pending.m_Input;
  input.m_vWheel.x += fStepsX * kWheelLinesPerStep * kWheelLinePixels;
  input.m_vWheel.y += fStepsY * kWheelLinesPerStep * kWheelLinePixels;
}

void plUiPlatformLinuxWindow::OnKey(std::uint32_t uiKeycode, bool bPressed)
{
  plUiInputState& input = m_Pending.m_Input;
  const std::uint32_t uiKeysym = m_pKeyboard->GetKeysym(uiKeycode);

  // X11 with detectable auto-repeat sends repeated presses without releases in between.
  const bool bRepeat = bPressed && plUiContains(m_PressedKeys, uiKeycode);
  if (bPressed && !bRepeat)
    m_PressedKeys.push_back(uiKeycode);
  else if (!bPressed)
    plUiRemove(m_PressedKeys, uiKeycode);

  if (m_pInputMethod != nullptr && m_pInputMethod->FilterKey(uiKeycode, uiKeysym, bPressed))
    return;

  UpdateModifiers();

  const bool bAltKey = uiKeysym == XKB_KEY_Alt_L || uiKeysym == XKB_KEY_Alt_R || uiKeysym == XKB_KEY_Meta_L || uiKeysym == XKB_KEY_Meta_R;
  if (!bPressed)
  {
    if (bAltKey && m_bAltAlone)
      input.m_bAltTapped = true;
    m_bAltAlone = false;
    return;
  }

  // Alt held on its own may become a tap; any other key spoils it.
  if (bAltKey)
  {
    if (!bRepeat)
      m_bAltAlone = true;
  }
  else
  {
    m_bAltAlone = false;
  }

  const plUiKey key = m_pKeyboard->GetUiKey(uiKeycode);
  if (key != plUiKey::None)
  {
    plUiKeyEvent& e = input.m_KeyEvents.emplace_back();
    e.m_Key = key;
    e.m_Modifiers = input.m_Modifiers;
    e.m_bRepeat = bRepeat;
  }

  m_pKeyboard->GetTypedText(uiKeycode, input.m_TypedChars);
}

void plUiPlatformLinuxWindow::ReleaseAllButtons()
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
  m_PressedKeys.clear();
}

void plUiPlatformLinuxWindow::UpdateModifiers()
{
  m_Pending.m_Input.m_Modifiers = m_pKeyboard->GetModifiers();
}

// --- Translation helpers ---

plUiKey plUiPlatformLinuxWindow::TranslateKeysym(std::uint32_t uiKeysym)
{
  if (uiKeysym >= XKB_KEY_a && uiKeysym <= XKB_KEY_z)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::A) + (uiKeysym - XKB_KEY_a));

  if (uiKeysym >= XKB_KEY_A && uiKeysym <= XKB_KEY_Z)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::A) + (uiKeysym - XKB_KEY_A));

  if (uiKeysym >= XKB_KEY_0 && uiKeysym <= XKB_KEY_9)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::Key0) + (uiKeysym - XKB_KEY_0));

  if (uiKeysym >= XKB_KEY_KP_0 && uiKeysym <= XKB_KEY_KP_9)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::Key0) + (uiKeysym - XKB_KEY_KP_0));

  if (uiKeysym >= XKB_KEY_F1 && uiKeysym <= XKB_KEY_F12)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::F1) + (uiKeysym - XKB_KEY_F1));

  for (std::uint32_t uiDigit = 0; uiDigit < 10; ++uiDigit)
  {
    if (kShiftedDigits[uiDigit] == uiKeysym)
      return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::Key0) + uiDigit);
  }

  for (const KeyMapping& mapping : kKeyMappings)
  {
    if (mapping.m_uiKeysym == uiKeysym)
      return mapping.m_Key;
  }

  return plUiKey::None;
}

std::uint32_t plUiPlatformLinuxWindow::GetKeysym(plUiKey key)
{
  const std::uint32_t k = static_cast<std::uint32_t>(key);

  if (key >= plUiKey::A && key <= plUiKey::Z)
    return XKB_KEY_a + (k - static_cast<std::uint32_t>(plUiKey::A));

  if (key >= plUiKey::Key0 && key <= plUiKey::Key9)
    return XKB_KEY_0 + (k - static_cast<std::uint32_t>(plUiKey::Key0));

  if (key >= plUiKey::F1 && key <= plUiKey::F12)
    return XKB_KEY_F1 + (k - static_cast<std::uint32_t>(plUiKey::F1));

  for (const KeyMapping& mapping : kKeyMappings)
  {
    if (mapping.m_Key == key)
      return mapping.m_uiKeysym;
  }

  return 0;
}

std::uint8_t plUiPlatformLinuxWindow::NextClickCount(std::uint8_t uiPreviousCount, bool bSameButton, std::uint32_t uiMillisecondsSincePrevious, std::uint32_t uiDoubleClickMilliseconds, const plUiVec2& vDistancePixels, const plUiVec2& vMaxDistancePixels)
{
  const bool bContinues = bSameButton && uiPreviousCount > 0 && uiPreviousCount < 3 && uiMillisecondsSincePrevious <= uiDoubleClickMilliseconds &&
                          plUiMath::Abs(vDistancePixels.x) <= vMaxDistancePixels.x && plUiMath::Abs(vDistancePixels.y) <= vMaxDistancePixels.y;
  return bContinues ? static_cast<std::uint8_t>(uiPreviousCount + 1) : 1;
}

bool plUiPlatformLinuxWindow::IsTypedCodePoint(std::uint32_t uiCodePoint)
{
  return uiCodePoint >= 32 && !(uiCodePoint >= 0x7F && uiCodePoint < 0xA0) && uiCodePoint <= 0x10FFFF && !(uiCodePoint >= 0xD800 && uiCodePoint <= 0xDFFF);
}
