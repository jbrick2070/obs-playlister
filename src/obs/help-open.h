/*
obs-playlister
Copyright (C) 2026 Jeffrey A. Brick

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#pragma once

/* Opens a web page in the default browser in one click, without Qt and without OBS's "Open this link?" question
 * (design v2 A6). Windows: ShellExecuteW, whose answer is known at once. macOS: "open"; Linux: "xdg-open" (a Flatpak
 * OBS forwards it through the portal), started with posix_spawnp. Their answer comes when they exit, so one watcher
 * thread (shared by every click: repeated clicks never add threads) polls the children with waitpid(WNOHANG): each is
 * reaped when it ends, no zombie is left, and OBS's child-signal handling is never touched. An opener still running
 * after PL_HELP_SUCCESS_AFTER_MS (an xdg-open that runs the browser itself) counts as opened, and a failure it reports
 * after that is not shown; from then on it is only polled once a second, to be reaped. The watcher ends when no child
 * is left, and pl_help_open_shutdown, at module unload, joins it, so it never runs this module's code after unload. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* An opener still running this long has opened the page (ms) */
#define PL_HELP_SUCCESS_AFTER_MS 10000U

enum pl_help_open_result {
	PL_HELP_OPEN_FAILED,  /* no browser could be started; wait is never called */
	PL_HELP_OPEN_DONE,    /* the browser has the page (Windows); wait is never called */
	PL_HELP_OPEN_WAITING, /* the opener runs (macOS, Linux): wait is called once, later, from another thread */
};

/* ok: the opener exited with status 0, is still running after PL_HELP_SUCCESS_AFTER_MS, the status is unknown (the
 * system reaped it already), or the module is unloading. Called once, on a background thread: it must not touch the
 * UI directly. */
typedef void (*pl_help_wait_fn)(void *ctx, bool ok);

/* Opens url (UTF-8) in the default browser. ctx stays the caller's unless the result is PL_HELP_OPEN_WAITING, when it is
 * handed to wait. */
enum pl_help_open_result pl_help_open(const char *url, pl_help_wait_fn wait, void *ctx);

/* Module unload: stops watching (each pending wait is called with ok, at once), joins the watcher thread, and starts
 * nothing new while it runs. A child still running is left alone (it may be the browser). Returns within a few tens of
 * milliseconds. No-op on Windows. */
void pl_help_open_shutdown(void);

#ifndef _WIN32
/* The same with another program in place of "open" / "xdg-open" (the tests: "true", "false", a missing program). */
enum pl_help_open_result pl_help_open_with(const char *program, const char *url, pl_help_wait_fn wait, void *ctx);
#endif

#ifdef PL_HELP_TEST_HOOKS /* defined for the test programs only (tests/CMakeLists.txt), never in the plugin */
/* How long a still-running opener takes to count as opened (PL_HELP_SUCCESS_AFTER_MS by default). */
void pl_help_open_set_success_after_ms(unsigned ms);
#ifndef _WIN32
/* How many watcher threads have been started so far, and whether one is running now. */
unsigned pl_help_open_watchers_started_for_test(void);
bool pl_help_open_watcher_running_for_test(void);
#endif
#endif

#ifdef __cplusplus
}
#endif
