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

/* The Help button's address and opener (Fadester 1.6.0, help everywhere, design v2 A0 and A6): the language pick
 * against the suite's shared vector file (tests/vectors/help-lang.tsv, the same file as in streamdeck-fadester and
 * midi-fadester), the page URL, and on macOS and Linux the opener's child: a later failure is reported, a success is
 * not, a program that cannot start fails at once, every child is reaped (no zombie), and an opener still running at
 * module unload is not this process's child, so it leaves no zombie when it ends later. No test opens a browser. */

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* nanosleep, waitpid, mkstemp under a strict -std=c17 */
#endif

#undef NDEBUG
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "test-common.h"

#include "obs/help-open.h"
#include "obs/help-url.h"

#ifndef _WIN32
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif

#define BASE "https://jbrick2070.github.io/streamdeck-fadester/help/"

static void test_vectors(void)
{
	FILE *f = pl_test_fopen(PL_HELP_VECTORS_FILE, "rb");
	assert(f);
	char line[256];
	int rows = 0;
	bool saw_null = false, saw_empty = false;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (line[0] == '#' || line[0] == '\0')
			continue;
		char *tab = strchr(line, '\t');
		assert(tab);
		*tab = '\0';
		const char *input = line;
		const char *expected = tab + 1;
		if (strcmp(input, "<null>") == 0) {
			input = NULL;
			saw_null = true;
		} else if (strcmp(input, "<empty>") == 0) {
			input = "";
			saw_empty = true;
		}
		const char *got = pl_help_lang(input);
		if (strcmp(got, expected) != 0) {
			fprintf(stderr, "help-lang.tsv: %s -> %s, expected %s\n", input ? input : "<null>", got,
				expected);
			assert(false);
		}
		++rows;
	}
	fclose(f);
	assert(rows == 23); /* the 13 languages and the 10 awkward inputs of design v2 A0 */
	assert(saw_null && saw_empty);
}

static void test_page_url(void)
{
	char url[256];
	pl_help_page_url("de-DE", PL_HELP_PAGE, url, sizeof(url));
	assert(strcmp(url, BASE "de/playlister.html") == 0);
	pl_help_page_url("zh_TW.UTF-8", PL_HELP_PAGE, url, sizeof(url));
	assert(strcmp(url, BASE "zh-TW/playlister.html") == 0);
	pl_help_page_url("pt-PT", PL_HELP_PAGE, url, sizeof(url));
	assert(strcmp(url, BASE "pt-BR/playlister.html") == 0);
	pl_help_page_url(NULL, PL_HELP_PAGE, url, sizeof(url));
	assert(strcmp(url, BASE "en/playlister.html") == 0);
	pl_help_page_url("pl-PL", NULL, url, sizeof(url)); /* not one of the thirteen; no page: the help home */
	assert(strcmp(url, BASE "en/index.html") == 0);
	char tiny[8];
	pl_help_page_url("en-US", PL_HELP_PAGE, tiny, sizeof(tiny)); /* cut, never overrun */
	assert(strlen(tiny) == sizeof(tiny) - 1U);
	pl_help_page_url("en-US", PL_HELP_PAGE, NULL, 16U); /* no buffer: nothing happens */
}

/* Nothing to open: fails at once on every system, and starts nothing (no browser on Windows either). */
static void test_open_nothing(void)
{
	assert(pl_help_open("", NULL, NULL) == PL_HELP_OPEN_FAILED);
	assert(pl_help_open(NULL, NULL, NULL) == PL_HELP_OPEN_FAILED);
}

#ifndef _WIN32
static volatile int g_calls;
static volatile int g_last_ok = -1;

static void on_wait(void *ctx, bool ok)
{
	assert(ctx == (void *)&g_calls);
	__atomic_store_n(&g_last_ok, ok ? 1 : 0, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&g_calls, 1, __ATOMIC_SEQ_CST);
}

