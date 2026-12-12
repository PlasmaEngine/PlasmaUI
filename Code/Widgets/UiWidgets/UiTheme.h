// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiColor.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiVec.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiWidgetsDLL.h>

/// \brief Built-in SVG path strings for standard UI chrome icons.
namespace plUiIcons
{
  inline constexpr const char* kPlay = "M 0 0 L 100 55 L 0 110 Z";
  inline constexpr const char* kCheck = "M 14 54 L 38 78 L 86 24 L 76 14 L 38 58 L 24 44 Z";
  inline constexpr const char* kChevronDown = "M 16 32 L 50 68 L 84 32 L 74 22 L 50 48 L 26 22 Z";
  inline constexpr const char* kChevronRight = "M 32 16 L 68 50 L 32 84 L 22 74 L 48 50 L 22 26 Z";
  inline constexpr const char* kChevronLeft = "M 68 16 L 32 50 L 68 84 L 78 74 L 52 50 L 78 26 Z";
  inline constexpr const char* kSearch =
    "M 42 12 C 25 12 12 25 12 42 C 12 59 25 72 42 72 C 49 72 56 69 61 65 L 82 86 L 90 78 L 69 57 C 73 52 72 47 72 42 C 72 25 59 12 42 12 Z "
    "M 42 22 C 53 22 62 31 62 42 C 62 53 53 62 42 62 C 31 62 22 53 22 42 C 22 31 31 22 42 22 Z";
  inline constexpr const char* kClose = "M 22 14 L 50 42 L 78 14 L 86 22 L 58 50 L 86 78 L 78 86 L 50 58 L 22 86 L 14 78 L 42 50 L 14 22 Z";
  inline constexpr const char* kChevronUp = "M 16 68 L 50 32 L 84 68 L 74 78 L 50 52 L 26 78 Z";
  inline constexpr const char* kSortDown = "M 18 30 L 82 30 L 50 74 Z";
  inline constexpr const char* kSortUp = "M 18 70 L 82 70 L 50 26 Z";
  inline constexpr const char* kStop = "M 14 14 L 86 14 L 86 86 L 14 86 Z";
  inline constexpr const char* kPlus = "M 42 12 L 58 12 L 58 42 L 88 42 L 88 58 L 58 58 L 58 88 L 42 88 L 42 58 L 12 58 L 12 42 L 42 42 Z";
  inline constexpr const char* kHome = "M 50 8 L 94 48 L 80 48 L 80 90 L 58 90 L 58 62 L 42 62 L 42 90 L 20 90 L 20 48 L 6 48 Z";
  inline constexpr const char* kFolder = "M 6 16 L 40 16 L 50 28 L 94 28 L 94 84 L 6 84 Z";
  inline constexpr const char* kFile = "M 18 6 L 60 6 L 84 30 L 84 94 L 18 94 Z M 56 14 L 56 34 L 76 34 Z";
  inline constexpr const char* kBuild = "M 14 10 L 74 10 L 90 24 L 90 38 L 60 38 L 60 92 L 40 92 L 40 38 L 14 38 Z";
  inline constexpr const char* kRefresh =
    "M 50 12 C 29 12 12 29 12 50 C 12 71 29 88 50 88 C 68 88 83 76 87 59 L 73 56 C 70 67 61 74 50 74 C 37 74 26 63 26 50 C 26 37 37 26 50 26 "
    "C 57 26 63 29 67 33 L 54 46 L 90 46 L 90 10 L 77 23 C 70 16 61 12 50 12 Z";
  inline constexpr const char* kTrash = "M 38 6 L 62 6 L 66 16 L 90 16 L 90 28 L 10 28 L 10 16 L 34 16 Z M 18 36 L 82 36 L 76 94 L 24 94 Z";
  inline constexpr const char* kNodes =
    "M 38 8 L 62 8 L 62 32 L 54 32 L 54 46 L 82 46 L 82 68 L 92 68 L 92 92 L 64 92 L 64 68 L 74 68 L 74 54 L 26 54 L 26 68 L 36 68 L 36 92 "
    "L 8 92 L 8 68 L 18 68 L 18 46 L 46 46 L 46 32 L 38 32 Z";
  inline constexpr const char* kWarning = "M 50 8 L 96 90 L 4 90 Z M 45 36 L 55 36 L 55 64 L 45 64 Z M 45 70 L 55 70 L 55 80 L 45 80 Z";
  inline constexpr const char* kError =
    "M 50 6 C 74 6 94 26 94 50 C 94 74 74 94 50 94 C 26 94 6 74 6 50 C 6 26 26 6 50 6 Z "
    "M 34 28 L 50 44 L 66 28 L 72 34 L 56 50 L 72 66 L 66 72 L 50 56 L 34 72 L 28 66 L 44 50 L 28 34 Z";
  inline constexpr const char* kInfo =
    "M 50 6 C 74 6 94 26 94 50 C 94 74 74 94 50 94 C 26 94 6 74 6 50 C 6 26 26 6 50 6 Z "
    "M 44 42 L 56 42 L 56 76 L 44 76 Z M 44 22 L 56 22 L 56 34 L 44 34 Z";
  inline constexpr const char* kSuccess =
    "M 50 6 C 74 6 94 26 94 50 C 94 74 74 94 50 94 C 26 94 6 74 6 50 C 6 26 26 6 50 6 Z "
    "M 27 51 L 43 67 L 75 35 L 67 27 L 43 51 L 35 43 Z";
  inline constexpr const char* kCopy = "M 30 8 L 90 8 L 90 70 L 74 70 L 74 26 L 30 26 Z M 10 30 L 70 30 L 70 92 L 10 92 Z M 22 42 L 22 80 L 58 80 L 58 42 Z";
  inline constexpr const char* kTail = "M 42 8 L 58 8 L 58 52 L 78 32 L 88 43 L 50 80 L 12 43 L 22 32 L 42 52 Z M 12 84 L 88 84 L 88 96 L 12 96 Z";
  inline constexpr const char* kUndo =
    "M 40 14 L 40 34 L 62 34 C 80 34 92 46 92 62 C 92 78 80 90 62 90 L 30 90 L 30 76 L 62 76 C 72 76 78 70 78 62 C 78 54 72 48 62 48 L 40 48 "
    "L 40 68 L 8 41 Z";
  inline constexpr const char* kRedo =
    "M 60 14 L 60 34 L 38 34 C 20 34 8 46 8 62 C 8 78 20 90 38 90 L 70 90 L 70 76 L 38 76 C 28 76 22 70 22 62 C 22 54 28 48 38 48 L 60 48 "
    "L 60 68 L 92 41 Z";
} // namespace plUiIcons

