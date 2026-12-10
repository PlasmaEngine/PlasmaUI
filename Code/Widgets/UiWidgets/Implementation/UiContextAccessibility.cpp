// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgets/UiContext.h>

// plUiContext's side of the accessibility tree: turning it on, starting and finishing a frame of it, and the calls
// widgets and apps use to add nodes.

void plUiContext::SetAccessibilityEnabled(bool bEnabled)
{
  if (m_bAccessEnabled == bEnabled)
    return;
  m_bAccessEnabled = bEnabled;
  if (!bEnabled && !m_AccessTree.IsBuilding())
    m_AccessTree.Reset();
}

void plUiContext::BeginAccessFrame()
{
  m_AccessGroupPushed.clear();
  m_uiAccessFocus = 0;
  m_bHasNextAccessName = false;
  m_sNextAccessName.clear();
  m_sNextAccessDescription.clear();

  if (m_bAccessEnabled && !m_AccessTree.IsBuilding())
    m_AccessTree.Begin(m_sAccessName, m_Viewport);
}

void plUiContext::EndAccessFrame()
{
  PLUI_ASSERT(m_AccessGroupPushed.empty(), "plUiContext::EndFrame() with access groups still open.");
  while (!m_AccessGroupPushed.empty())
    EndAccessGroup();

  if (!m_AccessTree.IsBuilding())
    return;

  const bool bOverride = m_uiAccessFocus != 0 && m_AccessTree.FindBuilding(m_uiAccessFocus) != plUiInvalidIndex;
  m_AccessTree.SetFocus(bOverride ? m_uiAccessFocus : m_uiFocusedInputId);
  m_AccessTree.End();

  if (!m_bAccessEnabled)
    m_AccessTree.Reset();
}

plUiAccessBuilder plUiContext::Access(plUiId id, plUiAccessRole role, const plUiRect& rect)
{
  const bool bNamed = m_bHasNextAccessName;
  m_bHasNextAccessName = false;

  if (!m_AccessTree.IsBuilding())
  {
    m_sNextAccessName.clear();
    m_sNextAccessDescription.clear();
    return plUiAccessBuilder();
  }

  plUiAccessBuilder b = m_AccessTree.Add(id, role, rect);
  if (bNamed)
    b.Name(m_sNextAccessName);
  if (!m_sNextAccessDescription.empty())
    b.Description(m_sNextAccessDescription);
  m_sNextAccessName.clear();
  m_sNextAccessDescription.clear();

  // Outside the clip of the scroll area or popup it is drawn in, it cannot be seen.
  if (!m_HitClipStack.empty())
  {
    const plUiRect& clip = m_HitClipStack.back();
    const bool bOverlaps = rect.x < clip.x + clip.width && rect.x + rect.width > clip.x && rect.y < clip.y + clip.height && rect.y + rect.height > clip.y;
    if (!bOverlaps)
      b.State(plUiAccessState::Offscreen);
  }

  return plUiAccessBuilder(&m_AccessTree, b.GetIndex(), bNamed);
}

plUiAccessBuilder plUiContext::BeginAccessGroup(plUiId id, plUiAccessRole role, const plUiRect& rect, plUiStringView sName)
{
  plUiAccessBuilder b = Access(id, role, rect);
  if (b.IsActive())
  {
    b.Name(sName);
    m_AccessTree.PushParent(b.GetIndex());
  }
  m_AccessGroupPushed.push_back(b.IsActive());
  return b;
}

void plUiContext::EndAccessGroup()
{
  PLUI_ASSERT(!m_AccessGroupPushed.empty(), "plUiContext::EndAccessGroup() without BeginAccessGroup().");
  if (m_AccessGroupPushed.empty())
    return;
  if (m_AccessGroupPushed.back() && m_AccessTree.IsBuilding())
    m_AccessTree.PopParent();
  m_AccessGroupPushed.pop_back();
}

plUiAccessBuilder plUiContext::AccessPressable(plUiId id, plUiAccessRole role, const plUiRect& rect, plUiStringView sName, bool bDisabled)
{
  plUiAccessBuilder b = Access(id, role, rect);
  b.Name(sName).Focusable(!bDisabled).Disabled(bDisabled).Actions(plUiAccessAction::Press | plUiAccessAction::Focus);
  return b;
}

bool plUiContext::PushAccessParent(const plUiAccessBuilder& b)
{
  if (!b.IsActive() || !m_AccessTree.IsBuilding())
    return false;
  m_AccessTree.PushParent(b.GetIndex());
  return true;
}

void plUiContext::PopAccessParent(bool bPushed)
{
  if (bPushed && m_AccessTree.IsBuilding())
    m_AccessTree.PopParent();
}

