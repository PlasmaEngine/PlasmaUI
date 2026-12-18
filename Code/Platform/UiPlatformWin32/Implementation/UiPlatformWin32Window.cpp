// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiWindows.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiPlatformWin32/UiPlatformWindow.h>

#include <imm.h>
#include <windowsx.h>

// windowsx.h defines these as macros, which would rename the member functions of the same name.
#undef IsMaximized
#undef IsMinimized

namespace
{
  constexpr const wchar_t* kWindowClassName = L"PlasmaUiPlatformWin32Window";
  constexpr UINT_PTR kLiveRenderTimerId = 0x504C;
  constexpr UINT kLiveRenderTimerMs = 15;

  struct KeyMapping
  {
    std::uint32_t m_uiVirtualKey;
    plUiKey m_Key;
  };

  // The first entry for a key is its main virtual key (GetVirtualKey returns it). Later entries are aliases, such as
  // the numeric keypad.
  constexpr KeyMapping kKeyMappings[] = {
    {VK_ESCAPE, plUiKey::Escape},
    {VK_RETURN, plUiKey::Enter},
    {VK_TAB, plUiKey::Tab},
    {VK_BACK, plUiKey::Backspace},
    {VK_DELETE, plUiKey::Delete},
    {VK_INSERT, plUiKey::Insert},
    {VK_SPACE, plUiKey::Space},
    {VK_LEFT, plUiKey::Left},
    {VK_RIGHT, plUiKey::Right},
    {VK_UP, plUiKey::Up},
    {VK_DOWN, plUiKey::Down},
    {VK_HOME, plUiKey::Home},
    {VK_END, plUiKey::End},
    {VK_PRIOR, plUiKey::PageUp},
    {VK_NEXT, plUiKey::PageDown},
    {VK_OEM_MINUS, plUiKey::Minus},
    {VK_OEM_PLUS, plUiKey::Equals},
    {VK_OEM_COMMA, plUiKey::Comma},
    {VK_OEM_PERIOD, plUiKey::Period},
    {VK_OEM_2, plUiKey::Slash},
    {VK_PAUSE, plUiKey::Pause},
    {VK_CANCEL, plUiKey::Pause},
    {VK_OEM_3, plUiKey::Grave},
    {VK_SUBTRACT, plUiKey::Minus},
    {VK_DECIMAL, plUiKey::Period},
    {VK_DIVIDE, plUiKey::Slash},
  };

  LPCWSTR CursorToWin32Resource(plUiCursor cursor)
  {
    switch (cursor)
    {
      case plUiCursor::IBeam: return IDC_IBEAM;
      case plUiCursor::Hand: return IDC_HAND;
      case plUiCursor::ResizeEW: return IDC_SIZEWE;
      case plUiCursor::ResizeNS: return IDC_SIZENS;
      case plUiCursor::Move: return IDC_SIZEALL;
      default: return IDC_ARROW;
    }
  }

  DWORD ReadWindowStyle(HWND hWnd) { return static_cast<DWORD>(::GetWindowLongW(hWnd, GWL_STYLE)); }
  DWORD ReadWindowExStyle(HWND hWnd) { return static_cast<DWORD>(::GetWindowLongW(hWnd, GWL_EXSTYLE)); }

  /// The window size that gives a client area of logical size at uiDpi.
  SIZE LogicalClientToWindowSize(HWND hWnd, plUiSizeU32 logicalSize, UINT uiDpi)
  {
    const float fScale = static_cast<float>(uiDpi) / USER_DEFAULT_SCREEN_DPI;
    RECT wr = {0, 0, static_cast<LONG>(logicalSize.width * fScale + 0.5f), static_cast<LONG>(logicalSize.height * fScale + 0.5f)};
    ::AdjustWindowRectExForDpi(&wr, ReadWindowStyle(hWnd), FALSE, ReadWindowExStyle(hWnd), uiDpi);
    return {wr.right - wr.left, wr.bottom - wr.top};
  }

  void EnablePerMonitorDpiAwareness()
  {
    static bool s_bDone = false;
    if (s_bDone)
      return;

    s_bDone = true;

    // Fails harmlessly when a manifest or the host already set the awareness.
    ::SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  }
} // namespace

