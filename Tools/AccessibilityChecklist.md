# Accessibility: Manual Checks

Automated tests check that every widget reports the right node. These passes check what people actually hear and see.

Run them before each release, and after a change to a bridge. Record each pass as pass, fail (with a note) or not run, with the screen reader, its version and the browser or Windows build.

Everything runs on `UiShowcase`. Before you start:

1. Build it (`Tools/verify.ps1` builds the Windows and web versions).
2. Start it with no mouse in reach. Every step uses the keyboard only, unless it says otherwise.
3. Pages are on keys 1 to 9 while no text field has focus. F12 shows the accessibility tree over the page.

## Every pass

Run these on every page, with each screen reader below:

- [ ] Tab and Shift+Tab reach every control on the page, in reading order, and the focus ring is always visible.
- [ ] Each control is announced with:
  - its name;
  - its role (button, check box, slider, tab, ...);
  - its state (checked, expanded, selected, disabled) and its value.
- [ ] The screen reader's own navigation (browse mode or scan mode, item by item) reaches the same controls, including the page tabs and the accent swatches in the bars, and activates them.
- [ ] Nothing is announced twice, and nothing is announced that isn't on screen.
- [ ] Opening a menu, dialog or side sheet moves the focus into it, and closing it brings the focus back.

## Widget checks

| Page | Check |
|---|---|
| Controls (5) | Checkbox, switch and radio announce the new state when changed with Space. The slider and spin box step with the arrow keys and announce the value. The dropdown announces its value, opens with Alt+Down, and its list items are announced. |
| Controls (5) | The tree view announces level, expanded/collapsed and position ("2 of 3"). Left and Right collapse and expand. |
| Data (6) | The table announces column headers when moving between cells, and row and column numbers. A sorted column's header reads "ascending" or "descending". |
| Text (7) | In the text fields, moving by character, word and line with the arrow keys reads what the caret passes. Shift+arrows announce the selection. Typing is echoed. |
| Text (7) | The password field reads bullets, not the password. |
| Windows (8) | Menus: Alt or F10 focuses the menu bar, arrows move between menus and items, shortcuts are read with each item. Split buttons open their menu from the screen reader's expand command. |
| Windows (8) | Message boxes are read as alerts. Escape dismisses dialogs. Toasts are announced once, without moving the focus. |
| Tools (9) | The log view announces new lines politely while the focus is elsewhere. Ctrl+K opens the command palette; its results are read as you type. |

## Windows

- [ ] **Narrator:** start it with Ctrl+Win+Enter, then run every pass and the widget checks. Check scan mode (Caps Lock+Space).
- [ ] **NVDA:** run every pass and the widget checks. In browse mode (NVDA+Space), arrow through each page. Check that the NVDA review cursor reads text fields by character, word and line.
- [ ] **JAWS** (if available): every pass on the Controls and Text pages.
- [ ] **Accessibility Insights for Windows** (optional): run FastPass on each page. There should be no errors about missing names or wrong patterns.

## Browser

Serve the web showcase (`plasmabuild run UiShowcase --platform WebAssembly`, or any static server over `Binaries/WebAssembly_Development`) and open it in each browser. Arguments go in the query: `UiShowcase.html?arg=--tab&arg=4`.

- [ ] The "Turn on screen reader support" button is the first thing Tab reaches, and pressing it starts the mirror.
- [ ] **NVDA with Chrome and with Firefox:** every pass, and the Controls and Text widget checks.
- [ ] **Narrator with Edge:** every pass.
- [ ] **VoiceOver with Safari** (macOS): every pass. Check VO+arrows and the rotor's form controls list.
- [ ] **Orca with Firefox** (Linux): every pass.
- [ ] Japanese IME typing in a text field still works with the mirror on.
- [ ] Opening the page with `Module.plUiAccessibility = true` starts with the mirror on.

## Linux (when the AT-SPI bridge lands)

- [ ] **Orca** with the native showcase on GNOME and on KDE: every pass and the widget checks.
- [ ] Accerciser shows the tree with the right roles, states and actions.

## High contrast and motion

- [ ] **Windows high contrast:** turn on each of the contrast themes (Settings > Accessibility > Contrast themes) while the showcase runs. The showcase switches at once to the theme's colours. Text, outlines, the focus ring and the selection stay readable on every page. Turning it off returns to the normal theme.
- [ ] **Browser forced colours:** with Windows contrast themes on, Edge and Chrome report `forced-colors`. The web showcase uses the system colours. Firefox with "Override colours: Always" does the same.
- [ ] **Browser "more contrast":** with `prefers-contrast: more` (emulated in the browser's developer tools, under Rendering), the built-in high contrast theme is used.
- [ ] **Reduced motion:** turn off Settings > Accessibility > Visual effects > Animation effects, or emulate `prefers-reduced-motion`. Carets stop blinking, indeterminate progress bars stand still, and scroll areas stop gliding. With nothing changing, the showcase draws no frames (check the frame time in the top bar stops updating on a still page).
- [ ] **Zoom:** at 200 % Windows scaling, and at 200 % browser zoom, text stays sharp and the mirror's elements still line up with the controls (F12 overlay on the native build; the browser's element highlighter on the web).
