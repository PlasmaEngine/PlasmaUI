// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

/// \brief PlasmaUI's version, following semantic versioning. Before 1.0.0 a minor version may change the API.
///
/// https://plasmagui.com/docs-changelog.html lists what changed in each version. A host can check the version it
/// compiles against with PLASMAUI_VERSION_AT_LEAST().
#define PLASMAUI_VERSION_MAJOR 0
#define PLASMAUI_VERSION_MINOR 5
#define PLASMAUI_VERSION_PATCH 0

/// Tools/package.ps1 names the release zips after this string.
#define PLASMAUI_VERSION_STRING "0.5.0"

/// Whether this PlasmaUI is at least major.minor.patch.
#define PLASMAUI_VERSION_AT_LEAST(major, minor, patch)                                                                     \
  ((PLASMAUI_VERSION_MAJOR > (major)) ||                                                                                \
    (PLASMAUI_VERSION_MAJOR == (major) && PLASMAUI_VERSION_MINOR > (minor)) ||                                          \
    (PLASMAUI_VERSION_MAJOR == (major) && PLASMAUI_VERSION_MINOR == (minor) && PLASMAUI_VERSION_PATCH >= (patch)))