long long __stdcall UiPlatformWin32WndProc(void* pRawHwnd, unsigned int msg, unsigned long long wParam, long long lParam)
{
  HWND hWnd = static_cast<HWND>(pRawHwnd);
  auto* pWindow = reinterpret_cast<plUiPlatformWin32Window*>(::GetWindowLongPtrW(hWnd, GWLP_USERDATA));
  if (pWindow == nullptr)
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);

  plUiWindowEvents& ev = pWindow->m_Pending;
  plUiInputState& input = ev.m_Input;

  switch (msg)
  {
    // Closing only flags the window. The owner sees DispatchMessages() return false, releases anything bound to the
    // window (such as a swap chain) and then calls Destroy(). No WM_QUIT is posted, so other windows on the thread
    // keep running.
    case WM_CLOSE:
    case WM_DESTROY:
      pWindow->m_bRunning = false;
      return 0;

    case WM_GETMINMAXINFO:
      if (pWindow->m_MinSize.width > 0 && pWindow->m_MinSize.height > 0)
      {
        const SIZE minSize = LogicalClientToWindowSize(hWnd, pWindow->m_MinSize, ::GetDpiForWindow(hWnd));
        auto* pInfo = reinterpret_cast<MINMAXINFO*>(lParam);
        pInfo->ptMinTrackSize.x = minSize.cx;
        pInfo->ptMinTrackSize.y = minSize.cy;
        return 0;
      }
      break;

    case WM_DPICHANGED:
    {
      pWindow->UpdateDpiScale(HIWORD(wParam));

      // Windows suggests a rectangle that keeps the logical size on the new monitor.
      const RECT* pSuggested = reinterpret_cast<const RECT*>(lParam);
      ::SetWindowPos(hWnd, nullptr, pSuggested->left, pSuggested->top, pSuggested->right - pSuggested->left, pSuggested->bottom - pSuggested->top,
        SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }

    case WM_SIZE:
      if (wParam != SIZE_MINIMIZED)
      {
        const std::uint32_t w = LOWORD(lParam);
        const std::uint32_t h = HIWORD(lParam);
        if (w > 0 && h > 0 && !(pWindow->m_ClientSize == plUiSizeU32(w, h)))
        {
          pWindow->m_ClientSize = plUiSizeU32(w, h);
          ev.m_bResized = true;
          ev.m_NewSize = pWindow->m_ClientSize;

          if (pWindow->m_bInSizeMove)
            pWindow->CallLiveRender();
        }
      }
      return 0;

    case WM_ENTERSIZEMOVE:
      pWindow->m_bInSizeMove = true;
      ::SetTimer(hWnd, kLiveRenderTimerId, kLiveRenderTimerMs, nullptr);
      return 0;

    case WM_EXITSIZEMOVE:
      pWindow->m_bInSizeMove = false;
      ::KillTimer(hWnd, kLiveRenderTimerId);
      return 0;

    case WM_TIMER:
      if (wParam == kLiveRenderTimerId)
      {
        pWindow->CallLiveRender();
        return 0;
      }
      break;

    case WM_PAINT:
    {
      PAINTSTRUCT ps;
      ::BeginPaint(hWnd, &ps);
      ::EndPaint(hWnd, &ps);
      ev.m_bPaintRequested = true;
      if (pWindow->m_bInSizeMove)
        pWindow->CallLiveRender();
      return 0;
    }

    case WM_ERASEBKGND:
      // The swap chain covers the whole client area.
      return 1;

    case WM_SETFOCUS:
      input.m_bWindowFocused = true;
      ev.m_bFocusChanged = true;
      pWindow->UpdateModifiers();
      return 0;

    case WM_KILLFOCUS:
      input.m_bWindowFocused = false;
      ev.m_bFocusChanged = true;
      pWindow->ReleaseAllButtons();
      input.m_Modifiers = plUiModifiers();
      pWindow->m_uiPendingHighSurrogate = 0;
      pWindow->SetImeComposition(plUiImeComposition());
      return 0;

    case WM_NCHITTEST:
      if (pWindow->m_bDockCaption && !::IsZoomed(hWnd))
      {
        const auto hit = ::DefWindowProcW(hWnd, msg, wParam, lParam);
        return hit == HTCAPTION ? HTCLIENT : hit;
      }
      break;

    case WM_MOUSEMOVE:
    {
      pWindow->RecordPointer(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      if (!pWindow->m_bTrackingMouseLeave)
      {
        TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0};
        pWindow->m_bTrackingMouseLeave = ::TrackMouseEvent(&tme) != FALSE;
      }

      const plUiVec2 vPos(GET_X_LPARAM(lParam) / pWindow->m_fDpiScale, GET_Y_LPARAM(lParam) / pWindow->m_fDpiScale);
      if (vPos != input.m_vMousePos)
      {
        input.m_vMousePos = vPos;
        ev.m_bMouseMoved = true;
      }
      return 0;
    }

    case WM_MOUSELEAVE:
      pWindow->m_bTrackingMouseLeave = false;

      // While a button is held the window has the capture and keeps getting moves, so the position only goes away
      // when nothing is held.
      if (!input.IsButtonDown(plUiMouseButton::Left) && !input.IsButtonDown(plUiMouseButton::Right) && !input.IsButtonDown(plUiMouseButton::Middle))
      {
        input.m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
        ev.m_bMouseMoved = true;
      }
      return 0;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      pWindow->m_bAltAlone = false;
      pWindow->OnButton(plUiMouseButton::Left, true, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
      pWindow->OnButton(plUiMouseButton::Right, true, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
      pWindow->OnButton(plUiMouseButton::Middle, true, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_LBUTTONUP:
      pWindow->OnButton(plUiMouseButton::Left, false, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_RBUTTONUP:
      pWindow->OnButton(plUiMouseButton::Right, false, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;
    case WM_MBUTTONUP:
      pWindow->OnButton(plUiMouseButton::Middle, false, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
      return 0;

    case WM_CAPTURECHANGED:
      // Capture taken away mid-drag (Alt+Tab, a modal dialog) means the button-up goes elsewhere. Release here so no
      // button stays held.
      if (reinterpret_cast<HWND>(lParam) != hWnd)
        pWindow->ReleaseAllButtons();
      return 0;

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    {
      const bool bHorizontal = (msg == WM_MOUSEHWHEEL);
      UINT uiLines = 3;
      ::SystemParametersInfoW(bHorizontal ? SPI_GETWHEELSCROLLCHARS : SPI_GETWHEELSCROLLLINES, 0, &uiLines, 0);

      const float fPage = (bHorizontal ? pWindow->m_ClientSize.width : pWindow->m_ClientSize.height) / pWindow->m_fDpiScale;
      const float fPixels = plUiPlatformWin32Window::WheelDeltaToLogicalPixels(GET_WHEEL_DELTA_WPARAM(wParam), uiLines, fPage);
      if (bHorizontal)
        input.m_vWheel.x += fPixels;
      else
        input.m_vWheel.y += fPixels;
      return 0;
    }

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
      pWindow->UpdateModifiers();

      // Alt held on its own may become a tap; any other key spoils it.
      if (wParam == VK_MENU)
      {
        if ((lParam & (1ll << 30)) == 0)
          pWindow->m_bAltAlone = true;
      }
      else
      {
        pWindow->m_bAltAlone = false;
      }

      const plUiKey key = plUiPlatformWin32Window::TranslateVirtualKey(static_cast<std::uint32_t>(wParam));
      if (key != plUiKey::None)
      {
        plUiKeyEvent& e = input.m_KeyEvents.emplace_back();
        e.m_Key = key;
        e.m_Modifiers = input.m_Modifiers;
        e.m_bRepeat = (lParam & (1ll << 30)) != 0;
      }

      if (msg == WM_KEYDOWN)
        return 0;

      // System keys go on to DefWindowProc so Alt+F4 and Alt+Space keep working; the menu-bar mode that Alt and F10
      // would enter is refused in WM_SYSCOMMAND.
      break;
    }

    case WM_KEYUP:
    case WM_SYSKEYUP:
      pWindow->UpdateModifiers();
      if (wParam == VK_MENU && pWindow->m_bAltAlone)
        input.m_bAltTapped = true;
      pWindow->m_bAltAlone = false;
      if (msg == WM_KEYUP)
        return 0;
      break;

    case WM_SYSCOMMAND:
      // SC_KEYMENU from Alt or F10 alone would enter a modal menu loop and stall the frame loop. Alt+Space still opens
      // the system menu.
      if ((wParam & 0xFFF0) == SC_KEYMENU && lParam != ' ')
        return 0;
      break;

    case WM_MENUCHAR:
      // Alt+letter has no menu to match; close quietly instead of beeping.
      return MAKELRESULT(0, MNC_CLOSE);

    case WM_CHAR:
    {
      std::uint32_t uiCodePoint = 0;
      if (plUiPlatformWin32Window::JoinUtf16(pWindow->m_uiPendingHighSurrogate, static_cast<std::uint16_t>(wParam), uiCodePoint))
        input.m_TypedChars.push_back(uiCodePoint);
      return 0;
    }

    case WM_IME_SETCONTEXT:
      // The text field draws the composition inline, so the IME's own composition window stays hidden. Its candidate
      // window still shows.
      lParam &= ~static_cast<long long>(ISC_SHOWUICOMPOSITIONWINDOW);
      break;

    case WM_IME_STARTCOMPOSITION:
      pWindow->ApplyTextInput();
      return 0;

    case WM_IME_COMPOSITION:
      pWindow->OnImeComposition(lParam);
      return 0;

    case WM_IME_ENDCOMPOSITION:
      pWindow->SetImeComposition(plUiImeComposition());
      return 0;

    case WM_IME_CHAR:
      // The committed text was taken from WM_IME_COMPOSITION already.
      return 0;

    case WM_SETTINGCHANGE:
      // Switching between light and dark app colours broadcasts "ImmersiveColorSet".
      if (lParam != 0 && ::lstrcmpW(reinterpret_cast<LPCWSTR>(lParam), L"ImmersiveColorSet") == 0)
        ev.m_bSystemThemeChanged = true;
      // High contrast and "Animation effects" (plUiPlatformShell::GetDisplaySettings()).
      if (wParam == SPI_SETHIGHCONTRAST || wParam == SPI_SETCLIENTAREAANIMATION)
        ev.m_bSystemThemeChanged = true;
      break;

    case WM_SYSCOLORCHANGE:
      // A different high contrast theme changes the system colours.
      ev.m_bSystemThemeChanged = true;
      break;

    case WM_GETOBJECT:
      if (pWindow->m_pAccessibility != nullptr)
      {
        std::int64_t iResult = 0;
        if (pWindow->m_pAccessibility->HandleGetObject(wParam, lParam, iResult))
          return iResult;
      }
      break;

    case WM_SETCURSOR:
      if (LOWORD(lParam) == HTCLIENT)
      {
        ::SetCursor(::LoadCursorW(nullptr, CursorToWin32Resource(pWindow->m_CurrentCursor)));
        return TRUE;
      }
      break;

    default:
      break;
  }

  return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

plUiPlatformWin32Window::plUiPlatformWin32Window() = default;

plUiPlatformWin32Window::~plUiPlatformWin32Window()
{
  Destroy();

  if (m_pWakeEvent != nullptr)
  {
    ::CloseHandle(static_cast<HANDLE>(m_pWakeEvent));
    m_pWakeEvent = nullptr;
  }
}

plUiResult plUiPlatformWin32Window::Create(const plUiWindowDesc& desc)
{
  Destroy();
  EnablePerMonitorDpiAwareness();

  if (m_pWakeEvent == nullptr)
    m_pWakeEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);

  m_MinSize = desc.m_MinSize;
  m_Pending = plUiWindowEvents();

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = 0;
  wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&UiPlatformWin32WndProc);
  wc.hInstance = ::GetModuleHandleW(nullptr);
  wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
  wc.lpszClassName = kWindowClassName;

  // The class is shared by every window; it stays registered after the first one.
  if (::RegisterClassExW(&wc) == 0 && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
  {
    plUiLog::Error("UiPlatformWin32: RegisterClassExW failed (error {}).", static_cast<std::uint32_t>(::GetLastError()));
    return PLUI_FAILURE;
  }

  const DWORD style = desc.m_bResizable ? WS_OVERLAPPEDWINDOW : (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);

  // The window starts hidden at a provisional size; once it exists its monitor's DPI is known and it is sized to the
  // logical size at that scale.
  const std::wstring sTitleW = plUiUtf8::ToWide(desc.m_sTitle);
  HWND hWnd = ::CreateWindowExW(0, kWindowClassName, sTitleW.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT,
    static_cast<int>(desc.m_Size.width), static_cast<int>(desc.m_Size.height), nullptr, nullptr, wc.hInstance, nullptr);
  if (hWnd == nullptr)
  {
    plUiLog::Error("UiPlatformWin32: CreateWindowExW failed (error {}).", static_cast<std::uint32_t>(::GetLastError()));
    return PLUI_FAILURE;
  }

  m_pHwnd = hWnd;
  m_bRunning = true;
  ::SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

  UpdateDpiScale(::GetDpiForWindow(hWnd));
  m_Pending.m_bDpiChanged = false;

  SIZE windowSize = LogicalClientToWindowSize(hWnd, desc.m_Size, ::GetDpiForWindow(hWnd));

  // A large logical size on a small, highly scaled monitor would not fit; keep the window within the work area.
  MONITORINFO monitorInfo = {};
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (::GetMonitorInfoW(::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo))
  {
    windowSize.cx = plUiMath::Min<LONG>(windowSize.cx, monitorInfo.rcWork.right - monitorInfo.rcWork.left);
    windowSize.cy = plUiMath::Min<LONG>(windowSize.cy, monitorInfo.rcWork.bottom - monitorInfo.rcWork.top);
  }

  ::SetWindowPos(hWnd, nullptr, 0, 0, windowSize.cx, windowSize.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

  RECT client = {};
  ::GetClientRect(hWnd, &client);
  m_ClientSize = plUiSizeU32(static_cast<std::uint32_t>(plUiMath::Max<LONG>(client.right, 1)), static_cast<std::uint32_t>(plUiMath::Max<LONG>(client.bottom, 1)));
  m_Pending.m_bResized = false;

  if (desc.m_bVisible)
    Show();

  return PLUI_SUCCESS;
}

void plUiPlatformWin32Window::EnableAccessibility(plUiAccessTree* pTree, plUiFunction<void()> onActivate, plUiFunction<void()> onWake)
{
  if (m_pAccessibility == nullptr)
    m_pAccessibility = plUiNew<plUiPlatformWin32Accessibility>();

  m_pAccessibility->SetActivateCallback(onActivate);
  m_pAccessibility->SetWakeCallback(onWake);
  m_pAccessibility->Attach(m_pHwnd, pTree);
}

void plUiPlatformWin32Window::RaiseAccessEvents()
{
  if (m_pAccessibility != nullptr)
    m_pAccessibility->RaiseEvents();
}

bool plUiPlatformWin32Window::IsAccessibilityActive() const
{
  return m_pAccessibility != nullptr && m_pAccessibility->IsActive();
}

void plUiPlatformWin32Window::Destroy()
{
  // Screen readers holding elements of this window learn they are gone before the window is.
  if (m_pAccessibility != nullptr)
  {
    m_pAccessibility->Detach();
    plUiDelete(m_pAccessibility);
  }

  if (m_pHwnd != nullptr)
  {
    HWND hWnd = static_cast<HWND>(m_pHwnd);
    ::KillTimer(hWnd, kLiveRenderTimerId);
    ::SetWindowLongPtrW(hWnd, GWLP_USERDATA, 0);

    // The icons below are about to be destroyed; the shared class must not keep pointing at them.
    if (m_pBigIcon != nullptr && ::GetClassLongPtrW(hWnd, GCLP_HICON) == reinterpret_cast<ULONG_PTR>(m_pBigIcon))
      ::SetClassLongPtrW(hWnd, GCLP_HICON, 0);
    if (m_pSmallIcon != nullptr && ::GetClassLongPtrW(hWnd, GCLP_HICONSM) == reinterpret_cast<ULONG_PTR>(m_pSmallIcon))
      ::SetClassLongPtrW(hWnd, GCLP_HICONSM, 0);

    ::DestroyWindow(hWnd);
    m_pHwnd = nullptr;
  }

  if (m_pBigIcon != nullptr)
  {
    ::DestroyIcon(static_cast<HICON>(m_pBigIcon));
    m_pBigIcon = nullptr;
  }

  if (m_pSmallIcon != nullptr)
  {
    ::DestroyIcon(static_cast<HICON>(m_pSmallIcon));
    m_pSmallIcon = nullptr;
  }

  m_bRunning = false;
  m_bInSizeMove = false;
}

bool plUiPlatformWin32Window::PumpEvents(plUiWindowEvents& out_events)
{
  const bool bRunning = DispatchMessages();
  CollectEvents(out_events);
  return bRunning;
}

bool plUiPlatformWin32Window::DispatchMessages()
{
  MSG msg = {};
  while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
  {
    if (msg.message == WM_QUIT)
    {
      m_bRunning = false;
      break;
    }

    ::TranslateMessage(&msg);
    ::DispatchMessageW(&msg);
  }

  return m_bRunning;
}

void plUiPlatformWin32Window::CollectEvents(plUiWindowEvents& out_events)
{
  m_Pending.m_Input.m_fDpiScale = m_fDpiScale;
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

bool plUiPlatformWin32Window::WaitForEvents(plUiDuration timeout)
{
  DWORD uiTimeoutMs = INFINITE;
  if (timeout >= plUiDuration::zero())
    uiTimeoutMs = static_cast<DWORD>(plUiMath::Min(plUiTime::ToMilliseconds(timeout) + 0.999, 24.0 * 3600.0 * 1000.0));

  HANDLE hWake = static_cast<HANDLE>(m_pWakeEvent);
  const DWORD uiCount = hWake != nullptr ? 1 : 0;

  // MWMO_INPUTAVAILABLE also returns for messages that arrived before the call but were not yet removed.
  const DWORD uiResult = ::MsgWaitForMultipleObjectsEx(uiCount, uiCount > 0 ? &hWake : nullptr, uiTimeoutMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
  return uiResult != WAIT_TIMEOUT && uiResult != WAIT_FAILED;
}

void plUiPlatformWin32Window::Wake()
{
  if (m_pWakeEvent != nullptr)
    ::SetEvent(static_cast<HANDLE>(m_pWakeEvent));
}

void plUiPlatformWin32Window::CallLiveRender()
{
  // A frame drawn from here can resize the swap chain, which can send another WM_SIZE; that one is not re-entered.
  if (m_OnLiveRender == nullptr || m_bInLiveRender)
    return;

  m_bInLiveRender = true;
  m_OnLiveRender();
  m_bInLiveRender = false;
}

void plUiPlatformWin32Window::RequestClose()
{
  m_bRunning = false;
  Wake();
}

void plUiPlatformWin32Window::RecordPointer(int x, int y)
{
  POINT point{x, y};
  ::ClientToScreen(static_cast<HWND>(m_pHwnd), &point);
  m_vPointerScreen = {float(point.x), float(point.y)};
}

plUiVec2 plUiPlatformWin32Window::ScreenToLogical(plUiVec2 screen) const
{
  POINT point{LONG(screen.x), LONG(screen.y)};
  ::ScreenToClient(static_cast<HWND>(m_pHwnd), &point);
  return plUiVec2(float(point.x), float(point.y)) / m_fDpiScale;
}

plUiVec2 plUiPlatformWin32Window::GetFrameOrigin() const
{
  RECT r;
  ::GetWindowRect(static_cast<HWND>(m_pHwnd), &r);
  return {float(r.left), float(r.top)};
}

void plUiPlatformWin32Window::EnableDockCaption(plUiPlatformWin32Window& owner)
{
  m_bDockCaption = true;
  ::SetWindowLongPtrW(static_cast<HWND>(m_pHwnd), GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner.m_pHwnd));
}

void plUiPlatformWin32Window::HideTool()
{
  auto hwnd = static_cast<HWND>(m_pHwnd);
  if (::IsWindowVisible(hwnd))
    ::ShowWindow(hwnd, SW_HIDE);
}

void plUiPlatformWin32Window::MoveTool(plUiVec2 origin, bool constrain)
{
  auto hwnd = static_cast<HWND>(m_pHwnd);
  POINT point{LONG(origin.x), LONG(origin.y)};
  if (constrain)
  {
    RECT frame;
    ::GetWindowRect(hwnd, &frame);
    ::OffsetRect(&frame, point.x - frame.left, point.y - frame.top);
    MONITORINFO info = {sizeof(info)};
    if (::GetMonitorInfoW(::MonitorFromRect(&frame, MONITOR_DEFAULTTONEAREST), &info))
    {
      auto work = info.rcWork;
      point.x = plUiMath::Clamp(point.x, work.left, plUiMath::Max(work.left, work.right - (frame.right - frame.left)));
      point.y = plUiMath::Clamp(point.y, work.top, plUiMath::Max(work.top, work.bottom - (frame.bottom - frame.top)));
    }
  }
  ::SetWindowPos(hwnd, HWND_TOP, point.x, point.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void plUiPlatformWin32Window::Show(bool bMaximized)
{
  if (m_pHwnd != nullptr)
    ::ShowWindow(static_cast<HWND>(m_pHwnd), bMaximized ? SW_SHOWMAXIMIZED : SW_SHOW);
}

void plUiPlatformWin32Window::RequestAttention()
{
  if (m_pHwnd == nullptr || ::GetForegroundWindow() == static_cast<HWND>(m_pHwnd))
    return;

  FLASHWINFO info = {};
  info.cbSize = sizeof(info);
  info.hwnd = static_cast<HWND>(m_pHwnd);
  info.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
  ::FlashWindowEx(&info);
}

void plUiPlatformWin32Window::CancelAttention()
{
  if (m_pHwnd == nullptr)
    return;

  FLASHWINFO info = {};
  info.cbSize = sizeof(info);
  info.hwnd = static_cast<HWND>(m_pHwnd);
  info.dwFlags = FLASHW_STOP;
  ::FlashWindowEx(&info);
}

void plUiPlatformWin32Window::SetTitle(plUiStringView sTitle)
{
  if (m_pHwnd == nullptr)
    return;

  const std::wstring sTitleW = plUiUtf8::ToWide(sTitle);
  ::SetWindowTextW(static_cast<HWND>(m_pHwnd), sTitleW.c_str());
}

// Gives the window its icons, and its class too: the Windows 11 taskbar shows the class icon, and a window whose class
// has none gets the generic program icon there even after WM_SETICON. The class is shared, so the newest icon wins.
static void ApplyUiWindowIcons(HWND hWnd, HICON hBig, HICON hSmall)
{
  ::SendMessageW(hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
  ::SendMessageW(hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
  ::SetClassLongPtrW(hWnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(hBig));
  ::SetClassLongPtrW(hWnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(hSmall));
}

plUiResult plUiPlatformWin32Window::SetIconFromFile(plUiStringView sIcoPath)
{
  if (m_pHwnd == nullptr)
    return PLUI_FAILURE;

  HWND hWnd = static_cast<HWND>(m_pHwnd);
  const UINT uiDpi = ::GetDpiForWindow(hWnd);

  plUiString sPath(sIcoPath);
  plUiPath::MakeClean(sPath);
  plUiString8::ReplaceAll(sPath, "/", "\\");
  const std::wstring sPathW = plUiUtf8::ToWide(sPath);

  HICON hBig = static_cast<HICON>(::LoadImageW(nullptr, sPathW.c_str(), IMAGE_ICON, ::GetSystemMetricsForDpi(SM_CXICON, uiDpi), ::GetSystemMetricsForDpi(SM_CYICON, uiDpi), LR_LOADFROMFILE));
  HICON hSmall = static_cast<HICON>(::LoadImageW(nullptr, sPathW.c_str(), IMAGE_ICON, ::GetSystemMetricsForDpi(SM_CXSMICON, uiDpi), ::GetSystemMetricsForDpi(SM_CYSMICON, uiDpi), LR_LOADFROMFILE));
  if (hBig == nullptr || hSmall == nullptr)
  {
    if (hBig != nullptr)
      ::DestroyIcon(hBig);
    if (hSmall != nullptr)
      ::DestroyIcon(hSmall);

    plUiLog::Warning("UiPlatformWin32: Could not load the window icon '{}'.", sIcoPath);
    return PLUI_FAILURE;
  }

  ApplyUiWindowIcons(hWnd, hBig, hSmall);

  if (m_pBigIcon != nullptr)
    ::DestroyIcon(static_cast<HICON>(m_pBigIcon));
  if (m_pSmallIcon != nullptr)
    ::DestroyIcon(static_cast<HICON>(m_pSmallIcon));

  m_pBigIcon = hBig;
  m_pSmallIcon = hSmall;
  return PLUI_SUCCESS;
}

plUiResult plUiPlatformWin32Window::SetIconFromResource(std::uint32_t uiResourceId)
{
  if (m_pHwnd == nullptr)
    return PLUI_FAILURE;

  HWND hWnd = static_cast<HWND>(m_pHwnd);
  const UINT uiDpi = ::GetDpiForWindow(hWnd);
  HINSTANCE hInstance = ::GetModuleHandleW(nullptr);

  // Icons loaded with LR_SHARED belong to the system and are never destroyed.
  HICON hBig = static_cast<HICON>(::LoadImageW(hInstance, MAKEINTRESOURCEW(uiResourceId), IMAGE_ICON, ::GetSystemMetricsForDpi(SM_CXICON, uiDpi), ::GetSystemMetricsForDpi(SM_CYICON, uiDpi), LR_SHARED));
  HICON hSmall = static_cast<HICON>(::LoadImageW(hInstance, MAKEINTRESOURCEW(uiResourceId), IMAGE_ICON, ::GetSystemMetricsForDpi(SM_CXSMICON, uiDpi), ::GetSystemMetricsForDpi(SM_CYSMICON, uiDpi), LR_SHARED));
  if (hBig == nullptr || hSmall == nullptr)
  {
    plUiLog::Warning("UiPlatformWin32: Could not load icon resource {}.", uiResourceId);
    return PLUI_FAILURE;
  }

  ApplyUiWindowIcons(hWnd, hBig, hSmall);
  return PLUI_SUCCESS;
}

void plUiPlatformWin32Window::Maximize()
{
  if (m_pHwnd != nullptr)
    ::ShowWindow(static_cast<HWND>(m_pHwnd), SW_MAXIMIZE);
}

void plUiPlatformWin32Window::Minimize()
{
  if (m_pHwnd != nullptr)
    ::ShowWindow(static_cast<HWND>(m_pHwnd), SW_MINIMIZE);
}

void plUiPlatformWin32Window::Restore()
{
  if (m_pHwnd != nullptr)
    ::ShowWindow(static_cast<HWND>(m_pHwnd), SW_RESTORE);
}

bool plUiPlatformWin32Window::IsMaximized() const
{
  return m_pHwnd != nullptr && ::IsZoomed(static_cast<HWND>(m_pHwnd)) != FALSE;
}

bool plUiPlatformWin32Window::IsMinimized() const
{
  return m_pHwnd != nullptr && ::IsIconic(static_cast<HWND>(m_pHwnd)) != FALSE;
}

bool plUiPlatformWin32Window::GetPlacement(plUiWindowPlacement& out_placement) const
{
  if (m_pHwnd == nullptr)
    return false;

  WINDOWPLACEMENT wp = {};
  wp.length = sizeof(wp);
  if (!::GetWindowPlacement(static_cast<HWND>(m_pHwnd), &wp))
    return false;

  out_placement.m_iX = wp.rcNormalPosition.left;
  out_placement.m_iY = wp.rcNormalPosition.top;
  out_placement.m_iWidth = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
  out_placement.m_iHeight = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
  out_placement.m_bMaximized = (wp.showCmd == SW_SHOWMAXIMIZED) || ((wp.flags & WPF_RESTORETOMAXIMIZED) != 0 && wp.showCmd == SW_SHOWMINIMIZED);
  return true;
}

plUiResult plUiPlatformWin32Window::SetPlacement(const plUiWindowPlacement& placement)
{
  if (m_pHwnd == nullptr || placement.m_iWidth <= 0 || placement.m_iHeight <= 0)
    return PLUI_FAILURE;

  const RECT rect = {placement.m_iX, placement.m_iY, placement.m_iX + placement.m_iWidth, placement.m_iY + placement.m_iHeight};
  if (::MonitorFromRect(&rect, MONITOR_DEFAULTTONULL) == nullptr)
    return PLUI_FAILURE;

  HWND hWnd = static_cast<HWND>(m_pHwnd);
  const bool bVisible = ::IsWindowVisible(hWnd) != FALSE;

  WINDOWPLACEMENT wp = {};
  wp.length = sizeof(wp);
  wp.rcNormalPosition = rect;
  wp.showCmd = bVisible ? (placement.m_bMaximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL) : SW_HIDE;
  if (!::SetWindowPlacement(hWnd, &wp))
    return PLUI_FAILURE;

  return PLUI_SUCCESS;
}

void plUiPlatformWin32Window::SetCursor(plUiCursor cursor)
{
  if (m_CurrentCursor == cursor)
    return;

  m_CurrentCursor = cursor;

  // Only change the visible cursor while it is over the client area; WM_SETCURSOR keeps it from then on.
  POINT pt = {};
  if (m_pHwnd != nullptr && ::GetCursorPos(&pt) && ::WindowFromPoint(pt) == static_cast<HWND>(m_pHwnd))
  {
    ::ScreenToClient(static_cast<HWND>(m_pHwnd), &pt);
    RECT client = {};
    ::GetClientRect(static_cast<HWND>(m_pHwnd), &client);
    if (::PtInRect(&client, pt))
      ::SetCursor(::LoadCursorW(nullptr, CursorToWin32Resource(cursor)));
  }
}

void plUiPlatformWin32Window::SetTextInput(const plUiTextInputRequest& request)
{
  if (m_bTextInputApplied && m_TextInput == request)
    return;

  m_TextInput = request;
  ApplyTextInput();
}

void plUiPlatformWin32Window::ApplyTextInput()
{
  if (m_pHwnd == nullptr)
    return;

  HWND hWnd = static_cast<HWND>(m_pHwnd);
  m_bTextInputApplied = true;

  // Without a field that takes composed text the IME is detached, so keys go straight to the UI.
  if (!m_TextInput.m_bActive || !m_TextInput.m_bAllowIme)
  {
    ::ImmAssociateContextEx(hWnd, nullptr, 0);
    SetImeComposition(plUiImeComposition());
    return;
  }

  ::ImmAssociateContextEx(hWnd, nullptr, IACE_DEFAULT);

  HIMC hImc = ::ImmGetContext(hWnd);
  if (hImc == nullptr)
    return;

  const plUiRect& caret = m_TextInput.m_CaretRect;
  const LONG iLeft = static_cast<LONG>(caret.x * m_fDpiScale);
  const LONG iTop = static_cast<LONG>(caret.y * m_fDpiScale);
  const LONG iRight = static_cast<LONG>((caret.x + caret.width) * m_fDpiScale + 0.5f);
  const LONG iBottom = static_cast<LONG>((caret.y + caret.height) * m_fDpiScale + 0.5f);

  COMPOSITIONFORM composition = {};
  composition.dwStyle = CFS_POINT;
  composition.ptCurrentPos = {iLeft, iTop};
  ::ImmSetCompositionWindow(hImc, &composition);

  // The candidate list opens below the caret and avoids covering it.
  CANDIDATEFORM candidate = {};
  candidate.dwIndex = 0;
  candidate.dwStyle = CFS_EXCLUDE;
  candidate.ptCurrentPos = {iLeft, iBottom};
  candidate.rcArea = {iLeft, iTop, iRight, iBottom};
  ::ImmSetCandidateWindow(hImc, &candidate);

  ::ImmReleaseContext(hWnd, hImc);
}

void plUiPlatformWin32Window::SetImeComposition(const plUiImeComposition& composition)
{
  plUiInputState& input = m_Pending.m_Input;
  if (input.m_Ime == composition)
    return;

  input.m_Ime = composition;
  input.m_bImeChanged = true;
}

void plUiPlatformWin32Window::OnImeComposition(long long lParam)
{
  HWND hWnd = static_cast<HWND>(m_pHwnd);
  HIMC hImc = ::ImmGetContext(hWnd);
  if (hImc == nullptr)
    return;

  auto readString = [&](DWORD uiIndex, plUiArray<std::uint16_t>& out_units)
  {
    out_units.clear();
    const LONG iBytes = ::ImmGetCompositionStringW(hImc, uiIndex, nullptr, 0);
    if (iBytes <= 0)
      return;

    out_units.resize(static_cast<std::uint32_t>(iBytes) / sizeof(WCHAR));
    ::ImmGetCompositionStringW(hImc, uiIndex, out_units.data(), static_cast<DWORD>(out_units.size() * sizeof(WCHAR)));
  };

  plUiArray<std::uint16_t> units;

  // The committed text arrives first; the next composition, if the user goes on typing, follows in the same message.
  if ((lParam & GCS_RESULTSTR) != 0)
  {
    readString(GCS_RESULTSTR, units);
    std::uint16_t uiPending = 0;
    for (std::uint16_t uiUnit : units)
    {
      std::uint32_t uiCodePoint = 0;
      if (JoinUtf16(uiPending, uiUnit, uiCodePoint))
        m_Pending.m_Input.m_TypedChars.push_back(uiCodePoint);
    }
  }

  plUiImeComposition composition;
  if ((lParam & GCS_COMPSTR) != 0)
  {
    readString(GCS_COMPSTR, units);

    plUiArray<std::uint8_t> attributes;
    const LONG iAttrBytes = ::ImmGetCompositionStringW(hImc, GCS_COMPATTR, nullptr, 0);
    if (iAttrBytes > 0)
    {
      attributes.resize(static_cast<std::uint32_t>(iAttrBytes));
      ::ImmGetCompositionStringW(hImc, GCS_COMPATTR, attributes.data(), static_cast<DWORD>(attributes.size()));
    }

    const std::int32_t iCursor = ::ImmGetCompositionStringW(hImc, GCS_CURSORPOS, nullptr, 0);
    ConvertImeComposition(units, iCursor < 0 ? static_cast<std::int32_t>(units.size()) : iCursor, attributes, composition);
  }

  ::ImmReleaseContext(hWnd, hImc);

  // A message without a composition string ends the composition (a commit, or the user cancelled it).
  SetImeComposition(composition);
}

void plUiPlatformWin32Window::ConvertImeComposition(plUiSpan<const std::uint16_t> text, std::int32_t iCursor, plUiSpan<const std::uint8_t> attributes, plUiImeComposition& out_composition)
{
  out_composition.Clear();

  // The UTF-8 byte offset at every UTF-16 index, and at the end. The low half of a surrogate pair maps to the end of
  // its character, so offsets always land on character boundaries.
  plUiSmallArray<std::uint32_t, 64> byteAt;
  plUiString sText;
  const std::uint32_t uiCount = text.size();
  for (std::uint32_t i = 0; i < uiCount;)
  {
    byteAt.push_back(sText.size());

    std::uint32_t uiCodePoint = text[i];
    const bool bPair = uiCodePoint >= 0xD800 && uiCodePoint <= 0xDBFF && i + 1 < uiCount && text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF;
    if (bPair)
      uiCodePoint = 0x10000 + ((uiCodePoint - 0xD800) << 10) + (static_cast<std::uint32_t>(text[i + 1]) - 0xDC00);
    else if (uiCodePoint >= 0xD800 && uiCodePoint <= 0xDFFF)
      uiCodePoint = 0xFFFD;

    plUiUtf8::Append(sText, uiCodePoint);
    if (bPair)
      byteAt.push_back(sText.size());

    i += bPair ? 2 : 1;
  }
  byteAt.push_back(sText.size());

  auto offsetAt = [&](std::int32_t iIndex)
  { return byteAt[static_cast<std::uint32_t>(plUiMath::Clamp(iIndex, 0, static_cast<std::int32_t>(uiCount)))]; };

  out_composition.m_sText = sText;
  out_composition.m_uiCaret = offsetAt(iCursor);

  std::int32_t iFirst = -1;
  std::int32_t iLast = -1;
  const std::uint32_t uiAttrCount = plUiMath::Min(static_cast<std::uint32_t>(attributes.size()), uiCount);
  for (std::uint32_t i = 0; i < uiAttrCount; ++i)
  {
    if (attributes[i] == ATTR_TARGET_CONVERTED || attributes[i] == ATTR_TARGET_NOTCONVERTED)
    {
      if (iFirst < 0)
        iFirst = static_cast<std::int32_t>(i);
      iLast = static_cast<std::int32_t>(i);
    }
  }

  if (iFirst >= 0)
  {
    out_composition.m_uiTargetStart = offsetAt(iFirst);
    out_composition.m_uiTargetEnd = offsetAt(iLast + 1);
  }
}

void plUiPlatformWin32Window::OnButton(plUiMouseButton button, bool bDown, std::int32_t iX, std::int32_t iY)
{
  plUiInputState& input = m_Pending.m_Input;
  HWND hWnd = static_cast<HWND>(m_pHwnd);
  RecordPointer(iX, iY);
  const int iButton = static_cast<int>(button);

  const plUiVec2 vPos(iX / m_fDpiScale, iY / m_fDpiScale);
  if (vPos != input.m_vMousePos)
  {
    input.m_vMousePos = vPos;
    m_Pending.m_bMouseMoved = true;
  }

  UpdateModifiers();

  if (bDown)
  {
    // The window keeps the capture while any button is held.
    if (::GetCapture() != hWnd)
      ::SetCapture(hWnd);

    input.m_ButtonDown[iButton] = true;
    input.m_ButtonPressed[iButton] = true;

    const std::uint32_t uiNow = static_cast<std::uint32_t>(::GetMessageTime());
    const plUiVec2 vPhysical(static_cast<float>(iX), static_cast<float>(iY));
    const plUiVec2 vMaxDistance(static_cast<float>(::GetSystemMetrics(SM_CXDOUBLECLK)) * 0.5f, static_cast<float>(::GetSystemMetrics(SM_CYDOUBLECLK)) * 0.5f);
    m_uiLastClickCount = NextClickCount(m_uiLastClickCount, m_LastClickButton == button, uiNow - m_uiLastClickTime, ::GetDoubleClickTime(), vPhysical - m_vLastClickPos, vMaxDistance);
    m_LastClickButton = button;
    m_uiLastClickTime = uiNow;
    m_vLastClickPos = vPhysical;

    input.m_uiClickCount = m_uiLastClickCount;
    return;
  }

  if (!input.m_ButtonDown[iButton])
    return;

  input.m_ButtonDown[iButton] = false;
  input.m_ButtonReleased[iButton] = true;

  // Clear the state first: ReleaseCapture() sends WM_CAPTURECHANGED synchronously.
  if (!input.IsButtonDown(plUiMouseButton::Left) && !input.IsButtonDown(plUiMouseButton::Right) && !input.IsButtonDown(plUiMouseButton::Middle) && ::GetCapture() == hWnd)
    ::ReleaseCapture();
}

void plUiPlatformWin32Window::ReleaseAllButtons()
{
  plUiInputState& input = m_Pending.m_Input;
  for (int i = 0; i < static_cast<int>(plUiMouseButton::Count); ++i)
  {
    if (input.m_ButtonDown[i])
    {
      input.m_bPointerCancelled = true;
      input.m_ButtonDown[i] = false;
      input.m_ButtonReleased[i] = true;
    }
  }
}

void plUiPlatformWin32Window::UpdateModifiers()
{
  plUiModifiers& mods = m_Pending.m_Input.m_Modifiers;
  mods.m_bCtrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
  mods.m_bShift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
  mods.m_bAlt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
}

void plUiPlatformWin32Window::UpdateDpiScale(std::uint32_t uiDpi)
{
  const float fScale = uiDpi > 0 ? static_cast<float>(uiDpi) / USER_DEFAULT_SCREEN_DPI : 1.0f;
  if (fScale == m_fDpiScale)
    return;

  // Keep the logical mouse position on the same physical pixel.
  plUiInputState& input = m_Pending.m_Input;
  if (input.m_vMousePos.x > -10000.0f)
    input.m_vMousePos *= m_fDpiScale / fScale;

  m_fDpiScale = fScale;
  m_Pending.m_bDpiChanged = true;

  // The IME's caret rectangle is in physical pixels: the next SetTextInput() places it again at the new scale, even
  // though the logical request did not change.
  m_bTextInputApplied = false;
}

bool plUiPlatformWin32Window::GetClipboardText(plUiString& out_sText)
{
  out_sText.clear();
  if (!::OpenClipboard(nullptr))
    return false;

  HANDLE hData = ::GetClipboardData(CF_UNICODETEXT);
  if (hData != nullptr)
  {
    const wchar_t* pWide = static_cast<const wchar_t*>(::GlobalLock(hData));
    if (pWide != nullptr)
    {
      const plUiString sUtf8(plUiUtf8::FromWide(pWide));
      out_sText = plUiStringView(sUtf8);
      ::GlobalUnlock(hData);
    }
  }
  ::CloseClipboard();
  return !out_sText.empty();
}

bool plUiPlatformWin32Window::SetClipboardText(plUiStringView sText)
{
  if (!::OpenClipboard(nullptr))
    return false;

  ::EmptyClipboard();
  const std::wstring sWide = plUiUtf8::ToWide(sText);
  const size_t uiBytes = (sWide.size() + 1) * sizeof(wchar_t);

  bool bSuccess = false;
  HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, uiBytes);
  if (hMem != nullptr)
  {
    void* pDst = ::GlobalLock(hMem);
    if (pDst != nullptr)
    {
      std::memcpy(pDst, sWide.c_str(), uiBytes);
      ::GlobalUnlock(hMem);

      // The clipboard owns the memory only once SetClipboardData succeeds.
      bSuccess = ::SetClipboardData(CF_UNICODETEXT, hMem) != nullptr;
    }

    if (!bSuccess)
      ::GlobalFree(hMem);
  }

  ::CloseClipboard();
  return bSuccess;
}

plUiKey plUiPlatformWin32Window::TranslateVirtualKey(std::uint32_t uiVirtualKey)
{
  if (uiVirtualKey >= 'A' && uiVirtualKey <= 'Z')
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::A) + (uiVirtualKey - 'A'));

  if (uiVirtualKey >= '0' && uiVirtualKey <= '9')
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::Key0) + (uiVirtualKey - '0'));

  if (uiVirtualKey >= VK_NUMPAD0 && uiVirtualKey <= VK_NUMPAD9)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::Key0) + (uiVirtualKey - VK_NUMPAD0));

  if (uiVirtualKey >= VK_F1 && uiVirtualKey <= VK_F12)
    return static_cast<plUiKey>(static_cast<std::uint32_t>(plUiKey::F1) + (uiVirtualKey - VK_F1));

  for (const KeyMapping& mapping : kKeyMappings)
  {
    if (mapping.m_uiVirtualKey == uiVirtualKey)
      return mapping.m_Key;
  }

  return plUiKey::None;
}

std::uint32_t plUiPlatformWin32Window::GetVirtualKey(plUiKey key)
{
  const std::uint32_t k = static_cast<std::uint32_t>(key);

  if (key >= plUiKey::A && key <= plUiKey::Z)
    return 'A' + (k - static_cast<std::uint32_t>(plUiKey::A));

  if (key >= plUiKey::Key0 && key <= plUiKey::Key9)
    return '0' + (k - static_cast<std::uint32_t>(plUiKey::Key0));

  if (key >= plUiKey::F1 && key <= plUiKey::F12)
    return VK_F1 + (k - static_cast<std::uint32_t>(plUiKey::F1));

  for (const KeyMapping& mapping : kKeyMappings)
  {
    if (mapping.m_Key == key)
      return mapping.m_uiVirtualKey;
  }

  return 0;
}

float plUiPlatformWin32Window::WheelDeltaToLogicalPixels(std::int32_t iWheelDelta, std::uint32_t uiLinesPerNotch, float fPagePixels)
{
  const float fNotches = static_cast<float>(iWheelDelta) / static_cast<float>(WHEEL_DELTA);
  if (uiLinesPerNotch == WHEEL_PAGESCROLL)
    return fNotches * fPagePixels;

  return fNotches * static_cast<float>(uiLinesPerNotch) * kWheelLinePixels;
}

bool plUiPlatformWin32Window::JoinUtf16(std::uint16_t& ref_uiPendingHighSurrogate, std::uint16_t uiUnit, std::uint32_t& out_uiCodePoint)
{
  if (uiUnit >= 0xD800 && uiUnit <= 0xDBFF)
  {
    ref_uiPendingHighSurrogate = uiUnit;
    return false;
  }

  std::uint32_t uiCodePoint = uiUnit;
  if (uiUnit >= 0xDC00 && uiUnit <= 0xDFFF)
  {
    // A low surrogate without its high half is dropped.
    if (ref_uiPendingHighSurrogate == 0)
      return false;

    uiCodePoint = 0x10000 + ((static_cast<std::uint32_t>(ref_uiPendingHighSurrogate) - 0xD800) << 10) + (static_cast<std::uint32_t>(uiUnit) - 0xDC00);
  }

  ref_uiPendingHighSurrogate = 0;

  if (uiCodePoint < 32 || (uiCodePoint >= 0x7F && uiCodePoint < 0xA0))
    return false;

  out_uiCodePoint = uiCodePoint;
  return true;
}

std::uint8_t plUiPlatformWin32Window::NextClickCount(std::uint8_t uiPreviousCount, bool bSameButton, std::uint32_t uiMillisecondsSincePrevious, std::uint32_t uiDoubleClickMilliseconds, const plUiVec2& vDistancePixels, const plUiVec2& vMaxDistancePixels)
{
  const bool bContinues = bSameButton && uiPreviousCount > 0 && uiPreviousCount < 3 && uiMillisecondsSincePrevious <= uiDoubleClickMilliseconds &&
                          plUiMath::Abs(vDistancePixels.x) <= vMaxDistancePixels.x && plUiMath::Abs(vDistancePixels.y) <= vMaxDistancePixels.y;
  return bContinues ? static_cast<std::uint8_t>(uiPreviousCount + 1) : 1;
}
