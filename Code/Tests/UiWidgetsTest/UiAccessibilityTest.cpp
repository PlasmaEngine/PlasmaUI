// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiWidgetsTest/UiWidgetsTestPCH.h>

#include <UiWidgets/UiAccessibility.h>
#include <UiWidgetsTest/UiWidgetsTestHarness.h>

#include <thread>

// The accessibility tree: building, Dump(), the diff between frames and plUiContext's access calls.

namespace
{
  const plUiRect kView(0, 0, 800, 600);

  std::uint32_t CountEvents(const plUiAccessFrame& frame, plUiAccessEventType type)
  {
    std::uint32_t n = 0;
    for (const plUiAccessEvent& e : frame.GetEvents())
      n += e.m_Type == type ? 1 : 0;
    return n;
  }

  const plUiAccessEvent* FindEvent(const plUiAccessFrame& frame, plUiAccessEventType type, plUiId id)
  {
    for (const plUiAccessEvent& e : frame.GetEvents())
    {
      if (e.m_Type == type && e.m_Id == id)
        return &e;
    }
    return nullptr;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeDump)
{
  plUiAccessTree tree;
  tree.Begin("Demo", kView);
  {
    plUiAccessBuilder group = tree.Add(10, plUiAccessRole::Group, plUiRect(0, 0, 400, 300));
    group.Name("Controls");
    tree.PushParent(group.GetIndex());
    tree.Add(11, plUiAccessRole::Button, plUiRect(10, 10, 80, 28)).Name("Build").Focusable().Actions(plUiAccessAction::Press).Shortcut("Ctrl+B");
    tree.Add(12, plUiAccessRole::Switch, plUiRect(10, 50, 80, 28)).Name("Wrap lines").Focusable().Checked(true).Actions(plUiAccessAction::Toggle);
    tree.Add(13, plUiAccessRole::Slider, plUiRect(10, 90, 200, 28))
      .Name("Volume")
      .Value("40 %")
      .Range(40, 0, 100, 1)
      .Actions(plUiAccessAction::Increment | plUiAccessAction::Decrement | plUiAccessAction::SetValue);
    tree.Add(14, plUiAccessRole::TextField, plUiRect(10, 130, 200, 28)).Name("Search").Text("lay", 3, 1, 3).Focusable();
    tree.Add(15, plUiAccessRole::Tab, plUiRect(10, 170, 60, 28)).Name("Controls").Selected().PosInSet(1, 9);
    tree.PopParent();
  }
  tree.Add(20, plUiAccessRole::Status, plUiRect(500, 500, 200, 40)).Name("Saved").Live(plUiAccessLive::Polite);
  tree.SetFocus(11);
  tree.End();

  const plUiAccessFrame& frame = tree.GetPublished();
  PLUI_TEST_INT(frame.GetCount(), 8);
  PLUI_TEST_INT(frame.GetFocusId(), 11);

  plUiString s;
  frame.Dump(s);
  PLUI_TEST_STRING(s, "Window \"Demo\"\n"
                    "  Group \"Controls\"\n"
                    "    Button \"Build\" [focusable,focused] shortcut=\"Ctrl+B\" {press}\n"
                    "    Switch \"Wrap lines\" [focusable,checked,checkable] {toggle}\n"
                    "    Slider \"Volume\" value=\"40 %\" 40 [0..100 step 1] {increment,decrement,setvalue}\n"
                    "    TextField \"Search\" value=\"lay\" caret=3 sel=1..3 [focusable,editable]\n"
                    "    Tab \"Controls\" [selected] 1/9\n"
                    "  Status \"Saved\" live=polite\n");

  // Links: the group has five children in order.
  const plUiAccessNode* pGroup = frame.Find(10);
  PLUI_TEST_BOOL(pGroup != nullptr);
  PLUI_TEST_INT(pGroup->m_uiChildCount, 5);
  PLUI_TEST_INT(frame.GetNode(pGroup->m_uiFirstChild).m_Id, 11);
  PLUI_TEST_INT(frame.GetNode(pGroup->m_uiLastChild).m_Id, 15);
  PLUI_TEST_INT(frame.Find(12)->m_ParentId, 10);
  PLUI_TEST_INT(frame.Find(20)->m_ParentId, plUiAccessTree::kRootId);

  // The first frame reports only the root as added.
  PLUI_TEST_INT(CountEvents(frame, plUiAccessEventType::Added), 1);
  PLUI_TEST_BOOL(FindEvent(frame, plUiAccessEventType::Added, plUiAccessTree::kRootId) != nullptr);
  PLUI_TEST_INT(CountEvents(frame, plUiAccessEventType::Announcement), 0);

  // Numbers that are not whole keep up to three decimals.
  plUiAccessNode n;
  n.m_Role = plUiAccessRole::ProgressBar;
  n.m_bHasRange = true;
  n.m_fValue = 0.25;
  n.m_fMax = 1.0;
  s.clear();
  plUiAccessFrame::DumpNode(n, s, true);
  PLUI_TEST_STRING(s, "ProgressBar 0.25 [0..1] @0,0,0,0");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeDiff)
{
  plUiAccessTree tree;

  auto build = [&](bool bChecked, bool bWithPanel, float fButtonX, plUiId focus, plUiStringView sToast)
  {
    tree.Begin("Demo", kView);
    tree.Add(1, plUiAccessRole::Button, plUiRect(fButtonX, 0, 80, 28)).Name("Run");
    tree.Add(2, plUiAccessRole::CheckBox, plUiRect(0, 40, 80, 28)).Name("Verbose").Checked(bChecked);
    if (bWithPanel)
    {
      plUiAccessBuilder panel = tree.Add(3, plUiAccessRole::Group, plUiRect(0, 80, 200, 200));
      panel.Name("Panel");
      tree.PushParent(panel.GetIndex());
      tree.Add(4, plUiAccessRole::Text, plUiRect(0, 80, 200, 20)).Name("Inside");
      tree.Add(5, plUiAccessRole::Button, plUiRect(0, 100, 200, 20)).Name("Also inside");
      tree.PopParent();
    }
    tree.Add(6, plUiAccessRole::Status, plUiRect(0, 500, 200, 40)).Name(sToast).Live(plUiAccessLive::Polite);
    tree.SetFocus(focus);
    tree.End();
  };

  build(false, false, 0, 1, "Ready");

  // Nothing changed: no events.
  build(false, false, 0, 1, "Ready");
  PLUI_TEST_INT(tree.GetPublished().GetEvents().size(), 0);

  // A checkbox flips: one Changed with States.
  build(true, false, 0, 1, "Ready");
  {
    const plUiAccessFrame& f = tree.GetPublished();
    PLUI_TEST_INT(f.GetEvents().size(), 1);
    const plUiAccessEvent* e = FindEvent(f, plUiAccessEventType::Changed, 2);
    PLUI_TEST_BOOL(e != nullptr && e->m_uiChanges == plUiAccessChange::States);
  }

  // A panel with two children appears: one Added for the panel, the root's children changed.
  build(true, true, 0, 1, "Ready");
  {
    const plUiAccessFrame& f = tree.GetPublished();
    PLUI_TEST_INT(CountEvents(f, plUiAccessEventType::Added), 1);
    const plUiAccessEvent* e = FindEvent(f, plUiAccessEventType::Added, 3);
    PLUI_TEST_BOOL(e != nullptr && e->m_ParentId == plUiAccessTree::kRootId);
    const plUiAccessEvent* r = FindEvent(f, plUiAccessEventType::Changed, plUiAccessTree::kRootId);
    PLUI_TEST_BOOL(r != nullptr && (r->m_uiChanges & plUiAccessChange::Children) != 0);
  }

  // It goes again: one Removed for the panel only.
  build(true, false, 0, 1, "Ready");
  {
    const plUiAccessFrame& f = tree.GetPublished();
    PLUI_TEST_INT(CountEvents(f, plUiAccessEventType::Removed), 1);
    PLUI_TEST_BOOL(FindEvent(f, plUiAccessEventType::Removed, 3) != nullptr);
  }

  // The button moves (bounds only) and the focus moves to the checkbox.
  build(true, false, 10, 2, "Ready");
  {
    const plUiAccessFrame& f = tree.GetPublished();
    const plUiAccessEvent* e = FindEvent(f, plUiAccessEventType::Changed, 1);
    // The button lost the focus too, so its states changed as well as its bounds.
    PLUI_TEST_BOOL(e != nullptr && e->m_uiChanges == (plUiAccessChange::Bounds | plUiAccessChange::States));
    PLUI_TEST_BOOL(FindEvent(f, plUiAccessEventType::FocusChanged, 2) != nullptr);
    PLUI_TEST_BOOL(f.Find(2)->HasState(plUiAccessState::Focused));
    PLUI_TEST_BOOL(!f.Find(1)->HasState(plUiAccessState::Focused));
  }

  // The live region's text changes: it is announced.
  build(true, false, 10, 2, "Saved settings");
  {
    const plUiAccessFrame& f = tree.GetPublished();
    const plUiAccessEvent* e = FindEvent(f, plUiAccessEventType::Announcement, 6);
    PLUI_TEST_BOOL(e != nullptr);
    PLUI_TEST_STRING(e->m_sText, "Saved settings");
    PLUI_TEST_BOOL(e->m_Live == plUiAccessLive::Polite);
  }

  // Announce() adds an event without a node; it comes after the diff's events.
  tree.Begin("Demo", kView);
  tree.Add(1, plUiAccessRole::Button, plUiRect(10, 0, 80, 28)).Name("Run");
  tree.Announce("Build finished", plUiAccessLive::Assertive);
  tree.End();
  {
    const plUiAccessFrame& f = tree.GetPublished();
    const plUiAccessEvent& last = f.GetEvents()[f.GetEvents().size() - 1];
    PLUI_TEST_BOOL(last.m_Type == plUiAccessEventType::Announcement && last.m_Id == 0);
    PLUI_TEST_STRING(last.m_sText, "Build finished");
    PLUI_TEST_BOOL(last.m_Live == plUiAccessLive::Assertive);
    PLUI_TEST_BOOL(FindEvent(f, plUiAccessEventType::Removed, 2) != nullptr);
    PLUI_TEST_BOOL(FindEvent(f, plUiAccessEventType::FocusChanged, 0) != nullptr);
  }

  // Reset() forgets the tree: the next frame adds the root again.
  tree.Reset();
  build(false, false, 0, 1, "Ready");
  PLUI_TEST_BOOL(FindEvent(tree.GetPublished(), plUiAccessEventType::Added, plUiAccessTree::kRootId) != nullptr);
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeDuplicateIdsAndStrings)
{
  plUiAccessTree tree;
  tree.Begin("Demo", kView);
  tree.Add(7, plUiAccessRole::Button, plUiRect(0, 0, 10, 10)).Name("First");
  tree.Add(7, plUiAccessRole::Button, plUiRect(0, 20, 10, 10)).Name("Second");

  // Many strings grow the arena; views must stay valid once the frame is published.
  plUiString sName;
  for (std::uint32_t i = 0; i < 200; ++i)
  {
    sName = plUiString8::Format("Item number {} with a long enough name to fill the arena", i);
    tree.Add(100 + i, plUiAccessRole::ListItem, plUiRect(0, 40.0f + i, 10, 10)).Name(sName).Description(sName);
  }
  tree.End();

  const plUiAccessFrame& f = tree.GetPublished();
  PLUI_TEST_INT(tree.GetDuplicateIdCount(), 1);
  PLUI_TEST_INT(f.GetCount(), 203);
  PLUI_TEST_STRING(f.Find(7)->m_sName, "First");
  PLUI_TEST_STRING(f.GetNode(2).m_sName, "Second");
  PLUI_TEST_BOOL(f.GetNode(2).m_Id != 7);
  PLUI_TEST_STRING(f.Find(299)->m_sName, "Item number 199 with a long enough name to fill the arena");
  PLUI_TEST_STRING(f.Find(100)->m_sDescription, "Item number 0 with a long enough name to fill the arena");

  PLUI_TEST_STRING(plUiAccessState::GetName(plUiAccessState::Checked), "checked");
  PLUI_TEST_BOOL(plUiAccessState::GetName(plUiAccessState::Checked | plUiAccessState::Focused).empty());
  PLUI_TEST_BOOL(plUiAccessAction::GetName(0).empty());
  PLUI_TEST_STRING(plUiAccessAction::GetName(plUiAccessAction::Dismiss), "dismiss");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessContextCalls)
{
  plUiWidgetsTestHarness h;
  plUiContext& ui = h.Ui();

  // Off by default: the calls do nothing and no tree is published.
  h.Frame([&](plUiContext& c)
    {
      plUiAccessBuilder b = c.Access(1, plUiAccessRole::Button, plUiRect(0, 0, 10, 10));
      PLUI_TEST_BOOL(!b.IsActive());
      b.Name("Ignored").Checked(true);
      c.BeginAccessGroup(2, plUiAccessRole::Group, plUiRect(0, 0, 10, 10), "Group");
      c.EndAccessGroup();
    });
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().IsEmpty());

