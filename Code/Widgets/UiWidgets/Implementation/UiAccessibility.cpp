// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiHash.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiLock.h>
#include <UiWidgets/UiAccessibility.h>

// The accessibility tree: building a frame, linking it, diffing it against the last published frame, and Dump().

namespace
{
  const char* const kRoleNames[] = {"None", "Window", "Group", "Button", "SplitButton", "Switch", "CheckBox", "RadioButton", "RadioGroup", "Slider",
    "SpinButton", "ComboBox", "ListBox", "ListItem", "TextField", "Table", "Row", "Cell", "ColumnHeader", "Tree", "TreeItem", "MenuBar", "Menu",
    "MenuItem", "Separator", "Dialog", "AlertDialog", "Tooltip", "Status", "Alert", "TabList", "Tab", "TabPanel", "Log", "ProgressBar", "Link",
    "ScrollArea", "Canvas", "Image", "Text", "Toolbar", "StatusBar"};
  static_assert(PLUI_ARRAY_SIZE(kRoleNames) == static_cast<size_t>(plUiAccessRole::Count), "kRoleNames must name every plUiAccessRole.");

  const char* const kStateNames[] = {"focusable", "focused", "selected", "checked", "mixed", "pressed", "expandable", "expanded", "disabled",
    "readonly", "editable", "modal", "multiline", "multiselectable", "haspopup", "busy", "invalid", "offscreen", "checkable"};
  static_assert(PLUI_ARRAY_SIZE(kStateNames) == plUiAccessState::Count, "kStateNames must name every plUiAccessState bit.");

  const char* const kActionNames[] = {"press", "toggle", "focus", "increment", "decrement", "setvalue", "expand", "collapse", "select",
    "settextselection", "scrollintoview", "showmenu", "dismiss"};
  static_assert(PLUI_ARRAY_SIZE(kActionNames) == plUiAccessAction::Count, "kActionNames must name every plUiAccessAction bit.");

  const char* BitName(std::uint32_t uiBit, const char* const* pNames, std::uint32_t uiCount)
  {
    if (uiBit == 0 || (uiBit & (uiBit - 1)) != 0)
      return nullptr;
    const std::uint32_t uiIndex = plUiMath::FirstBitLow(uiBit);
    return uiIndex < uiCount ? pNames[uiIndex] : nullptr;
  }

  void AppendNumber(plUiString& out, double f)
  {
    const double fRounded = plUiMath::Round(f);
    if (plUiMath::Abs(f - fRounded) < 1e-9 && plUiMath::Abs(fRounded) < 1e15)
    {
      plUiString8::AppendFormat(out, "{}", static_cast<std::int64_t>(fRounded));
      return;
    }

    plUiString s;
    s = plUiString8::Format("{:.3f}", f);
    while (s.ends_with("0"))
      s.pop_back();
    if (s.ends_with("."))
      s.pop_back();
    out.append(plUiStringView(s));
  }

  void AppendBits(plUiString& out, std::uint32_t uiBits, const char* const* pNames, std::uint32_t uiCount, const char* szOpen, const char* szClose)
  {
    if (uiBits == 0)
      return;
    out.append(" ").append(szOpen);
    bool bFirst = true;
    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      if ((uiBits & PLUI_BIT(i)) == 0)
        continue;
      if (!bFirst)
        out.append(",");
      out.append(pNames[i]);
      bFirst = false;
    }
    out.append(szClose);
  }

  bool SameRect(const plUiRect& a, const plUiRect& b)
  {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
  }

  /// Whether the children of node a in frame fa have the same ids in the same order as those of node b in frame fb.
  bool SameChildren(const plUiAccessFrame& fa, const plUiAccessNode& a, const plUiAccessFrame& fb, const plUiAccessNode& b)
  {
    if (a.m_uiChildCount != b.m_uiChildCount)
      return false;
    std::uint32_t ia = a.m_uiFirstChild;
    std::uint32_t ib = b.m_uiFirstChild;
    while (ia != plUiInvalidIndex && ib != plUiInvalidIndex)
    {
      if (fa.GetNode(ia).m_Id != fb.GetNode(ib).m_Id)
        return false;
      ia = fa.GetNode(ia).m_uiNextSibling;
      ib = fb.GetNode(ib).m_uiNextSibling;
    }
    return ia == ib;
  }
} // namespace

