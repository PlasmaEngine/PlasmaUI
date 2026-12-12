// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <optional>
#include <UiBase/UiTypes.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiString.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Font/UiFontData.h>
#include <UiCore/Rendering/UiRenderBackend.h>
#include <UiWidgets/UiAccessibility.h>
#include <UiWidgets/UiInput.h>
#include <UiWidgets/UiLayout.h>
#include <UiWidgets/UiTheme.h>
#include <UiWidgets/UiWidgetsDLL.h>

/// \brief Font role slots registered on plUiContext.
enum class plUiFontSlot : std::uint8_t
{
  Body = 0,
  SemiBold,
  Light,
  Display,
  Mono,
  Count
};

/// \brief A key plus modifiers that triggers an action.
struct PLUI_WIDGETS_API plUiShortcut
{
  plUiKey m_Key = plUiKey::None;
  plUiModifiers m_Modifiers;

  plUiShortcut() = default;

  /// plUiShortcut(plUiKey::S, plUiModifiers::Ctrl()), or plUiShortcut(plUiKey::F7) for a key on its own.
  explicit plUiShortcut(plUiKey key, plUiModifiers modifiers = {})
    : m_Key(key)
    , m_Modifiers(modifiers)
  {
  }

  PLUI_DEPRECATED("Use plUiShortcut(key, plUiModifiers), such as plUiModifiers::Ctrl() | plUiModifiers::Shift().")
  plUiShortcut(plUiKey key, bool bCtrl, bool bShift = false, bool bAlt = false)
    : plUiShortcut(key, plUiModifiers{bCtrl, bShift, bAlt})
  {
  }

  bool IsValid() const { return m_Key != plUiKey::None; }

  /// Whether e presses this shortcut: the same key with exactly the same modifiers, not an auto-repeat.
  bool Matches(const plUiKeyEvent& e) const;

  /// Whether the shortcut may fire while a text field has the focus: it uses Ctrl or Alt, or is a function key.
  bool WorksWhileTyping() const;

  /// Writes the shortcut as people read it, such as "Ctrl+Shift+B" or "F7". An invalid shortcut gives an empty string.
  void Format(plUiString& out_sText) const;

  /// The display name of a key, such as "B", "F7", "Del" or "PgUp".
  static plUiStringView GetKeyName(plUiKey key);
};

/// \brief A command the app exposes through menus, toolbar buttons and shortcuts.
struct PLUI_WIDGETS_API plUiAction
{
  plUiString m_sName;  ///< unique key in its registry
  plUiString m_sLabel; ///< menu text
  plUiShortcut m_Shortcut;
  bool m_bEnabled = true;
  bool m_bCheckable = false; ///< triggering flips m_bChecked
  bool m_bChecked = false;
  plUiFunction<void()> m_Callback;

  /// Runs the action if it is enabled, flipping m_bChecked first when it is checkable. Returns whether it ran.
  bool Trigger();
};

/// \brief App-owned list of actions. Adding actions keeps the address of every action already added; Remove() is the
/// only call that moves them.
class PLUI_WIDGETS_API plUiActionRegistry
{
public:
  /// Adds an action, or updates the one named sName.
  plUiAction& Add(plUiStringView sName, plUiStringView sLabel, const plUiShortcut& shortcut = plUiShortcut(), plUiFunction<void()> callback = plUiFunction<void()>());

  plUiAction* Find(plUiStringView sName);
  const plUiAction* Find(plUiStringView sName) const;

  /// The enabled action whose shortcut e presses, or nullptr.
  plUiAction* FindByShortcut(const plUiKeyEvent& e);

  /// Triggers the action named sName (see plUiAction::Trigger()). Returns whether it ran.
  bool Trigger(plUiStringView sName);

  /// Removes the action named sName. Returns whether there was one. Pointers and references to the other actions may
  /// no longer be valid afterwards.
  bool Remove(plUiStringView sName);

  std::uint32_t GetCount() const { return static_cast<std::uint32_t>(m_Actions.size()); }
  plUiAction& GetAction(std::uint32_t uiIndex) { return m_Actions[uiIndex]; }
  const plUiAction& GetAction(std::uint32_t uiIndex) const { return m_Actions[uiIndex]; }

  PLUI_DEPRECATED("Use plUiAction::Trigger().")
  static bool Trigger(plUiAction& ref_action) { return ref_action.Trigger(); }

  /// Runs the action of every shortcut pressed this frame. While a text field has the focus only shortcuts that
  /// WorksWhileTyping() run.
  PLUI_DEPRECATED("Use plUiContext::ProcessShortcuts(), which also keeps shortcuts quiet while a modal is open.")
  std::uint32_t ProcessShortcuts(const plUiInputState& input, bool bTextFieldFocused = false);

private:
  plUiDeque<plUiAction> m_Actions;
};

/// \brief The look of a push button: raised with an outline, filled with the accent, filled with the error colour, or
/// quiet: no fill or outline until hovered.
enum class plUiButtonStyle : std::uint8_t
{
  Secondary,
  Primary,
  Danger,
  Quiet
};

/// \brief One pill of plUiContext::Chip() and plUiContext::ChipList().
struct plUiChip
{
  plUiStringView m_sLabel;
  plUiStringView m_sCount;              ///< a short number after the label, such as "12". Empty shows none.
  const char* m_szIconPath = nullptr; ///< an icon (see plUiIcons) before the label
  bool m_bSelected = false;           ///< drawn with the accent, as a selected filter
};

/// \brief How a button looks and behaves: plUiContext::Button(), IconButton() and SplitButton(). Every field has a
/// default, so callers name only what they change: ui.Button(id, rect, "Save", {.m_Style = plUiButtonStyle::Primary}).
struct plUiButtonOptions
{
  plUiButtonStyle m_Style = plUiButtonStyle::Secondary;
  const char* m_szIconPath = nullptr;     ///< an icon path (see plUiIcons); IconButton() needs one
  std::optional<plUiColor8> m_IconColor = {}; ///< overrides the icon's colour while the button is enabled
  bool m_bDisabled = false;
  bool m_bToggled = false;                    ///< IconButton(): stays latched, for a tool that is on
  plUiStringView m_sTooltip = {};             ///< shown while hovered; IconButton() also gives it to screen readers as the name
  plUiStringView m_sKeyHint = {};             ///< SplitButton(): a shortcut shown inside the main part
};

/// \brief A menu entry's shortcut text, state and icon: plUiContext::MenuItem().
struct plUiMenuItemOptions
{
  plUiStringView m_sShortcut = {}; ///< shown at the right, such as "Ctrl+S"
  bool m_bEnabled = true;
  bool m_bChecked = false;
  const char* m_szIconPath = nullptr; ///< drawn in the icon slot; a checked item shows its check mark instead
};

/// \brief How a scroll area looks: plUiContext::BeginScrollArea() and BeginScrollArea2D().
struct plUiScrollAreaOptions
{
  /// A background and an outline, with the content padded inside. Without it the content starts at the top-left.
  bool m_bFrame = true;

  /// The content can be dragged like a canvas: the middle button pans from anywhere, the left button from wherever no
  /// widget inside took the press.
  bool m_bDragToPan = false;
};

/// \brief Options for plUiContext::Toggle(), Checkbox() and Radio().
struct plUiToggleOptions
{
  bool m_bDisabled = false;
};

/// \brief How a plUiContext::Splitter() divides its rect.
struct plUiSplitterOptions
{
  bool m_bVertical = false;       ///< a vertical bar with pane A left and B right; otherwise A is on top
  float m_fMinA = 0.0f;           ///< the smallest size of pane A
  float m_fMinB = 0.0f;           ///< the smallest size of pane B
  float m_fDefaultSplit = -1.0f;  ///< what a double click or Enter resets to; half when negative
};

/// \brief What a plUiContext::Splitter() call gives back: the two panes and whether the split moved.
struct plUiSplitterResult
{
  plUiRect m_A = plUiRect(0, 0, 0, 0);
  plUiRect m_B = plUiRect(0, 0, 0, 0);
  bool m_bChanged = false;
};

