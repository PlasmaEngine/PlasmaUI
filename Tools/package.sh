#!/usr/bin/env bash
# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

# Linux counterpart of Tools/package.ps1: packages the Linux x64 SDK of a Plasma UI release.
#
# The version comes from Code/Core/UiCore/UiCoreVersion.h. The script builds what it packages, as shared libraries
# (skip with --no-build), and writes Output/PlasmaUI-<version>-Linux-x64-SDK.tar.gz:
#
#   include/   headers of every Linux module, laid out as the sources include them (<UiCore/...>)
#   lib/       the shared libraries (.so)
#   bin/       UiShowcase as a demo, and a run-showcase.sh that finds the libraries
#   LICENSE, THIRD_PARTY_NOTICES.md, README.md (how to compile and link against the SDK, and where the changelog is)
#
# From Windows, Tools/package.ps1 runs this script inside WSL2.
#
# Usage: Tools/package.sh [--configuration Release] [--no-build]
# PlasmaBuild comes from $PLASMA_BUILD_DIR/plasmabuild, then PATH.

set -euo pipefail

CONFIGURATION=Release
BUILD=1
while [ $# -gt 0 ]; do
  case "$1" in
    -c|--configuration) CONFIGURATION="$2"; shift 2 ;;
    --no-build) BUILD=0; shift ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
done

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VERSION=$(tr -d '\r' < Code/Core/UiCore/UiCoreVersion.h | sed -n 's/^#define[[:space:]]\+PLASMAUI_VERSION_STRING[[:space:]]\+"\([^"]*\)".*/\1/p')
if [ -z "$VERSION" ]; then
  echo "PLASMAUI_VERSION_STRING is missing from UiCoreVersion.h." >&2
  exit 1
fi

# The libraries of the Linux SDK: target name, output name, header folder.
MODULES=(
  "UiBase plUiBase Code/Base/UiBase"
  "UiCore plUiCore Code/Core/UiCore"
  "UiWidgets plUiWidgets Code/Widgets/UiWidgets"
  "UiApp plUiApp Code/App/UiApp"
  "UiBackendVulkan plUiBackendVulkan Code/Backends/UiBackendVulkan"
  "UiBackendNull plUiBackendNull Code/Backends/UiBackendNull"
  "UiPlatformLinux plUiPlatformLinux Code/Platform/UiPlatformLinux"
  "UiFontFreeType plUiFontFreeType Code/Font/UiFontFreeType"
)

if [ "$BUILD" = 1 ]; then
  if [ -n "${PLASMA_BUILD_DIR:-}" ] && [ -x "$PLASMA_BUILD_DIR/plasmabuild" ]; then
    PLASMABUILD="$PLASMA_BUILD_DIR/plasmabuild"
  elif command -v plasmabuild >/dev/null 2>&1; then
    PLASMABUILD="$(command -v plasmabuild)"
  else
    echo "PlasmaBuild was not found. Install it from https://github.com/PlasmaEngine/PlasmaBuild/releases and set PLASMA_BUILD_DIR or PATH." >&2
    exit 2
  fi

  # The SDK ships shared libraries (they are static by default).
  export PLASMAUI_SHARED_LIBRARIES=1
  for module in "${MODULES[@]}" "UiShowcase - -"; do
    read -r target _ _ <<< "$module"
    echo "Building $target (Linux $CONFIGURATION)..."
    log=$(mktemp)
    # PlasmaBuild's cache can restore objects built without PLASMAUI_SHARED_LIBRARIES, so release builds skip it.
    if ! "$PLASMABUILD" build "$target" --platform Linux --configuration "$CONFIGURATION" --no-cache --no-color > "$log" 2>&1 \
        || grep -q 'BUILD FAILED' "$log"; then
      tail -n 30 "$log" >&2
      rm -f "$log"
      echo "Building $target for Linux failed. Run the build by hand to see why." >&2
      exit 1
    fi
    rm -f "$log"
  done
fi