plUiStringView plUiAccessState::GetName(std::uint32_t uiBit)
{
  const char* szName = BitName(uiBit, kStateNames, Count);
  return szName != nullptr ? plUiStringView(szName) : plUiStringView();
}

plUiStringView plUiAccessAction::GetName(std::uint32_t uiBit)
{
  const char* szName = BitName(uiBit, kActionNames, Count);
  return szName != nullptr ? plUiStringView(szName) : plUiStringView();
}

// --- plUiAccessFrame ---

std::uint32_t plUiAccessFrame::FindIndex(plUiId id) const
{
  const std::uint32_t* pIndex = plUiFind(m_Index, id);
  return pIndex != nullptr ? *pIndex : plUiInvalidIndex;
}

const plUiAccessNode* plUiAccessFrame::Find(plUiId id) const
{
  const std::uint32_t uiIndex = FindIndex(id);
  return uiIndex != plUiInvalidIndex ? &m_Nodes[uiIndex] : nullptr;
}

void plUiAccessFrame::Clear()
{
  m_Nodes.clear();
  m_Strings.clear();
  m_AnnouncementRefs.clear();
  m_Arena.clear();
  m_Index.clear();
  m_Events.clear();
  m_FocusId = 0;
}

plUiAccessFrame::StringRef plUiAccessFrame::Store(plUiStringView sText)
{
  StringRef ref;
  ref.m_uiOffset = m_Arena.size();
  ref.m_uiLength = sText.size();
  if (ref.m_uiLength > 0)
  {
    m_Arena.resize(ref.m_uiOffset + ref.m_uiLength);
    std::copy_n(sText.data(), ref.m_uiLength, m_Arena.data() + ref.m_uiOffset);
  }
  return ref;
}

plUiStringView plUiAccessFrame::Resolve(const StringRef& ref) const
{
  if (ref.m_uiLength == 0)
    return plUiStringView();
  const char* p = m_Arena.data() + ref.m_uiOffset;
  return plUiStringView(p, p + ref.m_uiLength);
}

plUiStringView plUiAccessFrame::GetRoleName(plUiAccessRole role)
{
  const std::uint32_t uiRole = static_cast<std::uint32_t>(role);
  return uiRole < PLUI_ARRAY_SIZE(kRoleNames) ? kRoleNames[uiRole] : "?";
}

void plUiAccessFrame::DumpNode(const plUiAccessNode& node, plUiString& out, bool bBounds)
{
  out.append(GetRoleName(node.m_Role));

  if (!node.m_sName.empty())
    plUiString8::AppendFormat(out, " \"{}\"", node.m_sName);
  if (!node.m_sDescription.empty())
    plUiString8::AppendFormat(out, " desc=\"{}\"", node.m_sDescription);
  if (!node.m_sValue.empty() || node.m_iCaret >= 0)
    plUiString8::AppendFormat(out, " value=\"{}\"", node.m_sValue);

  if (node.m_bHasRange)
  {
    out.append(" ");
    AppendNumber(out, node.m_fValue);
    out.append(" [");
    AppendNumber(out, node.m_fMin);
    out.append("..");
    AppendNumber(out, node.m_fMax);
    if (node.m_fStep != 0.0)
    {
      out.append(" step ");
      AppendNumber(out, node.m_fStep);
    }
    out.append("]");
  }

  if (node.m_iCaret >= 0)
    plUiString8::AppendFormat(out, " caret={} sel={}..{}", node.m_iCaret, node.m_iSelStart, node.m_iSelEnd);

  AppendBits(out, node.m_uiStates, kStateNames, plUiAccessState::Count, "[", "]");

  if (node.m_uiPosInSet > 0)
    plUiString8::AppendFormat(out, " {}/{}", node.m_uiPosInSet, node.m_uiSetSize);
  if (node.m_uiLevel > 0)
    plUiString8::AppendFormat(out, " level={}", node.m_uiLevel);
  if (node.m_iRow >= 0)
    plUiString8::AppendFormat(out, " row={}", node.m_iRow);
  if (node.m_iCol >= 0)
    plUiString8::AppendFormat(out, " col={}", node.m_iCol);
  if (node.m_iRowCount >= 0)
    plUiString8::AppendFormat(out, " rows={}", node.m_iRowCount);
  if (node.m_iColCount >= 0)
    plUiString8::AppendFormat(out, " cols={}", node.m_iColCount);
  if (node.m_Live == plUiAccessLive::Polite)
    out.append(" live=polite");
  else if (node.m_Live == plUiAccessLive::Assertive)
    out.append(" live=assertive");
  if (!node.m_sShortcut.empty())
    plUiString8::AppendFormat(out, " shortcut=\"{}\"", node.m_sShortcut);
  if (!node.m_sRoleDescription.empty())
    plUiString8::AppendFormat(out, " roledesc=\"{}\"", node.m_sRoleDescription);

  AppendBits(out, node.m_uiActions, kActionNames, plUiAccessAction::Count, "{", "}");

  if (bBounds)
    plUiString8::AppendFormat(out, " @{},{},{},{}", node.m_Bounds.x, node.m_Bounds.y, node.m_Bounds.width, node.m_Bounds.height);
}

