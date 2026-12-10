# Changelog

PlasmaUI follows semantic versioning. Before 1.0.0 a minor version may change the API. The version is in `Code/Core/UiCore/UiCoreVersion.h`.

## Unreleased

### Performance
- `plUiString8::FormatTo` formats into a caller-provided `char` buffer without heap allocations; `UiShowcase` uses it for per-frame labels, replaces formatted chrome tab/accent IDs with `PushId`/`GetId(i)`, caches tab widths, adapter status, `Text` search/log counts, and `Windows` link paragraph layout, and `ShowcaseModel::ParseDiagnostic` returns `plUiStringView` fields with zero allocations.
- `UiShowcase` caches the `Stage` world-space floor canvas and static `Scope` panel chrome (rebuilding only on theme, DPI or font atlas changes, and skipping animated panel rebuilds while motion is paused) and caches the `Motion` easing curve, timeline ruler/tracks/clips and waveform layout/heights until their inputs change.
- `plUiDrawListWriter` reserves each command's exact byte count once and writes fields directly via `memcpy` instead of appending each float and integer through `plUiAppend`, keeping the serialized draw-list format identical.
- `plUiTable::Draw` and `plUiTree::Draw` render row backgrounds, chevrons and cell shapes/dots before flushing deferred cell text in a separate pass (with column-major cell traversal when accessibility is inactive), and `DataView` skips per-cell `PushClip` when paths fit inside the column, collapsing the Data showcase tab from 282–310 batches down to 58–59 batches.
- `plUiDrawBuilder::AddDotGrid` draws canvas dot grids with a single quad evaluated procedurally in the pixel shader (SDF mode 4) across the DX12, Vulkan and WebGPU backends. `plUiContext::BeginCanvas` and the showcase Surface well use it instead of emitting one rounded rectangle per dot, eliminating tens of thousands of vertices per frame at 4K.
- `UiBackendDX12` replaces the per-batch `std::unordered_map` texture lookup in `SubmitCanvas` with a direct-indexed generational slot table, caches the last bound texture and descriptor heap GPU base handles, and amortises GPU timestamp `ResolveQueryData` queries to every 4th frame while keeping `GetLastGpuFrameMs()` continuously updated.
- `UiBackendDX12` keeps three frames in flight (`plUiDX12::kFrameCount = 3`) with matching command allocators, upload rings and timestamp query slots, eliminating `WaitForFence` stalls on fast frames while keeping windowed swap chains double-buffered.
- `UiShowcase --bench` renders every view under scripted input (idle, hover, scroll, drag, zoom, type) and prints min / median / p99 frame times per phase (input, widgets, end of frame, submit, present), the GPU time of the UI pass and the allocations per frame, as a table and as JSON (`--bench-json`). `--bench-sample` adds an in-process sampling profile and `--bench-allocs` lists the code that allocates.
- `UiBench`, a headless stress benchmark: a 1000-node canvas, a 100 000-row table, a 100 000-line log, a 40 000-word wrapped document and a 600-widget form under the same scenarios. `Tools/bench.ps1` runs both programs at 1920x1080, 3840x2160 and 3840x2160 at 200 % and summarises the slowest scenario of each page.
- `UiBase/UiProfile.h`: `PLUI_PROFILE_SCOPE` zones in the frame loop that a benchmark totals per frame, or a host routes to its own profiler by defining the macro, and `plUiProfiler::GetAllocationCount()`.
- `plUiAppStats` splits the build time into `m_fBeginFrameMs`, `m_fWidgetsMs` and `m_fEndFrameMs`. `plUiBackendDX12::GetLastGpuFrameMs()` reports the GPU time of the last finished swap chain pass from timestamp queries.
- `Tools/bench.ps1 -Check` guards the frame times: per page and size, the slowest scenario must stay within `Tools/bench-budgets.json` for its fastest frame, median frame and allocations per frame. `-Repeat N` keeps the best of N runs so other work on the machine does not fail the check, `-Tolerance` scales the budgets for other hardware, `-Pages` limits the run, and `-WriteBudgets` lowers the budgets after an improvement.
- Text decodes each character once. `plUiUtf8::Characters` used to decode every character twice, through a call into UiBase. It now decodes once, and ASCII needs no call; the pointer form of `plUiUtf8::DecodeNext()` takes the same ASCII shortcut. `plUiFontData::GetGlyph()` looks ASCII up inline, and `GetKerning()` reads ASCII pairs from a flat 128 x 128 table built with the glyph lookup. The Windows and Text views build about 12 % faster at 1920x1080.
- Long texts are laid out once instead of every frame. `plUiTextLayout::LayoutCached()` keeps the lines of texts of 256 bytes and more in a small per-thread cache keyed by the bytes, the font and the options. Wrapped `AddText()` and `plUiTextLayout::Measure()` use it, and wrapped text now walks only the visible lines when it draws. A 40 000-word wrapped document drops from 4-6 ms to about 0.6 ms a frame, with no allocations. `plUiFontData::GetRevision()` gives the number the cache keys on: no two font objects share one, and it changes with every glyph or metric change.

