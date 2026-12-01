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

/* The Help rows of Properties on a headless libobs (R-UX-24): the button and the hidden HelpNoBrowser row come last; a
 * failure known at once shows the row in the same window, the address as a link (copyable); a failure found later by
 * the watcher thread goes through the weak reference to the source, is kept, and rebuilds the Properties (OBS's
 * update_properties signal), where the row shows the address (and in every Properties built until a newer click or the
 * time limit); a source gone by then is left alone. Properties
 * without a source wait a moment for a later answer and show a failure in the same window; with no answer by then the
 * same row gives the address ("If no web browser opens"), and a failure after that shows nowhere else. An opener whose
 * answer comes before it returns leaves nothing freed that the click still reads. An earlier click's late failure
 * leaves a newer click's state alone, a newer click drops a kept failure, a rebuild queued for an earlier failure still
 * shows a newer one, and a failure kept while no Properties window was open is not shown by a later one after the
 * limit. A stand-in opener is used: no browser is opened. */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <obs-module.h>
#include <util/bmem.h>
#include <util/platform.h>
#include <util/threading.h>

#include "test-common.h"

#include "obs/help-button.h"

/* a translation with the characters rich text reads as markup (none of the 13 has them; one may one day) */
static bool g_markup_text;

/* English texts, as en-US.ini has them (check-locale-keys and check-locale-files test the real files) */
const char *obs_module_text(const char *key)
{
	if (strcmp(key, "Help") == 0)
		return "Help";
	if (strcmp(key, "HelpNoBrowser") == 0)
		return g_markup_text ? "Tom & \"Jerry\" <b>: %1 >" : "No web browser opened. The help is at %1";
	if (strcmp(key, "HelpIfNoBrowser") == 0)
		return "If no web browser opens, the help is at %1";
	return key;
}

#define URL_DE "https://jbrick2070.github.io/streamdeck-fadester/help/de/playlister.html"
/* the row as OBS's info label gets it: the address is a link there, which a right-click copies */
#define ROW_DE "No web browser opened. The help is at <a href=\"" URL_DE "\">" URL_DE "</a>"
/* ... and while the opener has not answered yet (Properties without a source) */
#define ROW_PENDING_DE "If no web browser opens, the help is at <a href=\"" URL_DE "\">" URL_DE "</a>"

/* ctest's SKIP_RETURN_CODE for this test (tests/CMakeLists.txt) */
#define SKIPPED 77

struct test_source {
	struct pl_help_button help;
};

static void *ts_create(obs_data_t *settings, obs_source_t *source)
{
	(void)settings;
	struct test_source *t = bzalloc(sizeof(*t));
	assert(pl_help_button_init(&t->help, source));
	return t;
}

static void ts_destroy(void *data)
{
	struct test_source *t = data;
	pl_help_button_free(&t->help);
	bfree(t);
}

static const char *ts_name(void *unused)
{
	(void)unused;
	return "Help test source";
}

static obs_properties_t *ts_properties(void *data)
{
	struct test_source *t = data;
	obs_properties_t *props = obs_properties_create();
	obs_properties_add_text(props, "version", "Playlister test", OBS_TEXT_INFO);
	pl_help_button_add(props, t ? &t->help : NULL);
	return props;
}

static struct obs_source_info test_source_info = {
	.id = "pl_test_help_source",
	.type = OBS_SOURCE_TYPE_INPUT,
	.get_name = ts_name,
	.create = ts_create,
	.destroy = ts_destroy,
	.get_properties = ts_properties,
};

static volatile long g_updates;
static volatile long g_late_threads_done;
static enum pl_help_open_result g_result;
static char g_opened[512];

static volatile long g_rebuilds_asked;

static void on_rebuild_asked(void)
{
	os_atomic_inc_long(&g_rebuilds_asked);
}

static void on_update_properties(void *data, calldata_t *cd)
{
	(void)data;
	(void)cd;
	os_atomic_inc_long(&g_updates);
}

struct late {
	pl_help_wait_fn wait;
	void *ctx;
	bool ok;
	unsigned delay_ms;
	os_event_t *gate; /* answers only once this is signalled; NULL: no gate */
};

static void *late_thread(void *data)
{
	struct late *l = data;
	if (l->gate)
		os_event_wait(l->gate);
	os_sleep_ms(l->delay_ms);
	l->wait(l->ctx, l->ok); /* as help-open.c's watcher: a background thread, later */
	bfree(l);
	os_atomic_inc_long(&g_late_threads_done);
	return NULL;
}