namespace
{
  void AppendJsonString(plUiString& out, plUiStringView s)
  {
    out.append("\"");
    const char* szRunStart = s.data();
    for (const char* p = s.data(); p < s.data() + s.size(); ++p)
    {
      const unsigned char c = static_cast<unsigned char>(*p);
      if (c != '"' && c != '\\' && c >= 0x20)
        continue;

      out.append(plUiStringView(szRunStart, p));
      if (c == '"')
        out.append("\\\"");
      else if (c == '\\')
        out.append("\\\\");
      else if (c == '\n')
        out.append("\\n");
      else
        plUiString8::AppendFormat(out, "\\u{:04x}", c);
      szRunStart = p + 1;
    }
    out.append(plUiStringView(szRunStart, s.data() + s.size()));
    out.append("\"");
  }

  /// The UTF-16 length of the first iBytes bytes of s: one unit per code point, two for those beyond the BMP.
  std::int32_t Utf16Offset(plUiStringView s, std::int32_t iBytes)
  {
    if (iBytes < 0)
      return -1;
    std::int32_t iUnits = 0;
    const char* pEnd = s.data() + plUiMath::Min(iBytes, static_cast<std::int32_t>(s.size()));
    for (const char* p = s.data(); p < pEnd; ++p)
    {
      const unsigned char c = static_cast<unsigned char>(*p);
      if ((c & 0xC0) != 0x80)
        iUnits += (c >= 0xF0) ? 2 : 1;
    }
    return iUnits;
  }

  void AppendJsonNumber(plUiString& out, double f)
  {
    // JSON has no infinity or NaN.
    if (!plUiMath::IsFinite(f))
      out.append("0");
    else
      AppendNumber(out, f);
  }
} // namespace

