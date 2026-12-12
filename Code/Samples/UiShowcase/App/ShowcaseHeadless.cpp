// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

#include <thread>

// The headless modes: --bench renders every page under scripted input and prints its frame timings, --snapshot renders
// one page offscreen and writes it to a BMP. Neither opens a window.

namespace
{
  constexpr float kBenchFrameSeconds = 0.016f;
} // namespace

bool ShowcaseApp::CreateOffscreenSwapChain()
{
  m_SwapChain = m_Backend.CreateSwapChain(nullptr, m_Size, false);
  return m_SwapChain != plUiInvalidSwapChainId;
}

bool ShowcaseApp::RenderOffscreenFrame(float fDeltaSeconds)
{
  m_fFixedDeltaSeconds = fDeltaSeconds;
  const bool bOk = m_App.RenderFrame(m_SwapChain, m_Size, m_fOffscreenDpiScale, m_SnapshotInput, std::bind_front(&ShowcaseApp::OnFrame, this)).Succeeded();
  ++m_uiOverlayFrame;
  return bOk;
}

plUiBench::ScenarioResult ShowcaseApp::BenchScenario(std::uint32_t uiTab, plUiBench::Scenario scenario, const plUiBench::Options& options)
{
  using namespace plUiBench;

  // Each scenario starts from the same view: the first page state, theme and motion, no focus, nothing held.
  const bool bLight = m_bLight;
  const plUiAccent accent = m_Accent;
  const bool bMotion = m_bMotion;
  const bool bPlaying = m_Motion.m_bPlaying;
  SelectTab(uiTab);
  m_SnapshotInput = plUiInputState();

  const float fW = m_Size.width / m_fOffscreenDpiScale;
  const float fH = m_Size.height / m_fOffscreenDpiScale;
  const plUiRect view(0.0f, ShowcaseLayout::kTopBarHeight, fW, fH - ShowcaseLayout::kTopBarHeight - ShowcaseLayout::kBottomBarHeight);

  ScenarioResult result = MeasureScenario(m_App, scenario, view, options, m_SnapshotInput, [this]() { RenderOffscreenFrame(kBenchFrameSeconds); }, [this]() { return m_Ui.HasAnyFocus(); });
  result.m_sPage = ShowcaseAssets::kTabNames[uiTab];
  result.m_Size = m_Size;
  result.m_fDpiScale = m_fOffscreenDpiScale;
  result.m_uiVertices = m_uiVertices;
  result.m_uiBatches = m_uiBatches;

  // Let go of everything: release the button, close what the scenario opened, drop the focus.
  for (std::uint32_t i = 0; i < 3; ++i)
  {
    m_SnapshotInput = plUiInputState();
    plUiKeyEvent escape;
    escape.m_Key = plUiKey::Escape;
    m_SnapshotInput.m_KeyEvents.push_back(escape);
    RenderOffscreenFrame(kBenchFrameSeconds);
  }
  m_SnapshotInput = plUiInputState();
  m_Ui.ClearFocus();
  m_bLight = bLight;
  m_Accent = accent;
  m_bMotion = bMotion;
  m_Motion.m_bPlaying = bPlaying;
  RenderOffscreenFrame(kBenchFrameSeconds);
  m_Backend.WaitIdle();
  return result;
}

int ShowcaseApp::RunBenchmark(const plUiBench::Options& options)
{
  using namespace plUiBench;

  m_fOffscreenDpiScale = options.m_fDpiScale;
  if (!CreateOffscreenSwapChain())
    return 1;

  RaisePriority(options.m_iCore);
  std::printf("UiShowcase benchmark: %u warm-up, %u measured and %u profiled frames per scenario. Times in ms; cpu is the whole frame (build, submit, present calls).\n",
    options.m_uiWarmupFrames, options.m_uiFrames, options.m_uiZoneFrames);
  PrintHeader();

  std::vector<ScenarioResult> results;
  for (std::uint32_t uiTab = 0; uiTab < TabCount; ++uiTab)
  {
    if (!options.WantsPage(ShowcaseAssets::kTabNames[uiTab]))
      continue;

    for (std::uint32_t s = 0; s < static_cast<std::uint32_t>(Scenario::Count); ++s)
    {
      const Scenario scenario = static_cast<Scenario>(s);
      if (!options.WantsScenario(scenario))
        continue;

      results.push_back(BenchScenario(uiTab, scenario, options));
      PrintResult(results.back());
      PrintZones(results.back());
    }
  }

  if (!options.m_sJsonPath.empty() && !WriteJson(options.m_sJsonPath.c_str(), "UiShowcase", results))
    return 1;
  return 0;
}

int ShowcaseApp::RunSnapshot(const char* szSnapshotPath)
{
  if (!CreateOffscreenSwapChain())
    return 1;

  // Fixed animation time so snapshots are repeatable.
  m_fTime = kSnapshotTime;

  // The note list's context menu and the tooltip open at the mouse, which rests on a widget the Windows page places.
  // A frame without the overlay lays the page out and records where those widgets are.
  if (m_uiTab == TabWindows && (m_Overlay == ShowcaseOverlay::Context || m_Overlay == ShowcaseOverlay::Tooltip))
  {
    const ShowcaseOverlay overlay = m_Overlay;
    m_Overlay = ShowcaseOverlay::None;
    RenderOffscreenFrame(0.0f);
    m_Backend.WaitIdle();
    m_Overlay = overlay;
    m_uiOverlayFrame = 0;
    m_SnapshotInput.m_vMousePos = overlay == ShowcaseOverlay::Context ? m_Windows.m_vWinContextSpot : m_Windows.m_vWinTooltipSpot;
  }

  // A tooltip only shows after the mouse rests on its owner, so the hover runs over real time before the read-back.
  if (m_uiTab == TabWindows && m_Overlay == ShowcaseOverlay::Tooltip)
  {
    RenderOffscreenFrame(0.0f);
    m_Backend.WaitIdle();
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
  }

  // The first frame warms up pipelines and uploads. The second measures one frame, whose build time seeds the
  // smoothed figure, so the stats in the snapshot show a real number. The third is the frame that is read back.
  RenderOffscreenFrame(0.0f);
  m_Backend.WaitIdle();
  RenderOffscreenFrame(0.0f);
  m_fBuildMs = m_App.GetStats().m_fBuildMs + m_App.GetStats().m_fSubmitMs;
  RenderOffscreenFrame(0.0f);

  plUiReadbackImage img;
  const bool bOk = m_Backend.ReadbackSwapChain(m_SwapChain, img).Succeeded() && ShowcaseAssets::WriteBmpFile(szSnapshotPath, img);
  if (!bOk)
  {
    plUiLog::Error("UiShowcase: Failed to write snapshot '{}'.", szSnapshotPath);
    return 1;
  }

  plUiLog::Success("UiShowcase: Wrote {}x{} GPU snapshot of {} view to '{}' ({} batches, {} verts).", img.m_uiWidth, img.m_uiHeight, ShowcaseAssets::kTabNames[m_uiTab], szSnapshotPath, m_uiBatches, m_uiVertices);
  if (m_uiTab == TabSurface)
    m_Surface.VerifyRamp(img);
  return 0;
}