static bool g_late_ok;
static unsigned g_late_delay_ms = 20;
static os_event_t *g_late_gate; /* the next stand-in answers wait for it (NULL: none) */
/* the opener's answer comes before it returns (help-open.c's watcher may answer between handing the opener over and
 * the return): wait is called here, on the clicking thread */
static bool g_answer_before_return;
static volatile long g_answered_before_return; /* how often the ownership checks above ran */

static enum pl_help_open_result stand_in_opener(const char *url, pl_help_wait_fn wait, void *ctx)
{
	snprintf(g_opened, sizeof(g_opened), "%s", url);
	if (g_result != PL_HELP_OPEN_WAITING)
		return g_result;
	if (g_answer_before_return) {
		/* ownership before and after the answer, checked here, before the opener returns: the click and the answer
		 * each hold a reference; after the answer the click's is still held. The live count is read first, as it
		 * reads nothing of ctx (no other hand-over is alive in that part of the test). */
		assert(pl_help_button_waits_live_for_test() == 1);
		assert(pl_help_button_wait_refs_for_test(ctx) == 2);
		wait(ctx, g_late_ok);
		assert(pl_help_button_waits_live_for_test() == 1); /* not freed: the click still reads it */
		assert(pl_help_button_wait_refs_for_test(ctx) == 1);
		os_atomic_inc_long(&g_answered_before_return);
		return PL_HELP_OPEN_WAITING;
	}
	struct late *l = bzalloc(sizeof(*l));
	l->wait = wait;
	l->ctx = ctx;
	l->ok = g_late_ok;
	l->delay_ms = g_late_delay_ms;
	l->gate = g_late_gate;
	pthread_t thread;
	assert(pthread_create(&thread, NULL, late_thread, l) == 0);
	pthread_detach(thread);
	return PL_HELP_OPEN_WAITING;
}

static void wait_for(volatile long *counter, long n)
{
	for (int i = 0; i < 300 && os_atomic_load_long(counter) < n; ++i)
		os_sleep_ms(10);
	assert(os_atomic_load_long(counter) == n);
}

static obs_property_t *last_two(obs_properties_t *props, obs_property_t **before_last)
{
	obs_property_t *prev = NULL, *last = NULL;
	for (obs_property_t *p = obs_properties_first(props); p; obs_property_next(&p)) {
		prev = last;
		last = p;
	}
	*before_last = prev;
	return last;
}

static obs_property_t *row_of(obs_properties_t *props)
{
	return obs_properties_get(props, PL_HELP_NO_BROWSER_PROPERTY);
}

