// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/Implementation/UiWidgetsShared.h>
#include <UiWidgets/UiLogView.h>
#include <UiBase/UiHash.h>

using namespace plUiWidgetsShared;

namespace
{
  constexpr std::uint32_t kTabWidth = 4;

  bool IsAsciiDigit(char c) { return c >= '0' && c <= '9'; }

  bool ReadNumber(const char*& ref_p, const char* pEnd, std::uint32_t& out_uiValue)
  {
    const char* pBegin = ref_p;
    std::uint32_t uiValue = 0;
    while (ref_p < pEnd && IsAsciiDigit(*ref_p) && ref_p - pBegin < 9)
    {
      uiValue = uiValue * 10 + static_cast<std::uint32_t>(*ref_p - '0');
      ++ref_p;
    }
    out_uiValue = uiValue;
    return ref_p > pBegin;
  }

  /// Whether a compiler message kind follows p (after spaces).
  bool StartsWithMessageKind(const char* p, const char* pEnd)
  {
    while (p < pEnd && *p == ' ')
      ++p;

    const plUiStringView sRest(p, pEnd);
    return sRest.starts_with("error") || sRest.starts_with("warning") || sRest.starts_with("fatal error") || sRest.starts_with("note");
  }

  /// A path has a separator or an extension; this keeps times like "12:30:05:" from being taken for references.
  bool LooksLikePath(plUiStringView sPath)
  {
    for (const char* p = sPath.data(); p < sPath.data() + sPath.size(); ++p)
    {
      if (*p == '/' || *p == '\\' || *p == '.')
        return true;
    }
    return false;
  }

  plUiStringView TrimRight(const char* pBegin, const char* pEnd)
  {
    while (pEnd > pBegin && (pEnd[-1] == ' ' || pEnd[-1] == '\t'))
      --pEnd;
    return plUiStringView(pBegin, pEnd);
  }

  std::uint32_t CountCodepoints(const char* pBegin, const char* pEnd)
  {
    std::uint32_t uiCount = 0;
    for (const char* p = pBegin; p < pEnd; ++p)
    {
      if (plUiUtf8::IsStartByte(*p))
        ++uiCount;
    }
    return uiCount;
  }

