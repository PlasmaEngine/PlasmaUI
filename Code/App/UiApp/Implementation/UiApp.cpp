// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiProfile.h>
#include <UiApp/Implementation/UiFrameScheduler.h>
#include <UiApp/UiApp.h>
#include <UiCore/Drawing/UiDrawBuilder.h>

namespace
{
  constexpr float kMaxFrameSeconds = 0.1f; ///< clamps the animation step after a stall or a long idle

  /// Code points every font gets besides printable ASCII.
  constexpr std::uint32_t kDefaultCodepoints[] = {
    0x00B0, // degree
    0x00B7, // middle dot
    0x00D7, // multiplication sign
    0x2013, // en dash
    0x2014, // em dash
    0x2018, 0x2019, 0x201C, 0x201D, // curly quotes
    0x2022, // bullet
    0x2026, // ellipsis
    0x2190, 0x2191, 0x2192, 0x2193, // arrows
    0x2713, // check mark
  };

  /// System font files per slot, tried in order. A slot without any falls back to an earlier slot.
  struct FontSlotSpec
  {
    const char* m_Files[3];
    bool m_bDisplay;
    plUiFontSlot m_Fallback;
  };

#if PLUI_PLATFORM_WEB
  // The browser has no system fonts. UiPlatformWeb bundles open fonts (Fonts/, SIL Open Font License) that the
  // program preloads into /Fonts: Selawik, which shares Segoe UI's metrics, and Cascadia Mono. Selawik has no black
  // italic, so the display face is its bold.
  constexpr FontSlotSpec kFontSlots[] = {
    {{"selawk.ttf", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"selawksb.ttf", "selawkb.ttf", nullptr}, false, plUiFontSlot::Body},
    {{"selawkl.ttf", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"selawkb.ttf", nullptr, nullptr}, true, plUiFontSlot::SemiBold},
    {{"CascadiaMono-Regular.ttf", nullptr, nullptr}, false, plUiFontSlot::Body},
  };
#elif PLUI_PLATFORM_LINUX
  // fontconfig patterns: the desktop's own sans-serif and monospace faces in the weights each slot wants. fontconfig
  // answers with the closest installed face, so a missing weight gives a near one rather than none.
  constexpr FontSlotSpec kFontSlots[] = {
    {{"sans-serif", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"sans-serif:weight=semibold", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"sans-serif:weight=light", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"sans-serif:weight=black:slant=italic", nullptr, nullptr}, true, plUiFontSlot::SemiBold},
    {{"monospace", nullptr, nullptr}, false, plUiFontSlot::Body},
  };
#else
  constexpr FontSlotSpec kFontSlots[] = {
    {{"segoeui.ttf", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"seguisb.ttf", "segoeuib.ttf", nullptr}, false, plUiFontSlot::Body},
    {{"segoeuil.ttf", nullptr, nullptr}, false, plUiFontSlot::Body},
    {{"seguibli.ttf", "segoeuiz.ttf", "segoeuib.ttf"}, true, plUiFontSlot::SemiBold},
    {{"consola.ttf", "CascadiaMono.ttf", nullptr}, false, plUiFontSlot::Body},
  };
#endif
  static_assert(PLUI_ARRAY_SIZE(kFontSlots) == static_cast<std::uint32_t>(plUiFontSlot::Count));

  /// The display face renders large, so its bake resolution stops at twice the base to keep its atlas bounded.
  constexpr float kMaxDisplayBakeScale = 2.0f;
} // namespace

plUiApp::plUiApp()
  : m_pScheduler(std::make_unique<plUiFrameScheduler>())
{
}

plUiApp::~plUiApp()
{
  Shutdown();
}

