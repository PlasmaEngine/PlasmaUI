# Security policy

## Supported versions

Plasma UI is a 0.x preview. Security fixes go into the latest release and `main`; older 0.x releases don't get fixes.

| Version | Supported |
|---|---|
| 0.5.x (latest) | Yes |
| Older | No |

## Reporting a vulnerability

Please report it privately, not in a public issue, pull request or discussion.

Use GitHub's private reporting: on the repository's **Security** tab, choose **Report a vulnerability**. Only the maintainers can see the report.

Include what you can of:

- the version or commit, the platform (Windows, Linux or the browser) and the backend,
- what an attacker controls (a font file, an SVG path, text pasted into a text edit, a settings file, a process's output) and what they get,
- steps or a small program that shows it; a fuzz input from `UiFuzzTest` with its `PLASMAUI_FUZZ_SEED` is ideal.

## What happens next

- We aim to reply within five working days, to say whether we can reproduce it.
- We fix it on a private branch and agree a release date with you, normally within 90 days of the report.
- The fix ships in a release with a GitHub security advisory and a line on the [changelog page](https://plasmagui.com/docs-changelog.html). We credit you there unless you ask us not to.

## Scope

In scope: the code in this repository, which Plasma UI parses or runs on input it doesn't control. That means font files given to `UiFontFreeType`, SVG and XAML path data, text through the clipboard and the text edit, settings files, the output of child processes started with `plUiProcess`, and the web showcase build.

Out of scope: bugs in third-party code listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) that our use doesn't make worse (report them to that project), the plasmagui.com website, and PlasmaBuild (report those to [its repository](https://github.com/PlasmaEngine/PlasmaBuild)).