  /// Finds sFind in sText from pFrom on. Returns nullptr when there is none.
  const char* FindIn(plUiStringView sText, plUiStringView sFind, const char* pFrom, bool bCaseSensitive)
  {
    if (pFrom > sText.data() + sText.size() || sFind.empty())
      return nullptr;

    const plUiStringView sRest(pFrom, sText.data() + sText.size());
    const std::size_t uiAt = bCaseSensitive ? sRest.find(sFind) : plUiString8::FindNoCase(sRest, sFind);
    return uiAt == plUiStringView::npos ? nullptr : sRest.data() + uiAt;
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plUiLogBuffer

plUiLogBuffer::plUiLogBuffer()
{
  SetDefaultRules();
}

void plUiLogBuffer::SetMaxLines(std::uint32_t uiMaxLines)
{
  m_uiMaxLines = uiMaxLines;
  DropOldLines();
}

void plUiLogBuffer::SetDefaultRules()
{
  m_Rules.clear();

  const char* szErrors[] = {"error:", ": error", "error C", "error LNK", "fatal error", "Error:", "ERROR", "FAILED"};
  const char* szWarnings[] = {"warning:", ": warning", "warning C", "warning LNK", "Warning:", "WARNING"};

  for (const char* sz : szErrors)
  {
    plUiLogRule& rule = m_Rules.emplace_back();
    rule.m_sPattern = sz;
    rule.m_Color = plUiLogColor::Error;
  }

  for (const char* sz : szWarnings)
  {
    plUiLogRule& rule = m_Rules.emplace_back();
    rule.m_sPattern = sz;
    rule.m_Color = plUiLogColor::Warning;
  }
}

void plUiLogBuffer::Clear()
{
  m_uiDropped += GetLineCount();
  m_Text.clear();
  m_Lines.clear();
  m_Runs.clear();
  m_uiFirstLine = 0;
  m_uiMaxLineLength = 0;
  m_sPending.clear();
  m_AnsiColor = plUiLogColor::Default;
  m_bAnsiBold = false;
  ++m_uiVersion;
}

void plUiLogBuffer::AppendText(plUiStringView sText)
{
  const char* p = sText.data();
  const char* pEnd = sText.data() + sText.size();

  while (p < pEnd)
  {
    const char* pNewline = p;
    while (pNewline < pEnd && *pNewline != '\n')
      ++pNewline;

    if (pNewline == pEnd)
    {
      m_sPending.append(plUiStringView(p, pEnd));
      return;
    }

    if (m_sPending.empty())
    {
      AddLine(plUiStringView(p, pNewline));
    }
    else
    {
      m_sPending.append(plUiStringView(p, pNewline));
      AddLine(m_sPending);
      m_sPending.clear();
    }

    p = pNewline + 1;
  }
}

void plUiLogBuffer::Flush()
{
  if (m_sPending.empty())
    return;

  plUiString sLine(m_sPending);
  m_sPending.clear();
  AddLine(sLine);
}

void plUiLogBuffer::MarkStyle()
{
  const std::uint32_t uiAt = m_ScratchText.size();

  if (!m_ScratchRuns.empty())
  {
    plUiLogRun& last = m_ScratchRuns.back();
    if (last.m_Color == m_AnsiColor && last.m_bBold == m_bAnsiBold)
      return;

    // a style change before any text of the last run replaces it
    if (last.m_uiStart == uiAt)
    {
      m_ScratchRuns.pop_back();
      if (!m_ScratchRuns.empty() && m_ScratchRuns.back().m_Color == m_AnsiColor && m_ScratchRuns.back().m_bBold == m_bAnsiBold)
        return;
    }
  }

  m_ScratchRuns.push_back({uiAt, m_AnsiColor, m_bAnsiBold});
}

void plUiLogBuffer::ApplySgr(const std::uint32_t* pParams, std::uint32_t uiCount)
{
  if (uiCount == 0)
  {
    m_AnsiColor = plUiLogColor::Default;
    m_bAnsiBold = false;
    return;
  }

  for (std::uint32_t i = 0; i < uiCount; ++i)
  {
    const std::uint32_t p = pParams[i];
    switch (p)
    {
      case 0:
        m_AnsiColor = plUiLogColor::Default;
        m_bAnsiBold = false;
        break;
      case 1:
        m_bAnsiBold = true;
        break;
      case 2:
        m_AnsiColor = plUiLogColor::Muted;
        break;
      case 30:
      case 90:
        m_AnsiColor = plUiLogColor::Dim;
        break;
      case 22:
        m_bAnsiBold = false;
        if (m_AnsiColor == plUiLogColor::Dim || m_AnsiColor == plUiLogColor::Muted)
          m_AnsiColor = plUiLogColor::Default;
        break;
      case 31:
      case 91:
        m_AnsiColor = plUiLogColor::Error;
        break;
      case 32:
      case 92:
        m_AnsiColor = plUiLogColor::Success;
        break;
      case 33:
      case 93:
        m_AnsiColor = plUiLogColor::Warning;
        break;
      case 34:
      case 94:
        m_AnsiColor = plUiLogColor::Blue;
        break;
      case 36:
      case 96:
        m_AnsiColor = plUiLogColor::Cyan;
        break;
      case 35:
      case 95:
        m_AnsiColor = plUiLogColor::Accent;
        break;
      case 37:
      case 39:
      case 97:
        m_AnsiColor = plUiLogColor::Default;
        break;
      case 38:
      case 48:
        // 256-colour and true-colour forms carry extra parameters, which are skipped
        if (i + 1 < uiCount && pParams[i + 1] == 5)
          i += 2;
        else if (i + 1 < uiCount && pParams[i + 1] == 2)
          i += 4;
        if (p == 38)
          m_AnsiColor = plUiLogColor::Accent;
        break;
      default:
        break;
    }
  }
}

void plUiLogBuffer::AddLine(plUiStringView sLine)
{
  m_ScratchText.clear();
  m_ScratchRuns.clear();

  const char* p = sLine.data();
  const char* pEnd = sLine.data() + sLine.size();
  std::uint32_t uiColumn = 0;

  auto appendPlain = [&](const char* pBegin, const char* pStop)
  {
    if (pStop <= pBegin)
      return;
    MarkStyle();
    plUiAppend(m_ScratchText, plUiSpan<const char>(pBegin, static_cast<std::uint32_t>(pStop - pBegin)));
    uiColumn += CountCodepoints(pBegin, pStop);
  };

  const char* pPlain = p;
  while (p < pEnd)
  {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c >= 32 || c >= 0x80)
    {
      ++p;
      continue;
    }

    appendPlain(pPlain, p);

    if (c == 0x1B)
    {
      ++p;
      if (p < pEnd && *p == '[')
      {
        // CSI: parameters, then a final byte from 0x40 to 0x7E
        ++p;
        std::uint32_t params[16];
        std::uint32_t uiParams = 0;
        std::uint32_t uiValue = 0;
        bool bHasValue = false;
        while (p < pEnd && !(*p >= 0x40 && *p <= 0x7E))
        {
          if (IsAsciiDigit(*p))
          {
            uiValue = uiValue * 10 + static_cast<std::uint32_t>(*p - '0');
            bHasValue = true;
          }
          else if (*p == ';')
          {
            if (uiParams < 16)
              params[uiParams++] = uiValue;
            uiValue = 0;
            bHasValue = false;
          }
          ++p;
        }

        if (p < pEnd)
        {
          if (bHasValue && uiParams < 16)
            params[uiParams++] = uiValue;

          if (*p == 'm' && m_bParseAnsi)
            ApplySgr(params, uiParams);
          ++p;
        }
      }
      else if (p < pEnd && *p == ']')
      {
        // OSC: up to BEL or ESC backslash
        while (p < pEnd && *p != 0x07 && !(*p == 0x1B && p + 1 < pEnd && p[1] == '\\'))
          ++p;
        if (p < pEnd)
          p += (*p == 0x07) ? 1 : 2;
      }
      else if (p < pEnd)
      {
        ++p;
      }
    }
    else if (c == '\t')
    {
      MarkStyle();
      const std::uint32_t uiSpaces = kTabWidth - (uiColumn % kTabWidth);
      for (std::uint32_t i = 0; i < uiSpaces; ++i)
        m_ScratchText.push_back(' ');
      uiColumn += uiSpaces;
      ++p;
    }
    else if (c == '\r')
    {
      // a carriage return inside a line starts it over, as progress output expects; one at the end is ignored
      ++p;
      if (p < pEnd)
      {
        m_ScratchText.clear();
        m_ScratchRuns.clear();
        uiColumn = 0;
      }
    }
    else
    {
      ++p;
    }

    pPlain = p;
  }
  appendPlain(pPlain, pEnd);

  const plUiStringView sText(m_ScratchText.data(), m_ScratchText.size());

  // rules colour the text the escapes left at the default colour
  for (const plUiLogRule& rule : m_Rules)
  {
    if (rule.m_sPattern.empty())
      continue;

    const bool bMatch = rule.m_bCaseSensitive ? sText.find(rule.m_sPattern) != plUiStringView::npos : plUiString8::FindNoCase(sText, rule.m_sPattern) != plUiStringView::npos;
    if (!bMatch)
      continue;

    for (plUiLogRun& run : m_ScratchRuns)
    {
      if (run.m_Color == plUiLogColor::Default)
        run.m_Color = rule.m_Color;
    }
    break;
  }

  Line& line = m_Lines.emplace_back();
  line.m_uiTextStart = m_Text.size();
  line.m_uiTextLength = m_ScratchText.size();
  line.m_uiFirstRun = m_Runs.size();
  line.m_uiRunCount = m_ScratchRuns.size();
  line.m_uiLinkStart = 0;
  line.m_uiLinkEnd = 0;
  line.m_uiLinkLine = 0;
  line.m_uiLinkColumn = 0;

  plUiLogLink link;
  if (DetectLink(sText, link))
  {
    line.m_uiLinkStart = link.m_uiStart;
    line.m_uiLinkEnd = link.m_uiEnd;
    line.m_uiLinkLine = link.m_uiLine;
    line.m_uiLinkColumn = link.m_uiColumn;
  }

  plUiAppend(m_Text, m_ScratchText);
  plUiAppend(m_Runs, m_ScratchRuns);
  m_uiMaxLineLength = plUiMath::Max(m_uiMaxLineLength, uiColumn);
  ++m_uiVersion;

  DropOldLines();
}

void plUiLogBuffer::DropOldLines()
{
  if (m_uiMaxLines == 0 || GetLineCount() <= m_uiMaxLines)
    return;

  const std::uint32_t uiDrop = GetLineCount() - m_uiMaxLines;
  m_uiFirstLine += uiDrop;
  m_uiDropped += uiDrop;
  ++m_uiVersion;

  // dropped lines are removed from the arrays in batches, so each line is moved only a few times on average
  if (m_uiFirstLine < 1024 || m_uiFirstLine < GetLineCount() / 2)
    return;

  const std::uint32_t uiTextShift = m_Lines[m_uiFirstLine].m_uiTextStart;
  const std::uint32_t uiRunShift = m_Lines[m_uiFirstLine].m_uiFirstRun;

  m_Text.erase(m_Text.begin(), m_Text.begin() + uiTextShift);
  m_Runs.erase(m_Runs.begin(), m_Runs.begin() + uiRunShift);
  m_Lines.erase(m_Lines.begin(), m_Lines.begin() + m_uiFirstLine);
  m_uiFirstLine = 0;

  for (Line& line : m_Lines)
  {
    line.m_uiTextStart -= uiTextShift;
    line.m_uiFirstRun -= uiRunShift;
  }
}

plUiStringView plUiLogBuffer::GetLineText(std::uint32_t uiIndex) const
{
  if (uiIndex >= GetLineCount())
    return {};

  const Line& line = m_Lines[m_uiFirstLine + uiIndex];
  if (line.m_uiTextLength == 0)
    return {};

  return plUiStringView(m_Text.data() + line.m_uiTextStart, line.m_uiTextLength);
}

plUiSpan<const plUiLogRun> plUiLogBuffer::GetLineRuns(std::uint32_t uiIndex) const
{
  if (uiIndex >= GetLineCount())
    return {};

  const Line& line = m_Lines[m_uiFirstLine + uiIndex];
  if (line.m_uiRunCount == 0)
    return {};

  return plUiSpan<const plUiLogRun>(m_Runs.data() + line.m_uiFirstRun, line.m_uiRunCount);
}

plUiLogLink plUiLogBuffer::GetLineLink(std::uint32_t uiIndex) const
{
  plUiLogLink link;
  if (uiIndex >= GetLineCount())
    return link;

  // the stored span says whether there is a link; the path view is found again in the kept text
  const Line& line = m_Lines[m_uiFirstLine + uiIndex];
  if (line.m_uiLinkEnd > line.m_uiLinkStart)
    DetectLink(GetLineText(uiIndex), link);

  return link;
}

bool plUiLogBuffer::DetectLink(plUiStringView sLine, plUiLogLink& out_link)
{
  const char* pLine = sLine.data();
  const char* pEnd = sLine.data() + sLine.size();
  const char* p = pLine;

  while (p < pEnd && (*p == ' ' || *p == '\t'))
    ++p;

  // MSBuild prefixes lines of parallel builds with "12>"
  const char* q = p;
  while (q < pEnd && IsAsciiDigit(*q))
    ++q;
  if (q > p && q < pEnd && *q == '>')
    p = q + 1;

  while (p < pEnd && *p == ' ')
    ++p;

  const char* pPathStart = p;

  // MSVC: path(line[,col]): kind
  for (const char* c = pPathStart + 1; c < pEnd; ++c)
  {
    if (*c != '(')
      continue;

    const char* n = c + 1;
    std::uint32_t uiLine = 0;
    std::uint32_t uiColumn = 0;
    if (!ReadNumber(n, pEnd, uiLine))
      continue;
    if (n < pEnd && *n == ',' && !ReadNumber(++n, pEnd, uiColumn))
      continue;
    if (n >= pEnd || *n != ')')
      continue;

    const char* pClose = n;
    ++n;
    if (n >= pEnd || *n != ':' || !StartsWithMessageKind(n + 1, pEnd))
      continue;

    const plUiStringView sPath = TrimRight(pPathStart, c);
    if (sPath.empty() || !LooksLikePath(sPath))
      continue;

    out_link.m_uiStart = static_cast<std::uint32_t>(pPathStart - pLine);
    out_link.m_uiEnd = static_cast<std::uint32_t>(pClose + 1 - pLine);
    out_link.m_sPath = sPath;
    out_link.m_uiLine = uiLine;
    out_link.m_uiColumn = uiColumn;
    return true;
  }

  // clang and gcc: path:line:col: or path:line: kind
  for (const char* c = pPathStart + 1; c < pEnd; ++c)
  {
    if (*c != ':')
      continue;

    const char* n = c + 1;
    std::uint32_t uiLine = 0;
    std::uint32_t uiColumn = 0;
    if (!ReadNumber(n, pEnd, uiLine) || n >= pEnd || *n != ':')
      continue;

    const char* pAfterLine = n;
    const char* pLinkEnd = pAfterLine;
    ++n;
    if (ReadNumber(n, pEnd, uiColumn) && n < pEnd && *n == ':')
    {
      pLinkEnd = n;
    }
    else
    {
      uiColumn = 0;
      if (!StartsWithMessageKind(pAfterLine + 1, pEnd))
        continue;
    }

    // "In file included from a.h:3:" and similar prose: the path starts after the last space before it
    const char* pStart = pPathStart;
    const plUiStringView sBefore(pPathStart, c);
    if (sBefore.find(": ") != plUiStringView::npos)
    {
      const std::size_t uiSpace = sBefore.rfind(' ');
      if (uiSpace != plUiStringView::npos)
        pStart = sBefore.data() + uiSpace + 1;
    }

    const plUiStringView sPath(pStart, c);
    if (sPath.empty() || !LooksLikePath(sPath))
      continue;

    out_link.m_uiStart = static_cast<std::uint32_t>(pStart - pLine);
    out_link.m_uiEnd = static_cast<std::uint32_t>(pLinkEnd - pLine);
    out_link.m_sPath = sPath;
    out_link.m_uiLine = uiLine;
    out_link.m_uiColumn = uiColumn;
    return true;
  }

  return false;
}

//////////////////////////////////////////////////////////////////////////
// plUiLogPalette

plUiLogPalette plUiLogPalette::FromTheme(const plUiTheme& theme)
{
  plUiLogPalette p;
  p.m_Colors[(int)plUiLogColor::Default] = theme.m_Text;
  p.m_Colors[(int)plUiLogColor::Dim] = theme.m_TextFaint;
  p.m_Colors[(int)plUiLogColor::Accent] = theme.m_AccentInk;
  p.m_Colors[(int)plUiLogColor::Error] = theme.m_Error;
  p.m_Colors[(int)plUiLogColor::Warning] = theme.m_Warning;
  p.m_Colors[(int)plUiLogColor::Success] = theme.m_Success;
  p.m_Colors[(int)plUiLogColor::Cyan] = theme.m_AnsiCyan;
  p.m_Colors[(int)plUiLogColor::Blue] = theme.m_AnsiBlue;
  p.m_Colors[(int)plUiLogColor::Muted] = theme.m_TextDim;
  return p;
}

//////////////////////////////////////////////////////////////////////////
// plUiLogView

namespace
{
  /// Clamps an absolute position into the buffer's kept lines and returns the line index.
  std::uint32_t ToIndex(const plUiLogBuffer& buffer, const plUiLogPosition& pos, std::uint32_t& out_uiByte)
  {
    const std::uint64_t uiFirst = buffer.GetFirstLineNumber();
    const std::uint32_t uiCount = buffer.GetLineCount();
    if (uiCount == 0)
    {
      out_uiByte = 0;
      return 0;
    }

    if (pos.m_uiLine < uiFirst)
    {
      out_uiByte = 0;
      return 0;
    }

    const std::uint64_t uiIndex = pos.m_uiLine - uiFirst;
    if (uiIndex >= uiCount)
    {
      out_uiByte = buffer.GetLineText(uiCount - 1).size();
      return uiCount - 1;
    }

    out_uiByte = plUiMath::Min(pos.m_uiByte, static_cast<std::uint32_t>(buffer.GetLineText(static_cast<std::uint32_t>(uiIndex)).size()));
    return static_cast<std::uint32_t>(uiIndex);
  }

