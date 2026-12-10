// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiApp/UiTaskQueue.h>

#include <UiBase/UiLock.h>

plUiTaskQueue::plUiTaskQueue() = default;
plUiTaskQueue::~plUiTaskQueue() = default;

void plUiTaskQueue::Post(Task task)
{
  {
    PLUI_LOCK(m_Mutex);
    m_Tasks.push_back(std::move(task));
  }

  if (m_OnPost != nullptr)
    m_OnPost();
}

std::uint32_t plUiTaskQueue::RunPending()
{
  // A task that ends up here again (for example through a nested message loop) leaves the rest to the outer call.
  if (!m_Running.empty())
    return 0;

  {
    PLUI_LOCK(m_Mutex);
    if (m_Tasks.empty())
      return 0;

    m_Running.swap(m_Tasks);
  }

  // Tasks run outside the lock, so they may post more work; that runs on the next call.
  const std::uint32_t uiCount = m_Running.size();
  for (std::uint32_t i = 0; i < uiCount; ++i)
    m_Running[i]();

  m_Running.clear();
  return uiCount;
}

bool plUiTaskQueue::HasPending() const
{
  PLUI_LOCK(m_Mutex);
  return !m_Tasks.empty();
}
