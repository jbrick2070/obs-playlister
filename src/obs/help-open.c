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

void pl_help_open_shutdown(void) {}

#ifdef PL_HELP_TEST_HOOKS
void pl_help_open_set_success_after_ms(unsigned ms)
{
	(void)ms; /* ShellExecuteW answers at once: nothing is watched */
}
#endif

#else /* macOS and Linux */

#include <errno.h>
#include <pthread.h>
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

#define POLL_MS 20U        /* while an opener's answer is awaited */
#define IDLE_POLL_MS 1000U /* once every opener has answered (or counts as opened): only reaping is left */
#define KILL_AFTER_MS 200U /* no thread to watch in: how long the click may wait before the opener is ended */

/* One opener being watched. A single watcher thread watches them all, so repeated clicks never add threads; it ends
 * when none is left and starts again with the next click. pl_help_open_shutdown joins it before the module goes away,
 * so no thread runs this file's code after unload. Everything here is under g_mutex. */
struct child {
	pid_t pid;
	pl_help_wait_fn wait;
	void *ctx;
	bool told;         /* wait has been called */
	uint64_t start_ms; /* when it was started (monotonic) */
	struct child *next;
};

static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t g_wake_once = PTHREAD_ONCE_INIT;
static pthread_cond_t g_wake; /* shutdown and new clicks wake the watcher at once; made by init_wake */
static struct child *g_children;
static pthread_t g_thread;
static bool g_thread_running;  /* the watcher is in its loop */
static bool g_thread_joinable; /* started and not joined yet */
static bool g_stopping;        /* pl_help_open_shutdown: tell every pending wait "ok", stop; nothing new starts */
static unsigned g_success_after_ms = PL_HELP_SUCCESS_AFTER_MS;
#ifdef PL_HELP_TEST_HOOKS
static unsigned g_watchers_started; /* how many watcher threads have been started (the tests read it) */
#endif

/* The watcher's timed waits run on the monotonic clock, so a change of the wall clock never stretches them */
static void init_wake(void)
{
#ifdef __APPLE__
	pthread_cond_init(&g_wake, NULL); /* macOS waits relative to now (pthread_cond_timedwait_relative_np) */
#else
	pthread_condattr_t attr;
	pthread_condattr_init(&attr);
	pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
	pthread_cond_init(&g_wake, &attr);
	pthread_condattr_destroy(&attr);
#endif
}

static pthread_cond_t *wake(void)
{
	pthread_once(&g_wake_once, init_wake);
	return &g_wake;
}

static uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000U + (uint64_t)ts.tv_nsec / 1000000U;
}

static void sleep_ms(unsigned ms)
{
	struct timespec ts = {(time_t)(ms / 1000U), (long)(ms % 1000U) * 1000000L};
	while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
	}
}

/* Waits on the wake condition (g_mutex held) for at most ms: a broadcast ends it at once. */
static void wait_wake(unsigned ms)
{
#ifdef __APPLE__
	struct timespec rel = {(time_t)(ms / 1000U), (long)(ms % 1000U) * 1000000L};
	pthread_cond_timedwait_relative_np(wake(), &g_mutex, &rel);
#else
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	uint64_t ns = (uint64_t)ts.tv_nsec + (uint64_t)ms * 1000000U;
	struct timespec deadline = {ts.tv_sec + (time_t)(ns / 1000000000U), (long)(ns % 1000000000U)};
	pthread_cond_timedwait(wake(), &g_mutex, &deadline);
#endif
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

/* Calls c's wait (without g_mutex: the caller's code runs unlocked) unless it was called already. */
static void tell(struct child *c, bool ok)
{
	if (c->told)
		return;
	c->told = true;
	if (c->wait) {
		pthread_mutex_unlock(&g_mutex);
		c->wait(c->ctx, ok);
		pthread_mutex_lock(&g_mutex);
	}
}

static void *watcher_thread(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&g_mutex);
	for (;;) {
		if (g_stopping) {
			/* the module is going away: no failure can be shown any more. A child still running is left to
			 * itself (it may be the browser); it is never ended here. */
			while (g_children) {
				struct child *c = g_children;
				g_children = c->next; /* off the list first: tell() unlocks */
				tell(c, true);
				free(c);
			}
			break;
		}
		if (!g_children)
			break;
		bool awaiting = false;
		struct child **link = &g_children;
		/* g_stopping is checked on every step: tell() unlocks, and shutdown may begin meanwhile */
		while (*link && !g_stopping) {
			struct child *c = *link;
			int state = poll_child(c->pid);
			if (state >= 0) {
				*link = c->next; /* reaped: off the list, then told */
				tell(c, state == 1);
				free(c);
				link = &g_children; /* the list may have grown while unlocked: walk it again */
				awaiting = false;
				continue;
			}
			if (!c->told && now_ms() - c->start_ms >= g_success_after_ms) {
				/* an xdg-open that runs the browser itself stays alive: still running this long counts as
				 * opened, so a failure it reports later is not shown (by design: after 10 s the person has
				 * either seen the page or left). It stays on the list to be reaped when it ends. */
				tell(c, true);
				link = &g_children;
				awaiting = false;
				continue;
			}
			if (!c->told)
				awaiting = true;
			link = &c->next;
		}
		if (g_stopping || !g_children)
			continue; /* to the drain above, or out */
		wait_wake(awaiting ? POLL_MS : IDLE_POLL_MS);
	}
	g_thread_running = false;
	pthread_mutex_unlock(&g_mutex);
	return NULL;
}