  plUiLogPosition MakePosition(const plUiLogBuffer& buffer, std::uint32_t uiIndex, std::uint32_t uiByte)
  {
    plUiLogPosition pos;
    pos.m_uiLine = buffer.GetFirstLineNumber() + uiIndex;
    pos.m_uiByte = uiByte;
    return pos;
  }
} // namespace

namespace
{
  /// Adds the log's node, its visible lines and the jump button to the accessibility tree, and announces new lines.
  void AccessLog(plUiContext& ref_ui, plUiId id, const plUiRect& rect, const plUiLogBuffer& buffer, const plUiLogViewState& state,
    const plUiLogViewOptions& options, std::int64_t iFirst, std::int64_t iLast, float fTextY, float fLineH, const plUiRect* pJumpRect,
    std::uint64_t& ref_uiAnnouncedEnd, float& ref_fAnnounceTime);
} // namespace

void plUiLogView::Draw(plUiContext& ref_ui, plUiId id, const plUiRect& rect, const plUiLogBuffer& buffer, plUiLogViewState& ref_state, const plUiLogViewOptions& options)
{
  plUiLogViewState& s = ref_state;
  const plUiInputState& in = ref_ui.GetInput();
  const plUiTheme& theme = ref_ui.GetTheme();
  const plUiLogPalette palette = options.m_pPalette != nullptr ? *options.m_pPalette : plUiLogPalette::FromTheme(theme);
  const float fFontSize = options.m_fFontSize > 0.0f ? options.m_fFontSize : theme.m_fFontSize;
  const TextFont font = GetTextFont(ref_ui, options.m_Font, fFontSize);
  const plUiTextLayoutOptions layout = font.Options();

  const float fFontLineH = plUiMath::Max(GetLineHeight(font), 1.0f);
  const float fLineH = options.m_fLineHeight > 0.0f ? options.m_fLineHeight : fFontLineH;
  const float fTextOffsetY = plUiMath::Round((fLineH - fFontLineH) * 0.5f);
  const float fCharW = plUiMath::Max(Measure(font, "M"), 1.0f);
  const float fPad = options.m_fPadding;
  const float fPadTop = options.m_fPaddingTop >= 0.0f ? options.m_fPaddingTop : fPad;
  const float fGutterW = options.m_bLineNumbers ? options.m_fGutterWidth : 0.0f;
  const std::uint32_t uiCount = buffer.GetLineCount();

  ref_ui.FocusTabStop(id);

  // --- extents and scrollbars ---
  const double fContentH = uiCount * static_cast<double>(fLineH) + fPadTop + fPad;
  const double fContentW = buffer.GetMaxLineLength() * static_cast<double>(fCharW) + fGutterW + fPad * 2.0 + fCharW;
  bool bVBar = fContentH > rect.height;
  const bool bHBar = fContentW > rect.width - (bVBar ? kScrollbarSize : 0.0f);
  if (bHBar && !bVBar)
    bVBar = fContentH > rect.height - kScrollbarSize;

  const plUiRect view(rect.x, rect.y, rect.width - (bVBar ? kScrollbarSize : 0.0f), rect.height - (bHBar ? kScrollbarSize : 0.0f));
  s.m_fViewHeight = view.height;
  s.m_fLineHeight = fLineH;

  const double fMaxY = plUiMath::Max(0.0, fContentH - view.height);
  const double fMaxX = plUiMath::Max(0.0, fContentW - view.width);

  if (s.m_bFollowTail)
    s.m_fScrollY = fMaxY;

  // --- "jump to end" goes first, so its clicks do not reach the text below it ---
  const bool bShowJump = options.m_bShowJumpButton && !s.m_bFollowTail && fMaxY > 0.0;
  const plUiRect jumpRect(view.x + view.width - 112.0f, view.y + view.height - 34.0f, 100.0f, 24.0f);
  bool bJumpHovered = false;
  if (bShowJump && ref_ui.ButtonBehavior(id ^ 0x1f3d5b79u, jumpRect, &bJumpHovered))
  {
    s.m_bFollowTail = true;
    s.m_fScrollY = fMaxY;
  }

  // --- wheel ---
  const bool bOver = plUiContext::Hit(rect, in.m_vMousePos) && (ref_ui.IsHot(rect) || ref_ui.GetActiveId() == id);
  if (bOver && !in.m_vWheel.IsZero())
  {
    float fWheelY = in.m_vWheel.y;
    float fWheelX = in.m_vWheel.x;
    if (in.m_Modifiers.m_bShift && fWheelX == 0.0f)
    {
      fWheelX = -fWheelY;
      fWheelY = 0.0f;
    }

    // the wheel is in logical px
    s.m_fScrollY -= fWheelY;
    s.m_fScrollX += fWheelX;
  }

  // --- keyboard ---
  if (ref_ui.HasFocus(id))
  {
    for (const plUiKeyEvent& e : in.m_KeyEvents)
    {
      const bool bCtrl = e.m_Modifiers.m_bCtrl;
      switch (e.m_Key)
      {
        case plUiKey::Up:
          s.m_fScrollY -= fLineH;
          break;
        case plUiKey::Down:
          s.m_fScrollY += fLineH;
          break;
        case plUiKey::PageUp:
          s.m_fScrollY -= plUiMath::Max(view.height - fLineH, fLineH);
          break;
        case plUiKey::PageDown:
          s.m_fScrollY += plUiMath::Max(view.height - fLineH, fLineH);
          break;
        case plUiKey::Home:
          s.m_fScrollY = 0.0;
          if (!bCtrl)
            s.m_fScrollX = 0.0;
          break;
        case plUiKey::End:
          s.m_fScrollY = fMaxY;
          break;
        case plUiKey::Left:
          s.m_fScrollX -= fCharW * 4.0f;
          break;
        case plUiKey::Right:
          s.m_fScrollX += fCharW * 4.0f;
          break;
        case plUiKey::A:
          if (bCtrl)
            SelectAll(buffer, s);
          break;
        case plUiKey::C:
          if (bCtrl && s.HasSelection())
          {
            plUiString sText;
            GetSelectedText(buffer, s, sText);
            ref_ui.GetPlatformServices().SetClipboardText(sText);
          }
          break;
        default:
          break;
      }
    }
  }

  // --- scrollbars, drawn over the frame's fill ---
  if (options.m_bFrame)
    ref_ui.GetBuilder().AddRect(rect, theme.m_Field, plUiTheme::Slant(8.0f));

  if (bVBar)
    Scrollbar(ref_ui, id ^ 0x68e31da4u, plUiRect(rect.x + rect.width - kScrollbarSize, rect.y, kScrollbarSize, view.height), true, fContentH, view.height, s.m_fScrollY, s.m_fGrabV);
  if (bHBar)
    Scrollbar(ref_ui, id ^ 0x1b56c4e9u, plUiRect(rect.x, rect.y + rect.height - kScrollbarSize, view.width, kScrollbarSize), false, fContentW, view.width, s.m_fScrollX, s.m_fGrabH);

  // --- mouse in the text ---
  const float fTextX = view.x + fGutterW + fPad;
  const float fTextY = view.y + fPadTop;

  auto positionAt = [&](const plUiVec2& vPos, std::uint32_t& out_uiIndex, std::uint32_t& out_uiByte)
  {
    const double fY = vPos.y - fTextY + s.m_fScrollY;
    const std::int64_t iLine = static_cast<std::int64_t>(plUiMath::Floor(fY / fLineH));
    out_uiIndex = static_cast<std::uint32_t>(plUiMath::Clamp<std::int64_t>(iLine, 0, plUiMath::Max<std::int64_t>(static_cast<std::int64_t>(uiCount) - 1, 0)));
    const float fX = static_cast<float>(vPos.x - fTextX + s.m_fScrollX);
    out_uiByte = uiCount > 0 ? plUiTextLayout::GetByteOffsetAtX(font.m_pFont, buffer.GetLineText(out_uiIndex), fX, layout) : 0;
  };

  // the link under the mouse, if any
  std::int64_t iHoveredLink = -1;
  auto linkUnderMouse = [&]() -> std::int64_t
  {
    if (uiCount == 0 || !plUiContext::Hit(view, in.m_vMousePos))
      return -1;

    const double fY = in.m_vMousePos.y - fTextY + s.m_fScrollY;
    if (fY < 0.0 || fY >= uiCount * static_cast<double>(fLineH))
      return -1;

    const std::uint32_t uiIndex = static_cast<std::uint32_t>(fY / fLineH);
    const plUiLogLink link = buffer.GetLineLink(uiIndex);
    if (!link.IsValid())
      return -1;

    const plUiStringView sLine = buffer.GetLineText(uiIndex);
    const float fX = static_cast<float>(in.m_vMousePos.x - fTextX + s.m_fScrollX);
    const float x0 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, link.m_uiStart, layout);
    const float x1 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, link.m_uiEnd, layout);
    return (fX >= x0 && fX < x1) ? static_cast<std::int64_t>(uiIndex) : -1;
  };

  bool bHovered = false;
  bool bHeld = false;
  const bool bClicked = ref_ui.ButtonBehavior(id, view, &bHovered, &bHeld);

  if (bHovered && !bHeld)
    iHoveredLink = linkUnderMouse();

  if (iHoveredLink >= 0)
    ref_ui.SetCursor(plUiCursor::Hand);
  else if (bHovered || bHeld)
    ref_ui.SetCursor(plUiCursor::IBeam);

  if (bHeld && in.WasButtonPressed(plUiMouseButton::Left))
  {
    ref_ui.SetFocus(id);

    std::uint32_t uiIndex = 0;
    std::uint32_t uiByte = 0;
    positionAt(in.m_vMousePos, uiIndex, uiByte);
    const plUiLogPosition pos = MakePosition(buffer, uiIndex, uiByte);

    s.m_bDragSelecting = false;
    s.m_bPressOnLink = false;

    if (in.m_uiClickCount >= 3)
    {
      s.m_SelAnchor = MakePosition(buffer, uiIndex, 0);
      s.m_SelCaret = MakePosition(buffer, uiIndex, buffer.GetLineText(uiIndex).size());
    }
    else if (in.m_uiClickCount == 2)
    {
      std::uint32_t uiStart = 0;
      std::uint32_t uiEnd = 0;
      WordAt(buffer.GetLineText(uiIndex), uiByte, uiStart, uiEnd);
      s.m_SelAnchor = MakePosition(buffer, uiIndex, uiStart);
      s.m_SelCaret = MakePosition(buffer, uiIndex, uiEnd);
    }
    else if (in.m_Modifiers.m_bShift)
    {
      s.m_SelCaret = pos;
      s.m_bDragSelecting = true;
    }
    else
    {
      s.m_SelAnchor = pos;
      s.m_SelCaret = pos;
      s.m_bDragSelecting = true;

      const std::int64_t iLink = linkUnderMouse();
      s.m_bPressOnLink = iLink >= 0;
      s.m_uiPressLine = buffer.GetFirstLineNumber() + static_cast<std::uint64_t>(plUiMath::Max<std::int64_t>(iLink, 0));
    }
  }
  else if (bHeld && s.m_bDragSelecting)
  {
    // dragging beyond the top or bottom edge scrolls
    if (in.m_vMousePos.y < view.y)
      s.m_fScrollY -= plUiMath::Min(view.y - in.m_vMousePos.y, fLineH * 4.0f);
    else if (in.m_vMousePos.y > view.y + view.height)
      s.m_fScrollY += plUiMath::Min(in.m_vMousePos.y - view.y - view.height, fLineH * 4.0f);

    std::uint32_t uiIndex = 0;
    std::uint32_t uiByte = 0;
    positionAt(in.m_vMousePos, uiIndex, uiByte);
    s.m_SelCaret = MakePosition(buffer, uiIndex, uiByte);
  }

  if (bClicked && s.m_bPressOnLink && !s.HasSelection() && options.m_OnLink != nullptr)
  {
    const std::int64_t iLink = linkUnderMouse();
    if (iLink >= 0 && buffer.GetFirstLineNumber() + static_cast<std::uint64_t>(iLink) == s.m_uiPressLine)
    {
      const plUiLogLink link = buffer.GetLineLink(static_cast<std::uint32_t>(iLink));
      options.m_OnLink(link.m_sPath, link.m_uiLine, link.m_uiColumn);
    }
  }

  if (!bHeld)
  {
    s.m_bDragSelecting = false;
    s.m_bPressOnLink = false;
  }

  if (in.WasButtonPressed(plUiMouseButton::Left) && !plUiContext::Hit(rect, in.m_vMousePos) && ref_ui.HasFocus(id))
    ref_ui.ClearFocus();

  // --- settle the scroll position; being at the end means following the tail ---
  s.m_fScrollY = plUiMath::Clamp(s.m_fScrollY, 0.0, fMaxY);
  s.m_fScrollX = plUiMath::Clamp(s.m_fScrollX, 0.0, fMaxX);
  s.m_bFollowTail = s.m_fScrollY >= fMaxY - 0.5;

  // --- drawing ---
  plUiDrawBuilder& b = ref_ui.GetBuilder();

  // the line number gutter stays put while the text scrolls sideways
  const plUiRect textClip(view.x + fGutterW + 1.0f, view.y + 1.0f, view.width - fGutterW - 2.0f, view.height - 2.0f);
  const std::int64_t iFirst = plUiMath::Max<std::int64_t>(0, static_cast<std::int64_t>(plUiMath::Floor((s.m_fScrollY - fPadTop) / fLineH)));
  const std::int64_t iLastVisible = plUiMath::Min<std::int64_t>(static_cast<std::int64_t>(uiCount), static_cast<std::int64_t>(plUiMath::Ceil((s.m_fScrollY + view.height) / fLineH)) + 1);

  if (options.m_bLineNumbers)
  {
    const plUiRect gutter(view.x, view.y, fGutterW, view.height);
    b.AddRect(gutter, theme.m_Surface, plUiVec4(2.0f, 0.0f, 0.0f, options.m_bFrame ? 8.0f : 0.0f));
    b.AddRect(plUiRect(gutter.x + gutter.width - 1.0f, gutter.y, 1.0f, gutter.height), theme.m_Line);

    const TextFont numberFont = GetTextFont(ref_ui, options.m_Font, fFontSize - 0.5f);
    const std::uint32_t uiCaretIndex = s.m_SelCaret.m_uiLine >= buffer.GetFirstLineNumber() ? static_cast<std::uint32_t>(s.m_SelCaret.m_uiLine - buffer.GetFirstLineNumber()) : plUiInvalidIndex;
    b.PushClip(plUiRect(view.x, view.y + 1.0f, fGutterW, view.height - 2.0f));
    plUiString sNumber;
    for (std::int64_t i = iFirst; i < iLastVisible; ++i)
    {
      const float y = static_cast<float>(fTextY + i * static_cast<double>(fLineH) - s.m_fScrollY);
      sNumber = plUiString8::Format("{}", buffer.GetFirstLineNumber() + static_cast<std::uint64_t>(i) + 1);
      const bool bCaretLine = s.HasSelection() && static_cast<std::uint32_t>(i) == uiCaretIndex;
      DrawTextFitted(ref_ui, numberFont, plUiRect(gutter.x, y, gutter.width - 6.0f, fLineH), sNumber, bCaretLine ? theme.m_Text : theme.m_TextFaint, plUiTextHAlign::Right);
    }
    b.PopClip();
  }

  b.PushClip(textClip);
  const std::int64_t iLast = iLastVisible;

  const bool bSelection = s.HasSelection() && uiCount > 0;
  std::uint32_t uiSelStartByte = 0;
  std::uint32_t uiSelEndByte = 0;
  const std::uint32_t uiSelStart = bSelection ? ToIndex(buffer, s.GetSelectionStart(), uiSelStartByte) : 0;
  const std::uint32_t uiSelEnd = bSelection ? ToIndex(buffer, s.GetSelectionEnd(), uiSelEndByte) : 0;

  const plUiColor8 selectionColor = TextSelectionFill(theme, ref_ui.HasFocus(id));
  const plUiColor8 matchColor = plUiTheme::Mix(theme.m_Field, palette.m_Colors[(int)plUiLogColor::Warning], theme.m_bLight ? 0.28f : 0.30f);

  for (std::int64_t i = iFirst; i < iLast; ++i)
  {
    const std::uint32_t uiIndex = static_cast<std::uint32_t>(i);
    const plUiStringView sLine = buffer.GetLineText(uiIndex);
    const float y = static_cast<float>(fTextY + i * static_cast<double>(fLineH) - s.m_fScrollY);
    const float x = static_cast<float>(fTextX - s.m_fScrollX);
    const plUiSpan<const plUiLogRun> runs = buffer.GetLineRuns(uiIndex);

    if (options.m_bTintProblemLines && !runs.empty() && runs[0].m_uiStart == 0 && !sLine.empty() &&
        (runs[0].m_Color == plUiLogColor::Error || runs[0].m_Color == plUiLogColor::Warning))
    {
      const bool bError = runs[0].m_Color == plUiLogColor::Error;
      const plUiColor8 tone = palette.m_Colors[(int)runs[0].m_Color];
      // an opaque mix over the log background, as translucent fills blend in linear space and look too strong
      b.AddRect(plUiRect(textClip.x, y, textClip.width, fLineH), plUiTheme::Mix(theme.m_Field, tone, bError ? (theme.m_bLight ? 0.08f : 0.10f) : 0.08f));
      b.AddRect(plUiRect(textClip.x - 1.0f, y, 2.0f, fLineH), tone);
    }

    if (bSelection && uiIndex >= uiSelStart && uiIndex <= uiSelEnd)
    {
      const std::uint32_t uiFrom = uiIndex == uiSelStart ? uiSelStartByte : 0;
      const std::uint32_t uiTo = uiIndex == uiSelEnd ? uiSelEndByte : sLine.size();
      const float x0 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, uiFrom, layout);
      float x1 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, uiTo, layout);
      if (uiIndex < uiSelEnd)
        x1 += fCharW * 0.5f; // the line break
      if (x1 > x0)
        b.AddRect(plUiRect(x + x0, y, x1 - x0, fLineH), selectionColor);
    }

    if (!s.m_sFind.empty())
    {
      const char* pMatch = FindIn(sLine, s.m_sFind, sLine.data(), s.m_bFindCaseSensitive);
      while (pMatch != nullptr)
      {
        const std::uint32_t uiFrom = static_cast<std::uint32_t>(pMatch - sLine.data());
        const std::uint32_t uiTo = uiFrom + s.m_sFind.size();
        const float x0 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, uiFrom, layout);
        const float x1 = plUiTextLayout::GetCaretX(font.m_pFont, sLine, uiTo, layout);
        b.AddRect(plUiRect(x + x0, y, x1 - x0, fLineH), matchColor);
        pMatch = FindIn(sLine, s.m_sFind, sLine.data() + uiTo, s.m_bFindCaseSensitive);
      }
    }

    // runs, kerned across their boundaries
    const float yText = y + fTextOffsetY;
    float fPen = x;
    std::uint32_t uiPrevCp = 0;
    for (std::uint32_t r = 0; r < runs.size(); ++r)
    {
      const std::uint32_t uiFrom = runs[r].m_uiStart;
      const std::uint32_t uiTo = r + 1 < runs.size() ? runs[r + 1].m_uiStart : sLine.size();
      const plUiStringView sRun(sLine.data() + uiFrom, uiTo - uiFrom);
      const plUiColor8 color = palette.m_Colors[(int)runs[r].m_Color];

      if (runs[r].m_bBold)
      {
        // the monospace slot has no bold face: the run is drawn twice, half a pixel apart
        std::uint32_t uiBoldPrev = uiPrevCp;
        DrawRun(ref_ui, font, plUiVec2(fPen + 0.5f, yText), sRun, color, &uiBoldPrev);
      }

      fPen = DrawRun(ref_ui, font, plUiVec2(fPen, yText), sRun, color, &uiPrevCp);
    }

    // links are underlined in the colour of the text they start in: dotted at rest, solid while hovered
    const bool bLinkHovered = static_cast<std::int64_t>(uiIndex) == iHoveredLink;
    if (bLinkHovered || options.m_bUnderlineLinks)
    {
      const plUiLogLink link = buffer.GetLineLink(uiIndex);
      if (link.IsValid())
      {
        plUiColor8 lineColor = palette.m_Colors[(int)plUiLogColor::Default];
        for (std::uint32_t r = 0; r < runs.size() && runs[r].m_uiStart <= link.m_uiStart; ++r)
          lineColor = palette.m_Colors[(int)runs[r].m_Color];

        const float x0 = x + plUiTextLayout::GetCaretX(font.m_pFont, sLine, link.m_uiStart, layout);
        const float x1 = x + plUiTextLayout::GetCaretX(font.m_pFont, sLine, link.m_uiEnd, layout);
        const float yLine = plUiMath::Round(yText + fFontLineH - 1.0f);
        if (bLinkHovered)
        {
          b.AddRect(plUiRect(x0, yLine, x1 - x0, 1.0f), lineColor);
        }
        else
        {
          for (float xd = x0; xd < x1; xd += 3.0f)
            b.AddRect(plUiRect(xd, yLine, plUiMath::Min(1.0f, x1 - xd), 1.0f), plUiTheme::Fade(lineColor, 0.8f));
        }
      }
    }
  }

  b.PopClip();

  if (options.m_bFrame)
    b.AddRectOutline(rect, ref_ui.HasFocus(id) ? theme.m_TextFaint : theme.m_LineStrong, 1.0f, plUiTheme::Slant(8.0f));
  if (ref_ui.HasFocus(id))
    ref_ui.DrawFocusRing(rect, plUiTheme::Slant(8.0f));

  if (bShowJump && !s.m_bFollowTail)
  {
    b.AddShadow(jumpRect, theme.m_Shadow, 8.0f, plUiVec2(0.0f, 3.0f), plUiTheme::Slant(6.0f));
    b.AddRect(jumpRect, bJumpHovered ? theme.m_Raised : theme.m_Surface, plUiTheme::Slant(6.0f));
    b.AddRectOutline(jumpRect, theme.m_LineStrong, 1.0f, plUiTheme::Slant(6.0f));
    b.AddPath(plUiIcons::kChevronDown, plUiRect(jumpRect.x + 9.0f, jumpRect.y + 7.0f, 10.0f, 10.0f), bJumpHovered ? theme.m_Text : theme.m_TextDim);
    const TextFont labelFont = GetTextFont(ref_ui, plUiFontSlot::Body, 12.0f);
    DrawTextFitted(ref_ui, labelFont, plUiRect(jumpRect.x + 24.0f, jumpRect.y, jumpRect.width - 30.0f, jumpRect.height), "Jump to end", bJumpHovered ? theme.m_Text : theme.m_TextDim);
  }

  if (ref_ui.GetAccessTree().IsBuilding())
    AccessLog(ref_ui, id, rect, buffer, s, options, iFirst, iLast, fTextY, fLineH, (bShowJump && !s.m_bFollowTail) ? &jumpRect : nullptr, s.m_uiAnnouncedEnd, s.m_fAnnounceTime);
}

