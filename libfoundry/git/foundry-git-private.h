/* foundry-git-private.h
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

#pragma once

#include <glib.h>
#include <git2.h>
#include <libdex.h>

G_BEGIN_DECLS

typedef struct _FoundryGitDirectory
{
  char *project;
  char *foundry;
  char *state;
} FoundryGitDirectory;

GType      _foundry_git_directory_get_type (void);
void       _foundry_git_directory_free     (FoundryGitDirectory *directory);
DexFuture *_foundry_git_discover_directory (const char          *path) G_GNUC_WARN_UNUSED_RESULT;

G_DEFINE_AUTOPTR_CLEANUP_FUNC (FoundryGitDirectory, _foundry_git_directory_free)

static inline char *
_foundry_git_oid_dup_string (const git_oid *oid)
{
  char str[GIT_OID_HEXSZ + 1];

  g_return_val_if_fail (oid != NULL, NULL);

  git_oid_tostr (str, sizeof str, oid);
  str[GIT_OID_HEXSZ] = 0;

  return g_strdup (str);
}

void           _foundry_git_init            (void);
DexThreadPool *_foundry_git_get_thread_pool (void);

G_END_DECLS