int main(void)
{
	pl_test_no_crash_dialogs();
	if (!obs_startup("de-DE", NULL, NULL)) {
#if !defined(_WIN32) && !defined(__APPLE__)
		/* libobs on Linux opens an X display for its hotkeys (obs-nix-x11.c) and cannot start without one: with no
		 * DISPLAY at all (a desktop-less build machine) it is reported skipped to ctest (SKIP_RETURN_CODE), never
		 * passed. With a DISPLAY (CI runs ctest under xvfb-run) a failure is a real one. */
		const char *display = getenv("DISPLAY");
		if (!display || !display[0]) {
			fprintf(stderr,
				"test-help-button: SKIPPED: no DISPLAY (libobs needs an X display; try xvfb-run)\n");
			return SKIPPED;
		}
#endif
		assert(!"obs_startup failed");
	}
	obs_register_source(&test_source_info);
	pl_help_button_set_opener_for_test(stand_in_opener);
	pl_help_button_set_rebuild_observer_for_test(on_rebuild_asked);

	obs_source_t *source = obs_source_create_private("pl_test_help_source", "help test", NULL);
	assert(source);
	signal_handler_t *sh = obs_source_get_signal_handler(source);
	signal_handler_connect(sh, "update_properties", on_update_properties, NULL);

	/* the rows: Help, then the hidden row, last; Help is a plain button */
	obs_properties_t *props = obs_source_properties(source);
	obs_property_t *help = NULL;
	obs_property_t *row = last_two(props, &help);
	assert(help && strcmp(obs_property_name(help), PL_HELP_PROPERTY) == 0);
	assert(obs_property_get_type(help) == OBS_PROPERTY_BUTTON);
	assert(obs_property_button_type(help) == OBS_BUTTON_DEFAULT);
	assert(strcmp(obs_property_description(help), "Help") == 0);
	assert(strcmp(obs_property_long_description(help), "Help.Tooltip") == 0);
	assert(row && strcmp(obs_property_name(row), PL_HELP_NO_BROWSER_PROPERTY) == 0);
	assert(!obs_property_visible(row));

	/* the browser opened: nothing changes */
	g_result = PL_HELP_OPEN_DONE;
	assert(!obs_property_button_clicked(help, source));
	assert(strcmp(g_opened, URL_DE) == 0); /* OBS runs in German */
	assert(!obs_property_visible(row));

	/* no browser, known at once: the row in the same window, no rebuild */
	g_result = PL_HELP_OPEN_FAILED;
	assert(obs_property_button_clicked(help, source));
	assert(obs_property_visible(row));
	assert(strcmp(obs_property_description(row), ROW_DE) == 0);
	assert(os_atomic_load_long(&g_updates) == 0);
	/* clicked again and opened: the row goes (true redraws the window) */
	g_result = PL_HELP_OPEN_DONE;
	assert(obs_property_button_clicked(help, source));
	assert(!obs_property_visible(row));
	obs_properties_destroy(props);

	/* the opener starts, then succeeds later: no rebuild */
	props = obs_source_properties(source);
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_result = PL_HELP_OPEN_WAITING;
	g_late_ok = true;
	assert(!obs_property_button_clicked(help, source));
	wait_for(&g_late_threads_done, 1);
	assert(os_atomic_load_long(&g_updates) == 0);

	/* the opener starts, then fails later: the source's Properties are rebuilt once and show the address, as does
	 * any Properties built within the limit */
	g_late_ok = false;
	assert(!obs_property_button_clicked(help, source));
	assert(!obs_property_visible(row_of(props)));
	wait_for(&g_late_threads_done, 2);
	wait_for(&g_updates, 1);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 1); /* the observer sees what the signal saw */
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* what OBS does on update_properties */
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* reopened within the time limit: still shown */
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);

	/* the source is gone before the opener fails: nothing is touched, nothing is rebuilt. Its signals go with it, so
	 * the rebuild is watched through the observer, which the button calls before every rebuild it asks for. */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_late_delay_ms = 200;
	assert(obs_property_button_clicked(help, source)); /* the row shown above goes: true redraws the window */
	assert(!obs_property_visible(row_of(props)));
	obs_properties_destroy(props);
	signal_handler_disconnect(sh, "update_properties", on_update_properties, NULL);
	obs_source_release(source);
	wait_for(&g_late_threads_done, 3);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 1);
	assert(os_atomic_load_long(&g_updates) == 1);

	/* Properties without a source (OBS's defaults): the rows are there, and a failure shows at once */
	props = obs_get_source_properties("pl_test_help_source");
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	assert(help && !obs_property_visible(row_of(props)));
	g_result = PL_HELP_OPEN_FAILED;
	assert(obs_property_button_clicked(help, NULL));
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	obs_properties_destroy(props);

	/* without a source, the opener starts and answers later: the click waits for it (nothing can be rebuilt later).
	 * Opened: nothing shows */
	props = obs_get_source_properties("pl_test_help_source");
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_result = PL_HELP_OPEN_WAITING;
	g_late_delay_ms = 20;
	g_late_ok = true;
	assert(!obs_property_button_clicked(help, NULL));
	assert(!obs_property_visible(row_of(props)));
	wait_for(&g_late_threads_done, 4);
	/* failed: the row shows in the same window, no rebuild asked for */
	g_late_ok = false;
	assert(obs_property_button_clicked(help, NULL));
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	wait_for(&g_late_threads_done, 5);
	obs_properties_destroy(props);
	props = obs_get_source_properties("pl_test_help_source"); /* shown in that window already: not again */
	assert(!obs_property_visible(row_of(props)));

	/* no answer within the wait: the same window gives the address now, as a plain info text (it may yet open), since
	 * nothing can rebuild it later */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	pl_help_button_set_sourceless_wait_ms_for_test(30);
	g_late_delay_ms = 600; /* far beyond the 30 ms wait, even on a slow runner */
	assert(obs_property_button_clicked(help, NULL));
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_PENDING_DE) == 0);
	assert(obs_property_text_info_type(row_of(props)) == OBS_TEXT_INFO_NORMAL);
	obs_properties_destroy(props);
	/* the failure after that is logged only: the next Properties without a source show nothing */
	wait_for(&g_late_threads_done, 6);
	props = obs_get_source_properties("pl_test_help_source");
	assert(!obs_property_visible(row_of(props)));
	/* a failure within the wait is a warning again, in the same row */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	pl_help_button_set_sourceless_wait_ms_for_test(0);
	g_late_delay_ms = 20;
	assert(obs_property_button_clicked(help, NULL));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	assert(obs_property_text_info_type(row_of(props)) == OBS_TEXT_INFO_WARNING);
	wait_for(&g_late_threads_done, 7);
	obs_properties_destroy(props);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 1); /* nothing without a source asked for a rebuild */

	/* the opener answers before it returns (Codex 6.1 final review, MUST): the click must not read what the answer
	 * freed. The button holds a reference for the click until it is done, so every hand-over is freed exactly once,
	 * after both are done (a freed one is overwritten in the test build, so a read after it would go wrong here) */
	g_answer_before_return = true;
	source = obs_source_create_private("pl_test_help_source", "help test 2", NULL);
	assert(source);
	sh = obs_source_get_signal_handler(source);
	signal_handler_connect(sh, "update_properties", on_update_properties, NULL);
	props = obs_source_properties(source);
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_late_ok = true; /* a source's Properties, opened */
	assert(!obs_property_button_clicked(help, source));
	assert(pl_help_button_waits_live_for_test() == 0);
	assert(os_atomic_load_long(&g_updates) == 1);
	g_late_ok = false; /* failed: rebuilt once, the row shows on the rebuild */
	assert(!obs_property_button_clicked(help, source));
	assert(pl_help_button_waits_live_for_test() == 0);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 2);
	wait_for(&g_updates, 2);
	obs_properties_destroy(props);
	props = obs_source_properties(source);
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	obs_properties_destroy(props);
	signal_handler_disconnect(sh, "update_properties", on_update_properties, NULL);
	obs_source_release(source);
	props = obs_get_source_properties("pl_test_help_source"); /* without a source: the answer is there at once */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	assert(obs_property_button_clicked(help, NULL));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	assert(pl_help_button_waits_live_for_test() == 0);
	g_late_ok = true;
	assert(obs_property_button_clicked(help, NULL)); /* opened: the row goes (true redraws the window) */
	assert(!obs_property_visible(row_of(props)));
	assert(pl_help_button_waits_live_for_test() == 0);
	obs_properties_destroy(props);
	g_answer_before_return = false;
	assert(os_atomic_load_long(&g_answered_before_return) == 4);
	assert(os_atomic_load_long(&g_late_threads_done) == 7); /* no stand-in thread was started for these */

	/* without a source, the event to wait on cannot be made (Codex 6.1 confirm review): no wait, the address shows at
	 * once as pending, and the later answer frees the hand-over */
	pl_help_button_fail_event_init_for_test(true);
	props = obs_get_source_properties("pl_test_help_source");
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_late_ok = false;
	g_late_delay_ms = 20;
	assert(obs_property_button_clicked(help, NULL));
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_PENDING_DE) == 0);
	assert(obs_property_text_info_type(row_of(props)) == OBS_TEXT_INFO_NORMAL);
	wait_for(&g_late_threads_done, 8);
	assert(pl_help_button_waits_live_for_test() == 0);
	/* the opener fails at once: still the warning, as before */
	g_result = PL_HELP_OPEN_FAILED;
	assert(obs_property_button_clicked(help, NULL));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	assert(obs_property_text_info_type(row_of(props)) == OBS_TEXT_INFO_WARNING);
	obs_properties_destroy(props);
	pl_help_button_fail_event_init_for_test(false);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 2); /* nothing without a source asked for a rebuild */

	/* an earlier click's failure comes after a newer click opened the browser (pre-release review): the newer click's
	 * state stays, nothing is kept, nothing is rebuilt. The earlier answer is held back until the newer click is done. */
	long done0 = os_atomic_load_long(&g_late_threads_done);
	long rebuilds0 = os_atomic_load_long(&g_rebuilds_asked);
	long updates0 = os_atomic_load_long(&g_updates);
	source = obs_source_create_private("pl_test_help_source", "help test 3", NULL);
	assert(source);
	sh = obs_source_get_signal_handler(source);
	signal_handler_connect(sh, "update_properties", on_update_properties, NULL);
	props = obs_source_properties(source);
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	os_event_t *gate = NULL;
	assert(os_event_init(&gate, OS_EVENT_TYPE_MANUAL) == 0);
	g_late_gate = gate;
	g_result = PL_HELP_OPEN_WAITING;
	g_late_ok = false;
	g_late_delay_ms = 0;
	assert(!obs_property_button_clicked(help, source)); /* fails later, once the gate opens */
	g_late_gate = NULL;
	g_result = PL_HELP_OPEN_DONE;
	assert(!obs_property_button_clicked(help, source)); /* the newer click opened */
	os_event_signal(gate);
	wait_for(&g_late_threads_done, done0 + 1);
	os_event_destroy(gate);
	assert(os_atomic_load_long(&g_rebuilds_asked) == rebuilds0);
	assert(os_atomic_load_long(&g_updates) == updates0);
	obs_properties_destroy(props);
	props = obs_source_properties(source);
	assert(!obs_property_visible(row_of(props)));

	/* a failure kept (its rebuild asked for), then a newer click opens the browser: the kept failure is dropped, and
	 * the next Properties built shows no row */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_result = PL_HELP_OPEN_WAITING;
	g_late_ok = false;
	g_late_delay_ms = 0;
	assert(!obs_property_button_clicked(help, source));
	wait_for(&g_late_threads_done, done0 + 2);
	wait_for(&g_rebuilds_asked, rebuilds0 + 1); /* kept */
	wait_for(&g_updates, updates0 + 1);
	g_result = PL_HELP_OPEN_DONE;
	assert(!obs_property_button_clicked(help, source));
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* the rebuild asked for by the earlier failure */
	assert(!obs_property_visible(row_of(props)));

	/* the rebuild queued for an earlier failure runs after a newer click failed at once: the row stays, with the newer
	 * failure, in that rebuild and in the next */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_result = PL_HELP_OPEN_WAITING;
	g_late_ok = false;
	g_late_delay_ms = 0;
	assert(!obs_property_button_clicked(help, source));
	wait_for(&g_late_threads_done, done0 + 3);
	wait_for(&g_rebuilds_asked, rebuilds0 + 2); /* its rebuild is queued, not run yet */
	wait_for(&g_updates, updates0 + 2);
	g_result = PL_HELP_OPEN_FAILED;
	assert(obs_property_button_clicked(help, source)); /* shown in this window at once */
	assert(obs_property_visible(row_of(props)));
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* the queued rebuild */
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), ROW_DE) == 0);
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* built again within the limit */
	assert(obs_property_visible(row_of(props)));
	assert(os_atomic_load_long(&g_rebuilds_asked) == rebuilds0 + 2); /* the failure at once asked for none */

	/* Properties closed before the failure (pre-release review): the address is kept for the rebuild, but no window is
	 * open to show it; a Properties opened after PL_HELP_FAILED_SHOW_MS shows nothing */
	pl_help_button_set_failed_show_ms_for_test(50);
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_result = PL_HELP_OPEN_WAITING;
	g_late_ok = false;
	g_late_delay_ms = 20;
	assert(obs_property_button_clicked(help, source)); /* the row shown above goes: true redraws the window */
	assert(!obs_property_visible(row_of(props)));
	obs_properties_destroy(props); /* closed */
	wait_for(&g_late_threads_done, done0 + 4);
	wait_for(&g_rebuilds_asked, rebuilds0 + 3);
	wait_for(&g_updates, updates0 + 3);
	os_sleep_ms(200); /* far beyond the 50 ms */
	props = obs_source_properties(source);
	assert(!obs_property_visible(row_of(props)));
	obs_properties_destroy(props);
	pl_help_button_set_failed_show_ms_for_test(0);
	signal_handler_disconnect(sh, "update_properties", on_update_properties, NULL);
	obs_source_release(source);

	/* a translation with &, quotes, < and > reaches OBS's label escaped, so the label shows it as written and only the
	 * address is a link */
	g_markup_text = true;
	g_result = PL_HELP_OPEN_FAILED;
	props = obs_get_source_properties("pl_test_help_source");
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	assert(obs_property_button_clicked(help, NULL));
	assert(strcmp(obs_property_description(row_of(props)),
		      "Tom &amp; &quot;Jerry&quot; &lt;b&gt;: <a href=\"" URL_DE "\">" URL_DE "</a> &gt;") == 0);
	obs_properties_destroy(props);
	g_markup_text = false;

	assert(pl_help_button_waits_live_for_test() == 0); /* every hand-over freed */
	pl_help_button_set_opener_for_test(NULL);
	pl_help_button_set_rebuild_observer_for_test(NULL);
	obs_shutdown();
	printf("test-help-button: all passed\n");
	return 0;
}
