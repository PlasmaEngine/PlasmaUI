// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>

/// The model behind the UiShowcase Data and Text pages: the step list of the sample import, the diagnostics in its log,
/// the filter and sort rules of the steps table and the colouring of the sample log. Header only, so the pages and
/// the ShowcaseModel tests in UiWidgetsTest share it without a library of their own.
namespace ShowcaseModel
{
  enum class ActionState : std::uint8_t
  {
    Pending,
    Running,
    Done,
    Cached,
    Failed,
    Skipped,
    Cancelled,
  };

  inline const char* GetStateName(ActionState state)
  {
    switch (state)
    {
      case ActionState::Pending: return "Pending";
      case ActionState::Running: return "Running";
      case ActionState::Done: return "Done";
      case ActionState::Cached: return "Cached";
      case ActionState::Failed: return "Failed";
      case ActionState::Skipped: return "Skipped";
      case ActionState::Cancelled: return "Cancelled";
    }
    return "";
  }

  inline ActionState ParseStateName(plUiStringView sName)
  {
    for (std::uint32_t i = 0; i <= static_cast<std::uint32_t>(ActionState::Cancelled); ++i)
    {
      if (plUiString8::IsEqualNoCase(sName, GetStateName(static_cast<ActionState>(i))))
        return static_cast<ActionState>(i);
    }
    return ActionState::Pending;
  }

  /// One row of the steps table.
  struct Action
  {
    plUiString m_sKey;    ///< unique in the list
    plUiString m_sModule;
    plUiString m_sKind;   ///< Fetch, Parse, Merge, ...
    plUiString m_sFile;   ///< what the action works on, as shown in the File column
    plUiString m_sAgent;  ///< "local", "cache", a remote worker name, or empty before the step ran
    ActionState m_State = ActionState::Pending;
    float m_fSeconds = -1.0f;   ///< duration once finished, or the live time while running; negative: none
    bool m_bRemote = false;
    std::uint32_t m_uiOrder = 0;     ///< position in run order
  };

  /// Counts of the summary strip and status bar.
  struct Summary
  {
    std::uint32_t m_uiPlanned = 0;
    std::uint32_t m_uiDone = 0;
    std::uint32_t m_uiCached = 0;
    std::uint32_t m_uiFailed = 0;
    std::uint32_t m_uiRemote = 0;
    std::uint32_t m_uiRunning = 0;
    std::uint32_t m_uiPending = 0;
    std::uint32_t m_uiSkipped = 0;
    std::uint32_t m_uiCancelled = 0;

    std::uint32_t GetFinished() const { return m_uiDone + m_uiCached + m_uiFailed; }

    /// (done + cached + failed) / planned, rounded down to a whole percent.
    std::uint32_t GetPercent() const { return m_uiPlanned > 0 ? (GetFinished() * 100u) / m_uiPlanned : 0u; }
  };

  /// The steps of one import in run order, with a lookup by key.
  class ActionList
  {
  public:
    void Clear()
    {
      m_Actions.clear();
      m_Lookup.clear();
    }

    std::uint32_t GetCount() const { return m_Actions.size(); }
    Action& operator[](std::uint32_t i) { return m_Actions[i]; }
    const Action& operator[](std::uint32_t i) const { return m_Actions[i]; }

    /// The action with sKey, added as Pending at the end when there is none yet.
    Action& Ensure(plUiStringView sKey, bool* out_pAdded = nullptr)
    {
      if (const std::uint32_t* pIndex = plUiFind(m_Lookup, plUiString(sKey)))
      {
        if (out_pAdded)
          *out_pAdded = false;
        return m_Actions[*pIndex];
      }

      const std::uint32_t uiIndex = static_cast<std::uint32_t>(m_Actions.size());
      Action& action = m_Actions.emplace_back();
      action.m_sKey = sKey;
      action.m_uiOrder = uiIndex;
      m_Lookup.insert_or_assign(plUiString(sKey), uiIndex);
      if (out_pAdded)
        *out_pAdded = true;
      return action;
    }

    std::uint32_t Find(plUiStringView sKey) const
    {
      const std::uint32_t* pIndex = plUiFind(m_Lookup, plUiString(sKey));
      return pIndex ? *pIndex : plUiInvalidIndex;
    }

