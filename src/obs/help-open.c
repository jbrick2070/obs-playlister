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

#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* pipe2, and posix_spawn, waitpid under a strict -std=c17 */
#elif !defined(_WIN32) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* posix_spawn, waitpid under a strict -std=c17 */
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
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __APPLE__
/* a loadable bundle cannot link the environ variable itself */
#include <crt_externs.h>
#define PL_ENVIRON (*_NSGetEnviron())
#else
extern char **environ;
#define PL_ENVIRON environ
#endif

#define POLL_MS 20U /* while an opener's answer is awaited, or its sh is still to be reaped */
/* no thread to watch in: how long the click waits for the opener's sh, then for the opener, before it gives up */
#define KILL_AFTER_MS 200U
/* module unload: how long an sh that has not run yet (a busy system) may take to start the opener before it is ended;
 * an sh that has run exits within milliseconds, so unload normally waits for none of this */
#define SHUTDOWN_REAP_MS 1000U

/* Run by /bin/sh -c with the opener's path as $0 and the address as $1. The opener runs in a subshell in the
 * background, so the sh this module starts exits at once and is reaped here; the subshell, and through it the opener,
  * then belong to init (or the session's subreaper), which reaps them whenever they end. So nothing this module starts
 * becomes its zombie, even long after the module is unloaded (on a system whose init reaps orphans, as every desktop
 * does). The subshell writes the opener's exit status to fd 3, a pipe this module reads; the opener itself does not get
 * fd 3 (3>&-: a browser it starts never holds the pipe), and a status written after this module stopped listening ends
 * the subshell quietly (SIGPIPE, at its default). The address is only ever the quoted "$1": the shell never reads it as
 * code. Without /bin/sh (never on macOS, a desktop Linux or a Flatpak runtime) the opener is started directly, as a
 * child that is reaped while the module is loaded, but left to the host if it still runs at unload. */
static const char OPENER_SCRIPT[] = "(\"$0\" \"$1\" 3>&-; echo $? >&3 2>/dev/null) &";

/* One opener being watched. A single watcher thread watches them all, so repeated clicks never add threads; it ends
 * when none is left and starts again with the next click. pl_help_open_shutdown joins it before the module goes away,
 * so no thread runs this file's code after unload. Everything here is under g_mutex. */
struct child {
	pid_t pid; /* the sh (or the opener itself, fd -1), until it is reaped; 0 then */
	int fd;    /* the status pipe's read end (non-blocking); -1: the opener was started directly */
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

/* Polls pid for at most ms, then ends it: reaped either way, never waited for longer. 1: exited with status 0 (or
 * reaped by the system); 0: failed or ended here. */
static int reap_within(pid_t pid, unsigned ms)
{
	for (unsigned waited = 0U;; waited += POLL_MS) {
		int state = poll_child(pid);
		if (state >= 0)
			return state;
		if (waited >= ms)
			break; /* polled once more after the last sleep: a process that just ended is not killed */
		sleep_ms(POLL_MS);
	}
	kill(pid, SIGKILL);
	while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
	}
	return 0;
}

/* The opener's answer on its status pipe. 1: it exited with status 0, or its subshell ended without writing one (the
 * status is unknown); 0: it exited with an error; -1: no answer yet. */