### Linux input methods
- `UiPlatformLinux` composes text with IBus and Fcitx 5. `Create()` sets up `plUiLinuxIBusInputMethod`, a client of the `org.freedesktop.portal.IBus` session bus service both provide, which connects the first time a text field that takes composed text has the focus. Keys go to the input method only while such a field has the focus, so shortcuts elsewhere never wait on it. The composition is drawn inline with the clause being converted, committed text arrives as typed characters, and the candidate window opens at the caret. Without the service, keys go straight to the window as before. Set `PLUI_IME=off` to leave the client out.
- Migration: `SetInputMethod()` replaces the default client rather than adding to it, and tells the input method it replaces to stop composing. `SetInputMethod(nullptr)` turns input methods off.
- `UiAppTest` runs the client against a stand-in portal service on the session bus (`IBusPortalClient`), and checks that a desktop without the service loses nothing (`IBusPortalMissing`).

### Showcase source layout
- `UiShowcase` separates the app's plumbing from the UI it shows. `App/` holds the start-up, frame loop, theme, shortcuts, settings and the headless `--bench` and `--snapshot` modes. `Views/` holds one class per page, each with a header listing that page's state, plus the window chrome. `Content/` holds the sample data and assets. Every page renders the same as before.

### Branding and docs
- The README opens with a banner and a screenshot of the showcase, links to https://plasmagui.com/ and the live WebGPU showcase, and says who Plasma UI is for: desktop apps, tools and games. The images and the banner's source are in `Docs/Images`.
- The showcase's landing page names desktop apps, tools and games too.
- The documentation lives on the website, https://plasmagui.com/docs.html, instead of in `Docs/`. It covers the three platforms as they are now (the Linux host and Vulkan backend are in; AT-SPI is not yet) and the UiBase types, and adds pages for accessibility and for building on an engine's own types. The README and the code comments link there. The manual screen reader checklist for releases moved to `Tools/AccessibilityChecklist.md`.

### Keyboard and DPI
- The splitter handle is a Tab stop. The arrows across it move it 10 px (50 with Shift), Home and End give either pane its minimum size, and Enter resets it. Screen readers see it as focusable.
- `TabBar`: Home and End select the first and last tab, and Delete closes the selected tab when it is closable.
- `Segmented`: Home and End select the first and last segment.
- After a window moves to a monitor with another scale, the IME composition and candidate windows (Windows) and the input method's caret (Linux) follow the new scale straight away, not only when the caret next moves.
- `UiWidgetsTest` has a keyboard audit that reaches every interactive widget with Tab and uses it with the keys its WAI-ARIA role defines. `UiAppTest` sends a real `WM_DPICHANGED` to a hidden window.

### Testing
- `PLUI_DX12_ADAPTER=warp` makes the DX12 backend skip the hardware adapters and use WARP, the software rasteriser that machines without a GPU fall back to. `UiBackendTest` runs every DX12 conformance case on WARP as well as on the hardware adapter.

### Linux
- `UiBackendVulkan`: a Vulkan 1.1 backend with the DX12 backend's feature set (SDF shapes and text, sRGB output, world-space projection, scissor clipping, texture updates, readback). It passes the shared renderer conformance suite on lavapipe with the validation layer and no validation messages.
- `UiPlatformLinux`: an X11 window host (XCB, xkbcommon) with the Win32 host's API: input, keyboard layouts and compose sequences, the desktop scale, cursors, the clipboard, window placement and attention, and an event wait with a thread-safe `Wake()`. A display-backend seam leaves room for Wayland, `plUiLinuxInputMethod` for IBus or Fcitx, and `plUiLinuxEventSource` for more file descriptors in the wait.
- `plUiPlatformShell` on Linux: file and folder dialogs and the light / dark setting through the XDG desktop portal, with zenity and kdialog as the fallback; opening URLs and folders, revealing files, message boxes.
- `UiFontFreeType` finds system fonts through fontconfig, by file name or pattern (`sans-serif:weight=semibold`).
- `UiApp`, `UiShowcase` and `UiAppTest` build and run on Linux from the same source. Settings go to `$XDG_CONFIG_HOME`; `plUiProcess` puts each child in its own process group so `Cancel()` ends what it started.
- `UiBackendTest` runs one set of conformance cases (`UiBackendConformance.h`) against every backend.
- `Tools/verify.sh` builds and tests every workspace target that supports Linux. `Tools/plasmabuild-wsl.cmd` runs the Linux build in WSL2 from Windows.