plUiResult plUiApp::Startup(const plUiAppDesc& desc)
{
  if (m_bStarted)
    return PLUI_FAILURE;

  m_bHeadless = desc.m_bHeadless;
  m_bRestorePlacement = desc.m_bRestoreWindowPlacement && !desc.m_sAppName.empty();
  m_StartTime = plUiTime::Now();
  m_LastFrameTime = m_StartTime;
  m_Theme = plUiTheme::Make(false);
  m_bQuitRequested.store(false);
  m_DebugOverlay.SetHotkey(desc.m_DebugOverlayKey);
  if (desc.m_uiDebugOverlay != plUiDebugOverlayFlags::None)
  {
    m_DebugOverlay.SetFlags(desc.m_uiDebugOverlay);
    m_DebugOverlay.SetVisible(true);
  }

  m_Codepoints.clear();
  plUiAppend(m_Codepoints, std::span(kDefaultCodepoints));
  for (std::uint32_t cp : desc.m_ExtraCodepoints)
  {
    if (!plUiContains(m_Codepoints, cp))
      m_Codepoints.push_back(cp);
  }

  if (!desc.m_sAppName.empty())
  {
    if (m_Settings.Load(plUiAppSettings::GetDefaultFilePath(desc.m_sAppName, desc.m_sSettingsFileName)).Failed())
      plUiLog::Warning("plUiApp: Could not read the settings file '{}'.", m_Settings.GetFilePath());
  }

  if (!m_pOwner && GetBackend().Initialize(desc.m_bDebugLayer).Failed())
  {
    plUiLog::Error("plUiApp: Could not initialise the GPU backend.");
#if PLUI_PLATFORM_WEB
    plUiString sMessage(plUiAppBackend::GetUnavailableReason());
    if (sMessage.empty())
      sMessage = "WebGPU could not be started.";
    plUiAppWindow::ReportFatalError(sMessage);
#endif
    return PLUI_FAILURE;
  }

  m_bStarted = true;

  bool bShowMaximized = false;
  if (!m_bHeadless)
  {
    plUiWindowDesc windowDesc;
    windowDesc.m_sTitle = desc.m_sTitle;
    windowDesc.m_Size = desc.m_Size;
    windowDesc.m_MinSize = desc.m_MinSize;
    windowDesc.m_bVisible = false;

    if (m_Window.Create(windowDesc).Failed())
    {
      plUiLog::Error("plUiApp: Could not create the window.");
      Shutdown();
      return PLUI_FAILURE;
    }

    if (desc.m_uiIconResourceId != 0)
      m_Window.SetIconFromResource(desc.m_uiIconResourceId).IgnoreResult();
    else if (!desc.m_sIconPath.empty())
      m_Window.SetIconFromFile(desc.m_sIconPath).IgnoreResult();

    if (m_bRestorePlacement)
    {
      plUiWindowPlacement placement;
      placement.m_iX = static_cast<std::int32_t>(m_Settings.GetInt("Window.X"));
      placement.m_iY = static_cast<std::int32_t>(m_Settings.GetInt("Window.Y"));
      placement.m_iWidth = static_cast<std::int32_t>(m_Settings.GetInt("Window.Width"));
      placement.m_iHeight = static_cast<std::int32_t>(m_Settings.GetInt("Window.Height"));
      placement.m_bMaximized = m_Settings.GetBool("Window.Maximized");
      if (m_Window.SetPlacement(placement).Succeeded())
        bShowMaximized = placement.m_bMaximized;
    }

    m_SwapChain = GetBackend().CreateSwapChain(m_Window.GetNativeHandle(), m_Window.GetClientSize(), desc.m_bVSync);
    if (m_SwapChain == plUiInvalidSwapChainId)
    {
      plUiLog::Error("plUiApp: Could not create the window swap chain.");
      Shutdown();
      return PLUI_FAILURE;
    }

    m_Window.SetLiveRenderCallback(std::bind_front(&plUiApp::Tick, this));
    m_Tasks.SetWakeCallback(std::bind_front(&plUiApp::Wake, this));

    // The accessibility tree stays off, and costs nothing, until a screen reader asks for it. Its actions arrive on
    // the screen reader's thread and are carried out by the next frame.
    m_Context.SetAccessibilityName(desc.m_sTitle);
    m_Window.EnableAccessibility(
      &m_Context.GetAccessTree(),
      [this]()
      {
        m_Context.SetAccessibilityEnabled(true);
        RequestRedraw(0.0f);
      },
      [this]()
      { PostToUiThread([this]() { RequestRedraw(0.0f); }); });
  }

  if (BakeFonts(GetDpiScale()).Failed())
  {
    plUiLog::Error("plUiApp: Could not bake the UI fonts.");
    Shutdown();
    return PLUI_FAILURE;
  }

  m_Context.SetPlatformServices(this);

  if (!m_bHeadless && !desc.m_bStartHidden)
    m_Window.Show(bShowMaximized);

  return PLUI_SUCCESS;
}