static int read_status(int fd)
{
	char buf[16];
	ssize_t n;
	do {
		n = read(fd, buf, sizeof(buf) - 1U);
	} while (n < 0 && errno == EINTR);
	if (n < 0)
		return errno == EAGAIN || errno == EWOULDBLOCK ? -1 : 1;
	if (n == 0)
		return 1;
	buf[n] = '\0';
	return buf[0] == '0' && (buf[1] == '\n' || buf[1] == '\0') ? 1 : 0;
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

static void drop(struct child *c)
{
	if (c->fd >= 0)
		close(c->fd);
	free(c);
}

static void *watcher_thread(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&g_mutex);
	for (;;) {
		if (g_stopping) {
			/* the module is going away: no failure can be shown any more. Each sh is reaped (it exits as soon
			 * as it has started the opener); the openers belong to init already and are never ended here. */
			while (g_children) {
				struct child *c = g_children;
				g_children = c->next; /* off the list first: tell() unlocks */
				tell(c, true);
				if (c->pid > 0 && c->fd >= 0)
					reap_within(c->pid, SHUTDOWN_REAP_MS);
				else if (c->pid > 0)
					poll_child(
						c->pid); /* started directly: it may be the browser, so it is never ended */
				drop(c);
			}
			break;
		}
		if (!g_children)
			break;
		struct child **link = &g_children;
		/* g_stopping is checked on every step: tell() unlocks, and shutdown may begin meanwhile */
		while (*link && !g_stopping) {
			struct child *c = *link;
			int answer = -1;
			if (c->pid > 0) {
				int state = poll_child(c->pid);
				if (state >= 0) {
					c->pid = 0; /* reaped */
					if (c->fd < 0)
						answer = state; /* the opener itself has answered */
					else if (state == 0)
						answer = 0; /* the sh could not start the opener */
				}
			}
			if (answer < 0 && !c->told) {
				if (c->fd >= 0)
					answer = read_status(c->fd);
				/* an xdg-open that runs the browser itself stays alive: still running this long counts as
				 * opened, so a failure it reports later is not shown (by design: after 10 s the person has
				 * either seen the page or left) */
				if (answer < 0 && now_ms() - c->start_ms >= g_success_after_ms)
					answer = 1;
			}
			if (c->pid == 0 && (c->told || answer >= 0)) {
				*link = c->next; /* done: off the list, then told */
				tell(c, answer == 1);
				drop(c);
				link = &g_children; /* the list may have grown while unlocked: walk it again */
				continue;
			}
			if (answer >= 0) {
				tell(c, answer == 1); /* its sh is not reaped yet: it stays on the list until it is */
				link = &g_children;
				continue;
			}
			link = &c->next;
		}
		if (g_stopping || !g_children)
			continue; /* to the drain above, or out */
		wait_wake(POLL_MS);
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

/* There was no thread to watch the opener: give its sh, then the opener, a moment (it normally hands the page over and
 * exits at once). An opener still running then is opening the page; it is not this process's child, so nothing is left
 * to reap. */
static enum pl_help_open_result answer_here(pid_t pid, int fd)
{
	if (fd < 0) /* started directly: its own answer, or it is ended so that it is reaped */
		return reap_within(pid, KILL_AFTER_MS) == 1 ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
	enum pl_help_open_result result = PL_HELP_OPEN_FAILED;
	if (reap_within(pid, KILL_AFTER_MS) == 1) {
		result = PL_HELP_OPEN_DONE;
		for (unsigned waited = 0U;; waited += POLL_MS) {
			int answer = read_status(fd);
			if (answer >= 0) {
				result = answer == 1 ? PL_HELP_OPEN_DONE : PL_HELP_OPEN_FAILED;
				break;
			}
			if (waited >= KILL_AFTER_MS)
				break;
			sleep_ms(POLL_MS);
		}
	}
	close(fd);
	return result;
}

/* A regular file this process may run (a directory's x bit only allows searching it) */
static bool runnable(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && S_ISREG(st.st_mode) && access(path, X_OK) == 0;
}

/* program's path as a PATH search finds it, into buf; false: it is not there. So a missing opener fails at once, as
 * before the sh stood between. As posix_spawnp, a directory or a file that cannot run is passed over; unlike it, an
 * empty PATH entry (the working directory) is skipped. */
static bool find_program(const char *program, char *buf, size_t size)
{
	if (!program[0])
		return false;
	if (strchr(program, '/'))
		return (size_t)snprintf(buf, size, "%s", program) < size && runnable(buf);
	const char *path = getenv("PATH");
	if (!path || !path[0])
		path = "/usr/bin:/bin";
	for (;;) {
		const char *end = strchr(path, ':');
		size_t len = end ? (size_t)(end - path) : strlen(path);
		if (len) {
			int n = snprintf(buf, size, "%.*s/%s", (int)len, path, program);
			if (n > 0 && (size_t)n < size && runnable(buf))
				return true;
		}
		if (!end)
			return false;
		path = end + 1;
	}
}

/* A pipe whose ends do not leak into anything else OBS starts (the sh gets the write end as fd 3: dup2 clears the
 * flag), the read end non-blocking. Linux makes both close-on-exec atomically; macOS has no pipe2, so another thread starting
 * a program in that instant could inherit an end, which at worst keeps a status pipe open longer. */
static bool make_pipe(int fds[2])
{
#ifdef __linux__
	if (pipe2(fds, O_CLOEXEC) != 0)
		return false;
#else
	if (pipe(fds) != 0)
		return false;
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	fcntl(fds[1], F_SETFD, FD_CLOEXEC);
#endif
	fcntl(fds[0], F_SETFL, O_NONBLOCK);
	return true;
}

/* The spawn attributes for every program this file starts: the signals the sh and its subshell rely on (they wait for
 * their own children and write to the pipe) at their defaults whatever OBS ignores, and no signal blocked whatever the
 * clicking thread blocks. OBS's own handling is not touched. */
static bool init_attr(posix_spawnattr_t *attr)
{
	if (posix_spawnattr_init(attr) != 0)
		return false;
	sigset_t defaults, none;
	sigemptyset(&defaults);
	sigaddset(&defaults, SIGCHLD);
	sigaddset(&defaults, SIGPIPE);
	sigemptyset(&none);
	if (posix_spawnattr_setsigdefault(attr, &defaults) == 0 && posix_spawnattr_setsigmask(attr, &none) == 0 &&
	    posix_spawnattr_setflags(attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK) == 0)
		return true;
	posix_spawnattr_destroy(attr);
	return false;
}

/* Starts /bin/sh with OPENER_SCRIPT for the opener at path; *status_fd: the status pipe's read end. Without /bin/sh the
 * opener is started directly, *status_fd -1. -1: not started. */
static pid_t spawn_opener(const char *path, const char *url, int *status_fd)
{
	int fds[2];
	if (!make_pipe(fds))
		return -1;
	int write_fd = fds[1];
	if (write_fd == 3) {
		/* dup2 onto itself would keep FD_CLOEXEC: move it out of the way first */
		write_fd = fcntl(fds[1], F_DUPFD_CLOEXEC, 4);
		close(fds[1]);
		if (write_fd < 0) {
			close(fds[0]);
			return -1;
		}
	}
	pid_t pid = -1;
	int err = -1;
	posix_spawn_file_actions_t actions;
	posix_spawnattr_t attr;
	bool have_attr = init_attr(&attr);
	if (have_attr && posix_spawn_file_actions_init(&actions) == 0) {
		char *argv[] = {(char *)"sh", (char *)"-c", (char *)OPENER_SCRIPT, (char *)path, (char *)url, NULL};
		err = posix_spawn_file_actions_adddup2(&actions, write_fd, 3);
		if (err == 0)
			err = posix_spawn(&pid, "/bin/sh", &actions, &attr, argv, PL_ENVIRON);
		posix_spawn_file_actions_destroy(&actions);
	}
	close(write_fd);
	if (err == 0) {
		if (have_attr)
			posix_spawnattr_destroy(&attr);
		*status_fd = fds[0];
		return pid;
	}
	close(fds[0]);
	if (have_attr && err == ENOENT) {
		/* no /bin/sh: the opener itself, as this module started it before the sh stood between */
		char *argv[] = {(char *)path, (char *)url, NULL};
		err = posix_spawn(&pid, path, NULL, &attr, argv, PL_ENVIRON);
	}
	if (have_attr)
		posix_spawnattr_destroy(&attr);
	if (err != 0)
		return -1;
	*status_fd = -1;
	return pid;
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
	char path[1024];
	if (!find_program(program, path, sizeof(path)))
		return PL_HELP_OPEN_FAILED;
	struct child *c = calloc(1, sizeof(*c));
	if (!c)
		return PL_HELP_OPEN_FAILED;
	int fd = -1;
	pid_t pid = spawn_opener(path, url, &fd);
	if (pid <= 0) {
		free(c);
		return PL_HELP_OPEN_FAILED;
	}
	c->pid = pid;
	c->fd = fd;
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
	return answer_here(pid, fd);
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