    /// The action of sModule whose file is sFile; slashes of either kind match.
    std::uint32_t FindByModuleAndFile(plUiStringView sModule, plUiStringView sFile) const
    {
      plUiString sWanted(sFile);
      plUiString8::ReplaceAll(sWanted, "\\", "/");
      for (std::uint32_t i = 0; i < m_Actions.size(); ++i)
      {
        if (m_Actions[i].m_sModule == sModule && m_Actions[i].m_sFile == plUiStringView(sWanted))
          return i;
      }
      return plUiInvalidIndex;
    }

    Summary Summarize() const
    {
      Summary s;
      s.m_uiPlanned = m_Actions.size();
      for (const Action& a : m_Actions)
      {
        switch (a.m_State)
        {
          case ActionState::Pending: ++s.m_uiPending; break;
          case ActionState::Running: ++s.m_uiRunning; break;
          case ActionState::Done: ++s.m_uiDone; break;
          case ActionState::Cached: ++s.m_uiCached; break;
          case ActionState::Failed: ++s.m_uiFailed; break;
          case ActionState::Skipped: ++s.m_uiSkipped; break;
          case ActionState::Cancelled: ++s.m_uiCancelled; break;
        }

        if (a.m_bRemote)
          ++s.m_uiRemote;
      }
      return s;
    }

  private:
    plUiArray<Action> m_Actions;
    plUiHashMap<plUiString, std::uint32_t> m_Lookup;
  };

  //////////////////////////////////////////////////////////////////////////
  // Diagnostics

  /// A `path(line[,col]): error|warning CODE: message` line, the format compilers and the sample import both use.
  /// The string views point into the input line passed to ParseDiagnostic.
  struct Diagnostic
  {
    bool m_bError = false;
    plUiStringView m_sPath;
    std::uint32_t m_uiLine = 0;
    std::uint32_t m_uiColumn = 0;
    plUiStringView m_sCode;
    plUiStringView m_sMessage;
  };

  /// The first sNeedle in sText at or after pFrom (the start when nullptr), or nullptr when there is none.
  inline const char* FindPtr(plUiStringView sText, plUiStringView sNeedle, const char* pFrom = nullptr)
  {
    const std::size_t uiFrom = pFrom != nullptr ? static_cast<std::size_t>(pFrom - sText.data()) : 0;
    const std::size_t uiAt = sText.find(sNeedle, uiFrom);
    return uiAt == plUiStringView::npos ? nullptr : sText.data() + uiAt;
  }

  /// Parses an error or warning line. Notes and every other line give false.
  inline bool ParseDiagnostic(plUiStringView sLine, Diagnostic& out_diag)
  {
    out_diag = Diagnostic();

    const char* szParen = FindPtr(sLine, "(");
    while (szParen != nullptr)
    {
      const char* szClose = FindPtr(sLine, ")", szParen);
      if (szClose == nullptr)
        return false;

      plUiStringView sPos(szParen + 1, szClose);
      plUiStringView sAfter(szClose + 1, sLine.data() + sLine.size());
      if (sAfter.starts_with(": "))
      {
        // line[,col]
        std::uint32_t uiLine = 0;
        std::uint32_t uiColumn = 0;
        bool bComma = false;
        bool bValid = !sPos.empty();
        for (const char* p = sPos.data(); p < sPos.data() + sPos.size(); ++p)
        {
          if (*p >= '0' && *p <= '9')
            (bComma ? uiColumn : uiLine) = (bComma ? uiColumn : uiLine) * 10 + static_cast<std::uint32_t>(*p - '0');
          else if (*p == ',' && !bComma)
            bComma = true;
          else
            bValid = false;
        }

        if (bValid)
        {
          sAfter.remove_prefix(2);
          if (sAfter.starts_with("fatal "))
            sAfter.remove_prefix(6);

          bool bError = false;
          if (sAfter.starts_with("error "))
          {
            bError = true;
            sAfter.remove_prefix(6);
          }
          else if (sAfter.starts_with("warning "))
          {
            sAfter.remove_prefix(8);
          }
          else
          {
            return false;
          }

          const char* szColon = FindPtr(sAfter, ": ");
          if (szColon == nullptr)
            return false;

          plUiStringView sPath(sLine.data(), szParen);
          sPath = plUiString8::Trim(sPath);
          out_diag.m_bError = bError;
          out_diag.m_sPath = sPath;
          out_diag.m_uiLine = uiLine;
          out_diag.m_uiColumn = uiColumn;
          out_diag.m_sCode = plUiStringView(sAfter.data(), szColon);
          out_diag.m_sMessage = plUiStringView(szColon + 2, sAfter.data() + sAfter.size());
          return true;
        }
      }

      szParen = FindPtr(sLine, "(", szParen + 1);
    }
    return false;
  }

