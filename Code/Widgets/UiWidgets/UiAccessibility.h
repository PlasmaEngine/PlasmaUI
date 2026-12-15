// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiRect.h>
#include <UiBase/UiString.h>
#include <UiBase/UiLock.h>
#include <UiWidgets/UiInput.h>
#include <UiWidgets/UiWidgetsDLL.h>

/// \file
/// The accessibility tree: what screen readers see of the UI. Widgets add a node each frame, keyed by the id they
/// already use, and plUiAccessTree::End() compares the frame with the last one, so platform bridges (UI Automation,
/// ARIA, AT-SPI) get change events instead of a new tree every frame. Nothing here touches a platform.

/// \brief What a node is, as screen readers name it. Bridges map each role to their platform's own.
enum class plUiAccessRole : std::uint8_t
{
  None,
  Window,       ///< the root: the window or canvas the UI is drawn in
  Group,        ///< a set of related nodes, such as a panel or a form section
  Button,
  SplitButton,  ///< a button with a main action and a menu
  Switch,       ///< an on/off toggle
  CheckBox,
  RadioButton,
  RadioGroup,
  Slider,
  SpinButton,   ///< a number field stepped up and down
  ComboBox,     ///< a dropdown: a value that opens a list
  ListBox,
  ListItem,
  TextField,
  Table,
  Row,
  Cell,
  ColumnHeader,
  Tree,
  TreeItem,
  MenuBar,
  Menu,
  MenuItem,
  Separator,
  Dialog,
  AlertDialog,  ///< a dialog that tells the user something urgent, such as a message box
  Tooltip,
  Status,       ///< advisory text such as a toast; usually a polite live region
  Alert,        ///< urgent text such as an error toast; usually an assertive live region
  TabList,
  Tab,
  TabPanel,
  Log,          ///< lines added over time, such as build output
  ProgressBar,
  Link,
  ScrollArea,
  Canvas,       ///< a pannable, zoomable surface such as a node editor
  Image,
  Text,         ///< static text
  Toolbar,
  StatusBar,

  Count
};

/// \brief State bits of a node (plUiAccessNode::m_uiStates).
struct plUiAccessState
{
  enum Enum : std::uint32_t
  {
    None = 0,
    Focusable = PLUI_BIT(0),
    Focused = PLUI_BIT(1),
    Selected = PLUI_BIT(2),
    Checked = PLUI_BIT(3),
    Mixed = PLUI_BIT(4),       ///< partly checked
    Pressed = PLUI_BIT(5),     ///< a latched toggle button
    Expandable = PLUI_BIT(6),
    Expanded = PLUI_BIT(7),
    Disabled = PLUI_BIT(8),
    ReadOnly = PLUI_BIT(9),
    Editable = PLUI_BIT(10),
    Modal = PLUI_BIT(11),
    Multiline = PLUI_BIT(12),
    Multiselectable = PLUI_BIT(13),
    HasPopup = PLUI_BIT(14),
    Busy = PLUI_BIT(15),
    Invalid = PLUI_BIT(16),
    Offscreen = PLUI_BIT(17),  ///< scrolled or clipped out of view
    Checkable = PLUI_BIT(18),  ///< a menu item or button that can be checked, also while it is not

    Count = 19
  };

  /// The name of one state bit, such as "focused". Empty for anything but a single known bit.
  PLUI_WIDGETS_API static plUiStringView GetName(std::uint32_t uiBit);
};

/// \brief What a screen reader can ask a node to do (plUiAccessNode::m_uiActions).
struct plUiAccessAction
{
  enum Enum : std::uint32_t
  {
    None = 0,
    Press = PLUI_BIT(0),            ///< invoke a button, link or menu item
    Toggle = PLUI_BIT(1),           ///< flip a checkbox, switch or toggle button
    Focus = PLUI_BIT(2),
    Increment = PLUI_BIT(3),
    Decrement = PLUI_BIT(4),
    SetValue = PLUI_BIT(5),         ///< set a number or text
    Expand = PLUI_BIT(6),
    Collapse = PLUI_BIT(7),
    Select = PLUI_BIT(8),           ///< select a tab, list item, row or radio
    SetTextSelection = PLUI_BIT(9), ///< move the caret or selection of a text field
    ScrollIntoView = PLUI_BIT(10),
    ShowMenu = PLUI_BIT(11),        ///< open a context menu
    Dismiss = PLUI_BIT(12),         ///< close a dialog, popup or toast

