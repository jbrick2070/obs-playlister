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
 * failure known at once shows the row in the same window; a failure found later by the watcher thread goes through the
 * weak reference to the source, is kept, and rebuilds the Properties (OBS's update_properties signal), where the row
 * shows the address once; a source gone by then is left alone. A stand-in opener is used: no browser is opened. */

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

/* English texts, as en-US.ini has them (check-locale-keys and check-locale-files test the real files) */
const char *obs_module_text(const char *key)
{
	if (strcmp(key, "Help") == 0)
		return "Help";
	if (strcmp(key, "HelpNoBrowser") == 0)
		return "No web browser opened. The help is at %1";
	return key;
}

#define URL_DE "https://jbrick2070.github.io/streamdeck-fadester/help/de/playlister.html"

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
};

static void *late_thread(void *data)
{
	struct late *l = data;
	os_sleep_ms(l->delay_ms);
	l->wait(l->ctx, l->ok); /* as help-open.c's watcher: a background thread, later */
	bfree(l);
	os_atomic_inc_long(&g_late_threads_done);
	return NULL;
}

static bool g_late_ok;
static unsigned g_late_delay_ms = 20;

static enum pl_help_open_result stand_in_opener(const char *url, pl_help_wait_fn wait, void *ctx)
{
	snprintf(g_opened, sizeof(g_opened), "%s", url);
	if (g_result != PL_HELP_OPEN_WAITING)
		return g_result;
	struct late *l = bzalloc(sizeof(*l));
	l->wait = wait;
	l->ctx = ctx;
	l->ok = g_late_ok;
	l->delay_ms = g_late_delay_ms;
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
#if defined(_WIN32) || defined(__APPLE__)
		assert(!"obs_startup failed"); /* headless libobs always starts here: a real failure */
#else
		/* libobs on Linux opens an X display for its hotkeys (obs-nix-x11.c) and cannot start without one (the CI
		 * build jobs have none): reported skipped to ctest (SKIP_RETURN_CODE), never passed. */
		const char *display = getenv("DISPLAY");
		fprintf(stderr,
			"test-help-button: SKIPPED: libobs could not start (DISPLAY=%s; it needs an X display)\n",
			display ? display : "(not set)");
		return SKIPPED;
#endif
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
	assert(strcmp(obs_property_description(row), "No web browser opened. The help is at " URL_DE) == 0);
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

	/* the opener starts, then fails later: the source's Properties are rebuilt once, and show the address once */
	g_late_ok = false;
	assert(!obs_property_button_clicked(help, source));
	assert(!obs_property_visible(row_of(props)));
	wait_for(&g_late_threads_done, 2);
	wait_for(&g_updates, 1);
	assert(os_atomic_load_long(&g_rebuilds_asked) == 1); /* the observer sees what the signal saw */
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* what OBS does on update_properties */
	assert(obs_property_visible(row_of(props)));
	assert(strcmp(obs_property_description(row_of(props)), "No web browser opened. The help is at " URL_DE) == 0);
	obs_properties_destroy(props);
	props = obs_source_properties(source); /* reopened: shown once, so hidden now */
	assert(!obs_property_visible(row_of(props)));

	/* the source is gone before the opener fails: nothing is touched, nothing is rebuilt. Its signals go with it, so
	 * the rebuild is watched through the observer, which the button calls before every rebuild it asks for. */
	help = obs_properties_get(props, PL_HELP_PROPERTY);
	g_late_delay_ms = 200;
	assert(!obs_property_button_clicked(help, source));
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
	obs_properties_destroy(props);

	pl_help_button_set_opener_for_test(NULL);
	pl_help_button_set_rebuild_observer_for_test(NULL);
	obs_shutdown();
	printf("test-help-button: all passed\n");
	return 0;
}