namespace
{
  void AccessLog(plUiContext& ref_ui, plUiId id, const plUiRect& rect, const plUiLogBuffer& buffer, const plUiLogViewState& state,
    const plUiLogViewOptions& options, std::int64_t iFirst, std::int64_t iLast, float fTextY, float fLineH, const plUiRect* pJumpRect,
    std::uint64_t& ref_uiAnnouncedEnd, float& ref_fAnnounceTime)
  {
    const plUiLogViewState& s = state;
    const std::uint32_t uiCount = buffer.GetLineCount();
    const std::uint64_t uiFirstNumber = buffer.GetFirstLineNumber();

    // The log holds its visible lines; the counts tell how many there are in all.
    ref_ui.BeginAccessGroup(id, plUiAccessRole::Log, rect)
      .Focusable()
      .RowCount(static_cast<std::int32_t>(uiCount), -1)
      .Actions(plUiAccessAction::Focus);

    for (std::int64_t i = iFirst; i < iLast; ++i)
    {
      const std::uint64_t uiNumber = uiFirstNumber + static_cast<std::uint64_t>(i);
      plUiId lineId = plUiHash::XxHash32(&uiNumber, sizeof(uiNumber), plUiContext::MakeSubId(id, "##line"));
      lineId = lineId != 0 ? lineId : 1;
      const float y = static_cast<float>(fTextY + i * static_cast<double>(fLineH) - s.m_fScrollY);
      ref_ui.Access(lineId, plUiAccessRole::Text, plUiRect(rect.x, y, rect.width, fLineH))
        .Name(buffer.GetLineText(static_cast<std::uint32_t>(i)))
        .Cell(static_cast<std::int32_t>(i), -1);
    }

    if (pJumpRect != nullptr)
      ref_ui.Access(id ^ 0x1f3d5b79u, plUiAccessRole::Button, *pJumpRect).Name("Jump to end").Actions(plUiAccessAction::Press);

    ref_ui.EndAccessGroup();

    // New lines are announced politely, at most once a second, so a fast build does not drown the screen reader.
    const std::uint64_t uiEnd = uiFirstNumber + uiCount;
    if (!options.m_bAnnounceNewLines || ref_uiAnnouncedEnd == 0xFFFFFFFFFFFFFFFFull || uiEnd < ref_uiAnnouncedEnd)
    {
      ref_uiAnnouncedEnd = uiEnd; // the lines there when the reader arrived, or after a clear, are not news
      return;
    }

    if (uiEnd == ref_uiAnnouncedEnd)
      return;

    const float fSince = ref_ui.GetTime() - ref_fAnnounceTime;
    if (fSince < 1.0f)
    {
      ref_ui.RequestRedraw(1.0f - fSince);
      return;
    }

    const std::uint64_t uiFrom = plUiMath::Max(ref_uiAnnouncedEnd, uiFirstNumber);
    const std::uint64_t uiNew = uiEnd - uiFrom;
    plUiString sText;
    if (uiNew <= 3)
    {
      for (std::uint64_t n = uiFrom; n < uiEnd; ++n)
      {
        const plUiStringView sLine = buffer.GetLineText(static_cast<std::uint32_t>(n - uiFirstNumber));
        if (sLine.empty())
          continue;
        if (!sText.empty())
          sText.append(". ");
        sText.append(sLine);
      }
    }
    else
    {
      sText = plUiString8::Format("{} new lines: {}", uiNew, buffer.GetLineText(uiCount - 1));
    }

    if (!sText.empty())
      ref_ui.Announce(sText, plUiAccessLive::Polite);
    ref_uiAnnouncedEnd = uiEnd;
    ref_fAnnounceTime = ref_ui.GetTime();
  }
} // namespace

