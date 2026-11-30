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

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* posix_spawnp, waitpid under a strict -std=c17 */
#endif

#include "help-open.h"

#include <stddef.h>
#include <stdlib.h>

#ifdef _WIN32

#include <windows.h>
#include <shellapi.h>

enum pl_help_open_result pl_help_open(const char *url, pl_help_wait_fn wait, void *ctx)
{
	(void)wait;
	(void)ctx;
	if (!url || !url[0])
		return PL_HELP_OPEN_FAILED;
	int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, NULL, 0);
	if (len <= 0)
		return PL_HELP_OPEN_FAILED;
	wchar_t *wide = malloc((size_t)len * sizeof(wchar_t));
	if (!wide)
		return PL_HELP_OPEN_FAILED;
	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, wide, len) != len) {
		free(wide);
		return PL_HELP_OPEN_FAILED;
	}
	/* the answer is a fake HINSTANCE: above 32 is success, 32 and below an error (no browser, no association) */
	HINSTANCE result = ShellExecuteW(NULL, L"open", wide, NULL, NULL, SW_SHOWNORMAL);
	free(wide);
	return (INT_PTR)result > 32 ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
}

#else /* macOS and Linux */

#include <errno.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>

#ifdef __APPLE__
/* a loadable bundle cannot link the environ variable itself */
#include <crt_externs.h>
#define PL_ENVIRON (*_NSGetEnviron())
#else
extern char **environ;
#define PL_ENVIRON environ
#endif

struct reaper {
	pid_t pid;
	pl_help_wait_fn wait;
	void *ctx;
};

/* Waits for the opener and so reaps it; then says whether it worked. */
static bool reap(pid_t pid)
{
	int status = 0;
	pid_t r;
	do {
		r = waitpid(pid, &status, 0);
	} while (r < 0 && errno == EINTR);
	if (r < 0)
		return true; /* ECHILD: the system reaped it already (child signals ignored); the status is unknown */
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void *reaper_thread(void *data)
{
	struct reaper *r = data;
	bool ok = reap(r->pid);
	if (r->wait)
		r->wait(r->ctx, ok);
	free(r);
	return NULL;
}

enum pl_help_open_result pl_help_open_with(const char *program, const char *url, pl_help_wait_fn wait, void *ctx)
{
	if (!program || !url || !url[0])
		return PL_HELP_OPEN_FAILED;
	struct reaper *r = malloc(sizeof(*r));
	if (!r)
		return PL_HELP_OPEN_FAILED;
	char *argv[] = {(char *)program, (char *)url, NULL};
	pid_t pid = 0;
	if (posix_spawnp(&pid, program, NULL, NULL, argv, PL_ENVIRON) != 0) {
		free(r);
		return PL_HELP_OPEN_FAILED;
	}
	r->pid = pid;
	r->wait = wait;
	r->ctx = ctx;

	pthread_attr_t attr;
	pthread_t thread;
	bool started = false;
	if (pthread_attr_init(&attr) == 0) {
		if (pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED) == 0)
			started = pthread_create(&thread, &attr, reaper_thread, r) == 0;
		pthread_attr_destroy(&attr);
	}
	if (started)
		return PL_HELP_OPEN_WAITING;

	/* no thread to wait in: wait here (the opener hands over and exits at once), so the child is still reaped */
	bool ok = reap(pid);
	free(r);
	return ok ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
}

enum pl_help_open_result pl_help_open(const char *url, pl_help_wait_fn wait, void *ctx)
{
#ifdef __APPLE__
	return pl_help_open_with("open", url, wait, ctx);
#else
	return pl_help_open_with("xdg-open", url, wait, ctx);
#endif
}

#endif