  //////////////////////////////////////////////////////////////////////////
  // Filter and sort of the steps table

  /// The state filter dropdown: 0 is "All states", then Running, Pending, Done, Cached, Failed, Skipped.
  inline bool MatchesStateFilter(ActionState state, std::uint32_t uiStateFilter)
  {
    switch (uiStateFilter)
    {
      case 0: return true;
      case 1: return state == ActionState::Running;
      case 2: return state == ActionState::Pending;
      case 3: return state == ActionState::Done;
      case 4: return state == ActionState::Cached;
      case 5: return state == ActionState::Failed;
      case 6: return state == ActionState::Skipped || state == ActionState::Cancelled;
      default: return true;
    }
  }

  /// Whether the step's dataset or file contains sText (ignoring case) and its state passes the state filter.
  inline bool MatchesFilter(const Action& action, plUiStringView sText, std::uint32_t uiStateFilter)
  {
    if (!MatchesStateFilter(action.m_State, uiStateFilter))
      return false;

    if (sText.empty())
      return true;

    return plUiString8::FindNoCase(action.m_sModule, sText) != plUiStringView::npos || plUiString8::FindNoCase(action.m_sFile, sText) != plUiStringView::npos;
  }

  /// Columns of the steps table, in order.
  enum Column : std::int32_t
  {
    ColumnModule = 0,
    ColumnKind,
    ColumnFile,
    ColumnState,
    ColumnTime,
    ColumnAgent,
    ColumnCount
  };

  /// Fills out_rows with the indices of the steps that pass the filter, sorted by iSortColumn (-1: run order).
  /// Equal keys keep run order.
  inline void BuildView(const ActionList& list, plUiStringView sFilter, std::uint32_t uiStateFilter, std::int32_t iSortColumn, bool bAscending, plUiArray<std::uint32_t>& out_rows)
  {
    out_rows.clear();
    for (std::uint32_t i = 0; i < list.GetCount(); ++i)
    {
      if (MatchesFilter(list[i], sFilter, uiStateFilter))
        out_rows.push_back(i);
    }

    if (iSortColumn < 0 || iSortColumn >= ColumnCount)
      return;

    auto compare = [&](std::uint32_t a, std::uint32_t b) -> std::int32_t
    {
      const Action& x = list[a];
      const Action& y = list[b];
      switch (iSortColumn)
      {
        case ColumnModule: return plUiString8::CompareNoCase(x.m_sModule, y.m_sModule);
        case ColumnKind: return plUiString8::CompareNoCase(x.m_sKind, y.m_sKind);
        case ColumnFile: return plUiString8::CompareNoCase(x.m_sFile, y.m_sFile);
        case ColumnState: return static_cast<std::int32_t>(x.m_State) - static_cast<std::int32_t>(y.m_State);
        case ColumnTime: return x.m_fSeconds < y.m_fSeconds ? -1 : (x.m_fSeconds > y.m_fSeconds ? 1 : 0);
        case ColumnAgent: return plUiString8::CompareNoCase(x.m_sAgent, y.m_sAgent);
        default: return 0;
      }
    };

    // insertion sort keeps equal keys in run order; the lists are a few hundred rows
    for (std::uint32_t i = 1; i < out_rows.size(); ++i)
    {
      const std::uint32_t uiValue = out_rows[i];
      std::uint32_t j = i;
      while (j > 0)
      {
        std::int32_t iCmp = compare(out_rows[j - 1], uiValue);
        if (!bAscending)
          iCmp = -iCmp;
        if (iCmp <= 0)
          break;
        out_rows[j] = out_rows[j - 1];
        --j;
      }
      out_rows[j] = uiValue;
    }
  }

