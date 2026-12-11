## What this changes

<!-- What the change does and why. Link the issue it fixes, if there is one. -->

## Verify

<!-- Paste the summary from Tools/verify.ps1 (Windows) or Tools/verify.sh (Linux). There is no CI, so this is the check. -->

- [ ] `Tools/verify.ps1` passes on Windows
- [ ] `Tools/verify.sh` passes on Linux
- [ ] `Tools/bench.ps1 -Repeat 3 -Check` passes (only for changes to drawing, text, layout or a backend)

## API and changelog

- [ ] No public header changes in a way that breaks existing code
- [ ] Or: the migration note is on the changelog page (website pull request: )

## Checklist

- [ ] Every commit message is one line starting with `!B`, `!F`, `!R` or `!N`
- [ ] New source files have the licence header (`Tools/licence-headers.ps1`)
- [ ] Tests cover the change; new public functions appear in the showcase
- [ ] Screenshots attached, if it changes how something looks