bool plUiApp::CanOpenToolWindow() const
{
#if PLUI_PLATFORM_WINDOWS
  return m_bStarted && !m_bHeadless && !m_pToolWindow;
#else
  return false;
#endif
}

plUiResult plUiApp::OpenToolWindow(const plUiAppDesc& desc, FrameCallback onFrame)
{
  if (!CanOpenToolWindow() || desc.m_bHeadless || onFrame == nullptr)
    return PLUI_FAILURE;

  auto tool = std::make_unique<plUiApp>();
  tool->m_pOwner = this;
  if (tool->Startup(desc).Failed())
    return PLUI_FAILURE;

  tool->SetTheme(m_Theme);
  tool->m_OnFrame = std::move(onFrame);
  m_pToolWindow = std::move(tool);
  return PLUI_SUCCESS;
}

void plUiApp::CloseToolWindow()
{
  if (m_pToolWindow)
    m_pToolWindow->RequestQuit();
}

void plUiApp::RedrawToolWindow()
{
  if (m_pToolWindow)
    m_pToolWindow->RequestRedraw();
}

int plUiApp::Run(FrameCallback onFrame)
{
  if (!m_bStarted || m_bHeadless)
    return 1;

  m_OnFrame = onFrame;
  m_pScheduler->NotifyChange();

#if PLUI_PLATFORM_WEB
  // A page cannot block in a loop. The browser calls RunBrowserFrame() on its animation frames from now on, so the
  // app, and whatever onFrame uses, must outlive main(): create them on the heap and do not shut down.
  m_Window.SetFrameCallback(std::bind_front(&plUiApp::RunBrowserFrame, this));
  m_Window.RequestFrame(plUiDuration::zero());
  return 0;
#endif

  while (m_Window.DispatchMessages() && !m_bQuitRequested)
  {
    Tick();

    // Win32 dispatches messages for all windows on this thread. Each one collects its own
    // events and uses its own DPI, fonts, swap chain and redraw deadlines.
    if (m_pToolWindow)
    {
      auto& tool = *m_pToolWindow;
      if (!tool.m_bQuitRequested && tool.m_Window.DispatchMessages())
        tool.Tick();
      else
        tool.m_bQuitRequested = true;
      if (tool.m_bQuitRequested)
      {
        m_pToolWindow.reset();
        RequestRedraw();
      }
    }

    const auto now = plUiTime::Now();
    plUiDuration timeout = GetWaitTimeout(now);
    if (m_pToolWindow)
    {
      const auto other = m_pToolWindow->GetWaitTimeout(now);
      if (timeout < plUiDuration::zero() || (other >= plUiDuration::zero() && other < timeout))
        timeout = other;
    }
    if (timeout == plUiDuration::zero())
      continue;

    ++m_Stats.m_uiWaits;
    m_Window.WaitForEvents(timeout);
  }

  m_pToolWindow.reset();
  m_OnFrame = FrameCallback();
  return 0;
}

