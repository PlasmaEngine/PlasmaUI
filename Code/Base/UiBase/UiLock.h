// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <mutex>

#ifndef PLUI_HAS_MUTEX
/// The mutex Plasma UI's own locks use. It must be recursive: a thread may take one again while it holds it, as the
/// accessibility code does when a screen reader calls back into it. An engine can replace it from its config header
/// (see UiConfig.h) with any recursive type that has lock(), try_lock() and unlock(), and define PLUI_HAS_MUTEX.
using plUiMutex = std::recursive_mutex;
#endif

/// Holds the given mutex (or several, deadlock-free) until the end of the enclosing scope. Several locks can be
/// taken one after another in the same scope.
#define PLUI_LOCK(...) const std::scoped_lock PLUI_CONCAT(plUiScopedLock_, __LINE__)(__VA_ARGS__)