/// \brief The built-in accent colours plUiTheme::Make takes, from warm to cool.
enum class plUiAccent : std::uint8_t
{
  Plasma, ///< Plasma UI's own magenta, the default
  Red,
  Orange,
  Amber,
  Yellow,
  Lime,
  Green,
  Teal,
  Cyan,
  Blue,
  Indigo,
  Violet,
  Purple,
  Slate, ///< a muted blue-grey
  Plain, ///< no colour: white on the dark theme, near-black on the light theme

  Count
};

/// \brief Colours of one accent preset.
struct plUiAccentPreset
{
  const char* m_szName;
  plUiColor8 m_Fill;       ///< accent fill on both themes, and accent ink on the dark theme
  plUiColor8 m_InkOnLight; ///< accent text and thin lines on the light theme, at least 4.5:1 against white
};

/// \brief The colours of the system's high contrast theme, as Windows and browsers name them.
struct plUiSystemColors
{
  plUiColor8 m_Window = plUiColor8(0, 0, 0, 255);           ///< backgrounds
  plUiColor8 m_WindowText = plUiColor8(255, 255, 255, 255); ///< text and lines on m_Window
  plUiColor8 m_Highlight = plUiColor8(26, 235, 255, 255);   ///< selection and the focus
  plUiColor8 m_HighlightText = plUiColor8(0, 0, 0, 255);    ///< text on m_Highlight
  plUiColor8 m_GrayText = plUiColor8(63, 242, 63, 255);     ///< disabled text
  plUiColor8 m_Hotlight = plUiColor8(255, 255, 0, 255);     ///< links
  plUiColor8 m_ButtonFace = plUiColor8(0, 0, 0, 255);       ///< button backgrounds
  plUiColor8 m_ButtonText = plUiColor8(255, 255, 255, 255); ///< button text and outlines
};