#if PLUI_PLATFORM_WEB
void plUiApp::RunBrowserFrame()
{
  if (!m_bStarted || m_bQuitRequested || !m_Window.DispatchMessages())
  {
    // A page cannot end itself; it stops drawing and the tab shows the last frame.
    m_Window.SetFrameCallback({});
    m_OnFrame = FrameCallback();
    return;
  }

  Tick();

  // The same decision as the desktop loop's wait: draw again next animation frame, after a delay, or only when an
  // event, a wake or a posted task asks for a frame.
  const plUiDuration timeout = GetWaitTimeout(plUiTime::Now());
  if (timeout < plUiDuration::zero())
    ++m_Stats.m_uiWaits;
  else
    m_Window.RequestFrame(timeout);
}
#endif

void plUiApp::Shutdown()
{
  if (!m_bStarted)
    return;

  m_pToolWindow.reset();
  SaveWindowPlacement();
  if (!m_Settings.GetFilePath().empty() && m_Settings.SaveIfModified().Failed())
    plUiLog::Warning("plUiApp: Could not write the settings file '{}'.", m_Settings.GetFilePath());

  m_Tasks.SetWakeCallback({});
  m_Window.SetLiveRenderCallback({});
  m_Context.SetPlatformServices(nullptr);

  ReleaseFonts();

  // The swap chain must go before the window it presents to.
  if (m_SwapChain != plUiInvalidSwapChainId)
  {
    GetBackend().DestroySwapChain(m_SwapChain);
    m_SwapChain = plUiInvalidSwapChainId;
  }

  m_Window.Destroy();
  if (!m_pOwner)
    GetBackend().Shutdown();

  plUiLog::Debug("plUiApp: {} frames drawn, {} waits, {} font bakes in {:.1f} s.", m_Stats.m_uiFramesDrawn, m_Stats.m_uiWaits, m_Stats.m_uiFontBakes, plUiTime::ToSeconds(plUiTime::Now() - m_StartTime));

  m_bStarted = false;
}

void plUiApp::RequestQuit()
{
  m_bQuitRequested.store(true);
  Wake();
}

void plUiApp::RequestAttention()
{
  if (!m_bHeadless)
    m_Window.RequestAttention();
}

void plUiApp::Wake()
{
  m_Window.Wake();
}

void plUiApp::PostToUiThread(plUiFunction<void()> task)
{
  // The queue's wake callback wakes the loop.
  m_Tasks.Post(std::move(task));
}

std::uint32_t plUiApp::AddTimer(float fSeconds, bool bRepeat, plUiFunction<void()> callback)
{
  Timer& timer = m_Timers.emplace_back();
  timer.m_uiId = m_uiNextTimerId++;
  timer.m_Interval = plUiTime::Seconds(plUiMath::Max(fSeconds, 0.001f));
  timer.m_Due = plUiTime::Now() + timer.m_Interval;
  timer.m_bRepeat = bRepeat;
  timer.m_Callback = callback;
  return timer.m_uiId;
}

void plUiApp::RemoveTimer(std::uint32_t uiTimerId)
{
  for (std::uint32_t i = 0; i < m_Timers.size(); ++i)
  {
    if (m_Timers[i].m_uiId == uiTimerId)
    {
      m_Timers.erase(m_Timers.begin() + i);
      return;
    }
  }
}

void plUiApp::SetTheme(const plUiTheme& theme)
{
  if (m_pToolWindow)
    m_pToolWindow->SetTheme(theme);
  m_Theme = theme;
  m_pScheduler->NotifyChange();
}

float plUiApp::GetDpiScale() const
{
  return m_bHeadless ? 1.0f : m_Window.GetDpiScale();
}

float plUiApp::GetTimeSeconds() const
{
  return static_cast<float>(plUiTime::ToSeconds(plUiTime::Now() - m_StartTime));
}

bool plUiApp::GetClipboardText(plUiString& out_sText)
{
  return plUiAppWindow::GetClipboardText(out_sText);
}

bool plUiApp::SetClipboardText(plUiStringView sText)
{
  return plUiAppWindow::SetClipboardText(sText);
}