## 0.5.0

Widgets and drawing features for desktop tools, the browser build, and the tooling for a public release.

### Release tooling
- `Tools/bootstrap.ps1` downloads PlasmaBuild from https://plasmabuild.com/, checks it against the published checksums and sets `PLASMA_BUILD_DIR`.
- `Tools/verify.ps1` builds every workspace target for Windows and WebAssembly, runs every test suite and prints one pass/fail summary. `Tools/verify.sh` is the Linux counterpart, a stub until the Linux port lands.
- `Tools/package.ps1` writes `PlasmaUI-<version>-Windows-x64-SDK.zip` (headers, import libraries, DLLs, PDBs, licence and notices) and `PlasmaUI-<version>-Showcase-Web.zip`, named after `PLASMAUI_VERSION_STRING`.

### Base
- New `UiBase` module, built on the C++ standard library: the basic types (`plUiResult`, asserts, allocation hooks), container aliases (`plUiArray`, `plUiString`, `plUiHashMap`, `plUiHashSet`, `plUiFunction`, `plUiSpan`), `plUiSmallArray`, math types (`plUiVec2/3/4`, `plUiRect`, `plUiColor`, `plUiColor8`, `plUiMat4`), UTF-8 and string helpers, xxHash32/64, a JSON reader and writer, and `plUiLog` over `std::format`. A config header named by `PLUI_USER_CONFIG` can swap the containers, allocator, asserts and math conversions for an engine's own. The other modules move onto it in the next steps.
- `UiTest`, a small test runner with the same command line as the existing suites, and `UiBaseTest`, which also runs on WebAssembly under Node. `Tools/verify.ps1` runs web suites built without an HTML page under Node.
- Every module now uses the `UiBase` math types in place of Foundation's: `plVec2/3/4` became `plUiVec2/3/4`, `plRectFloat` became `plUiRect`, `plColor` and `plColorGammaUB` became `plUiColor` and `plUiColor8`, `plMat4` became `plUiMat4`, and `plMath` became `plUiMath`. Angles are plain radians (`plUiMath::DegToRad`). Saved fonts and documents read and write the same bytes as before. `plUiVec3` gains `GetNormalized`, `GetAsVec2` and a splat constructor, and `plUiVec2T` gains `IsZero(epsilon)`.
- Integer types are the standard ones (`plUInt32` became `std::uint32_t`), results are `plUiResult` with `PLUI_SUCCESS`, `PLUI_FAILURE` and `PLUI_SUCCEED_OR_RETURN`, and the export macros are `PLUI_<MODULE>_API` (`PL_UICORE_DLL` became `PLUI_CORE_API`). Platform checks are `#if PLUI_PLATFORM_WINDOWS` and the like, and `PL_BIT`, `PL_ARRAY_SIZE`, `PL_IGNORE_UNUSED`, `PL_DISALLOW_COPY_AND_ASSIGN` and `PL_ASSERT_DEV` became their `PLUI_` forms. `plUiResult` converts from any result type with `Succeeded()`, such as Foundation's. The Linux environment variables are `PLUI_SCALE` and `PLUI_VULKAN_DEVICE`.
- UiCore no longer uses Foundation reflection. The authored data types (`plUiAnimationClip`, `plUiAnimTrack`, `plUiAnimKey`, `plUiEventReaction`, `plUiEventAction`, `plUiGradientStop`) are plain structs that hold their tracks, keys and actions by value, with `plUiString` names and plain enum members; the engine adapter registers them with the engine's reflection. `plUiEventAction::m_Value` is a `plUiJsonValue`. The static-link markers that kept reflection registrations alive in static builds are gone.
- Containers are the standard ones through `UiBase`: `plDynamicArray` became `plUiArray`, `plHybridArray` became `plUiSmallArray`, `plArrayPtr` became `plUiSpan`, `plHashTable` and `plHashSet` became `plUiHashMap` and `plUiHashSet`, `plMap` and `plDeque` became `std::map` and `std::deque`, `plUniquePtr` became `std::unique_ptr`, and byte buffers are `plUiArray<std::uint8_t>`. Their members have the standard names (`size()`, `push_back()`, `find()`). `UiBase` adds `plUiFind`, `plUiTake`, `plUiContains`, `plUiAppend`, `plUiRemoveAtSwap` and `plUiSplit`. `plUiDrawListWriter::Publish` hands the store a byte span (`SetEntryValue(name, plUiSpan<const std::uint8_t>)`). Saved fonts read and write the same bytes as before.
- Strings and logging are the standard ones through `UiBase`: `plString`, `plStringBuilder` and `plHashedString` became `plUiString` (a `std::string`), `plStringView` became `plUiStringView` (a `std::string_view`), and `plLog` became `plUiLog`, which formats with `std::format` (`{:.2f}` in place of `plArgF`). Their members have the standard names (`empty()`, `size()`, `c_str()`, `find()`, `starts_with()`). `UiBase` adds `plUiPath` (`Append`, `MakeClean`, `GetParentDirectory`, `GetFileNameAndExtension`, `GetFileExtension`, `ChangeFileExtension`), `plUiString8::Concat`, `plUiUtf8::PopBack` and an iterator form of `plUiUtf8::DecodeNext`. `plUiUtf8::FromUtf16` and `FromWide` return `plUiString`. `plUiJsonValue::GetObject` became `GetMembers`, as `<windows.h>` defines `GetObject` as a macro.
- Delegates, threads and time are the standard ones through `UiBase`:
  - `plDelegate` became `plUiFunction` (a `std::function`); `plMakeDelegate(&Type::Method, this)` became `std::bind_front(&Type::Method, this)`, and a callback is set when it is not `nullptr`.
  - `plTime` became `plUiTimePoint` for moments and `plUiDuration` for spans (both on `std::chrono::steady_clock`), with `plUiTime::Now`, `Seconds`, `Milliseconds`, `ToSeconds` and `ToMilliseconds` in `UiBase/UiTime.h`. `plUiApp`'s timers and frame scheduler and the platform windows' `WaitForEvents` take them.
  - `plThread` became `std::thread`, `plAtomicBool` and `plAtomicInteger32` became `std::atomic`, and `plSharedPtr` became `std::shared_ptr`.
  - `plMutex` became `std::recursive_mutex`, which a thread may lock again while holding it, as `plMutex` allowed. `PL_LOCK` became `PLUI_LOCK` in `UiBase/UiLock.h`.
  - `PL_DEFAULT_NEW` and `PL_DEFAULT_DELETE` became `plUiNew<T>(...)` and `plUiDelete(p)`, which allocate through the `UiBase` allocation hook.
  - `plHashingUtils` became `plUiHash` (`XxHash32`, `XxHash64`). Widget ids stay the same.