/// \brief The system's display settings for people who need more contrast or less motion. The platform shells read
/// them (plUiPlatformShell::GetDisplaySettings()) and plUiTheme::MakeForSystem() turns them into a theme.
struct plUiDisplaySettings
{
  bool m_bHighContrast = false;    ///< Windows high contrast, or the browser's forced colours or "more contrast"
  bool m_bReducedMotion = false;   ///< Windows "Animation effects" off, or the browser's prefers-reduced-motion
  bool m_bHasSystemColors = false; ///< m_Colors are the system's high contrast colours; otherwise built-in ones are used
  plUiSystemColors m_Colors;
};

/// \brief Colour palette and shape motif for Plasma UI widgets.
///
/// A default-constructed theme is the dark theme with the Plasma accent, the same as Make(false). Make(),
/// MakeHighContrast() and MakeForSystem() build the others.
struct PLUI_WIDGETS_API plUiTheme
{
  plUiColor8 m_Field = plUiColor8(17, 17, 18, 255);      ///< window background
  plUiColor8 m_Surface = plUiColor8(24, 24, 26, 255);    ///< bars, wells, plots
  plUiColor8 m_Raised = plUiColor8(34, 34, 37, 255);     ///< controls and floating panels
  plUiColor8 m_Line = plUiColor8(40, 40, 44, 255);       ///< hairlines
  plUiColor8 m_LineStrong = plUiColor8(68, 68, 74, 255); ///< control outlines
  plUiColor8 m_Text = plUiColor8(243, 243, 245, 255);
  plUiColor8 m_TextDim = plUiColor8(166, 166, 173, 255);
  plUiColor8 m_TextFaint = plUiColor8(108, 108, 116, 255);
  plUiColor8 m_Accent = plUiColor8(242, 56, 160, 255);    ///< accent fills
  plUiColor8 m_AccentInk = plUiColor8(242, 56, 160, 255); ///< accent readable as text and thin lines on m_Field
  plUiColor8 m_OnAccent = plUiColor8(17, 17, 18, 255);    ///< text on an accent fill
  plUiColor8 m_Shadow = plUiColor8(0, 0, 0, 150);
  plUiColor8 m_FocusRing = plUiColor8(242, 56, 160, 255); ///< keyboard focus outline
  plUiColor8 m_Backdrop = plUiColor8(0, 0, 0, 140);       ///< dims the window behind a modal dialog
  plUiColor8 m_Success = plUiColor8(76, 175, 122, 255);   ///< done and connected dots
  plUiColor8 m_Warning = plUiColor8(216, 162, 60, 255);   ///< warning text, icons and badges
  plUiColor8 m_Error = plUiColor8(226, 96, 92, 255);      ///< failed states, error text, danger button fill
  plUiColor8 m_OnError = plUiColor8(17, 17, 18, 255);     ///< text on an m_Error fill
  plUiColor8 m_RowAlt = plUiColor8(21, 21, 22, 255);      ///< every second row of tables and trees
  plUiColor8 m_RowHover = plUiColor8(29, 29, 32, 255);    ///< hovered table, tree and list rows
  plUiColor8 m_SelectionInactive = plUiColor8(42, 42, 46, 255); ///< selected rows of a view without keyboard focus
  plUiColor8 m_Scrim = plUiColor8(0, 0, 0, 143);          ///< backdrop behind a modal
  plUiColor8 m_AnsiCyan = plUiColor8(98, 184, 180, 255);  ///< ANSI cyan in logs
  plUiColor8 m_AnsiBlue = plUiColor8(122, 167, 217, 255); ///< ANSI blue in logs
  bool m_bLight = false;
  bool m_bHighContrast = false;  ///< from MakeHighContrast(): flat colours, strong outlines, wide focus rings
  bool m_bReducedMotion = false; ///< widgets jump instead of animating, and carets stop blinking

