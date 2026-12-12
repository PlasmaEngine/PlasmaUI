// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiSmallArray.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiJson.h>
#include <UiBase/UiTypes.h>
#include <UiBase/UiString.h>
#include <UiCore/UiCoreDLL.h>

/// \brief How a visual UI element fills its rect.
enum class plUiBrushMode : std::uint8_t
{
  Solid, ///< Fill with the color only (the default).
  Image,     ///< Stretch the texture over the rect, tinted by the color.
  NineSlice, ///< Split the texture by the slice margins; corners stay fixed, edges/center stretch.
};


/// \brief Gradient of a brush.
///
/// Horizontal and Vertical blend Color into GradientColor and work with every brush mode. Angled and Radial
/// fill Solid brushes with the Gradient Stops (Color to GradientColor when there are none).
enum class plUiGradientMode : std::uint8_t
{
  None, ///< flat Color (the default)
  Horizontal, ///< Color (left) -> GradientColor (right)
  Vertical,   ///< Color (top) -> GradientColor (bottom)
  Angled,     ///< the stops along GradientAngle (0 = left to right, 90 = top to bottom)
  Radial,     ///< the stops from the rect's centre (0) to its edge (1), as an ellipse
};


/// \brief One colour stop of an Angled or Radial gradient.
struct PLUI_CORE_API plUiGradientStop
{
  float m_fPosition = 0.0f; ///< 0..1 along the gradient
  plUiColor8 m_Color = plUiColor8(255, 255, 255, 255);

  bool operator==(const plUiGradientStop& other) const { return m_fPosition == other.m_fPosition && m_Color == other.m_Color; }
};


/// \brief How an element's size is decided on the axes where it is not stretched by its anchors.
enum class plUiSizeMode : std::uint8_t
{
  Fixed, ///< the authored size (Offsets z/w, or a spacer's Width/Height) (the default)
  FitContent, ///< the size its content needs (text, children), clamped to MinSize and MaxSize
};


enum class plUiTextHAlign : std::uint8_t
{
  Left, ///< the default
  Center,
  Right,
};


enum class plUiTextVAlign : std::uint8_t
{
  Top, ///< the default
  Center,
  Bottom,
};


/// \brief What happens to text that doesn't fit its element rect.
enum class plUiTextOverflow : std::uint8_t
{
  Overflow, ///< draw past the rect (the default)
  Clip,     ///< scissor glyphs to the rect
  Ellipsis, ///< truncate the last fitting line with "..."
  Shrink,   ///< step the font size down to MinFontSize until the text fits, then truncate like Ellipsis
};


/// \brief How a plUiAnimationClip's blackboard entry drives its playback.
enum class plUiAnimationMode : std::uint8_t
{
  Trigger, ///< bool entry: plays forward while true, backward while false (the default)
  Value,   ///< numeric entry: the clamped 0..1 value IS the playback position (0.5 = halfway)
};


/// \brief The curve of the segment that starts at a plUiAnimationKey.
enum class plUiAnimationEasing : std::uint8_t
{
  Linear,
  EaseIn,
  EaseOut,
  EaseInOut, ///< the default
};


/// \brief How a plUiElementState compares its blackboard entry.
enum class plUiStateCondition : std::uint8_t
{
  IsTrue, ///< entry converts to true (the default)
  IsFalse, ///< entry converts to false
  Equal,   ///< entry == Value
  NotEqual,
  Less, ///< entry < Value
  LessEqual,
  Greater, ///< entry > Value
  GreaterEqual,
};


/// \brief What an active plUiElementState does to its element's visibility.
enum class plUiStateVisibility : std::uint8_t
{
  NoChange, ///< visibility stays authored / binding-driven (the default)
  Show,     ///< element is visible while the state is active (even when authored invisible)
  Hide,     ///< element is hidden while the state is active
};


/// \brief An action executed by a parent document when an event is raised inside one of
/// its sub-document placements.
///
/// \experimental Authored-document data only: nothing in Plasma UI reads it yet, and its shape
/// (including plUiEventAction::m_Value) may change before 1.0.
enum class plUiEventActionType : std::uint8_t
{
  SetState, ///< Set Entry to Value on the canvas blackboard stack (the default).
  Show,             ///< Force the named parent-document element visible.
  Hide,             ///< Force the named parent-document element hidden.
  ToggleVisibility, ///< Toggle the named parent-document element's runtime visibility.
  PlayClip,         ///< Play the named clip in the parent document instance.
};


/// \brief One action in a plUiEventReaction.
///
/// \experimental See plUiEventActionType.
struct plUiEventAction
{
  plUiEventActionType m_Type = plUiEventActionType::SetState;
  plUiString m_sEntry;       ///< SetState target entry.
  plUiJsonValue m_Value = 0; ///< SetState value.
  plUiString m_sTarget;      ///< Show/Hide/Toggle parent element name.
  plUiString m_sClip;        ///< PlayClip parent clip name.
};

/// \brief A child event and the parent-scoped actions it invokes.
///
/// \experimental See plUiEventActionType.
struct plUiEventReaction
{
  plUiString m_sEvent;
  plUiArray<plUiEventAction> m_Actions;
};

/// \brief How a vector path maps its path-space geometry into the element rect.
enum class plUiPathStretch : std::uint8_t
{
  Uniform, ///< fit inside the rect preserving aspect ratio, centered (the default)
  Fill,    ///< stretch to the rect (aspect may distort)
  None,    ///< path units are canvas px, anchored at the rect's top-left
};


/// \brief How the subpaths of a vector path combine into the filled area.
enum class plUiPathFillRule : std::uint8_t
{
  Separate, ///< every closed subpath fills on its own (a ring draws as a disc)
  EvenOdd,  ///< a subpath inside another cuts a hole into it (SVG / XAML evenodd); the default, as in plUiDrawBuilder::AddPath()
};


/// \brief When a touch control shows.
/// \experimental Touch controls are outside the semantic versioning promise: they may change in a minor version.
enum class plUiTouchControlVisibility : std::uint8_t
{
  Always,
  TouchDevices, ///< only where the device has a touch screen, and while the canvas is edited (not simulated) (the default)
  Never,
};


/// \brief The input slots a touch joystick drives.
/// \experimental See plUiTouchControlVisibility.
enum class plUiTouchStickOutput : std::uint8_t
{
  TouchStickLeft, ///< touch_stick_left_negx / posx / negy / posy (the default)
  TouchStickRight,   ///< touch_stick_right_negx / posx / negy / posy
  GamepadLeftStick,  ///< the left stick of controller 0, so gamepad bindings work as they are
  GamepadRightStick, ///< the right stick of controller 0
};