/// \brief Which part of a plUiContext::SplitButton() was clicked.
enum class plUiSplitButtonResult : std::uint8_t
{
  None,
  Main, ///< the main action
  Menu  ///< the chevron: its menu opened
};

/// \brief One button in the footer of a side sheet (plUiContext::SideSheetButtons()).
struct plUiSheetButton
{
  plUiStringView m_sLabel;
  plUiButtonStyle m_Style = plUiButtonStyle::Secondary;
  const char* m_szIconPath = nullptr;
  bool m_bDisabled = false;
};

/// \brief Buttons a message box shows.
enum class plUiMessageBoxButtons : std::uint8_t
{
  Ok,
  OkCancel,
  YesNo,
  YesNoCancel
};

/// \brief What closed a message box or input dialog. None while it is still open.
enum class plUiMessageBoxResult : std::uint8_t
{
  None,
  Ok,
  Cancel,
  Yes,
  No
};

/// \brief App-owned state of a message box shown with plUiContext::ShowMessageBox().
struct plUiMessageBox
{
  plUiString m_sTitle;
  plUiString m_sText;
  plUiMessageBoxButtons m_Buttons = plUiMessageBoxButtons::Ok;
  plUiVec2 m_vSize = plUiVec2(440.0f, 190.0f);
  bool m_bOpen = false;

  void Open(plUiStringView sTitle, plUiStringView sText, plUiMessageBoxButtons buttons = plUiMessageBoxButtons::Ok)
  {
    m_sTitle = sTitle;
    m_sText = sText;
    m_Buttons = buttons;
    m_bOpen = true;
  }
};

/// \brief App-owned state of a single-line input dialog shown with plUiContext::ShowInputDialog().
struct plUiInputDialog
{
  plUiString m_sTitle;
  plUiString m_sPrompt;
  plUiString m_sText;
  std::uint32_t m_uiMaxLength = 128;
  plUiVec2 m_vSize = plUiVec2(440.0f, 200.0f);
  bool m_bOpen = false;

  void Open(plUiStringView sTitle, plUiStringView sPrompt, plUiStringView sInitialText = plUiStringView())
  {
    m_sTitle = sTitle;
    m_sPrompt = sPrompt;
    m_sText = sInitialText;
    m_bOpen = true;
  }
};

/// \brief One tab of plUiContext::TabBar().
struct plUiTabItem
{
  plUiStringView m_sLabel;
  plUiStringView m_sBadge; ///< short text in a pill after the label, such as a count. Empty shows none.
  bool m_bClosable = false;
};

/// \brief One segment of plUiContext::StatusBar().
struct plUiStatusSegment
{
  plUiStringView m_sText;
  const char* m_szIconPath = nullptr;
  plUiStringView m_sTooltip;
  bool m_bRightAligned = false;
  bool m_bClickable = false;
  bool m_bAccent = false; ///< draws the text in the accent ink
  float m_fMinWidth = 0.0f;
};

/// \brief How a canvas behaves.
/// \experimental The canvas (plUiCanvasDesc, plUiCanvasState, plUiCanvas, BeginCanvas(), CanvasNode()) is outside the
/// semantic versioning promise until the node editor settles: it may change in a minor version.
struct plUiCanvasDesc
{
  float m_fMinZoom = 0.25f;
  float m_fMaxZoom = 3.0f;
  float m_fGridPitch = 0.0f; ///< canvas units between grid dots; 0 draws no grid
  bool m_bFrame = false;     ///< draw a surface and an outline around the view
};

/// \brief Where a canvas looks and how close, kept by the caller between frames. Canvas units are the units nodes are placed
/// in; at zoom 1 one canvas unit is one logical pixel.
/// \experimental See plUiCanvasDesc.
struct PLUI_WIDGETS_API plUiCanvasState
{
  plUiVec2 m_vPan = plUiVec2::MakeZero(); ///< the canvas point at the view's top-left
  float m_fZoom = 1.0f;

  /// Zooms to fNewZoom (clamped to the desc's limits) keeping the canvas point under vViewPoint (relative to the view's
  /// top-left) where it is.
  void Zoom(float fNewZoom, const plUiVec2& vViewPoint, const plUiCanvasDesc& desc = {});

  /// Zooms and pans so canvasRect plus fPadding (window pixels) fills a view of vViewSize, never zooming in past 1.
  void Frame(const plUiRect& canvasRect, const plUiVec2& vViewSize, float fPadding = 32.0f, const plUiCanvasDesc& desc = {});

  /// Pans the least so canvasRect is inside a view of vViewSize at the current zoom.
  void PanToShow(const plUiRect& canvasRect, const plUiVec2& vViewSize);
};

/// One frame's mapping between canvas units and window coordinates, from plUiContext::BeginCanvas().
/// \experimental See plUiCanvasDesc.
struct plUiCanvas
{
  plUiRect m_View = plUiRect(0, 0, 0, 0); ///< the visible part, in window coordinates
  plUiVec2 m_vPan = plUiVec2::MakeZero();
  float m_fZoom = 1.0f;

  plUiVec2 ToScreen(const plUiVec2& vCanvas) const { return plUiVec2(m_View.x, m_View.y) + (vCanvas - m_vPan) * m_fZoom; }
  plUiRect ToScreen(const plUiRect& canvasRect) const
  {
    const plUiVec2 v = ToScreen(plUiVec2(canvasRect.x, canvasRect.y));
    return plUiRect(v.x, v.y, canvasRect.width * m_fZoom, canvasRect.height * m_fZoom);
  }
  plUiVec2 ToCanvas(const plUiVec2& vScreen) const { return m_vPan + (vScreen - plUiVec2(m_View.x, m_View.y)) / m_fZoom; }
  float Scale(float fCanvas) const { return fCanvas * m_fZoom; }
};

/// \brief Where an anchored popup goes relative to its anchor rect. It flips to the other side when there is no room.
enum class plUiPopupPlacement : std::uint8_t
{
  Below, ///< under the anchor, or above it
  Right, ///< right of the anchor, or left of it
  Point  ///< down and right from the anchor's top-left corner, or up and left of it
};

/// \brief Immediate-mode widget context built strictly on top of UiCore.
///
/// Manages interaction state (hot/active/focused widget IDs), theme, font slots, scroll areas, and a z-ordered popup
/// stack (dropdown lists, menus, context menus, modal dialogs and tooltips). Every widget call must happen between
/// BeginFrame() and EndFrame().
///
/// Popups are recorded into their own draw section and EndFrame() moves them after everything else, so they cover the
/// main pass whenever they are begun. While a popup is open, the widgets underneath are not hot and ignore clicks. A
/// press outside the non-modal popups closes them and is consumed; Escape closes the topmost popup.
class PLUI_WIDGETS_API plUiContext
{
public:
  plUiContext();
  ~plUiContext();

  /// Uses pFont for slot. The context keeps the pointer: the font must outlive the context, or be replaced first.
  void SetFont(plUiFontSlot slot, const plUiFontData* pFont, plUiTextureId uiTextureId);

  /// Begins a UI frame bound to ref_builder, theme, and input. The viewport (the area popups stay inside) is the one
  /// SetViewport() gave, or else the builder's base clip divided by the input's DPI scale.
  void BeginFrame(plUiDrawBuilder& ref_builder, const plUiTheme& theme, const plUiInputState& input, float fTimeSeconds);

  /// Begins a UI frame with an explicit viewport in logical units.
  void BeginFrame(plUiDrawBuilder& ref_builder, const plUiTheme& theme, const plUiInputState& input, float fTimeSeconds, const plUiRect& viewport);

  /// Moves the popup sections above the main pass, draws the tooltip and updates end-of-frame active state.
  void EndFrame();

  /// The builder of the frame in progress. Only valid between BeginFrame() and EndFrame().
  plUiDrawBuilder& GetBuilder() { return *m_pBuilder; }
  const plUiTheme& GetTheme() const { return m_Theme; }
  const plUiInputState& GetInput() const { return m_Input; }

  float GetTime() const { return m_fTime; }

  /// Sets the window area in logical units for all following frames. A zero-sized rect goes back to the automatic one.
  void SetViewport(const plUiRect& viewport);
  const plUiRect& GetViewport() const { return m_Viewport; }