  ui.SetAccessibilityEnabled(true);
  ui.SetAccessibilityName("Harness");

  auto frame = [&](plUiContext& c)
  {
    c.BeginAccessGroup(c.GetId("panel"), plUiAccessRole::Group, plUiRect(0, 0, 400, 300), "Panel");
    c.SetNextAccessName("Run build");
    c.SetNextAccessDescription("Builds the project");
    c.Access(c.GetId("run"), plUiAccessRole::Button, plUiRect(10, 10, 28, 28)).Name("play icon").Actions(plUiAccessAction::Press);

    // Clipped away by a scroll area's clip: offscreen.
    c.PushHitClip(plUiRect(0, 0, 100, 100));
    c.Access(c.GetId("far"), plUiAccessRole::Text, plUiRect(0, 200, 50, 20)).Name("Far");
    c.Access(c.GetId("near"), plUiAccessRole::Text, plUiRect(0, 50, 50, 20)).Name("Near");
    c.PopHitClip();
    c.EndAccessGroup();

    c.SetFocus(c.GetId("run"));
  };
  h.Frame(frame);

  plUiString s;
  ui.GetAccessTree().GetPublished().Dump(s);
  PLUI_TEST_STRING(s, "Window \"Harness\"\n"
                    "  Group \"Panel\"\n"
                    "    Button \"Run build\" desc=\"Builds the project\" [focused] {press}\n"
                    "    Text \"Far\" [offscreen]\n"
                    "    Text \"Near\"\n");
  PLUI_TEST_FLOAT(ui.GetAccessTree().GetPublished().GetRoot()->m_Bounds.width, 800.0f, 0.0f);

