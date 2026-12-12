# Contributing to Plasma UI

Thanks for helping. Plasma UI is a 0.x preview: the API can still change between minor versions, and reports from people using it are how we find what to fix before 1.0.

- **A bug:** open an issue with the bug report template. A small program or the showcase steps that show it are the most useful thing you can add.
- **An idea or a missing widget:** open an issue with the feature request template before writing the code, so we can agree on the API first.
- **A security problem:** don't open an issue. Follow [SECURITY.md](SECURITY.md).
- **A question:** the [documentation](https://plasmagui.com/docs.html) and its [troubleshooting page](https://plasmagui.com/docs-troubleshooting.html) answer most; otherwise open an issue and say what you tried.

By taking part you agree to the [code of conduct](CODE_OF_CONDUCT.md).

## Getting set up

Plasma UI builds with [PlasmaBuild](https://plasmabuild.com/), which you download from its [GitHub releases](https://github.com/PlasmaEngine/PlasmaBuild/releases).

- **Windows:** `./Tools/bootstrap.ps1` downloads PlasmaBuild, checks it against the published checksums, and sets `PLASMA_BUILD_DIR`. It also tells you whether the .NET SDK and the Visual Studio C++ tools PlasmaBuild needs are installed.
- **Linux:** download `PlasmaBuild-<version>-Linux-x64.tar.gz` from the [releases](https://github.com/PlasmaEngine/PlasmaBuild/releases), put `plasmabuild` on `PATH` or set `PLASMA_BUILD_DIR`, and install the packages listed in [Building on Linux](README.md#building-on-linux).
- **WSL:** from Windows, `Tools\plasmabuild-wsl.cmd` runs the Linux PlasmaBuild inside WSL2.

Then build the showcase to check everything works: `plasmabuild build UiShowcase` (add `--platform Linux` on Linux).

## Verify before every pull request

There is no hosted CI, and there won't be. Every pull request is checked on the contributor's machine, so run the verify script for your platform and include its summary in the pull request:

```powershell
./Tools/verify.ps1            # Windows: every target, every suite, the WebAssembly build and the licence headers
./Tools/verify.ps1 -SkipWeb   # without the Emscripten toolchain
```

```bash
./Tools/verify.sh             # Linux: every Linux target and suite
```

Each prints one pass/fail line per step and exits with 1 if any step failed; the logs are in `Intermediate/Verify/`. A pull request that fails verify won't be merged. If you can only run one platform, say which, and a maintainer runs the other.

If your change touches drawing, text, layout or a backend, also run the benchmark against the budgets (Release build):

```powershell
./Tools/bench.ps1 -Repeat 3 -Check
```

## Making a change

- **Keep each pull request to one change.** A bug fix, a widget, a refactor: one each. Large changes go easier when discussed in an issue first.
- **Match the code around you.** `.clang-format` holds the formatting (Allman braces, two-space indent). Public types and functions use the `plUi` prefix and macros `PLUI_`. `UiCore` and `UiWidgets` must not depend on a backend, a window host or the operating system.
- **Every source file starts with the licence header.** `./Tools/licence-headers.ps1` adds it to new files; verify checks it.
- **Test what you change.** Widget behaviour goes in `UiWidgetsTest` (scripted input in, state and draw output out, no window or GPU); renderer behaviour in `UiBackendTest`. New public functions should also appear on a showcase page.
- **Third-party code** needs its licence in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and a reason in the pull request. Plasma UI keeps its dependencies to the C++ standard library and FreeType, so expect to be asked whether it's needed.

## Commit messages

Each commit message is a single line that starts with a tag saying what kind of change it is:

| Tag | Use it for | Example |
|---|---|---|
| `!B` | A bug fix | `!B Text edit keeps the caret in view after pasting a long line` |
| `!F` | A new feature | `!F Tree rows can be dragged to reorder them` |
| `!R` | A refactor that keeps behaviour | `!R Table column sizing moves into plUiLayout` |
| `!N` | Anything that shouldn't appear in the changelog: docs, tests, tooling | `!N verify.sh reports the step time` |

Write the line as what the change does, in plain words. No body, and no trailers.

## API changes and the changelog

The changelog is a page on the website, [plasmagui.com/docs-changelog.html](https://plasmagui.com/docs-changelog.html), not a file in this repository.

Any change to a public header that can break someone's code (a renamed or removed function, a changed signature, a changed default, a new required call) needs a migration note on that page: what changed, and the code before and after. Put it under *Unreleased* in `src/docs/changelog.html` in the website repository, and link the website pull request from this one. Where it's practical, keep the old name working as a deprecated alias for one minor version.

`!B` and `!F` changes users would notice also get a line on the changelog page. `!N` changes don't.

## Pull requests

Open pull requests against `main`. The template asks for:

- what the change does and why,
- the verify summary, and on which platforms you ran it,
- the migration note, for API changes,
- screenshots, for anything that changes how something looks.

A maintainer reviews and merges. Plasma UI is released under the [MIT License](LICENSE); by opening a pull request you agree that your contribution is released under it too.
