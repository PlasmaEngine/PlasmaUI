// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

/// UiBench: headless stress scenes for Plasma UI's frame cost, beyond what the showcase pages hold. Each scene runs
/// the scripted scenarios of BenchCommon/UiBenchHarness.h and prints min / median / p99 frame times per phase.
///
///   canvas    1000 nodes with titles, shadows and links on a pannable, zoomable canvas with a dot grid
///   table     a virtualised table of 100 000 rows and 6 columns
///   log       a log view of 100 000 coloured lines
///   document  a 40 000-word paragraph, wrapped, in a scroll area, under a text field
///   form      600 buttons, checkboxes, sliders and toggles
///
/// UiBench [--size WxH] [--dpi S] [--bench-page canvas,table] [--bench-scenario idle,scroll] [--bench-frames N]
///         [--bench-warmup N] [--bench-zones N] [--bench-sample] [--bench-json path]

#include <BenchCommon/UiBenchHarness.h>
#include <UiApp/UiApp.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiString.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiWidgets/UiContext.h>
#include <UiWidgets/UiLogView.h>
#include <UiWidgets/UiTable.h>
#include <UiWidgets/UiTextEdit.h>

#include <cstdio>
#include <cstdlib>

namespace
{
  constexpr float kFrameSeconds = 0.016f;

  enum class Scene : std::uint32_t
  {
    Canvas,
    Table,
    Log,
    Document,
    Form,
    Count
  };

  constexpr const char* kSceneNames[] = {"canvas", "table", "log", "document", "form"};

  constexpr const char* kWords[] = {"plasma", "frame", "glyph", "atlas", "layout", "vertex", "shader", "batch", "clip", "scroll", "hover", "focus", "theme", "accent",
    "signal", "distance", "field", "canvas", "table", "column", "row", "cursor", "selection", "widget", "context", "backend", "upload", "submit", "present"};

  /// A deterministic pseudo-random sequence, so every run draws the same scenes.
  struct Random
  {
    std::uint32_t m_uiState = 0x2545F491u;
    std::uint32_t Next()
    {
      m_uiState ^= m_uiState << 13;
      m_uiState ^= m_uiState >> 17;
      m_uiState ^= m_uiState << 5;
      return m_uiState;
    }
    float Unit() { return (Next() & 0xFFFFFF) / static_cast<float>(0x1000000); }
  };