  // --- Host services ---
  /// The host's clipboard and redraw services. Without one, a default that does nothing is used. The context keeps the
  /// pointer: the services must outlive the context, or be replaced first.
  void SetPlatformServices(plUiPlatformServices* pServices) { m_pServices = pServices; }
  plUiPlatformServices& GetPlatformServices() { return m_pServices != nullptr ? *m_pServices : m_DefaultServices; }

  /// Asks the host for another frame within fDelaySeconds even without input (animations, caret blink).
  void RequestRedraw(float fDelaySeconds = 0.0f) { GetPlatformServices().RequestRedraw(fDelaySeconds); }

  /// The cursor a widget asked for this frame. BeginFrame() resets it to Arrow; the host applies it after EndFrame().
  void SetCursor(plUiCursor cursor) { m_RequestedCursor = cursor; }
  plUiCursor GetRequestedCursor() const { return m_RequestedCursor; }

  // --- Fonts ---
  /// The font in slot, falling back to Body. May be nullptr before fonts are set.
  const plUiFontData* GetFont(plUiFontSlot slot) const { return GetFontEntry(slot).m_pFont; }
  plUiTextureId GetFontTexture(plUiFontSlot slot) const { return GetFontEntry(slot).m_uiTextureId; }

  // --- Widget identity ---
  /// Hashes sLabel with the ID stack, so the same label under different PushId() scopes gives different IDs. Never 0.
  plUiId GetId(plUiStringView sLabel) const;
  plUiId GetId(std::uint64_t uiIndex) const;
  void PushId(plUiStringView sScope);
  void PushId(std::uint64_t uiIndex);
  void PopId();

  /// An ID derived from parent and sPart, independent of the ID stack. Never 0.
  static plUiId MakeSubId(plUiId parent, plUiStringView sPart);

  /// The widget the mouse is pressing or dragging, or 0.
  plUiId GetActiveId() const { return m_uiActiveId; }

  /// For custom widgets: starts a drag on id when button was pressed this frame, so no other widget reacts to the mouse
  /// until the button is released. Returns false when another widget holds the mouse already. The drag ends by itself
  /// once every button is up; EndDrag() ends it sooner.
  bool BeginDrag(plUiId id, plUiMouseButton button = plUiMouseButton::Left);

  /// Ends id's drag. Does nothing when id is not dragging.
  void EndDrag(plUiId id);

  /// Whether id holds the mouse (from BeginDrag() or a pressed button).
  bool IsDragging(plUiId id) const { return id != 0 && m_uiActiveId == id; }

  PLUI_DEPRECATED("Use BeginDrag() and EndDrag(); SetActiveId() becomes private.")
  void SetActiveId(plUiId uiId) { m_uiActiveId = uiId; }

  // --- Keyboard focus ---
  void SetFocus(plUiId id) { m_uiFocusedInputId = id; }
  bool HasFocus(plUiId id) const { return id != 0 && m_uiFocusedInputId == id; }
  plUiId GetFocusId() const { return m_uiFocusedInputId; }
  void ClearFocus() { m_uiFocusedInputId = 0; }

  /// Adds id to this frame's Tab order. Returns whether it holds the keyboard focus. While a modal is open, Tab moves
  /// only between the stops registered inside it (and popups above it).
  bool FocusTabStop(plUiId id);

  /// Whether any widget has the keyboard focus.
  bool HasAnyFocus() const { return m_uiFocusedInputId != 0; }

  PLUI_DEPRECATED("Use GetFocusId().") plUiId GetFocusedInputId() const { return GetFocusId(); }
  PLUI_DEPRECATED("Use ClearFocus().") void ClearFocusedInput() { ClearFocus(); }
  PLUI_DEPRECATED("Use HasAnyFocus().") bool HasFocusedInput() const { return HasAnyFocus(); }

  /// Whether focus rings are shown: after keyboard navigation, until the next mouse press.
  bool IsFocusVisible() const { return m_bFocusVisible; }

  /// Text widgets call this every frame they hold the focus, so shortcuts and menus know typing is going on.
  void MarkTextInput(plUiId id) { m_uiTextInputId = id; }

  /// Whether the focused widget is a text field (see MarkTextInput()).
  bool IsTextInputFocused() const { return m_uiTextInputId != 0 && m_uiTextInputId == m_uiFocusedInputId; }

  /// Text widgets call this every frame they hold the focus, with their caret in logical pixels, so the host can place
  /// the IME's candidate window there. bAllowIme is false for fields that take no composed text. Ignored unless id has
  /// the focus.
  void SetTextInputCaret(plUiId id, const plUiRect& caretRect, bool bAllowIme = true);

  /// What the focused text field asked for this frame. BeginFrame() resets it; the host applies it after EndFrame().
  const plUiTextInputRequest& GetTextInputRequest() const { return m_TextInputRequest; }

  /// Whether widgets drawn now receive keys: they are on the topmost layer and no menu bar holds the keyboard.
  bool IsKeyboardLayer() const;

  // --- Hover, press and click ---
  static bool Hit(const plUiRect& rect, const plUiVec2& vPoint);

  /// Whether the mouse is over rect, inside the current scroll clip, on the layer being drawn, and nothing holds the mouse.
  bool IsHot(const plUiRect& rect) const;
  bool WasClicked(const plUiRect& rect) const;

  /// Standard press logic for widget id over rect: hovered when the mouse is over it and nothing else holds the mouse,
  /// held while the press that started on it lasts, and returns true when that press is released over rect.
  bool ButtonBehavior(plUiId id, const plUiRect& rect, bool* out_pHovered = nullptr, bool* out_pHeld = nullptr, plUiMouseButton button = plUiMouseButton::Left);

  /// The last widget that ran ButtonBehavior() and whether it was hovered, for SetTooltip().
  plUiId GetLastItemId() const { return m_uiLastItemId; }
  bool IsLastItemHovered() const { return m_uiLastItemId != 0 && m_uiHoveredId == m_uiLastItemId; }

  /// Limits hit testing to rect (intersected with the current limit) until the matching PopHitClip().
  void PushHitClip(const plUiRect& rect);
  void PopHitClip();

  // --- Typography & Chrome ---
  void Label(plUiFontSlot slot, const plUiRect& rect, plUiStringView sText, float fSize, const plUiColor8& color,
    plUiTextHAlign::Enum hAlign = plUiTextHAlign::Left, plUiTextVAlign::Enum vAlign = plUiTextVAlign::Center, bool bWrap = false);
  float MeasureTextWidth(plUiFontSlot slot, plUiStringView sText, float fSize) const;

  /// The width of the widest line and the height of all lines of sText, broken at fWrapWidth (0: only at line breaks)
  /// exactly as Label() with bWrap breaks it in a rect that wide.
  plUiVec2 MeasureText(plUiFontSlot slot, plUiStringView sText, float fSize, float fWrapWidth = 0.0f) const;

  /// The height of sText wrapped at fWrapWidth: what a wrapping Label() of that width needs.
  float MeasureTextHeight(plUiFontSlot slot, plUiStringView sText, float fSize, float fWrapWidth) const { return MeasureText(slot, sText, fSize, fWrapWidth).y; }

  /// sText cut at the end with "..." so it fits fWidth; unchanged when it fits already.
  void ElideText(plUiFontSlot slot, plUiStringView sText, float fSize, float fWidth, plUiString& out_sText) const;
  float MeasureMaxTextWidth(plUiFontSlot slot, plUiSpan<const plUiStringView> texts, float fSize) const;
  /// A one-pixel line w wide whose left end is at (x, y).
  void HLine(float x, float y, float w, const plUiColor8& color);

  /// A one-pixel line h tall whose top end is at (x, y).
  void VLine(float x, float y, float h, const plUiColor8& color);

  /// A section title w wide with its top-left at (x, y), and a rule under it.
  void SectionHeader(float x, float y, float w, plUiStringView sTitle);

  /// A hairline across the middle of rect: horizontal, or vertical when bVertical is set.
  void Separator(const plUiRect& rect, bool bVertical = false);

  /// Draws the theme's focus ring around rect when the focus is visible.
  void DrawFocusRing(const plUiRect& rect, const plUiVec4& vRadii);