  // Metrics in logical units.
  float m_fFontSize = 13.0f;        ///< body text in controls
  float m_fSpacing = 8.0f;          ///< gap between controls
  float m_fSpacingSmall = 4.0f;     ///< gap inside compound controls
  float m_fFocusRingWidth = 1.5f;
  float m_fFocusRingOffset = 2.0f;  ///< gap between a control and its focus ring
  float m_fPopupItemHeight = 28.0f; ///< dropdown list rows
  float m_fPopupPadding = 4.0f;     ///< around popup lists
  float m_fDropdownMaxHeight = 260.0f;
  float m_fMenuItemHeight = 26.0f;
  float m_fMenuMinWidth = 180.0f;
  float m_fMenuSeparatorHeight = 9.0f;
  float m_fModalTitleHeight = 40.0f;
  float m_fScrollbarSize = 10.0f; ///< scrollbar track thickness
  float m_fScrollbarMinThumb = 24.0f;
  float m_fSplitterThickness = 6.0f; ///< splitter handle hit area
  float m_fTabMinWidth = 72.0f;
  float m_fTabMaxWidth = 220.0f;
  float m_fTooltipDelay = 0.5f; ///< seconds of hover before a tooltip shows
  float m_fTooltipMaxWidth = 320.0f;

  static constexpr std::uint32_t kAccentCount = static_cast<std::uint32_t>(plUiAccent::Count);

  /// Colours of an accent. A value outside the enum gives plUiAccent::Plasma's.
  static const plUiAccentPreset& GetAccentPreset(plUiAccent accent)
  {
    static const plUiAccentPreset kPresets[kAccentCount] = {
      {"Plasma", plUiColor8(242, 56, 160, 255), plUiColor8(204, 22, 124, 255)},
      {"Red", plUiColor8(239, 68, 68, 255), plUiColor8(196, 30, 30, 255)},
      {"Orange", plUiColor8(249, 115, 22, 255), plUiColor8(180, 70, 0, 255)},
      {"Amber", plUiColor8(245, 166, 35, 255), plUiColor8(150, 95, 0, 255)},
      {"Yellow", plUiColor8(250, 214, 40, 255), plUiColor8(128, 100, 0, 255)},
      {"Lime", plUiColor8(190, 242, 60, 255), plUiColor8(84, 120, 0, 255)},
      {"Green", plUiColor8(52, 199, 89, 255), plUiColor8(22, 128, 58, 255)},
      {"Teal", plUiColor8(11, 222, 179, 255), plUiColor8(0, 128, 104, 255)},
      {"Cyan", plUiColor8(34, 200, 238, 255), plUiColor8(0, 118, 150, 255)},
      {"Blue", plUiColor8(64, 140, 255, 255), plUiColor8(30, 96, 214, 255)},
      {"Indigo", plUiColor8(110, 118, 255, 255), plUiColor8(72, 72, 214, 255)},
      {"Violet", plUiColor8(150, 100, 250, 255), plUiColor8(112, 58, 214, 255)},
      {"Purple", plUiColor8(190, 80, 230, 255), plUiColor8(142, 40, 178, 255)},
      {"Slate", plUiColor8(140, 160, 185, 255), plUiColor8(72, 88, 110, 255)},
      {"Plain", plUiColor8(255, 255, 255, 255), plUiColor8(17, 17, 18, 255)},
    };
    const std::uint32_t uiIndex = static_cast<std::uint32_t>(accent);
    return kPresets[uiIndex < kAccentCount ? uiIndex : 0];
  }

  /// The accent whose preset name is sName, ignoring case, for settings files and command lines.
  /// Returns false and leaves out_accent alone when no preset has that name.
  static bool FindAccent(plUiStringView sName, plUiAccent& out_accent)
  {
    for (std::uint32_t i = 0; i < kAccentCount; ++i)
    {
      const plUiAccent accent = static_cast<plUiAccent>(i);
      if (plUiString8::IsEqualNoCase(sName, GetAccentPreset(accent).m_szName))
      {
        out_accent = accent;
        return true;
      }
    }
    return false;
  }

