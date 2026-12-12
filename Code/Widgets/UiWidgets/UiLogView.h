// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiContext.h>

/// \brief Colour roles of log text. plUiLogPalette maps them to colours.
enum class plUiLogColor : std::uint8_t
{
  Default,
  Dim,     ///< bright black (SGR 90): the faintest text
  Error,
  Warning,
  Success,
  Accent,
  Cyan,
  Blue,
  Muted,   ///< faint intensity (SGR 2): secondary text, between Default and Dim
  Count
};

/// \brief A styled stretch of one log line. It starts at m_uiStart (a byte offset in the line) and ends where the next
/// run starts, or at the line end.
struct plUiLogRun
{
  std::uint32_t m_uiStart = 0;
  plUiLogColor m_Color = plUiLogColor::Default;
  bool m_bBold = false;
};

/// \brief A "file(line)" reference found in a log line, such as `C:\src\a.cpp(12,5): error C2065` or
/// `src/a.cpp:12:5: warning`. m_uiStart and m_uiEnd are byte offsets of the clickable part in the line.
struct plUiLogLink
{
  std::uint32_t m_uiStart = 0;
  std::uint32_t m_uiEnd = 0;
  plUiStringView m_sPath; ///< points into the line it was found in; from GetLineLink(), valid until the buffer changes
  std::uint32_t m_uiLine = 0;
  std::uint32_t m_uiColumn = 0; ///< 0 when the reference has no column

  bool IsValid() const { return m_uiEnd > m_uiStart; }
};

/// \brief Colours a whole line when it contains m_sPattern. Only text without an ANSI colour of its own takes it.
struct plUiLogRule
{
  plUiString m_sPattern;
  plUiLogColor m_Color = plUiLogColor::Default;
  bool m_bCaseSensitive = true;
};

/// \brief Append-only line storage for build output, with style runs and link detection done once per line.
///
/// Text arrives in chunks through AppendText(); a line is stored when its '\n' arrives (or on Flush()). ANSI SGR colour
/// and bold escapes become runs and are removed from the text, like every other escape sequence; tabs expand to
/// spaces and a '\r' inside a line starts the line over, as on a terminal. Lines the escapes left uncoloured take the
/// colour of the first rule they match.
///
/// Beyond the line limit the oldest lines are dropped. Lines are addressed by index (0 = oldest kept line) or by
/// absolute number (index + GetFirstLineNumber()), which stays the same for a line while it is kept.
class PLUI_WIDGETS_API plUiLogBuffer
{
public:
  plUiLogBuffer();

  /// The most lines kept; 0 keeps all. Defaults to 500000.
  void SetMaxLines(std::uint32_t uiMaxLines);
  std::uint32_t GetMaxLines() const { return m_uiMaxLines; }

  /// Rules applied to lines added from now on, first match wins.
  plUiArray<plUiLogRule>& GetRules() { return m_Rules; }

  /// Rules for MSVC, clang, gcc and MSBuild output: errors and warnings.
  void SetDefaultRules();

  /// Whether ANSI escapes are parsed into runs (default) or only stripped.
  void SetParseAnsi(bool bParse) { m_bParseAnsi = bParse; }

  /// Appends text; complete lines are stored and an unfinished last line waits for the rest.
  void AppendText(plUiStringView sText);

  /// Stores one line. '\n' inside sText is not treated specially, so pass a single line.
  void AddLine(plUiStringView sLine);

  /// Stores the unfinished last line, if any.
  void Flush();

  void Clear();

  std::uint32_t GetLineCount() const { return static_cast<std::uint32_t>(m_Lines.size()) - m_uiFirstLine; }

  /// The absolute number of line index 0, which is the number of lines dropped so far.
  std::uint64_t GetFirstLineNumber() const { return m_uiDropped; }

  /// The text and runs of a line. Both point into the buffer and stay valid until it changes (AppendText(), AddLine(),
  /// Flush(), Clear(), SetMaxLines()).
  plUiStringView GetLineText(std::uint32_t uiIndex) const;
  plUiSpan<const plUiLogRun> GetLineRuns(std::uint32_t uiIndex) const;

