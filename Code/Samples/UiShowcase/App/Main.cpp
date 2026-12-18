// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiShowcase/App/ShowcaseApp.h>

namespace
{
  struct ShowcaseOptions
  {
    plUiString m_sSnapshotPath;
    plUiBench::Options m_Bench;
    std::uint32_t m_uiTab = TabStage;
    plUiAccent m_Accent = plUiAccent::Plasma;
    bool m_bLight = false;
    bool m_bBench = false;
    float m_fFeather = 1.0f;
    bool m_bStill = false;
    bool m_bNoSettings = false;
    bool m_bChoseView = false; ///< --tab, --accent, --light or --still: the window starts as asked, not as last left
    plUiSizeU32 m_Size = plUiSizeU32(ShowcaseLayout::kDefaultWidth, ShowcaseLayout::kDefaultHeight);
    ShowcaseOverlay m_Overlay = ShowcaseOverlay::None;
    std::uint32_t m_uiDebugOverlay = plUiDebugOverlayFlags::None;
  };

  ShowcaseOverlay ParseOverlay(plUiStringView sName)
  {
    const char* const kNames[] = {"none", "menu", "context", "modal", "message", "input", "confirm", "tooltip", "sheet", "palette", "popover"};
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(kNames); ++i)
    {
      if (plUiString8::IsEqualNoCase(sName, kNames[i]))
        return static_cast<ShowcaseOverlay>(i);
    }
    return ShowcaseOverlay::None;
  }

  /// --snapshot <path.bmp> | --tab 0-9 | --accent <name or 0-14> | --light | --bench | --size WxH | --overlay <name> | --feather <px> | --still | --no-settings
  /// | --debug-overlay[=bounds,ids,focus,hover,active,stats] | --access-tree
  ///
  /// --debug-overlay starts with the library's debug overlay showing, as F12 does; --access-tree is its old name.
  /// --bench renders every page headless under scripted input and prints its frame timings. It takes --bench-page,
  /// --bench-scenario, --bench-frames, --bench-warmup, --bench-zones, --bench-sample, --bench-json and --dpi (see
  /// plUiBench::Options in BenchCommon/UiBenchHarness.h).
  ///
  /// --still holds the animation at the moment --snapshot draws, so a window or a browser tab can be compared with a
  /// snapshot. A window opened without --tab, --accent, --light or --still comes back on the tab, theme and accent it
  /// was left on.
  ShowcaseOptions ParseCommandLine(int argc, const char** argv)
  {
    ShowcaseOptions options;
    options.m_Bench.Parse(argc, argv);
    options.m_uiDebugOverlay = plUiDebugOverlayFlags::FromCommandLine(argc, argv);
    for (int i = 1; i < argc; ++i)
    {
      for (const char* szViewOption : {"--tab", "--accent", "--light", "--still"})
        options.m_bChoseView |= plUiStringView(argv[i]) == plUiStringView(szViewOption);

      const bool bHasValue = i + 1 < argc;
      if (bHasValue && (plUiStringView(argv[i]) == plUiStringView("--snapshot") || plUiStringView(argv[i]) == plUiStringView("-snapshot")))
        options.m_sSnapshotPath = argv[++i];
      else if (bHasValue && plUiStringView(argv[i]) == plUiStringView("--size"))
      {
        int w = 0;
        int h = 0;
        if (sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w >= 320 && h >= 240)
          options.m_Size = plUiSizeU32(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h));
      }
      else if (bHasValue && plUiStringView(argv[i]) == plUiStringView("--overlay"))
        options.m_Overlay = ParseOverlay(argv[++i]);
      else if (bHasValue && plUiStringView(argv[i]) == plUiStringView("--tab"))
        options.m_uiTab = plUiMath::Min<std::uint32_t>(static_cast<std::uint32_t>(atoi(argv[++i])), TabCount - 1);
      else if (bHasValue && plUiStringView(argv[i]) == plUiStringView("--feather"))
        options.m_fFeather = plUiMath::Max(static_cast<float>(atof(argv[++i])), 0.0f);
      else if (bHasValue && plUiStringView(argv[i]) == plUiStringView("--accent"))
      {
        // A preset name such as "teal", or its index in plUiAccent.
        const char* szAccent = argv[++i];
        if (!plUiTheme::FindAccent(szAccent, options.m_Accent))
          options.m_Accent = static_cast<plUiAccent>(plUiMath::Min<std::uint32_t>(static_cast<std::uint32_t>(atoi(szAccent)), plUiTheme::kAccentCount - 1));
      }
      else if (plUiStringView(argv[i]) == plUiStringView("--light"))
        options.m_bLight = true;
      else if (plUiStringView(argv[i]) == plUiStringView("--bench"))
        options.m_bBench = true;
      else if (plUiStringView(argv[i]) == plUiStringView("--still"))
        options.m_bStill = true;
      else if (plUiStringView(argv[i]) == plUiStringView("--no-settings"))
        options.m_bNoSettings = true;
      else if (plUiStringView(argv[i]) == plUiStringView("--access-tree"))
        options.m_uiDebugOverlay = plUiDebugOverlayFlags::All;
    }
    return options;
  }
} // namespace