void plUiLogView::SelectAll(const plUiLogBuffer& buffer, plUiLogViewState& ref_state)
{
  const std::uint32_t uiCount = buffer.GetLineCount();
  ref_state.m_SelAnchor = MakePosition(buffer, 0, 0);
  ref_state.m_SelCaret = uiCount > 0 ? MakePosition(buffer, uiCount - 1, buffer.GetLineText(uiCount - 1).size()) : ref_state.m_SelAnchor;
}

void plUiLogView::GetSelectedText(const plUiLogBuffer& buffer, const plUiLogViewState& state, plUiString& out_sText)
{
  out_sText.clear();
  if (!state.HasSelection() || buffer.GetLineCount() == 0)
    return;

  std::uint32_t uiStartByte = 0;
  std::uint32_t uiEndByte = 0;
  const std::uint32_t uiStart = ToIndex(buffer, state.GetSelectionStart(), uiStartByte);
  const std::uint32_t uiEnd = ToIndex(buffer, state.GetSelectionEnd(), uiEndByte);

  for (std::uint32_t i = uiStart; i <= uiEnd; ++i)
  {
    const plUiStringView sLine = buffer.GetLineText(i);
    const std::uint32_t uiFrom = i == uiStart ? uiStartByte : 0;
    const std::uint32_t uiTo = i == uiEnd ? uiEndByte : sLine.size();

    if (i > uiStart)
      out_sText.append("\n");
    if (uiTo > uiFrom)
      out_sText.append(plUiStringView(sLine.data() + uiFrom, uiTo - uiFrom));
  }
}