void plUiAccessFrame::WriteJson(plUiString& out) const
{
  out.clear();
  out.append("{\"focus\":");
  plUiString8::AppendFormat(out, "{}", m_FocusId);
  out.append(",\"announce\":[");

  bool bFirst = true;
  for (const plUiAccessEvent& e : m_Events)
  {
    if (e.m_Type != plUiAccessEventType::Announcement)
      continue;
    out.append(bFirst ? "[" : ",[");
    out.append(e.m_Live == plUiAccessLive::Assertive ? "1," : "0,");
    AppendJsonString(out, e.m_sText);
    out.append("]");
    bFirst = false;
  }
  out.append("],\"nodes\":[");

  if (!m_Nodes.empty())
  {
    plUiSmallArray<std::uint32_t, 32> stack;
    stack.push_back(0);
    bFirst = true;
    while (!stack.empty())
    {
      const plUiAccessNode& n = m_Nodes[stack.back()];
      stack.pop_back();

      const std::uint32_t uiRole = static_cast<std::uint32_t>(n.m_Role);
      out.append(bFirst ? "[" : ",[");
      bFirst = false;
      plUiString8::AppendFormat(out, "{},{},\"{}\",", n.m_Id, n.m_ParentId, uiRole < PLUI_ARRAY_SIZE(kRoleNames) ? kRoleNames[uiRole] : "None");
      AppendJsonString(out, n.m_sName);
      out.append(",");
      AppendJsonString(out, n.m_sDescription);
      out.append(",");
      AppendJsonString(out, n.m_sValue);
      plUiString8::AppendFormat(out, ",{},{},", n.m_uiStates, n.m_uiActions);
      AppendJsonNumber(out, n.m_Bounds.x);
      out.append(",");
      AppendJsonNumber(out, n.m_Bounds.y);
      out.append(",");
      AppendJsonNumber(out, n.m_Bounds.width);
      out.append(",");
      AppendJsonNumber(out, n.m_Bounds.height);
      plUiString8::AppendFormat(out, ",{},{},{},{},{},{},{},", n.m_uiLevel, n.m_uiPosInSet, n.m_uiSetSize, n.m_iRow, n.m_iCol, n.m_iRowCount, n.m_iColCount);
      plUiString8::AppendFormat(out, "{},{},{},{},", Utf16Offset(n.m_sValue, n.m_iCaret), Utf16Offset(n.m_sValue, n.m_iSelStart), Utf16Offset(n.m_sValue, n.m_iSelEnd), static_cast<std::uint32_t>(n.m_Live));
      if (n.m_bHasRange)
      {
        AppendJsonNumber(out, n.m_fValue);
        out.append(",");
        AppendJsonNumber(out, n.m_fMin);
        out.append(",");
        AppendJsonNumber(out, n.m_fMax);
      }
      else
        out.append("null,null,null");
      out.append(",");
      AppendJsonString(out, n.m_sRoleDescription);
      out.append(",");
      AppendJsonString(out, n.m_sShortcut);
      plUiString8::AppendFormat(out, ",{}]", n.m_OwnerId);

      for (std::uint32_t c = n.m_uiLastChild; c != plUiInvalidIndex; c = m_Nodes[c].m_uiPrevSibling)
        stack.push_back(c);
    }
  }
  out.append("]}");
}

void plUiAccessFrame::Dump(plUiString& out, bool bBounds) const
{
  out.clear();
  if (m_Nodes.empty())
    return;

  // Depth-first from the root, without recursion.
  plUiSmallArray<std::uint32_t, 32> stack;
  plUiSmallArray<std::uint32_t, 32> depth;
  stack.push_back(0);
  depth.push_back(0);
  while (!stack.empty())
  {
    const std::uint32_t i = stack.back();
    const std::uint32_t d = depth.back();
    stack.pop_back();
    depth.pop_back();

    const plUiAccessNode& node = m_Nodes[i];
    for (std::uint32_t k = 0; k < d; ++k)
      out.append("  ");
    DumpNode(node, out, bBounds);
    out.append("\n");

    // Push children in reverse so the first is visited first.
    for (std::uint32_t c = node.m_uiLastChild; c != plUiInvalidIndex; c = m_Nodes[c].m_uiPrevSibling)
    {
      stack.push_back(c);
      depth.push_back(d + 1);
    }
  }
}

// --- plUiAccessBuilder ---

plUiAccessNode* plUiAccessBuilder::GetNode()
{
  return m_pTree != nullptr ? &m_pTree->GetBuildingNode(m_uiIndex) : nullptr;
}

plUiAccessBuilder& plUiAccessBuilder::Name(plUiStringView sName)
{
  if (m_pTree != nullptr && !m_bNameLocked)
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotName, sName);
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Description(plUiStringView sDescription)
{
  if (m_pTree != nullptr)
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotDescription, sDescription);
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Value(plUiStringView sValue)
{
  if (m_pTree != nullptr)
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotValue, sValue);
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Shortcut(plUiStringView sShortcut)
{
  if (m_pTree != nullptr)
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotShortcut, sShortcut);
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::RoleDescription(plUiStringView sRoleDescription)
{
  if (m_pTree != nullptr)
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotRoleDescription, sRoleDescription);
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Range(double fValue, double fMin, double fMax, double fStep)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    pNode->m_bHasRange = true;
    pNode->m_fValue = fValue;
    pNode->m_fMin = fMin;
    pNode->m_fMax = fMax;
    pNode->m_fStep = fStep;
  }
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::State(std::uint32_t uiStates, bool bOn)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    if (bOn)
      pNode->m_uiStates |= uiStates;
    else
      pNode->m_uiStates &= ~uiStates;
  }
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Checked(bool bOn)
{
  State(plUiAccessState::Checkable);
  return State(plUiAccessState::Checked, bOn);
}