    Count = 13
  };

  /// The name of one action bit, such as "press". Empty for anything but a single known bit.
  PLUI_WIDGETS_API static plUiStringView GetName(std::uint32_t uiBit);
};

/// \brief How a live region's changes are announced.
enum class plUiAccessLive : std::uint8_t
{
  Off,
  Polite,   ///< after the screen reader finishes what it is saying
  Assertive ///< at once, interrupting
};

/// \brief What changed on a node since the last frame (plUiAccessEvent::m_uiChanges).
struct plUiAccessChange
{
  enum Enum : std::uint32_t
  {
    None = 0,
    Role = PLUI_BIT(0),
    Name = PLUI_BIT(1),
    Description = PLUI_BIT(2),
    Value = PLUI_BIT(3),    ///< the text value or the number
    States = PLUI_BIT(4),
    Actions = PLUI_BIT(5),
    Bounds = PLUI_BIT(6),
    Children = PLUI_BIT(7), ///< children were added, removed or reordered
    Caret = PLUI_BIT(8),    ///< a text field's caret or selection
    Other = PLUI_BIT(9)     ///< position in set, level, table cell, live setting, shortcut, owner
  };
};

/// \brief One node of the accessibility tree. String views point into the frame that holds the node.
struct plUiAccessNode
{
  plUiId m_Id = 0;
  plUiId m_ParentId = 0; ///< 0 for the root
  plUiId m_OwnerId = 0;  ///< the widget that opened this popup, menu or tooltip; 0 for none
  plUiAccessRole m_Role = plUiAccessRole::None;
  plUiAccessLive m_Live = plUiAccessLive::Off;
  std::uint32_t m_uiStates = 0;  ///< plUiAccessState bits
  std::uint32_t m_uiActions = 0; ///< plUiAccessAction bits

  plUiStringView m_sName;
  plUiStringView m_sDescription;
  plUiStringView m_sValue;           ///< the value as read out ("40 %", "Release"), or a text field's text
  plUiStringView m_sShortcut;        ///< the keyboard shortcut as people read it, such as "Ctrl+B"
  plUiStringView m_sRoleDescription; ///< a custom role name, such as "node" on a canvas

  bool m_bHasRange = false; ///< m_fValue, m_fMin, m_fMax and m_fStep are set
  double m_fValue = 0.0;
  double m_fMin = 0.0;
  double m_fMax = 0.0;
  double m_fStep = 0.0;

  plUiRect m_Bounds = plUiRect(0, 0, 0, 0); ///< logical pixels, window space

  std::uint32_t m_uiLevel = 0;    ///< depth in a tree, from 1; 0 when not in one
  std::uint32_t m_uiPosInSet = 0; ///< from 1; 0 when not set
  std::uint32_t m_uiSetSize = 0;
  std::int32_t m_iRow = -1; ///< table cell or row index from 0; -1 when not in a table
  std::int32_t m_iCol = -1;
  std::int32_t m_iRowCount = -1; ///< for tables, trees and lists that draw only some rows: all of them
  std::int32_t m_iColCount = -1;

  /// Text fields: the caret and the selection as byte offsets into m_sValue; -1 when not a text field.
  std::int32_t m_iCaret = -1;
  std::int32_t m_iSelStart = -1;
  std::int32_t m_iSelEnd = -1;

  // Links within the frame, as node indices (plUiInvalidIndex for none). Filled by plUiAccessTree::End().
  std::uint32_t m_uiParent = plUiInvalidIndex;
  std::uint32_t m_uiFirstChild = plUiInvalidIndex;
  std::uint32_t m_uiLastChild = plUiInvalidIndex;
  std::uint32_t m_uiNextSibling = plUiInvalidIndex;
  std::uint32_t m_uiPrevSibling = plUiInvalidIndex;
  std::uint32_t m_uiChildCount = 0;

  bool HasState(std::uint32_t uiStates) const { return (m_uiStates & uiStates) != 0; }
  bool HasAction(std::uint32_t uiActions) const { return (m_uiActions & uiActions) != 0; }
};