void plUiLogView::ScrollToLine(const plUiLogBuffer& buffer, plUiLogViewState& ref_state, std::uint64_t uiLine)
{
  const float fLineH = ref_state.m_fLineHeight > 0.0f ? ref_state.m_fLineHeight : 16.0f;
  const std::uint64_t uiFirst = buffer.GetFirstLineNumber();
  const double fIndex = static_cast<double>(uiLine > uiFirst ? uiLine - uiFirst : 0);

  // Draw() adds the padding and clamps, so the line lands in the middle wherever there is room for that
  ref_state.m_fScrollY = plUiMath::Max(0.0, fIndex * fLineH - (ref_state.m_fViewHeight - fLineH) * 0.5);
  ref_state.m_bFollowTail = false;
}

bool plUiLogView::Find(const plUiLogBuffer& buffer, plUiLogViewState& ref_state, plUiStringView sText, bool bForward)
{
  ref_state.m_sFind = sText;
  const bool bCaseSensitive = ref_state.m_bFindCaseSensitive;

  const std::uint32_t uiCount = buffer.GetLineCount();
  if (sText.empty() || uiCount == 0)
    return false;

  // forward searches start after the selection, backward ones before it
  std::uint32_t uiByte = 0;
  std::uint32_t uiLine = 0;
  if (ref_state.HasSelection() || ref_state.m_SelCaret.m_uiLine >= buffer.GetFirstLineNumber())
    uiLine = ToIndex(buffer, bForward ? ref_state.GetSelectionEnd() : ref_state.GetSelectionStart(), uiByte);

  auto select = [&](std::uint32_t uiIndex, std::uint32_t uiFrom)
  {
    ref_state.m_SelAnchor = MakePosition(buffer, uiIndex, uiFrom);
    ref_state.m_SelCaret = MakePosition(buffer, uiIndex, uiFrom + sText.size());
    ScrollToLine(buffer, ref_state, buffer.GetFirstLineNumber() + uiIndex);
    return true;
  };

  if (bForward)
  {
    // the rest of the start line, every other line, then the start line's beginning
    for (std::uint32_t uiStep = 0; uiStep <= uiCount; ++uiStep)
    {
      const std::uint32_t uiIndex = (uiLine + uiStep) % uiCount;
      const plUiStringView sLine = buffer.GetLineText(uiIndex);
      const char* pFrom = sLine.data() + (uiStep == 0 ? plUiMath::Min(uiByte, static_cast<std::uint32_t>(sLine.size())) : 0);
      const char* pMatch = FindIn(sLine, sText, pFrom, bCaseSensitive);
      if (pMatch != nullptr)
        return select(uiIndex, static_cast<std::uint32_t>(pMatch - sLine.data()));
    }
  }
  else
  {
    for (std::uint32_t uiStep = 0; uiStep <= uiCount; ++uiStep)
    {
      const std::uint32_t uiIndex = (uiLine + uiCount - (uiStep % uiCount)) % uiCount;
      const plUiStringView sLine = buffer.GetLineText(uiIndex);
      const std::uint32_t uiLimit = uiStep == 0 ? uiByte : sLine.size();

      // the last match that starts before the limit
      const char* pBest = nullptr;
      const char* pMatch = FindIn(sLine, sText, sLine.data(), bCaseSensitive);
      while (pMatch != nullptr && static_cast<std::uint32_t>(pMatch - sLine.data()) < uiLimit)
      {
        pBest = pMatch;
        pMatch = FindIn(sLine, sText, pMatch + 1, bCaseSensitive);
      }

      if (pBest != nullptr)
        return select(uiIndex, static_cast<std::uint32_t>(pBest - sLine.data()));
    }
  }

  return false;
}