plUiAccessBuilder& plUiAccessBuilder::Expanded(bool bOn)
{
  State(plUiAccessState::Expandable);
  return State(plUiAccessState::Expanded, bOn);
}

plUiAccessBuilder& plUiAccessBuilder::Actions(std::uint32_t uiActions)
{
  if (plUiAccessNode* pNode = GetNode())
    pNode->m_uiActions |= uiActions;
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Live(plUiAccessLive live)
{
  if (plUiAccessNode* pNode = GetNode())
    pNode->m_Live = live;
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::PosInSet(std::uint32_t uiPos, std::uint32_t uiSetSize)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    pNode->m_uiPosInSet = uiPos;
    pNode->m_uiSetSize = uiSetSize;
  }
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Level(std::uint32_t uiLevel)
{
  if (plUiAccessNode* pNode = GetNode())
    pNode->m_uiLevel = uiLevel;
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Cell(std::int32_t iRow, std::int32_t iCol)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    pNode->m_iRow = iRow;
    pNode->m_iCol = iCol;
  }
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::RowCount(std::int32_t iRows, std::int32_t iCols)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    pNode->m_iRowCount = iRows;
    pNode->m_iColCount = iCols;
  }
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Owner(plUiId ownerId)
{
  if (plUiAccessNode* pNode = GetNode())
    pNode->m_OwnerId = ownerId;
  return *this;
}

plUiAccessBuilder& plUiAccessBuilder::Text(plUiStringView sText, std::int32_t iCaret, std::int32_t iSelStart, std::int32_t iSelEnd)
{
  if (plUiAccessNode* pNode = GetNode())
  {
    const std::int32_t iLen = static_cast<std::int32_t>(sText.size());
    pNode->m_iCaret = plUiMath::Clamp(iCaret, 0, iLen);
    pNode->m_iSelStart = plUiMath::Clamp(plUiMath::Min(iSelStart, iSelEnd), 0, iLen);
    pNode->m_iSelEnd = plUiMath::Clamp(plUiMath::Max(iSelStart, iSelEnd), 0, iLen);
    pNode->m_uiStates |= plUiAccessState::Editable;
    m_pTree->SetString(m_uiIndex, plUiAccessFrame::SlotValue, sText);
  }
  return *this;
}

// --- plUiAccessTree ---

plUiAccessTree::plUiAccessTree() = default;

void plUiAccessTree::Begin(plUiStringView sWindowName, const plUiRect& viewport)
{
  PLUI_ASSERT(!m_bBuilding, "plUiAccessTree::Begin() called twice without End().");
  plUiAccessFrame& frame = m_Frames[m_uiBack];
  frame.Clear();
  m_ParentStack.clear();
  m_FocusId = 0;
  m_uiDuplicates = 0;
  m_bBuilding = true;

  plUiAccessNode& root = frame.m_Nodes.emplace_back();
  root.m_Id = kRootId;
  root.m_Role = plUiAccessRole::Window;
  root.m_Bounds = viewport;
  frame.m_Strings.emplace_back();
  frame.m_Index.insert_or_assign(kRootId, 0u);
  SetString(0, plUiAccessFrame::SlotName, sWindowName);
}

