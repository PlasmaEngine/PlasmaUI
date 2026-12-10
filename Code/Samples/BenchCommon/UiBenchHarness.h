// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// Shared by the headless benchmarks of UiShowcase (--bench) and UiBench: scripted input for each scenario, per-frame
/// timings with min / median / p99, profiling zone totals, a text table and a JSON report, and on Windows an in-process
/// sampling profiler. Header-only, so the samples include it without a module of its own.

#include <UiApp/UiApp.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiProfile.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#if PLUI_PLATFORM_WINDOWS
#  include <UiBase/UiWindows.h>
#  include <dbghelp.h>
#  pragma comment(lib, "dbghelp.lib")
#endif

namespace plUiBench
{
  // --- Scenarios ---

  /// What the scripted input does while a scenario is measured.
  enum class Scenario : std::uint32_t
  {
    Idle,   ///< no input; animations still advance
    Hover,  ///< the mouse sweeps the view on a Lissajous path, a new position every frame
    Scroll, ///< the wheel turns back and forth at points over the view
    Drag,   ///< the left button drags in circles from the view's centre (pans canvases, moves sliders)
    Zoom,   ///< the wheel turns back and forth at the view's centre (zooms canvases)
    Type,   ///< a text field has the focus and takes typed characters and backspaces
    Count
  };

  inline const char* GetScenarioName(Scenario scenario)
  {
    constexpr const char* kNames[] = {"idle", "hover", "scroll", "drag", "zoom", "type"};
    return kNames[static_cast<std::uint32_t>(scenario)];
  }

