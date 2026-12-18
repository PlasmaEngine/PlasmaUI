// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiMath.h>
#include <UiBase/UiString.h>
#include <UiWidgets/UiCommandPalette.h>

void plUiCommandPaletteState::Open()
{
  m_bOpen = true;
  m_bJustOpened = true;
  m_Query.SetText(plUiStringView());
  m_uiSelected = 0;
  m_fScroll = 0.0f;
}

bool plUiCommandPalette::Matches(plUiStringView sText, plUiStringView sQuery)
{
  // Walk the query word by word; every word has to appear somewhere in sText.
  const char* szPos = sQuery.data();
  const char* szEnd = sQuery.data() + sQuery.size();
  while (szPos < szEnd)
  {
    while (szPos < szEnd && *szPos == ' ')
      ++szPos;
    const char* szWordEnd = szPos;
    while (szWordEnd < szEnd && *szWordEnd != ' ')
      ++szWordEnd;

    if (szWordEnd > szPos && plUiString8::FindNoCase(sText, plUiStringView(szPos, szWordEnd)) == plUiStringView::npos)
      return false;
    szPos = szWordEnd;
  }
  return true;
}

void plUiCommandPalette::Filter(plUiSpan<const plUiCommand> commands, plUiStringView sQuery, plUiArray<std::uint32_t>& out_matches)
{
  out_matches.clear();
  plUiString sBoth;
  for (std::uint32_t i = 0; i < commands.size(); ++i)
  {
    // The label and the detail are searched together, so "build clean" finds "Clean" in the "Build" category.
    sBoth = commands[i].m_sLabel;
    sBoth.append(" ");
    sBoth.append(commands[i].m_sDetail);
    if (Matches(sBoth, sQuery))
      out_matches.push_back(i);
  }
}