- Files, environment variables and byte streams are the standard ones through `UiBase`:
  - `plOSFile` became `plUiFile` in `UiBase/UiFile.h`: whole-file `ReadBytes`, `ReadText`, `WriteBytes` and `WriteText`, `ExistsFile`, `ExistsDirectory`, `CreateDirectories`, `RemoveFile`, `ReplaceAtomically`, `GetApplicationDirectory`, `GetUserDataFolder` and `GetTempFolder`, with `ToPath` and `FromPath` to and from `std::filesystem::path` for the rest. In the browser `GetUserDataFolder` now appends its subfolder too.
  - `plEnvironmentVariableUtils` became `plUiEnvironment::GetVariable`.
  - `plStreamWriter` and `plStreamReader` became `plUiByteWriter` and `plUiByteReader` in `UiBase/UiBytes.h`, over a byte array. `plUiFontResourceDescriptor::Save` and `Load` take them and write the same bytes as before; `Load` now fails on data that is cut short or has impossible counts instead of reading past the end.
  - `UiBase/UiWindows.h` includes `<windows.h>` without its clashing macros, and `UiBase` defines `UNICODE` on Windows.
  - UiCore, UiWidgets, the backends, UiFontFreeType and the platform modules no longer depend on Foundation. UiApp still does for its directory watcher and child processes, which are next.