  // --- Interactive Controls ---
  // Every control is a Tab stop. Buttons, checkboxes and toggles activate with Space or Enter when focused; segmented
  // controls, radios, sliders and steppers step with the arrow keys. The overloads without an id derive one from the
  // label or from the address of the value they edit.
  bool Button(const plUiRect& rect, plUiStringView sLabel, bool bPrimary = false, const char* szIconPath = nullptr, bool bDisabled = false);

  /// A push button. Returns true on the frame it is clicked (or activated with Enter or Space).
  bool Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, const plUiButtonOptions& options = {});

  PLUI_DEPRECATED("Use Button(id, rect, sLabel, plUiButtonOptions).")
  bool Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool bPrimary, const char* szIconPath = nullptr, bool bDisabled = false);

  PLUI_DEPRECATED("Use Button(id, rect, sLabel, plUiButtonOptions).")
  bool Button(plUiId id, const plUiRect& rect, plUiStringView sLabel, plUiButtonStyle style, const char* szIconPath = nullptr, bool bDisabled = false,
    const plUiColor8* pIconColor = nullptr);
  /// A slider for ref_fValue in [fMin, fMax]; id 0 derives the id from sLabel. sUnit follows the value in its read-out, such as "px" or "%".
  bool Slider(plUiId id, const plUiRect& rect, plUiStringView sLabel, float& ref_fValue, float fMin, float fMax, plUiStringView sUnit = {});
  bool Toggle(float x, float y, plUiStringView sLabel, bool& ref_bValue);
  /// A switch with sLabel to its right, at the left of rect and centred in its height. Returns whether it flipped.
  bool Toggle(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool& ref_bValue, const plUiToggleOptions& options = {});

  PLUI_DEPRECATED("Use Toggle(id, rect, sLabel, ref_bValue).")
  bool Toggle(plUiId id, float x, float y, plUiStringView sLabel, bool& ref_bValue);
  bool Segmented(const plUiRect& rect, plUiSpan<const char* const> labels, std::uint32_t& ref_uiIndex);
  bool Segmented(plUiId id, const plUiRect& rect, plUiSpan<const char* const> labels, std::uint32_t& ref_uiIndex);
  bool Checkbox(float x, float y, plUiStringView sLabel, bool& ref_bChecked, bool bDisabled = false);
  /// A checkbox with sLabel to its right, at the left of rect and centred in its height. Returns whether it flipped.
  bool Checkbox(plUiId id, const plUiRect& rect, plUiStringView sLabel, bool& ref_bChecked, const plUiToggleOptions& options = {});

  PLUI_DEPRECATED("Use Checkbox(id, rect, sLabel, ref_bChecked, {.m_bDisabled = ...}).")
  bool Checkbox(plUiId id, float x, float y, plUiStringView sLabel, bool& ref_bChecked, bool bDisabled = false);

  /// Radios that share ref_uiSelected form a group; the arrow keys move the selection and focus through the group.
  bool Radio(float x, float y, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected);
  /// One radio button, at the left of rect and centred in its height. Choosing it sets ref_uiSelected to uiOption.
  /// The arrow keys skip disabled radios. Returns whether the selection changed.
  bool Radio(plUiId id, const plUiRect& rect, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected, const plUiToggleOptions& options = {});

  PLUI_DEPRECATED("Use Radio(id, rect, sLabel, uiOption, ref_uiSelected).")
  bool Radio(plUiId id, float x, float y, plUiStringView sLabel, std::uint32_t uiOption, std::uint32_t& ref_uiSelected);
  bool TextInput(std::uint32_t uiInputId, const plUiRect& rect, plUiString& ref_sText, plUiStringView sPlaceholder, bool bSearch = false, std::uint32_t uiMaxLength = 48);
  bool NumericStepper(const plUiRect& rect, std::int32_t& ref_iValue, std::int32_t iMin, std::int32_t iMax, std::int32_t iStep, plUiStringView sUnit = {});
  bool NumericStepper(plUiId id, const plUiRect& rect, std::int32_t& ref_iValue, std::int32_t iMin, std::int32_t iMax, std::int32_t iStep, plUiStringView sUnit = {});

  /// Draws the trigger and, while open, its list on the popup layer. ref_bOpen mirrors whether the list is open; setting
  /// it opens the list. Returns whether the list is open.
  bool Dropdown(const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected, bool& ref_bOpen);

  /// Dropdown whose open state lives in the popup stack. Space, Enter or Alt+Down open the list, Up and Down change
  /// the selection while it is closed; in the open list Up, Down, Home, End, PageUp and PageDown move, Enter picks and a
  /// typed letter jumps to the next item starting with it. The list scrolls past m_fDropdownMaxHeight and flips above the
  /// trigger when there is no room below. Returns whether the selection changed.
  bool Dropdown(plUiId id, const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected);
  void ProgressBar(const plUiRect& rect, float fFraction, bool bIndeterminate = false);

  /// A square toolbar button showing an icon, with a tooltip. bToggled draws it latched.
  bool IconButton(plUiId id, const plUiRect& rect, const plUiButtonOptions& options);

  PLUI_DEPRECATED("Use IconButton(id, rect, {.m_szIconPath = ..., .m_sTooltip = ...}).")
  bool IconButton(plUiId id, const plUiRect& rect, const char* szIconPath, plUiStringView sTooltip = plUiStringView(), bool bToggled = false, bool bDisabled = false);

  /// Text in the accent ink that shows the Hand cursor and an underline on hover. Returns true when clicked.
  bool Link(const plUiRect& rect, plUiStringView sText);
  bool Link(plUiId id, const plUiRect& rect, plUiStringView sText);

  // --- Popups ---
  /// Opens popup id above the layer being drawn, closing the non-modal popups above that layer.
  void OpenPopup(plUiId id);

  /// Closes popup id and every popup above it.
  void ClosePopup(plUiId id);
  bool IsPopupOpen(plUiId id) const;
  bool IsAnyPopupOpen() const { return !m_PopupStack.empty(); }

  /// Whether popup id was closed during this frame (by a click outside, Escape or ClosePopup()).
  bool WasPopupClosedThisFrame(plUiId id) const;

  /// Begins the open popup id at rect, moved to stay inside the viewport, with the standard popup card behind it.
  /// Returns false while the popup is closed; call EndPopup() only after true.
  bool BeginPopup(plUiId id, const plUiRect& rect);

  /// Begins the open popup id with vSize next to anchor (see plUiPopupPlacement).
  bool BeginPopupAnchored(plUiId id, const plUiRect& anchor, const plUiVec2& vSize, plUiPopupPlacement placement);
  void EndPopup();

  /// The rect of the popup or modal being drawn, and the area inside it for content.
  plUiRect GetPopupRect() const;
  plUiRect GetPopupContentRect() const;

  // --- Modal dialogs ---
  /// Begins modal id: a dimmed backdrop over the window and a centred card of vSize with a title bar. With pOpen, the
  /// modal opens while *pOpen is true, gets a close button, and Escape or the button set *pOpen to false. Without
  /// pOpen, OpenPopup(id) opens it. Tab moves only inside the modal. Returns false while closed; call EndModal()
  /// only after true. GetPopupContentRect() gives the content area. An empty sTitle draws no title bar and the content
  /// area is the whole card, for dialogs that lay out their own title.
  bool BeginModal(plUiId id, plUiStringView sTitle, const plUiVec2& vSize, bool* pOpen = nullptr);
  void EndModal();

  /// Shows ref_box while ref_box.m_bOpen. Returns the button that closed it once (Escape gives Cancel, or No for Yes/No,
  /// or Ok for Ok alone), otherwise None. The first button has the focus, so Enter picks it.
  plUiMessageBoxResult ShowMessageBox(plUiMessageBox& ref_box);

  /// Shows ref_dialog while ref_dialog.m_bOpen: a prompt, a text field with the focus, OK and Cancel. Enter is OK.
  /// Returns Ok or Cancel once when it closes, otherwise None.
  plUiMessageBoxResult ShowInputDialog(plUiInputDialog& ref_dialog);

  // --- Tooltips ---
  /// Shows sText below the mouse after it rests on widget owner for m_fTooltipDelay seconds. Call it after the widget;
  /// a press hides it until the mouse leaves. While waiting, it asks the host for a redraw when the delay ends.
  void Tooltip(plUiId owner, plUiStringView sText);

  /// A tooltip with a semibold sTitle over sBody, which wraps at m_fTooltipMaxWidth. Timing as Tooltip().
  void Tooltip(plUiId owner, plUiStringView sTitle, plUiStringView sBody);

  /// Tooltip() for the last widget (GetLastItemId()).
  void SetTooltip(plUiStringView sText);

  /// The owner of the tooltip drawn this frame, or 0.
  plUiId GetShownTooltipOwner() const { return m_uiShownTooltipOwner; }

  /// Where the tooltip was drawn this frame. Zero-sized while none shows; valid after EndFrame().
  const plUiRect& GetShownTooltipRect() const { return m_ShownTooltipRect; }

  // --- Actions, menus and shortcuts ---
  /// Runs the actions whose shortcuts were pressed this frame and removes those key events from the input. Nothing runs
  /// while a modal is open. Text fields block shortcuts that do not WorksWhileTyping().
  std::uint32_t ProcessShortcuts(plUiActionRegistry& ref_actions);

  /// Begins a menu bar across rect. Alt (pressed and released alone) or F10 focuses it; Left and Right move between
  /// menus, Enter, Space or Down open one. While a menu is open, hovering another title switches to it.
  void BeginMenuBar(const plUiRect& rect);
  void EndMenuBar();

  /// In a menu bar, a title that opens a menu; in a menu, an item that opens a submenu to its side. Returns true while
  /// the menu is open; then fill it with MenuItem() and friends and call EndMenu().
  bool BeginMenu(plUiStringView sLabel, bool bEnabled = true);
  void EndMenu();

  /// A menu entry. Returns true on the frame it is chosen (click, or Enter on the highlighted item), which also closes
  /// the menus. Up and Down move the highlight, Right opens a submenu and Left closes it.
  bool MenuItem(plUiStringView sLabel, const plUiMenuItemOptions& options = {});

  PLUI_DEPRECATED("Use MenuItem(sLabel, {.m_sShortcut = ..., .m_bEnabled = ..., .m_bChecked = ...}).")
  bool MenuItem(plUiStringView sLabel, plUiStringView sShortcut, bool bEnabled = true, bool bChecked = false);

  /// A menu entry for ref_action: its label, shortcut text, enabled and checked state, with an optional icon (see
  /// plUiIcons). Choosing it triggers the action.
  bool MenuItem(plUiAction& ref_action, const char* szIconPath = nullptr);
  void MenuSeparator();

  /// Draws an icon (see plUiIcons) in the icon slot of the next menu item. A checked item shows its check mark instead.
  PLUI_DEPRECATED("Use plUiMenuItemOptions::m_szIconPath.")
  void SetNextMenuItemIcon(const char* szIconPath) { m_szNextMenuIcon = szIconPath; }

  /// The width of the next menu or context menu begun, at least; menus are otherwise as wide as their widest item. The
  /// next BeginMenu() or BeginContextMenu() uses it up, also when that menu is closed.
  void SetNextMenuWidth(float fWidth) { m_fNextMenuWidth = fWidth; }

  /// Opens menu id at the mouse when the right button is released over triggerRect. Returns true while it is open;
  /// then fill it like a menu and call EndContextMenu().
  bool BeginContextMenu(plUiId id, const plUiRect& triggerRect);
  void EndContextMenu();

  bool IsMenuBarFocused() const { return m_uiBarFocusId != 0; }

  // --- Containers & Feedback ---
  /// Begins a clipped scrollable region. Returns the inner content top Y offset by ref_fScrollY. With bFrame false the
  /// region draws no background or outline and its content starts at the region's top-left without padding.
  float BeginScrollArea(const plUiRect& rect, float fContentHeight, float& ref_fScrollY, bool bFrame = true);

  /// Begins a clipped region that scrolls vertically. Returns the content origin: the region's top-left, padded when
  /// framed, moved up by ref_fScrollY.
  plUiVec2 BeginScrollArea(plUiId id, const plUiRect& rect, float fContentHeight, float& ref_fScrollY, const plUiScrollAreaOptions& options = {});

  PLUI_DEPRECATED("Use BeginScrollArea(id, rect, fContentHeight, ref_fScrollY, plUiScrollAreaOptions), which returns the origin.")
  float BeginScrollArea(plUiId id, const plUiRect& rect, float fContentHeight, float& ref_fScrollY, bool bFrame);
  void EndScrollArea();

  PLUI_DEPRECATED("Use EndScrollArea(); it ignored these parameters.")
  void EndScrollArea(const plUiRect& rect, float fContentHeight, float fScrollY);

  /// Begins a region scrolling in both directions. Scrollbars appear for the directions vContentSize overflows; the
  /// thumbs drag, a press on a track pages, the wheel scrolls (x and y). When the content shrinks, the offset glides back
  /// to the new end. Returns the content origin (the region's top-left, padded when bFrame, minus the offset).
  ///
  /// With bDragToPan the content can be dragged like a canvas in a node editor: the middle button pans from anywhere in
  /// the view, the left button from wherever no widget inside took the press.
  plUiVec2 BeginScrollArea2D(plUiId id, const plUiRect& rect, const plUiVec2& vContentSize, plUiVec2& ref_vScroll, const plUiScrollAreaOptions& options = {});

  PLUI_DEPRECATED("Use BeginScrollArea2D(id, rect, vContentSize, ref_vScroll, plUiScrollAreaOptions).")
  plUiVec2 BeginScrollArea2D(plUiId id, const plUiRect& rect, const plUiVec2& vContentSize, plUiVec2& ref_vScroll, bool bFrame, bool bDragToPan = false);
  void EndScrollArea2D();

  /// Begins an endless canvas, the view of a node editor. It has no edges: the middle button pans from anywhere in the
  /// view, the left button from wherever no node or widget inside took the press, and a horizontal wheel or Shift+wheel
  /// pans sideways. The wheel zooms about the mouse, between the desc's limits. Draw the content through the returned
  /// mapping (ToScreen() and Scale()); it is clipped to the view. A grid of dots that thins out as it zooms out is drawn
  /// when the desc asks for one. Zoom, frame and pan the canvas between frames through plUiCanvasState.
  /// \experimental See plUiCanvasDesc.
  plUiCanvas BeginCanvas(plUiId id, const plUiRect& rect, plUiCanvasState& ref_state, const plUiCanvasDesc& desc = plUiCanvasDesc());
  void EndCanvas();

  /// A node on the innermost canvas at ref_vPos (canvas units) of vSize. Dragging it with the left button moves
  /// ref_vPos with the mouse. Returns true on the press, so the caller can select it. out_pDragging is true while it is
  /// held and has moved.
  /// \experimental See plUiCanvasDesc.
  bool CanvasNode(plUiId id, plUiVec2& ref_vPos, const plUiVec2& vSize, bool* out_pHovered = nullptr, bool* out_pDragging = nullptr);

  /// The visible part of the innermost scroll area being drawn, in window coordinates.
  plUiRect GetScrollViewRect() const;

  /// Changes ref_fScroll the least so the item [fItemStart, fItemStart + fItemSize) in content coordinates is visible
  /// in a view of fViewSize.
  static void ScrollToMakeVisible(float& ref_fScroll, float fViewSize, float fItemStart, float fItemSize);
  static void ScrollToMakeVisible(plUiVec2& ref_vScroll, const plUiVec2& vViewSize, const plUiRect& itemInContent);

  bool TreeNode(const plUiRect& rect, std::uint32_t uiDepth, plUiStringView sLabel, bool bSelected, bool* pExpanded = nullptr);

  /// Tree row. Click or Enter/Space selects (returns true) and flips *pExpanded; Right expands and Left collapses.
  bool TreeNode(plUiId id, const plUiRect& rect, std::uint32_t uiDepth, plUiStringView sLabel, bool bSelected, bool* pExpanded = nullptr);
  /// A pill with sLabel whose left edge is at x and top at y. Returns its width, so badges can be laid out in a row.
  float Badge(float x, float y, plUiStringView sLabel, const plUiColor8& accentColor);

  /// A box with a title and body text. With bDismissible it has a close button; returns true on the frame it was
  /// dismissed (the caller stops drawing it).
  bool Callout(const plUiRect& rect, plUiStringView sTitle, plUiStringView sBody, bool bDismissible = true);
  bool Callout(plUiId id, const plUiRect& rect, plUiStringView sTitle, plUiStringView sBody, bool bDismissible = true);

  /// Splits rect into two panes with a draggable handle between them (see plUiSplitterOptions). ref_fSplit is pane A's
  /// size, kept within m_fMinA and room for m_fMinB. Double-clicking the handle resets it to m_fDefaultSplit. The handle
  /// is a Tab stop: the arrows across it move it 10 px (50 with Shift), Home and End give pane A or pane B its minimum,
  /// and Enter resets it. Returns the two panes and whether the split changed.
  plUiSplitterResult Splitter(plUiId id, const plUiRect& rect, float& ref_fSplit, const plUiSplitterOptions& options = {});

  PLUI_DEPRECATED("Use Splitter(id, rect, ref_fSplit, plUiSplitterOptions), which returns the panes.")
  bool Splitter(plUiId id, const plUiRect& rect, bool bVertical, float& ref_fSplit, float fMinA, float fMinB, plUiRect& out_rectA,
    plUiRect& out_rectB, float fDefaultSplit = -1.0f);

  /// A row of tabs. Tabs that do not fit scroll with arrow buttons and the wheel. A click selects; when focused, Left
  /// and Right move the selection and Home and End jump to the ends. The close button, a middle click or Delete on the
  /// selected tab sets *out_pClosedIndex for a closable tab (otherwise plUiInvalidIndex). Returns whether the selection
  /// changed. Without closable tabs, leave out_pClosedIndex out.
  bool TabBar(plUiId id, const plUiRect& rect, plUiSpan<const plUiTabItem> items, std::uint32_t& ref_uiSelected, std::uint32_t* out_pClosedIndex = nullptr);

  PLUI_DEPRECATED("Pass a pointer, or nothing when no tab is closable.")
  bool TabBar(plUiId id, const plUiRect& rect, plUiSpan<const plUiTabItem> items, std::uint32_t& ref_uiSelected, std::uint32_t& out_uiClosedIndex)
  {
    return TabBar(id, rect, items, ref_uiSelected, &out_uiClosedIndex);
  }

  /// A status bar: left segments flow from the left edge, right-aligned ones from the right edge. Returns the index of
  /// the clickable segment clicked this frame, or plUiInvalidIndex.
  std::uint32_t StatusBar(const plUiRect& rect, plUiSpan<const plUiStatusSegment> segments);

  // --- Side sheets ---
  /// Begins side sheet id: a panel fWidth wide along the right edge of the viewport over a dimmed backdrop, with sTitle
  /// and a close button in its header. It opens while *pOpen is true and is modal: Tab stays inside it, and Escape, the
  /// close button or a press on the backdrop close it and set *pOpen to false. Returns false while closed; call
  /// EndSideSheet() only after true. GetPopupContentRect() is the body between the header and the footer (scroll it
  /// with BeginScrollArea(..., false)). fFooterHeight > 0 reserves a footer row for SideSheetButtons().
  bool BeginSideSheet(plUiId id, plUiStringView sTitle, float fWidth, bool* pOpen, float fFooterHeight = 60.0f);
  void EndSideSheet();

  /// The footer row of the side sheet being drawn, empty without a footer.
  plUiRect GetSideSheetFooterRect() const { return m_SideSheetFooter; }

  /// Buttons right-aligned in the side sheet's footer, in the order given (the last is the rightmost, usually the
  /// primary action). Each is as wide as its label. Returns the index of the button clicked, or plUiInvalidIndex.
  std::uint32_t SideSheetButtons(plUiSpan<const plUiSheetButton> buttons);

  // --- Compact display widgets ---
  /// The size of chip as Chip() draws it.
  plUiVec2 MeasureChip(const plUiChip& chip) const;

  /// A pill with a label and optionally an icon and a count, with its top-left at vPos. With bClickable it highlights
  /// on hover, is a Tab stop and returns true when clicked.
  bool Chip(plUiId id, const plUiVec2& vPos, const plUiChip& chip, bool bClickable = true);

  /// Chips flowing left to right from rect's top-left and wrapping at rect.width (rect.height is not used). Returns the
  /// height they take. out_pClicked gets the index of the chip clicked this frame, or plUiInvalidIndex.
  float ChipList(plUiId id, const plUiRect& rect, plUiSpan<const plUiChip> chips, std::uint32_t* out_pClicked = nullptr, bool bClickable = true);

  /// The width KeyHint() takes for sKeys.
  float MeasureKeyHint(plUiStringView sKeys) const;

  /// A key or shortcut such as "Ctrl+K" in a small outlined box, its left edge at x and centred on fCenterY. Draws in
  /// the dim text colour, or pColor. Returns its width.
  float KeyHint(float x, float fCenterY, plUiStringView sKeys, const plUiColor8* pColor = nullptr);

  /// A line through values from left to right, scaled from fMin (bottom) to fMax (top), with a soft fill under it and a
  /// dot on the last value. fMin == fMax scales to the values' own range. Draws in the accent ink, or pColor.
  void Sparkline(const plUiRect& rect, plUiSpan<const float> values, float fMin = 0.0f, float fMax = 0.0f, const plUiColor8* pColor = nullptr);

  /// Vertical bars, one per value, growing from the bottom and scaled to fMax (0: the largest value). Bars are at least
  /// 2 units wide; when they do not all fit, the first values are dropped so the newest stay on the right.
  void BarChart(const plUiRect& rect, plUiSpan<const float> values, float fMax = 0.0f, const plUiColor8* pColor = nullptr);

  /// A horizontal meter: fractions (of the full width, 0 to 1) stacked left to right in colors over a rounded track.
  void Meter(const plUiRect& rect, plUiSpan<const float> fractions, plUiSpan<const plUiColor8> colors);

  /// A small dim label above a value, as in detail panes, at rect's top-left; the value is cut with an ellipsis to fit
  /// rect.width. Returns the height used.
  float Fact(const plUiRect& rect, plUiStringView sLabel, plUiStringView sValue);

  /// A button with a main action and a chevron that opens a menu: fill the menu with BeginSplitButtonMenu(). sKeyHint
  /// shows a shortcut inside the main part. Returns which part was clicked.
  plUiSplitButtonResult SplitButton(plUiId id, const plUiRect& rect, plUiStringView sLabel, const plUiButtonOptions& options = {.m_Style = plUiButtonStyle::Primary});

  PLUI_DEPRECATED("Use SplitButton(id, rect, sLabel, plUiButtonOptions).")
  plUiSplitButtonResult SplitButton(plUiId id, const plUiRect& rect, plUiStringView sLabel, plUiButtonStyle style,
    const char* szIconPath = nullptr, bool bDisabled = false, plUiStringView sKeyHint = plUiStringView());

  /// The menu of split button id drawn at rect. Returns true while it is open; then fill it with MenuItem() and friends
  /// and call EndMenu().
  bool BeginSplitButtonMenu(plUiId id, const plUiRect& rect);

  /// The width TokenButton() takes for sValue.
  float MeasureTokenButton(plUiStringView sValue) const;

  /// A value in a sentence that opens a choice, such as the "Release" in "Build Release for x64": semibold text with
  /// a chevron and an underline that turns to the accent on hover. Returns true when clicked.
  bool TokenButton(plUiId id, const plUiRect& rect, plUiStringView sValue, bool bDisabled = false);

  /// A TokenButton() showing items[ref_uiSelected] that opens a menu of all items below it. Returns whether the
  /// selection changed.
  bool TokenDropdown(plUiId id, const plUiRect& rect, plUiSpan<const char* const> items, std::uint32_t& ref_uiSelected, bool bDisabled = false);

  /// A form whose label column fits the widest of labels, with the theme's spacing.
  plUiLayout::Form BeginForm(const plUiRect& bounds, plUiSpan<const plUiStringView> labels, float fRowHeight = 28.0f);

  /// Draws sLabel in the next form row and returns that row's field rect. sLabel also names the next widget for screen
  /// readers (SetNextAccessName()), so draw the row's field right after it.
  plUiRect FormRow(plUiLayout::Form& ref_form, plUiStringView sLabel, float fHeight = 0.0f);

  // --- Accessibility ---
  /// Builds the accessibility tree (GetAccessTree()) every frame while on. Off by default: a platform bridge turns it
  /// on when a screen reader asks, and tests or tools that read the tree turn it on themselves. Turning it off forgets
  /// the tree.
  void SetAccessibilityEnabled(bool bEnabled);
  bool IsAccessibilityEnabled() const { return m_bAccessEnabled; }

  /// The name of the tree's root node, usually the window title.
  void SetAccessibilityName(plUiStringView sName) { m_sAccessName = sName; }

  plUiAccessTree& GetAccessTree() { return m_AccessTree; }
  const plUiAccessTree& GetAccessTree() const { return m_AccessTree; }

  /// Adds a node for widget id under the current access group. Returns a builder to describe it, which does nothing
  /// while accessibility is off. A node whose rect lies outside the current scroll or clip area is marked Offscreen.
  plUiAccessBuilder Access(plUiId id, plUiAccessRole role, const plUiRect& rect);

  /// Adds a node like Access() and makes it the parent of the nodes added until EndAccessGroup().
  plUiAccessBuilder BeginAccessGroup(plUiId id, plUiAccessRole role, const plUiRect& rect, plUiStringView sName = plUiStringView());
  void EndAccessGroup();

  /// Names the next node added, overriding the name its widget gives, for example an icon button or a canvas node.
  void SetNextAccessName(plUiStringView sName);

  /// Describes the next node added (read after its name, like a tooltip).
  void SetNextAccessDescription(plUiStringView sDescription);

  /// Asks screen readers to say sText once, such as "Build finished, 2 warnings".
  void Announce(plUiStringView sText, plUiAccessLive live = plUiAccessLive::Polite);

  /// Reports node id as the focus to screen readers this frame instead of the focused widget, when that node is in the
  /// tree: the highlighted item of an open list or menu, or the focused row of a focused table. Call it while the
  /// widget that owns the node has the keyboard focus.
  void SetAccessFocus(plUiId id) { m_uiAccessFocus = id; }

  /// Whether a screen reader asked node id for one of uiActions (plUiAccessAction bits) this frame. Takes the request,
  /// so ask once per frame. Pressables, sliders, text edits and the data widgets already ask; custom widgets that
  /// declare actions ask here and act as if the user had done it.
  bool TakeAccessAction(plUiId id, std::uint32_t uiActions);

  /// Whether any screen reader request is waiting to be taken this frame, to skip looking for them cheaply.
  bool HasAccessRequests() const { return !m_AccessRequests.empty(); }

  /// Like TakeAccessAction(), and returns the whole request, for SetValue and SetTextSelection.
  bool TakeAccessRequest(plUiId id, std::uint32_t uiActions, plUiAccessRequest& out_request);