  /// The line's file reference; invalid when it has none. Its m_sPath points into the buffer and stays valid until it
  /// changes, like GetLineText().
  plUiLogLink GetLineLink(std::uint32_t uiIndex) const;

  /// The length in code points of the longest line added so far, for the horizontal scroll range.
  std::uint32_t GetMaxLineLength() const { return m_uiMaxLineLength; }

  /// Increments with every change.
  std::uint64_t GetVersion() const { return m_uiVersion; }

  /// Finds an MSVC `path(line[,col]): error|warning|note` or clang/gcc `path:line:col:` reference in sLine.
  static bool DetectLink(plUiStringView sLine, plUiLogLink& out_link);

private:
  struct Line
  {

    std::uint32_t m_uiTextStart;
    std::uint32_t m_uiTextLength;
    std::uint32_t m_uiFirstRun;
    std::uint32_t m_uiRunCount;
    std::uint32_t m_uiLinkStart;
    std::uint32_t m_uiLinkEnd;
    std::uint32_t m_uiLinkLine;
    std::uint32_t m_uiLinkColumn;
  };

  void DropOldLines();
  void ApplySgr(const std::uint32_t* pParams, std::uint32_t uiCount);
  void MarkStyle();

  plUiArray<char> m_Text;
  plUiArray<Line> m_Lines;
  plUiArray<plUiLogRun> m_Runs;
  std::uint32_t m_uiFirstLine = 0; ///< index in m_Lines of the oldest kept line; older entries are removed in batches
  std::uint64_t m_uiDropped = 0;
  std::uint32_t m_uiMaxLines = 500000;
  std::uint32_t m_uiMaxLineLength = 0;
  std::uint64_t m_uiVersion = 0;

  plUiString m_sPending;
  plUiArray<plUiLogRule> m_Rules;
  bool m_bParseAnsi = true;

  // ANSI state carries over from line to line, as on a terminal
  plUiLogColor m_AnsiColor = plUiLogColor::Default;
  bool m_bAnsiBold = false;

  // scratch for building a line
  plUiArray<char> m_ScratchText;
  plUiArray<plUiLogRun> m_ScratchRuns;
};

/// \brief A position in a plUiLogBuffer: an absolute line number and a byte offset in the line.
struct plUiLogPosition
{
  std::uint64_t m_uiLine = 0;
  std::uint32_t m_uiByte = 0;

  bool operator==(const plUiLogPosition&) const = default;
  bool operator<(const plUiLogPosition& other) const { return m_uiLine < other.m_uiLine || (m_uiLine == other.m_uiLine && m_uiByte < other.m_uiByte); }
};

/// \brief The app-owned state of a plUiLogView: scroll, follow-tail, selection and the find text.
struct PLUI_WIDGETS_API plUiLogViewState
{
  double m_fScrollY = 0.0; ///< px from the content top
  double m_fScrollX = 0.0;

  /// Keeps the view at the end while lines arrive. Scrolling up turns it off, scrolling back to the end turns it on.
  bool m_bFollowTail = true;

  plUiLogPosition m_SelAnchor;
  plUiLogPosition m_SelCaret;

  /// Every occurrence of this text in the visible lines is highlighted. Find() sets it.
  plUiString m_sFind;

  /// Whether Find() and the highlight match case.
  bool m_bFindCaseSensitive = false;

  bool HasSelection() const { return !(m_SelAnchor == m_SelCaret); }
  plUiLogPosition GetSelectionStart() const { return m_SelCaret < m_SelAnchor ? m_SelCaret : m_SelAnchor; }
  plUiLogPosition GetSelectionEnd() const { return m_SelCaret < m_SelAnchor ? m_SelAnchor : m_SelCaret; }
  void ClearSelection() { m_SelAnchor = m_SelCaret; }

  /// The height of the text area and of one line in the last Draw(); 0 before the first.
  float GetViewHeight() const { return m_fViewHeight; }
  float GetLineHeight() const { return m_fLineHeight; }

private:
  friend class plUiLogView;

  // filled by Draw() for Find() and the scrolling helpers
  float m_fViewHeight = 0.0f;
  float m_fLineHeight = 0.0f;

  // interaction between frames
  float m_fGrabV = 0.0f;
  float m_fGrabH = 0.0f;
  bool m_bDragSelecting = false;
  bool m_bPressOnLink = false;
  std::uint64_t m_uiPressLine = 0;

