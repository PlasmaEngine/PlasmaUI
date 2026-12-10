// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// Includes <windows.h> without the macros that clash with ordinary C++ names (min, max, and A/W aliases such as
/// DeleteFile and SendMessage). Code that needs a Windows function calls its W version by name.

#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_WINDOWS
#  ifndef _WINSOCKAPI_
#    define _WINSOCKAPI_ // keeps windows.h from pulling in the old winsock.h
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  undef min
#  undef max
#  undef GetObject
#  undef ERROR
#  undef DeleteFile
#  undef CopyFile
#  undef DispatchMessage
#  undef PostMessage
#  undef SendMessage
#  undef OPAQUE
#  undef SetPort
#endif