enum class plUiAccessEventType : std::uint8_t
{
  Added,        ///< a node and its subtree appeared; only the top of an added subtree is reported
  Removed,      ///< a node and its subtree went away; only the top of a removed subtree is reported
  Changed,      ///< m_uiChanges says what
  FocusChanged, ///< m_Id has the focus now, 0 for none
  Announcement  ///< m_sText should be spoken: a live region changed, or the app called Announce()
};

/// \brief One change between two frames.
struct plUiAccessEvent
{
  plUiAccessEventType m_Type = plUiAccessEventType::Changed;
  plUiId m_Id = 0;
  plUiId m_ParentId = 0;    ///< Added and Removed: the parent the node was under
  std::uint32_t m_uiChanges = 0; ///< Changed: plUiAccessChange bits
  plUiAccessLive m_Live = plUiAccessLive::Off;
  plUiStringView m_sText; ///< Announcement: what to say
};

/// \brief One frame of the accessibility tree: its nodes, the focus and the events since the frame before.
class PLUI_WIDGETS_API plUiAccessFrame
{
public:
  std::uint32_t GetCount() const { return static_cast<std::uint32_t>(m_Nodes.size()); }
  bool IsEmpty() const { return m_Nodes.empty(); }
  const plUiAccessNode& GetNode(std::uint32_t uiIndex) const { return m_Nodes[uiIndex]; }
  plUiSpan<const plUiAccessNode> GetNodes() const { return m_Nodes; }

  /// The root node (the window), or nullptr for an empty frame.
  const plUiAccessNode* GetRoot() const { return m_Nodes.empty() ? nullptr : &m_Nodes[0]; }

  /// The index of the node with id, or plUiInvalidIndex.
  std::uint32_t FindIndex(plUiId id) const;
  const plUiAccessNode* Find(plUiId id) const;

  /// The node with the keyboard focus, 0 for none.
  plUiId GetFocusId() const { return m_FocusId; }

  /// What changed since the frame before this one.
  plUiSpan<const plUiAccessEvent> GetEvents() const { return m_Events; }

  /// Counts up with every published frame.
  std::uint64_t GetSerial() const { return m_uiSerial; }

  /// Writes the tree one node per line, indented by depth: role, "name", value, numbers, caret, [states], position,
  /// table cell, live setting, shortcut and {actions}. With bBounds, each line ends with the node's bounds.
  void Dump(plUiString& out_sText, bool bBounds = false) const;

  /// Writes one node as Dump() does, without indentation or a line break.
  static void DumpNode(const plUiAccessNode& node, plUiString& out_sText, bool bBounds = false);

  /// The name of a role as Dump() writes it, such as "Button" or "TabList".
  static plUiStringView GetRoleName(plUiAccessRole role);

  /// Writes the frame as JSON for a bridge written in JavaScript, such as the web page's screen reader mirror:
  /// {"focus":id,"announce":[[assertive,"text"],...],"nodes":[[...],...]}. Nodes come depth first, so a parent is
  /// before its children and siblings are in order. Each node is an array in the order of kJsonFields. Text offsets
  /// are in UTF-16 units, as JavaScript strings count them.
  void WriteJson(plUiString& out_sJson) const;

  /// The fields of a node in WriteJson(), in order.
  static constexpr const char* kJsonFields =
    "id parent role name description value states actions x y width height level posInSet setSize row col rowCount colCount caret selStart "
    "selEnd live valueNow min max roleDescription shortcut owner";

private:
  friend class plUiAccessTree;
  friend class plUiAccessBuilder;

  struct StringRef
  {
    std::uint32_t m_uiOffset = 0;
    std::uint32_t m_uiLength = 0;
  };

  enum StringSlot : std::uint8_t
  {
    SlotName,
    SlotDescription,
    SlotValue,
    SlotShortcut,
    SlotRoleDescription,
    SlotCount
  };

  struct PendingStrings
  {
    StringRef m_Slots[SlotCount];
  };

  void Clear();
  StringRef Store(plUiStringView sText);
  plUiStringView Resolve(const StringRef& ref) const;

  plUiArray<plUiAccessNode> m_Nodes;
  plUiArray<PendingStrings> m_Strings; ///< per node, while building
  plUiArray<StringRef> m_AnnouncementRefs;
  plUiArray<char> m_Arena; ///< every string of the frame; views point here once the frame is finished
  plUiHashMap<plUiId, std::uint32_t> m_Index;
  plUiArray<plUiAccessEvent> m_Events;
  plUiId m_FocusId = 0;
  std::uint64_t m_uiSerial = 0;
};