plUiAccessBuilder plUiAccessTree::Add(plUiId id, plUiAccessRole role, const plUiRect& bounds, std::uint32_t uiParent)
{
  PLUI_ASSERT(m_bBuilding, "plUiAccessTree::Add() outside Begin() and End().");
  plUiAccessFrame& frame = m_Frames[m_uiBack];

  if (id == 0)
    id = 1;
  if (frame.m_Index.contains(id))
  {
    ++m_uiDuplicates;
    std::uint32_t uiOccurrence = 1;
    plUiId mixed = id;
    do
    {
      mixed = plUiHash::XxHash32(&uiOccurrence, sizeof(uiOccurrence), id);
      ++uiOccurrence;
    } while (mixed == 0 || mixed == kRootId || frame.m_Index.contains(mixed));
    id = mixed;
  }

  if (uiParent == plUiInvalidIndex || uiParent >= frame.m_Nodes.size())
    uiParent = GetCurrentParent();

  const std::uint32_t uiIndex = frame.m_Nodes.size();
  plUiAccessNode& node = frame.m_Nodes.emplace_back();
  node.m_Id = id;
  node.m_Role = role;
  node.m_Bounds = bounds;
  node.m_uiParent = uiParent;
  node.m_ParentId = frame.m_Nodes[uiParent].m_Id;
  frame.m_Strings.emplace_back();
  frame.m_Index.insert_or_assign(id, uiIndex);
  return plUiAccessBuilder(this, uiIndex);
}

void plUiAccessTree::PushParent(std::uint32_t uiIndex)
{
  if (uiIndex < m_Frames[m_uiBack].m_Nodes.size())
    m_ParentStack.push_back(uiIndex);
  else
    m_ParentStack.push_back(GetCurrentParent());
}

void plUiAccessTree::PopParent()
{
  PLUI_ASSERT(!m_ParentStack.empty(), "plUiAccessTree::PopParent() without PushParent().");
  if (!m_ParentStack.empty())
    m_ParentStack.pop_back();
}

void plUiAccessTree::SetString(std::uint32_t uiIndex, std::uint8_t uiSlot, plUiStringView sText)
{
  plUiAccessFrame& frame = m_Frames[m_uiBack];
  frame.m_Strings[uiIndex].m_Slots[uiSlot] = frame.Store(sText);
}

void plUiAccessTree::Announce(plUiStringView sText, plUiAccessLive live)
{
  if (!m_bBuilding || sText.empty() || live == plUiAccessLive::Off)
    return;
  plUiAccessFrame& frame = m_Frames[m_uiBack];
  plUiAccessEvent& e = frame.m_Events.emplace_back();
  e.m_Type = plUiAccessEventType::Announcement;
  e.m_Live = live;
  frame.m_AnnouncementRefs.push_back(frame.Store(sText));
}

