// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiAppTest/UiAppTestPCH.h>
#include <UiBase/UiBaseDLL.h>

// UI Automation is Windows only.
#if PLUI_PLATFORM_WINDOWS

#include <UiBase/UiWindows.h>
#include <UiPlatformWin32/UiPlatformAccessibility.h>

#include <ole2.h>
#include <oleauto.h>

// After the COM headers above.
#include <UIAutomation.h>

// The UI Automation provider, called through its COM interfaces as a client would, over a tree built by hand. No
// window: the bridge works in client coordinates then, and nothing is raised.

namespace
{
  constexpr plUiId kBuild = 101;
  constexpr plUiId kVerbose = 102;
  constexpr plUiId kVolume = 103;
  constexpr plUiId kSearch = 104;
  constexpr plUiId kConfig = 105;
  constexpr plUiId kOff = 106;

  void BuildFrame(plUiAccessTree& ref_tree, bool bWithOff)
  {
    ref_tree.Begin("Tool", plUiRect(0, 0, 800, 600));
    ref_tree.Add(kBuild, plUiAccessRole::Button, plUiRect(10, 10, 100, 30)).Name("Build").Shortcut("Ctrl+B").Focusable().Actions(plUiAccessAction::Press | plUiAccessAction::Focus);
    ref_tree.Add(kVerbose, plUiAccessRole::CheckBox, plUiRect(10, 50, 100, 20)).Name("Verbose").Checked(true).Actions(plUiAccessAction::Toggle);
    ref_tree.Add(kVolume, plUiAccessRole::Slider, plUiRect(10, 80, 200, 44)).Name("Volume").Value("40 %").Range(40, 0, 100, 1).Actions(plUiAccessAction::Increment | plUiAccessAction::SetValue);
    ref_tree.Add(kSearch, plUiAccessRole::TextField, plUiRect(10, 130, 200, 28)).Name("Search").Text("abc", 3, 3, 3).Actions(plUiAccessAction::SetValue);
    ref_tree.Add(kConfig, plUiAccessRole::ComboBox, plUiRect(10, 170, 200, 28)).Value("Debug").Expanded(false).Actions(plUiAccessAction::Expand | plUiAccessAction::Collapse);
    if (bWithOff)
      ref_tree.Add(kOff, plUiAccessRole::Button, plUiRect(10, 210, 100, 30)).Name("Off").Disabled().Actions(plUiAccessAction::Press);
    ref_tree.SetFocus(kBuild);
    ref_tree.End();
  }

  template <typename T>
  T* Query(IUnknown* pObject)
  {
    T* p = nullptr;
    if (pObject == nullptr || FAILED(pObject->QueryInterface(__uuidof(T), reinterpret_cast<void**>(&p))))
      return nullptr;
    return p;
  }

  plUiString NameOf(IRawElementProviderSimple* p)
  {
    VARIANT v;
    v.vt = VT_EMPTY;
    p->GetPropertyValue(UIA_NamePropertyId, &v);
    plUiString s(v.vt == VT_BSTR ? plUiString(plUiUtf8::FromWide(v.bstrVal)) : plUiString());
    ::VariantClear(&v);
    return s;
  }

  std::int32_t IntOf(IRawElementProviderSimple* p, PROPERTYID id)
  {
    VARIANT v;
    v.vt = VT_EMPTY;
    p->GetPropertyValue(id, &v);
    return v.vt == VT_I4 ? v.lVal : -1;
  }

  IRawElementProviderSimple* Simple(IUnknown* p)
  {
    IRawElementProviderSimple* pSimple = Query<IRawElementProviderSimple>(p);
    if (pSimple != nullptr)
      pSimple->Release(); // the test keeps the original reference
    return pSimple;
  }