  // The same frame again: stable ids, no events.
  h.Frame(frame);
  PLUI_TEST_INT(ui.GetAccessTree().GetPublished().GetEvents().size(), 0);

  // Announce() reaches the published frame.
  h.Frame([&](plUiContext& c)
    {
      frame(c);
      c.Announce("Done");
    });
  PLUI_TEST_INT(CountEvents(ui.GetAccessTree().GetPublished(), plUiAccessEventType::Announcement), 1);

  // Turning it off forgets the tree.
  ui.SetAccessibilityEnabled(false);
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().IsEmpty());
  h.Frame(frame);
  PLUI_TEST_BOOL(ui.GetAccessTree().GetPublished().IsEmpty());
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeJson)
{
  plUiAccessTree tree;
  tree.Begin("Demo", kView);
  const std::uint32_t uiGroup = tree.Add(5, plUiAccessRole::Group, plUiRect(0, 0, 100, 50)).Name("Form").GetIndex();
  tree.PushParent(uiGroup);
  tree.Add(6, plUiAccessRole::Slider, plUiRect(0, 0, 100, 20)).Name("Gain \"dB\"").Value("1.5").Range(1.5, 0, 10, 0.5);
  // The caret after the two-byte letter and the four-byte emoji: 1 + 2 UTF-16 units, at byte 6.
  tree.Add(7, plUiAccessRole::TextField, plUiRect(0, 20, 100, 20)).Text("\xc3\xa9\xf0\x9f\x98\x80x\n", 6, 0, 6).Shortcut("Ctrl+F");
  tree.PopParent();
  tree.SetFocus(7);
  tree.Announce("Saved", plUiAccessLive::Assertive);
  tree.End();

  plUiString sJson;
  tree.GetPublished().WriteJson(sJson);
  PLUI_TEST_STRING(sJson,
    "{\"focus\":7,\"announce\":[[1,\"Saved\"]],\"nodes\":["
    "[4294967295,0,\"Window\",\"Demo\",\"\",\"\",0,0,0,0,800,600,0,0,0,-1,-1,-1,-1,-1,-1,-1,0,null,null,null,\"\",\"\",0],"
    "[5,4294967295,\"Group\",\"Form\",\"\",\"\",0,0,0,0,100,50,0,0,0,-1,-1,-1,-1,-1,-1,-1,0,null,null,null,\"\",\"\",0],"
    "[6,5,\"Slider\",\"Gain \\\"dB\\\"\",\"\",\"1.5\",0,0,0,0,100,20,0,0,0,-1,-1,-1,-1,-1,-1,-1,0,1.5,0,10,\"\",\"\",0],"
    "[7,5,\"TextField\",\"\",\"\",\"\xc3\xa9\xf0\x9f\x98\x80x\\n\",1026,0,0,20,100,20,0,0,0,-1,-1,-1,-1,3,0,3,0,null,null,null,\"\",\"Ctrl+F\",0]]}");
}

PLUI_CREATE_SIMPLE_TEST(UiWidgets, AccessTreeLock)
{
  plUiAccessTree tree;
  auto bOtherThreadCanLock = [&]()
  {
    bool bLocked = false;
    std::thread other([&]()
      {
        bLocked = tree.GetMutex().try_lock();
        if (bLocked)
          tree.GetMutex().unlock();
      });
    other.join();
    return bLocked;
  };

  {
    const auto lock = tree.Lock();
    PLUI_TEST_BOOL(lock.owns_lock());
    PLUI_TEST_BOOL(!bOtherThreadCanLock());

    // The mutex is recursive: the thread that holds it can lock it again.
    const auto inner = tree.Lock();
    PLUI_TEST_BOOL(inner.owns_lock());
  }

  // Released at the end of the scope.
  PLUI_TEST_BOOL(bOtherThreadCanLock());
}