private:
  struct FontEntry
  {
    const plUiFontData* m_pFont = nullptr;
    plUiTextureId m_uiTextureId = plUiInvalidTextureId;
  };

  struct TabStop
  {
    plUiId m_Id = 0;
    std::int32_t m_iLayer = -1;
  };

  struct PopupEntry
  {
    plUiId m_Id = 0;
    bool m_bModal = false;
    plUiRect m_Rect = plUiRect(0, 0, 0, 0); ///< where it was last drawn; zero until then
    plUiVec2 m_vAnchor = plUiVec2::MakeZero();         ///< the mouse position when it opened
    std::uint32_t m_uiOpenFrame = 0;
    std::uint32_t m_uiBeginFrame = 0;
    plUiId m_uiRestoreFocus = 0;
  };

  struct PopupScope
  {
    plUiId m_Id = 0;
    std::int32_t m_iPrevLayer = -1;
    std::uint32_t m_uiFirstBatch = 0;
    plUiRect m_Rect;
    plUiRect m_ContentRect;
    bool m_bHidden = false;
    bool m_bAccessPushed = false; ///< the popup's accessibility node is the current parent
  };

  struct PopupDraw
  {
    plUiId m_Id = 0;
    bool m_bHidden = false;
    plUiArray<plUiDrawBatch> m_Batches;
  };

  struct ScrollFrame
  {
    plUiId m_Id = 0;
    plUiRect m_Rect;
    plUiRect m_View;
    plUiVec2 m_vContent;
    plUiVec2 m_vMax;
    float* m_pX = nullptr;
    float* m_pY = nullptr;
    bool m_bShowX = false;
    bool m_bShowY = false;
    bool m_bFrame = true;
    bool m_bPan = false;
    bool m_bAccessPushed = false;
  };

  struct CanvasFrame
  {
    plUiId m_Id = 0;
    plUiRect m_View;
    plUiCanvasState* m_pState = nullptr;
    plUiCanvasDesc m_Desc;
    plUiCanvas m_Canvas;
    bool m_bAccessPushed = false;
  };

  struct MenuState
  {
    plUiId m_PopupId = 0;
    std::int32_t m_iHighlight = -1;
    plUiSmallArray<std::uint8_t, 32> m_PrevItems; ///< flags of last frame's items
    plUiSmallArray<std::uint8_t, 32> m_Items;
    plUiVec2 m_vSize = plUiVec2::MakeZero(); ///< measured last frame
    float m_fNextWidth = 0.0f;
    bool m_bActivate = false;    ///< Enter chose the highlighted item this frame
    bool m_bOpenSubmenu = false; ///< Enter or Right opens the highlighted submenu this frame
    bool m_bHighlightFirst = false;
    std::uint32_t m_uiFrame = 0;
  };

  struct MenuScope
  {
    plUiId m_PopupId = 0;
    std::uint32_t m_uiState = 0;
    float m_fCursorY = 0.0f;
    plUiRect m_Rect;
    std::uint32_t m_uiItem = 0;
    bool m_bBarRoot = false;
  };

  struct RadioEntry
  {
    std::uint64_t m_uiGroup = 0;
    std::uint32_t m_uiOption = 0;
    plUiId m_Id = 0;
    bool m_bDisabled = false;
  };

  enum ItemFlags : std::uint8_t
  {
    ItemEnabled = 1,
    ItemSubmenu = 2
  };

  const FontEntry& GetFontEntry(plUiFontSlot slot) const;

  // Layers: -1 is the main pass, 0.. index the popup stack; -2 means no layer is under the mouse.
  std::int32_t GetTopLayer() const { return static_cast<std::int32_t>(m_PopupStack.size()) - 1; }
  std::int32_t GetTopModalLayer() const;
  std::int32_t ComputeHoverLayer() const;
  void UpdateHoverLayer() { m_iHoverLayer = ComputeHoverLayer(); }
  bool IsCurrentLayerHovered() const { return m_iCurrentLayer == m_iHoverLayer; }
  std::uint32_t FindPopup(plUiId id) const;
  void OpenPopupInternal(plUiId id, bool bModal);
  void ClosePopupsFrom(std::uint32_t uiIndex);
  plUiRect PlacePopup(const plUiRect& anchor, const plUiVec2& vSize, plUiPopupPlacement placement) const;
  plUiRect ClampToViewport(const plUiRect& rect) const;
  bool BeginPopupInternal(plUiId id, const plUiRect& rect, bool bHidden);
  void EndPopupInternal();
  void DrawPopupCard(const plUiRect& rect);
  void PushBatchSentinel();
  void FinishPopupDraws();
  void DrawTooltip();

  void ConsumeKey(plUiKey key);
  void ConsumeMousePresses();
  bool KeyPressed(plUiKey key, bool bAllowRepeat = true) const { return m_Input.WasKeyPressed(key, bAllowRepeat); }
  bool IsMouseInHitClip() const;

  /// Tab stop, press-to-focus, ButtonBehavior() and Space/Enter activation for a focusable pressable widget.
  bool PressableBehavior(plUiId id, const plUiRect& rect, bool bDisabled, bool* out_pHovered, bool* out_pHeld, bool* out_pFocused, bool bKeyActivate = true);
  bool WasPressedOn(plUiId id) const;

  // Menus
  std::uint32_t FindOrAddMenuState(plUiId popupId);
  bool BeginMenuPopup(plUiId popupId, const plUiRect& anchor, plUiPopupPlacement placement, bool bBarRoot);
  plUiRect NextMenuRow(float fHeight);
  void CloseMenuChain();
  bool MenuItemInternal(plUiStringView sLabel, plUiStringView sShortcut, bool bEnabled, bool bChecked, bool bSubmenu, plUiId subId);

  float BeginScrollFrame(plUiId id, const plUiRect& rect, const plUiVec2& vContent, float* pX, float* pY, bool bFrame, plUiVec2& out_vOrigin, bool bPan = false);
  void EndScrollFrame();

  // Accessibility
  void BeginAccessFrame();
  void EndAccessFrame();

  /// Takes the screen reader's queued requests for this frame: does Focus and Dismiss itself, and turns Toggle, and
  /// Expand or Collapse on a node not already in that state, into Press for the widget to take.
  void RouteAccessRequests();

  /// A focusable pressable widget's node: Focusable unless disabled, Disabled, and the Press and Focus actions.
  plUiAccessBuilder AccessPressable(plUiId id, plUiAccessRole role, const plUiRect& rect, plUiStringView sName, bool bDisabled);

  /// Makes b's node the parent of following nodes; returns whether it did, for PopAccessParent().
  bool PushAccessParent(const plUiAccessBuilder& b);
  void PopAccessParent(bool bPushed);

  /// The role, name and owner of the node the next BeginPopupInternal() adds for its popup.
  void SetNextPopupAccess(plUiAccessRole role, plUiStringView sName = plUiStringView(), plUiId ownerId = 0)
  {
    m_NextPopupRole = role;
    m_sNextPopupName = sName;
    m_NextPopupOwner = ownerId;
  }

  /// Adds the node of popup id at rect under the root and makes it the parent; returns whether it did.
  bool BeginPopupAccess(plUiId id, const plUiRect& rect, bool bModal, bool bHidden);

  plUiDrawBuilder* m_pBuilder = nullptr;
  plUiTheme m_Theme;
  plUiInputState m_Input;
  float m_fTime = 0.0f;
  float m_fDeltaTime = 0.0f;
  std::uint32_t m_uiFrame = 0;
  plUiRect m_Viewport = plUiRect(0, 0, 0, 0);
  bool m_bViewportSet = false;
  plUiVec2 m_vPrevMousePos = plUiVec2::MakeZero();
  bool m_bMouseMoved = false;

  plUiId m_uiActiveId = 0;
  plUiId m_uiFocusedInputId = 0;
  plUiId m_uiActivePressButton = 0; ///< plUiMouseButton that started the active press
  plUiId m_uiActivatedThisFrame = 0;  ///< the widget a press made active this frame
  plUiId m_uiTextInputId = 0;
  plUiId m_uiHoveredId = 0;
  plUiId m_uiLastItemId = 0;
  bool m_bFocusVisible = false;
  bool m_bHasOpenOverlay = false;

  plUiPlatformServices* m_pServices = nullptr;
  plUiPlatformServices m_DefaultServices;
  plUiCursor m_RequestedCursor = plUiCursor::Arrow;
  plUiTextInputRequest m_TextInputRequest;
  plUiSmallArray<plUiId, 16> m_IdStack;
  plUiSmallArray<TabStop, 64> m_TabStops;     ///< this frame's Tab order
  plUiSmallArray<TabStop, 64> m_PrevTabStops; ///< last frame's, used to move focus on Tab
  plUiSmallArray<plUiRect, 8> m_HitClipStack;

  // Popups
  plUiSmallArray<PopupEntry, 8> m_PopupStack;
  plUiSmallArray<PopupScope, 8> m_PopupScopes;
  plUiSmallArray<PopupDraw, 8> m_PopupDraws;
  plUiSmallArray<plUiId, 8> m_ClosedThisFrame;
  std::int32_t m_iCurrentLayer = -1;
  std::int32_t m_iHoverLayer = -1;

  // Dropdown list navigation (one list is open at a time)
  plUiId m_uiDropdownPopup = 0;
  std::int32_t m_iDropdownHighlight = -1;
  float m_fDropdownScroll = 0.0f;

  // Tooltip
  plUiId m_uiTooltipOwner = 0;
  float m_fTooltipStart = 0.0f;
  bool m_bTooltipSuppressed = false;
  bool m_bTooltipSeen = false;
  plUiId m_uiShownTooltipOwner = 0;
  plUiRect m_ShownTooltipRect = plUiRect(0, 0, 0, 0);
  plUiString m_sTooltipTitle; ///< empty for a plain tooltip
  plUiString m_sTooltipText;
  plUiVec2 m_vTooltipPos = plUiVec2::MakeZero();

  // Menus
  plUiSmallArray<MenuState, 8> m_MenuStates;
  plUiSmallArray<MenuScope, 4> m_MenuScopes;
  plUiId m_uiMenuKeyboardOpen = 0; ///< a menu opened from the keyboard highlights its first item
  const char* m_szNextMenuIcon = nullptr;
  float m_fNextMenuWidth = 0.0f;
  plUiId m_uiBarId = 0;            ///< the menu bar being drawn
  plUiRect m_BarRect;
  float m_fBarCursorX = 0.0f;
  bool m_bBarMenuOpen = false;
  std::int32_t m_iBarSwitch = 0; ///< -1 or +1: move the open bar menu to a neighbour at EndMenuBar()
  plUiId m_uiBarFocusId = 0;
  std::int32_t m_iBarFocusIndex = 0;
  plUiSmallArray<plUiId, 16> m_BarMenuIds;
  plUiSmallArray<plUiId, 16> m_PrevBarMenuIds;
  bool m_bAltHeld = false;
  bool m_bAltSpoiled = false;
  bool m_bAltTapped = false;

  // Side sheets
  plUiRect m_SideSheetFooter = plUiRect(0, 0, 0, 0);

  // Scroll areas
  plUiSmallArray<ScrollFrame, 4> m_ScrollStack;
  plUiSmallArray<CanvasFrame, 2> m_CanvasStack;
  bool m_bCanvasNodeMoved = false;                     ///< the held canvas node has moved past the drag threshold
  plUiVec2 m_vCanvasNodePress = plUiVec2::MakeZero();     ///< where the mouse pressed the held canvas node
  plUiId m_uiWheelTarget = 0;
  plUiId m_uiPrevWheelTarget = 0;
  float m_fDragOffset = 0.0f; ///< mouse offset from a dragged thumb or handle

  // Radio groups
  plUiSmallArray<RadioEntry, 16> m_Radios;
  plUiSmallArray<RadioEntry, 16> m_PrevRadios;

  // Tab bar scroll offsets by tab bar id
  plUiHashMap<plUiId, float> m_TabScroll;

  FontEntry m_Fonts[static_cast<std::uint32_t>(plUiFontSlot::Count)];

  // Accessibility
  plUiAccessTree m_AccessTree;
  bool m_bAccessEnabled = false;
  plUiString m_sAccessName;
  plUiString m_sNextAccessName;
  plUiString m_sNextAccessDescription;
  bool m_bHasNextAccessName = false;
  plUiId m_uiAccessFocus = 0;
  plUiAccessRole m_NextPopupRole = plUiAccessRole::Count; ///< Count: Group, or Dialog for a modal; None: no node
  plUiString m_sNextPopupName;
  plUiId m_NextPopupOwner = 0;
  plUiId m_uiNextMenuOwner = 0; ///< the widget that opens the next menu begun, for its accessibility node
  bool m_bBarAccessPushed = false;
  plUiSmallArray<bool, 8> m_AccessGroupPushed; ///< per open BeginAccessGroup(): whether it pushed a tree parent
  plUiArray<plUiAccessRequest> m_AccessRequests; ///< this frame's screen reader requests not yet taken
};
