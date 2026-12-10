// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiLock.h>
#include <UiApp/UiAppDLL.h>

/// \brief A thread-safe queue of tasks that one thread (the UI thread) runs.
///
/// Any thread may Post(). The owning thread calls RunPending(), which runs the tasks posted before the call in the
/// order they were posted. plUiApp runs its queue at the start of every frame; tests run one by hand.
class PLUI_APP_API plUiTaskQueue
{
  PLUI_DISALLOW_COPY_AND_ASSIGN(plUiTaskQueue);

public:
  using Task = plUiFunction<void()>;

  plUiTaskQueue();
  ~plUiTaskQueue();

  /// Adds a task and calls the wake callback. Safe to call from any thread.
  void Post(Task task);

  /// Runs the tasks posted before this call. Tasks they post run on the next call. Returns how many ran.
  std::uint32_t RunPending();

  bool HasPending() const;

  /// Called after every Post(), on the posting thread, for example to wake a waiting event loop. Set it before other
  /// threads post.
  void SetWakeCallback(plUiFunction<void()> onPost) { m_OnPost = onPost; }

private:
  mutable std::recursive_mutex m_Mutex;
  plUiArray<Task> m_Tasks;
  plUiArray<Task> m_Running;
  plUiFunction<void()> m_OnPost;
};