  /// The header click cycle: ascending, descending, then back to run order. Call it when the table reports a sort
  /// change, with the sort it had before. Returns the new column (-1 for run order).
  inline std::int32_t AdvanceSortCycle(std::int32_t iPrevColumn, bool bPrevAscending, std::int32_t iNewColumn, bool bNewAscending)
  {
    if (iNewColumn == iPrevColumn && !bPrevAscending && bNewAscending)
      return -1;
    return iNewColumn;
  }

  //////////////////////////////////////////////////////////////////////////
  // Formatting

  /// Adds the ANSI colours of the demo log to a plain line (uiIndex counts from 0): bright black for the [nn/40]
  /// prefix and cache hits, cyan for @worker, red for FAILED and error lines, yellow for warning lines, faint for notes,
  /// "Wrote" lines, skipped lines and the header block, bold for the tool line and the start banner, and bold red for
  /// the failure banner and the error count.
  inline void ColorizeLogLine(plUiStringView sPlain, std::uint32_t uiIndex, plUiString& out_sLine)
  {
    out_sLine.clear();

    const bool bBanner = sPlain.starts_with("------ ");
    if (bBanner && sPlain.find(" failed") != plUiStringView::npos)
    {
      out_sLine.assign("\x1b[1;31m").append(sPlain).append("\x1b[0m");
      return;
    }

    if (bBanner || uiIndex == 0)
    {
      out_sLine.assign("\x1b[1m").append(sPlain).append("\x1b[0m");
      return;
    }

    if (sPlain.find(" error(s), ") != plUiStringView::npos)
    {
      out_sLine.assign("\x1b[1;31m").append(sPlain).append("\x1b[0m");
      return;
    }

    if (FindPtr(sPlain, "): error ") != nullptr)
    {
      out_sLine.assign("\x1b[31m").append(sPlain).append("\x1b[0m");
      return;
    }

    if (sPlain.find(": warning ") != plUiStringView::npos)
    {
      out_sLine.assign("\x1b[33m").append(sPlain).append("\x1b[0m");
      return;
    }

    if ((uiIndex >= 1 && uiIndex <= 4) || sPlain.find(": note: ") != plUiStringView::npos || sPlain.starts_with("   Wrote ") || sPlain.starts_with("Skipped "))
    {
      out_sLine.assign("\x1b[2m").append(sPlain).append("\x1b[0m");
      return;
    }

    if (!sPlain.starts_with("["))
    {
      out_sLine = sPlain;
      return;
    }

    // a step line: "[nn/40] Step  Dataset  File  [@worker]  [FAILED]  time | cache hit"
    const char* szPrefixEnd = FindPtr(sPlain, "]");
    if (szPrefixEnd == nullptr)
    {
      out_sLine = sPlain;
      return;
    }

    out_sLine.append("\x1b[90m").append(plUiStringView(sPlain.data(), szPrefixEnd + 1)).append("\x1b[0m");

    plUiStringView sRest(szPrefixEnd + 1, sPlain.data() + sPlain.size());
    while (!sRest.empty())
    {
      const char* szAt = FindPtr(sRest, "@");
      const char* szFailed = FindPtr(sRest, "FAILED");
      const char* szCache = FindPtr(sRest, "cache hit");

      const char* szNext = nullptr;
      for (const char* sz : {szAt, szFailed, szCache})
      {
        if (sz != nullptr && (szNext == nullptr || sz < szNext))
          szNext = sz;
      }

      if (szNext == nullptr)
      {
        out_sLine.append(sRest);
        break;
      }

      out_sLine.append(plUiStringView(sRest.data(), szNext));
      const char* szEnd = nullptr;
      if (szNext == szAt)
      {
        szEnd = FindPtr(sRest, " ", szAt);
        if (szEnd == nullptr)
          szEnd = sRest.data() + sRest.size();
        out_sLine.append("\x1b[36m").append(plUiStringView(szAt, szEnd)).append("\x1b[0m");
      }
      else if (szNext == szFailed)
      {
        szEnd = szFailed + 6;
        out_sLine.append("\x1b[31m").append(plUiStringView(szFailed, szEnd)).append("\x1b[0m");
      }
      else
      {
        szEnd = szCache + 9;
        out_sLine.append("\x1b[90m").append(plUiStringView(szCache, szEnd)).append("\x1b[0m");
      }
      sRest = plUiStringView(szEnd, sRest.data() + sRest.size());
    }
  }
} // namespace ShowcaseModel