int main(int argc, const char** argv)
{
  const ShowcaseOptions options = ParseCommandLine(argc, argv);
#if PLUI_PLATFORM_WINDOWS
  if (options.m_Bench.m_bAllocations)
    plUiBench::AllocationTracer::Get().Install();
#endif

  // The benchmark and snapshot modes render offscreen without a window.
  plUiAppDesc desc;
  desc.m_sTitle = "Plasma UI";
  desc.m_Size = plUiSizeU32(ShowcaseLayout::kDefaultWidth, ShowcaseLayout::kDefaultHeight);
  desc.m_MinSize = plUiSizeU32(960, 600);
  if (!options.m_bNoSettings)
    desc.m_sAppName = "PlasmaUIShowcase";
  desc.m_bHeadless = options.m_bBench || !options.m_sSnapshotPath.empty();
  desc.m_uiDebugOverlay = options.m_uiDebugOverlay;

  int iExitCode = 1;
  {
    // On the heap: in the browser the app keeps running after main() returns.
    plUiApp* pUiApp = plUiNew<plUiApp>();
    ShowcaseApp* pApp = plUiNew<ShowcaseApp>(*pUiApp);
    plUiApp& uiApp = *pUiApp;
    ShowcaseApp& app = *pApp;
    app.m_uiTab = options.m_uiTab;
    app.m_Accent = options.m_Accent;
    app.m_bLight = options.m_bLight;
    app.m_bHeadless = desc.m_bHeadless;
    app.m_Overlay = options.m_Overlay;
    app.m_fGeometryFeather = options.m_fFeather;
    app.m_Size = options.m_Size;
    app.m_bRestoreSettings = !options.m_bChoseView;
    if (options.m_bStill)
      app.HoldAnimation();

    if (uiApp.Startup(desc).Failed() || !app.InitializeResources())
    {
      plUiLog::Error("UiShowcase: Failed to start the GPU backend, the window or the fonts.");
#if PLUI_PLATFORM_WEB
      plUiAppWindow::ReportFatalError("The showcase could not start its GPU backend or load its fonts. The browser console has the details.");
#endif
    }
    else if (options.m_bBench)
      iExitCode = app.RunBenchmark(options.m_Bench);
    else if (!options.m_sSnapshotPath.empty())
      iExitCode = app.RunSnapshot(options.m_sSnapshotPath.c_str());
    else
    {
      iExitCode = app.RunInteractive();
#if PLUI_PLATFORM_WEB
      // The page draws the showcase's frames from here on, until the tab closes.
      return iExitCode;
#endif
    }

    app.ShutdownResources();
    uiApp.Shutdown();
    plUiDelete(pApp);
    plUiDelete(pUiApp);
  }

  return iExitCode;
}
