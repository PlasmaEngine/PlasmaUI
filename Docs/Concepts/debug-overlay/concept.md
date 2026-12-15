# Debug overlay: concept

**Status: implemented** as `plUiDebugOverlay` (`Code/Widgets/UiWidgets/UiDebugOverlay.h`), owned and drawn by `plUiApp`. Compared with the mockup, the interaction-bounds ("Hit clips") toggle is left out because nothing records hit clips yet, and the frame-time graph has no fixed budget line: it scales to its slowest frame and marks frames over twice the median. This note keeps the original concept below. The mockup is [mockup.html](mockup.html), with a screenshot in [mockup.png](mockup.png).

The public spec says: *"A basic in-app overlay: widget bounds and IDs, frame statistics."* The showcase already has most of the pieces in sample code. This concept moves them into the library as one overlay, switched on by a hotkey or flags. The paid Live Inspector stays separate: the overlay has no widget tree view, no redraw reasons and no batch inspection.

All file:line references are against `main` at d1db59b.

## What exists today, and what is new

| | Today (showcase sample only) | New in the library overlay |
|---|---|---|
| Bounds | 1 px outline per access node, all in one colour (50 % `m_AccentInk`). `DrawAccessOverlay`, `Code/Samples/UiShowcase/Views/Chrome.cpp:244-305` | Outline colour by role group (command, value, container, text). Containers are dashed. |
| IDs | None. The node line shows `DumpNode` text, which has no ID. | A hex `plUiId` tag on each box wide enough to hold one. Small boxes show their ID in the node line on hover. |
| Focus | 2 px `m_FocusRing` outline. `Chrome.cpp:273-274` | Same, with a FOCUS tag. |
| Hover *(proposal)* | 12 % accent fill plus a 2 px outline on the smallest node under the mouse. `Chrome.cpp:251-279` | Same look, kept behind a flag. It goes beyond the spec. |
| Active *(proposal)* | None | Outer amber ring and an ACTIVE tag on the node whose ID is `GetActiveId()` |
| Node line | Bottom-left panel: title plus `DumpNode` of the hovered or focused node. `Chrome.cpp:281-304` | Kept. Adds a second line with the ID, the parent ID and name, and the depth. |
| Frame stats | Top bar: smoothed build+submit ms, batches and vertices. `DrawFrameStats`, `Chrome.cpp:112-135`, fed by `ShowcaseApp.cpp:68,123-124` | A corner panel, collapsed or expanded: the build breakdown, submit, present, frame delta, a history of the last 64 drawn frames, draw counts, frames and waits, font bakes, node count and duplicate IDs |
| Switching it on | F12 or `--access-tree`, showcase only. `ShowcaseApp.cpp:35,108-109,142-145`; `Main.cpp:39,86` | A library hotkey (default F12, configurable, can be turned off), flags in app settings, and `--debug-overlay=` for any `plUiApp`. A toggle bar is shown while the overlay is on. |

## Elements and their data

**1. Bounds outlines.** These come from `plUiAccessTree::GetPublished()` (`Code/Widgets/UiWidgets/UiAccessibility.h:432`), one box per `plUiAccessNode` (`:156`): `m_Bounds` in window logical px (`:178`), `m_Role` (`:161`) and `m_uiStates` (`:163`). Nodes with `Offscreen` (`:91`) or an empty rect are skipped, as the showcase does. The tree is reached through `plUiContext::GetAccessTree()` (`UiContext.h:783`).

**2. ID labels.** These use `m_Id` (`UiAccessibility.h:158`). The node line adds `m_ParentId` (`:159`), the parent's `m_sName` (`:166`) and the depth. Labels sit on the top edge of the widget, so they never cover its text. Containers are labelled just outside their box.

**3. Focus, active and hover.** Focus uses `plUiAccessFrame::GetFocusId()`, or `plUiContext::GetFocusId()` (`UiContext.h:420`). Active uses `GetActiveId()` (`:404`), matched against `m_Id`. Hover uses the same geometric test the showcase uses today: the smallest unclipped node whose bounds hold the mouse. `IsHot` (`:454`) and `Hit` (`:451`) are available for custom checks.