class plUiAccessTree;

/// \brief Fills one node with chained calls. Does nothing when made for no tree, so widgets can describe themselves
/// unconditionally and pay nothing while accessibility is off.
///
///   ui.Access(id, plUiAccessRole::CheckBox, rect).Name(sLabel).Checked(bChecked).Disabled(bDisabled);
class PLUI_WIDGETS_API plUiAccessBuilder
{
public:
  plUiAccessBuilder() = default;
  plUiAccessBuilder(plUiAccessTree* pTree, std::uint32_t uiIndex, bool bNameLocked = false)
    : m_pTree(pTree)
    , m_uiIndex(uiIndex)
    , m_bNameLocked(bNameLocked)
  {
  }

  /// Whether this builder fills a node; false while accessibility is off.
  bool IsActive() const { return m_pTree != nullptr; }
  std::uint32_t GetIndex() const { return m_uiIndex; }

  /// The node's name. Ignored when the app named the widget with plUiContext::SetNextAccessName().
  plUiAccessBuilder& Name(plUiStringView sName);
  plUiAccessBuilder& Description(plUiStringView sDescription);
  plUiAccessBuilder& Value(plUiStringView sValue);
  plUiAccessBuilder& Shortcut(plUiStringView sShortcut);
  plUiAccessBuilder& RoleDescription(plUiStringView sRoleDescription);

  /// A number between fMin and fMax; Increment and Decrement step by fStep.
  plUiAccessBuilder& Range(double fValue, double fMin, double fMax, double fStep = 0.0);

  /// Sets or clears plUiAccessState bits.
  plUiAccessBuilder& State(std::uint32_t uiStates, bool bOn = true);
  plUiAccessBuilder& Focusable(bool bOn = true) { return State(plUiAccessState::Focusable, bOn); }
  plUiAccessBuilder& Disabled(bool bOn = true) { return State(plUiAccessState::Disabled, bOn); }
  plUiAccessBuilder& Selected(bool bOn = true) { return State(plUiAccessState::Selected, bOn); }

  /// Marks the node checkable and sets whether it is checked.
  plUiAccessBuilder& Checked(bool bOn);

  /// Marks the node expandable and sets whether it is expanded.
  plUiAccessBuilder& Expanded(bool bOn);

  /// Adds plUiAccessAction bits.
  plUiAccessBuilder& Actions(std::uint32_t uiActions);

  plUiAccessBuilder& Live(plUiAccessLive live);
  plUiAccessBuilder& PosInSet(std::uint32_t uiPos, std::uint32_t uiSetSize);
  plUiAccessBuilder& Level(std::uint32_t uiLevel);
  plUiAccessBuilder& Cell(std::int32_t iRow, std::int32_t iCol);
  plUiAccessBuilder& RowCount(std::int32_t iRows, std::int32_t iCols = -1);
  plUiAccessBuilder& Owner(plUiId ownerId);

  /// Text fields: the text, and the caret and selection as byte offsets into it.
  plUiAccessBuilder& Text(plUiStringView sText, std::int32_t iCaret, std::int32_t iSelStart, std::int32_t iSelEnd);

  /// The node to change directly, or nullptr while inactive. String members are set through the calls above.
  plUiAccessNode* GetNode();

private:
  plUiAccessTree* m_pTree = nullptr;
  std::uint32_t m_uiIndex = plUiInvalidIndex;
  bool m_bNameLocked = false;
};

/// \brief An action a screen reader asks of a node, queued with plUiAccessTree::PostRequest() and carried out by the
/// widget the next frame.
struct plUiAccessRequest
{
  plUiId m_Id = 0;
  plUiAccessAction::Enum m_Action = plUiAccessAction::Press;
  plUiString m_sValue;        ///< SetValue: the new value as text
  double m_fValue = 0.0;    ///< SetValue on a node with a range: the new value
  bool m_bHasNumber = false; ///< m_fValue is set
  std::int32_t m_iSelStart = 0;  ///< SetTextSelection: the anchor, in bytes of the node's text
  std::int32_t m_iSelEnd = 0;    ///< SetTextSelection: the caret
};