void plUiApp::RequestRedraw(float fDelaySeconds)
{
  m_pScheduler->RequestRedraw(plUiTime::Now(), fDelaySeconds);
}

plUiResult plUiApp::RenderFrame(plUiSwapChainId uiSwapChain, plUiSizeU32 targetSize, float fDpiScale, const plUiInputState& input, FrameCallback onFrame)
{
  PLUI_PROFILE_SCOPE("Frame");
  const plUiTimePoint tBuildStart = plUiTime::Now();

  {
    PLUI_PROFILE_SCOPE("Frame.BeginFrame");

    // A font whose atlas grew (plUiFontFreeType::AddCodepoints) gets a new texture before anything draws with it.
    for (std::uint32_t uiSlot = 0; uiSlot < static_cast<std::uint32_t>(plUiFontSlot::Count); ++uiSlot)
    {
      // Rebind on every tool frame. The owner can replace its atlas after a DPI change.
      auto& font = m_bSharedFonts ? m_pOwner->m_Fonts[uiSlot] : m_Fonts[uiSlot];
      const bool refreshed = font.m_uiTextureId != plUiInvalidTextureId && font.IsTextureStale() && plUiFontFreeType::RefreshTexture(GetBackend(), font);
      if (m_bSharedFonts || refreshed)
        m_Context.SetFont(static_cast<plUiFontSlot>(uiSlot), &font.m_Font, font.m_uiTextureId);
      if (refreshed && m_bSharedFonts)
        m_pOwner->m_Context.SetFont(static_cast<plUiFontSlot>(uiSlot), &font.m_Font, font.m_uiTextureId);
    }

    plUiInputState frameInput = input;
    frameInput.m_fDpiScale = fDpiScale;

    // The overlay takes its hotkey, and the mouse over its panels, before the widgets see the input.
    if (m_DebugOverlay.HandleInput(frameInput))
      m_pScheduler->NotifyChange();
    UpdateDebugOverlayTree();

    m_DrawBuilder.Begin(m_DrawOutput, plUiRectU32(0, 0, targetSize.width, targetSize.height), fDpiScale);
    m_Context.BeginFrame(m_DrawBuilder, m_Theme, frameInput, GetTimeSeconds());
  }
  const plUiTimePoint tWidgetsStart = plUiTime::Now();

  {
    PLUI_PROFILE_SCOPE("Frame.Widgets");
    const plUiRect client(0.0f, 0.0f, targetSize.width / fDpiScale, targetSize.height / fDpiScale);
    if (onFrame != nullptr)
      onFrame(m_Context, client);
  }
  const plUiTimePoint tWidgetsEnd = plUiTime::Now();

  {
    PLUI_PROFILE_SCOPE("Frame.EndFrame");
    m_Context.EndFrame();
  }
  const plUiTimePoint tBuildEnd = plUiTime::Now();

  // The overlay draws after EndFrame(), over popups and with the tree this frame published. Its time is left out of
  // the stats it shows.
  if (m_DebugOverlay.IsVisible())
  {
    PLUI_PROFILE_SCOPE("Frame.DebugOverlay");
    plUiDebugOverlayStats overlayStats;
    overlayStats.m_uiFrame = m_Stats.m_uiFramesDrawn;
    overlayStats.m_uiWaits = m_Stats.m_uiWaits;
    overlayStats.m_uiFontBakes = m_Stats.m_uiFontBakes;
    overlayStats.m_fBuildMs = m_Stats.m_fBuildMs;
    overlayStats.m_fBeginFrameMs = m_Stats.m_fBeginFrameMs;
    overlayStats.m_fWidgetsMs = m_Stats.m_fWidgetsMs;
    overlayStats.m_fEndFrameMs = m_Stats.m_fEndFrameMs;
    overlayStats.m_fSubmitMs = m_Stats.m_fSubmitMs;
    overlayStats.m_fPresentMs = m_Stats.m_fPresentMs;
    overlayStats.m_fDeltaSeconds = m_fDeltaSeconds;
    overlayStats.m_fMaxDeltaSeconds = kMaxFrameSeconds;
    m_DebugOverlay.Draw(m_Context, m_DrawBuilder, plUiRect(0.0f, 0.0f, targetSize.width / fDpiScale, targetSize.height / fDpiScale), overlayStats);
  }
  const plUiTimePoint tOverlayEnd = plUiTime::Now();

  plUiResult beginResult = PLUI_SUCCESS;
  {
    PLUI_PROFILE_SCOPE("Frame.Present");
    beginResult = GetBackend().BeginSwapChain(uiSwapChain, true, plUiColor(m_Theme.m_Field));
  }
  if (beginResult.Failed())
    return PLUI_FAILURE;

  const plUiTimePoint tSubmitStart = plUiTime::Now();
  {
    PLUI_PROFILE_SCOPE("Frame.Submit");
    plUiViewParams screenView;
    screenView.m_Viewport = plUiRect(0.0f, 0.0f, static_cast<float>(targetSize.width), static_cast<float>(targetSize.height));
    screenView.m_TargetSize = targetSize;
    GetBackend().SubmitCanvas(m_DrawOutput, screenView);

    if (m_OnSubmit != nullptr)
      m_OnSubmit(GetBackend(), screenView);
  }

  const plUiTimePoint tSubmitEnd = plUiTime::Now();
  plUiResult presentResult = PLUI_SUCCESS;
  {
    PLUI_PROFILE_SCOPE("Frame.Present");
    presentResult = GetBackend().EndSwapChainAndPresent(uiSwapChain);
  }
  const plUiTimePoint tPresentEnd = plUiTime::Now();

  m_Stats.m_fBuildMs = static_cast<float>(plUiTime::ToMilliseconds(tBuildEnd - tBuildStart));
  m_Stats.m_fBeginFrameMs = static_cast<float>(plUiTime::ToMilliseconds(tWidgetsStart - tBuildStart));
  m_Stats.m_fWidgetsMs = static_cast<float>(plUiTime::ToMilliseconds(tWidgetsEnd - tWidgetsStart));
  m_Stats.m_fEndFrameMs = static_cast<float>(plUiTime::ToMilliseconds(tBuildEnd - tWidgetsEnd));
  m_Stats.m_fSubmitMs = static_cast<float>(plUiTime::ToMilliseconds(tSubmitEnd - tSubmitStart));
  m_Stats.m_fPresentMs = static_cast<float>(plUiTime::ToMilliseconds(((tSubmitStart - tOverlayEnd) + (tPresentEnd - tSubmitEnd))));
  ++m_Stats.m_uiFramesDrawn;
  return presentResult;
}

