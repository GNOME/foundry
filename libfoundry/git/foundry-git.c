/* foundry-git.c
 *
 * Copyright 2025 Christian Hergert <christian@sourceandstack.com>
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation; either version 2.1 of the
 * License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "config.h"

#include <git2.h>

#include "foundry-git-autocleanups.h"
#include "foundry-git-private.h"

static FoundryGitDirectory *
foundry_git_directory_copy (const FoundryGitDirectory *directory)
{
  FoundryGitDirectory *copy;

  g_assert (directory != NULL);

  copy = g_new0 (FoundryGitDirectory, 1);
  copy->project = g_strdup (directory->project);
  copy->foundry = g_strdup (directory->foundry);
  copy->state = g_strdup (directory->state);

  return copy;
}

void
_foundry_git_directory_free (FoundryGitDirectory *directory)
{
  if (directory == NULL)
    return;

  g_clear_pointer (&directory->project, g_free);
  g_clear_pointer (&directory->foundry, g_free);
  g_clear_pointer (&directory->state, g_free);
  g_free (directory);
}

G_DEFINE_BOXED_TYPE (FoundryGitDirectory, _foundry_git_directory, foundry_git_directory_copy, _foundry_git_directory_free)

static DexFuture *
foundry_git_discover_directory_thread (gpointer data)
{
  const char *path = data;
  g_auto(git_buf) git_dir = GIT_BUF_INIT;
  g_autoptr(git_repository) repository = NULL;
  g_autoptr(GFile) cursor = NULL;
  g_autoptr(GFile) root = NULL;
  g_autoptr(FoundryGitDirectory) result = g_new0 (FoundryGitDirectory, 1);

  g_assert (path != NULL);

  if (git_repository_discover (&git_dir, path, 0, NULL) != 0 ||
      git_repository_open (&repository, git_dir.ptr) != 0 ||
      git_repository_workdir (repository) == NULL)
    return dex_future_new_take_boxed (_foundry_git_directory_get_type (),
                                      g_steal_pointer (&result));

  result->project = g_strdup (git_repository_workdir (repository));
  root = g_file_new_for_path (result->project);
  cursor = g_file_new_for_path (path);

  while (cursor != NULL)
    {
      g_autoptr(GFile) candidate = g_file_get_child (cursor, ".foundry");
      g_autoptr(GFile) parent = NULL;

      if (g_file_query_file_type (candidate, G_FILE_QUERY_INFO_NONE, NULL) == G_FILE_TYPE_DIRECTORY)
        {
          result->foundry = g_file_get_path (candidate);
          break;
        }

      if (g_file_equal (cursor, root))
        break;

      parent = g_file_get_parent (cursor);
      g_set_object (&cursor, parent);
    }

  if (result->foundry == NULL && git_repository_is_worktree (repository))
    {
      g_autoptr(GFile) common = g_file_new_for_path (git_repository_commondir (repository));
      g_autoptr(GFile) main_project = g_file_get_parent (common);
      g_autoptr(GFile) worktree_git_dir = g_file_new_for_path (git_repository_path (repository));
      g_autofree char *worktree_name = g_file_get_basename (worktree_git_dir);

      result->foundry = g_build_filename (g_file_peek_path (main_project), ".foundry", NULL);
      result->state = g_build_filename (result->foundry, "user", "worktrees", worktree_name, NULL);
    }

  return dex_future_new_take_boxed (_foundry_git_directory_get_type (),
                                    g_steal_pointer (&result));
}

DexFuture *
_foundry_git_discover_directory (const char *path)
{
  dex_return_error_if_fail (path != NULL);

  _foundry_git_init ();

  return dex_thread_pool_submit (_foundry_git_get_thread_pool (),
                                 "[git-discover-directory]",
                                 foundry_git_discover_directory_thread,
                                 g_strdup (path),
                                 g_free);
}

DexThreadPool *
_foundry_git_get_thread_pool (void)
{
  static gsize initialized;

  if (g_once_init_enter (&initialized))
    {
      DexThreadPool *pool;

      pool = dex_thread_pool_new (4);
      g_once_init_leave (&initialized, (gsize)pool);
    }

  return (DexThreadPool *)initialized;
}

void
_foundry_git_init (void)
{
  static gsize initialized;

  if (g_once_init_enter (&initialized))
    {
      git_libgit2_init ();
      g_once_init_leave (&initialized, TRUE);
    }
}
