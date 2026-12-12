// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiBase/UiBaseDLL.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// Tools: the pieces desktop tools build their chrome from. A sentence of token dropdowns with a split button, chips,
// key hints, facts, sparklines, bar charts and meters, status icons, wrapped text, node-graph curves, and launchers for
// the side sheet, the command palette and toasts.

namespace
{
  constexpr float kColumnGap = 40.0f;
  constexpr float kSectionGap = 26.0f;

  constexpr plUiStringView kToolsTargets[] = {"App", "Core", "Render", "Tools"};
  constexpr plUiStringView kToolsPlatforms[] = {"Windows", "Linux", "Web"};
  constexpr plUiStringView kToolsArchs[] = {"x64", "Arm64"};
  constexpr plUiStringView kToolsConfigs[] = {"Debug", "Development", "Shipping"};
  constexpr plUiStringView kToolsModuleTypes[] = {"Runtime", "Editor", "Test"};

  const plUiCommand kToolsCommands[] = {
    {"Build", "Build", "F7", plUiIcons::kBuild},
    {"Rebuild from scratch", "Build", "Ctrl+Shift+B", plUiIcons::kRefresh},
    {"Clean", "Build", plUiStringView(), plUiIcons::kTrash},
    {"Cancel the build", "Build", "Shift+F5", plUiIcons::kStop, false},
    {"Open a project...", "File", "Ctrl+O", plUiIcons::kFolder},
    {"New module...", "File", plUiStringView(), plUiIcons::kPlus},
    {"Show a toast", "Help"},
    {"Switch light and dark", "View", "T"},
    {"Go to Stage", "View", "1", plUiIcons::kHome},
    {"Copy the build log", "Edit", "Ctrl+Shift+C", plUiIcons::kCopy},
  };

  const float kHitRate[] = {42, 48, 47, 55, 61, 58, 64, 70, 68, 74, 79, 77, 83, 86, 84, 88, 91, 90, 93, 92};
  const float kActionsPerSecond[] = {3, 5, 9, 14, 12, 18, 22, 19, 24, 27, 25, 30, 21, 17, 26, 31, 28, 33, 29, 35, 32, 24, 18, 12, 9, 14, 20, 26};
} // namespace