  /// The actions queued so far, as "id:action" pairs.
  plUiString TakeRequests(plUiAccessTree& ref_tree)
  {
    plUiArray<plUiAccessRequest> requests;
    ref_tree.TakeRequests(requests);
    plUiString s;
    for (const plUiAccessRequest& r : requests)
    {
      plUiString8::AppendFormat(s, "{}:{}", r.m_Id, plUiAccessAction::GetName(static_cast<std::uint32_t>(r.m_Action)));
      if (!r.m_sValue.empty())
        plUiString8::AppendFormat(s, "={}", r.m_sValue);
      if (r.m_bHasNumber)
        plUiString8::AppendFormat(s, "={}", r.m_fValue);
      s.append(" ");
    }
    return s;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiPlatform, AccessibilityUiaProvider)
{
  plUiAccessTree tree;
  BuildFrame(tree, true);

  plUiPlatformWin32Accessibility bridge;
  bridge.Attach(nullptr, &tree);

  IRawElementProviderSimple* pRoot = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(plUiAccessTree::kRootId));
  PLUI_TEST_BOOL(pRoot != nullptr);
  IRawElementProviderFragment* pRootFragment = Query<IRawElementProviderFragment>(pRoot);
  IRawElementProviderFragmentRoot* pFragmentRoot = Query<IRawElementProviderFragmentRoot>(pRoot);
  PLUI_TEST_BOOL(pRootFragment != nullptr && pFragmentRoot != nullptr);
  PLUI_TEST_STRING(NameOf(pRoot), "Tool");

  // The root has no runtime id of its own (the window gives it one); the others have theirs.
  SAFEARRAY* pRuntimeId = nullptr;
  PLUI_TEST_BOOL(SUCCEEDED(pRootFragment->GetRuntimeId(&pRuntimeId)) && pRuntimeId == nullptr);

  // Navigation follows the tree.
  IRawElementProviderFragment* pBuild = nullptr;
  pRootFragment->Navigate(NavigateDirection_FirstChild, &pBuild);
  PLUI_TEST_BOOL(pBuild != nullptr);
  IRawElementProviderSimple* pBuildSimple = Simple(pBuild);
  PLUI_TEST_STRING(NameOf(pBuildSimple), "Build");
  PLUI_TEST_INT(IntOf(pBuildSimple, UIA_ControlTypePropertyId), UIA_ButtonControlTypeId);
  PLUI_TEST_BOOL(SUCCEEDED(pBuild->GetRuntimeId(&pRuntimeId)) && pRuntimeId != nullptr);
  if (pRuntimeId != nullptr)
  {
    PLUI_TEST_INT(pRuntimeId->rgsabound[0].cElements, 2);
    ::SafeArrayDestroy(pRuntimeId);
  }

  // The same node gives the same provider object.
  IRawElementProviderFragment* pBuildAgain = nullptr;
  pRootFragment->Navigate(NavigateDirection_FirstChild, &pBuildAgain);
  PLUI_TEST_BOOL(pBuildAgain == pBuild);
  pBuildAgain->Release();

  IRawElementProviderFragment* pParent = nullptr;
  pBuild->Navigate(NavigateDirection_Parent, &pParent);
  PLUI_TEST_BOOL(pParent == pRootFragment);
  if (pParent != nullptr)
    pParent->Release();

  IRawElementProviderFragment* pVerbose = nullptr;
  pBuild->Navigate(NavigateDirection_NextSibling, &pVerbose);
  IRawElementProviderSimple* pVerboseSimple = Simple(pVerbose);
  PLUI_TEST_STRING(NameOf(pVerboseSimple), "Verbose");

  // The focus is the root's GetFocus().
  IRawElementProviderFragment* pFocus = nullptr;
  pFragmentRoot->GetFocus(&pFocus);
  PLUI_TEST_BOOL(pFocus == pBuild);
  if (pFocus != nullptr)
    pFocus->Release();

  // Patterns follow the role and the actions: a button invokes, a checkbox toggles and is on.
  IUnknown* pPattern = nullptr;
  pBuildSimple->GetPatternProvider(UIA_InvokePatternId, &pPattern);
  IInvokeProvider* pInvoke = Query<IInvokeProvider>(pPattern);
  PLUI_TEST_BOOL(pInvoke != nullptr);
  if (pPattern != nullptr)
    pPattern->Release();
  pBuildSimple->GetPatternProvider(UIA_TogglePatternId, &pPattern);
  PLUI_TEST_BOOL(pPattern == nullptr);

  pVerboseSimple->GetPatternProvider(UIA_TogglePatternId, &pPattern);
  IToggleProvider* pToggle = Query<IToggleProvider>(pPattern);
  PLUI_TEST_BOOL(pToggle != nullptr);
  if (pPattern != nullptr)
    pPattern->Release();
  ToggleState toggle = ToggleState_Off;
  if (pToggle != nullptr)
    pToggle->get_ToggleState(&toggle);
  PLUI_TEST_INT(toggle, ToggleState_On);