void pl_help_open_shutdown(void)
{
	pthread_mutex_lock(&g_mutex);
	g_stopping = true;
	pthread_cond_broadcast(wake());
	bool join = g_thread_joinable;
	pthread_t thread = g_thread;
	g_thread_joinable = false;
	pthread_mutex_unlock(&g_mutex);
	if (join)
		pthread_join(thread, NULL);
	pthread_mutex_lock(&g_mutex);
	g_stopping = false;
	pthread_mutex_unlock(&g_mutex);
}

/* The opener had no thread to watch it: give it a moment (it normally hands the page over and exits at once), then
 * end it, so it is reaped either way and the click never waits long. */
static enum pl_help_open_result reap_here(pid_t pid)
{
	for (unsigned waited = 0U;; waited += POLL_MS) {
		int state = poll_child(pid);
		if (state >= 0)
			return state == 1 ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
		if (waited >= KILL_AFTER_MS)
			break; /* polled once more after the last sleep: an opener that just ended is not killed */
		sleep_ms(POLL_MS);
	}
	kill(pid, SIGKILL);
	while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
	}
	return PL_HELP_OPEN_FAILED;
}

enum pl_help_open_result pl_help_open_with(const char *program, const char *url, pl_help_wait_fn wait, void *ctx)
{
	if (!program || !url || !url[0])
		return PL_HELP_OPEN_FAILED;
	pthread_mutex_lock(&g_mutex);
	bool stopping = g_stopping;
	pthread_mutex_unlock(&g_mutex);
	if (stopping)
		return PL_HELP_OPEN_FAILED; /* the module is unloading: nothing new is started */
	struct child *c = calloc(1, sizeof(*c));
	if (!c)
		return PL_HELP_OPEN_FAILED;
	char *argv[] = {(char *)program, (char *)url, NULL};
	pid_t pid = 0;
	if (posix_spawnp(&pid, program, NULL, NULL, argv, PL_ENVIRON) != 0) {
		free(c);
		return PL_HELP_OPEN_FAILED;
	}
	c->pid = pid;
	c->wait = wait;
	c->ctx = ctx;
	c->start_ms = now_ms();

	pthread_mutex_lock(&g_mutex);
	bool watching = false;
	if (!g_stopping) {
		watching = g_thread_running;
		if (!watching) {
			if (g_thread_joinable) {
				/* the last watcher found nothing left and is returning: it needs no lock for that */
				pthread_join(g_thread, NULL);
				g_thread_joinable = false;
			}
			watching = pthread_create(&g_thread, NULL, watcher_thread, NULL) == 0;
			g_thread_running = watching;
			g_thread_joinable = watching;
#ifdef PL_HELP_TEST_HOOKS
			if (watching)
				++g_watchers_started;
#endif
		}
	}
	if (watching) {
		c->next = g_children;
		g_children = c;
		pthread_cond_broadcast(wake());
	}
	pthread_mutex_unlock(&g_mutex);
	if (watching)
		return PL_HELP_OPEN_WAITING;
	free(c);
	return reap_here(pid);
}

enum pl_help_open_result pl_help_open(const char *url, pl_help_wait_fn wait, void *ctx)
{
#ifdef __APPLE__
	return pl_help_open_with("open", url, wait, ctx);
#else
	return pl_help_open_with("xdg-open", url, wait, ctx);
#endif
}

#ifdef PL_HELP_TEST_HOOKS
void pl_help_open_set_success_after_ms(unsigned ms)
{
	pthread_mutex_lock(&g_mutex);
	g_success_after_ms = ms;
	pthread_mutex_unlock(&g_mutex);
}

unsigned pl_help_open_watchers_started_for_test(void)
{
	pthread_mutex_lock(&g_mutex);
	unsigned n = g_watchers_started;
	pthread_mutex_unlock(&g_mutex);
	return n;
}

bool pl_help_open_watcher_running_for_test(void)
{
	pthread_mutex_lock(&g_mutex);
	bool running = g_thread_running;
	pthread_mutex_unlock(&g_mutex);
	return running;
}
#endif

#endif
