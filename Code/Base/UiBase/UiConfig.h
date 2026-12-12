// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// The one place an engine changes what Plasma UI is built on.
///
/// Every UiBase header includes this file first. Define PLUI_USER_CONFIG as the name of a header (for example
/// -DPLUI_USER_CONFIG="MyEngineUiConfig.h") and it is included here, before UiBase sets anything. That header may:
///
/// - replace the containers, strings and callables Plasma UI uses (plUiArray, plUiString, plUiHashMap, plUiHashSet,
///   plUiFunction), each with its PLUI_HAS_* define, as UiTypes.h describes, and the recursive mutex (plUiMutex, with
///   PLUI_HAS_MUTEX), as UiLock.h describes;
/// - route allocations to the engine's allocator with PLUI_ALLOC and PLUI_FREE;
/// - route asserts with PLUI_ASSERT, and log messages with plUiSetLogHandler() at startup;
/// - add conversions to and from the engine's math types with the PLUI_*_EXTRA macros (UiVec.h, UiRect.h, UiColor.h,
///   UiMat4.h).
///
/// Anything the header leaves out comes from the C++ standard library. Build every Plasma UI module, and the code that
/// includes its headers, with the same config.

#ifdef PLUI_USER_CONFIG
#  include PLUI_USER_CONFIG
#endif