  inline bool FindScenario(plUiStringView sName, Scenario& out_scenario)
  {
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(Scenario::Count); ++i)
    {
      if (sName == plUiStringView(GetScenarioName(static_cast<Scenario>(i))))
      {
        out_scenario = static_cast<Scenario>(i);
        return true;
      }
    }
    return false;
  }

  /// The input of frame uiFrame of a scenario over view (logical pixels). ref_input keeps the held state (button,
  /// mouse) between frames; the per-frame events are cleared first.
  inline void ScriptInput(Scenario scenario, std::uint32_t uiFrame, const plUiRect& view, plUiInputState& ref_input)
  {
    ref_input.ClearFrameTransient();
    const plUiVec2 vCentre(view.x + view.width * 0.5f, view.y + view.height * 0.5f);
    const float t = static_cast<float>(uiFrame);

    switch (scenario)
    {
      case Scenario::Idle:
        ref_input.m_vMousePos = plUiVec2(-10000.0f, -10000.0f);
        break;

      case Scenario::Hover:
        ref_input.m_vMousePos = plUiVec2(vCentre.x + view.width * 0.47f * std::sin(t * 0.071f), vCentre.y + view.height * 0.47f * std::sin(t * 0.053f));
        break;

      case Scenario::Scroll:
      {
        // A 4 x 3 grid of points, eight frames at each: three notches down, three up, two still.
        const std::uint32_t uiPoint = (uiFrame / 8) % 12;
        const std::uint32_t uiStep = uiFrame % 8;
        ref_input.m_vMousePos = plUiVec2(view.x + view.width * (0.125f + 0.25f * (uiPoint % 4)), view.y + view.height * (0.17f + 0.33f * (uiPoint / 4)));
        ref_input.m_vWheel = plUiVec2(0.0f, uiStep < 3 ? -1.0f : (uiStep < 6 ? 1.0f : 0.0f));
        break;
      }

      case Scenario::Drag:
      {
        // Press, drag a circle over 40 frames, release, rest 4 frames.
        const std::uint32_t uiStep = uiFrame % 46;
        const float fAngle = static_cast<float>(uiStep) * (6.2831853f / 40.0f);
        const float fRadius = plUiMath::Min(view.width, view.height) * 0.12f;
        const plUiVec2 vStart(vCentre.x + fRadius, vCentre.y);
        ref_input.m_vMousePos = uiStep <= 40 ? plUiVec2(vCentre.x + fRadius * std::cos(fAngle), vCentre.y + fRadius * std::sin(fAngle)) : vStart;
        const bool bDown = uiStep >= 1 && uiStep <= 40;
        const bool bWasDown = ref_input.m_ButtonDown[static_cast<int>(plUiMouseButton::Left)];
        ref_input.m_ButtonDown[static_cast<int>(plUiMouseButton::Left)] = bDown;
        ref_input.m_ButtonPressed[static_cast<int>(plUiMouseButton::Left)] = bDown && !bWasDown;
        ref_input.m_ButtonReleased[static_cast<int>(plUiMouseButton::Left)] = !bDown && bWasDown;
        ref_input.m_uiClickCount = (bDown && !bWasDown) ? 1 : 0;
        break;
      }

      case Scenario::Zoom:
      {
        const std::uint32_t uiStep = uiFrame % 12;
        ref_input.m_vMousePos = vCentre;
        ref_input.m_vWheel = plUiVec2(0.0f, uiStep < 5 ? 1.0f : (uiStep < 10 ? -1.0f : 0.0f));
        break;
      }

      case Scenario::Type:
      {
        // Eight characters, then eight backspaces, so the text keeps its length.
        constexpr char kText[] = "plasma u";
        const std::uint32_t uiStep = uiFrame % 16;
        if (uiStep < 8)
          ref_input.m_TypedChars.push_back(static_cast<std::uint32_t>(kText[uiStep]));
        else
        {
          plUiKeyEvent e;
          e.m_Key = plUiKey::Backspace;
          ref_input.m_KeyEvents.push_back(e);
        }
        break;
      }

      default:
        break;
    }
  }

  /// One Tab key press, used to walk the focus to a text field before a Type scenario.
  inline void ScriptTabKey(plUiInputState& ref_input)
  {
    ref_input.ClearFrameTransient();
    plUiKeyEvent e;
    e.m_Key = plUiKey::Tab;
    ref_input.m_KeyEvents.push_back(e);
  }

  // --- Statistics ---

  /// The timings of one measured frame.
  struct FrameSample
  {
    float m_fCpuMs = 0.0f;        ///< the whole of plUiApp::RenderFrame()
    float m_fBeginFrameMs = 0.0f; ///< input and plUiContext::BeginFrame()
    float m_fWidgetsMs = 0.0f;    ///< the frame callback: widgets, layout, text and the draw list
    float m_fEndFrameMs = 0.0f;   ///< plUiContext::EndFrame()
    float m_fSubmitMs = 0.0f;     ///< SubmitCanvas for every canvas
    float m_fPresentMs = 0.0f;    ///< BeginSwapChain and EndSwapChainAndPresent
    float m_fGpuMs = -1.0f;       ///< the GPU time of a recent frame; negative when not known
    std::uint32_t m_uiAllocations = 0;
  };

  struct Summary
  {
    float m_fMin = 0.0f;
    float m_fMedian = 0.0f;
    float m_fP99 = 0.0f;
    float m_fMax = 0.0f;
  };

  inline Summary Summarize(std::vector<float> values)
  {
    Summary s;
    values.erase(std::remove_if(values.begin(), values.end(), [](float f) { return f < 0.0f; }), values.end());
    if (values.empty())
    {
      s.m_fMin = s.m_fMedian = s.m_fP99 = s.m_fMax = -1.0f;
      return s;
    }
    std::sort(values.begin(), values.end());
    auto at = [&](double fFraction)
    {
      const std::size_t uiIndex = static_cast<std::size_t>(std::ceil(fFraction * values.size())) - 1;
      return values[std::min(uiIndex, values.size() - 1)];
    };
    s.m_fMin = values.front();
    s.m_fMedian = values.size() % 2 == 1 ? values[values.size() / 2] : 0.5f * (values[values.size() / 2 - 1] + values[values.size() / 2]);
    s.m_fP99 = at(0.99);
    s.m_fMax = values.back();
    return s;
  }

  struct ZoneTotal
  {
    const char* m_szName = "";
    double m_fMsPerFrame = 0.0;
    double m_fCallsPerFrame = 0.0;
  };

  /// The measured frames of one scenario on one page, and the zone totals of a second, profiled pass.
  struct ScenarioResult
  {
    plUiString m_sPage;
    plUiString m_sScenario;
    plUiSizeU32 m_Size = plUiSizeU32(0, 0);
    float m_fDpiScale = 1.0f;
    bool m_bSkipped = false; ///< the page has nothing the scenario can act on (no text field to type into)
    std::vector<FrameSample> m_Frames;
    std::vector<ZoneTotal> m_Zones;
    std::uint32_t m_uiVertices = 0;
    std::uint32_t m_uiBatches = 0;

    Summary Get(float FrameSample::* pField) const
    {
      std::vector<float> values;
      values.reserve(m_Frames.size());
      for (const FrameSample& f : m_Frames)
        values.push_back(f.*pField);
      return Summarize(std::move(values));
    }

    float GetAllocationsPerFrame() const
    {
      if (m_Frames.empty())
        return 0.0f;
      std::uint64_t uiTotal = 0;
      for (const FrameSample& f : m_Frames)
        uiTotal += f.m_uiAllocations;
      return static_cast<float>(uiTotal) / m_Frames.size();
    }
  };

  /// Reads the timings plUiApp kept for the frame it just rendered.
  inline FrameSample TakeSample(plUiApp& ref_app, std::uint64_t uiAllocationsBefore)
  {
    const plUiAppStats& stats = ref_app.GetStats();
    FrameSample f;
    f.m_fBeginFrameMs = stats.m_fBeginFrameMs;
    f.m_fWidgetsMs = stats.m_fWidgetsMs;
    f.m_fEndFrameMs = stats.m_fEndFrameMs;
    f.m_fSubmitMs = stats.m_fSubmitMs;
    f.m_fPresentMs = stats.m_fPresentMs;
    f.m_fCpuMs = stats.m_fBuildMs + stats.m_fSubmitMs + stats.m_fPresentMs;
#if PLUI_PLATFORM_WINDOWS
    f.m_fGpuMs = ref_app.GetBackend().GetLastGpuFrameMs();
#endif
    f.m_uiAllocations = static_cast<std::uint32_t>(plUiProfiler::GetAllocationCount() - uiAllocationsBefore);
    return f;
  }

  /// Collects the zone totals of the frames rendered since the last ResetZones(), per frame, largest first.
  inline std::vector<ZoneTotal> CollectZones(std::uint32_t uiFrames)
  {
    std::vector<ZoneTotal> zones;
    for (std::uint32_t i = 0; i < plUiProfiler::GetZoneCount(); ++i)
    {
      if (plUiProfiler::GetZoneCalls(i) == 0)
        continue;
      ZoneTotal z;
      z.m_szName = plUiProfiler::GetZoneName(i);
      z.m_fMsPerFrame = plUiProfiler::GetZoneMilliseconds(i) / uiFrames;
      z.m_fCallsPerFrame = static_cast<double>(plUiProfiler::GetZoneCalls(i)) / uiFrames;
      zones.push_back(z);
    }
    std::sort(zones.begin(), zones.end(), [](const ZoneTotal& a, const ZoneTotal& b) { return a.m_fMsPerFrame > b.m_fMsPerFrame; });
    return zones;
  }

  // --- Options ---

  struct Options
  {
    std::uint32_t m_uiWarmupFrames = 30;
    std::uint32_t m_uiFrames = 300;
    std::uint32_t m_uiZoneFrames = 100; ///< frames of the profiled pass; 0 skips it
    bool m_bSample = false;             ///< run the sampling profiler over the measured frames (Windows)
    bool m_bAllocations = false;        ///< print where the measured frames allocate (Windows; needs AllocationTracer::Install() at startup)
    plUiString m_sJsonPath;
    std::vector<Scenario> m_Scenarios;  ///< empty: all
    std::vector<plUiString> m_Pages;    ///< empty: all
    float m_fDpiScale = 1.0f;
    std::int32_t m_iCore = -1; ///< logical processor the benchmark thread is kept on; -1 lets the system choose

    bool WantsScenario(Scenario scenario) const { return m_Scenarios.empty() || std::find(m_Scenarios.begin(), m_Scenarios.end(), scenario) != m_Scenarios.end(); }

    bool WantsPage(plUiStringView sPage) const
    {
      if (m_Pages.empty())
        return true;
      for (const plUiString& s : m_Pages)
      {
        if (plUiString8::IsEqualNoCase(sPage, s))
          return true;
      }
      return false;
    }

    /// Reads --bench-frames N, --bench-warmup N, --bench-zones N, --bench-sample, --bench-json path,
    /// --bench-scenario a,b, --bench-page a,b, --bench-core N and --dpi S. Unknown arguments are left to the caller.
    void Parse(int argc, const char** argv)
    {
      auto splitInto = [](const char* szList, auto&& fnAdd)
      {
        plUiStringView sList(szList);
        while (!sList.empty())
        {
          const std::size_t uiComma = sList.find(',');
          fnAdd(sList.substr(0, uiComma));
          sList = uiComma == plUiStringView::npos ? plUiStringView() : sList.substr(uiComma + 1);
        }
      };

      for (int i = 1; i < argc; ++i)
      {
        const plUiStringView sArg(argv[i]);
        const bool bHasValue = i + 1 < argc;
        if (bHasValue && sArg == "--bench-frames")
          m_uiFrames = plUiMath::Max(1, atoi(argv[++i]));
        else if (bHasValue && sArg == "--bench-warmup")
          m_uiWarmupFrames = static_cast<std::uint32_t>(plUiMath::Max(0, atoi(argv[++i])));
        else if (bHasValue && sArg == "--bench-zones")
          m_uiZoneFrames = static_cast<std::uint32_t>(plUiMath::Max(0, atoi(argv[++i])));
        else if (sArg == "--bench-sample")
          m_bSample = true;
        else if (sArg == "--bench-allocs")
          m_bAllocations = true;
        else if (bHasValue && sArg == "--bench-json")
          m_sJsonPath = argv[++i];
        else if (bHasValue && sArg == "--bench-core")
          m_iCore = atoi(argv[++i]);
        else if (bHasValue && sArg == "--dpi")
          m_fDpiScale = plUiMath::Clamp(static_cast<float>(atof(argv[++i])), 0.5f, 4.0f);
        else if (bHasValue && sArg == "--bench-scenario")
          splitInto(argv[++i], [&](plUiStringView s)
            {
              Scenario scenario;
              if (FindScenario(s, scenario))
                m_Scenarios.push_back(scenario);
              else
                plUiLog::Warning("Bench: unknown scenario '{}'.", s);
            });
        else if (bHasValue && sArg == "--bench-page")
          splitInto(argv[++i], [&](plUiStringView s) { m_Pages.emplace_back(s); });
      }
    }
  };

  // --- Sampling profiler ---