bool plUiContext::BeginPopupAccess(plUiId id, const plUiRect& rect, bool bModal, bool bHidden)
{
  plUiAccessRole role = m_NextPopupRole;
  const plUiId ownerId = m_NextPopupOwner;
  m_NextPopupRole = plUiAccessRole::Count;
  m_NextPopupOwner = 0;
  if (role == plUiAccessRole::Count)
    role = bModal ? plUiAccessRole::Dialog : plUiAccessRole::Group;

  // A popup not drawn yet (a menu measuring itself) shows up next frame.
  if (role == plUiAccessRole::None || bHidden || !m_AccessTree.IsBuilding())
  {
    m_sNextPopupName.clear();
    return false;
  }

  // Popups hang under the root, whatever opened them; the owner says where they came from.
  plUiAccessBuilder b = m_AccessTree.Add(id, role, rect, 0);
  b.Name(m_sNextPopupName).Owner(ownerId).State(plUiAccessState::Modal, bModal);
  if (role == plUiAccessRole::Dialog || role == plUiAccessRole::AlertDialog)
    b.Actions(plUiAccessAction::Dismiss);
  m_AccessTree.PushParent(b.GetIndex());
  m_sNextPopupName.clear();
  return true;
}

void plUiContext::SetNextAccessName(plUiStringView sName)
{
  m_sNextAccessName = sName;
  m_bHasNextAccessName = true;
}

void plUiContext::SetNextAccessDescription(plUiStringView sDescription)
{
  m_sNextAccessDescription = sDescription;
}

void plUiContext::Announce(plUiStringView sText, plUiAccessLive live)
{
  m_AccessTree.Announce(sText, live);
}

void plUiContext::RouteAccessRequests()
{
  m_AccessTree.TakeRequests(m_AccessRequests);
  if (!m_bAccessEnabled)
  {
    m_AccessRequests.clear();
    return;
  }

  const plUiAccessFrame& frame = m_AccessTree.GetPublished();
  for (std::uint32_t i = 0; i < m_AccessRequests.size();)
  {
    plUiAccessRequest& r = m_AccessRequests[i];
    const plUiAccessNode* pNode = frame.Find(r.m_Id);
    bool bDone = false;

    switch (r.m_Action)
    {
      case plUiAccessAction::Focus:
        // The screen reader moved its focus: the widget takes the keyboard focus and shows its ring.
        SetFocus(r.m_Id);
        m_bFocusVisible = true;
        bDone = true;
        break;

      case plUiAccessAction::Dismiss:
      {
        for (std::uint32_t p = 0; p < m_PopupStack.size(); ++p)
        {
          if (m_PopupStack[p].m_Id == r.m_Id)
          {
            ClosePopupsFrom(p);
            bDone = true;
            break;
          }
        }
        break;
      }

      case plUiAccessAction::Toggle:
        r.m_Action = plUiAccessAction::Press;
        break;

      case plUiAccessAction::Expand:
      case plUiAccessAction::Collapse:
      case plUiAccessAction::ShowMenu:
      {
        const bool bWantOpen = r.m_Action != plUiAccessAction::Collapse;
        if (pNode != nullptr && pNode->HasState(plUiAccessState::Expandable) && pNode->HasState(plUiAccessState::Expanded) == bWantOpen)
          bDone = true; // already so
        else if (pNode == nullptr || pNode->m_Role != plUiAccessRole::TreeItem)
          r.m_Action = plUiAccessAction::Press; // a dropdown, a menu or a split button's chevron opens and closes on a press
        break;
      }

      default:
        break;
    }

    if (bDone)
      m_AccessRequests.erase(m_AccessRequests.begin() + i);
    else
      ++i;
  }

  // The widgets take their requests while they draw; the host draws again so they get the chance.
  if (!m_AccessRequests.empty())
    RequestRedraw(0.0f);
}

bool plUiContext::TakeAccessRequest(plUiId id, std::uint32_t uiActions, plUiAccessRequest& out_request)
{
  for (std::uint32_t i = 0; i < m_AccessRequests.size(); ++i)
  {
    if (m_AccessRequests[i].m_Id == id && (static_cast<std::uint32_t>(m_AccessRequests[i].m_Action) & uiActions) != 0)
    {
      out_request = m_AccessRequests[i];
      m_AccessRequests.erase(m_AccessRequests.begin() + i);
      return true;
    }
  }
  return false;
}

bool plUiContext::TakeAccessAction(plUiId id, std::uint32_t uiActions)
{
  if (m_AccessRequests.empty())
    return false;
  plUiAccessRequest request;
  return TakeAccessRequest(id, uiActions, request);
}
