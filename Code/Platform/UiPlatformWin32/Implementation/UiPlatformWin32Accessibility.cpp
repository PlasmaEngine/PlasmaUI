// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiWindows.h>
#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <atomic>
#include <UiBase/UiLock.h>
#include <UiPlatformWin32/UiPlatformAccessibility.h>

#include <ole2.h>
#include <oleauto.h>

// After the COM headers above.
#include <UIAutomation.h>

// The UI Automation side of the accessibility tree. One provider object per node id answers for that node: it looks
// the node up by id in the published frame on every call, so a provider stays valid while its node comes and goes,
// and reports UIA_E_ELEMENTNOTAVAILABLE while the node is missing or the bridge is detached.

namespace
{
  class Provider;
} // namespace

struct plUiPlatformWin32Accessibility::State
{
  std::atomic<std::int32_t> m_iRefs = 1;
  plUiMutex m_Mutex; ///< guards everything below; taken before the tree's mutex
  HWND m_hWnd = nullptr;
  plUiAccessTree* m_pTree = nullptr;
  plUiFunction<void()> m_OnWake;
  plUiHashMap<plUiId, Provider*> m_Providers; ///< one reference each

  void AddRef() { ++m_iRefs; }
  void Release()
  {
    if (--m_iRefs == 0)
    {
      State* pSelf = this;
      plUiDelete(pSelf);
    }
  }

  /// The cached provider of id, made on first use, with a reference added for the caller.
  Provider* GetProvider(plUiId id);

  /// Queues a request and wakes the owner.
  HRESULT Post(plUiAccessRequest& ref_request);
};

namespace
{
  using State = plUiPlatformWin32Accessibility::State;

  BSTR MakeBstr(plUiStringView sText)
  {
    const std::wstring wide = plUiUtf8::ToWide(sText);
    return ::SysAllocString(wide.c_str());
  }

  long ControlTypeOf(const plUiAccessNode& node)
  {
    switch (node.m_Role)
    {
      case plUiAccessRole::Window:
        return UIA_PaneControlTypeId;
      case plUiAccessRole::Button:
        return UIA_ButtonControlTypeId;
      case plUiAccessRole::SplitButton:
        return UIA_SplitButtonControlTypeId;
      case plUiAccessRole::Switch:
        return UIA_ButtonControlTypeId;
      case plUiAccessRole::CheckBox:
        return UIA_CheckBoxControlTypeId;
      case plUiAccessRole::RadioButton:
        return UIA_RadioButtonControlTypeId;
      case plUiAccessRole::RadioGroup:
        return UIA_GroupControlTypeId;
      case plUiAccessRole::Slider:
        return UIA_SliderControlTypeId;
      case plUiAccessRole::SpinButton:
        return UIA_SpinnerControlTypeId;
      case plUiAccessRole::ComboBox:
        return UIA_ComboBoxControlTypeId;
      case plUiAccessRole::ListBox:
        return UIA_ListControlTypeId;
      case plUiAccessRole::ListItem:
        return UIA_ListItemControlTypeId;
      case plUiAccessRole::TextField:
        return UIA_EditControlTypeId;
      case plUiAccessRole::Table:
        return UIA_TableControlTypeId;
      case plUiAccessRole::Row:
        return UIA_DataItemControlTypeId;
      case plUiAccessRole::Cell:
        return UIA_TextControlTypeId;
      case plUiAccessRole::ColumnHeader:
        return UIA_HeaderItemControlTypeId;
      case plUiAccessRole::Tree:
        return UIA_TreeControlTypeId;
      case plUiAccessRole::TreeItem:
        return UIA_TreeItemControlTypeId;
      case plUiAccessRole::MenuBar:
        return UIA_MenuBarControlTypeId;
      case plUiAccessRole::Menu:
        return UIA_MenuControlTypeId;
      case plUiAccessRole::MenuItem:
        return UIA_MenuItemControlTypeId;
      case plUiAccessRole::Separator:
        return UIA_SeparatorControlTypeId;
      case plUiAccessRole::Dialog:
        return UIA_WindowControlTypeId;
      case plUiAccessRole::AlertDialog:
        return UIA_WindowControlTypeId;
      case plUiAccessRole::Tooltip:
        return UIA_ToolTipControlTypeId;
      case plUiAccessRole::Status:
        return UIA_TextControlTypeId;
      case plUiAccessRole::Alert:
        return UIA_TextControlTypeId;
      case plUiAccessRole::TabList:
        return UIA_TabControlTypeId;
      case plUiAccessRole::Tab:
        return UIA_TabItemControlTypeId;
      case plUiAccessRole::TabPanel:
        return UIA_PaneControlTypeId;
      case plUiAccessRole::Log:
        return UIA_DocumentControlTypeId;
      case plUiAccessRole::ProgressBar:
        return UIA_ProgressBarControlTypeId;
      case plUiAccessRole::Link:
        return UIA_HyperlinkControlTypeId;
      case plUiAccessRole::ScrollArea:
        return UIA_PaneControlTypeId;
      case plUiAccessRole::Canvas:
        return UIA_PaneControlTypeId;
      case plUiAccessRole::Image:
        return UIA_ImageControlTypeId;
      case plUiAccessRole::Text:
        return UIA_TextControlTypeId;
      case plUiAccessRole::Toolbar:
        return UIA_ToolBarControlTypeId;
      case plUiAccessRole::StatusBar:
        return UIA_StatusBarControlTypeId;
      default:
        return UIA_GroupControlTypeId;
    }
  }

  bool IsPassword(const plUiAccessNode& node)
  {
    return node.m_Role == plUiAccessRole::TextField && node.m_sRoleDescription == "password";
  }

  bool HasToggle(const plUiAccessNode& node)
  {
    // A checked radio button is selected, not toggled.
    if (node.m_Role == plUiAccessRole::RadioButton)
      return false;
    return node.HasState(plUiAccessState::Checkable) || node.m_Role == plUiAccessRole::Switch ||
           (node.m_Role == plUiAccessRole::Button && node.HasState(plUiAccessState::Pressed));
  }

  bool HasValue(const plUiAccessNode& node)
  {
    return node.HasAction(plUiAccessAction::SetValue) || node.m_Role == plUiAccessRole::TextField || node.m_Role == plUiAccessRole::ComboBox ||
           node.m_Role == plUiAccessRole::SpinButton;
  }

  bool HasSelectionItem(const plUiAccessNode& node)
  {
    if (HasToggle(node))
      return false;
    return node.HasAction(plUiAccessAction::Select) || node.HasState(plUiAccessState::Selected) || node.m_Role == plUiAccessRole::Tab ||
           node.m_Role == plUiAccessRole::ListItem || node.m_Role == plUiAccessRole::RadioButton;
  }

  bool HasInvoke(const plUiAccessNode& node)
  {
    return node.HasAction(plUiAccessAction::Press) && !HasToggle(node) && !node.HasState(plUiAccessState::Expandable);
  }

  /// Lists, tab bars, radio groups, trees and tables: what holds selection items.
  bool IsSelectionContainer(const plUiAccessNode& node)
  {
    switch (node.m_Role)
    {
      case plUiAccessRole::ListBox:
      case plUiAccessRole::TabList:
      case plUiAccessRole::RadioGroup:
      case plUiAccessRole::Tree:
      case plUiAccessRole::Table:
        return true;
      default:
        return node.HasState(plUiAccessState::Multiselectable);
    }
  }

  bool HasGrid(const plUiAccessNode& node)
  {
    return node.m_Role == plUiAccessRole::Table && node.m_iColCount > 0;
  }

  bool IsGridCell(const plUiAccessNode& node)
  {
    return node.m_Role == plUiAccessRole::Cell && node.m_iRow >= 0 && node.m_iCol >= 0;
  }

  bool HasText(const plUiAccessNode& node)
  {
    return node.m_iCaret >= 0 && (node.m_Role == plUiAccessRole::TextField || node.m_Role == plUiAccessRole::SpinButton);
  }

  const plUiAccessNode* FindAncestor(const plUiAccessFrame& frame, const plUiAccessNode& node, bool (*pred)(const plUiAccessNode&))
  {
    for (std::uint32_t i = node.m_uiParent; i != plUiInvalidIndex; i = frame.GetNode(i).m_uiParent)
    {
      if (pred(frame.GetNode(i)))
        return &frame.GetNode(i);
    }
    return nullptr;
  }