#if PLUI_PLATFORM_WINDOWS
  /// Samples the calling thread's call stack from a second thread while it runs, then prints the functions where the
  /// samples landed (self) and the functions on the stack (total). Symbols come from the PDB next to the program.
  class Sampler
  {
  public:
    static constexpr std::uint32_t kMaxDepth = 48;

    void Start()
    {
      ::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(), ::GetCurrentProcess(), &m_hTarget, THREAD_ALL_ACCESS, FALSE, 0);
      m_bRunning = true;
      m_Thread = std::thread([this]() { Run(); });
    }

    void Stop()
    {
      m_bRunning = false;
      if (m_Thread.joinable())
        m_Thread.join();
      if (m_hTarget != nullptr)
        ::CloseHandle(m_hTarget);
      m_hTarget = nullptr;
    }

    /// Prints the top functions by self and by total samples.
    void Print(std::uint32_t uiTop = 30) const
    {
      HANDLE hProcess = ::GetCurrentProcess();
      ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
      ::SymInitialize(hProcess, nullptr, TRUE);

      struct Entry
      {
        std::string m_sName;
        std::uint32_t m_uiSelf = 0;
        std::uint32_t m_uiTotal = 0;
      };
      std::vector<Entry> entries;
      std::vector<std::pair<std::uint64_t, std::uint32_t>> nameOfAddress; // function start -> entry index

      auto entryFor = [&](std::uint64_t uiAddress) -> std::uint32_t
      {
        alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO* pSymbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        pSymbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        pSymbol->MaxNameLen = 511;
        DWORD64 uiDisplacement = 0;
        std::string sName = ::SymFromAddr(hProcess, uiAddress, &uiDisplacement, pSymbol) ? std::string(pSymbol->Name, pSymbol->NameLen) : std::string("?");
        for (std::uint32_t i = 0; i < entries.size(); ++i)
        {
          if (entries[i].m_sName == sName)
            return i;
        }
        entries.push_back({sName, 0, 0});
        return static_cast<std::uint32_t>(entries.size() - 1);
      };

      // Symbolise each distinct address once.
      std::vector<std::pair<std::uint64_t, std::uint32_t>> cache;
      auto lookup = [&](std::uint64_t uiAddress) -> std::uint32_t
      {
        auto it = std::lower_bound(cache.begin(), cache.end(), uiAddress, [](const auto& p, std::uint64_t a) { return p.first < a; });
        if (it != cache.end() && it->first == uiAddress)
          return it->second;
        const std::uint32_t uiEntry = entryFor(uiAddress);
        cache.insert(it, {uiAddress, uiEntry});
        return uiEntry;
      };

      std::vector<std::uint32_t> seen;
      for (const std::vector<std::uint64_t>& stack : m_Stacks)
      {
        if (stack.empty())
          continue;
        entries[lookup(stack[0])].m_uiSelf++;
        seen.clear();
        for (std::uint64_t uiAddress : stack)
        {
          const std::uint32_t uiEntry = lookup(uiAddress);
          if (std::find(seen.begin(), seen.end(), uiEntry) == seen.end())
          {
            seen.push_back(uiEntry);
            entries[uiEntry].m_uiTotal++;
          }
        }
      }
      ::SymCleanup(hProcess);

      const double fInv = m_Stacks.empty() ? 0.0 : 100.0 / m_Stacks.size();
      std::printf("Sampler: %zu samples\n", m_Stacks.size());

      std::vector<Entry> bySelf = entries;
      std::sort(bySelf.begin(), bySelf.end(), [](const Entry& a, const Entry& b) { return a.m_uiSelf > b.m_uiSelf; });
      std::printf("  self%%  total%%  function (by self)\n");
      for (std::uint32_t i = 0; i < std::min<std::size_t>(uiTop, bySelf.size()); ++i)
        std::printf("  %5.1f  %5.1f   %s\n", bySelf[i].m_uiSelf * fInv, bySelf[i].m_uiTotal * fInv, bySelf[i].m_sName.c_str());

      std::vector<Entry> byTotal = entries;
      std::sort(byTotal.begin(), byTotal.end(), [](const Entry& a, const Entry& b) { return a.m_uiTotal > b.m_uiTotal; });
      std::printf("  total%%  self%%  function (by total)\n");
      for (std::uint32_t i = 0; i < std::min<std::size_t>(uiTop, byTotal.size()); ++i)
        std::printf("  %5.1f  %5.1f   %s\n", byTotal[i].m_uiTotal * fInv, byTotal[i].m_uiSelf * fInv, byTotal[i].m_sName.c_str());
      std::fflush(stdout);
    }

  private:
    void Run()
    {
      std::uint64_t frames[kMaxDepth];
      while (m_bRunning)
      {
        std::uint32_t uiDepth = 0;
        if (::SuspendThread(m_hTarget) != static_cast<DWORD>(-1))
        {
          // Unwinding only reads the stack and the module tables; nothing here allocates while the thread is stopped.
          CONTEXT ctx = {};
          ctx.ContextFlags = CONTEXT_FULL;
          if (::GetThreadContext(m_hTarget, &ctx))
          {
            while (uiDepth < kMaxDepth && ctx.Rip != 0)
            {
              frames[uiDepth++] = ctx.Rip;
              DWORD64 uiImageBase = 0;
              PRUNTIME_FUNCTION pFunction = ::RtlLookupFunctionEntry(ctx.Rip, &uiImageBase, nullptr);
              if (pFunction == nullptr)
              {
                // A leaf function: the return address is on top of the stack.
                ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
                ctx.Rsp += 8;
                continue;
              }
              void* pHandlerData = nullptr;
              DWORD64 uiEstablisher = 0;
              ::RtlVirtualUnwind(UNW_FLAG_NHANDLER, uiImageBase, ctx.Rip, pFunction, &ctx, &pHandlerData, &uiEstablisher, nullptr);
            }
          }
          ::ResumeThread(m_hTarget);
        }
        if (uiDepth > 0)
          m_Stacks.emplace_back(frames, frames + uiDepth);

        // About 4 kHz.
        const plUiTimePoint until = plUiTime::Now() + plUiTime::Milliseconds(0.25);
        while (plUiTime::Now() < until)
          std::this_thread::yield();
      }
    }

    HANDLE m_hTarget = nullptr;
    std::thread m_Thread;
    std::atomic<bool> m_bRunning = false;
    std::vector<std::vector<std::uint64_t>> m_Stacks;
  };

  /// Records the call stack of every Plasma UI allocation while it is active, then prints the code that allocates
  /// most, skipping the allocator and standard library frames. It routes plUiSetAllocator() through itself and uses
  /// the same C runtime functions as the default allocator, so memory may cross the switch in both directions.
  class AllocationTracer
  {
  public:
    static constexpr std::uint32_t kDepth = 24;

    static AllocationTracer& Get()
    {
      static AllocationTracer s_Tracer;
      return s_Tracer;
    }

    /// Installs the hook. Call before the app starts, so the hook is in place for every allocation.
    void Install() { plUiSetAllocator(&Alloc, &Free, this); }

    void SetRecording(bool bRecording) { m_bRecording = bRecording; }

    void Print(std::uint32_t uiFrames, std::uint32_t uiTop = 25)
    {
      m_bRecording = false;
      HANDLE hProcess = ::GetCurrentProcess();
      ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
      ::SymInitialize(hProcess, nullptr, TRUE);

      auto nameOf = [&](std::uint64_t uiAddress) -> std::string
      {
        alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO* pSymbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        pSymbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        pSymbol->MaxNameLen = 511;
        DWORD64 uiDisplacement = 0;
        return ::SymFromAddr(hProcess, uiAddress, &uiDisplacement, pSymbol) ? std::string(pSymbol->Name, pSymbol->NameLen) : std::string("?");
      };
      auto isPlumbing = [](const std::string& s)
      {
        return s.rfind("std::", 0) == 0 || s.find("plUiAllocate") != std::string::npos || s.find("plUiStdAllocator") != std::string::npos || s.find("AllocationTracer") != std::string::npos ||
               s.find("plUiSmallArray") != std::string::npos || s.find("plUiNew") != std::string::npos || s.rfind("operator", 0) == 0 || s.find("_Emplace") != std::string::npos;
      };

      std::vector<std::pair<std::string, std::uint32_t>> sites;
      for (const Stack& stack : m_Stacks)
      {
        std::string sSite;
        std::uint32_t uiShown = 0;
        for (std::uint32_t i = 0; i < stack.m_uiDepth && uiShown < 3; ++i)
        {
          const std::string sName = nameOf(stack.m_Frames[i]);
          if (uiShown == 0 && isPlumbing(sName))
            continue;
          sSite += (uiShown == 0 ? "" : " < ") + sName;
          ++uiShown;
        }
        auto it = std::find_if(sites.begin(), sites.end(), [&](const auto& p) { return p.first == sSite; });
        if (it == sites.end())
          sites.push_back({sSite, 1});
        else
          ++it->second;
      }
      ::SymCleanup(hProcess);

      std::sort(sites.begin(), sites.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
      std::printf("Allocations: %zu in %u frames\n", m_Stacks.size(), uiFrames);
      for (std::uint32_t i = 0; i < std::min<std::size_t>(uiTop, sites.size()); ++i)
        std::printf("  %8.1f/frame  %s\n", static_cast<double>(sites[i].second) / uiFrames, sites[i].first.c_str());
      std::fflush(stdout);
      m_Stacks.clear();
    }

  private:
    struct Stack
    {
      std::uint64_t m_Frames[kDepth];
      std::uint32_t m_uiDepth = 0;
    };

    static void* Alloc(std::size_t uiSize, std::size_t uiAlignment, void* pUserData)
    {
      AllocationTracer& tracer = *static_cast<AllocationTracer*>(pUserData);
      if (tracer.m_bRecording && !tracer.m_bInside)
      {
        tracer.m_bInside = true;
        Stack stack;
        void* frames[kDepth];
        stack.m_uiDepth = ::RtlCaptureStackBackTrace(1, kDepth, frames, nullptr);
        for (std::uint32_t i = 0; i < stack.m_uiDepth; ++i)
          stack.m_Frames[i] = reinterpret_cast<std::uint64_t>(frames[i]);
        tracer.m_Stacks.push_back(stack);
        tracer.m_bInside = false;
      }
      if (uiAlignment < alignof(std::max_align_t))
        uiAlignment = alignof(std::max_align_t);
      return _aligned_malloc(uiSize == 0 ? 1 : uiSize, uiAlignment);
    }

    static void Free(void* pPtr, void*) { _aligned_free(pPtr); }

    bool m_bRecording = false;
    bool m_bInside = false;
    std::vector<Stack> m_Stacks;
  };
#endif

  // --- Running a scenario ---

  /// Runs one scenario: for Type, Tab presses until a text field has the focus (skipped when none takes it), then
  /// warm-up frames, measured frames (with the sampler when asked) and the profiled pass. renderFrame() renders one
  /// frame with ref_input; hasFocusedInput() tells whether a text field has the focus. The caller fills in the page,
  /// size and draw counts and resets its own state afterwards.
  template <typename RENDER, typename HAS_FOCUS>
  ScenarioResult MeasureScenario(plUiApp& ref_app, Scenario scenario, const plUiRect& view, const Options& options, plUiInputState& ref_input, RENDER renderFrame, HAS_FOCUS hasFocusedInput)
  {
    ScenarioResult result;
    result.m_sScenario = GetScenarioName(scenario);

    bool bRunnable = true;
    if (scenario == Scenario::Type)
    {
      ref_input.ClearFrameTransient();
      renderFrame();
      bRunnable = hasFocusedInput();
      for (std::uint32_t i = 0; i < 80 && !bRunnable; ++i)
      {
        ScriptTabKey(ref_input);
        renderFrame();
        bRunnable = hasFocusedInput();
      }
    }
    result.m_bSkipped = !bRunnable;
    if (!bRunnable)
      return result;

    std::uint32_t uiFrame = 0;
    for (std::uint32_t i = 0; i < options.m_uiWarmupFrames; ++i)
    {
      ScriptInput(scenario, uiFrame++, view, ref_input);
      renderFrame();
    }

#if PLUI_PLATFORM_WINDOWS
    Sampler sampler;
    if (options.m_bSample)
      sampler.Start();
    AllocationTracer::Get().SetRecording(options.m_bAllocations);
#endif
    result.m_Frames.reserve(options.m_uiFrames);
    for (std::uint32_t i = 0; i < options.m_uiFrames; ++i)
    {
      ScriptInput(scenario, uiFrame++, view, ref_input);
      const std::uint64_t uiAllocations = plUiProfiler::GetAllocationCount();
      renderFrame();
      result.m_Frames.push_back(TakeSample(ref_app, uiAllocations));
    }
#if PLUI_PLATFORM_WINDOWS
    if (options.m_bSample)
    {
      sampler.Stop();
      std::printf("--- sampled %s\n", result.m_sScenario.c_str());
      sampler.Print();
    }
    if (options.m_bAllocations)
    {
      std::printf("--- allocations %s\n", result.m_sScenario.c_str());
      AllocationTracer::Get().Print(options.m_uiFrames);
    }
#endif

    if (options.m_uiZoneFrames > 0)
    {
      plUiProfiler::SetEnabled(true);
      plUiProfiler::ResetZones();
      for (std::uint32_t i = 0; i < options.m_uiZoneFrames; ++i)
      {
        ScriptInput(scenario, uiFrame++, view, ref_input);
        renderFrame();
      }
      plUiProfiler::SetEnabled(false);
      result.m_Zones = CollectZones(options.m_uiZoneFrames);
    }
    return result;
  }

  // --- Reports ---

  inline void PrintHeader()
  {
    std::printf("%-10s %-7s %-11s | %7s %7s %7s %7s | %7s %7s %7s %7s %7s | %6s %6s | %7s %6s %5s\n", "page", "scene", "size", "cpu.min", "cpu.med", "cpu.p99", "cpu.max", "begin",
      "widgets", "end", "submit", "present", "gpu", "gpu.99", "allocs", "verts", "batch");
  }

  inline void PrintResult(const ScenarioResult& r)
  {
    char szSize[32];
    std::snprintf(szSize, sizeof(szSize), "%ux%u@%g", r.m_Size.width, r.m_Size.height, r.m_fDpiScale);
    if (r.m_bSkipped)
    {
      std::printf("%-10s %-7s %-11s | skipped: nothing to act on\n", r.m_sPage.c_str(), r.m_sScenario.c_str(), szSize);
      return;
    }
    const Summary cpu = r.Get(&FrameSample::m_fCpuMs);
    const Summary gpu = r.Get(&FrameSample::m_fGpuMs);
    std::printf("%-10s %-7s %-11s | %7.3f %7.3f %7.3f %7.3f | %7.3f %7.3f %7.3f %7.3f %7.3f | %6.3f %6.3f | %7.1f %6u %5u\n", r.m_sPage.c_str(), r.m_sScenario.c_str(), szSize, cpu.m_fMin,
      cpu.m_fMedian, cpu.m_fP99, cpu.m_fMax, r.Get(&FrameSample::m_fBeginFrameMs).m_fMedian, r.Get(&FrameSample::m_fWidgetsMs).m_fMedian, r.Get(&FrameSample::m_fEndFrameMs).m_fMedian,
      r.Get(&FrameSample::m_fSubmitMs).m_fMedian, r.Get(&FrameSample::m_fPresentMs).m_fMedian, gpu.m_fMedian, gpu.m_fP99, r.GetAllocationsPerFrame(), r.m_uiVertices, r.m_uiBatches);
    std::fflush(stdout);
  }

  inline void PrintZones(const ScenarioResult& r, std::uint32_t uiTop = 12)
  {
    if (r.m_Zones.empty())
      return;
    std::printf("    zones (ms/frame, calls/frame, profiled pass):");
    for (std::uint32_t i = 0; i < std::min<std::size_t>(uiTop, r.m_Zones.size()); ++i)
      std::printf(" %s %.3f/%.0f;", r.m_Zones[i].m_szName, r.m_Zones[i].m_fMsPerFrame, r.m_Zones[i].m_fCallsPerFrame);
    std::printf("\n");
    std::fflush(stdout);
  }

  inline bool WriteJson(const char* szPath, const char* szProgram, const std::vector<ScenarioResult>& results)
  {
    FILE* pFile = std::fopen(szPath, "wb");
    if (pFile == nullptr)
    {
      plUiLog::Error("Bench: cannot write '{}'.", szPath);
      return false;
    }

    auto writeSummary = [&](const char* szName, const Summary& s, bool bComma)
    { std::fprintf(pFile, "\"%s\": {\"min\": %.4f, \"median\": %.4f, \"p99\": %.4f, \"max\": %.4f}%s", szName, s.m_fMin, s.m_fMedian, s.m_fP99, s.m_fMax, bComma ? ", " : ""); };

    std::fprintf(pFile, "{\n  \"program\": \"%s\",\n  \"results\": [\n", szProgram);
    for (std::size_t i = 0; i < results.size(); ++i)
    {
      const ScenarioResult& r = results[i];
      std::fprintf(pFile, "    {\"page\": \"%s\", \"scenario\": \"%s\", \"width\": %u, \"height\": %u, \"dpi\": %g, \"skipped\": %s, \"frames\": %zu, ", r.m_sPage.c_str(), r.m_sScenario.c_str(),
        r.m_Size.width, r.m_Size.height, r.m_fDpiScale, r.m_bSkipped ? "true" : "false", r.m_Frames.size());
      if (!r.m_bSkipped)
      {
        writeSummary("cpu", r.Get(&FrameSample::m_fCpuMs), true);
        writeSummary("beginFrame", r.Get(&FrameSample::m_fBeginFrameMs), true);
        writeSummary("widgets", r.Get(&FrameSample::m_fWidgetsMs), true);
        writeSummary("endFrame", r.Get(&FrameSample::m_fEndFrameMs), true);
        writeSummary("submit", r.Get(&FrameSample::m_fSubmitMs), true);
        writeSummary("present", r.Get(&FrameSample::m_fPresentMs), true);
        writeSummary("gpu", r.Get(&FrameSample::m_fGpuMs), true);
        std::fprintf(pFile, "\"allocationsPerFrame\": %.2f, \"vertices\": %u, \"batches\": %u, \"zones\": {", r.GetAllocationsPerFrame(), r.m_uiVertices, r.m_uiBatches);
        for (std::size_t z = 0; z < r.m_Zones.size(); ++z)
          std::fprintf(pFile, "%s\"%s\": %.4f", z == 0 ? "" : ", ", r.m_Zones[z].m_szName, r.m_Zones[z].m_fMsPerFrame);
        std::fprintf(pFile, "}");
      }
      else
      {
        std::fprintf(pFile, "\"cpu\": null");
      }
      std::fprintf(pFile, "}%s\n", i + 1 < results.size() ? "," : "");
    }
    std::fprintf(pFile, "  ]\n}\n");
    std::fclose(pFile);
    return true;
  }

  /// Raises the process and thread priority and keeps the thread on one core, so other work on the machine and
  /// moves between cores (and their caches) disturb the timings less.
  inline void RaisePriority(std::int32_t iCore = -1)
  {
#if PLUI_PLATFORM_WINDOWS
    ::SetPriorityClass(::GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    DWORD_PTR uiProcessMask = 0, uiSystemMask = 0;
    if (iCore >= 0 && iCore < 64 && ::GetProcessAffinityMask(::GetCurrentProcess(), &uiProcessMask, &uiSystemMask) && (uiProcessMask & (DWORD_PTR(1) << iCore)) != 0)
      ::SetThreadAffinityMask(::GetCurrentThread(), DWORD_PTR(1) << iCore);
#else
    PLUI_IGNORE_UNUSED(iCore);
#endif
  }
} // namespace plUiBench