  class BenchApp
  {
  public:
    explicit BenchApp(plUiApp& ref_app)
      : m_App(ref_app)
      , m_Ui(ref_app.GetContext())
    {
      Random rnd;

      // Canvas: a 40 x 25 grid of nodes, jittered, each linked to the one before it and to the one above it.
      constexpr std::uint32_t kColumns = 40;
      for (std::uint32_t i = 0; i < kNodeCount; ++i)
      {
        const float x = (i % kColumns) * 240.0f + rnd.Unit() * 60.0f;
        const float y = (i / kColumns) * 130.0f + rnd.Unit() * 40.0f;
        m_vNodePos[i] = plUiVec2(x, y);
        m_sNodeTitle[i] = plUiString8::Format("{} {} #{}", kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)], kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)], i);
      }

      // Table rows come from the row index; nothing to prepare.

      // Log: 100 000 lines with levels the default rules colour.
      m_Log.SetMaxLines(kLogLines);
      m_Log.SetDefaultRules();
      for (std::uint32_t i = 0; i < kLogLines; ++i)
      {
        const char* szLevel = (i % 17 == 0) ? "error" : (i % 7 == 0 ? "warning" : "info");
        m_Log.AddLine(plUiString8::Format("[{:06}] {}: {} the {} of {} took {} us", i, szLevel, kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)], kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)],
          kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)], rnd.Next() % 5000));
      }
      m_Log.Flush();
      m_LogState.m_bFollowTail = false;

      // Document: 40 000 words in sentences.
      m_sDocument.reserve(320000);
      for (std::uint32_t i = 0; i < 40000; ++i)
      {
        if (i > 0)
          m_sDocument += (i % 13 == 0) ? ". " : " ";
        m_sDocument += kWords[rnd.Next() % PLUI_ARRAY_SIZE(kWords)];
      }
      m_sDocument += ".";
      m_Field.SetText("Search the document");
    }

    void SetScene(Scene scene)
    {
      m_Scene = scene;
      m_Ui.ClearFocus();
    }

    void OnFrame(plUiContext& ref_ui, const plUiRect& client)
    {
      plUiDrawBuilder& b = ref_ui.GetBuilder();
      b.AddRect(client, ref_ui.GetTheme().m_Field);
      const plUiRect view(16.0f, 16.0f, client.width - 32.0f, client.height - 32.0f);
      switch (m_Scene)
      {
        case Scene::Canvas: DrawCanvas(view); break;
        case Scene::Table: DrawTable(view); break;
        case Scene::Log: DrawLog(view); break;
        case Scene::Document: DrawDocument(view); break;
        default: DrawForm(view); break;
      }
    }

    static constexpr std::uint32_t kNodeCount = 1000;
    static constexpr std::uint32_t kTableRows = 100000;
    static constexpr std::uint32_t kLogLines = 100000;

  private:
    void DrawCanvas(const plUiRect& view)
    {
      const plUiTheme& T = m_Ui.GetTheme();
      plUiDrawBuilder& b = m_Ui.GetBuilder();
      plUiCanvasDesc desc;
      desc.m_fGridPitch = 24.0f;
      desc.m_bFrame = true;
      desc.m_fMinZoom = 0.1f;
      const plUiCanvas canvas = m_Ui.BeginCanvas(m_Ui.GetId("BenchCanvas"), view, m_Canvas, desc);
      const float z = canvas.m_fZoom;
      const plUiVec2 vNodeSize(180.0f, 64.0f);

      m_Ui.PushId("Nodes");
      for (std::uint32_t i = kNodeCount; i-- > 0;)
        m_Ui.CanvasNode(m_Ui.GetId(static_cast<std::uint64_t>(i)), m_vNodePos[i], vNodeSize, &m_bNodeHovered[i]);
      m_Ui.PopId();

      for (std::uint32_t i = 1; i < kNodeCount; ++i)
      {
        const plUiRect to = canvas.ToScreen(plUiRect(m_vNodePos[i].x, m_vNodePos[i].y, vNodeSize.x, vNodeSize.y));
        const std::uint32_t uiFrom = (i % 40 == 0) ? i - 40 : i - 1;
        if (i < 40 && i % 40 == 0)
          continue;
        const plUiRect from = canvas.ToScreen(plUiRect(m_vNodePos[uiFrom].x, m_vNodePos[uiFrom].y, vNodeSize.x, vNodeSize.y));
        if (!from.Overlaps(canvas.m_View) && !to.Overlaps(canvas.m_View))
          continue;
        b.AddCurve(plUiVec2(from.Right(), from.y + from.height * 0.5f), plUiVec2(to.x, to.y + to.height * 0.5f), T.m_LineStrong, plUiMath::Max(1.0f, 1.5f * z));
      }

      for (std::uint32_t i = 0; i < kNodeCount; ++i)
      {
        const plUiRect r = canvas.ToScreen(plUiRect(m_vNodePos[i].x, m_vNodePos[i].y, vNodeSize.x, vNodeSize.y));
        if (!r.Overlaps(canvas.m_View))
          continue;
        b.AddShadow(r, plUiTheme::Fade(T.m_Shadow, 0.6f), 10.0f * z, plUiVec2(0.0f, 3.0f * z), plUiVec4(6.0f * z));
        b.AddRect(r, T.m_Raised, 6.0f * z);
        b.AddRectOutline(r, m_bNodeHovered[i] ? T.m_TextFaint : T.m_LineStrong, 1.0f, 6.0f * z);
        if (z < 0.5f)
          continue;
        m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(r.x + 12.0f * z, r.y + 9.0f * z, r.width - 24.0f * z, 18.0f * z), m_sNodeTitle[i], 12.5f * z, T.m_Text);
        m_Ui.Label(plUiFontSlot::Body, plUiRect(r.x + 12.0f * z, r.y + 33.0f * z, r.width - 24.0f * z, 16.0f * z), "4 inputs, 2 outputs", 11.5f * z, T.m_TextDim);
      }
      m_Ui.EndCanvas();
    }

    void DrawTable(const plUiRect& view)
    {
      const plUiTableColumn columns[] = {
        {"Id", 90.0f, 32.0f, plUiTextHAlign::Right}, {"Name", 260.0f}, {"State", 120.0f}, {"Path", 320.0f, 32.0f, plUiTextHAlign::Left, true, true}, {"Size", 100.0f, 32.0f, plUiTextHAlign::Right},
        {"Time", 100.0f, 32.0f, plUiTextHAlign::Right}};
      plUiTableModel model;
      model.m_DrawCell = [this](std::uint32_t uiRow, std::uint32_t uiColumn, const plUiRect&, plUiTableCellContext& ref_ctx)
        {
          switch (uiColumn)
          {
            case 0: ref_ctx.Text(plUiString8::Format("{}", uiRow)); break;
            case 1: ref_ctx.Text(kWords[uiRow % PLUI_ARRAY_SIZE(kWords)]); break;
            case 2:
              ref_ctx.StatusDot(uiRow % 5 == 0 ? ref_ctx.GetTheme().m_Error : ref_ctx.GetTheme().m_Success);
              ref_ctx.Text(uiRow % 5 == 0 ? "Failed" : "Done");
              break;
            case 3: ref_ctx.TextDim(plUiString8::Format("data/{}/{}_{}.bin", kWords[(uiRow / 7) % PLUI_ARRAY_SIZE(kWords)], kWords[uiRow % PLUI_ARRAY_SIZE(kWords)], uiRow)); break;
            case 4: ref_ctx.Text(plUiString8::Format("{:.1f} KB", (uiRow * 37 % 9000) / 10.0f)); break;
            default: ref_ctx.Text(plUiString8::Format("{:.2f} s", (uiRow * 13 % 700) / 100.0f)); break;
          }
        };
      plUiTable::Draw(m_Ui, m_Ui.GetId("BenchTable"), view, columns, kTableRows, model, m_Table);
    }

    void DrawLog(const plUiRect& view)
    {
      plUiLogView::Draw(m_Ui, m_Ui.GetId("BenchLog"), view, m_Log, m_LogState);
    }

    void DrawDocument(const plUiRect& view)
    {
      const plUiTheme& T = m_Ui.GetTheme();
      plUiTextEdit::Draw(m_Ui, m_Ui.GetId("BenchField"), plUiRect(view.x, view.y, 360.0f, 30.0f), m_Field);

      const plUiRect area(view.x, view.y + 44.0f, view.width, view.height - 44.0f);
      const float fTextWidth = area.width - 40.0f;
      if (fTextWidth != m_fDocumentWidth)
      {
        m_fDocumentWidth = fTextWidth;
        m_fDocumentHeight = m_Ui.MeasureTextHeight(plUiFontSlot::Body, m_sDocument, 14.0f, fTextWidth);
      }
      const float fContentH = m_fDocumentHeight + 24.0f;
      const float fTop = m_Ui.BeginScrollArea(m_Ui.GetId("BenchDocument"), area, fContentH, m_fDocumentScroll).y;
      m_Ui.Label(plUiFontSlot::Body, plUiRect(area.x + 12.0f, fTop + 12.0f, fTextWidth, m_fDocumentHeight), m_sDocument, 14.0f, T.m_Text, plUiTextHAlign::Left, plUiTextVAlign::Top, true);
      m_Ui.EndScrollArea();
    }

    void DrawForm(const plUiRect& view)
    {
      constexpr std::uint32_t kPerRow = 6;
      const float fCellW = view.width / kPerRow;
      for (std::uint32_t i = 0; i < kFormWidgets; ++i)
      {
        const float x = view.x + (i % kPerRow) * fCellW + 8.0f;
        const float y = view.y + (i / kPerRow) * 34.0f;
        if (y > view.Bottom())
          break;
        m_Ui.PushId(static_cast<std::uint64_t>(i));
        switch (i % 4)
        {
          case 0: m_Ui.Button(m_Ui.GetId("b"), plUiRect(x, y, fCellW - 16.0f, 28.0f), kWords[i % PLUI_ARRAY_SIZE(kWords)]); break;
          case 1: m_Ui.Checkbox(m_Ui.GetId("c"), plUiRect(x, y + 4.0f, fCellW - 16.0f, 20.0f), kWords[(i + 3) % PLUI_ARRAY_SIZE(kWords)], m_bForm[i]); break;
          case 2: m_Ui.Slider(static_cast<std::uint32_t>(m_Ui.GetId("s")), plUiRect(x, y, fCellW - 16.0f, 28.0f), kWords[(i + 5) % PLUI_ARRAY_SIZE(kWords)], m_fForm[i], 0.0f, 100.0f); break;
          default: m_Ui.Toggle(m_Ui.GetId("t"), plUiRect(x, y + 4.0f, fCellW - 16.0f, 20.0f), kWords[(i + 7) % PLUI_ARRAY_SIZE(kWords)], m_bForm[i]); break;
        }
        m_Ui.PopId();
      }
    }

    static constexpr std::uint32_t kFormWidgets = 600;

    plUiApp& m_App;
    plUiContext& m_Ui;
    Scene m_Scene = Scene::Canvas;

    plUiCanvasState m_Canvas;
    plUiVec2 m_vNodePos[kNodeCount];
    plUiString m_sNodeTitle[kNodeCount];
    bool m_bNodeHovered[kNodeCount] = {};

    plUiTableState m_Table;

    plUiLogBuffer m_Log;
    plUiLogViewState m_LogState;

    plUiString m_sDocument;
    plUiTextEditState m_Field;
    float m_fDocumentScroll = 0.0f;
    float m_fDocumentWidth = -1.0f;
    float m_fDocumentHeight = 0.0f;

    bool m_bForm[kFormWidgets] = {};
    float m_fForm[kFormWidgets] = {};
  };

  /// The scenarios that act on each scene.
  bool SceneTakes(Scene scene, plUiBench::Scenario scenario)
  {
    using plUiBench::Scenario;
    switch (scene)
    {
      case Scene::Canvas: return scenario == Scenario::Idle || scenario == Scenario::Hover || scenario == Scenario::Drag || scenario == Scenario::Zoom;
      case Scene::Table:
      case Scene::Log: return scenario == Scenario::Idle || scenario == Scenario::Hover || scenario == Scenario::Scroll || scenario == Scenario::Drag;
      case Scene::Document: return scenario == Scenario::Idle || scenario == Scenario::Scroll || scenario == Scenario::Type;
      default: return scenario == Scenario::Idle || scenario == Scenario::Hover || scenario == Scenario::Drag;
    }
  }
} // namespace