  /// Calls func on every node below node, depth first; func returns whether to go below the node it was given.
  template <typename FUNC>
  void ForEachDescendant(const plUiAccessFrame& frame, const plUiAccessNode& node, const FUNC& func)
  {
    for (std::uint32_t c = node.m_uiFirstChild; c != plUiInvalidIndex; c = frame.GetNode(c).m_uiNextSibling)
    {
      const plUiAccessNode& child = frame.GetNode(c);
      if (func(child))
        ForEachDescendant(frame, child, func);
    }
  }

  /// The UI Automation text pattern of a text field, made per request.
  IUnknown* CreateTextPattern(Provider* pProvider);

  /// Turns logical client pixels into physical screen pixels for the window.
  UiaRect ToScreen(HWND hWnd, const plUiRect& rect)
  {
    float fScale = 1.0f;
    POINT origin = {0, 0};
    if (hWnd != nullptr)
    {
      fScale = static_cast<float>(::GetDpiForWindow(hWnd)) / USER_DEFAULT_SCREEN_DPI;
      ::ClientToScreen(hWnd, &origin);
    }

    UiaRect r;
    r.left = origin.x + rect.x * fScale;
    r.top = origin.y + rect.y * fScale;
    r.width = rect.width * fScale;
    r.height = rect.height * fScale;
    return r;
  }

  plUiVec2 FromScreen(HWND hWnd, double x, double y)
  {
    float fScale = 1.0f;
    POINT p = {static_cast<LONG>(x), static_cast<LONG>(y)};
    if (hWnd != nullptr)
    {
      fScale = static_cast<float>(::GetDpiForWindow(hWnd)) / USER_DEFAULT_SCREEN_DPI;
      ::ScreenToClient(hWnd, &p);
    }
    return plUiVec2(p.x / fScale, p.y / fScale);
  }