  /// The light or dark theme with an accent preset.
  static plUiTheme Make(bool bLight, plUiAccent accentChoice = plUiAccent::Plasma)
  {
    const plUiAccentPreset& accent = GetAccentPreset(accentChoice);
    const bool bPlain = accentChoice == plUiAccent::Plain;

    plUiTheme t;
    t.m_bLight = bLight;
    if (bLight)
    {
      t.m_Field = plUiColor8(255, 255, 255, 255);
      t.m_Surface = plUiColor8(245, 245, 246, 255);
      t.m_Raised = plUiColor8(255, 255, 255, 255);
      t.m_Line = plUiColor8(226, 226, 229, 255);
      t.m_LineStrong = plUiColor8(184, 184, 190, 255);
      t.m_Text = plUiColor8(17, 17, 18, 255);
      t.m_TextDim = plUiColor8(78, 78, 84, 255);
      t.m_TextFaint = plUiColor8(134, 134, 141, 255);
      t.m_Accent = bPlain ? plUiColor8(17, 17, 18, 255) : accent.m_Fill;
      t.m_AccentInk = accent.m_InkOnLight;
      t.m_Shadow = plUiColor8(17, 17, 18, 46);
      t.m_Backdrop = plUiColor8(17, 17, 18, 90);
      t.m_Success = plUiColor8(30, 138, 80, 255);
      t.m_Warning = plUiColor8(166, 106, 0, 255);
      t.m_Error = plUiColor8(200, 50, 44, 255);
      t.m_OnError = plUiColor8(255, 255, 255, 255);
      t.m_RowAlt = plUiColor8(250, 250, 251, 255);
      t.m_RowHover = plUiColor8(240, 240, 242, 255);
      t.m_SelectionInactive = plUiColor8(228, 228, 232, 255);
      t.m_Scrim = plUiColor8(17, 17, 18, 77);
      t.m_AnsiCyan = plUiColor8(31, 127, 130, 255);
      t.m_AnsiBlue = plUiColor8(47, 109, 176, 255);
    }
    else
    {
      t.m_Field = plUiColor8(17, 17, 18, 255);
      t.m_Surface = plUiColor8(24, 24, 26, 255);
      t.m_Raised = plUiColor8(34, 34, 37, 255);
      t.m_Line = plUiColor8(40, 40, 44, 255);
      t.m_LineStrong = plUiColor8(68, 68, 74, 255);
      t.m_Text = plUiColor8(243, 243, 245, 255);
      t.m_TextDim = plUiColor8(166, 166, 173, 255);
      t.m_TextFaint = plUiColor8(108, 108, 116, 255);
      t.m_Accent = accent.m_Fill;
      t.m_AccentInk = accent.m_Fill;
      t.m_Shadow = plUiColor8(0, 0, 0, 150);
      t.m_Backdrop = plUiColor8(0, 0, 0, 140);
      t.m_Success = plUiColor8(76, 175, 122, 255);
      t.m_Warning = plUiColor8(216, 162, 60, 255);
      t.m_Error = plUiColor8(226, 96, 92, 255);
      t.m_OnError = plUiColor8(17, 17, 18, 255);
      t.m_RowAlt = plUiColor8(21, 21, 22, 255);
      t.m_RowHover = plUiColor8(29, 29, 32, 255);
      t.m_SelectionInactive = plUiColor8(42, 42, 46, 255);
      t.m_Scrim = plUiColor8(0, 0, 0, 143);
      t.m_AnsiCyan = plUiColor8(98, 184, 180, 255);
      t.m_AnsiBlue = plUiColor8(122, 167, 217, 255);
    }

    t.m_FocusRing = t.m_AccentInk;

    const float fLuma = 0.299f * t.m_Accent.r + 0.587f * t.m_Accent.g + 0.114f * t.m_Accent.b;
    t.m_OnAccent = fLuma > 110.0f ? plUiColor8(17, 17, 18, 255) : plUiColor8(255, 255, 255, 255);
    return t;
  }