  // Actions become requests in the tree's queue.
  if (pInvoke != nullptr)
    pInvoke->Invoke();
  if (pToggle != nullptr)
    pToggle->Toggle();
  pBuild->SetFocus();
  PLUI_TEST_STRING(TakeRequests(tree), "101:press 102:toggle 101:focus ");

  // Values and ranges read and write.
  IRawElementProviderSimple* pVolume = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(kVolume));
  IRangeValueProvider* pRange = Query<IRangeValueProvider>(pVolume);
  double fValue = 0.0;
  double fMax = 0.0;
  pRange->get_Value(&fValue);
  pRange->get_Maximum(&fMax);
  PLUI_TEST_DOUBLE(fValue, 40.0, 0.0);
  PLUI_TEST_DOUBLE(fMax, 100.0, 0.0);
  pRange->SetValue(75.0);

  IRawElementProviderSimple* pSearch = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(kSearch));
  IValueProvider* pValue = Query<IValueProvider>(pSearch);
  BSTR sValue = nullptr;
  pValue->get_Value(&sValue);
  PLUI_TEST_BOOL(sValue != nullptr && ::wcscmp(sValue, L"abc") == 0);
  ::SysFreeString(sValue);
  BOOL bReadOnly = TRUE;
  pValue->get_IsReadOnly(&bReadOnly);
  PLUI_TEST_BOOL(!bReadOnly);
  pValue->SetValue(L"xyz");
  PLUI_TEST_STRING(TakeRequests(tree), "103:setvalue=75 104:setvalue=xyz ");

  IRawElementProviderSimple* pConfig = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(kConfig));
  IExpandCollapseProvider* pExpand = Query<IExpandCollapseProvider>(pConfig);
  ExpandCollapseState expand = ExpandCollapseState_LeafNode;
  pExpand->get_ExpandCollapseState(&expand);
  PLUI_TEST_INT(expand, ExpandCollapseState_Collapsed);
  pExpand->Expand();
  PLUI_TEST_STRING(TakeRequests(tree), "105:expand ");

  // A disabled element refuses actions.
  IRawElementProviderSimple* pOff = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(kOff));
  IInvokeProvider* pOffInvoke = Query<IInvokeProvider>(pOff);
  PLUI_TEST_BOOL(pOffInvoke->Invoke() == UIA_E_ELEMENTNOTENABLED);
  PLUI_TEST_STRING(TakeRequests(tree), "");

  // An element whose node went away reports so; the bridge's events drop its provider from the cache.
  BuildFrame(tree, false);
  bridge.RaiseEvents();
  VARIANT v;
  v.vt = VT_EMPTY;
  PLUI_TEST_BOOL(pOff->GetPropertyValue(UIA_NamePropertyId, &v) == UIA_E_ELEMENTNOTAVAILABLE);
  PLUI_TEST_BOOL(pOffInvoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);

  // A point finds the deepest element under it (no window: client coordinates).
  IRawElementProviderFragment* pAt = nullptr;
  pFragmentRoot->ElementProviderFromPoint(20.0, 140.0, &pAt);
  PLUI_TEST_BOOL(pAt != nullptr && NameOf(Simple(pAt)) == "Search");
  if (pAt != nullptr)
    pAt->Release();

  // Detached, every element is gone.
  bridge.Detach();
  PLUI_TEST_BOOL(pBuildSimple->GetPropertyValue(UIA_NamePropertyId, &v) == UIA_E_ELEMENTNOTAVAILABLE);
  PLUI_TEST_BOOL(pInvoke->Invoke() == UIA_E_ELEMENTNOTAVAILABLE);

  for (IUnknown* p : {static_cast<IUnknown*>(pOffInvoke), static_cast<IUnknown*>(pOff), static_cast<IUnknown*>(pExpand), static_cast<IUnknown*>(pConfig),
         static_cast<IUnknown*>(pValue), static_cast<IUnknown*>(pSearch), static_cast<IUnknown*>(pRange), static_cast<IUnknown*>(pVolume),
         static_cast<IUnknown*>(pToggle), static_cast<IUnknown*>(pInvoke), static_cast<IUnknown*>(pVerbose), static_cast<IUnknown*>(pBuild),
         static_cast<IUnknown*>(pFragmentRoot), static_cast<IUnknown*>(pRootFragment), static_cast<IUnknown*>(pRoot)})
  {
    if (p != nullptr)
      p->Release();
  }
}