BINARIES="$ROOT/Binaries/Linux_$CONFIGURATION"
NAME="PlasmaUI-$VERSION-Linux-x64"
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
SDK="$STAGE/$NAME"
mkdir -p "$SDK/include" "$SDK/lib" "$SDK/bin"

for module in "${MODULES[@]}"; do
  read -r target output headers <<< "$module"
  (cd "$headers" && find . -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.inl' \) -print0 \
    | while IFS= read -r -d '' header; do
        mkdir -p "$SDK/include/$target/$(dirname "$header")"
        cp "$header" "$SDK/include/$target/$header"
      done)
  library="$BINARIES/$output.so"
  if [ ! -f "$library" ]; then
    echo "$library is missing. Build first, or drop --no-build." >&2
    exit 1
  fi
  cp "$library" "$SDK/lib/"
done

if [ ! -f "$BINARIES/UiShowcase" ]; then
  echo "$BINARIES/UiShowcase is missing. Build first, or drop --no-build." >&2
  exit 1
fi
cp "$BINARIES/UiShowcase" "$SDK/bin/"
cat > "$SDK/bin/run-showcase.sh" <<'EOF'
#!/bin/sh
# Runs the showcase with the SDK's libraries.
here="$(cd "$(dirname "$0")" && pwd)"
LD_LIBRARY_PATH="$here/../lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" exec "$here/UiShowcase" "$@"
EOF
chmod +x "$SDK/bin/run-showcase.sh" "$SDK/bin/UiShowcase"

for doc in LICENSE THIRD_PARTY_NOTICES.md; do
  if [ ! -f "$doc" ]; then
    echo "$doc is missing; a release must carry it." >&2
    exit 1
  fi
  tr -d '\r' < "$doc" > "$SDK/$doc"
done

cat > "$SDK/README.md" <<EOF
# Plasma UI $VERSION SDK for Linux x64

Built in the $CONFIGURATION configuration with clang (C++20). Plasma UI is MIT licensed; see LICENSE and, for the
third-party code inside, THIRD_PARTY_NOTICES.md.

## Compiling against it

- Add \`include\` to the include path. Headers are included as \`<UiCore/...>\`, \`<UiWidgets/...>\`, \`<UiApp/...>\`
  and so on, and they build on \`<UiBase/...>\` and the C++ standard library.
- Compile as C++20 with these definitions, which must match the libraries:

  \`\`\`
  PLUI_SHARED_LIBS
  BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES
  \`\`\`

- Link the libraries in \`lib\` that you use, \`plUiBase.so\` and \`plUiCore.so\` always. Their names have no \`lib\`
  prefix, so pass them by name: \`-L<sdk>/lib -l:plUiBase.so -l:plUiCore.so\`. FreeType is linked into
  \`plUiFontFreeType.so\`.
- At run time the libraries must be found: put them next to your executable and link with \`-Wl,-rpath,'\$ORIGIN'\`,
  or set \`LD_LIBRARY_PATH\`.
- The libraries need the Vulkan loader, libxcb, xkbcommon and fontconfig at run time; see "Building on Linux" in the
  repository's README for the optional packages.

\`bin/run-showcase.sh\` runs the showcase app with the libraries in \`lib\`; run it to see every widget.
\`PLASMAUI_VERSION_STRING\` in \`include/UiCore/UiCoreVersion.h\` is the version these files were built from.

Plasma UI is built with PlasmaBuild (https://plasmabuild.com/). The documentation is at https://plasmagui.com/docs.html;
to embed Plasma UI from source instead, see https://plasmagui.com/docs-setup.html#embedding. What changed in each
version is at https://plasmagui.com/docs-changelog.html.
EOF

mkdir -p "$ROOT/Output"
ARCHIVE="$ROOT/Output/$NAME-SDK.tar.gz"
tar -C "$STAGE" --owner=0 --group=0 -czf "$ARCHIVE" "$NAME"
echo "Wrote $ARCHIVE ($(du -h "$ARCHIVE" | cut -f1))"
