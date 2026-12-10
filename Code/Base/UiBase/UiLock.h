// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <mutex>

/// Holds the given mutex (or several, deadlock-free) until the end of the enclosing scope. Several locks can be
/// taken one after another in the same scope.
///
/// Plasma UI's own locks are std::recursive_mutex, as Foundation's plMutex was before them: a thread may take one again
/// while it holds it, as the accessibility code does when a screen reader calls back into it.
#define PLUI_LOCK(...) const std::scoped_lock PLUI_CONCAT(plUiScopedLock_, __LINE__)(__VA_ARGS__)
