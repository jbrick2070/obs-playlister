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
 * OBS forwards it through the portal), started with posix_spawnp. Their answer comes when they exit, so a detached
 * thread waits for the child (waitpid): it is always reaped, no zombie is left, and OBS's SIGCHLD handling is never
 * touched. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum pl_help_open_result {
	PL_HELP_OPEN_FAILED,  /* no browser could be started; wait is never called */
	PL_HELP_OPEN_DONE,    /* the browser has the page (Windows); wait is never called */
	PL_HELP_OPEN_WAITING, /* the opener runs (macOS, Linux): wait is called once, later, from another thread */
};

/* ok: the opener exited with status 0 (also when the system reaped it already and the status is unknown). Called on a
 * background thread: it must not touch the UI directly. */
typedef void (*pl_help_wait_fn)(void *ctx, bool ok);

/* Opens url (UTF-8) in the default browser. ctx stays the caller's unless the result is PL_HELP_OPEN_WAITING, when it is
 * handed to wait. */
enum pl_help_open_result pl_help_open(const char *url, pl_help_wait_fn wait, void *ctx);

#ifndef _WIN32
/* The same with another program in place of "open" / "xdg-open" (the tests: "true", "false", a missing program). */
enum pl_help_open_result pl_help_open_with(const char *program, const char *url, pl_help_wait_fn wait, void *ctx);
#endif

#ifdef __cplusplus
}
#endif
