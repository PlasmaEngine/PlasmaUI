<p align="center">
  <a href="https://plasmagui.com/"><img src="Docs/Images/banner.png" alt="Plasma UI: GPU-rendered C++20 UI for desktop apps, tools and games" width="100%"></a>
</p>

<p align="center">
  <a href="https://plasmagui.com/"><b>Website</b></a> &nbsp;·&nbsp;
  <a href="https://plasmagui.com/showcase.html"><b>Live showcase (WebGPU)</b></a> &nbsp;·&nbsp;
  <a href="https://plasmagui.com/docs.html"><b>Documentation</b></a> &nbsp;·&nbsp;
  <a href="https://plasmagui.com/docs-changelog.html">Changelog</a>
</p>

# Plasma UI

Plasma UI is a GPU-rendered C++20 UI framework for **desktop apps, developer tools and games**. Write your UI as immediate-mode code, and Plasma UI draws it as signed distance fields in a single GPU pass: crisp at any DPI, cheap to redraw, and the same on Windows, Linux and the browser.

- **Desktop apps from one source.** `plUiApp` gives you a window, a GPU backend, fonts, settings, child processes and file watching, and the same app builds for Windows (Direct3D 12), Linux (Vulkan) and the browser (WebGPU).
- **A full widget set.** Menus, dialogs, tabs, splitters, tables, trees, a text editor, a log view, charts, a command palette and toasts, with themes, accents, high contrast and screen reader support.
- **Drops into an engine.** Draw into your own renderer through four virtual calls, swap the window host and font baker, and build on your engine's own containers, allocator and math ([Engine types](https://plasmagui.com/docs-engine-types.html)).
- **Small and open.** Built on the C++ standard library, with FreeType as the only third-party library. MIT licensed.

<p align="center">
  <a href="https://plasmagui.com/showcase.html"><img src="Docs/Images/showcase.png" alt="The Plasma UI showcase landing page" width="100%"></a>
  <br>
  <sub>The showcase's landing page. <a href="https://plasmagui.com/showcase.html">Open it in your browser</a> (needs WebGPU), or build <code>UiShowcase</code> to run it natively.</sub>
</p>

## Architecture

