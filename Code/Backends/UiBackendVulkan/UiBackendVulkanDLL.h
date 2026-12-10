// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

// Configure the DLL Import/Export Define
#if defined(BUILDSYSTEM_PLASMAUI_SHARED_LIBRARIES)
// Shared libraries need one compiler and one C++ standard library on both sides, so exported classes may hold
// containers without exporting them (see https://plasmagui.com/docs-setup.html#linking).
#  if defined(_MSC_VER)
#    pragma warning(disable : 4251)
#  endif
#  ifdef BUILDSYSTEM_BUILDING_UIBACKENDVULKAN_LIB
#    define PLUI_BACKEND_VULKAN_API PLUI_EXPORT
#  else
#    define PLUI_BACKEND_VULKAN_API PLUI_IMPORT
#  endif
#else
#  define PLUI_BACKEND_VULKAN_API
#endif