std::uint32_t plUiCommandPalette::Draw(plUiContext& ref_ui, plUiId id, plUiSpan<const plUiCommand> commands, plUiCommandPaletteState& ref_state,
  const plUiCommandPaletteOptions& paletteOptions)
{
  const float fRowH = plUiMath::Max(paletteOptions.m_fRowHeight, 1.0f);
  if (!ref_state.m_bOpen)
  {
    ref_ui.ClosePopup(id);
    return plUiInvalidIndex;
  }

  if (!ref_ui.BeginModal(id, plUiStringView(), plUiVec2(paletteOptions.m_fWidth, paletteOptions.m_fHeight), &ref_state.m_bOpen))
    return plUiInvalidIndex;

  const plUiTheme& theme = ref_ui.GetTheme();
  const plUiInputState& input = ref_ui.GetInput();
  const plUiRect card = ref_ui.GetPopupContentRect();

  // Keep the press captured until release so a control behind the scrim cannot also run.
  if (paletteOptions.m_bDismissOutside && !ref_state.m_bJustOpened && !ref_ui.Hit(card, input.m_vMousePos) &&
      ref_ui.BeginDrag(plUiContext::MakeSubId(id, "##dismiss")))
  {
    ref_ui.EndModal();
    ref_state.Close();
    ref_ui.ClosePopup(id);
    ref_ui.RequestRedraw();
    return plUiInvalidIndex;
  }

  // The modal's node has no title to go by.
  plUiAccessTree& tree = ref_ui.GetAccessTree();
  if (tree.IsBuilding())
  {
    const std::uint32_t uiDialog = tree.FindBuilding(id);
    if (uiDialog != plUiInvalidIndex)
      plUiAccessBuilder(&tree, uiDialog).Name("Command palette");
  }

  // The query field takes the focus when the palette opens.
  const plUiId queryId = plUiContext::MakeSubId(id, "##query");
  if (ref_state.m_bJustOpened)
  {
    ref_ui.SetFocus(queryId);
    ref_state.m_bJustOpened = false;
  }

  plUiTextEditOptions options;
  options.m_sPlaceholder = paletteOptions.m_sPlaceholder;
  options.m_bSearch = true;
  options.m_bEnterCommits = false;
  options.m_fFontSize = 14.0f;
  if (plUiTextEdit::Draw(ref_ui, queryId, plUiRect(card.x + 12.0f, card.y + 12.0f, card.width - 24.0f, 38.0f), ref_state.m_Query, options).m_bChanged)
  {
    ref_state.m_uiSelected = 0;
    ref_state.m_fScroll = 0.0f;
  }

  plUiArray<std::uint32_t> matches;
  Filter(commands, ref_state.m_Query.m_sText, matches);

  const plUiRect list(card.x + 6.0f, card.y + 60.0f, card.width - 12.0f, card.height - 66.0f);
  const std::uint32_t uiPage = plUiMath::Max(1u, static_cast<std::uint32_t>(list.height / fRowH) - 1u);
  const std::uint32_t uiLast = matches.empty() ? 0u : matches.size() - 1u;

  std::uint32_t uiRun = plUiInvalidIndex;
  bool bKeyMoved = false;
  if (ref_ui.IsKeyboardLayer())
  {
    std::uint32_t& sel = ref_state.m_uiSelected;
    if (input.WasKeyPressed(plUiKey::Down))
      sel = sel < uiLast ? sel + 1 : sel, bKeyMoved = true;
    if (input.WasKeyPressed(plUiKey::Up))
      sel = sel > 0 ? sel - 1 : 0, bKeyMoved = true;
    if (input.WasKeyPressed(plUiKey::PageDown))
      sel = plUiMath::Min(sel + uiPage, uiLast), bKeyMoved = true;
    if (input.WasKeyPressed(plUiKey::PageUp))
      sel = sel > uiPage ? sel - uiPage : 0, bKeyMoved = true;
  }
  ref_state.m_uiSelected = plUiMath::Min(ref_state.m_uiSelected, uiLast);

  if (ref_ui.IsKeyboardLayer() && input.WasKeyPressed(plUiKey::Enter, false) && !matches.empty() && commands[matches[ref_state.m_uiSelected]].m_bEnabled)
    uiRun = matches[ref_state.m_uiSelected];

  if (bKeyMoved)
    plUiContext::ScrollToMakeVisible(ref_state.m_fScroll, list.height, ref_state.m_uiSelected * fRowH, fRowH);

  // The matches are a list box the query field controls; the selected match is what screen readers read as focused.
  ref_ui.BeginAccessGroup(plUiContext::MakeSubId(id, "##matches"), plUiAccessRole::ListBox, list, "Commands")
    .Owner(queryId)
    .RowCount(static_cast<std::int32_t>(matches.size()), -1);

  const float fTop = ref_ui.BeginScrollArea(plUiContext::MakeSubId(id, "##list"), list, matches.size() * fRowH, ref_state.m_fScroll, {.m_bFrame = false}).y;
  const plUiRect view = ref_ui.GetScrollViewRect();

  // Hovering selects a row only when the mouse moves, so a resting mouse does not undo keyboard moves.
  const bool bMouseMoved = !input.m_vMousePos.IsEqual(ref_state.m_vLastMouse, 0.5f);
  ref_state.m_vLastMouse = input.m_vMousePos;
  for (std::uint32_t i = 0; i < matches.size(); ++i)
  {
    const plUiRect row(list.x, fTop + i * fRowH, view.width, fRowH);
    if (row.Bottom() < view.y || row.y > view.Bottom())
      continue;

    const plUiCommand& command = commands[matches[i]];
    const plUiId rowId = plUiContext::MakeSubId(id, command.m_sLabel);
    bool bHovered = false;
    const bool bClicked = ref_ui.ButtonBehavior(rowId, row, &bHovered);

    ref_ui.Access(rowId, plUiAccessRole::ListItem, row)
      .Name(command.m_sLabel)
      .Description(command.m_sDetail)
      .Shortcut(command.m_sShortcut)
      .PosInSet(i + 1, matches.size())
      .Selected(i == ref_state.m_uiSelected)
      .Disabled(!command.m_bEnabled)
      .Actions(plUiAccessAction::Select | (command.m_bEnabled ? plUiAccessAction::Press : 0u));
    if (i == ref_state.m_uiSelected && ref_ui.HasFocus(queryId))
      ref_ui.SetAccessFocus(rowId);
    if (bHovered && bMouseMoved)
      ref_state.m_uiSelected = i;
    if (bClicked && command.m_bEnabled)
      uiRun = matches[i];

    if (i == ref_state.m_uiSelected)
      ref_ui.GetBuilder().AddRect(row, theme.m_RowHover, plUiTheme::Slant(6.0f));

    const plUiColor8 ink = command.m_bEnabled ? theme.m_Text : theme.m_TextFaint;
    float x = row.x + 12.0f;
    if (!command.m_sIconPath.empty())
    {
      ref_ui.GetBuilder().AddPath(command.m_sIconPath, plUiRect(x, row.y + (fRowH - 14.0f) * 0.5f, 14.0f, 14.0f), command.m_bEnabled ? theme.m_TextDim : theme.m_TextFaint);
      x += 24.0f;
    }

    float fRight = row.Right() - 12.0f;
    if (!command.m_sShortcut.empty())
    {
      fRight -= ref_ui.MeasureKeyHint(command.m_sShortcut);
      ref_ui.KeyHint(fRight, row.y + fRowH * 0.5f, command.m_sShortcut);
      fRight -= 12.0f;
    }

    if (!command.m_sDetail.empty())
    {
      const float fDetail = ref_ui.MeasureTextWidth(plUiFontSlot::Body, command.m_sDetail, 12.0f);
      ref_ui.Label(plUiFontSlot::Body, plUiRect(fRight - fDetail, row.y, fDetail + 2.0f, fRowH), command.m_sDetail, 12.0f, theme.m_TextFaint);
      fRight -= fDetail + 12.0f;
    }

    plUiString sLabel;
    ref_ui.ElideText(plUiFontSlot::Body, command.m_sLabel, 14.0f, plUiMath::Max(0.0f, fRight - x), sLabel);
    ref_ui.Label(plUiFontSlot::Body, plUiRect(x, row.y, fRight - x, fRowH), sLabel, 14.0f, ink);
  }

  if (matches.empty())
  {
    const plUiRect nothing(list.x + 12.0f, list.y, list.width - 24.0f, fRowH);
    ref_ui.Label(plUiFontSlot::Body, nothing, "Nothing matches.", 13.0f, theme.m_TextDim);
    ref_ui.Access(plUiContext::MakeSubId(id, "##nothing"), plUiAccessRole::Status, nothing).Name("Nothing matches.").Live(plUiAccessLive::Polite);
  }
  ref_ui.EndScrollArea();
  ref_ui.EndAccessGroup();

  ref_ui.EndModal();

  if (uiRun != plUiInvalidIndex)
  {
    ref_state.m_bOpen = false;
    ref_ui.ClosePopup(id);
  }

  return uiRun;
}

bool plUiCommandPalette::Draw(plUiContext& ref_ui, plUiId id, plUiActionRegistry& ref_actions, plUiCommandPaletteState& ref_state, const plUiCommandPaletteOptions& options)
{
  plUiArray<plUiCommand> commands;
  plUiArray<plUiString> shortcuts;
  commands.reserve(ref_actions.GetCount());
  shortcuts.resize(ref_actions.GetCount());

  plUiString sShortcut;
  for (std::uint32_t i = 0; i < ref_actions.GetCount(); ++i)
  {
    const plUiAction& action = ref_actions.GetAction(i);
    action.m_Shortcut.Format(sShortcut);
    shortcuts[i] = sShortcut;

    plUiCommand& command = commands.emplace_back();
    command.m_sLabel = action.m_sLabel;
    command.m_sShortcut = shortcuts[i];
    command.m_bEnabled = action.m_bEnabled;
  }

  const std::uint32_t uiChosen = Draw(ref_ui, id, plUiSpan<const plUiCommand>(commands), ref_state, options);
  return uiChosen != plUiInvalidIndex && ref_actions.GetAction(uiChosen).Trigger();
}