namespace
{
  template <typename T>
  T* Pattern(IRawElementProviderSimple* pElement, PATTERNID patternId)
  {
    IUnknown* pPattern = nullptr;
    if (pElement == nullptr || FAILED(pElement->GetPatternProvider(patternId, &pPattern)) || pPattern == nullptr)
      return nullptr;
    T* p = Query<T>(pPattern);
    pPattern->Release();
    return p;
  }

  /// The elements in a SAFEARRAY of providers, by name, and frees the array.
  plUiString Names(SAFEARRAY* pArray)
  {
    plUiString s;
    if (pArray == nullptr)
      return "null";
    for (LONG i = 0; i < static_cast<LONG>(pArray->rgsabound[0].cElements); ++i)
    {
      IUnknown* pItem = nullptr;
      ::SafeArrayGetElement(pArray, &i, &pItem);
      plUiString8::AppendFormat(s, "{}{}", i > 0 ? "," : "", NameOf(Simple(pItem)));
      pItem->Release();
    }
    ::SafeArrayDestroy(pArray);
    return s;
  }

  plUiString RangeText(ITextRangeProvider* pRange)
  {
    BSTR sText = nullptr;
    pRange->GetText(-1, &sText);
    plUiString s(sText != nullptr ? plUiString(plUiUtf8::FromWide(sText)) : plUiString());
    ::SysFreeString(sText);
    return s;
  }

