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

void pl_help_open_set_success_after_ms(unsigned ms)
{
	(void)ms; /* ShellExecuteW answers at once: nothing is watched */
}

void pl_help_open_shutdown(void) {}

#else /* macOS and Linux */

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>

#ifdef __APPLE__
/* a loadable bundle cannot link the environ variable itself */
#include <crt_externs.h>
#define PL_ENVIRON (*_NSGetEnviron())
#else
extern char **environ;
#define PL_ENVIRON environ
#endif

#define POLL_MS 20U
#define KILL_AFTER_MS 200U /* no thread to watch in: how long the click may wait before the opener is ended */

/* One opener being watched. The watcher threads are joinable and kept in a list, so pl_help_open_shutdown can join
 * every one before the module goes away (no thread is left running this file's code after unload). */
struct watch {
	pid_t pid;
	pl_help_wait_fn wait;
	void *ctx;
	pthread_t thread;
	atomic_bool finished; /* the thread has returned from everything it calls; joining it does not wait */
	struct watch *next;
};

static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct watch *g_watches; /* under g_mutex */
static atomic_bool g_stopping;  /* pl_help_open_shutdown: stop watching, report, return */
static atomic_uint g_success_after_ms = PL_HELP_SUCCESS_AFTER_MS;

static void sleep_ms(unsigned ms)
{
	struct timespec ts = {(time_t)(ms / 1000U), (long)(ms % 1000U) * 1000000L};
	while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
	}
}

/* 1: exited with status 0, or reaped by the system already (child signals ignored: the status is unknown);
 * 0: exited with an error or by a signal; -1: still running. Reaps it when it has exited. */
static int poll_child(pid_t pid)
{
	int status = 0;
	pid_t r;
	do {
		r = waitpid(pid, &status, WNOHANG);
	} while (r < 0 && errno == EINTR);
	if (r == 0)
		return -1;
	if (r < 0)
		return 1;
	return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 1 : 0;
}

static void *watch_thread(void *data)
{
	struct watch *w = data;
	bool told = false;
	unsigned waited = 0U;
	for (;;) {
		int state = poll_child(w->pid);
		if (state >= 0) {
			if (!told && w->wait)
				w->wait(w->ctx, state == 1);
			told = true;
			break;
		}
		if (!told && waited >= atomic_load(&g_success_after_ms)) {
			/* an xdg-open that runs the browser itself stays alive: still running this long counts as opened.
			 * The child is still watched, so it is reaped when it ends. */
			if (w->wait)
				w->wait(w->ctx, true);
			told = true;
		}
		if (atomic_load(&g_stopping)) {
			/* the module is going away: no failure can be shown any more. A child still running is left to
			 * itself (it may be the browser); it is never ended here. */
			if (!told && w->wait)
				w->wait(w->ctx, true);
			break;
		}
		sleep_ms(POLL_MS);
		waited += POLL_MS;
	}
	atomic_store(&w->finished, true);
	return NULL;
}

/* Joins and frees the watchers that have finished (all of them when every one is to go). Under g_mutex. */
static void join_watches(bool all)
{
	struct watch **link = &g_watches;
	while (*link) {
		struct watch *w = *link;
		if (all || atomic_load(&w->finished)) {
			pthread_join(w->thread, NULL);
			*link = w->next;
			free(w);
		} else {
			link = &w->next;
		}
	}
}

void pl_help_open_set_success_after_ms(unsigned ms)
{
	atomic_store(&g_success_after_ms, ms);
}

void pl_help_open_shutdown(void)
{
	pthread_mutex_lock(&g_mutex);
	atomic_store(&g_stopping, true);
	join_watches(true); /* each watcher sees g_stopping within POLL_MS */
	atomic_store(&g_stopping, false);
	pthread_mutex_unlock(&g_mutex);
}

enum pl_help_open_result pl_help_open_with(const char *program, const char *url, pl_help_wait_fn wait, void *ctx)
{
	if (!program || !url || !url[0])
		return PL_HELP_OPEN_FAILED;
	struct watch *w = calloc(1, sizeof(*w));
	if (!w)
		return PL_HELP_OPEN_FAILED;
	char *argv[] = {(char *)program, (char *)url, NULL};
	pid_t pid = 0;
	if (posix_spawnp(&pid, program, NULL, NULL, argv, PL_ENVIRON) != 0) {
		free(w);
		return PL_HELP_OPEN_FAILED;
	}
	w->pid = pid;
	w->wait = wait;
	w->ctx = ctx;

	pthread_mutex_lock(&g_mutex);
	join_watches(false); /* the finished ones from earlier clicks */
	bool started = pthread_create(&w->thread, NULL, watch_thread, w) == 0;
	if (started) {
		w->next = g_watches;
		g_watches = w;
	}
	pthread_mutex_unlock(&g_mutex);
	if (started)
		return PL_HELP_OPEN_WAITING;

	/* no thread to watch in: give the opener a moment (it normally hands the page over and exits at once), then end
	 * it, so the child is reaped either way and the click never waits long */
	free(w);
	for (unsigned waited = 0U; waited < KILL_AFTER_MS; waited += POLL_MS) {
		int state = poll_child(pid);
		if (state >= 0)
			return state == 1 ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
		sleep_ms(POLL_MS);
	}
	kill(pid, SIGKILL);
	while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
	}
	return PL_HELP_OPEN_FAILED;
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
