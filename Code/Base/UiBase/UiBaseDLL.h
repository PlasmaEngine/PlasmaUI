// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiConfig.h>

// --- Platform ---

#if defined(_WIN32)
#  define PLUI_PLATFORM_WINDOWS 1
#elif defined(__EMSCRIPTEN__)
#  define PLUI_PLATFORM_WEB 1
#elif defined(__linux__)
#  define PLUI_PLATFORM_LINUX 1
#else
#  error "Plasma UI supports Windows, Linux and WebAssembly."
#endif

#ifndef PLUI_PLATFORM_WINDOWS
#  define PLUI_PLATFORM_WINDOWS 0
#endif
#ifndef PLUI_PLATFORM_WEB
#  define PLUI_PLATFORM_WEB 0
#endif
#ifndef PLUI_PLATFORM_LINUX
#  define PLUI_PLATFORM_LINUX 0
#endif

/// Processes (plUiProcess) and directory watching need an operating system; the browser has neither.
#define PLUI_SUPPORTS_PROCESSES (PLUI_PLATFORM_WINDOWS || PLUI_PLATFORM_LINUX)
#define PLUI_SUPPORTS_DIRECTORY_WATCHER (PLUI_PLATFORM_WINDOWS || PLUI_PLATFORM_LINUX)

// --- Shared libraries ---

#if PLUI_PLATFORM_WINDOWS
#  define PLUI_EXPORT __declspec(dllexport)
#  define PLUI_IMPORT __declspec(dllimport)
#else
#  define PLUI_EXPORT __attribute__((visibility("default")))
#  define PLUI_IMPORT
#endif

// Each module defines PLUI_<MODULE>_API the same way: exported while building it as a shared library, imported by the
// code that uses it, and empty in static builds.
#if defined(PLUI_SHARED_LIBS)
#  if defined(PLUI_BUILDING_BASE)
#    define PLUI_BASE_API PLUI_EXPORT
#  else
#    define PLUI_BASE_API PLUI_IMPORT
#  endif
#else
#  define PLUI_BASE_API
#endif