void ToolsView::Draw(const plUiRect& area)
{
  const plUiTheme& T = m_Ui.GetTheme();
  const plUiRect inner = plUiLayout::Inset(area, ShowcaseLayout::kPageMargin, 24.0f);
  const float fColumnW = plUiMath::Floor((inner.width - kColumnGap * 2.0f) / 3.0f);
  const float x1 = inner.x;
  const float x2 = x1 + fColumnW + kColumnGap;
  const float x3 = x2 + fColumnW + kColumnGap;

  // Snapshot overlays, and a few toasts so the stack shows in every picture of this page.
  if (m_Showcase.m_uiOverlayFrame == 0 && m_Showcase.m_bHeadless)
  {
    m_ToolsToasts.Show({.m_sText = "Build succeeded in 4.2 s: 128 actions, 97 from the cache.", .m_Kind = plUiToastKind::Success, .m_fDuration = 0.0f});
    m_ToolsToasts.Show({.m_sText = "2 warnings in Render. Open the log to see them.", .m_Kind = plUiToastKind::Warning, .m_fDuration = 0.0f, .m_sAction = "Show"});
    if (m_Showcase.m_Overlay == ShowcaseOverlay::Sheet)
      m_bToolsSheetOpen = true;
    if (m_Showcase.m_Overlay == ShowcaseOverlay::Palette)
    {
      m_ToolsPalette.Open();
      m_ToolsPalette.m_Query.SetText("build");
    }
  }

  // --- Column 1: sentence, split button, chips, key hints, facts ---
  float y = inner.y;
  m_Ui.SectionHeader(x1, y, fColumnW, "TOKENS AND SPLIT BUTTON");
  y += 34.0f;
  {
    const float fRowH = 32.0f;
    float x = x1;
    auto word = [&](plUiStringView sWord) {
      m_Ui.Label(plUiFontSlot::Body, plUiRect(x, y, 60.0f, fRowH), sWord, 14.0f, T.m_TextDim);
      x += m_Ui.MeasureTextWidth(plUiFontSlot::Body, sWord, 14.0f) + 8.0f;
    };
    auto token = [&](const char* szId, plUiSpan<const plUiStringView> items, std::uint32_t& ref_uiSelected) {
      const float fW = m_Ui.MeasureTokenButton(items[ref_uiSelected]);
      if (m_Ui.TokenDropdown(m_Ui.GetId(szId), plUiRect(x, y, fW, fRowH), items, ref_uiSelected))
        m_ToolsToasts.Show({.m_sText = plUiString8::Concat("Selected ", items[ref_uiSelected]), .m_fDuration = 3.0f});
      x += fW + 8.0f;
    };
    word("Build");
    token("tools.target", std::span(kToolsTargets), m_uiToolsTarget);
    word("for");
    token("tools.platform", std::span(kToolsPlatforms), m_uiToolsPlatform);
    token("tools.arch", std::span(kToolsArchs), m_uiToolsArch);
    y += fRowH + 4.0f;
    x = x1;
    word("in");
    token("tools.config", std::span(kToolsConfigs), m_uiToolsConfig);
    y += fRowH + 12.0f;

    const plUiRect split(x1, y, 168.0f, 34.0f);
    const plUiId splitId = m_Ui.GetId("tools.build");
    if (m_Ui.SplitButton(splitId, split, m_bToolsBusy ? "Cancel" : "Build",
          {.m_Style = m_bToolsBusy ? plUiButtonStyle::Secondary : plUiButtonStyle::Primary,
            .m_szIconPath = m_bToolsBusy ? plUiIcons::kStop : plUiIcons::kBuild,
            .m_sKeyHint = m_bToolsBusy ? "Shift+F5" : "F7"}) == plUiSplitButtonResult::Main)
    {
      if (m_bToolsBusy)
        CancelToolsJob();
      else
        StartToolsJob(false);
    }
    if (m_Ui.BeginSplitButtonMenu(splitId, split))
    {
      if (m_Ui.MenuItem("Build", {.m_sShortcut = "F7", .m_bEnabled = !m_bToolsBusy, .m_szIconPath = plUiIcons::kBuild}))
        StartToolsJob(false);
      if (m_Ui.MenuItem("Rebuild from scratch", {.m_sShortcut = "Ctrl+Shift+B", .m_bEnabled = !m_bToolsBusy, .m_szIconPath = plUiIcons::kRefresh}))
        StartToolsJob(true);
      if (m_Ui.MenuItem("Clean", {.m_bEnabled = !m_bToolsBusy, .m_szIconPath = plUiIcons::kTrash}))
      {
        m_ToolsOutput.Clear();
        m_ToolsOutputState = plUiLogViewState();
      }
      m_Ui.MenuSeparator();
      if (m_Ui.MenuItem("Cancel", {.m_sShortcut = "Shift+F5", .m_bEnabled = m_bToolsBusy, .m_szIconPath = plUiIcons::kStop}))
        CancelToolsJob();
      m_Ui.EndMenu();
    }

    if (m_Ui.Button(m_Ui.GetId("tools.quiet"), plUiRect(split.Right() + 10.0f, y, 116.0f, 34.0f), "Open in IDE", {.m_Style = plUiButtonStyle::Quiet, .m_szIconPath = plUiIcons::kFile}))
      m_ToolsToasts.Show({.m_sText = "Quiet buttons have no fill until hovered.", .m_fDuration = 3.0f});
    y += 34.0f + kSectionGap;
  }

  m_Ui.SectionHeader(x1, y, fColumnW, "CHIPS");
  y += 30.0f;
  {
    char szCounts[5][16];
    const char* const kStates[] = {"All", "Compiling", "Failed", "Cached", "Skipped"};
    const std::uint32_t kCounts[] = {128, 3, 2, 97, 26};
    plUiChip filters[5];
    for (std::uint32_t i = 0; i < 5; ++i)
    {
      filters[i].m_sLabel = kStates[i];
      filters[i].m_sCount = plUiString8::FormatTo(szCounts[i], "{}", kCounts[i]);
      filters[i].m_bSelected = i == m_uiToolsChip;
    }
    std::uint32_t uiClicked = plUiInvalidIndex;
    y += m_Ui.ChipList(m_Ui.GetId("tools.filters"), plUiRect(x1, y, fColumnW, 0.0f), std::span(filters), &uiClicked) + 10.0f;
    if (uiClicked != plUiInvalidIndex)
      m_uiToolsChip = uiClicked;

    const plUiChip modules[] = {{"Foundation", plUiStringView(), plUiIcons::kNodes}, {"Core", plUiStringView(), plUiIcons::kNodes},
      {"Render", plUiStringView(), plUiIcons::kNodes}, {"ThirdParty/zlib", plUiStringView(), plUiIcons::kFolder}};
    y += m_Ui.ChipList(m_Ui.GetId("tools.modules"), plUiRect(x1, y, fColumnW, 0.0f), std::span(modules), nullptr, false) + kSectionGap;
  }

  m_Ui.SectionHeader(x1, y, fColumnW, "KEY HINTS");
  y += 30.0f;
  {
    float x = x1;
    for (const char* szKeys : {"Ctrl+K", "F7", "Shift+F5", "Ctrl+Shift+B", "Esc"})
      x += m_Ui.KeyHint(x, y + 10.0f, szKeys) + 8.0f;
    y += 20.0f + kSectionGap;
  }

  m_Ui.SectionHeader(x1, y, fColumnW, "FACTS");
  y += 30.0f;
  {
    const float fHalf = (fColumnW - 16.0f) * 0.5f;
    m_Ui.Fact(plUiRect(x1, y, fHalf, 0.0f), "Target", kToolsTargets[m_uiToolsTarget]);
    m_Ui.Fact(plUiRect(x1 + fHalf + 16.0f, y, fHalf, 0.0f), "Output", "Binaries/Windows_Development/App.exe");
    y += 46.0f;
    // The app folder is counted on a worker thread and counted again when its files change (Views/ToolsJobs.cpp).
#if PLUI_SUPPORTS_DIRECTORY_WATCHER
    const plUiStringView sAppFolder = m_Showcase.m_bHeadless ? plUiStringView("Counted in the window") : (m_sAppFolderFact.empty() ? plUiStringView("Counting...") : plUiStringView(m_sAppFolderFact));
#else
    const plUiStringView sAppFolder = "No folder in the browser";
#endif
    m_Ui.Fact(plUiRect(x1, y, fHalf, 0.0f), "App folder", sAppFolder);
    m_Ui.Fact(plUiRect(x1 + fHalf + 16.0f, y, fHalf, 0.0f), "Last build", m_sToolsLastBuild);
  }

  // --- Column 2: charts, status icons, wrapped text ---
  y = inner.y;
  m_Ui.SectionHeader(x2, y, fColumnW, "SPARKLINE, BARS AND METER");
  y += 34.0f;
  {
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x2, y, fColumnW, 16.0f), "Cache hits, last 20 builds", 12.0f, T.m_TextDim);
    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(x2, y, fColumnW, 16.0f), "92 %", 12.0f, T.m_Text, plUiTextHAlign::Right);
    m_Ui.Sparkline(plUiRect(x2, y + 22.0f, fColumnW, 40.0f), std::span(kHitRate), 0.0f, 100.0f);
    y += 76.0f;

    m_Ui.Label(plUiFontSlot::Body, plUiRect(x2, y, fColumnW, 16.0f), "Actions per second", 12.0f, T.m_TextDim);
    m_Ui.BarChart(plUiRect(x2, y + 22.0f, fColumnW, 40.0f), std::span(kActionsPerSecond), 0.0f, &T.m_AnsiBlue);
    y += 76.0f;

    m_Ui.Label(plUiFontSlot::Body, plUiRect(x2, y, fColumnW, 16.0f), "Slots: 9 busy, 3 waiting, 4 free", 12.0f, T.m_TextDim);
    const float fractions[] = {9.0f / 16.0f, 3.0f / 16.0f};
    const plUiColor8 colors[] = {T.m_Accent, T.m_Warning};
    m_Ui.Meter(plUiRect(x2, y + 22.0f, fColumnW, 8.0f), std::span(fractions), std::span(colors));
    y += 30.0f + kSectionGap;
  }

  m_Ui.SectionHeader(x2, y, fColumnW, "STATUS ICONS");
  y += 30.0f;
  {
    struct IconSample
    {
      const char* m_szPath;
      plUiColor8 m_Color;
      const char* m_szName;
    };
    const IconSample icons[] = {{plUiIcons::kInfo, T.m_AccentInk, "kInfo"}, {plUiIcons::kSuccess, T.m_Success, "kSuccess"},
      {plUiIcons::kWarning, T.m_Warning, "kWarning"}, {plUiIcons::kError, T.m_Error, "kError"}};
    const float fCell = fColumnW / 4.0f;
    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(icons); ++i)
    {
      const float cx = x2 + i * fCell;
      m_Ui.GetBuilder().AddPath(icons[i].m_szPath, plUiRect(cx + (fCell - 32.0f) * 0.5f, y, 32.0f, 32.0f), icons[i].m_Color);
      m_Ui.Label(plUiFontSlot::Mono, plUiRect(cx, y + 38.0f, fCell, 16.0f), icons[i].m_szName, 11.0f, T.m_TextDim, plUiTextHAlign::Center);
    }
    y += 56.0f + kSectionGap;
  }

  m_Ui.SectionHeader(x2, y, fColumnW, "MEASURED WRAPPED TEXT");
  y += 30.0f;
  {
    const plUiStringView sText = "MeasureTextHeight() gives the height a wrapping label needs at a width, so cards and toasts can size themselves "
                               "to their text before they draw it.";
    const float fTextW = fColumnW - 24.0f;
    const float fTextH = m_Ui.MeasureTextHeight(plUiFontSlot::Body, sText, 13.0f, fTextW);
    const plUiRect card(x2, y, fColumnW, fTextH + 24.0f);
    m_Ui.GetBuilder().AddRect(card, T.m_Surface, plUiTheme::Slant(8.0f));
    m_Ui.GetBuilder().AddRectOutline(card, T.m_Line, 1.0f, plUiTheme::Slant(8.0f));
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x2 + 12.0f, y + 12.0f, fTextW, fTextH), sText, 13.0f, T.m_Text, plUiTextHAlign::Left, plUiTextVAlign::Top, true);
    y += card.height + kSectionGap;
  }

  // What the Build button's child process prints, in the space left under the column.
  const float fBottom = inner.y + inner.height;
  if (fBottom - y >= 100.0f)
    DrawToolsOutput(plUiRect(x2, y, fColumnW, fBottom - y));

  // --- Column 3: curves and overlay launchers ---
  y = inner.y;
  m_Ui.SectionHeader(x3, y, fColumnW, "CURVES");
  y += 34.0f;
  {
    const plUiRect graph(x3, y, fColumnW, 196.0f);
    plUiDrawBuilder& b = m_Ui.GetBuilder();
    b.AddRect(graph, T.m_Surface, plUiTheme::Slant(8.0f));
    b.AddRectOutline(graph, T.m_Line, 1.0f, plUiTheme::Slant(8.0f));

    const plUiVec2 vNode(92.0f, 30.0f);
    const plUiRect nodes[] = {
      plUiRect(graph.x + 16.0f, graph.y + 24.0f, vNode.x, vNode.y),
      plUiRect(graph.x + 16.0f, graph.y + 128.0f, vNode.x, vNode.y),
      plUiRect(graph.Right() - vNode.x - 16.0f, graph.y + 52.0f, vNode.x, vNode.y),
      plUiRect(graph.Right() - vNode.x - 16.0f, graph.y + 140.0f, vNode.x, vNode.y),
    };
    const char* const kNodeNames[] = {"App", "Tests", "Core", "Render"};
    auto right = [](const plUiRect& r) { return plUiVec2(r.Right(), r.y + r.height * 0.5f); };
    auto left = [](const plUiRect& r) { return plUiVec2(r.x, r.y + r.height * 0.5f); };

    // Solid connectors with arrowheads, a dashed one for a weak link, and a free Bezier through two control points.
    b.AddCurve(right(nodes[0]), left(nodes[2]), T.m_AccentInk, 1.5f, 0.0f, 0.0f, 7.0f);
    b.AddCurve(right(nodes[0]), left(nodes[3]), T.m_TextDim, 1.5f, 0.0f, 0.0f, 7.0f);
    b.AddCurve(right(nodes[1]), left(nodes[2]), T.m_TextFaint, 1.5f, 5.0f, 4.0f, 7.0f);
    b.AddBezier(plUiVec2(graph.x + 120.0f, graph.y + 176.0f), plUiVec2(graph.x + 150.0f, graph.y + 110.0f), plUiVec2(graph.x + 210.0f, graph.y + 190.0f),
      plUiVec2(graph.x + 240.0f, graph.y + 120.0f), plUiTheme::Fade(T.m_Warning, 0.8f), 1.0f, 3.0f, 3.0f);

    for (std::uint32_t i = 0; i < PLUI_ARRAY_SIZE(nodes); ++i)
    {
      b.AddRect(nodes[i], T.m_Raised, plUiTheme::Slant(6.0f));
      b.AddRectOutline(nodes[i], i == 0 ? T.m_AccentInk : T.m_LineStrong, 1.0f, plUiTheme::Slant(6.0f));
      m_Ui.Label(plUiFontSlot::SemiBold, nodes[i], kNodeNames[i], 12.0f, T.m_Text, plUiTextHAlign::Center);
    }
    y += graph.height + kSectionGap;
  }

  m_Ui.SectionHeader(x3, y, fColumnW, "OVERLAYS");
  y += 34.0f;
  {
    if (m_Ui.Button(m_Ui.GetId("tools.sheet"), plUiRect(x3, y, fColumnW, 34.0f), "Open a side sheet", {.m_szIconPath = plUiIcons::kPlus}))
      m_bToolsSheetOpen = true;
    y += 42.0f;
    if (m_Ui.Button(m_Ui.GetId("tools.palette"), plUiRect(x3, y, fColumnW, 34.0f), "Command palette", {.m_szIconPath = plUiIcons::kSearch}))
      m_ToolsPalette.Open();
    m_Ui.KeyHint(x3 + fColumnW - m_Ui.MeasureKeyHint("Ctrl+K") - 12.0f, y + 17.0f, "Ctrl+K");
    y += 42.0f;

    const float fToastW = (fColumnW - 3.0f * 8.0f) / 4.0f;
    const char* const kKinds[] = {"Info", "Success", "Warning", "Error"};
    const char* const kTexts[] = {"Reading the rules of 14 modules.", "Build succeeded in 4.2 s.", "2 warnings in Render.",
      "Build failed: Core/Math.cpp(41): error C2065: 'kPi' was not declared."};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
      if (m_Ui.Button(m_Ui.GetId(kKinds[i]), plUiRect(x3 + i * (fToastW + 8.0f), y, fToastW, 30.0f), kKinds[i]))
        m_ToolsToasts.Show({.m_sText = kTexts[i], .m_Kind = static_cast<plUiToastKind>(i), .m_fDuration = i == 3 ? 0.0f : 5.0f, .m_sAction = i >= 2 ? "Show" : ""});
    }
    y += 38.0f;
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x3, y, fColumnW, 18.0f), "Errors stay until closed; the rest leave after 5 s.", 12.0f, T.m_TextFaint);
  }

  m_ToolsToasts.Draw(m_Ui, area);
}

