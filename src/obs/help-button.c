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

#include <stdio.h>
#include <string.h>

#include <util/bmem.h>
#include <util/platform.h>
#include <util/dstr.h>
#include <plugin-support.h>

/* Properties without a source: a failure the opener reports after the click stopped waiting for it, kept here (no
 * source to keep it in, no window to rebuild) until the next Properties without a source show it. "" when none. */
static pthread_mutex_t g_sourceless_mutex = PTHREAD_MUTEX_INITIALIZER;
static char g_sourceless_failed_url[512];
static uint64_t g_sourceless_failed_ns; /* when it was kept (os_gettime_ns): an old one is dropped */
static unsigned g_sourceless_wait_ms = PL_HELP_SOURCELESS_WAIT_MS;
static unsigned g_sourceless_max_age_ms = PL_HELP_SOURCELESS_MAX_AGE_MS;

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

void pl_help_button_set_sourceless_wait_ms_for_test(unsigned ms)
{
	g_sourceless_wait_ms = ms ? ms : PL_HELP_SOURCELESS_WAIT_MS;
}

void pl_help_button_set_sourceless_max_age_ms_for_test(unsigned ms)
{
	g_sourceless_max_age_ms = ms ? ms : PL_HELP_SOURCELESS_MAX_AGE_MS;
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

/* url (copied) or NULL; the old value is freed. b NULL: the address kept for Properties without a source. */
static void set_failed_url(struct pl_help_button *b, const char *url)
{
	if (!b) {
		pthread_mutex_lock(&g_sourceless_mutex);
		snprintf(g_sourceless_failed_url, sizeof(g_sourceless_failed_url), "%s", url ? url : "");
		g_sourceless_failed_ns = os_gettime_ns();
		pthread_mutex_unlock(&g_sourceless_mutex);
		return;
	}
	pthread_mutex_lock(&b->mutex);
	bfree(b->failed_url);
	b->failed_url = url ? bstrdup(url) : NULL;
	pthread_mutex_unlock(&b->mutex);
}

/* The waiting address, taken (the caller frees it), or NULL. b NULL: the one kept for Properties without a source. */
static char *take_failed_url(struct pl_help_button *b)
{
	char *url = NULL;
	if (!b) {
		pthread_mutex_lock(&g_sourceless_mutex);
		/* kept longer than that: it no longer belongs to the click the person remembers */
		if (g_sourceless_failed_url[0] &&
		    os_gettime_ns() - g_sourceless_failed_ns <= (uint64_t)g_sourceless_max_age_ms * 1000000U)
			url = bstrdup(g_sourceless_failed_url);
		g_sourceless_failed_url[0] = '\0';
		pthread_mutex_unlock(&g_sourceless_mutex);
		return url;
	}
	pthread_mutex_lock(&b->mutex);
	url = b->failed_url;
	b->failed_url = NULL;
	pthread_mutex_unlock(&b->mutex);
	return url;
}

static void cat_escaped(struct dstr *out, const char *text, size_t len)
{
	for (size_t i = 0; i < len && text[i]; ++i) {
		switch (text[i]) {
		case '&':
			dstr_cat(out, "&amp;");
			break;
		case '<':
			dstr_cat(out, "&lt;");
			break;
		case '>':
			dstr_cat(out, "&gt;");
			break;
		case '"':
			dstr_cat(out, "&quot;");
			break;
		default:
			dstr_cat_ch(out, text[i]);
		}
	}
}

/* The row's text: sentence with %1 replaced by url as a link; out starts empty */
static void no_browser_text(struct dstr *out, const char *sentence, const char *url)
{
	/* OBS shows an info text in a QLabel that opens links: the address is a link, so a right-click on it copies it
	 * ("Copy Link Location") even where no browser opens. The sentence is escaped, as the label reads it as rich
	 * text. */
	struct dstr link = {0};
	dstr_cat(&link, "<a href=\"");
	cat_escaped(&link, url, strlen(url));
	dstr_cat(&link, "\">");
	cat_escaped(&link, url, strlen(url));
	dstr_cat(&link, "</a>");
	const char *at = strstr(sentence, "%1");
	if (at) {
		cat_escaped(out, sentence, (size_t)(at - sentence));
		dstr_cat_dstr(out, &link);
		cat_escaped(out, at + 2, strlen(at + 2));
	} else {
		cat_escaped(out, sentence, strlen(sentence));
		dstr_cat(out, " ");
		dstr_cat_dstr(out, &link);
	}
	dstr_free(&link);
}

/* The HelpNoBrowser row: the sentence with url while url is set, hidden while it is NULL */
static void show_row(obs_property_t *row, const char *url)
{
	if (!row)
		return;
	struct dstr text = {0};
	if (url)
		no_browser_text(&text, obs_module_text("HelpNoBrowser"), url);
	obs_property_set_description(row, text.array ? text.array : "");
	dstr_free(&text);
	obs_property_set_visible(row, url != NULL);
}

/* What a click hands to the thread that watches "open" or "xdg-open" (macOS, Linux) */
struct help_wait {
	obs_weak_source_t *source;     /* NULL for Properties without a source */
	struct pl_help_button *button; /* inside that source's data: used only while a strong reference is held */
	char url[512];
	/* Properties without a source: the click waits on answered for a moment (no rebuild can be asked for later). The
	 * rest is under g_sourceless_mutex. NULL for a source's Properties. */
	os_event_t *answered;
	bool has_answer; /* the opener answered while the click waited */
	bool ok;         /* that answer */
	bool abandoned;  /* the click stopped waiting: help_wait_done frees w */
};

static void free_wait(struct help_wait *w)
{
	if (w->answered)
		os_event_destroy(w->answered);
	obs_weak_source_release(w->source);
	bfree(w);
}

/* The opener has exited, or counts as having opened (a background thread). When it failed and the source is still
 * there, the address is kept and the source's Properties are built again with it. The strong reference taken here may
 * turn out to be the last one: releasing it is safe on any thread, as libobs defers the destroy to its destruction
 * thread. Properties without a source: the waiting click gets the answer, or, once it stopped waiting, a failure is
 * kept for the next Properties without a source. */
static void help_wait_done(void *ctx, bool ok)
{
	struct help_wait *w = ctx;
	if (!ok)
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", w->url);
	if (w->answered) {
		pthread_mutex_lock(&g_sourceless_mutex);
		bool abandoned = w->abandoned;
		if (!abandoned) {
			w->has_answer = true;
			w->ok = ok;
			os_event_signal(w->answered); /* under the mutex: the click frees w only after taking it */
		} else if (!ok) {
			snprintf(g_sourceless_failed_url, sizeof(g_sourceless_failed_url), "%s", w->url);
			g_sourceless_failed_ns = os_gettime_ns();
		}
		pthread_mutex_unlock(&g_sourceless_mutex);
		if (abandoned)
			free_wait(w);
		return;
	}
	if (!ok) {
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
	free_wait(w);
}

/* Properties without a source: waits up to g_sourceless_wait_ms for the opener's answer. 1: it failed; 0: it opened;
 * -1: no answer yet (w is help_wait_done's from then on, and a later failure shows in the next such Properties). */
static int wait_here(struct help_wait *w)
{
	os_event_timedwait(w->answered, g_sourceless_wait_ms);
	pthread_mutex_lock(&g_sourceless_mutex);
	int answer = w->has_answer ? (w->ok ? 0 : 1) : -1;
	w->abandoned = answer < 0;
	pthread_mutex_unlock(&g_sourceless_mutex);
	return answer;
}

/* Help: opens Playlister's page of Fadester Help in OBS's language. true redraws the window with the row changed. */
static bool help_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct pl_help_button *b = data;
	struct help_wait *w = bzalloc(sizeof(*w));
	pl_help_page_url(obs_get_locale(), PL_HELP_PAGE, w->url, sizeof(w->url));
	w->button = b;
	if (b)
		w->source = obs_source_get_weak_source(b->source);
	else if (os_event_init(&w->answered, OS_EVENT_TYPE_MANUAL) != 0)
		w->answered = NULL; /* no event: a later failure is only logged */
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
		free_wait(w);
		return true;
	case PL_HELP_OPEN_DONE:
		free_wait(w);
		break;
	case PL_HELP_OPEN_WAITING:
		if (!w->answered)
			break; /* w is help_wait_done's now */
		switch (wait_here(w)) {
		case 1:
			show_row(row, w->url); /* failed while the click waited (logged by help_wait_done) */
			free_wait(w);
			return true;
		case 0:
			free_wait(w);
			break;
		default:
			break; /* w is help_wait_done's now */
		}
		break;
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
