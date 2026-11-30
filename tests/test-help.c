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
 * not, a program that cannot start fails at once, and every child is reaped (no zombie). No test opens a browser. */

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* nanosleep, waitpid under a strict -std=c17 */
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
#include <sched.h>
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
	g_last_ok = ok ? 1 : 0;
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

static void test_opener_child(void)
{
	/* "true" stands for an opener that hands the page over: reported once as ok */
	assert(pl_help_open_with("true", BASE "en/playlister.html", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(1);
	assert(g_last_ok == 1);

	/* "false" stands for xdg-open or open exiting with an error after it started: reported once, not ok */
	assert(pl_help_open_with("false", BASE "en/playlister.html", on_wait, (void *)&g_calls) ==
	       PL_HELP_OPEN_WAITING);
	wait_for_calls(2);
	assert(g_last_ok == 0);

	/* a program that is not there: fails at once, wait is never called */
	assert(pl_help_open_with("playlister-no-such-opener", BASE "en/playlister.html", on_wait, (void *)&g_calls) ==
	       PL_HELP_OPEN_FAILED);

	/* several at once, all reaped */
	for (int i = 0; i < 5; ++i)
		assert(pl_help_open_with("true", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(7);
	assert(pl_help_open_with("false", "x", on_wait, (void *)&g_calls) == PL_HELP_OPEN_WAITING);
	wait_for_calls(8);

	/* no zombie: every child was waited for, so this process has none left */
	errno = 0;
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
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
#endif
	printf("test-help: all passed\n");
	return 0;
}