- The directory watcher and child processes are Plasma UI's own, so UiApp and the showcase no longer depend on Foundation:
  - `plUiDirectoryWatcher` uses `ReadDirectoryChangesExW` on Windows and inotify on Linux. `Start` takes `plUiDirectoryWatch` flags (`Writes`, `Creates`, `Deletes`, `Renames`, `Subdirectories`, `All`) in place of `plDirectoryWatcher::Watch`. A change carries a `plUiDirectoryChangeAction` and `m_bDirectory` in place of `plDirectoryWatcherAction` and `plDirectoryWatcherType`, and its path uses '/'. On Linux, folders created while watching subfolders are watched too, and what they already hold is reported as added.
  - `plUiProcess::Start` takes `plUiProcessOptions` (`m_sProcess`, `m_Arguments`, `m_sWorkingDirectory`, `m_bHideConsoleWindow`) in place of `plProcessOptions`. Windows starts the program with `CreateProcessW` in a job, passing it only its own standard handles, and quotes arguments the way `CommandLineToArgvW` splits them (`plUiProcess::BuildCommandLine`). Linux starts it with `posix_spawnp` in a process group of its own. A process ended by a signal reports the negative signal number. A last output line without a line break is delivered too.
  - The showcase no longer starts Foundation or attaches its console log writer; `plUiLog` prints to the console itself.
- Every test suite runs on `UiTest`, so nothing in `Code/` uses Foundation or TestFramework any more:
  - `PL_CREATE_SIMPLE_TEST`, `PL_TEST_BOOL`, `PL_TEST_INT` and the other checks became their `PLUI_` forms, and `PL_TESTFRAMEWORK_ENTRY_POINT(name, description)` became `PLUI_TEST_ENTRY_POINT(name)`. Messages use `std::format` (`{}` in place of `%s`).
  - The checks return whether they passed (`if (PLUI_TEST_INT(n, 3)) ...`), `PLUI_TEST_FAILURE(what, format, args...)` records a failure outright, and `plUiTest::Output` prints a line to the test output.
  - The suites keep their command line (`-noGui -noSave -run -close -nocolor` still work) and add `-filter <text>` and `-list`. Each prints one PASS or FAIL line per test and the file, line and values of every failed check, and exits with 1 when any check failed.