  class Provider final : public IRawElementProviderSimple,
                         public IRawElementProviderFragment,
                         public IRawElementProviderFragmentRoot,
                         public IInvokeProvider,
                         public IToggleProvider,
                         public IValueProvider,
                         public IRangeValueProvider,
                         public IExpandCollapseProvider,
                         public ISelectionItemProvider,
                         public IScrollItemProvider,
                         public ISelectionProvider,
                         public IGridProvider,
                         public ITableProvider,
                         public IGridItemProvider,
                         public ITableItemProvider
  {
  public:
    Provider(State* pState, plUiId id)
      : m_pState(pState)
      , m_Id(id)
    {
      m_pState->AddRef();
    }

    ~Provider() { m_pState->Release(); }

    plUiId GetId() const { return m_Id; }

    // --- IUnknown ---

    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_iRefs); }

    ULONG STDMETHODCALLTYPE Release() override
    {
      const std::int32_t iLeft = --m_iRefs;
      if (iLeft == 0)
      {
        Provider* pSelf = this;
        plUiDelete(pSelf);
      }
      return static_cast<ULONG>(iLeft);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
      if (ppv == nullptr)
        return E_POINTER;

      if (riid == __uuidof(IUnknown) || riid == __uuidof(IRawElementProviderSimple))
        *ppv = static_cast<IRawElementProviderSimple*>(this);
      else if (riid == __uuidof(IRawElementProviderFragment))
        *ppv = static_cast<IRawElementProviderFragment*>(this);
      else if (riid == __uuidof(IRawElementProviderFragmentRoot) && m_Id == plUiAccessTree::kRootId)
        *ppv = static_cast<IRawElementProviderFragmentRoot*>(this);
      else if (riid == __uuidof(IInvokeProvider))
        *ppv = static_cast<IInvokeProvider*>(this);
      else if (riid == __uuidof(IToggleProvider))
        *ppv = static_cast<IToggleProvider*>(this);
      else if (riid == __uuidof(IValueProvider))
        *ppv = static_cast<IValueProvider*>(this);
      else if (riid == __uuidof(IRangeValueProvider))
        *ppv = static_cast<IRangeValueProvider*>(this);
      else if (riid == __uuidof(IExpandCollapseProvider))
        *ppv = static_cast<IExpandCollapseProvider*>(this);
      else if (riid == __uuidof(ISelectionItemProvider))
        *ppv = static_cast<ISelectionItemProvider*>(this);
      else if (riid == __uuidof(IScrollItemProvider))
        *ppv = static_cast<IScrollItemProvider*>(this);
      else if (riid == __uuidof(ISelectionProvider))
        *ppv = static_cast<ISelectionProvider*>(this);
      else if (riid == __uuidof(IGridProvider))
        *ppv = static_cast<IGridProvider*>(this);
      else if (riid == __uuidof(ITableProvider))
        *ppv = static_cast<ITableProvider*>(this);
      else if (riid == __uuidof(IGridItemProvider))
        *ppv = static_cast<IGridItemProvider*>(this);
      else if (riid == __uuidof(ITableItemProvider))
        *ppv = static_cast<ITableItemProvider*>(this);
      else
      {
        *ppv = nullptr;
        return E_NOINTERFACE;
      }

      AddRef();
      return S_OK;
    }

    // --- IRawElementProviderSimple ---

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* pRetVal) override
    {
      *pRetVal = ProviderOptions_ServerSideProvider;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID patternId, IUnknown** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          bool bHas = false;
          switch (patternId)
          {
            case UIA_SelectionPatternId: bHas = IsSelectionContainer(node); break;
            case UIA_GridPatternId:
            case UIA_TablePatternId: bHas = HasGrid(node); break;
            case UIA_GridItemPatternId:
            case UIA_TableItemPatternId: bHas = IsGridCell(node) && FindAncestor(frame, node, &HasGrid) != nullptr; break;
            case UIA_TextPatternId:
              if (HasText(node))
                *pRetVal = CreateTextPattern(this);
              return S_OK;
            case UIA_InvokePatternId: bHas = HasInvoke(node); break;
            case UIA_TogglePatternId: bHas = HasToggle(node); break;
            case UIA_ValuePatternId: bHas = HasValue(node); break;
            case UIA_RangeValuePatternId: bHas = node.m_bHasRange; break;
            case UIA_ExpandCollapsePatternId: bHas = node.HasState(plUiAccessState::Expandable); break;
            case UIA_SelectionItemPatternId: bHas = HasSelectionItem(node); break;
            case UIA_ScrollItemPatternId: bHas = node.HasAction(plUiAccessAction::ScrollIntoView); break;
            default: break;
          }

          if (bHas)
          {
            *pRetVal = static_cast<IRawElementProviderSimple*>(this);
            AddRef();
          }
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID propertyId, VARIANT* pRetVal) override
    {
      pRetVal->vt = VT_EMPTY;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          auto setBool = [&](bool b)
          {
            pRetVal->vt = VT_BOOL;
            pRetVal->boolVal = b ? VARIANT_TRUE : VARIANT_FALSE;
          };
          auto setInt = [&](std::int32_t i)
          {
            pRetVal->vt = VT_I4;
            pRetVal->lVal = i;
          };
          auto setString = [&](plUiStringView s)
          {
            pRetVal->vt = VT_BSTR;
            pRetVal->bstrVal = MakeBstr(s);
          };

          switch (propertyId)
          {
            case UIA_ControlTypePropertyId:
              setInt(ControlTypeOf(node));
              break;
            case UIA_NamePropertyId:
              if (!node.m_sName.empty())
                setString(node.m_sName);
              break;
            case UIA_HelpTextPropertyId:
              if (!node.m_sDescription.empty())
                setString(node.m_sDescription);
              break;
            case UIA_LocalizedControlTypePropertyId:
              if (!node.m_sRoleDescription.empty() && !IsPassword(node))
                setString(node.m_sRoleDescription);
              else if (node.m_Role == plUiAccessRole::Switch)
                setString("switch");
              else if (node.m_Role == plUiAccessRole::Log)
                setString("log");
              break;
            case UIA_AcceleratorKeyPropertyId:
              if (!node.m_sShortcut.empty())
                setString(node.m_sShortcut);
              break;
            case UIA_AutomationIdPropertyId:
            {
              plUiString s;
              s = plUiString8::Format("{:08x}", node.m_Id);
              setString(s);
              break;
            }
            case UIA_FrameworkIdPropertyId:
              setString("PlasmaUI");
              break;
            case UIA_IsKeyboardFocusablePropertyId:
              setBool(node.HasState(plUiAccessState::Focusable));
              break;
            case UIA_HasKeyboardFocusPropertyId:
              setBool(frame.GetFocusId() == node.m_Id);
              break;
            case UIA_IsEnabledPropertyId:
              setBool(!node.HasState(plUiAccessState::Disabled));
              break;
            case UIA_IsOffscreenPropertyId:
              setBool(node.HasState(plUiAccessState::Offscreen));
              break;
            case UIA_IsPasswordPropertyId:
              setBool(IsPassword(node));
              break;
            case UIA_IsControlElementPropertyId:
            case UIA_IsContentElementPropertyId:
              setBool(node.m_Role != plUiAccessRole::None);
              break;
            case UIA_IsDialogPropertyId:
              setBool(node.m_Role == plUiAccessRole::Dialog || node.m_Role == plUiAccessRole::AlertDialog);
              break;
            case UIA_PositionInSetPropertyId:
              if (node.m_uiPosInSet > 0)
                setInt(static_cast<std::int32_t>(node.m_uiPosInSet));
              break;
            case UIA_SizeOfSetPropertyId:
              if (node.m_uiSetSize > 0)
                setInt(static_cast<std::int32_t>(node.m_uiSetSize));
              break;
            case UIA_LevelPropertyId:
              if (node.m_uiLevel > 0)
                setInt(static_cast<std::int32_t>(node.m_uiLevel));
              break;
            case UIA_LiveSettingPropertyId:
              if (node.m_Live != plUiAccessLive::Off)
                setInt(node.m_Live == plUiAccessLive::Assertive ? Assertive : Polite);
              break;
            case UIA_ItemStatusPropertyId:
              if (node.HasState(plUiAccessState::Busy))
                setString("busy");
              else if (node.HasState(plUiAccessState::Invalid))
                setString("invalid");
              break;
            default:
              break;
          }
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** pRetVal) override
    {
      *pRetVal = nullptr;
      if (m_Id != plUiAccessTree::kRootId)
        return S_OK;

      PLUI_LOCK(m_pState->m_Mutex);
      if (m_pState->m_hWnd == nullptr)
        return S_OK;
      return ::UiaHostProviderFromHwnd(m_pState->m_hWnd, pRetVal);
    }

    // --- IRawElementProviderFragment ---

    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction, IRawElementProviderFragment** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          std::uint32_t uiTarget = plUiInvalidIndex;
          switch (direction)
          {
            case NavigateDirection_Parent: uiTarget = node.m_uiParent; break;
            case NavigateDirection_NextSibling: uiTarget = node.m_uiNextSibling; break;
            case NavigateDirection_PreviousSibling: uiTarget = node.m_uiPrevSibling; break;
            case NavigateDirection_FirstChild: uiTarget = node.m_uiFirstChild; break;
            case NavigateDirection_LastChild: uiTarget = node.m_uiLastChild; break;
            default: break;
          }

          // The root's parent and siblings are the window's, which UI Automation finds through the host provider.
          const bool bOutOfRoot = node.m_Id == plUiAccessTree::kRootId && direction != NavigateDirection_FirstChild && direction != NavigateDirection_LastChild;
          if (uiTarget == plUiInvalidIndex || bOutOfRoot)
            return S_OK;

          *pRetVal = static_cast<IRawElementProviderFragment*>(m_pState->GetProvider(frame.GetNode(uiTarget).m_Id));
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** pRetVal) override
    {
      *pRetVal = nullptr;

      // The root is the window's own element, which has its runtime id from the HWND.
      if (m_Id == plUiAccessTree::kRootId)
        return S_OK;

      int ids[] = {UiaAppendRuntimeId, static_cast<int>(m_Id)};
      SAFEARRAY* pArray = ::SafeArrayCreateVector(VT_I4, 0, 2);
      if (pArray == nullptr)
        return E_OUTOFMEMORY;
      for (LONG i = 0; i < 2; ++i)
        ::SafeArrayPutElement(pArray, &i, &ids[i]);
      *pRetVal = pArray;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* pRetVal) override
    {
      *pRetVal = {};
      // The root's rectangle is the window's.
      if (m_Id == plUiAccessTree::kRootId)
        return S_OK;

      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = ToScreen(m_pState->m_hWnd, node.m_Bounds);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** pRetVal) override
    {
      *pRetVal = nullptr;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFocus() override { return PostAction(plUiAccessAction::Focus); }

    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** pRetVal) override
    {
      *pRetVal = nullptr;
      PLUI_LOCK(m_pState->m_Mutex);
      if (m_pState->m_pTree == nullptr)
        return UIA_E_ELEMENTNOTAVAILABLE;
      Provider* pRoot = m_pState->GetProvider(plUiAccessTree::kRootId);
      *pRetVal = static_cast<IRawElementProviderFragmentRoot*>(pRoot);
      return S_OK;
    }

    // --- IRawElementProviderFragmentRoot ---

    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& root) -> HRESULT
        {
          // Down from the root, into the last child that contains the point at each level: popups come after the
          // content they cover.
          const plUiVec2 p = FromScreen(m_pState->m_hWnd, x, y);
          const plUiAccessNode* pAt = &root;
          for (;;)
          {
            const plUiAccessNode* pHit = nullptr;
            for (std::uint32_t c = pAt->m_uiFirstChild; c != plUiInvalidIndex; c = frame.GetNode(c).m_uiNextSibling)
            {
              const plUiAccessNode& child = frame.GetNode(c);
              if (!child.HasState(plUiAccessState::Offscreen) && child.m_Bounds.Contains(p))
                pHit = &child;
            }
            if (pHit == nullptr)
              break;
            pAt = pHit;
          }

          *pRetVal = static_cast<IRawElementProviderFragment*>(m_pState->GetProvider(pAt->m_Id));
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode&) -> HRESULT
        {
          const plUiId focusId = frame.GetFocusId();
          if (focusId != 0 && focusId != plUiAccessTree::kRootId && frame.Find(focusId) != nullptr)
            *pRetVal = static_cast<IRawElementProviderFragment*>(m_pState->GetProvider(focusId));
          return S_OK; });
    }

    // --- IInvokeProvider ---

    HRESULT STDMETHODCALLTYPE Invoke() override { return PostAction(plUiAccessAction::Press); }

    // --- IToggleProvider ---

    HRESULT STDMETHODCALLTYPE Toggle() override { return PostAction(plUiAccessAction::Toggle); }

    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* pRetVal) override
    {
      *pRetVal = ToggleState_Off;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          if (node.HasState(plUiAccessState::Mixed))
            *pRetVal = ToggleState_Indeterminate;
          else if (node.HasState(plUiAccessState::Checked | plUiAccessState::Pressed))
            *pRetVal = ToggleState_On;
          return S_OK; });
    }

    // --- IValueProvider and IRangeValueProvider ---

    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR szValue) override
    {
      plUiAccessRequest r;
      r.m_Action = plUiAccessAction::SetValue;
      r.m_sValue = plUiUtf8::FromWide(szValue);
      return Post(r);
    }

    HRESULT STDMETHODCALLTYPE get_Value(BSTR* pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = MakeBstr(node.m_sValue);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* pRetVal) override
    {
      *pRetVal = TRUE;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          // Serves IValueProvider and IRangeValueProvider alike.
          const bool bWritable = node.HasAction(plUiAccessAction::SetValue | plUiAccessAction::Increment) && !node.HasState(plUiAccessState::ReadOnly | plUiAccessState::Disabled);
          *pRetVal = bWritable ? FALSE : TRUE;
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE SetValue(double fValue) override
    {
      plUiAccessRequest r;
      r.m_Action = plUiAccessAction::SetValue;
      r.m_fValue = fValue;
      r.m_bHasNumber = true;
      return Post(r);
    }

    HRESULT STDMETHODCALLTYPE get_Value(double* pRetVal) override { return RangeField(pRetVal, &plUiAccessNode::m_fValue); }
    HRESULT STDMETHODCALLTYPE get_Maximum(double* pRetVal) override { return RangeField(pRetVal, &plUiAccessNode::m_fMax); }
    HRESULT STDMETHODCALLTYPE get_Minimum(double* pRetVal) override { return RangeField(pRetVal, &plUiAccessNode::m_fMin); }
    HRESULT STDMETHODCALLTYPE get_SmallChange(double* pRetVal) override { return RangeField(pRetVal, &plUiAccessNode::m_fStep); }

    HRESULT STDMETHODCALLTYPE get_LargeChange(double* pRetVal) override
    {
      const HRESULT hr = RangeField(pRetVal, &plUiAccessNode::m_fStep);
      *pRetVal *= 10.0;
      return hr;
    }

    // --- IExpandCollapseProvider ---

    HRESULT STDMETHODCALLTYPE Expand() override { return PostAction(plUiAccessAction::Expand); }
    HRESULT STDMETHODCALLTYPE Collapse() override { return PostAction(plUiAccessAction::Collapse); }

    HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState* pRetVal) override
    {
      *pRetVal = ExpandCollapseState_LeafNode;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          if (node.HasState(plUiAccessState::Expandable))
            *pRetVal = node.HasState(plUiAccessState::Expanded) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
          return S_OK; });
    }

    // --- ISelectionItemProvider ---

    HRESULT STDMETHODCALLTYPE Select() override { return PostAction(plUiAccessAction::Select); }
    HRESULT STDMETHODCALLTYPE AddToSelection() override { return PostAction(plUiAccessAction::Select); }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }

    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL* pRetVal) override
    {
      *pRetVal = FALSE;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = node.HasState(plUiAccessState::Selected | plUiAccessState::Checked);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          const plUiAccessNode* pContainer = FindAncestor(frame, node, &IsSelectionContainer);
          if (pContainer == nullptr && node.m_uiParent != plUiInvalidIndex)
            pContainer = &frame.GetNode(node.m_uiParent);
          if (pContainer != nullptr)
            *pRetVal = static_cast<IRawElementProviderSimple*>(m_pState->GetProvider(pContainer->m_Id));
          return S_OK; });
    }

    // --- IScrollItemProvider ---

    HRESULT STDMETHODCALLTYPE ScrollIntoView() override { return PostAction(plUiAccessAction::ScrollIntoView); }

    // --- ISelectionProvider ---

    HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY** pRetVal) override
    {
      return ElementArray(pRetVal, [](const plUiAccessFrame& frame, const plUiAccessNode& node, plUiArray<plUiId>& out_ids)
        {
          // The selected items below this container, not those of a container inside it.
          ForEachDescendant(frame, node, [&](const plUiAccessNode& item) -> bool
            {
              if (HasSelectionItem(item) && item.HasState(plUiAccessState::Selected | plUiAccessState::Checked))
                out_ids.push_back(item.m_Id);
              return !IsSelectionContainer(item); }); });
    }

    HRESULT STDMETHODCALLTYPE get_CanSelectMultiple(BOOL* pRetVal) override
    {
      *pRetVal = FALSE;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = node.HasState(plUiAccessState::Multiselectable);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_IsSelectionRequired(BOOL* pRetVal) override
    {
      *pRetVal = FALSE;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = node.m_Role == plUiAccessRole::TabList || node.m_Role == plUiAccessRole::RadioGroup;
          return S_OK; });
    }

    // --- IGridProvider and ITableProvider ---

    HRESULT STDMETHODCALLTYPE get_RowCount(int* pRetVal) override
    {
      *pRetVal = 0;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = plUiMath::Max(node.m_iRowCount, 0);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_ColumnCount(int* pRetVal) override
    {
      *pRetVal = 0;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = plUiMath::Max(node.m_iColCount, 0);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetItem(int iRow, int iColumn, IRawElementProviderSimple** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          if (iRow < 0 || iColumn < 0 || (node.m_iRowCount >= 0 && iRow >= node.m_iRowCount) || iColumn >= node.m_iColCount)
            return E_INVALIDARG;

          // Only drawn rows are in the tree; a row scrolled away has no cells to give.
          plUiId cellId = 0;
          ForEachDescendant(frame, node, [&](const plUiAccessNode& cell) -> bool
            {
              if (cellId == 0 && IsGridCell(cell) && cell.m_iRow == iRow && cell.m_iCol == iColumn)
                cellId = cell.m_Id;
              return cellId == 0 && !HasGrid(cell); });
          if (cellId != 0)
            *pRetVal = static_cast<IRawElementProviderSimple*>(m_pState->GetProvider(cellId));
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetRowHeaders(SAFEARRAY** pRetVal) override
    {
      return ElementArray(pRetVal, [](const plUiAccessFrame&, const plUiAccessNode&, plUiArray<plUiId>&) {});
    }

    HRESULT STDMETHODCALLTYPE GetColumnHeaders(SAFEARRAY** pRetVal) override
    {
      return ElementArray(pRetVal, [](const plUiAccessFrame& frame, const plUiAccessNode& node, plUiArray<plUiId>& out_ids)
        { CollectColumnHeaders(frame, node, -1, out_ids); });
    }

    HRESULT STDMETHODCALLTYPE get_RowOrColumnMajor(RowOrColumnMajor* pRetVal) override
    {
      *pRetVal = RowOrColumnMajor_RowMajor;
      return S_OK;
    }

    // --- IGridItemProvider and ITableItemProvider ---

    HRESULT STDMETHODCALLTYPE get_Row(int* pRetVal) override
    {
      *pRetVal = 0;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = plUiMath::Max(node.m_iRow, 0);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_Column(int* pRetVal) override
    {
      *pRetVal = 0;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = plUiMath::Max(node.m_iCol, 0);
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE get_RowSpan(int* pRetVal) override
    {
      *pRetVal = 1;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_ColumnSpan(int* pRetVal) override
    {
      *pRetVal = 1;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_ContainingGrid(IRawElementProviderSimple** pRetVal) override
    {
      *pRetVal = nullptr;
      return WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          if (const plUiAccessNode* pGrid = FindAncestor(frame, node, &HasGrid))
            *pRetVal = static_cast<IRawElementProviderSimple*>(m_pState->GetProvider(pGrid->m_Id));
          return S_OK; });
    }

    HRESULT STDMETHODCALLTYPE GetRowHeaderItems(SAFEARRAY** pRetVal) override { return GetRowHeaders(pRetVal); }

    HRESULT STDMETHODCALLTYPE GetColumnHeaderItems(SAFEARRAY** pRetVal) override
    {
      return ElementArray(pRetVal, [](const plUiAccessFrame& frame, const plUiAccessNode& node, plUiArray<plUiId>& out_ids)
        {
          if (const plUiAccessNode* pGrid = FindAncestor(frame, node, &HasGrid))
            CollectColumnHeaders(frame, *pGrid, node.m_iCol, out_ids); });
    }

    // --- Shared with the text pattern ---

    /// Calls func with the published frame and this provider's node, under the locks, or reports the element gone.
    template <typename FUNC>
    HRESULT WithNode(FUNC func)
    {
      PLUI_LOCK(m_pState->m_Mutex);
      if (m_pState->m_pTree == nullptr)
        return UIA_E_ELEMENTNOTAVAILABLE;

      const auto treeLock = m_pState->m_pTree->Lock();
      const plUiAccessFrame& frame = m_pState->m_pTree->GetPublished();
      const plUiAccessNode* pNode = frame.Find(m_Id);
      if (pNode == nullptr)
      {
        // Before the first frame the root still answers, as an empty window.
        if (m_Id != plUiAccessTree::kRootId)
          return UIA_E_ELEMENTNOTAVAILABLE;
        plUiAccessNode empty;
        empty.m_Id = m_Id;
        empty.m_Role = plUiAccessRole::Window;
        return func(frame, empty);
      }
      return func(frame, *pNode);
    }

    HRESULT Post(plUiAccessRequest& ref_request)
    {
      // A disabled element refuses actions, as UI Automation expects.
      const HRESULT hr = WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        { return node.HasState(plUiAccessState::Disabled) ? UIA_E_ELEMENTNOTENABLED : S_OK; });
      if (FAILED(hr))
        return hr;

      ref_request.m_Id = m_Id;
      return m_pState->Post(ref_request);
    }

    /// The window, under the state's lock (WithNode holds it).
    HWND GetWindow() const { return m_pState->m_hWnd; }

  private:
    /// The column headers of a table, all of them or the one of column iCol.
    static void CollectColumnHeaders(const plUiAccessFrame& frame, const plUiAccessNode& table, std::int32_t iCol, plUiArray<plUiId>& out_ids)
    {
      ForEachDescendant(frame, table, [&](const plUiAccessNode& header) -> bool
        {
          if (header.m_Role == plUiAccessRole::ColumnHeader && (iCol < 0 || header.m_iCol == iCol))
            out_ids.push_back(header.m_Id);
          return header.m_Role != plUiAccessRole::Row || header.m_iRow < 0; });
    }

    /// Fills a SAFEARRAY with the providers of the nodes func lists for this node.
    template <typename FUNC>
    HRESULT ElementArray(SAFEARRAY** pRetVal, FUNC func)
    {
      *pRetVal = nullptr;
      plUiArray<plUiId> ids;
      const HRESULT hr = WithNode([&](const plUiAccessFrame& frame, const plUiAccessNode& node) -> HRESULT
        {
          func(frame, node, ids);
          return S_OK; });
      if (FAILED(hr))
        return hr;

      SAFEARRAY* pArray = ::SafeArrayCreateVector(VT_UNKNOWN, 0, ids.size());
      if (pArray == nullptr)
        return E_OUTOFMEMORY;
      for (LONG i = 0; i < static_cast<LONG>(ids.size()); ++i)
      {
        Provider* pItem = m_pState->GetProvider(ids[i]);
        ::SafeArrayPutElement(pArray, &i, static_cast<IRawElementProviderSimple*>(pItem)); // adds its own reference
        pItem->Release();
      }
      *pRetVal = pArray;
      return S_OK;
    }
    HRESULT RangeField(double* pRetVal, double plUiAccessNode::* pField)
    {
      *pRetVal = 0.0;
      return WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
        {
          *pRetVal = node.*pField;
          return S_OK; });
    }

    HRESULT PostAction(plUiAccessAction::Enum action)
    {
      plUiAccessRequest r;
      r.m_Action = action;
      return Post(r);
    }

    std::atomic<std::int32_t> m_iRefs = 1;
    State* m_pState;
    plUiId m_Id;
  };

  // --- Text pattern ---

#define PLUI_RETURN_IF_FAILED(expr) \
  do                                \
  {                                 \
    const HRESULT hr_ = (expr);     \
    if (FAILED(hr_))                \
      return hr_;                   \
  } while (false)

  /// A text field's text as UTF-16, the unit UI Automation counts in, with its selection converted from bytes.
  struct TextSnapshot
  {
    plUiArray<wchar_t> m_Text; ///< no terminator
    std::uint32_t m_uiSelStart = 0;
    std::uint32_t m_uiSelEnd = 0;
    std::uint32_t m_uiCaret = 0;
    bool m_bReadOnly = true;
    UiaRect m_Bounds = {};

    std::uint32_t GetCount() const { return m_Text.size(); }
  };

  std::uint32_t Utf16Length(plUiStringView sText)
  {
    const std::wstring wide = plUiUtf8::ToWide(sText);
    return wide.size();
  }

  std::uint32_t Utf16FromByte(plUiStringView sText, std::int32_t iByte)
  {
    iByte = plUiMath::Clamp(iByte, 0, static_cast<std::int32_t>(sText.size()));
    return Utf16Length(plUiStringView(sText.data(), sText.data() + iByte));
  }

  std::int32_t ByteFromUtf16(const plUiArray<wchar_t>& text, std::uint32_t uiPos)
  {
    plUiArray<wchar_t> prefix;
    prefix.assign(text.begin(), text.begin() + plUiMath::Min(uiPos, static_cast<std::uint32_t>(text.size())));
    prefix.push_back(0);
    const plUiString utf8(plUiUtf8::FromWide(prefix.data()));
    return static_cast<std::int32_t>(utf8.size());
  }

  HRESULT ReadText(Provider* pProvider, TextSnapshot& out_text)
  {
    return pProvider->WithNode([&](const plUiAccessFrame&, const plUiAccessNode& node) -> HRESULT
      {
        const std::wstring wide = plUiUtf8::ToWide(node.m_sValue);
        out_text.m_Text.clear();
        plUiAppend(out_text.m_Text, plUiSpan<const wchar_t>(wide.c_str(), wide.size()));
        out_text.m_uiSelStart = Utf16FromByte(node.m_sValue, node.m_iSelStart);
        out_text.m_uiSelEnd = Utf16FromByte(node.m_sValue, node.m_iSelEnd);
        out_text.m_uiCaret = Utf16FromByte(node.m_sValue, node.m_iCaret);
        out_text.m_bReadOnly = node.HasState(plUiAccessState::ReadOnly | plUiAccessState::Disabled) || !node.HasAction(plUiAccessAction::SetValue);
        out_text.m_Bounds = ToScreen(pProvider->GetWindow(), node.m_Bounds);
        return S_OK; });
  }

  enum class CharClass
  {
    Space,
    Word,
    Punctuation
  };

  CharClass ClassOf(wchar_t c)
  {
    if (::iswspace(c))
      return CharClass::Space;
    if (::iswalnum(c) || c == L'_' || c >= 0x80)
      return CharClass::Word;
    return CharClass::Punctuation;
  }

  /// Whether a unit starts at uiPos. Words start where a run of letters or of punctuation begins, so a word takes the
  /// spaces after it; lines and paragraphs start after a line break; format, page and document are the whole text.
  bool IsBoundary(const plUiArray<wchar_t>& text, TextUnit unit, std::uint32_t uiPos)
  {
    const std::uint32_t uiCount = text.size();
    if (uiPos == 0 || uiPos >= uiCount)
      return true;

    switch (unit)
    {
      case TextUnit_Character:
        return !IS_LOW_SURROGATE(text[uiPos]);
      case TextUnit_Word:
      {
        const CharClass c = ClassOf(text[uiPos]);
        return c != CharClass::Space && (c != ClassOf(text[uiPos - 1]) || text[uiPos - 1] == L'\n');
      }
      case TextUnit_Line:
      case TextUnit_Paragraph:
        return text[uiPos - 1] == L'\n';
      default:
        return false;
    }
  }

  std::uint32_t NextBoundary(const plUiArray<wchar_t>& text, TextUnit unit, std::uint32_t uiPos)
  {
    do
    {
      ++uiPos;
    } while (uiPos < text.size() && !IsBoundary(text, unit, uiPos));
    return plUiMath::Min(uiPos, static_cast<std::uint32_t>(text.size()));
  }

  std::uint32_t PrevBoundary(const plUiArray<wchar_t>& text, TextUnit unit, std::uint32_t uiPos)
  {
    if (uiPos == 0)
      return 0;
    do
    {
      --uiPos;
    } while (uiPos > 0 && !IsBoundary(text, unit, uiPos));
    return uiPos;
  }

  /// Moves uiPos over iCount unit boundaries; returns how many it crossed. bStopBeforeEnd keeps it on the start of a
  /// unit, for ranges that must stay a whole unit.
  int MoveByUnit(const plUiArray<wchar_t>& text, TextUnit unit, int iCount, bool bStopBeforeEnd, std::uint32_t& ref_uiPos)
  {
    int iMoved = 0;
    while (iMoved < iCount && ref_uiPos < text.size())
    {
      const std::uint32_t uiNext = NextBoundary(text, unit, ref_uiPos);
      if (bStopBeforeEnd && uiNext >= text.size())
        break;
      ref_uiPos = uiNext;
      ++iMoved;
    }
    while (iMoved > iCount && ref_uiPos > 0)
    {
      ref_uiPos = PrevBoundary(text, unit, ref_uiPos);
      --iMoved;
    }
    return iMoved;
  }

  // {6B0C4D8E-3F64-4E1A-9C55-2E7A1B9D0F31}: asks a text range for itself, to compare it with another of ours.
  constexpr GUID kTextRangeSelf = {0x6b0c4d8e, 0x3f64, 0x4e1a, {0x9c, 0x55, 0x2e, 0x7a, 0x1b, 0x9d, 0x0f, 0x31}};

  /// A span of a text field's text, in UTF-16 units. The text is read again on every call and the span clamped to it.
  class TextRange final : public ITextRangeProvider
  {
  public:
    TextRange(Provider* pProvider, std::uint32_t uiStart, std::uint32_t uiEnd)
      : m_pProvider(pProvider)
      , m_uiStart(uiStart)
      , m_uiEnd(uiEnd)
    {
      m_pProvider->AddRef();
    }

    ~TextRange() { m_pProvider->Release(); }

    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_iRefs); }

    ULONG STDMETHODCALLTYPE Release() override
    {
      const std::int32_t iLeft = --m_iRefs;
      if (iLeft == 0)
      {
        TextRange* pSelf = this;
        plUiDelete(pSelf);
      }
      return static_cast<ULONG>(iLeft);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
      if (ppv == nullptr)
        return E_POINTER;
      if (riid == __uuidof(IUnknown) || riid == __uuidof(ITextRangeProvider) || riid == kTextRangeSelf)
      {
        *ppv = static_cast<ITextRangeProvider*>(this);
        AddRef();
        return S_OK;
      }
      *ppv = nullptr;
      return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE Clone(ITextRangeProvider** pRetVal) override
    {
      *pRetVal = plUiNew<TextRange>(m_pProvider, m_uiStart, m_uiEnd);
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Compare(ITextRangeProvider* pRange, BOOL* pRetVal) override
    {
      *pRetVal = FALSE;
      TextRange* pOther = nullptr;
      PLUI_RETURN_IF_FAILED(Other(pRange, pOther));
      *pRetVal = pOther->m_uiStart == m_uiStart && pOther->m_uiEnd == m_uiEnd;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE CompareEndpoints(TextPatternRangeEndpoint endpoint, ITextRangeProvider* pTargetRange, TextPatternRangeEndpoint targetEndpoint, int* pRetVal) override
    {
      *pRetVal = 0;
      TextRange* pOther = nullptr;
      PLUI_RETURN_IF_FAILED(Other(pTargetRange, pOther));
      *pRetVal = static_cast<int>(Endpoint(endpoint)) - static_cast<int>(pOther->Endpoint(targetEndpoint));
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE ExpandToEnclosingUnit(TextUnit unit) override
    {
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));
      Expand(text, unit);
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE FindAttribute(TEXTATTRIBUTEID, VARIANT, BOOL, ITextRangeProvider** pRetVal) override
    {
      // The text has one format throughout: no attribute starts anywhere.
      *pRetVal = nullptr;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE FindText(BSTR sText, BOOL bBackward, BOOL bIgnoreCase, ITextRangeProvider** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      const std::uint32_t uiFind = sText != nullptr ? static_cast<std::uint32_t>(::SysStringLen(sText)) : 0;
      if (uiFind == 0 || uiFind > m_uiEnd - m_uiStart)
        return S_OK;

      auto matches = [&](std::uint32_t uiAt) -> bool
      {
        return bIgnoreCase ? ::_wcsnicmp(&text.m_Text[uiAt], sText, uiFind) == 0 : ::wcsncmp(&text.m_Text[uiAt], sText, uiFind) == 0;
      };

      const std::uint32_t uiLast = m_uiEnd - uiFind;
      for (std::uint32_t i = 0; i <= uiLast - m_uiStart; ++i)
      {
        const std::uint32_t uiAt = bBackward ? uiLast - i : m_uiStart + i;
        if (matches(uiAt))
        {
          *pRetVal = plUiNew<TextRange>(m_pProvider, uiAt, uiAt + uiFind);
          break;
        }
      }
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetAttributeValue(TEXTATTRIBUTEID attributeId, VARIANT* pRetVal) override
    {
      pRetVal->vt = VT_EMPTY;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      if (attributeId == UIA_IsReadOnlyAttributeId)
      {
        pRetVal->vt = VT_BOOL;
        pRetVal->boolVal = text.m_bReadOnly ? VARIANT_TRUE : VARIANT_FALSE;
        return S_OK;
      }

      pRetVal->vt = VT_UNKNOWN;
      return ::UiaGetReservedNotSupportedValue(&pRetVal->punkVal);
    }

    HRESULT STDMETHODCALLTYPE GetBoundingRectangles(SAFEARRAY** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      // Glyph positions are the renderer's; the field's rectangle stands in for any span of its text.
      const double rect[] = {text.m_Bounds.left, text.m_Bounds.top, text.m_Bounds.width, text.m_Bounds.height};
      SAFEARRAY* pArray = ::SafeArrayCreateVector(VT_R8, 0, 4);
      if (pArray == nullptr)
        return E_OUTOFMEMORY;
      for (LONG i = 0; i < 4; ++i)
        ::SafeArrayPutElement(pArray, &i, const_cast<double*>(&rect[i]));
      *pRetVal = pArray;
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetEnclosingElement(IRawElementProviderSimple** pRetVal) override
    {
      *pRetVal = static_cast<IRawElementProviderSimple*>(m_pProvider);
      m_pProvider->AddRef();
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetText(int iMaxLength, BSTR* pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      std::uint32_t uiCount = m_uiEnd - m_uiStart;
      if (iMaxLength >= 0)
        uiCount = plUiMath::Min(uiCount, static_cast<std::uint32_t>(iMaxLength));
      *pRetVal = ::SysAllocStringLen(text.m_Text.data() + m_uiStart, uiCount);
      return *pRetVal != nullptr || uiCount == 0 ? S_OK : E_OUTOFMEMORY;
    }

    HRESULT STDMETHODCALLTYPE Move(TextUnit unit, int iCount, int* pRetVal) override
    {
      *pRetVal = 0;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      // A caret stays a caret; a span becomes the unit it starts in, then moves by whole units.
      const bool bDegenerate = m_uiStart == m_uiEnd;
      if (!bDegenerate)
        Expand(text, unit);

      std::uint32_t uiPos = m_uiStart;
      *pRetVal = MoveByUnit(text.m_Text, unit, iCount, !bDegenerate, uiPos);
      m_uiStart = uiPos;
      m_uiEnd = bDegenerate || uiPos >= text.GetCount() ? uiPos : NextBoundary(text.m_Text, unit, uiPos);
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE MoveEndpointByUnit(TextPatternRangeEndpoint endpoint, TextUnit unit, int iCount, int* pRetVal) override
    {
      *pRetVal = 0;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      std::uint32_t uiPos = Endpoint(endpoint);
      *pRetVal = MoveByUnit(text.m_Text, unit, iCount, false, uiPos);
      SetEndpoint(endpoint, uiPos);
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE MoveEndpointByRange(TextPatternRangeEndpoint endpoint, ITextRangeProvider* pTargetRange, TextPatternRangeEndpoint targetEndpoint) override
    {
      TextRange* pOther = nullptr;
      PLUI_RETURN_IF_FAILED(Other(pTargetRange, pOther));
      SetEndpoint(endpoint, pOther->Endpoint(targetEndpoint));
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Select() override
    {
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(Read(text));

      plUiAccessRequest r;
      r.m_Action = plUiAccessAction::SetTextSelection;
      r.m_iSelStart = ByteFromUtf16(text.m_Text, m_uiStart);
      r.m_iSelEnd = ByteFromUtf16(text.m_Text, m_uiEnd);
      return m_pProvider->Post(r);
    }

    HRESULT STDMETHODCALLTYPE AddToSelection() override { return UIA_E_INVALIDOPERATION; }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }
    HRESULT STDMETHODCALLTYPE ScrollIntoView(BOOL) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE GetChildren(SAFEARRAY** pRetVal) override
    {
      *pRetVal = ::SafeArrayCreateVector(VT_UNKNOWN, 0, 0);
      return *pRetVal != nullptr ? S_OK : E_OUTOFMEMORY;
    }

  private:
    HRESULT Read(TextSnapshot& out_text)
    {
      PLUI_RETURN_IF_FAILED(ReadText(m_pProvider, out_text));
      m_uiEnd = plUiMath::Min(m_uiEnd, out_text.GetCount());
      m_uiStart = plUiMath::Min(m_uiStart, m_uiEnd);
      return S_OK;
    }

    HRESULT Other(ITextRangeProvider* pRange, TextRange*& out_pOther)
    {
      out_pOther = nullptr;
      if (pRange == nullptr)
        return E_INVALIDARG;
      void* pSelf = nullptr;
      if (FAILED(pRange->QueryInterface(kTextRangeSelf, &pSelf)))
        return E_INVALIDARG;
      out_pOther = static_cast<TextRange*>(static_cast<ITextRangeProvider*>(pSelf));
      out_pOther->Release(); // the caller holds pRange
      return out_pOther->m_pProvider == m_pProvider ? S_OK : E_INVALIDARG;
    }

    std::uint32_t Endpoint(TextPatternRangeEndpoint endpoint) const { return endpoint == TextPatternRangeEndpoint_Start ? m_uiStart : m_uiEnd; }

    void SetEndpoint(TextPatternRangeEndpoint endpoint, std::uint32_t uiPos)
    {
      // Moving one end past the other drags the other along.
      if (endpoint == TextPatternRangeEndpoint_Start)
      {
        m_uiStart = uiPos;
        m_uiEnd = plUiMath::Max(m_uiEnd, uiPos);
      }
      else
      {
        m_uiEnd = uiPos;
        m_uiStart = plUiMath::Min(m_uiStart, uiPos);
      }
    }

    void Expand(const TextSnapshot& text, TextUnit unit)
    {
      // The unit the start is in; at the very end, the last unit.
      if (!IsBoundary(text.m_Text, unit, m_uiStart) || (m_uiStart == text.GetCount() && m_uiStart > 0))
        m_uiStart = PrevBoundary(text.m_Text, unit, m_uiStart);
      m_uiEnd = m_uiStart < text.GetCount() ? NextBoundary(text.m_Text, unit, m_uiStart) : m_uiStart;
    }

    std::atomic<std::int32_t> m_iRefs = 1;
    Provider* m_pProvider;
    std::uint32_t m_uiStart;
    std::uint32_t m_uiEnd;
  };

  /// ITextProvider of a text field: its whole text, and the selection (or the caret) as one range.
  class TextPattern final : public ITextProvider
  {
  public:
    explicit TextPattern(Provider* pProvider)
      : m_pProvider(pProvider)
    {
      m_pProvider->AddRef();
    }

    ~TextPattern() { m_pProvider->Release(); }

    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_iRefs); }

    ULONG STDMETHODCALLTYPE Release() override
    {
      const std::int32_t iLeft = --m_iRefs;
      if (iLeft == 0)
      {
        TextPattern* pSelf = this;
        plUiDelete(pSelf);
      }
      return static_cast<ULONG>(iLeft);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
      if (ppv == nullptr)
        return E_POINTER;
      if (riid == __uuidof(IUnknown) || riid == __uuidof(ITextProvider))
      {
        *ppv = static_cast<ITextProvider*>(this);
        AddRef();
        return S_OK;
      }
      *ppv = nullptr;
      return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(ReadText(m_pProvider, text));
      return MakeRangeArray(text.m_uiSelStart, text.m_uiSelEnd, pRetVal);
    }

    HRESULT STDMETHODCALLTYPE GetVisibleRanges(SAFEARRAY** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(ReadText(m_pProvider, text));
      return MakeRangeArray(0, text.GetCount(), pRetVal);
    }

    HRESULT STDMETHODCALLTYPE RangeFromChild(IRawElementProviderSimple*, ITextRangeProvider** pRetVal) override
    {
      // A text field has no child elements in its text.
      *pRetVal = nullptr;
      return E_INVALIDARG;
    }

    HRESULT STDMETHODCALLTYPE RangeFromPoint(UiaPoint point, ITextRangeProvider** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(ReadText(m_pProvider, text));

      // Without glyph positions, the place across the field's width stands in for the character.
      double fAt = text.m_Bounds.width > 0.0 ? (point.x - text.m_Bounds.left) / text.m_Bounds.width : 0.0;
      fAt = plUiMath::Clamp(fAt, 0.0, 1.0);
      const std::uint32_t uiPos = static_cast<std::uint32_t>(fAt * text.GetCount() + 0.5);
      *pRetVal = plUiNew<TextRange>(m_pProvider, uiPos, uiPos);
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_DocumentRange(ITextRangeProvider** pRetVal) override
    {
      *pRetVal = nullptr;
      TextSnapshot text;
      PLUI_RETURN_IF_FAILED(ReadText(m_pProvider, text));
      *pRetVal = plUiNew<TextRange>(m_pProvider, 0, text.GetCount());
      return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_SupportedTextSelection(SupportedTextSelection* pRetVal) override
    {
      *pRetVal = SupportedTextSelection_Single;
      return S_OK;
    }

  private:
    HRESULT MakeRangeArray(std::uint32_t uiStart, std::uint32_t uiEnd, SAFEARRAY** pRetVal)
    {
      SAFEARRAY* pArray = ::SafeArrayCreateVector(VT_UNKNOWN, 0, 1);
      if (pArray == nullptr)
        return E_OUTOFMEMORY;
      TextRange* pRange = plUiNew<TextRange>(m_pProvider, uiStart, uiEnd);
      LONG i = 0;
      ::SafeArrayPutElement(pArray, &i, static_cast<ITextRangeProvider*>(pRange)); // adds its own reference
      pRange->Release();
      *pRetVal = pArray;
      return S_OK;
    }

    std::atomic<std::int32_t> m_iRefs = 1;
    Provider* m_pProvider;
  };

  IUnknown* CreateTextPattern(Provider* pProvider)
  {
    return static_cast<ITextProvider*>(plUiNew<TextPattern>(pProvider));
  }

#undef PLUI_RETURN_IF_FAILED
} // namespace

Provider* plUiPlatformWin32Accessibility::State::GetProvider(plUiId id)
{
  PLUI_LOCK(m_Mutex);
  Provider* pProvider = nullptr;
  if (Provider** ppCached = plUiFind(m_Providers, id))
    pProvider = *ppCached;
  else
  {
    pProvider = plUiNew<Provider>(this, id); // the cache's reference
    m_Providers.insert_or_assign(id, pProvider);
  }
  pProvider->AddRef(); // the caller's
  return pProvider;
}

HRESULT plUiPlatformWin32Accessibility::State::Post(plUiAccessRequest& ref_request)
{
  plUiFunction<void()> onWake;
  {
    PLUI_LOCK(m_Mutex);
    if (m_pTree == nullptr)
      return UIA_E_ELEMENTNOTAVAILABLE;
    m_pTree->PostRequest(ref_request);
    onWake = m_OnWake;
  }

  if (onWake != nullptr)
    onWake();
  return S_OK;
}

//////////////////////////////////////////////////////////////////////////

plUiPlatformWin32Accessibility::plUiPlatformWin32Accessibility()
{
  m_pState = plUiNew<State>();
}

plUiPlatformWin32Accessibility::~plUiPlatformWin32Accessibility()
{
  Detach();
  m_pState->Release();
}

void plUiPlatformWin32Accessibility::Attach(void* pHwnd, plUiAccessTree* pTree)
{
  Detach();
  PLUI_LOCK(m_pState->m_Mutex);
  m_pState->m_hWnd = static_cast<HWND>(pHwnd);
  m_pState->m_pTree = pTree;
  m_uiRaisedSerial = 0;
}

void plUiPlatformWin32Accessibility::Detach()
{
  plUiSmallArray<Provider*, 64> providers;
  HWND hWnd = nullptr;
  {
    PLUI_LOCK(m_pState->m_Mutex);
    hWnd = m_pState->m_hWnd;
    m_pState->m_hWnd = nullptr;
    m_pState->m_pTree = nullptr;
    for (const auto& [id, pProvider] : m_pState->m_Providers)
      providers.push_back(pProvider);
    m_pState->m_Providers.clear();
  }

  // Clients holding a provider learn that its element is gone; the window no longer hands out the root.
  for (Provider* pProvider : providers)
  {
    if (m_bActive)
      ::UiaDisconnectProvider(static_cast<IRawElementProviderSimple*>(pProvider));
    pProvider->Release();
  }

  if (hWnd != nullptr && m_bActive)
    ::UiaReturnRawElementProvider(hWnd, 0, 0, nullptr);

  m_bActive = false;
}

void plUiPlatformWin32Accessibility::SetActivateCallback(plUiFunction<void()> callback)
{
  m_OnActivate = callback;
}

void plUiPlatformWin32Accessibility::SetWakeCallback(plUiFunction<void()> callback)
{
  PLUI_LOCK(m_pState->m_Mutex);
  m_pState->m_OnWake = callback;
}

bool plUiPlatformWin32Accessibility::HandleGetObject(std::uint64_t uiWParam, std::int64_t iLParam, std::int64_t& out_iResult)
{
  if (static_cast<LONG>(iLParam) != UiaRootObjectId)
    return false;

  HWND hWnd = nullptr;
  {
    PLUI_LOCK(m_pState->m_Mutex);
    if (m_pState->m_pTree == nullptr || m_pState->m_hWnd == nullptr)
      return false;
    hWnd = m_pState->m_hWnd;
  }

  if (!m_bActive)
  {
    m_bActive = true;
    if (m_OnActivate != nullptr)
      m_OnActivate();
  }

  Provider* pRoot = m_pState->GetProvider(plUiAccessTree::kRootId);
  out_iResult = ::UiaReturnRawElementProvider(hWnd, static_cast<WPARAM>(uiWParam), static_cast<LPARAM>(iLParam), static_cast<IRawElementProviderSimple*>(pRoot));
  pRoot->Release();
  return true;
}

void* plUiPlatformWin32Accessibility::GetProvider(plUiId id)
{
  PLUI_LOCK(m_pState->m_Mutex);
  if (m_pState->m_pTree == nullptr)
    return nullptr;
  return static_cast<IRawElementProviderSimple*>(m_pState->GetProvider(id));
}

void plUiPlatformWin32Accessibility::RaiseEvents()
{
  struct Event
  {
    plUiAccessEventType m_Type;
    plUiId m_Id;
    plUiId m_ParentId;
    std::uint32_t m_uiChanges;
    plUiAccessLive m_Live;
    plUiString m_sText;
  };

  // Copy the frame's events, then raise them without holding a lock: UI Automation may call providers back.
  plUiArray<Event> events;
  plUiSmallArray<plUiId, 16> gone;
  {
    PLUI_LOCK(m_pState->m_Mutex);
    if (m_pState->m_pTree == nullptr)
      return;

    const auto treeLock = m_pState->m_pTree->Lock();
    const plUiAccessFrame& frame = m_pState->m_pTree->GetPublished();
    if (frame.GetSerial() == m_uiRaisedSerial)
      return;
    m_uiRaisedSerial = frame.GetSerial();

    for (const plUiAccessEvent& e : frame.GetEvents())
      events.push_back({e.m_Type, e.m_Id, e.m_ParentId, e.m_uiChanges, e.m_Live, plUiString(e.m_sText)});

    // Providers of removed nodes leave the cache; a client that still holds one gets "element not available".
    for (const auto& [id, pProvider] : m_pState->m_Providers)
    {
      if (frame.Find(id) == nullptr && id != plUiAccessTree::kRootId)
        gone.push_back(id);
    }
    for (plUiId id : gone)
    {
      const auto it = m_pState->m_Providers.find(id);
      if (it != m_pState->m_Providers.end())
      {
        Provider* pProvider = it->second;
        m_pState->m_Providers.erase(it);
        pProvider->Release();
      }
    }
  }

  if (!m_bActive || events.empty() || !::UiaClientsAreListening())
    return;

  auto provider = [&](plUiId id)
  { return m_pState->GetProvider(id); };

  plUiSmallArray<plUiId, 16> invalidated;
  for (const Event& e : events)
  {
    switch (e.m_Type)
    {
      case plUiAccessEventType::Added:
      case plUiAccessEventType::Removed:
      {
        if (std::find(invalidated.begin(), invalidated.end(), e.m_ParentId) != invalidated.end())
          break;
        invalidated.push_back(e.m_ParentId);

        Provider* pParent = provider(e.m_ParentId);
        int runtimeId[] = {UiaAppendRuntimeId, static_cast<int>(e.m_ParentId)};
        ::UiaRaiseStructureChangedEvent(static_cast<IRawElementProviderSimple*>(pParent), StructureChangeType_ChildrenInvalidated, runtimeId, 2);
        pParent->Release();
        break;
      }

      case plUiAccessEventType::Changed:
      {
        Provider* p = provider(e.m_Id);
        IRawElementProviderSimple* pSimple = static_cast<IRawElementProviderSimple*>(p);
        VARIANT empty;
        empty.vt = VT_EMPTY;

        auto raise = [&](PROPERTYID propertyId)
        {
          VARIANT value;
          value.vt = VT_EMPTY;
          if (SUCCEEDED(pSimple->GetPropertyValue(propertyId, &value)))
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, propertyId, empty, value);
          ::VariantClear(&value);
        };

        if (e.m_uiChanges & plUiAccessChange::Name)
          raise(UIA_NamePropertyId);
        if (e.m_uiChanges & plUiAccessChange::Description)
          raise(UIA_HelpTextPropertyId);
        if (e.m_uiChanges & plUiAccessChange::States)
        {
          raise(UIA_IsEnabledPropertyId);
          raise(UIA_IsOffscreenPropertyId);
        }

        // Pattern properties go through the pattern, so a node without it raises nothing.
        if (e.m_uiChanges & (plUiAccessChange::Value | plUiAccessChange::States))
        {
          IUnknown* pPattern = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_ValuePatternId, &pPattern)) && pPattern != nullptr)
          {
            BSTR sValue = nullptr;
            p->get_Value(&sValue);
            VARIANT value;
            value.vt = VT_BSTR;
            value.bstrVal = sValue;
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, UIA_ValueValuePropertyId, empty, value);
            ::VariantClear(&value);
            pPattern->Release();
          }
          pPattern = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_RangeValuePatternId, &pPattern)) && pPattern != nullptr)
          {
            VARIANT value;
            value.vt = VT_R8;
            p->get_Value(&value.dblVal);
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, UIA_RangeValueValuePropertyId, empty, value);
            pPattern->Release();
          }
          pPattern = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_TogglePatternId, &pPattern)) && pPattern != nullptr)
          {
            ToggleState state = ToggleState_Off;
            p->get_ToggleState(&state);
            VARIANT value;
            value.vt = VT_I4;
            value.lVal = state;
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, UIA_ToggleToggleStatePropertyId, empty, value);
            pPattern->Release();
          }
          pPattern = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_ExpandCollapsePatternId, &pPattern)) && pPattern != nullptr)
          {
            ExpandCollapseState state = ExpandCollapseState_LeafNode;
            p->get_ExpandCollapseState(&state);
            VARIANT value;
            value.vt = VT_I4;
            value.lVal = state;
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, UIA_ExpandCollapseExpandCollapseStatePropertyId, empty, value);
            pPattern->Release();
          }
          pPattern = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_SelectionItemPatternId, &pPattern)) && pPattern != nullptr)
          {
            BOOL bSelected = FALSE;
            p->get_IsSelected(&bSelected);
            VARIANT value;
            value.vt = VT_BOOL;
            value.boolVal = bSelected ? VARIANT_TRUE : VARIANT_FALSE;
            ::UiaRaiseAutomationPropertyChangedEvent(pSimple, UIA_SelectionItemIsSelectedPropertyId, empty, value);
            if (bSelected)
              ::UiaRaiseAutomationEvent(pSimple, UIA_SelectionItem_ElementSelectedEventId);
            pPattern->Release();
          }
        }

        // Text fields tell screen readers to read the new text or follow the caret.
        if (e.m_uiChanges & (plUiAccessChange::Value | plUiAccessChange::Caret))
        {
          IUnknown* pText = nullptr;
          if (SUCCEEDED(pSimple->GetPatternProvider(UIA_TextPatternId, &pText)) && pText != nullptr)
          {
            if (e.m_uiChanges & plUiAccessChange::Value)
              ::UiaRaiseAutomationEvent(pSimple, UIA_Text_TextChangedEventId);
            if (e.m_uiChanges & plUiAccessChange::Caret)
              ::UiaRaiseAutomationEvent(pSimple, UIA_Text_TextSelectionChangedEventId);
            pText->Release();
          }
        }

        p->Release();
        break;
      }

      case plUiAccessEventType::FocusChanged:
      {
        if (e.m_Id == 0)
          break;
        Provider* p = provider(e.m_Id);
        ::UiaRaiseAutomationEvent(static_cast<IRawElementProviderSimple*>(p), UIA_AutomationFocusChangedEventId);
        p->Release();
        break;
      }

      case plUiAccessEventType::Announcement:
      {
        // Live regions and Announce() reach the screen reader as notifications: assertive ones interrupt, polite
        // ones replace older polite ones still waiting.
        Provider* pRoot = provider(plUiAccessTree::kRootId);
        BSTR sText = MakeBstr(e.m_sText);
        BSTR sActivity = ::SysAllocString(e.m_Live == plUiAccessLive::Assertive ? L"PlasmaUI.Alert" : L"PlasmaUI.Status");
        ::UiaRaiseNotificationEvent(static_cast<IRawElementProviderSimple*>(pRoot), NotificationKind_Other,
          e.m_Live == plUiAccessLive::Assertive ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_MostRecent, sText, sActivity);
        ::SysFreeString(sText);
        ::SysFreeString(sActivity);
        pRoot->Release();
        break;
      }
    }
  }
}
