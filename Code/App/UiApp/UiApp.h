// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiRect.h>
#include <atomic>
#include <memory>
#include <UiBase/UiTime.h>
#include <UiApp/UiAppDLL.h>
#include <UiApp/UiAppPlatform.h>
#include <UiApp/UiAppSettings.h>
#include <UiApp/UiTaskQueue.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiFontFreeType/UiFontFreeType.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiDebugOverlay.h>
#include <UiWidgets/UiTheme.h>

class plUiFrameScheduler;

/// \brief Startup options for plUiApp. Sizes are in logical pixels.
///
/// The strings and the span are views: plUiApp only reads them during Startup() and keeps no reference to them, so
/// what they point to only has to outlive that call.
struct plUiAppDesc
{
  plUiStringView m_sTitle = "Plasma UI";
  plUiSizeU32 m_Size = plUiSizeU32(1280, 800);
  plUiSizeU32 m_MinSize = plUiSizeU32(640, 400);

  /// Window icon from an .ico file, or from an icon resource of the executable when m_uiIconResourceId is not 0.
  plUiStringView m_sIconPath;
  std::uint32_t m_uiIconResourceId = 0;

  /// Folder name under the user's app-data folder for the settings file. Empty keeps settings in memory only.
  plUiStringView m_sAppName;
  plUiStringView m_sSettingsFileName = "Settings.json";

  /// Saves the window placement in the settings on Shutdown() and restores it on Startup().
  bool m_bRestoreWindowPlacement = true;

  bool m_bVSync = true;
  bool m_bDebugLayer = false;

  /// No window and no swap chain: the backend, fonts, context and settings start, and the owner renders through
  /// RenderFrame() into a swap chain of its own (for snapshots, benchmarks and tests). Run() is not available.
  bool m_bHeadless = false;
  bool m_bStartHidden = false; ///< Host will position and show the window without activation.

  /// Code points baked into every font besides printable ASCII and the default set (degree, multiplication sign,
  /// dashes, quotes, bullet, ellipsis, arrows, check mark).
  plUiSpan<const std::uint32_t> m_ExtraCodepoints;

  /// The key that shows and hides the debug overlay (see GetDebugOverlay()); plUiKey::None turns it off.
  plUiKey m_DebugOverlayKey = plUiKey::F12;

  /// Shows the debug overlay from the first frame with these plUiDebugOverlayFlags, for example
  /// plUiDebugOverlayFlags::FromCommandLine(argc, argv) for --debug-overlay. None starts with it hidden.
  std::uint32_t m_uiDebugOverlay = plUiDebugOverlayFlags::None;
};

/// \brief Frame counters and the timings of the last frame. Useful to confirm that an idle app stops drawing.
struct plUiAppStats
{
  std::uint64_t m_uiFramesDrawn = 0;
  std::uint64_t m_uiWaits = 0;     ///< times the loop went to sleep
  std::uint32_t m_uiFontBakes = 0; ///< font bake passes (one at startup, one per DPI step change)
  float m_fBuildMs = 0.0f;    ///< building the UI on the CPU: the sum of the three below
  float m_fSubmitMs = 0.0f;   ///< submitting the canvases to the backend
  float m_fPresentMs = 0.0f;  ///< waiting for the back buffer and presenting

  float m_fBeginFrameMs = 0.0f; ///< part of m_fBuildMs: font texture refresh, input and plUiContext::BeginFrame()
  float m_fWidgetsMs = 0.0f;    ///< part of m_fBuildMs: the frame callback, which builds the widgets and their draw list
  float m_fEndFrameMs = 0.0f;   ///< part of m_fBuildMs: plUiContext::EndFrame() (popups, overlays, accessibility)
};

/// \brief An application shell: window, GPU backend and swap chain, fonts, widget context, theme, settings and an
/// event-driven frame loop.
///
/// On Windows it uses the Win32 window host and the DX12 backend; in the browser (WebAssembly) the canvas host and the
/// WebGPU backend (see UiAppPlatform.h). The same app code builds for both.
///
/// Frames are drawn on demand only. The loop sleeps until input arrives, a thread calls Wake() or PostToUiThread(),
/// a timer is due or a widget's RequestRedraw() comes due. After a frame with input one more frame is drawn so hover
/// state settles. While the window is sized or moved the loop keeps drawing from inside Windows' modal loop. In the
/// browser the same decisions schedule requestAnimationFrame callbacks instead of sleeping.
///
/// The app is the context's plUiPlatformServices (clipboard, RequestRedraw). Fonts are baked for every plUiFontSlot
/// from system fonts and re-baked when the window moves to a monitor with a different scale step. The browser has no
/// system fonts, so there the fonts come from the files UiPlatformWeb bundles (preloaded into /Fonts).
class PLUI_APP_API plUiApp : public plUiPlatformServices
{
  PLUI_DISALLOW_COPY_AND_ASSIGN(plUiApp);

public:
  /// Builds the UI of one frame. client is the window's client area in logical pixels.
  using FrameCallback = plUiFunction<void(plUiContext& ref_ui, const plUiRect& client)>;