- Foundation and TestFramework are gone from the repository, with the GLFW copy only Foundation used. Plasma UI builds on the C++ standard library and `UiBase` alone; `Standalone/` keeps FreeType, PlasmaBuild's helper rules and the workspace.
  - [Engine types](https://plasmagui.com/docs-engine-types.html) describes how an engine builds Plasma UI on its own containers, allocator, asserts, log and math through `PLUI_USER_CONFIG`.
  - The Windows SDK zip from `Tools/package.ps1` carries `UiBase` headers and `plUiBase` in place of Foundation's, and builds the libraries shared (`PLASMAUI_SHARED_LIBRARIES=1`) for its DLLs.
- In a dropdown, a typed character now matches an item's first character instead of its first byte, so non-ASCII letters jump to the item that starts with them.
- `plUiAppSettings` stores its values as a `plUiJsonValue` object. The file format is the same JSON; numbers are stored as doubles, so integers are exact up to 2^53.
- `plUiRect::ExpandToInclude` on an invalid rect takes the shape it is given, so bounds that start invalid work at negative coordinates too.

### Core
- The even-odd tessellator fills paths with several holes correctly, such as `plUiIcons::kWarning`. Bridges no longer run along a hole's edge or join the wrong copy of a shared vertex.
- Draw builder: `AddBezier`, `AddCurve` (node-graph connectors), `AddDashedPolyline`, `AddArrowhead` and `FlattenBezier`.
- Antialiased paths keep their size: with `SetGeometryFeather` the edge straddles the true outline instead of fading outward from it, so filled paths and icons no longer thicken and small holes stay open. The fill is inset by half the feather and a one-sided rim fades it out, so translucent fills no longer blend twice along their edge. `plUiPathContour::m_bHole` tells which side of a contour is filled.
- `AddBezier` and `AddCurve` always antialias (`kDefaultCurveFeatherPx` while the geometry feather is 0), and `AddArrowhead` antialiases with the geometry feather.
- Path data with a number after `Z` (`"M 0 0 L 10 0 L 10 10 Z 5"`) no longer hangs the tessellator. `Z` takes no numbers, so parsing stops there and keeps the shape so far, as SVG does.

### Widgets
- Accessibility tree (`UiWidgets/UiAccessibility.h`): `plUiAccessTree` builds one frame of nodes (role, name, description, value, range, states, actions, bounds, live setting, table and tree position, text caret and selection) keyed by widget ids, compares it with the last frame and publishes it with change events (added, removed, changed with a field mask, focus, announcements) for screen reader bridges. `plUiAccessFrame::Dump` writes it as text. `plUiContext::SetAccessibilityEnabled` turns it on (it is off by default and costs nothing then); `Access`, `BeginAccessGroup` / `EndAccessGroup`, `SetNextAccessName`, `SetNextAccessDescription` and `Announce` describe widgets.
- Controls report themselves to the accessibility tree: buttons, icon buttons, links, split buttons, token buttons and token dropdowns, toggles, checkboxes, radios, segmented controls (a radio group), sliders, spin boxes, text inputs, dropdowns with their open list, progress bars, chips and facts. `FormRow` names the field drawn after it.
- Containers and overlays report themselves too: scroll areas, tab bars with their tabs, tree rows, splitters, callouts, badges, status bars, menu bars, menus and context menus with their items and separators, modals, message boxes (alert dialogs), input dialogs, side sheets, tooltips and toasts (live regions: errors are assertive, the rest polite). Popups hang under the window root and record the widget that opened them.
- Data widgets report themselves too. Text edits show their text (bullets for passwords), caret and selection; spin boxes are spin buttons with their range. Tables and column trees list their column headers and visible rows with cells named by the cell helpers (`plUiTableCellContext::AccessText` for custom drawing), and keep the focused row in the tree when it scrolls away. The log view lists its visible lines and announces new ones politely at most once a second (`plUiLogViewOptions::m_bAnnounceNewLines`). The command palette is a dialog with a list box of matches, and the canvas and its nodes show up as a canvas of groups. `plUiContext::SetAccessFocus` is public, for custom widgets with an active item.
- Screen reader actions come back as input. A bridge queues a `plUiAccessRequest` with `plUiAccessTree::PostRequest` from any thread, and the next frame carries it out: Focus moves the keyboard focus, Dismiss closes a dialog, popup or toast, and Press, Toggle, Select, Expand, Collapse, Increment, Decrement, SetValue, SetTextSelection and ScrollIntoView reach the widget as a click, a step, a typed value or a scroll. Expanding something already open is dropped. Custom widgets take theirs with `plUiContext::TakeAccessAction` and `TakeAccessRequest`.
- Keyboard focus is always visible: the log view, and tables and trees with no rows, draw the focus ring round themselves.
- `plUiTheme::Resolve` and `GetAccentPreset` take a `plUiAccent` instead of an index. There are 15 presets: Plasma, Red, Orange, Amber, Yellow, Lime, Green, Teal, Cyan, Blue, Indigo, Violet, Purple, Slate and Plain. `plUiTheme::FindAccent` looks one up by name. The Plasma preset was called "Plasma UI".
- Toasts (`plUiToastStack`): info, success, warning and error, with timers that pause on hover and an optional action.
- Side sheets: `BeginSideSheet` / `EndSideSheet` with a footer of buttons (`SideSheetButtons`).
- Command palette (`plUiCommandPalette`) over a command list or a `plUiActionRegistry`.
- Chips, key hints, sparklines, bar charts, meters, facts, split buttons, token dropdowns and quiet buttons (`plUiButtonStyle::Quiet`).
- `BeginScrollArea` takes `bFrame = false` for a scroll area without a frame.
- `MeasureText`, `MeasureTextHeight` and `ElideText`.
- Icons `plUiIcons::kInfo` and `kSuccess`.
- `plUiTextEdit` drops typed control characters, lone UTF-16 surrogates and values past U+10FFFF before they reach the text. One of them used to put invalid UTF-8 into `m_sText`, which broke every later edit.
- Rich tooltips: `Tooltip(owner, sTitle, sBody)` shows a semibold title over a wrapped body. `GetShownTooltipRect` reports where the tooltip was drawn.
- Drag to pan: `BeginScrollArea2D(..., bDragToPan = true)` pans with a middle drag anywhere or a left drag on empty content, and shows the new `plUiCursor::Move` cursor while dragging.
- Canvas for node editors: `BeginCanvas` / `EndCanvas` with endless pan, wheel zoom about the mouse, and a dot grid that thins out as it zooms out. `CanvasNode` makes a node draggable. Helpers: `ZoomCanvas`, `FrameCanvas` and `PanCanvasToShow`.

### Build and linking
- PlasmaUI's libraries are static by default, so the C4251 warnings about exported classes holding containers are gone. `PLASMAUI_SHARED_LIBRARIES=1` builds them as DLLs for development; that mode needs one compiler and one Foundation build on both sides. See [Static libraries and the shared build](https://plasmagui.com/docs-setup.html#linking).
  - Migration: link the `.lib` files instead of loading `plUi*.dll`. The DLLs are no longer produced unless you set the variable. Nothing changes in source code.
  - The `PL_UI*_DLL` macros follow `BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES` instead of Foundation's `PL_COMPILE_ENGINE_AS_DLL`, so a host with a shared Foundation can link PlasmaUI statically.
  - The Foundation, Win32 and DX12 modules list their system libraries as public, so static consumers link them.
- Foundation: the tokenizer's per-thread allocator is built on first use instead of on every thread start. It raced the memory tracker's setup when Foundation was linked statically.

### Platform and app
- IME composition for East Asian input. `plUiInputState::m_Ime` (`plUiImeComposition`) carries the text being composed; `plUiTextEdit` draws it inline at the caret, underlined, and commits arrive as typed characters. `plUiContext::SetTextInputCaret` / `GetTextInputRequest` (`plUiTextInputRequest`) tell the host where the caret is and whether the field takes composed text, and `plUiApp` hands that to the window host's new `SetTextInput()` after each frame. Windows uses IMM with the candidate window at the caret; the browser composes in a hidden text area placed at the caret. Hosts of their own: fill `m_Ime` and apply `GetTextInputRequest()`; see [Input](https://plasmagui.com/docs-input.html#ime).
- `plUiPlatformShell::IsSystemLightTheme()`, `plUiWindowEvents::m_bSystemThemeChanged` and `plUiApp::SetSystemThemeCallback`.
- `plUiPlatformWin32Window::RequestAttention` / `CancelAttention` and `plUiApp::RequestAttention` flash the taskbar button.
- Windows screen readers (Narrator, NVDA, JAWS) read the UI through UI Automation. `plUiPlatformWin32Accessibility` serves the accessibility tree as UIA elements with names, control types, states, positions and the invoke, toggle, value, range value, expand/collapse, selection item and scroll item patterns; their actions come back as accessibility requests. It raises focus, property, structure and notification events after each frame. `plUiApp` turns the tree on only once a screen reader asks for the window (`plUiPlatformWin32Window::EnableAccessibility`), so apps without one pay nothing. Text fields have the text pattern (characters, words, lines, the selection and the caret, find, select), tables the grid and table patterns with their column headers, and lists, tab bars, radio groups, trees and tables the selection pattern; radio buttons are selection items.
- Screen readers in the browser read the UI through a mirror: `plUiPlatformWebCanvas` lays transparent elements over the canvas, one per accessibility node at its bounds, with ARIA roles, states, values, grid positions and popup links. Text fields are real input elements. The focused widget holds the DOM focus, and keys typed into the mirror reach the UI as on the canvas. Clicks, focus moves and edits from a screen reader come back as accessibility requests, and announcements use live regions. Pages cannot detect a screen reader, so the mirror starts as a hidden "Turn on screen reader support" button, or is on from the start with `Module.plUiAccessibility = true`.
- `plUiAccessFrame::WriteJson` writes a frame as JSON for bridges and tools written in JavaScript, with text offsets in UTF-16 units.
- High contrast and reduced motion. `plUiPlatformShell::GetDisplaySettings()` reads Windows high contrast (with its system colours) and "Animation effects", or the browser's `forced-colors`, `prefers-contrast` and `prefers-reduced-motion`, into a `plUiDisplaySettings`; a change raises `m_bSystemThemeChanged`. `plUiTheme::ResolveForSystem` turns it into a theme: `ResolveHighContrast` uses the system colours, or built-in white on black and black on white, with flat surfaces, no shadows and a 3 px focus ring. With `plUiTheme::m_bReducedMotion` carets stay on, indeterminate progress rests in the middle, scroll areas stop gliding and none of them ask for frames. The showcase follows the system's settings.

### Samples and tests
- `UiShowcase` has a Tools page (key `9`) with every new widget, and `--overlay sheet` / `--overlay palette` snapshots.
- The `UiShowcase` Windows page is rebuilt around a sample notes app: a framed window with menus, a toolbar, a note list, tabbed boards of draggable cards on a zoomable canvas and a details pane, next to live dialogs, tooltips, links and layout helpers.
- `UiShowcase` shows the accessibility tree over the page with F12 or `--access-tree`, and its page tabs and accent swatches report themselves to screen readers.
- [Accessibility](https://plasmagui.com/docs-accessibility.html) covers the tree, the bridges, high contrast and reduced motion; `Tools/AccessibilityChecklist.md` lists the manual screen reader passes.
- `UiShowcase --feather <px>` sets the antialiased edge width (1 by default; 0 for hard edges).
- Tests for the tessellator, curves, scroll areas, text measuring, the new widgets and the platform calls.
- The GitHub Actions workflow is removed. There is no hosted CI; the suites are run locally before a pull request.
- New `UiFuzzTest` suite: fuzz harnesses for the text edit (random clicks, keys, typed code points, pastes and direct state calls), path tessellation (token soup and adversarial polygons through `Tessellate` and `AddPath`) and font baking (damaged font files and random bake options through `BakeFromMemory` and `AddCodepoints`). By default it runs a short pass from a fixed seed. `PLASMAUI_FUZZ_SECONDS` gives each harness a time budget, and `PLASMAUI_FUZZ_SEED` replays a reported failure.

### Browser
- New `UiBackendWebGPU` module: a WebGPU backend for WebAssembly builds with WGSL ports of the SDF shape and text shaders. Output is sRGB-correct like DX12, with the same projection, scissor clipping and texture updates.
- New `UiPlatformWeb` module: a browser canvas host. DOM input fills `plUiInputState`, cursors are CSS, the clipboard goes through the browser, and frames run on `requestAnimationFrame` only when needed. It bundles Selawik and Cascadia Mono (SIL Open Font License) for the browser.
- `UiApp` builds for WebAssembly too; `UiAppPlatform.h` picks the window and backend. In the browser `plUiApp::Run()` returns after starting the frame loop.
- UiShowcase builds for the browser from the same source, with an HTML shell that explains when WebGPU is unavailable. `--still` holds the animation for comparisons with `--snapshot`.
- The window description, file dialog and message box types moved to `UiWidgets/UiHostTypes.h`, so every host shares them.
- Foundation builds for WebAssembly without threads: it starts no worker threads there, and `plTime::Now()` uses the browser's clock.

### Build
- The standalone build no longer ships libraries Plasma UI doesn't use: the `Texture` module with astcenc, bc7enc, DirectXMath, DirectXTex, stb_image and tinyexr, and zlib, zstd, ENet and Tracy from Foundation. `PL_TEST_IMAGE` needs a host that links `Texture`; without it image tests fail with a message.

## 0.1.0

The first version meant for building desktop tools.

### Embedding
- Standalone-only code (Foundation, Texture, TestFramework, third-party libraries, build helpers) lives under `Standalone/`.
- Module rules find their folders from their own location, so a host application can embed PlasmaUI as a git submodule. This includes the `Standalone/` modules, so PlasmaUI can also build with its own copies from a subfolder.
- UiCore no longer links a blackboard type: `plUiDrawList::Publish` takes any store with `SetEntryValue`.

### Input and platform
- `plUiInputState` carries:
  - three mouse buttons, click counts (double and triple), both wheels in logical pixels;
  - key events with repeat and modifiers for the full key set, an Alt tap, Unicode text and the DPI scale.
- The Win32 host is per-monitor DPI aware, waits for events instead of drawing continuously, wakes from any thread, keeps drawing while the window is resized, and saves and restores the window placement.
- `plUiPlatformShell`: native open / save / folder dialogs, open URL, open folder, reveal in Explorer, message box.

### App shell (new `UiApp` module)
- `plUiApp`: window + DX12 backend + fonts + context with an on-demand frame loop, timers, a UI-thread task queue and DPI re-baking.
- `plUiAppSettings` (JSON in app data), `plUiProcess` (child process tree, lines streamed to the UI thread, cancel), `plUiDirectoryWatcher`.

### Widgets
- **Identity and focus:** widget IDs with an ID stack, click-on-release, keyboard focus with Tab order, and focus rings.
- **Overlays:** popups, modals, message box, input dialog, tooltips.
- **Menus:** actions with shortcuts, a menu bar with keyboard navigation, context menus with submenus.
- **Containers and layout:** splitters, tab bars (closable, badges, overflow), 2D scroll areas with draggable thumbs, a status bar, stretch / grid / form layout.
- **Controls:** icon buttons and links. Dropdowns gained keyboard use, scrolling and flipping.
- **Text:** `plUiTextEdit` (caret, selection, clipboard, undo, UTF-8) and `plUiSpinBox`.
- **Data:** a virtualised `plUiLogView` (ANSI colours, rules, links, selection, find, follow-tail), `plUiTable` (sort, resize, multi-select, keyboard) and `plUiTree`.

### Core
- Text outside the clip rect is no longer laid out or drawn.
- Caret and hit-test helpers on `plUiTextLayout`. `AddTextRun` / `AddTextLine` on the draw builder.
- Font atlases grow instead of dropping glyphs. Code points can be added after baking, and the atlas version tells the host when to re-upload.

### Samples and tests
- `UiShowcase` runs on `plUiApp` and gained pages for data, text and window widgets.
- New headless suites `UiWidgetsTest` and `UiAppTest`, and GitHub Actions CI.