**4. Stats panel.** Data comes from `plUiAppStats` (`Code/App/UiApp/UiApp.h:59-71`) via `GetStats()` (`:157`): build ms with its begin, widgets and end parts, submit, present, frames drawn, waits and font bakes. `GetFrameDeltaSeconds()` (`:172`) gives the frame delta. `GetDrawOutput()` (`:160`) gives the vertex and batch counts (`m_Vertices.size()`, `m_Batches.size()`, `Code/Core/UiCore/Drawing/UiDrawData.h:52`). `GetDuplicateIdCount()` (`UiAccessibility.h:442`) and the frame's `GetCount()` give the node and duplicate counts. The history graph needs a small ring buffer owned by the overlay. Collapsed, the panel is a single line in the top right corner.

**5. Node line.** This is the showcase's panel, moved into the library. It shows `DumpNode(node, text, true)` (`UiAccessibility.h:255`), with bounds, plus the ID line.

## Gaps

- **Only nodes are covered.** A widget that never calls `Access()` or `BeginAccessGroup()` has no box. Custom-drawn canvases are the common case (callout 2 in the mockup). Form labels have no box of their own either, because `FormRow()` names the field instead. The overlay should say "N nodes" rather than "N widgets".
- **The tree must be on, and it is a frame late.** It is built only while `SetAccessibilityEnabled(true)` (`UiContext.h:777`), so turning on the overlay turns on tree building, with its CPU cost. Turning off the overlay must leave the tree on while a screen reader uses it (`Chrome.cpp:233-238`). The tree is published at the end of a frame, so the overlay draws last frame's boxes, and the first frame after the toggle has nothing to show (`Chrome.cpp:240`). The overlay needs one `RequestRedraw()` when it turns on. While something animates, the boxes trail by one frame.
- **There is no getter for the hovered ID.** `m_uiHoveredId` is private (`UiContext.h:1006`) and is reset every frame (`UiContext.cpp:122`). It is set only by `ButtonBehavior()` (`UiContext.cpp:450`), so it misses widgets with their own hover logic. `IsLastItemHovered()` (`UiContext.h:463`) only answers for the last item. The geometric test ignores layers, popups covering a widget and hit clips, so it can disagree with what the context thinks is hovered. A public `GetHoveredId()` would fix that for `ButtonBehavior` widgets.
- **Active IDs may not match.** `GetActiveId()` is a widget ID. A node with a duplicate ID gets an occurrence number mixed in (`UiAccessibility.h:406`), and some widgets may register a node under a different ID. A miss just shows no ring.
- **Hit clips and layout boxes have no data.** `PushHitClip()` / `PopHitClip()` (`UiContext.h:466-467`) keep no record, and `plUiLayout` keeps no list of rects. Showing interaction bounds would need a debug-only record of hit clips. The toggle is greyed out in the mockup.
- **FPS from the frame delta is misleading.** Frames are drawn on demand, and the loop sleeps when idle. `GetFrameDeltaSeconds()` is clamped to 0.1 s (`UiApp.h:171`). The panel shows "≈ N fps while redrawing" and a dash when idle, rather than a steady FPS figure. The present time is mostly waiting on vsync, so it is shown apart from build+submit.
- **Draw counts cover the main canvas only.** Extra world canvases, such as the showcase's Stage page, are not counted.
- **Coordinates are logical px.** The overlay draws in the same space, so DPI needs no extra work. A screenshot tool would have to scale by `GetDpiScale()`.

## Implementation sketch (for later)

1. Add `plUiDebugOverlay` flags (`Bounds`, `Ids`, `Stats`, `Focus`, `Hover`, `Active`) and a `plUiDebugOverlayKey` in `plUiAppSettings`. Parse `--debug-overlay=` in the app shell. The showcase's F12 code and `--access-tree` become a call into this.
2. Put the drawing in `UiApp`, not `UiWidgets`. The stats live in `plUiAppStats`, and the overlay must draw after the frame callback, on the top layer, outside the access tree (its own panels must not add nodes). Move the code from `DrawAccessOverlay` almost as it is. Add the role palette, the ID tags and the active ring.
3. Add the stats panel, with a 64-entry ring buffer of build+submit ms. Click or Shift+F12 collapses it. Make the showcase's `DrawFrameStats` optional or remove it.
4. Small library additions, each optional: `plUiContext::GetHoveredId()`; a debug-only hit-clip record for an interaction-bounds toggle; and the overlay requesting one redraw when it turns on.
5. Tests: a headless snapshot with the overlay on (the showcase already writes GPU snapshots), and a check that the overlay's panels add no access nodes.
