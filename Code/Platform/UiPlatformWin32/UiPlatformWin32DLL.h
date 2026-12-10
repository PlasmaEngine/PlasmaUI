// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#if defined(BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES)
// Shared libraries need one compiler and one C++ standard library on both sides, so exported classes may hold
// containers without exporting them (see https://plasmagui.com/docs-setup.html#linking).
#  if defined(_MSC_VER)
#    pragma warning(disable : 4251)
#  endif
#  ifdef BUILDSYSTEM_BUILDING_UIPLATFORMWIN32_LIB
#    define PLUI_PLATFORM_WIN32_API PLUI_EXPORT
#  else
#    define PLUI_PLATFORM_WIN32_API PLUI_IMPORT
#  endif
#else
#  define PLUI_PLATFORM_WIN32_API
#endif