  /// Submits extra canvases after the main one, for example world-space panels. screenView describes the main canvas.
  using SubmitCallback = plUiFunction<void(plUiSwapChainBackend& ref_backend, const plUiViewParams& screenView)>;

  plUiApp();
  ~plUiApp();

  plUiResult Startup(const plUiAppDesc& desc);

  /// Runs the frame loop until the window closes or RequestQuit() is called. Returns the process exit code.
  ///
  /// In the browser a program must return to the page between frames, so Run() hands the loop to the page's animation
  /// frames and returns 0 at once. The app keeps running after main() returns: create it, and everything onFrame
  /// uses, on the heap, and do not call Shutdown().
  int Run(FrameCallback onFrame);

  /// One independent, resizable tool window on the same UI thread. Windows interactive hosts only.
  /// Its callback runs between main frames. Close is deferred until both callbacks have returned.
  /// Use HasToolWindow() on the next main frame to detect a native close and restore docked content.
  bool CanOpenToolWindow() const;
  plUiResult OpenToolWindow(const plUiAppDesc& desc, FrameCallback onFrame);
  bool HasToolWindow() const { return m_pToolWindow != nullptr; }
  void CloseToolWindow();
  void RedrawToolWindow();
  plUiAppWindow* GetToolWindow() { return m_pToolWindow ? &m_pToolWindow->m_Window : nullptr; }

  /// Saves the settings and the window placement, then releases fonts, swap chain, window and backend.
  void Shutdown();

  /// Ends Run() after the current frame. Safe to call from any thread.
  void RequestQuit();

  /// Wakes the loop so it runs queued tasks and checks timers. Safe to call from any thread.
  void Wake();

  /// Queues task to run on the UI thread at the start of the next loop pass and wakes the loop. Safe to call from any thread.
  void PostToUiThread(plUiFunction<void()> task);

  /// The UI thread's task queue, for plUiProcess and plUiDirectoryWatcher.
  plUiTaskQueue& GetTaskQueue() { return m_Tasks; }

  /// Calls callback on the UI thread fSeconds from now, and every fSeconds after that when bRepeat is set. A timer
  /// that fires makes the loop draw a frame. Returns an id for RemoveTimer().
  std::uint32_t AddTimer(float fSeconds, bool bRepeat, plUiFunction<void()> callback);
  void RemoveTimer(std::uint32_t uiTimerId);

  void SetSubmitCallback(SubmitCallback onSubmit) { m_OnSubmit = onSubmit; }

  /// Called on the UI thread when the system switches between light and dark app colours, or changes high contrast or
  /// reduced motion, with the light setting (see plUiPlatformShell::IsSystemLightTheme()). Apps that match the system
  /// theme make and set their theme in it, with plUiTheme::MakeForSystem() and
  /// plUiPlatformShell::GetDisplaySettings().
  using SystemThemeCallback = plUiFunction<void(bool bLight)>;
  void SetSystemThemeCallback(SystemThemeCallback onChange) { m_OnSystemTheme = onChange; }

  /// Flashes the window's taskbar button until the user brings it to the front, for example when a long task
  /// finished in the background. Does nothing while the window is in the foreground or when headless.
  void RequestAttention();

  /// Builds one frame with onFrame and renders it into uiSwapChain. Run() uses it for the window; headless owners
  /// call it with a swap chain of their own. targetSize is in physical pixels.
  plUiResult RenderFrame(plUiSwapChainId uiSwapChain, plUiSizeU32 targetSize, float fDpiScale, const plUiInputState& input, FrameCallback onFrame);

  // --- Accessors ---