void ToolsView::DrawOverlays()
{
  const plUiTheme& T = m_Ui.GetTheme();

  // The side sheet: a form in a scrolled body and the footer buttons.
  if (m_Ui.BeginSideSheet(m_Ui.GetId("tools.sheet"), "New module", 440.0f, &m_bToolsSheetOpen))
  {
    const plUiRect body = m_Ui.GetPopupContentRect();
    float y = m_Ui.BeginScrollArea(m_Ui.GetId("tools.sheet.scroll"), body, m_fToolsSheetContent, m_fToolsSheetScroll, {.m_bFrame = false}).y;
    const float x = body.x;
    const float w = body.width - 12.0f;

    const plUiStringView sIntro = "A module is a set of source files that compile together. Its rule file goes next to them.";
    const float fIntroH = m_Ui.MeasureTextHeight(plUiFontSlot::Body, sIntro, 13.0f, w);
    m_Ui.Label(plUiFontSlot::Body, plUiRect(x, y, w, fIntroH), sIntro, 13.0f, T.m_TextDim, plUiTextHAlign::Left, plUiTextVAlign::Top, true);
    y += fIntroH + 18.0f;

    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(x, y, w, 18.0f), "Name", 13.0f, T.m_Text);
    y += 24.0f;
    plUiTextEditOptions options;
    options.m_sPlaceholder = "Such as Audio";
    plUiTextEdit::Draw(m_Ui, m_Ui.GetId("tools.sheet.name"), plUiRect(x, y, w, 32.0f), m_ToolsSheetName, options);
    y += 46.0f;

    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(x, y, w, 18.0f), "Type", 13.0f, T.m_Text);
    y += 24.0f;
    m_Ui.Dropdown(m_Ui.GetId("tools.sheet.type"), plUiRect(x, y, 200.0f, 32.0f), std::span(kToolsModuleTypes), m_uiToolsSheetType);
    y += 46.0f;

    m_Ui.Label(plUiFontSlot::SemiBold, plUiRect(x, y, w, 18.0f), "Depends on", 13.0f, T.m_Text);
    y += 26.0f;
    plUiChip deps[4] = {{"Foundation"}, {"Core"}, {"Render"}, {"Tools"}};
    for (std::uint32_t i = 0; i < 4; ++i)
      deps[i].m_bSelected = (m_uiToolsSheetDeps & (1u << i)) != 0;
    std::uint32_t uiClicked = plUiInvalidIndex;
    y += m_Ui.ChipList(m_Ui.GetId("tools.sheet.deps"), plUiRect(x, y, w, 0.0f), std::span(deps), &uiClicked) + 18.0f;
    if (uiClicked != plUiInvalidIndex)
      m_uiToolsSheetDeps ^= 1u << uiClicked;

    const plUiStringView sName = m_ToolsSheetName.m_sText.empty() ? plUiStringView("Audio") : plUiStringView(m_ToolsSheetName.m_sText);
    m_Ui.Fact(plUiRect(x, y, w, 0.0f), "Rule file", plUiString8::Concat("Code/", sName, "/", sName, ".module.cs"));
    y += 48.0f;

    m_fToolsSheetContent = y - (body.y - m_fToolsSheetScroll);
    m_Ui.EndScrollArea();

    const plUiSheetButton buttons[] = {{"Cancel", plUiButtonStyle::Quiet}, {"Create the module", plUiButtonStyle::Primary, plUiIcons::kPlus, m_ToolsSheetName.m_sText.empty() && !m_Showcase.m_bHeadless}};
    const std::uint32_t uiButton = m_Ui.SideSheetButtons(std::span(buttons));
    if (uiButton == 1)
      m_ToolsToasts.Show({.m_sText = plUiString8::Concat("Created ", m_ToolsSheetName.m_sText), .m_Kind = plUiToastKind::Success, .m_fDuration = 4.0f});
    if (uiButton != plUiInvalidIndex)
      m_bToolsSheetOpen = false;
    m_Ui.EndSideSheet();
  }

  // The command palette over the page's commands.
  const std::uint32_t uiCommand = plUiCommandPalette::Draw(m_Ui, m_Ui.GetId("tools.commands"), std::span(kToolsCommands), m_ToolsPalette);
  if (uiCommand != plUiInvalidIndex)
  {
    if (plUiStringView(kToolsCommands[uiCommand].m_sLabel) == "Switch light and dark")
      m_Showcase.m_bLight = !m_Showcase.m_bLight;
    else if (plUiStringView(kToolsCommands[uiCommand].m_sLabel) == "Go to Stage")
      m_Showcase.SelectTab(TabStage);
    else if (plUiStringView(kToolsCommands[uiCommand].m_sLabel) == "Build" || plUiStringView(kToolsCommands[uiCommand].m_sLabel) == "Rebuild from scratch")
      StartToolsJob(plUiStringView(kToolsCommands[uiCommand].m_sLabel) != "Build");
    else
      m_ToolsToasts.Show({.m_sText = plUiString8::Concat("Ran \"", kToolsCommands[uiCommand].m_sLabel, "\""), .m_fDuration = 3.0f});
  }
}