void plUiApp::Tick()
{
  // Ticks also come from the window's live-resize callback, which can arrive before Run() has a frame callback.
  if (!m_bStarted || m_bHeadless || m_OnFrame == nullptr)
    return;

  const plUiTimePoint now = plUiTime::Now();

  if (m_Tasks.RunPending() > 0)
    m_pScheduler->NotifyChange();

  if (RunDueTimers(now))
    m_pScheduler->NotifyChange();

  plUiWindowEvents events;
  m_Window.CollectEvents(events);

  if (events.m_bDpiChanged || (m_bSharedFonts && m_pOwner->m_fFontBakeScale != m_fFontBakeScale))
  {
    BakeFonts(events.m_Input.m_fDpiScale).IgnoreResult();
    m_pScheduler->NotifyChange();
  }

  if (events.m_bSystemThemeChanged)
  {
    if (m_OnSystemTheme != nullptr)
      m_OnSystemTheme(plUiPlatformShell::IsSystemLightTheme());
    m_pScheduler->NotifyChange();
  }

  const plUiSizeU32 clientSize = m_Window.GetClientSize();
  if (!(GetBackend().GetSwapChainSize(m_SwapChain) == clientSize))
  {
    GetBackend().ResizeSwapChain(m_SwapChain, clientSize).IgnoreResult();
    m_pScheduler->NotifyChange();
  }

  if (events.HasEvents())
    m_pScheduler->NotifyInput();

  // A minimised window draws nothing; restoring it sends a size change and a paint request.
  if (m_Window.IsMinimized() || !m_pScheduler->ShouldDraw(now))
    return;

  m_pScheduler->BeginFrame(now);
  m_fDeltaSeconds = plUiMath::Min(static_cast<float>(plUiTime::ToSeconds(now - m_LastFrameTime)), kMaxFrameSeconds);
  m_LastFrameTime = now;

  RenderFrame(m_SwapChain, clientSize, m_Window.GetDpiScale(), events.m_Input, m_OnFrame).IgnoreResult();
  m_Window.SetCursor(m_Context.GetRequestedCursor());
  m_Window.SetTextInput(m_Context.GetTextInputRequest());
  m_Window.RaiseAccessEvents();
}