void plUiAccessTree::End()
{
  PLUI_ASSERT(m_bBuilding, "plUiAccessTree::End() without Begin().");
  m_bBuilding = false;
  PLUI_ASSERT(m_ParentStack.empty(), "plUiAccessTree::End() with parents still pushed.");
  m_ParentStack.clear();

  plUiAccessFrame& frame = m_Frames[m_uiBack];
  const plUiAccessFrame& old = m_Frames[1 - m_uiBack];

  // Link children in the order they were added.
  for (std::uint32_t i = 1; i < frame.m_Nodes.size(); ++i)
  {
    plUiAccessNode& node = frame.m_Nodes[i];
    plUiAccessNode& parent = frame.m_Nodes[node.m_uiParent];
    if (parent.m_uiLastChild == plUiInvalidIndex)
      parent.m_uiFirstChild = i;
    else
    {
      frame.m_Nodes[parent.m_uiLastChild].m_uiNextSibling = i;
      node.m_uiPrevSibling = parent.m_uiLastChild;
    }
    parent.m_uiLastChild = i;
    ++parent.m_uiChildCount;
  }

  // The focus: an id that is not in the tree is no focus a screen reader can follow.
  frame.m_FocusId = frame.m_Index.contains(m_FocusId) ? m_FocusId : 0;
  if (frame.m_FocusId != 0)
    frame.m_Nodes[frame.FindIndex(frame.m_FocusId)].m_uiStates |= plUiAccessState::Focused;

  // Announcements from Announce() are at the start of m_Events; keep them for after the diff.
  plUiSmallArray<plUiAccessEvent, 4> announcements;
  plUiSmallArray<plUiAccessFrame::StringRef, 4> announcementRefs;
  for (std::uint32_t i = 0; i < frame.m_Events.size(); ++i)
  {
    announcements.push_back(frame.m_Events[i]);
    announcementRefs.push_back(frame.m_AnnouncementRefs[i]);
  }
  frame.m_Events.clear();
  frame.m_AnnouncementRefs.clear();

  Diff(frame, old);

  for (std::uint32_t i = 0; i < announcements.size(); ++i)
  {
    frame.m_Events.push_back(announcements[i]);
    frame.m_AnnouncementRefs.push_back(announcementRefs[i]);
  }

  // The arena is complete: point every view into it.
  for (std::uint32_t i = 0; i < frame.m_Nodes.size(); ++i)
  {
    plUiAccessNode& node = frame.m_Nodes[i];
    const plUiAccessFrame::PendingStrings& s = frame.m_Strings[i];
    node.m_sName = frame.Resolve(s.m_Slots[plUiAccessFrame::SlotName]);
    node.m_sDescription = frame.Resolve(s.m_Slots[plUiAccessFrame::SlotDescription]);
    node.m_sValue = frame.Resolve(s.m_Slots[plUiAccessFrame::SlotValue]);
    node.m_sShortcut = frame.Resolve(s.m_Slots[plUiAccessFrame::SlotShortcut]);
    node.m_sRoleDescription = frame.Resolve(s.m_Slots[plUiAccessFrame::SlotRoleDescription]);
  }
  for (std::uint32_t i = 0; i < frame.m_Events.size(); ++i)
    frame.m_Events[i].m_sText = frame.Resolve(frame.m_AnnouncementRefs[i]);

  frame.m_uiSerial = ++m_uiSerial;

  PLUI_LOCK(m_Mutex);
  m_uiBack = 1 - m_uiBack;
}

void plUiAccessTree::Reset()
{
  PLUI_ASSERT(!m_bBuilding, "plUiAccessTree::Reset() while a frame is being built.");
  PLUI_LOCK(m_Mutex);
  m_Frames[0].Clear();
  m_Frames[1].Clear();
}

void plUiAccessTree::PostRequest(const plUiAccessRequest& request)
{
  PLUI_LOCK(m_RequestMutex);
  m_Requests.push_back(request);
}

void plUiAccessTree::TakeRequests(plUiArray<plUiAccessRequest>& out_requests)
{
  out_requests.clear();
  PLUI_LOCK(m_RequestMutex);
  out_requests.swap(m_Requests);
}

