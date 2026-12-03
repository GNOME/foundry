/* test-process-launcher.c
 *
 * Copyright 2026 Christian Hergert <christian@sourceandstack.com>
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
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "config.h"

#include <foundry.h>

typedef struct _HandlerState
{
  GThread  *thread;
  gboolean  called;
  gboolean  destroyed;
} HandlerState;

static gboolean
handle_layer (FoundryProcessLauncher  *launcher,
              const char * const      *argv,
              const char * const      *env,
              const char              *cwd,
              FoundryUnixFDMap        *unix_fd_map,
              gpointer                 user_data,
              GError                 **error)
{
  HandlerState *state = user_data;

  g_assert_true (g_thread_self () == state->thread);
  state->called = TRUE;

  foundry_process_launcher_append_args (launcher, argv);
  foundry_process_launcher_add_environ (launcher, env);
  foundry_process_launcher_set_cwd (launcher, cwd);

  return foundry_process_launcher_merge_unix_fd_map (launcher, unix_fd_map, error);
}

static void
destroy_handler (gpointer data)
{
  HandlerState *state = data;

  g_assert_true (g_thread_self () == state->thread);
  g_assert_true (state->called);
  state->destroyed = TRUE;
}

static void
test_spawn_threaded (void)
{
  g_autoptr(FoundryProcessLauncher) launcher = NULL;
  g_autoptr(GSubprocess) subprocess = NULL;
  g_autoptr(DexFuture) future = NULL;
  g_autoptr(GError) error = NULL;
  g_autofree char *output = NULL;
  HandlerState state = { g_thread_self (), FALSE, FALSE };

  launcher = foundry_process_launcher_new ();
  foundry_process_launcher_push (launcher, handle_layer, &state, destroy_handler);
  foundry_process_launcher_set_cwd (launcher, "/");
  foundry_process_launcher_setenv (launcher, "FOUNDRY_LAUNCHER_TEST", "environment");
  foundry_process_launcher_append_args (launcher,
                                       FOUNDRY_STRV_INIT ("/bin/sh", "-c",
                                                          "printf '%s:%s' $FOUNDRY_LAUNCHER_TEST $PWD"));
  future = foundry_process_launcher_spawn_threaded (launcher, G_SUBPROCESS_FLAGS_STDOUT_PIPE);
  g_assert_true (state.called);
  g_assert_true (state.destroyed);
  g_clear_object (&launcher);

  subprocess = dex_await_object (g_steal_pointer (&future), &error);
  g_assert_no_error (error);
  output = dex_await_string (foundry_subprocess_communicate_utf8 (subprocess, NULL), &error);
  g_assert_no_error (error);
  g_assert_cmpstr (output, ==, "environment:/");
  g_assert_true (dex_await (dex_subprocess_wait_check (subprocess), &error));
  g_assert_no_error (error);
}

static void
test_spawn_threaded_errors (void)
{
  g_autoptr(FoundryProcessLauncher) launcher = NULL;
  g_autoptr(GSubprocess) subprocess = NULL;
  g_autoptr(GError) error = NULL;

  launcher = foundry_process_launcher_new ();
  foundry_process_launcher_push_error (launcher,
                                       g_error_new_literal (G_IO_ERROR,
                                                            G_IO_ERROR_PERMISSION_DENIED,
                                                            "Preparation failed"));
  subprocess = dex_await_object (foundry_process_launcher_spawn_threaded (launcher, 0), &error);
  g_assert_null (subprocess);
  g_assert_error (error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED);
  g_clear_error (&error);
  g_clear_object (&launcher);

  launcher = foundry_process_launcher_new ();
  foundry_process_launcher_append_argv (launcher, "/nonexistent/foundry-launcher-test");
  subprocess = dex_await_object (foundry_process_launcher_spawn_threaded (launcher, 0), &error);
  g_assert_null (subprocess);
  g_assert_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_NOENT);
}

int
main (int   argc,
      char *argv[])
{
  dex_init ();
  g_test_init (&argc, &argv, NULL);
  dex_test_add_func ("/Foundry/ProcessLauncher/spawn-threaded", test_spawn_threaded);
  dex_test_add_func ("/Foundry/ProcessLauncher/spawn-threaded-errors", test_spawn_threaded_errors);
  return g_test_run ();
}
