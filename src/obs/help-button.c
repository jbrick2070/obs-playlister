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

/* Properties without a source: what the opener answered (has_answer, ok of struct help_wait) */
static pthread_mutex_t g_answer_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_sourceless_wait_ms = PL_HELP_SOURCELESS_WAIT_MS;
static unsigned g_failed_show_ms = PL_HELP_FAILED_SHOW_MS;

#ifdef PL_HELP_TEST_HOOKS
static pl_help_opener_fn g_opener_for_test = NULL;
static void (*g_rebuild_observer_for_test)(void) = NULL;
static volatile long g_waits_live; /* struct help_wait made and not freed yet */
static bool g_fail_event_init_for_test;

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

void pl_help_button_set_failed_show_ms_for_test(unsigned ms)
{
	g_failed_show_ms = ms ? ms : PL_HELP_FAILED_SHOW_MS;
}

long pl_help_button_waits_live_for_test(void)
{
	return os_atomic_load_long(&g_waits_live);
}

void pl_help_button_fail_event_init_for_test(bool fail)
{
	g_fail_event_init_for_test = fail;
}
#endif

bool pl_help_button_init(struct pl_help_button *b, obs_source_t *source)
{
	b->source = source;
	b->failed_url = NULL;
	b->failed_at = 0;
	b->clicks = 0;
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

/* A click: an earlier click's failure is dropped, and the click's number is returned (0 for b NULL, Properties
 * without a source). */
static uint64_t start_click(struct pl_help_button *b)
{
	if (!b)
		return 0;
	pthread_mutex_lock(&b->mutex);
	bfree(b->failed_url);
	b->failed_url = NULL;
	uint64_t click = ++b->clicks;
	pthread_mutex_unlock(&b->mutex);
	return click;
}

/* A failure of click number click: url is kept (copied), with the time, only while that click is still the latest;
 * false when a newer click came since, so its state is left as it is. The address stays kept until a newer click or
 * PL_HELP_FAILED_SHOW_MS: every Properties built until then shows it, so a rebuild OBS queued for an earlier failure
 * can neither take nor hide it. */
static bool keep_failed_url(struct pl_help_button *b, uint64_t click, const char *url)
{
	pthread_mutex_lock(&b->mutex);
	bool latest = b->clicks == click;
	if (latest) {
		bfree(b->failed_url);
		b->failed_url = bstrdup(url);
		b->failed_at = os_gettime_ns();
	}
	pthread_mutex_unlock(&b->mutex);
	return latest;
}

/* A copy of the kept address (the caller frees it), or NULL: none kept, or kept PL_HELP_FAILED_SHOW_MS ago or more (no
 * window was open to show it then: it is dropped); always NULL for b NULL (Properties without a source). The address
 * stays kept: a later build within the limit shows it again. */
static char *copy_failed_url(struct pl_help_button *b)
{
	if (!b)
		return NULL;
	pthread_mutex_lock(&b->mutex);
	char *url = NULL;
	if (b->failed_url) {
		uint64_t now = os_gettime_ns();
		/* a clock that went back never makes it stale */
		if (now >= b->failed_at && now - b->failed_at >= (uint64_t)g_failed_show_ms * 1000000ULL) {
			bfree(b->failed_url);
			b->failed_url = NULL;
		} else {
			url = bstrdup(b->failed_url);
		}
	}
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

/* What the HelpNoBrowser row says */
enum row_state {
	ROW_HIDDEN,
	ROW_FAILED,  /* no browser opened: HelpNoBrowser, a warning */
	ROW_PENDING, /* no answer yet (Properties without a source): HelpIfNoBrowser, a plain info text */
};

/* The HelpNoBrowser row: the sentence for state, with url; hidden for ROW_HIDDEN */
static void show_row(obs_property_t *row, enum row_state state, const char *url)
{
	if (!row)
		return;
	struct dstr text = {0};
	if (state != ROW_HIDDEN) {
		/* each key written out in full, so check-locale-keys sees both */
		const char *sentence = state == ROW_FAILED ? obs_module_text("HelpNoBrowser")
							   : obs_module_text("HelpIfNoBrowser");
		no_browser_text(&text, sentence, url);
	}
	obs_property_set_description(row, text.array ? text.array : "");
	dstr_free(&text);
	obs_property_text_set_info_type(row, state == ROW_PENDING ? OBS_TEXT_INFO_NORMAL : OBS_TEXT_INFO_WARNING);
	obs_property_set_visible(row, state != ROW_HIDDEN);
}

/* What a click hands to the thread that watches "open" or "xdg-open" (macOS, Linux). It has two owners, each holding a
 * reference: the click, until it is done reading it, and help_wait_done. The last to let go frees it. The opener's
 * reference is taken before the opener starts, so a watcher that answers before the opener returns never frees what
 * the click still reads. */
struct help_wait {
	volatile long refs;
	obs_weak_source_t *source;     /* NULL for Properties without a source */
	struct pl_help_button *button; /* inside that source's data: used only while a strong reference is held */
	uint64_t click; /* the click's number (start_click): its failure is kept only while it is the latest */
	char url[512];
	/* Properties without a source: the click waits on answered for a moment (no rebuild can be asked for later). The
	 * rest is under g_answer_mutex. NULL for a source's Properties. */
	os_event_t *answered;
	bool has_answer; /* the opener answered */
	bool ok;         /* that answer */
};

static struct help_wait *new_wait(void)
{
	struct help_wait *w = bzalloc(sizeof(*w));
	w->refs = 1; /* the click's */
#ifdef PL_HELP_TEST_HOOKS
	os_atomic_inc_long(&g_waits_live);
#endif
	return w;
}

static void release_wait(struct help_wait *w)
{
	if (os_atomic_dec_long(&w->refs) > 0)
		return;
	if (w->answered)
		os_event_destroy(w->answered);
	obs_weak_source_release(w->source);
#ifdef PL_HELP_TEST_HOOKS
	memset(w, 0xA5, sizeof(*w)); /* a use after free reads garbage, not the old values */
	os_atomic_dec_long(&g_waits_live);
#endif
	bfree(w);
}

#ifdef PL_HELP_TEST_HOOKS
long pl_help_button_wait_refs_for_test(void *ctx)
{
	return os_atomic_load_long(&((struct help_wait *)ctx)->refs);
}
#endif

/* The opener has exited, or counts as having opened (a background thread). When it failed, the source is still there
 * and no newer click came since, the address is kept and the source's Properties are built again with it. The strong
 * reference taken here may turn out to be the last one: releasing it is safe on any thread, as libobs defers the
 * destroy to its destruction thread. Properties without a source: the answer goes to the click, which shows a failure
 * if it is still waiting; once it stopped waiting, its window already shows the address (HelpIfNoBrowser), and a
 * failure is only logged. */
static void help_wait_done(void *ctx, bool ok)
{
	struct help_wait *w = ctx;
	if (!ok)
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", w->url);
	if (w->answered) {
		pthread_mutex_lock(&g_answer_mutex);
		w->has_answer = true;
		w->ok = ok;
		pthread_mutex_unlock(&g_answer_mutex);
		os_event_signal(w->answered);
	} else if (!ok) {
		obs_source_t *source = w->source ? obs_weak_source_get_source(w->source) : NULL;
		if (source) {
			if (keep_failed_url(w->button, w->click, w->url)) {
#ifdef PL_HELP_TEST_HOOKS
				if (g_rebuild_observer_for_test)
					g_rebuild_observer_for_test();
#endif
				obs_source_update_properties(source);
			}
			obs_source_release(source);
		}
	}
	release_wait(w); /* the opener's reference */
}

/* Properties without a source: the event the click waits on (os_event_init's result) */
static int init_answered(struct help_wait *w)
{
#ifdef PL_HELP_TEST_HOOKS
	if (g_fail_event_init_for_test)
		return -1;
#endif
	return os_event_init(&w->answered, OS_EVENT_TYPE_MANUAL);
}

/* Properties without a source: waits up to g_sourceless_wait_ms for the opener's answer */
static enum row_state wait_here(struct help_wait *w)
{
	os_event_timedwait(w->answered, g_sourceless_wait_ms);
	pthread_mutex_lock(&g_answer_mutex);
	enum row_state state = !w->has_answer ? ROW_PENDING : w->ok ? ROW_HIDDEN : ROW_FAILED;
	pthread_mutex_unlock(&g_answer_mutex);
	return state;
}

/* Help: opens Playlister's page of Fadester Help in OBS's language. true redraws the window with the row changed. */
static bool help_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct pl_help_button *b = data;
	struct help_wait *w = new_wait();
	pl_help_page_url(obs_get_locale(), PL_HELP_PAGE, w->url, sizeof(w->url));
	w->button = b;
	if (b)
		w->source = obs_source_get_weak_source(b->source);
	else if (init_answered(w) != 0)
		w->answered = NULL; /* no event: no wait, the address shows at once (ROW_PENDING) */
	obs_log(LOG_INFO, "Help: opening %s", w->url);

	obs_property_t *row = obs_properties_get(props, PL_HELP_NO_BROWSER_PROPERTY);
	bool was_shown = row && obs_property_visible(row);
	w->click = start_click(b);

#ifdef PL_HELP_TEST_HOOKS
	pl_help_opener_fn open = g_opener_for_test ? g_opener_for_test : pl_help_open;
#else
	pl_help_opener_fn open = pl_help_open;
#endif
	os_atomic_inc_long(&w->refs); /* the opener's, for help_wait_done: taken before it can be called */
	enum pl_help_open_result result = open(w->url, help_wait_done, w);
	if (result != PL_HELP_OPEN_WAITING)
		release_wait(w); /* wait is never called: the opener's reference goes here */

	enum row_state state = ROW_HIDDEN;
	if (result == PL_HELP_OPEN_FAILED) {
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", w->url);
		state = ROW_FAILED; /* shown now */
		if (b)              /* and kept, so a rebuild queued for an earlier failure shows it too */
			keep_failed_url(b, w->click, w->url);
	} else if (result == PL_HELP_OPEN_WAITING && !b) {
		/* failed while the click waited (logged by help_wait_done), or no answer yet (or no event to wait on): either
		 * way the address shows in this window, as nothing can rebuild it later */
		state = w->answered ? wait_here(w) : ROW_PENDING;
	}
	show_row(row, state, w->url);
	release_wait(w); /* the click's */
	return state != ROW_HIDDEN || was_shown;
}

void pl_help_button_add(obs_properties_t *props, struct pl_help_button *b)
{
	/* a plain button: OBS's URL button asks "Open this link?" first */
	obs_property_t *p =
		obs_properties_add_button2(props, PL_HELP_PROPERTY, obs_module_text("Help"), help_clicked, b);
	obs_property_set_long_description(p, obs_module_text("Help.Tooltip"));
	p = obs_properties_add_text(props, PL_HELP_NO_BROWSER_PROPERTY, "", OBS_TEXT_INFO);
	obs_property_text_set_info_type(p, OBS_TEXT_INFO_WARNING);
	char *failed_url = copy_failed_url(b);
	show_row(p, failed_url ? ROW_FAILED : ROW_HIDDEN, failed_url);
	bfree(failed_url);
}