void plUiAccessTree::Diff(plUiAccessFrame& frame, const plUiAccessFrame& old)
{
  using Slot = plUiAccessFrame::StringSlot;
  auto str = [&](std::uint32_t i, Slot slot)
  { return frame.Resolve(frame.m_Strings[i].m_Slots[slot]); };

  auto push = [&](plUiAccessEventType type, plUiId id, plUiId parentId, std::uint32_t uiChanges)
  {
    plUiAccessEvent& e = frame.m_Events.emplace_back();
    e.m_Type = type;
    e.m_Id = id;
    e.m_ParentId = parentId;
    e.m_uiChanges = uiChanges;
    frame.m_AnnouncementRefs.emplace_back();
  };

  // Removed: nodes of the old frame missing now, reported at the top of each removed subtree.
  for (std::uint32_t j = 1; j < old.m_Nodes.size(); ++j)
  {
    const plUiAccessNode& o = old.m_Nodes[j];
    if (!frame.m_Index.contains(o.m_Id) && frame.m_Index.contains(o.m_ParentId))
      push(plUiAccessEventType::Removed, o.m_Id, o.m_ParentId, 0);
  }

  // Live regions to announce, collected while comparing: (node index).
  plUiSmallArray<std::uint32_t, 8> liveNodes;

  // Added and changed.
  plUiSmallArray<std::uint32_t, 64> changedNodes;
  plUiSmallArray<std::uint32_t, 64> changedMasks;
  for (std::uint32_t i = 0; i < frame.m_Nodes.size(); ++i)
  {
    const plUiAccessNode& n = frame.m_Nodes[i];
    const std::uint32_t uiOld = old.FindIndex(n.m_Id);
    if (uiOld == plUiInvalidIndex)
    {
      if (i == 0 || old.m_Index.contains(n.m_ParentId))
        push(plUiAccessEventType::Added, n.m_Id, n.m_ParentId, 0);
      if (n.m_Live != plUiAccessLive::Off && !old.m_Nodes.empty())
        liveNodes.push_back(i);
      continue;
    }

    const plUiAccessNode& o = old.m_Nodes[uiOld];
    std::uint32_t uiChanges = 0;
    if (n.m_Role != o.m_Role)
      uiChanges |= plUiAccessChange::Role;
    if (str(i, plUiAccessFrame::SlotName) != o.m_sName)
      uiChanges |= plUiAccessChange::Name;
    if (str(i, plUiAccessFrame::SlotDescription) != o.m_sDescription)
      uiChanges |= plUiAccessChange::Description;
    if (str(i, plUiAccessFrame::SlotValue) != o.m_sValue || n.m_bHasRange != o.m_bHasRange || n.m_fValue != o.m_fValue || n.m_fMin != o.m_fMin ||
        n.m_fMax != o.m_fMax || n.m_fStep != o.m_fStep)
      uiChanges |= plUiAccessChange::Value;
    if (n.m_uiStates != o.m_uiStates)
      uiChanges |= plUiAccessChange::States;
    if (n.m_uiActions != o.m_uiActions)
      uiChanges |= plUiAccessChange::Actions;
    if (!SameRect(n.m_Bounds, o.m_Bounds))
      uiChanges |= plUiAccessChange::Bounds;
    if (!SameChildren(frame, n, old, o))
      uiChanges |= plUiAccessChange::Children;
    if (n.m_iCaret != o.m_iCaret || n.m_iSelStart != o.m_iSelStart || n.m_iSelEnd != o.m_iSelEnd)
      uiChanges |= plUiAccessChange::Caret;
    if (n.m_uiPosInSet != o.m_uiPosInSet || n.m_uiSetSize != o.m_uiSetSize || n.m_uiLevel != o.m_uiLevel || n.m_iRow != o.m_iRow ||
        n.m_iCol != o.m_iCol || n.m_iRowCount != o.m_iRowCount || n.m_iColCount != o.m_iColCount || n.m_Live != o.m_Live ||
        n.m_OwnerId != o.m_OwnerId || str(i, plUiAccessFrame::SlotShortcut) != o.m_sShortcut ||
        str(i, plUiAccessFrame::SlotRoleDescription) != o.m_sRoleDescription)
      uiChanges |= plUiAccessChange::Other;

    if (uiChanges != 0)
    {
      changedNodes.push_back(i);
      changedMasks.push_back(uiChanges);
    }
    if (n.m_Live != plUiAccessLive::Off && (uiChanges & (plUiAccessChange::Name | plUiAccessChange::Value)) != 0)
      liveNodes.push_back(i);
  }

  for (std::uint32_t k = 0; k < changedNodes.size(); ++k)
  {
    const plUiAccessNode& n = frame.m_Nodes[changedNodes[k]];
    push(plUiAccessEventType::Changed, n.m_Id, n.m_ParentId, changedMasks[k]);
  }

  if (frame.m_FocusId != old.m_FocusId)
    push(plUiAccessEventType::FocusChanged, frame.m_FocusId, 0, 0);

  // A live region says its name and value. The text is copied out first: storing it grows the arena it points into.
  plUiString sText;
  for (std::uint32_t i : liveNodes)
  {
    sText = str(i, plUiAccessFrame::SlotName);
    const plUiStringView sValue = str(i, plUiAccessFrame::SlotValue);
    if (!sValue.empty())
    {
      if (!sText.empty())
        sText.append(", ");
      sText.append(sValue);
    }
    if (sText.empty())
      continue;

    const plUiAccessNode& n = frame.m_Nodes[i];
    push(plUiAccessEventType::Announcement, n.m_Id, n.m_ParentId, 0);
    frame.m_Events.back().m_Live = n.m_Live;
    frame.m_AnnouncementRefs.back() = frame.Store(sText);
  }
}