  ITextRangeProvider* FirstRange(SAFEARRAY* pArray)
  {
    ITextRangeProvider* pRange = nullptr;
    if (pArray != nullptr && pArray->rgsabound[0].cElements > 0)
    {
      LONG i = 0;
      IUnknown* pItem = nullptr;
      ::SafeArrayGetElement(pArray, &i, &pItem);
      pRange = Query<ITextRangeProvider>(pItem);
      pItem->Release();
    }
    if (pArray != nullptr)
      ::SafeArrayDestroy(pArray);
    return pRange;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(UiPlatform, AccessibilityUiaPatterns)
{
  plUiAccessTree tree;
  tree.Begin("Tool", plUiRect(0, 0, 800, 600));

  // A table: a header row, then two of its five rows drawn, the second selected.
  const std::uint32_t uiTable = tree.Add(200, plUiAccessRole::Table, plUiRect(0, 0, 400, 100)).Name("Assets").RowCount(5, 2).State(plUiAccessState::Multiselectable).GetIndex();
  tree.PushParent(uiTable);
  const std::uint32_t uiHeader = tree.Add(201, plUiAccessRole::Row, plUiRect(0, 0, 400, 20)).GetIndex();
  tree.PushParent(uiHeader);
  tree.Add(202, plUiAccessRole::ColumnHeader, plUiRect(0, 0, 200, 20)).Name("Name").Cell(-1, 0);
  tree.Add(203, plUiAccessRole::ColumnHeader, plUiRect(200, 0, 200, 20)).Name("Size").Cell(-1, 1);
  tree.PopParent();
  for (std::int32_t iRow = 2; iRow < 4; ++iRow)
  {
    const std::uint32_t uiRow = tree.Add(210 + iRow, plUiAccessRole::Row, plUiRect(0, 20.0f * iRow, 400, 20)).Cell(iRow, -1).Selected(iRow == 3).Actions(plUiAccessAction::Select).GetIndex();
    tree.PushParent(uiRow);
    plUiString sName;
    sName = plUiString8::Format("row{}", iRow);
    tree.Add(220 + iRow * 2, plUiAccessRole::Cell, plUiRect(0, 20.0f * iRow, 200, 20)).Name(sName).Cell(iRow, 0);
    tree.Add(221 + iRow * 2, plUiAccessRole::Cell, plUiRect(200, 20.0f * iRow, 200, 20)).Name("1 KB").Cell(iRow, 1);
    tree.PopParent();
  }
  tree.PopParent();

  // A radio group with the second radio checked.
  const std::uint32_t uiGroup = tree.Add(300, plUiAccessRole::RadioGroup, plUiRect(0, 120, 200, 40)).Name("Mode").GetIndex();
  tree.PushParent(uiGroup);
  tree.Add(301, plUiAccessRole::RadioButton, plUiRect(0, 120, 100, 20)).Name("Fast").Checked(false).Actions(plUiAccessAction::Select);
  tree.Add(302, plUiAccessRole::RadioButton, plUiRect(100, 120, 100, 20)).Name("Exact").Checked(true).Actions(plUiAccessAction::Select);
  tree.PopParent();

  // A text field holding "hello wide world" (with a two-byte letter), the selection on "wide" (bytes 6 to 11).
  tree.Add(400, plUiAccessRole::TextField, plUiRect(0, 200, 300, 24)).Name("Query").Text("hello w\xc3\xaf" "de world", 11, 6, 11).Actions(plUiAccessAction::SetValue);
  tree.End();

  plUiPlatformWin32Accessibility bridge;
  bridge.Attach(nullptr, &tree);

  // Grid and table.
  IRawElementProviderSimple* pTable = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(200));
  IGridProvider* pGrid = Pattern<IGridProvider>(pTable, UIA_GridPatternId);
  ITableProvider* pTableP = Pattern<ITableProvider>(pTable, UIA_TablePatternId);
  PLUI_TEST_BOOL(pGrid != nullptr && pTableP != nullptr);
  int iCount = 0;
  pGrid->get_RowCount(&iCount);
  PLUI_TEST_INT(iCount, 5);
  pGrid->get_ColumnCount(&iCount);
  PLUI_TEST_INT(iCount, 2);

  IRawElementProviderSimple* pCell = nullptr;
  pGrid->GetItem(3, 1, &pCell);
  PLUI_TEST_BOOL(pCell != nullptr);
  PLUI_TEST_INT(IntOf(pCell, UIA_ControlTypePropertyId), UIA_TextControlTypeId);
  IRawElementProviderSimple* pMissing = nullptr;
  PLUI_TEST_BOOL(SUCCEEDED(pGrid->GetItem(0, 0, &pMissing)) && pMissing == nullptr); // scrolled away
  PLUI_TEST_BOOL(pGrid->GetItem(5, 0, &pMissing) == E_INVALIDARG);

  SAFEARRAY* pArray = nullptr;
  pTableP->GetColumnHeaders(&pArray);
  PLUI_TEST_STRING(Names(pArray), "Name,Size");

  IGridItemProvider* pGridItem = Pattern<IGridItemProvider>(pCell, UIA_GridItemPatternId);
  ITableItemProvider* pTableItem = Pattern<ITableItemProvider>(pCell, UIA_TableItemPatternId);
  PLUI_TEST_BOOL(pGridItem != nullptr && pTableItem != nullptr);
  int iRow = -1, iCol = -1;
  pGridItem->get_Row(&iRow);
  pGridItem->get_Column(&iCol);
  PLUI_TEST_INT(iRow, 3);
  PLUI_TEST_INT(iCol, 1);
  IRawElementProviderSimple* pContaining = nullptr;
  pGridItem->get_ContainingGrid(&pContaining);
  PLUI_TEST_STRING(NameOf(pContaining), "Assets");
  pContaining->Release();
  pTableItem->GetColumnHeaderItems(&pArray);
  PLUI_TEST_STRING(Names(pArray), "Size");

  // Selection: the table's selected row, the radio group's checked radio.
  ISelectionProvider* pSelection = Pattern<ISelectionProvider>(pTable, UIA_SelectionPatternId);
  pSelection->GetSelection(&pArray);
  PLUI_TEST_INT(pArray->rgsabound[0].cElements, 1);
  ::SafeArrayDestroy(pArray);
  BOOL bMultiple = FALSE;
  pSelection->get_CanSelectMultiple(&bMultiple);
  PLUI_TEST_BOOL(bMultiple);

  IRawElementProviderSimple* pGroup = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(300));
  ISelectionProvider* pRadioSelection = Pattern<ISelectionProvider>(pGroup, UIA_SelectionPatternId);
  pRadioSelection->GetSelection(&pArray);
  PLUI_TEST_STRING(Names(pArray), "Exact");

