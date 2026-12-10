// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiShowcase/App/ShowcaseApp.h>
#include <UiShowcase/Content/ShowcaseAssets.h>

// The app around the showcase: start-up, the frame callback that hands the area between the bars to the selected page,
// the theme, and the global shortcuts.

namespace
{
  constexpr float kBuildTimeSmoothing = 0.08f; ///< weight of the newest frame in the smoothed build time
} // namespace

ShowcaseApp::ShowcaseApp(plUiApp& ref_app)
  : m_App(ref_app)
  , m_Backend(ref_app.GetBackend())
  , m_Ui(ref_app.GetContext())
  , m_Body(ref_app.GetFont(plUiFontSlot::Body))
  , m_Semi(ref_app.GetFont(plUiFontSlot::SemiBold))
  , m_Display(ref_app.GetFont(plUiFontSlot::Display))
  , m_Mono(ref_app.GetFont(plUiFontSlot::Mono))
{
}

bool ShowcaseApp::InitializeResources()
{
  m_App.SetSubmitCallback(std::bind_front(&ShowcaseApp::SubmitWorldCanvases, this));
  ApplyTheme();
  m_Data.Initialize();
  m_Text.Initialize();
  m_Windows.Initialize();
  if (m_Chrome.m_bAccessOverlay)
    m_Chrome.SetAccessOverlay(true);
  return m_Surface.Initialize(m_Backend);
}

void ShowcaseApp::ShutdownResources()
{
  StopServices();
  m_App.SetSubmitCallback({});

  if (m_SwapChain != plUiInvalidSwapChainId)
  {
    m_Backend.DestroySwapChain(m_SwapChain);
    m_SwapChain = plUiInvalidSwapChainId;
  }
}

int ShowcaseApp::RunInteractive()
{
  StartServices();
  return m_App.Run(std::bind_front(&ShowcaseApp::OnFrame, this));
}

void ShowcaseApp::OnFrame(plUiContext& ref_ui, const plUiRect& client)
{
  m_Input = ref_ui.GetInput();
  m_Size = plUiSizeU32(static_cast<std::uint32_t>(client.width * m_Input.m_fDpiScale + 0.5f), static_cast<std::uint32_t>(client.height * m_Input.m_fDpiScale + 0.5f));

  const float fDeltaSeconds = m_fFixedDeltaSeconds >= 0.0f ? m_fFixedDeltaSeconds : m_App.GetFrameDeltaSeconds();

  // The CPU cost of the previous frame: building plus submitting, without waiting for the back buffer or presenting.
  const plUiAppStats& stats = m_App.GetStats();
  if (stats.m_uiFramesDrawn > 0)
    m_fBuildMs += (stats.m_fBuildMs + stats.m_fSubmitMs - m_fBuildMs) * kBuildTimeSmoothing;

  HandleShortcuts();
  Advance(fDeltaSeconds);

  const float fWidth = client.width;
  const float fHeight = client.height;
  const plUiTheme& theme = ref_ui.GetTheme();

  m_Stage.m_bHasWorldCanvases = false;

  plUiDrawBuilder& builder = ref_ui.GetBuilder();
  builder.SetGeometryFeather(m_fGeometryFeather);
  builder.AddRect(plUiRect(0, 0, fWidth, fHeight), theme.m_Field);
  m_Chrome.DrawTopBar(fWidth);

  // Views draw between the two bars and are clipped to that area.
  const plUiRect viewArea(0.0f, ShowcaseLayout::kTopBarHeight, fWidth, fHeight - ShowcaseLayout::kTopBarHeight - ShowcaseLayout::kBottomBarHeight);
  builder.PushClip(viewArea);
  switch (m_uiTab)
  {
    case TabStage: m_Stage.Draw(viewArea, fDeltaSeconds); break;
    case TabType: m_Type.Draw(viewArea); break;
    case TabSurface: m_Surface.Draw(viewArea); break;
    case TabMotion: m_Motion.Draw(viewArea); break;
    case TabData: m_Data.Draw(viewArea); break;
    case TabText: m_Text.Draw(viewArea); break;
    case TabWindows: m_Windows.Draw(viewArea); break;
    case TabTools: m_Tools.Draw(viewArea); break;
    default: m_Controls.Draw(viewArea); break;
  }
  builder.PopClip();

  m_Chrome.DrawBottomBar(fWidth, fHeight);

  // The Windows page's dialogs are modal over the whole window, so they are drawn after the bars.
  if (m_uiTab >= TabData)
    m_Windows.DrawDialogs();
  if (m_uiTab == TabTools)
    m_Tools.DrawOverlays();
  if (m_Chrome.m_bAccessOverlay)
    m_Chrome.DrawAccessOverlay(fWidth, fHeight);

  // The chrome's theme and accent pickers take effect from the next frame.
  ApplyTheme();
  SaveViewSettings();
  m_bInputFocusedLastFrame = ref_ui.HasFocusedInput();

  // The showcase animates continuously while motion is on; otherwise it only redraws on input.
  if (m_bMotion || m_Motion.m_bPlaying)
    ref_ui.RequestRedraw();
}