static void wait_for_calls(int n)
{
	for (int i = 0; i < 1000 && __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST) < n; ++i) {
		struct timespec ts = {0, 10 * 1000 * 1000};
		nanosleep(&ts, NULL);
	}
	assert(__atomic_load_n(&g_calls, __ATOMIC_SEQ_CST) == n);
}

static void wait_until_idle(void);

/* Writes an executable shell script body to path */
static void write_script(const char *path, const char *body)
{
	FILE *f = fopen(path, "w");
	assert(f);
	assert(fputs(body, f) >= 0);
	assert(fclose(f) == 0);
	assert(chmod(path, 0700) == 0);
}

static bool exists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0;
}

static void test_opener_child(void)
{
	/* "true" stands for an opener that hands the page over: reported once as ok */
	assert(pl_help_open_with("true", BASE "en/playlister.html", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(1);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1);

	/* "false" stands for xdg-open or open exiting with an error after it started: reported once, not ok */
	assert(pl_help_open_with("false", BASE "en/playlister.html", on_wait, (void *)&g_calls) ==
	       PL_HELP_OPEN_WAITING);
	wait_for_calls(2);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 0);

	/* a program that is not there, or no program: fails at once, wait is never called */
	assert(pl_help_open_with("playlister-no-such-opener", BASE "en/playlister.html", on_wait, (void *)&g_calls) ==
	       PL_HELP_OPEN_FAILED);
	assert(pl_help_open_with("", BASE "en/playlister.html", on_wait, (void *)&g_calls) == PL_HELP_OPEN_FAILED);

	/* several at once, all reaped */
	for (int i = 0; i < 5; ++i)
		assert(pl_help_open_with("true", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(7);
	assert(pl_help_open_with("false", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(8);

	/* no zombie: every child was waited for, so this process has none left (the last answer can come before the
	 * watcher has reaped its sh: wait until it has nothing left) */
	wait_until_idle();
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
}

static double seconds_since(const struct timespec *start)
{
	struct timespec end;
	clock_gettime(CLOCK_MONOTONIC, &end);
	return (double)(end.tv_sec - start->tv_sec) + (double)(end.tv_nsec - start->tv_nsec) / 1e9;
}

/* Waits (at most 3 s) until the watcher thread has found nothing left and ended */
static void wait_until_idle(void)
{
	for (int i = 0; i < 300 && pl_help_open_watcher_running_for_test(); ++i) {
		struct timespec ts = {0, 10 * 1000 * 1000};
		nanosleep(&ts, NULL);
	}
	assert(!pl_help_open_watcher_running_for_test());
}

/* An opener that outlives the set time and then fails: told once, "ok"; its late status goes nowhere, and nothing is
 * left to reap here (the sh was reaped at once, the opener is not this process's child). */
static void test_late_failure_after_the_time(void)
{
	char script[] = "/tmp/pl-help-late-XXXXXX";
	int fd = mkstemp(script);
	assert(fd >= 0);
	const char body[] = "#!/bin/sh\nsleep 0.4\nexit 1\n";
	assert(write(fd, body, sizeof(body) - 1) == (ssize_t)(sizeof(body) - 1));
	close(fd);
	assert(chmod(script, 0700) == 0);

	pl_help_open_set_success_after_ms(100);
	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	assert(pl_help_open_with(script, "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(before + 1);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1); /* counted as opened */
	wait_until_idle();                                          /* nothing left to hear from */
	struct timespec ts = {0, 500 * 1000 * 1000};
	nanosleep(&ts, NULL);                                              /* it has exited (status 1) by now */
	assert(__atomic_load_n(&g_calls, __ATOMIC_SEQ_CST) == before + 1); /* its late failure is not reported */
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD); /* no zombie */
	unlink(script);
	pl_help_open_set_success_after_ms(PL_HELP_SUCCESS_AFTER_MS);
}

/* The opener is looked up as posix_spawnp would: a directory of the same name earlier on PATH, or an empty PATH entry,
 * does not stop the search */
static void test_path_search(void)
{
	char dir[] = "/tmp/pl-help-path-XXXXXX";
	assert(mkdtemp(dir));
	char shadow[64], bin[64], opener_dir[96], opener[96];
	snprintf(shadow, sizeof(shadow), "%s/a", dir);
	snprintf(bin, sizeof(bin), "%s/b", dir);
	snprintf(opener_dir, sizeof(opener_dir), "%s/pl-help-opener", shadow);
	snprintf(opener, sizeof(opener), "%s/pl-help-opener", bin);
	assert(mkdir(shadow, 0700) == 0 && mkdir(bin, 0700) == 0 && mkdir(opener_dir, 0700) == 0);
	write_script(opener, "#!/bin/sh\nexit 0\n");

	const char *old = getenv("PATH");
	char *saved = old ? strdup(old) : NULL;
	char path[2048];
	snprintf(path, sizeof(path), "%s::%s:%s", shadow, bin, saved ? saved : "/usr/bin:/bin");
	assert(setenv("PATH", path, 1) == 0);
	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	assert(pl_help_open_with("pl-help-opener", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(before + 1);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1); /* the script in b ran, not the directory in a */
	/* a directory named by its path is no opener either */
	assert(pl_help_open_with(opener_dir, "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_FAILED);
	if (saved)
		assert(setenv("PATH", saved, 1) == 0);
	else
		assert(unsetenv("PATH") == 0);
	free(saved);
	wait_until_idle();

	unlink(opener);
	rmdir(opener_dir);
	rmdir(shadow);
	rmdir(bin);
	rmdir(dir);
}

/* An opener in a folder with a space, and an address full of quotes and shell syntax: the opener gets the address as
 * its one argument, unchanged, and the shell runs none of it */
static void test_hostile_address(void)
{
	char dir[] = "/tmp/pl help XXXXXX";
	assert(mkdtemp(dir));
	char opener[64], out[80], marker[64], url[400];
	snprintf(opener, sizeof(opener), "%s/my opener", dir);
	snprintf(out, sizeof(out), "%s.out", opener);
	snprintf(marker, sizeof(marker), "%s/X", dir);
	/* the opener writes how many arguments it got and the first one */
	write_script(opener, "#!/bin/sh\nprintf '%s|%s' \"$#\" \"$1\" > \"$0.out\"\n");
	snprintf(url, sizeof(url), "a b\"'$(touch '%s');touch \"%s\"`touch %s`|& ; *", marker, marker, marker);

	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	assert(pl_help_open_with(opener, url, on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(before + 1);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1);
	wait_until_idle();

	char expected[420], got[420] = {0};
	snprintf(expected, sizeof(expected), "1|%s", url);
	FILE *f = fopen(out, "r");
	assert(f);
	size_t n = fread(got, 1, sizeof(got) - 1, f);
	fclose(f);
	got[n] = '\0';
	assert(strcmp(got, expected) == 0);
	assert(!exists(marker));

	unlink(out);
	unlink(opener);
	rmdir(dir);
}

/* One watcher thread for every click; a click after the list drained starts a new one */
static void test_one_watcher(void)
{
	wait_until_idle();
	unsigned started = pl_help_open_watchers_started_for_test();
	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	for (int i = 0; i < 6; ++i)
		assert(pl_help_open_with("sleep", "0.3", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	assert(pl_help_open_watchers_started_for_test() == started + 1); /* repeated clicks share it */
	wait_for_calls(before + 6);
	wait_until_idle(); /* the list drained: it ended */
	assert(pl_help_open_with("true", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	assert(pl_help_open_watchers_started_for_test() == started + 2); /* a new one for the next click */
	wait_for_calls(before + 7);
	wait_until_idle();
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
}

/* Module unload, after an opener counted as opened and while one is still awaited */
static void test_shutdown(void)
{
	/* an opener that stays running (an xdg-open that runs the browser itself) counts as opened after the set time */
	pl_help_open_set_success_after_ms(100);
	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	assert(pl_help_open_with("sleep", "3", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(before + 1);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1);

	/* nothing is left to hear from: shutdown returns at once */
	struct timespec start;
	clock_gettime(CLOCK_MONOTONIC, &start);
	pl_help_open_shutdown();
	assert(seconds_since(&start) < 0.25);
	assert(!pl_help_open_watcher_running_for_test());
	assert(__atomic_load_n(&g_calls, __ATOMIC_SEQ_CST) == before + 1); /* told once only */

	/* a watcher still waiting for an answer is told ok at once, and joined within moments; the still-running child is
	 * left alone */
	pl_help_open_set_success_after_ms(60000);
	assert(pl_help_open_with("sleep", "3", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	clock_gettime(CLOCK_MONOTONIC, &start);
	pl_help_open_shutdown();
	assert(seconds_since(&start) < 0.25);
	assert(__atomic_load_n(&g_calls, __ATOMIC_SEQ_CST) == before + 2);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1);
	pl_help_open_set_success_after_ms(PL_HELP_SUCCESS_AFTER_MS);

	/* used again after a shutdown (the module loaded again): a click starts a new watcher and is answered */
	unsigned started = pl_help_open_watchers_started_for_test();
	assert(pl_help_open_with("false", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	assert(pl_help_open_watchers_started_for_test() == started + 1);
	wait_for_calls(before + 3);
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 0);
	pl_help_open_shutdown();
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 &&
	       errno == ECHILD); /* the "sleep 3" openers run, but not as children */
}

/* An opener still running at module unload that exits afterwards, with no watcher left: it is not ended by the unload
 * (it may be the browser) and leaves no zombie, as it is not this process's child at all (the sh that started it in the
 * background was reaped at unload). */
static void test_child_after_shutdown(void)
{
	char script[] = "/tmp/pl-help-after-XXXXXX";
	int fd = mkstemp(script);
	assert(fd >= 0);
	close(fd);
	char marker[64], body[200];
	snprintf(marker, sizeof(marker), "%s.done", script);
	snprintf(body, sizeof(body), "#!/bin/sh\nsleep 0.3\ntouch '%s'\n", marker);
	write_script(script, body);

	pl_help_open_set_success_after_ms(60000);
	int before = __atomic_load_n(&g_calls, __ATOMIC_SEQ_CST);
	assert(pl_help_open_with(script, "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	pl_help_open_shutdown();
	wait_for_calls(before + 1); /* told ok at unload */
	assert(__atomic_load_n(&g_last_ok, __ATOMIC_SEQ_CST) == 1);
	assert(!pl_help_open_watcher_running_for_test());
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD); /* the opener still runs, not as a child */
	assert(!exists(marker));
	for (int i = 0; i < 300 && !exists(marker); ++i) {
		struct timespec ts = {0, 10 * 1000 * 1000};
		nanosleep(&ts, NULL);
	}
	assert(exists(marker)); /* it ran to its end after the unload */
	struct timespec ts = {0, 100 * 1000 * 1000};
	nanosleep(&ts, NULL); /* and has exited */
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD); /* leaving no zombie here */
	unlink(marker);
	unlink(script);
	pl_help_open_set_success_after_ms(PL_HELP_SUCCESS_AFTER_MS);
}
#endif

int main(void)
{
	pl_test_no_crash_dialogs();
	test_vectors();
	test_page_url();
	test_open_nothing();
#ifndef _WIN32
	test_opener_child();
	test_late_failure_after_the_time();
	test_path_search();
	test_hostile_address();
	test_one_watcher();
	test_child_after_shutdown();
	test_shutdown(); /* last: it leaves "sleep 3" openers running */
#else
	pl_help_open_shutdown(); /* nothing is watched on Windows: returns at once */
#endif
	printf("test-help: all passed\n");
	return 0;
}
