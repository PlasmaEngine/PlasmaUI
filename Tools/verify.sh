#!/usr/bin/env bash
# Copyright (c) 2026 Plasma Technology
# SPDX-License-Identifier: MIT

# Linux counterpart of Tools/verify.ps1: build every target, run every suite, print one pass/fail summary.
#
# The targets come from Standalone/PlasmaUI.workspace.cs, as in verify.ps1: a target is built when its rules support
# Linux (no SupportedPlatforms.Clear(), or a SupportedPlatforms.Add(TargetPlatform.Linux)), and every *Test target is
# run headless. Build and test output goes to Intermediate/Verify/<step>.log; a failed step prints the end of its log.
#
# The Vulkan tests use the best Vulkan device; Mesa's lavapipe (mesa-vulkan-drivers) is enough, and
# PLUI_VULKAN_DEVICE=llvmpipe picks it on a machine that also has a GPU. Window tests are skipped without DISPLAY.
#
# Usage: Tools/verify.sh [--configuration Development] [--only Target]...
# PlasmaBuild comes from $PLASMA_BUILD_DIR/plasmabuild, then PATH.

set -u

CONFIGURATION=Development
ONLY=()
while [ $# -gt 0 ]; do
  case "$1" in
    -c|--configuration) CONFIGURATION="$2"; shift 2 ;;
    --only) ONLY+=("$2"); shift 2 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
done

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

if [ -n "${PLASMA_BUILD_DIR:-}" ] && [ -x "$PLASMA_BUILD_DIR/plasmabuild" ]; then
  PLASMABUILD="$PLASMA_BUILD_DIR/plasmabuild"
elif command -v plasmabuild >/dev/null 2>&1; then
  PLASMABUILD="$(command -v plasmabuild)"
else
  echo "PlasmaBuild was not found. Install it from https://github.com/PlasmaEngine/PlasmaBuild/releases and set PLASMA_BUILD_DIR or PATH." >&2
  exit 2
fi

# Prints "Name Linux|-" for every workspace target, in workspace order.
workspace_targets() {
  local names
  names=$(tr -d '\r' < Standalone/PlasmaUI.workspace.cs | grep -o 'TargetNames\.Add("[^"]*")' | sed 's/.*("\(.*\)")/\1/')

  # One line per rule class: "Name clear linux", from every *.target.cs.
  local rules
  rules=$(find Code Standalone -name '*.target.cs' -print0 | xargs -0 cat | tr -d '\r' | awk '
    function flush() { if (name != "") print name, clear, linux }
    match($0, /public[ \t]+class[ \t]+[A-Za-z0-9_]+Target([^A-Za-z0-9_]|$)/) {
      flush()
      s = substr($0, RSTART, RLENGTH); sub(/public[ \t]+class[ \t]+/, "", s); sub(/Target.*/, "", s)
      name = s; clear = 0; linux = 0; next
    }
    /SupportedPlatforms\.Clear\(\)/ { clear = 1 }
    /SupportedPlatforms\.Add\(TargetPlatform\.Linux\)/ { linux = 1 }
    END { flush() }')

  local name rule
  for name in $names; do
    rule=$(echo "$rules" | awk -v n="$name" '$1 == n { print; exit }')
    if [ -z "$rule" ] || [ "$(echo "$rule" | cut -d' ' -f2)" = 0 ] || [ "$(echo "$rule" | cut -d' ' -f3)" = 1 ]; then
      echo "$name Linux"
    else
      echo "$name -"
    fi
  done
}

TARGETS=()
while read -r name platform; do
  [ "$platform" = Linux ] || continue
  if [ ${#ONLY[@]} -gt 0 ] && [[ " ${ONLY[*]} " != *" $name "* ]]; then continue; fi
  TARGETS+=("$name")
done < <(workspace_targets)

LOG_DIR="$ROOT/Intermediate/Verify"
mkdir -p "$LOG_DIR"
PASSED=0
FAILED=()

step() {
  local name="$1"; shift
  local log="$LOG_DIR/$(echo "$name" | tr -c 'A-Za-z0-9._-' '_').log"
  printf '%-44s' "$name"
  local start=$SECONDS
  if "$@" >"$log" 2>&1; then
    echo "PASS  $((SECONDS - start))s"
    PASSED=$((PASSED + 1))
  else
    echo "FAIL  $((SECONDS - start))s  (log: $log)"
    tail -n 15 "$log" | sed 's/^/    /'
    FAILED+=("$name")
  fi
}

run_suite() {
  local binaries="$ROOT/Binaries/Linux_$CONFIGURATION"
  (cd "$binaries" && LD_LIBRARY_PATH="$binaries${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "./$1" -noGui -noSave -run -close -nocolor)
}

echo "Plasma UI  |  $PLASMABUILD  |  $CONFIGURATION"
echo

for target in "${TARGETS[@]}"; do
  step "build $target" "$PLASMABUILD" build "$target" --platform Linux --configuration "$CONFIGURATION" --no-color
done

for suite in "${TARGETS[@]}"; do
  [[ "$suite" == *Test ]] || continue
  if [[ " ${FAILED[*]} " == *" build $suite "* ]]; then continue; fi
  step "test  $suite" run_suite "$suite"
done

echo
if [ ${#FAILED[@]} -eq 0 ]; then
  echo "VERIFY PASSED: $PASSED steps"
  exit 0
fi
echo "VERIFY FAILED: ${#FAILED[@]} of $((PASSED + ${#FAILED[@]})) steps failed"
printf '  %s\n' "${FAILED[@]}"
exit 1