void ShowcaseApp::SubmitWorldCanvases(plUiSwapChainBackend& ref_backend, const plUiViewParams& screenView)
{
  const plUiDrawOutput& mainDraw = m_App.GetDrawOutput();
  m_uiBatches = mainDraw.m_Batches.size();
  m_uiVertices = mainDraw.m_Vertices.size();

  // The Stage page draws two more canvases in 3D world space after the main one.
  m_Stage.SubmitWorldCanvases(ref_backend, screenView);
}

void ShowcaseApp::HandleShortcuts()
{
  for (const plUiKeyEvent& e : m_Input.m_KeyEvents)
  {
    if (e.m_bRepeat)
      continue;

    // Escape unwinds one level: it leaves a focused text field (the context drops the focus), otherwise it closes the
    // dropdown. It never quits.
    if (e.m_Key == plUiKey::Escape)
    {
      if (!m_bInputFocusedLastFrame)
        m_Controls.m_bComboOpen = false;
      continue;
    }

    // F12 shows or hides the accessibility tree over the page, also while a text field has focus.
    if (e.m_Key == plUiKey::F12 && !e.m_Modifiers.m_bCtrl && !e.m_Modifiers.m_bAlt && !e.m_Modifiers.m_bShift)
    {
      m_Chrome.SetAccessOverlay(!m_Chrome.m_bAccessOverlay);
      continue;
    }

    // Ctrl+K opens the command palette of the Tools page while no dialog is up.
    if (e.m_Key == plUiKey::K && e.m_Modifiers.m_bCtrl && !e.m_Modifiers.m_bAlt && m_uiTab == TabTools && !m_Ui.IsAnyPopupOpen())
    {
      m_Tools.m_ToolsPalette.Open();
      continue;
    }

    // Single-key shortcuts only apply while no text field has focus and no modifier is held.
    if (m_Ui.HasFocusedInput() || e.m_Modifiers.m_bCtrl || e.m_Modifiers.m_bAlt)
      continue;

    if (e.m_Key >= plUiKey::Key1 && e.m_Key <= plUiKey::Key9)
      SelectTab(static_cast<std::uint32_t>(e.m_Key) - static_cast<std::uint32_t>(plUiKey::Key1));
    else if (e.m_Key == plUiKey::Space)
      m_Motion.m_bPlaying = !m_Motion.m_bPlaying;
    else if (e.m_Key == plUiKey::T)
      m_bLight = !m_bLight;
    else if (e.m_Key == plUiKey::A)
      m_Accent = static_cast<plUiAccent>((static_cast<std::uint32_t>(m_Accent) + 1) % plUiTheme::kAccentCount);
  }
}

void ShowcaseApp::Advance(float fDeltaSeconds)
{
  if (m_bMotion)
    m_fTime += fDeltaSeconds;

  // The timeline plays unless the user is scrubbing it.
  if (m_Motion.m_bPlaying && m_Ui.GetActiveId() != WidgetScrub)
  {
    m_Motion.m_fPlayhead += fDeltaSeconds;
    if (m_Motion.m_fPlayhead >= ShowcaseAssets::kTimelineDuration)
    {
      m_Motion.m_fPlayhead = m_Motion.m_bLoop ? m_Motion.m_fPlayhead - ShowcaseAssets::kTimelineDuration : ShowcaseAssets::kTimelineDuration;
      m_Motion.m_bPlaying = m_Motion.m_bLoop;
    }
  }
}

void ShowcaseApp::SelectTab(std::uint32_t uiTab)
{
  m_uiTab = uiTab;
  m_Ui.ClearFocusedInput();
  m_Controls.m_bComboOpen = false;
}

void ShowcaseApp::ApplyTheme()
{
  if (m_bAppliedLight == m_bLight && m_AppliedAccent == m_Accent && !m_bDisplaySettingsChanged)
    return;

  m_bDisplaySettingsChanged = false;
  m_bAppliedLight = m_bLight;
  m_AppliedAccent = m_Accent;
  ++m_uiThemeRevision;
  m_App.SetTheme(GetCurrentTheme());
}

plUiTheme ShowcaseApp::GetCurrentTheme() const
{
  return plUiTheme::ResolveForSystem(m_bLight, m_Accent, m_DisplaySettings);
}

void ShowcaseApp::ReplayDrawList(const plUiDrawListWriter& drawList, const plUiRect& rect)
{
  m_Ui.GetBuilder().ReplayDrawList(drawList.GetData(), rect, &m_Body.m_Font, m_Body.m_uiTextureId, &m_Mono.m_Font, m_Mono.m_uiTextureId);
}