  IRawElementProviderSimple* pExact = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(302));
  PLUI_TEST_BOOL(Pattern<IToggleProvider>(pExact, UIA_TogglePatternId) == nullptr);
  ISelectionItemProvider* pRadioItem = Pattern<ISelectionItemProvider>(pExact, UIA_SelectionItemPatternId);
  PLUI_TEST_BOOL(pRadioItem != nullptr);
  IRawElementProviderSimple* pContainer = nullptr;
  pRadioItem->get_SelectionContainer(&pContainer);
  PLUI_TEST_STRING(NameOf(pContainer), "Mode");
  pContainer->Release();

  // Text: the document, the selection, units, moves and selecting.
  IRawElementProviderSimple* pQuery = static_cast<IRawElementProviderSimple*>(bridge.GetProvider(400));
  ITextProvider* pText = Pattern<ITextProvider>(pQuery, UIA_TextPatternId);
  PLUI_TEST_BOOL(pText != nullptr);
  PLUI_TEST_BOOL(Pattern<ITextProvider>(pTable, UIA_TextPatternId) == nullptr);

  ITextRangeProvider* pDocument = nullptr;
  pText->get_DocumentRange(&pDocument);
  PLUI_TEST_STRING(RangeText(pDocument), "hello w\xc3\xaf" "de world");

  pText->GetSelection(&pArray);
  ITextRangeProvider* pSelected = FirstRange(pArray);
  PLUI_TEST_STRING(RangeText(pSelected), "w\xc3\xaf" "de");

  // The caret's word, then the next word and the previous character.
  ITextRangeProvider* pWord = nullptr;
  pSelected->Clone(&pWord);
  pWord->ExpandToEnclosingUnit(TextUnit_Word);
  PLUI_TEST_STRING(RangeText(pWord), "w\xc3\xaf" "de ");
  int iMoved = 0;
  pWord->Move(TextUnit_Word, 1, &iMoved);
  PLUI_TEST_INT(iMoved, 1);
  PLUI_TEST_STRING(RangeText(pWord), "world");
  pWord->Move(TextUnit_Word, 1, &iMoved);
  PLUI_TEST_INT(iMoved, 0); // no word after the last one

  int iCompare = 0;
  pWord->CompareEndpoints(TextPatternRangeEndpoint_Start, pSelected, TextPatternRangeEndpoint_End, &iCompare);
  PLUI_TEST_BOOL(iCompare > 0);

  pWord->MoveEndpointByUnit(TextPatternRangeEndpoint_Start, TextUnit_Character, -2, &iMoved);
  PLUI_TEST_INT(iMoved, -2);
  PLUI_TEST_STRING(RangeText(pWord), "e world");

  ITextRangeProvider* pLine = nullptr;
  pDocument->Clone(&pLine);
  pLine->ExpandToEnclosingUnit(TextUnit_Line);
  PLUI_TEST_STRING(RangeText(pLine), "hello w\xc3\xaf" "de world");

  ITextRangeProvider* pFound = nullptr;
  BSTR sFind = ::SysAllocString(L"WORLD");
  pDocument->FindText(sFind, FALSE, TRUE, &pFound);
  ::SysFreeString(sFind);
  PLUI_TEST_STRING(pFound != nullptr ? RangeText(pFound) : plUiString(), "world");

  // Selecting a range asks for that selection in bytes.
  pSelected->Select();
  plUiArray<plUiAccessRequest> requests;
  tree.TakeRequests(requests);
  PLUI_TEST_INT(requests.size(), 1);
  if (!requests.empty())
  {
    PLUI_TEST_BOOL(requests[0].m_Action == plUiAccessAction::SetTextSelection);
    PLUI_TEST_INT(requests[0].m_iSelStart, 6);
    PLUI_TEST_INT(requests[0].m_iSelEnd, 11);
  }

  bridge.Detach();
  PLUI_TEST_BOOL(pDocument->ExpandToEnclosingUnit(TextUnit_Word) == UIA_E_ELEMENTNOTAVAILABLE);

  for (IUnknown* p : {static_cast<IUnknown*>(pFound), static_cast<IUnknown*>(pLine), static_cast<IUnknown*>(pWord), static_cast<IUnknown*>(pSelected),
         static_cast<IUnknown*>(pDocument), static_cast<IUnknown*>(pText), static_cast<IUnknown*>(pQuery), static_cast<IUnknown*>(pRadioItem),
         static_cast<IUnknown*>(pExact), static_cast<IUnknown*>(pRadioSelection), static_cast<IUnknown*>(pGroup), static_cast<IUnknown*>(pSelection),
         static_cast<IUnknown*>(pTableItem), static_cast<IUnknown*>(pGridItem), static_cast<IUnknown*>(pCell), static_cast<IUnknown*>(pTableP),
         static_cast<IUnknown*>(pGrid), static_cast<IUnknown*>(pTable)})
  {
    if (p != nullptr)
      p->Release();
  }
}

#endif