bool plUiApp::RunDueTimers(plUiTimePoint now)
{
  plUiSmallArray<std::uint32_t, 8> dueIds;
  for (const Timer& timer : m_Timers)
  {
    if (timer.m_Due <= now)
      dueIds.push_back(timer.m_uiId);
  }

  // Callbacks may add or remove timers, so each due timer is looked up again by id.
  for (std::uint32_t uiId : dueIds)
  {
    for (std::uint32_t i = 0; i < m_Timers.size(); ++i)
    {
      if (m_Timers[i].m_uiId != uiId)
        continue;

      plUiFunction<void()> callback = m_Timers[i].m_Callback;
      if (m_Timers[i].m_bRepeat)
        m_Timers[i].m_Due = now + m_Timers[i].m_Interval;
      else
        m_Timers.erase(m_Timers.begin() + i);

      if (callback != nullptr)
        callback();
      break;
    }
  }

  return !dueIds.empty();
}

plUiDuration plUiApp::GetWaitTimeout(plUiTimePoint now) const
{
  if (m_Tasks.HasPending())
    return plUiDuration::zero();

  // While minimised only timers and wakes end the wait; redraw requests wait for the window to come back.
  plUiDuration timeout = m_Window.IsMinimized() ? plUiTime::Seconds(-1.0) : m_pScheduler->GetWaitTimeout(now);
  if (timeout == plUiDuration::zero())
    return timeout;

  for (const Timer& timer : m_Timers)
  {
    const plUiDuration untilDue = timer.m_Due - now;
    if (untilDue <= plUiDuration::zero())
      return plUiDuration::zero();

    if (timeout < plUiDuration::zero() || untilDue < timeout)
      timeout = untilDue;
  }

  return timeout;
}

