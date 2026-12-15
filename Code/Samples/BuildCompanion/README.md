# PlasmaBuild companion

Build the Windows desktop target from the Plasma UI root with `plasmabuild build BuildCompanion`. Run `Binaries\Windows_Development\BuildCompanion.exe` alongside its Plasma UI DLLs. The notification icon opens the companion menu. Launching the app manually opts this user into status publication by compatible PlasmaBuild CLIs.

Each CLI writes its own UTF-8 JSON snapshot to `%LOCALAPPDATA%\PlasmaBuild\Status\v1\<Windows session ID>\<build UUID>.json`. The companion follows all live invocations. Click the pill for details or use **Select build** to switch. Other builds continue updating in the background. Older CLI versions that do not publish snapshots are invisible to the companion.

**Disable** opts out of future status publication. **Quit** closes the app for this session. Neither action interrupts builds.
