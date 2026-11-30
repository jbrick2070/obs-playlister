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

#include "help-button.h"
#include "help-url.h"

#include <util/bmem.h>
#include <util/dstr.h>
#include <plugin-support.h>

#ifdef PL_HELP_TEST_HOOKS
static pl_help_opener_fn g_opener_for_test = NULL;
static void (*g_rebuild_observer_for_test)(void) = NULL;

void pl_help_button_set_opener_for_test(pl_help_opener_fn opener)
{
	g_opener_for_test = opener;
}

void pl_help_button_set_rebuild_observer_for_test(void (*observer)(void))
{
	g_rebuild_observer_for_test = observer;
}
#endif

bool pl_help_button_init(struct pl_help_button *b, obs_source_t *source)
{
	b->source = source;
	b->failed_url = NULL;
	b->mutex_ready = pthread_mutex_init(&b->mutex, NULL) == 0;
	return b->mutex_ready;
}

void pl_help_button_free(struct pl_help_button *b)
{
	if (b->mutex_ready)
		pthread_mutex_destroy(&b->mutex); /* only a mutex that was made */
	b->mutex_ready = false;
	bfree(b->failed_url);
	b->failed_url = NULL;
}

/* url (copied) or NULL; the old value is freed */
static void set_failed_url(struct pl_help_button *b, const char *url)
{
	if (!b)
		return;
	pthread_mutex_lock(&b->mutex);
	bfree(b->failed_url);
	b->failed_url = url ? bstrdup(url) : NULL;
	pthread_mutex_unlock(&b->mutex);
}

/* The waiting address, taken (the caller frees it), or NULL */
static char *take_failed_url(struct pl_help_button *b)
{
	if (!b)
		return NULL;
	pthread_mutex_lock(&b->mutex);
	char *url = b->failed_url;
	b->failed_url = NULL;
	pthread_mutex_unlock(&b->mutex);
	return url;
}

/* The HelpNoBrowser row: the sentence with url while url is set, hidden while it is NULL */
static void show_row(obs_property_t *row, const char *url)
{
	if (!row)
		return;
	struct dstr text = {0};
	dstr_copy(&text, obs_module_text("HelpNoBrowser"));
	dstr_replace(&text, "%1", url ? url : "");
	obs_property_set_description(row, text.array);
	dstr_free(&text);
	obs_property_set_visible(row, url != NULL);
}

/* What a click hands to the thread that watches "open" or "xdg-open" (macOS, Linux) */
struct help_wait {
	obs_weak_source_t *source;     /* NULL for Properties without a source */
	struct pl_help_button *button; /* inside that source's data: used only while a strong reference is held */
	char url[512];
};

/* The opener has exited, or counts as having opened (a background thread). When it failed and the source is still
 * there, the address is kept and the source's Properties are built again with it. The strong reference taken here may
 * turn out to be the last one: releasing it is safe on any thread, as libobs defers the destroy to its destruction
 * thread. */
static void help_wait_done(void *ctx, bool ok)
{
	struct help_wait *w = ctx;
	if (!ok) {
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", w->url);
		obs_source_t *source = w->source ? obs_weak_source_get_source(w->source) : NULL;
		if (source) {
			set_failed_url(w->button, w->url);
#ifdef PL_HELP_TEST_HOOKS
			if (g_rebuild_observer_for_test)
				g_rebuild_observer_for_test();
#endif
			obs_source_update_properties(source);
			obs_source_release(source);
		}
	}
	obs_weak_source_release(w->source);
	bfree(w);
}

/* Help: opens Playlister's page of Fadester Help in OBS's language. true redraws the window with the row changed. */
static bool help_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct pl_help_button *b = data;
	struct help_wait *w = bzalloc(sizeof(*w));
	pl_help_page_url(obs_get_locale(), PL_HELP_PAGE, w->url, sizeof(w->url));
	w->source = b ? obs_source_get_weak_source(b->source) : NULL;
	w->button = b;
	obs_log(LOG_INFO, "Help: opening %s", w->url);

	obs_property_t *row = obs_properties_get(props, PL_HELP_NO_BROWSER_PROPERTY);
	bool was_shown = row && obs_property_visible(row);
	set_failed_url(b, NULL);

#ifdef PL_HELP_TEST_HOOKS
	pl_help_opener_fn open = g_opener_for_test ? g_opener_for_test : pl_help_open;
#else
	pl_help_opener_fn open = pl_help_open;
#endif
	switch (open(w->url, help_wait_done, w)) {
	case PL_HELP_OPEN_FAILED:
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", w->url);
		show_row(row, w->url); /* shown now: nothing waits to be shown later */
		obs_weak_source_release(w->source);
		bfree(w);
		return true;
	case PL_HELP_OPEN_DONE:
		obs_weak_source_release(w->source);
		bfree(w);
		break;
	case PL_HELP_OPEN_WAITING:
		break; /* w is help_wait_done's now */
	}
	show_row(row, NULL);
	return was_shown;
}

void pl_help_button_add(obs_properties_t *props, struct pl_help_button *b)
{
	/* a plain button: OBS's URL button asks "Open this link?" first */
	obs_property_t *p =
		obs_properties_add_button2(props, PL_HELP_PROPERTY, obs_module_text("Help"), help_clicked, b);
	obs_property_set_long_description(p, obs_module_text("Help.Tooltip"));
	p = obs_properties_add_text(props, PL_HELP_NO_BROWSER_PROPERTY, "", OBS_TEXT_INFO);
	obs_property_text_set_info_type(p, OBS_TEXT_INFO_WARNING);
	char *failed_url = take_failed_url(b);
	show_row(p, failed_url);
	bfree(failed_url);
}
