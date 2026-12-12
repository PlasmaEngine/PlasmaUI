// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiString.h>
#include <UiApp/UiAppDLL.h>

#include <memory>

#if PLUI_SUPPORTS_DIRECTORY_WATCHER

class plUiTaskQueue;
struct plUiDirectoryWatcherShared;

/// \brief What happened to a file or folder.
enum class plUiDirectoryChangeAction : std::uint8_t
{
  Added,
  Removed,
  Modified,       ///< Its content (or, on Windows, its size or write time) changed.
  RenamedOldName, ///< Renamed or moved within the watched folder: the old name, followed by a RenamedNewName.
  RenamedNewName, ///< The new name. A move into or out of the watched folder may report only one of the two.
};

/// \brief What plUiDirectoryWatcher reports. Combine with |.
namespace plUiDirectoryWatch
{
  using Flags = std::uint8_t;

  constexpr Flags Writes = PLUI_BIT(0);         ///< Modified
  constexpr Flags Creates = PLUI_BIT(1);        ///< Added
  constexpr Flags Deletes = PLUI_BIT(2);        ///< Removed
  constexpr Flags Renames = PLUI_BIT(3);        ///< RenamedOldName and RenamedNewName
  constexpr Flags Subdirectories = PLUI_BIT(4); ///< Also everything below the folder, not just its direct entries.
  constexpr Flags All = Writes | Creates | Deletes | Renames | Subdirectories;
} // namespace plUiDirectoryWatch

/// \brief One file system change reported by plUiDirectoryWatcher.
struct plUiDirectoryChange
{
  plUiString m_sPath; ///< Relative to the watched folder, with '/' between parts.
  plUiDirectoryChangeAction m_Action = plUiDirectoryChangeAction::Modified;
  bool m_bDirectory = false; ///< Whether the entry is a folder. Removed entries on Linux report what they were.
};

/// \brief Watches a folder on a background thread and delivers the changes to the UI thread in batches.
///
/// Changes are posted to a plUiTaskQueue (plUiApp::GetTaskQueue()), so the changes callback runs on the thread that
/// runs the queue. Changes that arrive close together are delivered as one batch. The same file may appear more than once in a
/// batch, and the operating system may drop changes when very many arrive at once.
///
/// Only on platforms with a directory watcher (PLUI_SUPPORTS_DIRECTORY_WATCHER): not in the browser.
class PLUI_APP_API plUiDirectoryWatcher
{
  PLUI_DISALLOW_COPY_AND_ASSIGN(plUiDirectoryWatcher);

public:
  explicit plUiDirectoryWatcher(plUiTaskQueue& ref_queue);
  ~plUiDirectoryWatcher();

  /// A batch of changes.
  using ChangesCallback = plUiFunction<void(plUiSpan<const plUiDirectoryChange> changes)>;

  /// Sets the callback for each batch of changes. Set it before Start(): while watching it can only be cleared (an empty
  /// function).
  void SetChangesCallback(ChangesCallback onChanges);

  /// Starts watching sAbsoluteFolder for the changes in whatToWatch (plUiDirectoryWatch flags). A watch that is already
  /// running is stopped first.
  plUiResult Start(plUiStringView sAbsoluteFolder, plUiDirectoryWatch::Flags whatToWatch);

  /// Stops watching. Changes already posted are dropped.
  void Stop();

  bool IsWatching() const { return m_pShared != nullptr; }

private:
  friend struct plUiDirectoryWatcherShared;

  void OnChangesDelivered(plUiSpan<const plUiDirectoryChange> changes);

  plUiTaskQueue& m_Queue;
  std::shared_ptr<plUiDirectoryWatcherShared> m_pShared;
  ChangesCallback m_OnChanges;
};

#endif