/// \brief Builds one accessibility frame at a time and publishes it for platform bridges.
///
/// Building happens on the UI thread: Begin(), then Add() for every node (nested with PushParent() and PopParent()),
/// then End(). End() links the nodes, compares them with the last published frame by id, and publishes the new frame
/// with its events. Bridges that answer on other threads hold Lock() while they read GetPublished(); the UI thread
/// may read it without locking.
class PLUI_WIDGETS_API plUiAccessTree
{
public:
  /// The id of the root node.
  static constexpr plUiId kRootId = 0xFFFFFFFFu;

  plUiAccessTree();

  /// Starts a frame with the root window node named sWindowName covering viewport.
  void Begin(plUiStringView sWindowName, const plUiRect& viewport);

  /// Whether a frame is being built.
  bool IsBuilding() const { return m_bBuilding; }

  /// Adds a node under the current parent, or under uiParent (a node index) when given. An id already used this frame
  /// gets the occurrence number mixed in (see GetDuplicateIdCount()). Returns a builder for the new node.
  plUiAccessBuilder Add(plUiId id, plUiAccessRole role, const plUiRect& bounds, std::uint32_t uiParent = plUiInvalidIndex);

  /// Makes node uiIndex the parent of following Add() calls until PopParent().
  void PushParent(std::uint32_t uiIndex);
  void PopParent();

  /// The current parent's node index.
  std::uint32_t GetCurrentParent() const { return m_ParentStack.empty() ? 0 : m_ParentStack.back(); }

  /// The node being built with index uiIndex.
  plUiAccessNode& GetBuildingNode(std::uint32_t uiIndex) { return m_Frames[m_uiBack].m_Nodes[uiIndex]; }

  /// The index of the node with id in the frame being built, or plUiInvalidIndex.
  std::uint32_t FindBuilding(plUiId id) const { return m_Frames[m_uiBack].FindIndex(id); }

  /// The node with the keyboard focus this frame.
  void SetFocus(plUiId id) { m_FocusId = id; }

  /// Something for screen readers to say once, such as "Build finished".
  void Announce(plUiStringView sText, plUiAccessLive live = plUiAccessLive::Polite);

  /// Finishes the frame: links nodes, compares with the last frame and publishes it.
  void End();

  /// The last published frame. Hold Lock() while reading it from a thread other than the UI thread.
  const plUiAccessFrame& GetPublished() const { return m_Frames[1 - m_uiBack]; }

  /// Locks the published frame until the returned lock goes out of scope: `const auto lock = tree.Lock();`.
  [[nodiscard]] std::unique_lock<plUiMutex> Lock() const { return std::unique_lock<plUiMutex>(m_Mutex); }

  /// The mutex Lock() takes, for PLUI_LOCK() together with other mutexes.
  plUiMutex& GetMutex() const { return m_Mutex; }

  /// How many nodes reused an id already added in the same frame, in the last frame built. A widget whose id is not
  /// unique still reads out, but loses its identity between frames.
  std::uint32_t GetDuplicateIdCount() const { return m_uiDuplicates; }

  /// Forgets the published frame, so the next End() reports every node as added.
  void Reset();

  /// Queues an action for the next frame. Safe from any thread; the bridge then asks the host for a redraw, since the
  /// UI thread may be idle. plUiContext::BeginFrame() takes the queue.
  void PostRequest(const plUiAccessRequest& request);

  /// Moves the queued requests to out_requests (replacing its content).
  void TakeRequests(plUiArray<plUiAccessRequest>& out_requests);

private:
  friend class plUiAccessBuilder;

  void SetString(std::uint32_t uiIndex, std::uint8_t uiSlot, plUiStringView sText);
  void Diff(plUiAccessFrame& ref_new, const plUiAccessFrame& old);

  plUiAccessFrame m_Frames[2];
  std::uint32_t m_uiBack = 0;
  plUiSmallArray<std::uint32_t, 16> m_ParentStack;
  plUiId m_FocusId = 0;
  std::uint32_t m_uiDuplicates = 0;
  std::uint64_t m_uiSerial = 0;
  bool m_bBuilding = false;
  mutable plUiMutex m_Mutex;

  plUiMutex m_RequestMutex;
  plUiArray<plUiAccessRequest> m_Requests;
};