  // screen reader announcements: lines before this absolute number were announced (all ones: none seen yet)
  std::uint64_t m_uiAnnouncedEnd = 0xFFFFFFFFFFFFFFFFull;
  float m_fAnnounceTime = -1000.0f;
};

/// \brief Colours of the log colour roles.
struct PLUI_WIDGETS_API plUiLogPalette
{
  plUiColor8 m_Colors[(int)plUiLogColor::Count];

  /// Every role comes from the theme: Default, Muted and Dim from its three text colours, Accent from its accent ink,
  /// and Error, Warning, Success, Cyan and Blue from its status and ANSI colours.
  static plUiLogPalette FromTheme(const plUiTheme& theme);
};

/// \brief Options of plUiLogView::Draw().
struct plUiLogViewOptions
{
  plUiFontSlot m_Font = plUiFontSlot::Mono;
  float m_fFontSize = 0.0f;     ///< 0 uses the theme's m_fFontSize
  float m_fPadding = 8.0f;
  float m_fPaddingTop = -1.0f;  ///< space above the first line; negative uses m_fPadding
  float m_fLineHeight = 0.0f;   ///< 0 uses the font's line height
  const plUiLogPalette* m_pPalette = nullptr; ///< nullptr: plUiLogPalette::FromTheme()
  bool m_bFrame = true;
  bool m_bLineNumbers = false;  ///< a gutter with absolute line numbers (1-based) on the left
  float m_fGutterWidth = 44.0f; ///< width of the line number gutter
  bool m_bShowJumpButton = true; ///< a "Jump to end" button while the view does not follow the tail

  /// Lines that start in the error or warning colour get a faint tint of it and a 2 px bar on the left edge.
  bool m_bTintProblemLines = true;

  /// File references get a dotted underline at rest; it turns solid on hover.
  bool m_bUnderlineLinks = true;

  /// Screen readers hear lines as they arrive, politely and at most once a second: a few lines are read out, more are
  /// summed up as "N new lines" with the last one.
  bool m_bAnnounceNewLines = true;

  /// Called when a file reference is clicked, inside Draw() and before it returns. sPath points into the buffer: copy it
  /// to keep it. The view does not keep the function, so its captures need to live only until Draw() returns.
  plUiFunction<void(plUiStringView sPath, std::uint32_t uiLine, std::uint32_t uiColumn)> m_OnLink;
};

/// \brief A virtualised, append-only text view for build output.
///
/// Only the visible lines are measured and drawn, so a buffer of 200k lines costs about as much as a full screen. The
/// view follows the tail while it is at the end. Click and drag select across lines (Shift+click extends, double-click
/// selects a word, triple-click a line); Ctrl+A selects all and Ctrl+C copies plain text. File references underline on
/// hover and call m_OnLink when clicked. The arrows, Page Up/Down and Ctrl+Home/End scroll while it has the focus.
class PLUI_WIDGETS_API plUiLogView
{
public:
  static void Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, const plUiLogBuffer& buffer, plUiLogViewState& ref_state, const plUiLogViewOptions& options = {});

  /// Selects the next (bForward) or previous occurrence of sText after or before the selection, wrapping around, and
  /// scrolls to it. Matches case as ref_state.m_bFindCaseSensitive says. Sets the state's find text so all occurrences
  /// are highlighted. Returns whether one was found.
  static bool Find(const plUiLogBuffer& buffer, plUiLogViewState& ref_state, plUiStringView sText, bool bForward = true);

  static void SelectAll(const plUiLogBuffer& buffer, plUiLogViewState& ref_state);

  /// The selected text, lines joined with '\n'.
  static void GetSelectedText(const plUiLogBuffer& buffer, const plUiLogViewState& state, plUiString& out_sText);

  /// Scrolls so the line with absolute number uiLine is in the middle of the view and stops following the tail.
  static void ScrollToLine(const plUiLogBuffer& buffer, plUiLogViewState& ref_state, std::uint64_t uiLine);

  /// Jumps to the end and follows the tail again.
  static void ScrollToEnd(plUiLogViewState& ref_state) { ref_state.m_bFollowTail = true; }
};