plUiResult plUiApp::BakeFonts(float fDpiScale)
{
  const float fBakeScale = plUiFontFreeType::GetBakeScaleForDpi(fDpiScale);
  // A child owns its swap chain, never the owner's device or font textures.
  if (m_pOwner && m_pOwner->m_fFontBakeScale == fBakeScale && m_Codepoints == m_pOwner->m_Codepoints)
  {
    if (!m_bSharedFonts)
      ReleaseFonts();
    m_bSharedFonts = true;
    m_fFontBakeScale = fBakeScale;
    return PLUI_SUCCESS;
  }
  if (!m_bSharedFonts && fBakeScale == m_fFontBakeScale)
    return PLUI_SUCCESS;

  plUiFontBakeOptions standardOpts;
  standardOpts.m_uiBaseSize = 48;
  standardOpts.m_uiAtlasSize = 1024;
  standardOpts.m_ExtraCodepoints = m_Codepoints;

  plUiFontBakeOptions displayOpts = standardOpts;
  displayOpts.m_uiBaseSize = 96;
  displayOpts.m_uiAtlasSize = 2048;

  standardOpts = plUiFontFreeType::ScaleBakeOptions(standardOpts, fBakeScale);
  displayOpts = plUiFontFreeType::ScaleBakeOptions(displayOpts, plUiMath::Min(fBakeScale, kMaxDisplayBakeScale));

  constexpr std::uint32_t uiSlotCount = static_cast<std::uint32_t>(plUiFontSlot::Count);
  plUiBakedFont newFonts[uiSlotCount];
  bool bOwned[uiSlotCount] = {};

  for (std::uint32_t uiSlot = 0; uiSlot < uiSlotCount; ++uiSlot)
  {
    const FontSlotSpec& spec = kFontSlots[uiSlot];
    for (const char* szFile : spec.m_Files)
    {
      if (szFile != nullptr && plUiFontFreeType::BakeAndUploadSystemFont(GetBackend(), szFile, spec.m_bDisplay ? displayOpts : standardOpts, newFonts[uiSlot]))
      {
        bOwned[uiSlot] = true;
        break;
      }
    }

    if (bOwned[uiSlot])
      continue;

    // Body is required; the other slots share an earlier slot's font.
    if (uiSlot == 0)
      return PLUI_FAILURE;

    newFonts[uiSlot] = newFonts[static_cast<std::uint32_t>(spec.m_Fallback)];
  }

  // The old textures are destroyed only after the new ones exist; the backend keeps them until the GPU is done.
  ReleaseFonts();

  for (std::uint32_t uiSlot = 0; uiSlot < uiSlotCount; ++uiSlot)
  {
    m_Fonts[uiSlot] = std::move(newFonts[uiSlot]);
    m_bOwnsFontTexture[uiSlot] = bOwned[uiSlot];
    m_Context.SetFont(static_cast<plUiFontSlot>(uiSlot), &m_Fonts[uiSlot].m_Font, m_Fonts[uiSlot].m_uiTextureId);
  }

  m_fFontBakeScale = fBakeScale;
  ++m_Stats.m_uiFontBakes;
  return PLUI_SUCCESS;
}

void plUiApp::ReleaseFonts()
{
  constexpr std::uint32_t uiSlotCount = static_cast<std::uint32_t>(plUiFontSlot::Count);
  for (std::uint32_t uiSlot = 0; uiSlot < uiSlotCount; ++uiSlot)
  {
    if (m_bOwnsFontTexture[uiSlot])
      plUiFontFreeType::Release(GetBackend(), m_Fonts[uiSlot]);

    m_Fonts[uiSlot] = plUiBakedFont();
    m_bOwnsFontTexture[uiSlot] = false;
    m_Context.SetFont(static_cast<plUiFontSlot>(uiSlot), nullptr, plUiInvalidTextureId);
  }

  m_bSharedFonts = false;
  m_fFontBakeScale = 0.0f;
}

void plUiApp::UpdateDebugOverlayTree()
{
  // The overlay's boxes come from the accessibility tree. Hiding it leaves the tree on while a screen reader uses it.
  const bool bNeedsTree = m_DebugOverlay.NeedsAccessTree();
  if (bNeedsTree == m_bDebugOverlayTree)
    return;

  m_bDebugOverlayTree = bNeedsTree;
  m_Context.SetAccessibilityEnabled(bNeedsTree || (!m_bHeadless && m_Window.IsAccessibilityActive()));
}

void plUiApp::SaveWindowPlacement()
{
  if (!m_bRestorePlacement || m_bHeadless || m_Window.GetNativeHandle() == nullptr)
    return;

  plUiWindowPlacement placement;
  if (!m_Window.GetPlacement(placement))
    return;

  m_Settings.SetInt("Window.X", placement.m_iX);
  m_Settings.SetInt("Window.Y", placement.m_iY);
  m_Settings.SetInt("Window.Width", placement.m_iWidth);
  m_Settings.SetInt("Window.Height", placement.m_iHeight);
  m_Settings.SetBool("Window.Maximized", placement.m_bMaximized);
}