int main(int argc, const char** argv)
{
  using namespace plUiBench;

  Options options;
  options.Parse(argc, argv);
#if PLUI_PLATFORM_WINDOWS
  if (options.m_bAllocations)
    plUiBench::AllocationTracer::Get().Install();
#endif
  plUiSizeU32 size(1920, 1080);
  for (int i = 1; i + 1 < argc; ++i)
  {
    int w = 0, h = 0;
    if (plUiStringView(argv[i]) == "--size" && sscanf(argv[i + 1], "%dx%d", &w, &h) == 2 && w >= 320 && h >= 240)
      size = plUiSizeU32(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h));
  }

  plUiAppDesc desc;
  desc.m_sTitle = "Plasma UI Bench";
  desc.m_sAppName = "PlasmaUIBench";
  desc.m_bHeadless = true;

  plUiApp* pUiApp = plUiNew<plUiApp>();
  int iExitCode = 1;
  if (pUiApp->Startup(desc).Succeeded())
  {
    BenchApp* pBench = plUiNew<BenchApp>(*pUiApp);
    plUiAppBackend& backend = pUiApp->GetBackend();
    const plUiSwapChainId uiSwapChain = backend.CreateSwapChain(nullptr, size, false);
    if (uiSwapChain != plUiInvalidSwapChainId)
    {
      RaisePriority(options.m_iCore);
      std::printf("UiBench: %u warm-up, %u measured and %u profiled frames per scenario. Times in ms; cpu is the whole frame (build, submit, present calls).\n", options.m_uiWarmupFrames,
        options.m_uiFrames, options.m_uiZoneFrames);
      PrintHeader();

      plUiInputState input;
      const float fDpi = options.m_fDpiScale;
      const plUiRect view(16.0f, 16.0f, size.width / fDpi - 32.0f, size.height / fDpi - 32.0f);
      auto renderFrame = [&]() { pUiApp->RenderFrame(uiSwapChain, size, fDpi, input, std::bind_front(&BenchApp::OnFrame, pBench)).IgnoreResult(); };

      std::vector<ScenarioResult> results;
      for (std::uint32_t s = 0; s < static_cast<std::uint32_t>(Scene::Count); ++s)
      {
        const Scene scene = static_cast<Scene>(s);
        if (!options.WantsPage(kSceneNames[s]))
          continue;

        for (std::uint32_t c = 0; c < static_cast<std::uint32_t>(Scenario::Count); ++c)
        {
          const Scenario scenario = static_cast<Scenario>(c);
          if (!options.WantsScenario(scenario) || !SceneTakes(scene, scenario))
            continue;

          pBench->SetScene(scene);
          input = plUiInputState();
          ScenarioResult result = MeasureScenario(*pUiApp, scenario, view, options, input, renderFrame, [&]() { return pUiApp->GetContext().HasAnyFocus(); });
          result.m_sPage = kSceneNames[s];
          result.m_Size = size;
          result.m_fDpiScale = fDpi;
          result.m_uiVertices = pUiApp->GetDrawOutput().m_Vertices.size();
          result.m_uiBatches = pUiApp->GetDrawOutput().m_Batches.size();
          PrintResult(result);
          PrintZones(result);
          results.push_back(std::move(result));

          // Let go of the button and the focus before the next scenario.
          input = plUiInputState();
          renderFrame();
          pUiApp->GetContext().ClearFocus();
          backend.WaitIdle();
        }
      }

      iExitCode = 0;
      if (!options.m_sJsonPath.empty() && !WriteJson(options.m_sJsonPath.c_str(), "UiBench", results))
        iExitCode = 1;
      backend.DestroySwapChain(uiSwapChain);
    }
    plUiDelete(pBench);
  }
  else
  {
    plUiLog::Error("UiBench: Failed to start the GPU backend or the fonts.");
  }

  pUiApp->Shutdown();
  plUiDelete(pUiApp);
  return iExitCode;
}