  /// The high contrast theme from the system's colours: flat backgrounds, text and outlines in one colour, the
  /// selection and focus in the highlight colour, and wider focus rings.
  static plUiTheme MakeHighContrast(const plUiSystemColors& c)
  {
    plUiTheme t;
    const float fLuma = 0.299f * c.m_Window.r + 0.587f * c.m_Window.g + 0.114f * c.m_Window.b;
    t.m_bLight = fLuma > 128.0f;
    t.m_bHighContrast = true;

    t.m_Field = c.m_Window;
    t.m_Surface = c.m_Window;
    t.m_Raised = c.m_ButtonFace;
    t.m_Line = c.m_WindowText;
    t.m_LineStrong = c.m_ButtonText;
    t.m_Text = c.m_WindowText;
    t.m_TextDim = c.m_WindowText;
    t.m_TextFaint = c.m_GrayText;
    t.m_Accent = c.m_Highlight;
    t.m_AccentInk = c.m_Highlight;
    t.m_OnAccent = c.m_HighlightText;
    t.m_FocusRing = c.m_Highlight;
    t.m_Shadow = plUiColor8(0, 0, 0, 0);
    t.m_Backdrop = Fade(c.m_Window, 0.75f);
    t.m_Scrim = Fade(c.m_Window, 0.75f);
    t.m_RowAlt = c.m_Window;
    t.m_RowHover = c.m_Window;
    t.m_SelectionInactive = Mix(c.m_Window, c.m_WindowText, 0.35f);

    // States keep a colour of their own, picked for the background's brightness.
    t.m_Success = t.m_bLight ? plUiColor8(0, 100, 0, 255) : plUiColor8(63, 242, 63, 255);
    t.m_Warning = t.m_bLight ? plUiColor8(122, 90, 0, 255) : plUiColor8(255, 255, 0, 255);
    t.m_Error = t.m_bLight ? plUiColor8(176, 0, 0, 255) : plUiColor8(255, 110, 110, 255);
    t.m_OnError = c.m_Window;
    t.m_AnsiCyan = t.m_bLight ? plUiColor8(0, 90, 110, 255) : plUiColor8(0, 255, 255, 255);
    t.m_AnsiBlue = t.m_bLight ? plUiColor8(0, 0, 192, 255) : plUiColor8(140, 180, 255, 255);

    t.m_fFocusRingWidth = 3.0f;
    t.m_fFocusRingOffset = 2.0f;
    return t;
  }

  /// The built-in high contrast theme: white on black, or black on white.
  static plUiTheme MakeHighContrast(bool bLight)
  {
    plUiSystemColors c;
    if (bLight)
    {
      c.m_Window = plUiColor8(255, 255, 255, 255);
      c.m_WindowText = plUiColor8(0, 0, 0, 255);
      c.m_Highlight = plUiColor8(55, 0, 110, 255);
      c.m_HighlightText = plUiColor8(255, 255, 255, 255);
      c.m_GrayText = plUiColor8(96, 96, 96, 255);
      c.m_Hotlight = plUiColor8(0, 0, 159, 255);
      c.m_ButtonFace = plUiColor8(255, 255, 255, 255);
      c.m_ButtonText = plUiColor8(0, 0, 0, 255);
    }
    return MakeHighContrast(c);
  }

  /// The theme an app that follows the system uses: high contrast when the system asks for it (in the system's own
  /// colours when it has them), otherwise Make(bLight, accent); with reduced motion when the system asks for it.
  static plUiTheme MakeForSystem(bool bLight, plUiAccent accent, const plUiDisplaySettings& settings)
  {
    plUiTheme t;
    if (settings.m_bHighContrast)
      t = settings.m_bHasSystemColors ? MakeHighContrast(settings.m_Colors) : MakeHighContrast(bLight);
    else
      t = Make(bLight, accent);
    t.m_bReducedMotion = settings.m_bReducedMotion;
    return t;
  }

  /// Opposite-corner rounding motif echoing the slant of the Plasma mark.
  static plUiVec4 Slant(float fRadius) { return plUiVec4(2.0f, fRadius, 2.0f, fRadius); }

  static plUiColor8 Mix(const plUiColor8& a, const plUiColor8& b, float t)
  {
    t = plUiMath::Clamp(t, 0.0f, 1.0f);
    return plUiColor8(
      static_cast<std::uint8_t>(a.r + (b.r - a.r) * t + 0.5f),
      static_cast<std::uint8_t>(a.g + (b.g - a.g) * t + 0.5f),
      static_cast<std::uint8_t>(a.b + (b.b - a.b) * t + 0.5f),
      static_cast<std::uint8_t>(a.a + (b.a - a.a) * t + 0.5f));
  }

  static plUiColor8 Fade(const plUiColor8& c, float fAlpha)
  {
    return plUiColor8(c.r, c.g, c.b, static_cast<std::uint8_t>(plUiMath::Clamp(fAlpha, 0.0f, 1.0f) * c.a + 0.5f));
  }
};
