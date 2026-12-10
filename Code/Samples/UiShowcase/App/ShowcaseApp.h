// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiApp/UiApp.h>
#include <BenchCommon/UiBenchHarness.h>

#include <UiShowcase/App/ShowcaseTypes.h>
#include <UiShowcase/Views/Chrome.h>
#include <UiShowcase/Views/ControlsView.h>
#include <UiShowcase/Views/DataView.h>
#include <UiShowcase/Views/MotionView.h>
#include <UiShowcase/Views/StageView.h>
#include <UiShowcase/Views/SurfaceView.h>
#include <UiShowcase/Views/TextView.h>
#include <UiShowcase/Views/ToolsView.h>
#include <UiShowcase/Views/TypeView.h>
#include <UiShowcase/Views/WindowsView.h>

/// The UiShowcase application. This is the boilerplate around the showcase: it hooks a plUiApp (which owns the window,
/// GPU backend, fonts and widget context) up to the pages, runs the frame loop, applies the theme, handles the global
/// shortcuts, saves the view settings, and runs the headless benchmark and snapshot modes.
///
/// Nothing here demonstrates a widget. The UI lives in Views/: one class per page, plus the window chrome.
///
/// - App/ShowcaseApp.cpp       start-up, the frame callback, theme and shortcuts
/// - App/ShowcaseHeadless.cpp  --bench and --snapshot
/// - App/ShowcaseSettings.cpp  restoring and saving the tab, theme and accent, following the system theme
struct ShowcaseApp
{
  explicit ShowcaseApp(plUiApp& ref_app);

  // Lifecycle
  bool InitializeResources();
  void ShutdownResources();

  // Modes
  int RunInteractive();
  /// Renders every page under each scripted scenario and prints the frame timings (see plUiBench::Options).
  int RunBenchmark(const plUiBench::Options& options);
  int RunSnapshot(const char* szSnapshotPath);

  /// Holds the animation where RunSnapshot() draws it, so an interactive window shows the snapshot's moment.
  void HoldAnimation()
  {
    m_fTime = kSnapshotTime;
    m_fFixedDeltaSeconds = 0.0f;
  }

  /// The animation time snapshots are drawn at.
  static constexpr float kSnapshotTime = 1.3f;

  /// Switches page, dropping the keyboard focus and any open dropdown.
  void SelectTab(std::uint32_t uiTab);

  /// Replays a cached draw list into rect with the body and mono fonts.
  void ReplayDrawList(const plUiDrawListWriter& drawList, const plUiRect& rect);

  // --- What the app owns ------------------------------------------------------------------------------------------

  plUiApp& m_App;
  plUiAppBackend& m_Backend;
  plUiContext& m_Ui;
  plUiSwapChainId m_SwapChain = plUiInvalidSwapChainId; ///< offscreen target of the headless modes
  plUiSizeU32 m_Size = plUiSizeU32(ShowcaseLayout::kDefaultWidth, ShowcaseLayout::kDefaultHeight); ///< render target in physical pixels

  /// This frame's input, copied from the context for the pages.
  plUiInputState m_Input;

  const plUiBakedFont& m_Body;
  const plUiBakedFont& m_Semi;
  const plUiBakedFont& m_Display;
  const plUiBakedFont& m_Mono;

  // Navigation, theme and frame statistics
  std::uint32_t m_uiTab = TabStage;
  plUiAccent m_Accent = plUiAccent::Plasma;
  bool m_bLight = false;
  bool m_bAppliedLight = false;                       ///< theme last handed to the app
  plUiAccent m_AppliedAccent = plUiAccent::Count; ///< Count until the first theme is handed over
  plUiDisplaySettings m_DisplaySettings;              ///< the system's high contrast and reduced motion (none when headless)
  bool m_bDisplaySettingsChanged = false;             ///< hands the theme over again on the next ApplyTheme()
  std::uint32_t m_uiThemeRevision = 0;                ///< incremented whenever ApplyTheme() hands a new theme to the app
  bool m_bMotion = true;
  float m_fTime = 0.0f;
  float m_fBuildMs = 0.1f; ///< smoothed CPU time to build and submit one frame
  std::uint32_t m_uiBatches = 0;
  std::uint32_t m_uiVertices = 0;

  // Settings: an interactive window restores the tab, theme and accent unless the command line chose them.
  bool m_bRestoreSettings = false;
  std::uint32_t m_uiSavedTab = plUiInvalidIndex;
  bool m_bSavedLight = false;
  plUiAccent m_SavedAccent = plUiAccent::Count;

  // Snapshot overlays and headless state
  bool m_bHeadless = false;
  float m_fGeometryFeather = 1.0f; ///< The antialiased edge of paths and lines in px (--feather).
  ShowcaseOverlay m_Overlay = ShowcaseOverlay::None;
  std::uint32_t m_uiOverlayFrame = 0; ///< frames rendered so far in snapshot mode
  plUiInputState m_SnapshotInput;
  float m_fOffscreenDpiScale = 1.0f; ///< the DPI scale headless frames render at (--dpi with --bench)

  /// Whether a text field held the focus at the end of the last frame. The context drops the focus on Escape before
  /// the frame is built, so this tells whether Escape was meant for the field.
  bool m_bInputFocusedLastFrame = false;

  /// Animation step of the headless modes. Negative uses the app's frame time.
  float m_fFixedDeltaSeconds = -1.0f;

  // --- The pages ---------------------------------------------------------------------------------------------------
  // Each page keeps its own state. They are declared after the members above, which they read when constructed.

  ShowcaseChrome m_Chrome{*this}; ///< the top bar with the tabs and the bottom bar with the theme and accent pickers
  StageView m_Stage{*this};
  TypeView m_Type{*this};
  SurfaceView m_Surface{*this};
  MotionView m_Motion{*this};
  ControlsView m_Controls{*this};
  DataView m_Data{*this};
  TextView m_Text{*this};
  WindowsView m_Windows{*this};
  ToolsView m_Tools{*this};

private:
  void OnFrame(plUiContext& ref_ui, const plUiRect& client);
  void SubmitWorldCanvases(plUiSwapChainBackend& ref_backend, const plUiViewParams& screenView);
  void HandleShortcuts();
  void Advance(float fDeltaSeconds);
  void ApplyTheme();
  plUiTheme GetCurrentTheme() const;

  // Headless modes (App/ShowcaseHeadless.cpp)
  bool CreateOffscreenSwapChain();
  bool RenderOffscreenFrame(float fDeltaSeconds);
  /// One page under one benchmark scenario: warm-up, measured frames, then an optional profiled pass.
  plUiBench::ScenarioResult BenchScenario(std::uint32_t uiTab, plUiBench::Scenario scenario, const plUiBench::Options& options);

  // Settings and system theme (App/ShowcaseSettings.cpp)
  void StartServices();
  void StopServices();
  void SaveViewSettings();
};