- **Essential Core (`Code/Base/`, `Code/Core/`)** — Always required:
  - `UiBase` (`plUiBase`) — The types every module builds on, over the C++ standard library: containers and strings (`plUiArray`, `plUiString`, `plUiHashMap`), math (`plUiVec2/3/4`, `plUiRect`, `plUiColor`, `plUiMat4`), UTF-8 helpers, logging, time, files, JSON and hashing. An engine can replace the containers, allocator, asserts and math conversions with its own through a config header (see [Engine types](https://plasmagui.com/docs-engine-types.html)).
  - `UiCore` (`plUiCore`) — Draw builder (SDF rounded rectangles, borders, soft shadows, linear gradients, feathered and dashed polylines, Bezier curves with arrowheads, SVG/XAML path tessellation (non-zero and even-odd, with holes), SDF text layout), draw-list command recording/replay, font atlas data, touch math, animation clips, and the abstract renderer contracts (`plUiDrawBackend` / `plUiSwapChainBackend`).
- **Widgets (`Code/Widgets/`)** — Optional, depends only on `UiBase` + `UiCore`:
  - `UiWidgets` (`plUiContext`) — Immediate-mode widget layer:
    - Input and identity: theme (`plUiTheme`), input snapshot (`plUiInputState`), widget IDs, keyboard focus and Tab order.
    - Overlays: popups, modal dialogs, side sheets, message and input boxes, menu bars, context menus, actions with shortcuts, tooltips, a command palette (`plUiCommandPalette`) and toasts (`plUiToastStack`).
    - Containers and layout: splitters, tab bars, framed and unframed scroll areas (1D and 2D), a status bar, stretch / grid / form layout (`plUiLayout`).
    - Controls: buttons (including quiet ones), split buttons, token dropdowns, sliders, toggles, checkboxes, radios, dropdowns, progress bars, badges, callouts, chips, key hints and facts.
    - Charts: sparklines, bar charts, meters and multi-series plots with a shared cursor.
    - Tool editors: dock slots, a node graph, keyframe tracks, a property grid and a multiline code editor with syntax highlighting.
    - Text measuring: wrapped text height and eliding (`MeasureText`, `MeasureTextHeight`, `ElideText`).
    - Text and data: a full text edit with spin boxes (`plUiTextEdit`, `plUiSpinBox`), a virtualised log view (`plUiLogView`), table (`plUiTable`) and column tree (`plUiTree`).
- **App shell (`Code/App/`)** — Optional, Windows, Linux and the browser:
  - `UiApp` (`plUiApp`) — Ties the window host, the GPU backend, baked fonts and `plUiContext` into an app: Win32 and DX12 on Windows, X11 and Vulkan on Linux, a canvas and WebGPU in the browser. The same app source builds for all three.
    - Redraws only on input, timers or wake-ups.
    - Re-bakes fonts on DPI change.
    - Settings (`plUiAppSettings`), child processes with streamed output (`plUiProcess`), directory watching and a thread-safe UI task queue.
- **Replaceable Modules** — Swap with your own renderer, font baker or window host:
  - `UiBackendDX12` (`plUiBackendDX12`, `Code/Backends/`) — Reference standalone DirectX 12 GPU backend (sRGB-correct rendering, world-space projection, scissor clipping, dynamic texture updates, offscreen readback).
  - `UiBackendWebGPU` (`plUiBackendWebGPU`, `Code/Backends/`) — WebGPU backend for WebAssembly builds. The same SDF shaders in WGSL, the same sRGB output, projection and clipping as the DX12 backend.
  - `UiBackendVulkan` (`plUiBackendVulkan`, `Code/Backends/`) — Vulkan 1.1 backend for Linux. The same SDF shaders in GLSL (compiled to SPIR-V and embedded), the same sRGB output, projection, clipping, texture updates and readback as the DX12 backend, with validation-layer support for debugging.
  - `UiBackendNull` (`plUiBackendNull`, `Code/Backends/`) — Minimal zero-GPU recording backend and copy-paste template for custom renderers.
  - `UiFontFreeType` (`plUiFontFreeType`, `Code/Font/`) — Bakes R8 SDF font atlases with FreeType and uploads them through any `plUiDrawBackend`.
  - `UiPlatformWin32` (`plUiPlatformWin32Window`, `Code/Platform/`) — Win32 window host:
    - Input: fills `plUiInputState` from the mouse (three buttons, double clicks, both wheels), keys and Unicode text.
    - Windowing: per-monitor DPI, an event-driven wait with a thread-safe `Wake()`, and live resize.
    - Services: cursors, the clipboard and taskbar attention (`RequestAttention`). Native file / folder dialogs, shell actions and the system light / dark setting are in `plUiPlatformShell`.
  - `UiPlatformWeb` (`plUiPlatformWebCanvas`, `Code/Platform/`) — Browser host for WebAssembly builds:
    - Input: DOM mouse, wheel, keyboard and text events, with `devicePixelRatio` as the DPI scale.
    - Services: CSS cursors, the clipboard, and frames on `requestAnimationFrame` only when the UI asks for one.
    - Bundles open fonts (Selawik and Cascadia Mono, SIL Open Font License) that stand in for the Windows system fonts.
  - `UiPlatformLinux` (`plUiPlatformLinuxWindow`, `Code/Platform/`) — Linux window host with the same calls as the Win32 one:
    - Input: X11 through XCB (and XWayland on Wayland desktops), keyboard layouts, dead keys and the Compose key through xkbcommon.
    - Windowing: the desktop's scale from `Xft.dpi`, an event-driven wait on `poll` with a thread-safe `Wake()`, maximise, minimise, placement and window attention.
    - Services: cursors, the clipboard, and in `plUiPlatformShell` file and folder dialogs and the light / dark setting through the XDG desktop portal (zenity or kdialog when there is none), opening URLs and folders, and system fonts through fontconfig.
    - Input methods: IBus and Fcitx 5 through their portal service, with the composition drawn inline and the candidate window at the caret.
    - Seams for what comes later: a display backend interface for a native Wayland host, an input method interface for other input methods, and extra event sources for the event wait.
  - `UiCore` and `UiWidgets` link none of these, so any host application can replace them.
- **Samples & Tests (`Code/Samples/`, `Code/Tests/`)**:
  - `UiShowcase` (`UiShowcase.exe`, or `UiShowcase.html` in the browser) — Interactive showcase built on `UiApp`. Every widget appears on one of its pages.
  - `UiBaseTest` — Tests for `UiBase`. It also runs under Node as a WebAssembly build.
  - `UiCoreTest` — Essential core unit tests (enforces the zero-backend boundary).
  - `UiWidgetsTest` — Headless widget tests: scripted input in, draw output and widget state out. No window or GPU.
  - `UiFuzzTest` — Fuzz harnesses for the text edit, path tessellation and font baking. A short fixed-seed pass by default; set `PLASMAUI_FUZZ_SECONDS` for a longer run and `PLASMAUI_FUZZ_SEED` to replay one.
  - `UiAppTest` — Tests for the app shell (settings, processes, frame scheduling, key mapping) and the window hosts. On Linux it also drives a real X11 window (keys, mouse, clipboard, `Wake()`) when `DISPLAY` is set.
  - `UiBackendTest` — GPU readback conformance suite for renderer backends.
  - Every suite runs on `UiTest`, Plasma UI's own small test runner (`Code/Base/UiTest`).

- **Standalone-only (`Standalone/`)**: FreeType, PlasmaBuild helper rules and `PlasmaUI.workspace.cs`. A host application that embeds PlasmaUI as a submodule ignores this folder.

The [documentation](https://plasmagui.com/docs.html) covers each module in depth, [replacing the renderer](https://plasmagui.com/docs-backends.html) with your own, and [embedding Plasma UI](https://plasmagui.com/docs-setup.html#embedding) in a project as a submodule.

## Building

Requires [PlasmaBuild](https://plasmabuild.com/) on `PATH` and Windows 10/11 SDK with MSVC (C++20). For Linux, see [Building on Linux](#building-on-linux).

```powershell
# Build options for each part of Plasma UI. Building UiShowcase builds its dependencies too.

# Build essential core + reference backends
plasmabuild build UiCore
plasmabuild build UiBackendDX12
plasmabuild build UiBackendNull

# Build the interactive showcase
plasmabuild build UiShowcase

# Build and run tests
plasmabuild build UiCoreTest
.\Binaries\Windows_Development\UiCoreTest.exe -noGui -noSave -run -close

plasmabuild build UiWidgetsTest
.\Binaries\Windows_Development\UiWidgetsTest.exe -noGui -noSave -run -close

plasmabuild build UiAppTest
.\Binaries\Windows_Development\UiAppTest.exe -noGui -noSave -run -close

plasmabuild build UiBackendTest
.\Binaries\Windows_Development\UiBackendTest.exe -noGui -noSave -run -close
```

There is no hosted CI. Run `./Tools/verify.ps1` (or `./Tools/verify.sh` on Linux) before opening a pull request: it builds every target and runs every suite. [CONTRIBUTING.md](CONTRIBUTING.md) has the rest.

`UiBackendTest` runs the DX12 conformance cases twice: on the first hardware adapter, and on WARP, the software rasteriser that machines without a GPU fall back to. `PLUI_DX12_ADAPTER=warp` makes any Plasma UI app skip the hardware adapters the same way, for example to reproduce what a user in a virtual machine sees.

The documentation at [plasmagui.com/docs.html](https://plasmagui.com/docs.html) shows how to [write a first app](https://plasmagui.com/docs-first-app.html) with `plUiApp`, goes through [every widget](https://plasmagui.com/docs-widgets.html), and covers [accessibility](https://plasmagui.com/docs-accessibility.html). The [changelog](https://plasmagui.com/docs-changelog.html) lists what changed in each version. It lives on the website: to add release notes, edit `src/docs/changelog.html` in the website repository and put your entry under *Unreleased*.

### Performance

Two headless benchmarks measure what one UI frame costs: `UiShowcase --bench` runs every showcase view, and `UiBench` runs stress scenes (a 1000-node canvas, a 100 000-row table, a 100 000-line log, a 40 000-word wrapped document and a 600-widget form). Both share the scripted scenarios and reports of `Code/Samples/BenchCommon/UiBenchHarness.h`. Build them in the optimised `Release` configuration, then:

```powershell
./Tools/bench.ps1                               # 1920x1080, 3840x2160 and 3840x2160 at 200 %
./Tools/bench.ps1 -Sizes 3840x2160@1 -Programs UiBench
./Tools/bench.ps1 -Repeat 3 -Check              # best of three runs against Tools/bench-budgets.json
```

`-Check` is the regression guard: it fails (exit code 1) when the slowest scenario of any page goes over its budget for the fastest frame, the median frame or the allocations per frame, and shows how far each page is from the 0.1 ms target. Budgets are times on the reference machine named in the file; `-Tolerance` scales them for other hardware. After a change that makes frames faster, `-WriteBudgets` lowers the budgets to the new numbers. Run it before a pull request that touches drawing, text, layout or a backend.

The CPU time is the whole of `plUiApp::RenderFrame()`: input, widgets, layout, text, the draw list, submission and the present calls. The GPU time comes from DX12 timestamp queries around the UI pass (`plUiBackendDX12::GetLastGpuFrameMs()`). `PLUI_PROFILE_SCOPE` zones (`UiBase/UiProfile.h`) break a frame down further, and a host with its own profiler can route them there. Timings move with whatever else the machine is doing, so compare builds by running them one after the other.

### Release packages

```powershell
./Tools/package.ps1
```

This builds the Release configuration and writes three packages to `Output/`, named after the version in `Code/Core/UiCore/UiCoreVersion.h`: `PlasmaUI-<version>-Windows-x64-SDK.zip` (headers, import libraries, DLLs, PDBs, the showcase, `LICENSE` and the third-party notices, with a README on the compiler definitions to use), `PlasmaUI-<version>-Linux-x64-SDK.tar.gz` (the same for Linux, with shared libraries, built by `Tools/package.sh` inside WSL2; `-SkipLinux` leaves it out) and `PlasmaUI-<version>-Showcase-Web.zip` (the browser showcase, ready to serve). On Linux, `./Tools/package.sh` writes the Linux SDK on its own. Bump the version there and give it a section on the [changelog page](https://plasmagui.com/docs-changelog.html) before packaging a release.

## Building on Linux

Plasma UI builds with clang 18 or newer and the Linux PlasmaBuild (`PlasmaBuild-Linux-x64.tar.gz`). On Ubuntu 24.04 or Debian, install the headers it links against:

```bash
sudo apt install clang lld libvulkan-dev libxcb1-dev libxcb-xkb-dev libxcb-randr0-dev \
    libxkbcommon-dev libxkbcommon-x11-dev libfontconfig-dev
sudo apt install mesa-vulkan-drivers vulkan-validationlayers   # lavapipe and the validation layer, for the tests
```

Then build and test as on Windows, with `--platform Linux`:

```bash
plasmabuild build UiShowcase --platform Linux
plasmabuild build UiBackendTest --platform Linux
./Binaries/Linux_Development/UiBackendTest -noGui -noSave -run -close
./Tools/verify.sh      # every Linux target and suite
```

From Windows, `Tools\plasmabuild-wsl.cmd` runs the Linux PlasmaBuild inside WSL2 in the current folder (`Tools\plasmabuild-wsl.cmd build UiShowcase --platform Linux`); WSLg gives the X11 tests and the showcase a display. The SPIR-V shaders are checked in; `Tools/compile-vulkan-shaders.sh` regenerates them after a shader change and needs `glslang-tools`.

At run time the Vulkan loader and a Vulkan driver are needed. Everything else is optional and used when present: `libxcb-cursor0` for the desktop's cursor theme, `libdbus-1-3` with `xdg-desktop-portal` for native dialogs and the dark-mode setting, `zenity` or `kdialog` as the dialog fallback, and `xdg-utils` for opening URLs and folders.

- `PLUI_VULKAN_DEVICE=<part of the name>` picks the Vulkan device, for example `llvmpipe` for lavapipe. By default the backend prefers a conformant hardware driver, then a conformant software one, so WSL2 uses lavapipe rather than the non-conformant Dozen driver.
- `PLUI_SCALE=1.5` overrides the desktop's scale.
- Settings are saved under `$XDG_CONFIG_HOME` (`~/.config` by default). `plUiProcess` starts each child in its own process group, so `Cancel()` ends the processes it started too, and `plUiDirectoryWatcher` uses inotify.
- Fonts come from fontconfig: the showcase asks for `sans-serif` and `monospace` in the weights it uses, so text follows the desktop's font setup (usually DejaVu or Noto).

## Running in the browser

The showcase runs live at [plasmagui.com/showcase.html](https://plasmagui.com/showcase.html). UiShowcase also builds for WebAssembly and draws with WebGPU. It needs PlasmaBuild's WebAssembly support (Emscripten) and a browser with WebGPU: current Chrome, Edge or Safari, or Firefox with WebGPU turned on.

```powershell
plasmabuild build UiShowcase --platform WebAssembly
plasmabuild run UiShowcase --platform WebAssembly            # serves Binaries/WebAssembly_Development and opens it
plasmabuild run UiShowcase --platform WebAssembly --device serve -- --tab 4
```

Any static web server works too; the build runs without threads, so it needs no cross-origin isolation headers. Command-line arguments go in the query: `UiShowcase.html?arg=--tab&arg=4`. A browser without WebGPU gets a page that says so instead of the canvas.

In the browser:

- Fonts are the bundled Selawik and Cascadia Mono, not Segoe UI and Consolas, so text is close to the Windows build but not identical. Selawik has no black italic, so headings use its bold.
- Clipboard: copy writes to the system clipboard. Paste reads it through the browser's paste event (Ctrl+V); text copied inside the page also pastes without it.
- There are no native file or folder dialogs and no shell actions. `plUiPlatformShell` logs and returns false, `OpenUrl` opens a new tab and message boxes use the browser's alert and confirm.
- Settings are not saved between visits, and `plUiProcess` and `plUiDirectoryWatcher` are not available.
- Readback (`ReadbackSwapChain`) needs a build with `WebAssemblySettings.Async` set, since the GPU can only be waited on asynchronously.

## Running the Showcase

Try it without building at [plasmagui.com/showcase.html](https://plasmagui.com/showcase.html), or run a native build:

```powershell
.\Binaries\Windows_Development\UiShowcase.exe
./Binaries/Linux_Development/UiShowcase     # on Linux
```

- `1`–`9`: Switch views (`Stage`, `Type`, `Surface`, `Motion`, `Controls`, `Data`, `Text`, `Windows`, `Tools`)
- `0`: Open Studio, the lighting cue editor. Launch directly with `UiShowcase --tab 9 --no-settings` to leave saved preferences and window placement alone.
- `Ctrl+K`: Open the command palette on the Tools view
- `Space`: Play or pause the Studio cue on Studio, or the motion timeline elsewhere
- `T`: Toggle Dark / Light theme
- `A`: Cycle through the accent presets (the Surface view shows all of them)
- `--snapshot <path.bmp> [--tab 0-9] [--accent name|0-14] [--light] [--size WxH] [--overlay name] [--feather px]`: Render an offscreen GPU snapshot (1280×800 by default) without opening a window. The Surface view also checks the sRGB grey ramp.
  - Overlays on the Windows view: `menu`, `context`, `modal`, `message`, `input`, `confirm`, `tooltip`. On the Tools view: `sheet`, `palette`.
- `--bench [--size WxH] [--dpi S] [--bench-page names] [--bench-scenario names] [--bench-frames N] [--bench-json path]`: Render every view headless under scripted input (idle, hover, scroll, drag, zoom, type) and print min / median / p99 frame times per phase, the GPU time of the UI pass and the allocations per frame. `--bench-sample` adds a sampling profile and `--bench-allocs` the code that allocates (Windows). See [Performance](#performance).
- `--still`: Hold the animation where `--snapshot` draws it, to compare a window or browser tab with a snapshot

### Studio

Select a fixture to inspect its gain and live output. Drag between compatible sockets to connect or disconnect. Drop either end on empty canvas to search compatible nodes, then use Up, Down and Enter or click a result. The new port lands at the drop point. Escape and click-away discard the request. The sample has one port per direction. A Threshold converts a level to a gate, and a Relay converts it back. Drag empty space to pan and use the wheel to zoom.

**Curves** edits the selected channel. Drag a point in time and level, or use Page Up and Page Down to select keys and the arrows to nudge them. Properties also accepts numeric values. Scrub to a free time and choose **+ Key** or Insert. Delete removes the selected key while keeping at least one. Studio opts into cubic Bézier interpolation. Select a circular key and drag either square handle to shape the neighbouring segment. The playhead follows the handle time so you can see the evaluated level. **Broken** edits one side. Toggle to **Smooth** for a shared slope. At the level limits, smooth slopes flatten to keep both arms in range. The inline lane edits the same controls. Other tracks default to linear interpolation. **Output** plots the calculated signals and lets you scrub without changing them.

**Cue timeline** shares the curve editor's playhead and viewport. The wheel zooms about the pointer and middle drag pans. Drag a diamond to retime it, or use **+ Curve** for inline value editing. Drag a camera shot or the simulated audio block to move it, and drag its end grips to trim it. Clips stop at their neighbours and the source limits. Time drags snap to 50 ms. The shot title follows the playhead, with blackout between shots. The waveform is synthetic and there is no media playback. Escape cancels a drag. **Undo** or Ctrl+Z outside text entry reverses node creation with its wire, key edits and clip changes.

The trim script accepts one `float amber = 0.95;` and one `float blue = 0.80;` declaration, one per line, with values from 0 to 1 and optional `//` comments. Invalid edits preserve the last valid output. Reset restores the source. The eight-second cue simulates DMX levels locally.

Drag a title over a pane's centre to group tabs or near a roomy edge to split it. The highlighted area previews the resulting pane. Drag the splitter to resize. After five logical pixels a title ghost follows the pointer. On Windows a drag over free space opens a native tool on the next frame without taking capture. The tool shares the main render device and compatible font atlases, and yields to the preview over a valid dock target. Drop away from a target to keep it. Drag its title back over a target, press **Dock** or close the window to return. Escape cancels a pending move. **Pop out** also opens the tool directly. The sample supports one tool at a time. Linux, browser, headless hosts and additional panels use an in-window ghost. Reset layout restores the starting arrangement.

See [StudioView.cpp](Code/Samples/UiShowcase/Views/StudioView.cpp) for `plUiDockWorkspace`, `plUiNodeGraph`, `plUiTimeline`, `plUiChart`, `plUiCodeEditor` and `plUiPropertyGrid`. State belongs to the view, so a panel can draw into either context. The graph uses stable array indices for links. Timeline keys are sorted by time, chart samples are uniformly spaced, and the editor uses UTF-8 with LF line endings and a small C-like lexer.

### Showcase source

The showcase source keeps the app's plumbing apart from the UI it shows off:

| Folder | Contents |
|---|---|
| `App/` | Boilerplate, no widgets: `Main.cpp` parses the command line and picks the mode, `ShowcaseApp` hooks a `plUiApp` up to the pages and runs the frame loop, theme and shortcuts, `ShowcaseHeadless.cpp` runs `--bench` and `--snapshot`, and `ShowcaseSettings.cpp` restores and saves the tab, theme and accent |
| `Views/` | The UI, all of it drawn with Plasma UI. Each page is a class (`StageView`, `TypeView`, `SurfaceView`, `MotionView`, `ControlsView`, `DataView`, `TextView`, `WindowsView`, `ToolsView`, `StudioView`) whose header lists the page's state and whose `.cpp` draws it. `Chrome` is the top and bottom bars. `ShowcaseView` is their base |
| `Content/` | What the pages display: sample data, the model behind the Data page, SVG paths and procedural textures |

To see how a widget is used, open its page in `Views/`; to see how an app hosts Plasma UI, read `App/`.

## Contributing

Bug reports, fixes and widget ideas are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) covers setting up, verifying a change, commit messages and API migration notes; report security problems as [SECURITY.md](SECURITY.md) describes. Everyone taking part follows the [code of conduct](CODE_OF_CONDUCT.md).

## License

Plasma UI began inside Plasma Engine and is now its own product. More at [plasmagui.com](https://plasmagui.com/).

Plasma UI is released under the [MIT License](LICENSE), copyright Plasma Technology. Third-party code and fonts in this repository keep their own licences; [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists each one with its full text. Ship that file with any binary build.
