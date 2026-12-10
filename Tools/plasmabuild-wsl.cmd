@rem Runs the Linux PlasmaBuild inside WSL2 in the current folder: plasmabuild-wsl.cmd build UiShowcase --platform Linux
@wsl.exe --cd "%CD%" --exec bash -lc "exec plasmabuild \"$@\"" plasmabuild %*