  plUiAppWindow& GetWindow() { return m_Window; }
  const plUiAppWindow& GetWindow() const { return m_Window; }
  plUiAppBackend& GetBackend() { return m_pOwner ? m_pOwner->GetBackend() : m_Backend; }
  const plUiAppBackend& GetBackend() const { return m_pOwner ? m_pOwner->GetBackend() : m_Backend; }
  plUiContext& GetContext() { return m_Context; }
  const plUiContext& GetContext() const { return m_Context; }
  plUiAppSettings& GetSettings() { return m_Settings; }
  const plUiAppSettings& GetSettings() const { return m_Settings; }
  const plUiAppStats& GetStats() const { return m_Stats; }

  /// The main canvas of the frame being built or last built.
  const plUiDrawOutput& GetDrawOutput() const { return m_DrawOutput; }

  const plUiTheme& GetTheme() const { return m_Theme; }
  void SetTheme(const plUiTheme& theme);

  /// The baked font in slot. Its address stays the same for the app's lifetime, also across DPI re-bakes.
  const plUiBakedFont& GetFont(plUiFontSlot slot) const { return m_Fonts[static_cast<std::uint32_t>(slot)]; }

  /// Logical to physical pixel scale of the window (1 when headless).
  float GetDpiScale() const;

  /// Seconds since the previous frame, at most 0.1, for animations.
  float GetFrameDeltaSeconds() const { return m_fDeltaSeconds; }

  /// Seconds since Startup(), as passed to plUiContext::BeginFrame().
  float GetTimeSeconds() const;

  /// The debug overlay: widget bounds and IDs, the focused, hovered and active widget, and frame statistics, drawn
  /// over everything. plUiAppDesc::m_DebugOverlayKey (F12) shows and hides it, and code can too. While it shows widget
  /// bounds the app builds the accessibility tree. Its timings leave out the overlay's own drawing.
  plUiDebugOverlay& GetDebugOverlay() { return m_DebugOverlay; }
  const plUiDebugOverlay& GetDebugOverlay() const { return m_DebugOverlay; }

  // --- plUiPlatformServices ---

  bool GetClipboardText(plUiString& out_sText) override;
  bool SetClipboardText(plUiStringView sText) override;
  void RequestRedraw(float fDelaySeconds = 0.0f) override;

private:
  struct Timer
  {
    std::uint32_t m_uiId = 0;
    plUiTimePoint m_Due;
    plUiDuration m_Interval;
    bool m_bRepeat = false;
    plUiFunction<void()> m_Callback;
  };

  plUiResult BakeFonts(float fDpiScale);
#if PLUI_PLATFORM_WEB
  /// One animation frame of the browser loop that Run() starts.
  void RunBrowserFrame();
#endif
  void ReleaseFonts();
  void Tick();
  bool RunDueTimers(plUiTimePoint now);
  plUiDuration GetWaitTimeout(plUiTimePoint now) const;
  void SaveWindowPlacement();
  void UpdateDebugOverlayTree();

  plUiAppWindow m_Window;
  plUiAppBackend m_Backend;
  plUiApp* m_pOwner = nullptr; ///< Owned tools share the render device and compatible font atlases.
  bool m_bSharedFonts = false;
  plUiSwapChainId m_SwapChain = plUiInvalidSwapChainId;
  plUiContext m_Context;
  plUiTheme m_Theme;
  plUiAppSettings m_Settings;
  plUiAppStats m_Stats;

  plUiBakedFont m_Fonts[static_cast<std::uint32_t>(plUiFontSlot::Count)];
  bool m_bOwnsFontTexture[static_cast<std::uint32_t>(plUiFontSlot::Count)] = {};
  float m_fFontBakeScale = 0.0f;
  plUiArray<std::uint32_t> m_Codepoints;

  plUiTaskQueue m_Tasks;
  std::unique_ptr<plUiFrameScheduler> m_pScheduler;
  std::unique_ptr<plUiApp> m_pToolWindow;
  plUiArray<Timer> m_Timers;
  std::uint32_t m_uiNextTimerId = 1;

  plUiDrawOutput m_DrawOutput;
  plUiDrawBuilder m_DrawBuilder;
  FrameCallback m_OnFrame;
  SubmitCallback m_OnSubmit;
  SystemThemeCallback m_OnSystemTheme;
  plUiDebugOverlay m_DebugOverlay;
  bool m_bDebugOverlayTree = false; ///< the overlay turned the accessibility tree on

  plUiTimePoint m_StartTime;
  plUiTimePoint m_LastFrameTime;
  float m_fDeltaSeconds = 0.0f;
  std::atomic<bool> m_bQuitRequested;
  bool m_bStarted = false;
  bool m_bHeadless = false;
  bool m_bRestorePlacement = true;
};
