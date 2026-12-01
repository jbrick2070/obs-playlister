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

#pragma once

/* The Help rows at the bottom of the source's Properties (R-UX-24, design v2 A6): a plain Help button that opens
 * Playlister's page of Fadester Help in OBS's language (help-url.c, help-open.c), and under it, hidden, the HelpNoBrowser
 * row: "No web browser opened. The help is at <address>". The address is a link in that row (OBS's info label opens
 * links), so a right-click on it copies it.
 *
 * When the browser fails at once (Windows, or an opener that cannot start), the click shows the row itself. When "open"
 * or "xdg-open" fails after starting, the watcher thread finds the source again through a weak reference, keeps the
 * address here and calls obs_source_update_properties: OBS queues the rebuild to the Properties window's thread, and
 * the rebuilt window shows the row. Only the latest click's failure is kept (an earlier click's late failure is only
 * logged; a failure known at once is kept too), and every Properties built until a newer click or
 * PL_HELP_FAILED_SHOW_MS shows it, so a rebuild OBS queued for an earlier failure never hides a newer one. After that
 * the address is dropped: no Properties window was open to be rebuilt, so a later one does not show it.
 * Properties without a source have nothing to rebuild: their click waits up to PL_HELP_SOURCELESS_WAIT_MS for the
 * opener's answer and shows a failure in the same window; with no answer by then, the same row says "If no web browser
 * opens, the help is at <address>" (HelpIfNoBrowser, a plain info text), so a later failure needs no window of its own
 * (it is logged). */

#include <obs-module.h>
#include <util/threading.h>

#include "help-open.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PL_HELP_PROPERTY "help"                       /* the Help button; no setting */
#define PL_HELP_NO_BROWSER_PROPERTY "help_no_browser" /* the address when no browser opened; an info text */
/* Properties without a source: how long a click waits for the opener's answer (ms). The wait ends with the answer;
 * the whole of it is spent only on an opener that keeps running. "open" and a failing "xdg-open" answer within about
 * 100 to 400 ms (xdg-open may try gio, kde-open and $BROWSER in turn before it fails), so 500 ms catches them without
 * holding the window long. */
#define PL_HELP_SOURCELESS_WAIT_MS 500U
/* How long a kept failure may wait to be shown (ms). OBS rebuilds an open Properties window at once; a failure still
 * not shown after this found no window open, and a Properties opened later shows nothing for it. */
#define PL_HELP_FAILED_SHOW_MS 10000U

struct pl_help_button {
	obs_source_t *source; /* the source the rows belong to (not a reference: the button lives inside its data) */
	pthread_mutex_t mutex;
	bool mutex_ready;   /* mutex was made (pl_help_button_free destroys only then) */
	char *failed_url;   /* the address of the latest click's failed open, or NULL; under mutex */
	uint64_t failed_at; /* when failed_url was kept (os_gettime_ns); under mutex */
	uint64_t clicks;    /* Help clicks so far: only the latest click's failure is kept; under mutex */
};

/* Before the source's data can be reached by any callback; false: the mutex could not be made. */
bool pl_help_button_init(struct pl_help_button *b, obs_source_t *source);
/* In the source's destroy (every callback that reaches b holds a strong reference, so none is running then). */
void pl_help_button_free(struct pl_help_button *b);

/* Adds the Help button and the HelpNoBrowser row to props, last: the row is shown while the latest click's failed open
 * is kept (less than PL_HELP_FAILED_SHOW_MS ago). b may be NULL (Properties without a source). */
void pl_help_button_add(obs_properties_t *props, struct pl_help_button *b);

typedef enum pl_help_open_result (*pl_help_opener_fn)(const char *url, pl_help_wait_fn wait, void *ctx);

#ifdef PL_HELP_TEST_HOOKS /* defined for the test programs only (tests/CMakeLists.txt), never in the plugin */
/* The tests: the opener the button calls (pl_help_open when NULL). */
void pl_help_button_set_opener_for_test(pl_help_opener_fn opener);
/* The tests: called just before the button asks OBS to rebuild a source's Properties (a later failure, the source still
 * there), so a test can tell "not asked" even after the source and its signals are gone. NULL: none. */
void pl_help_button_set_rebuild_observer_for_test(void (*observer)(void));
/* The tests: how long a click in Properties without a source waits for the opener (0: PL_HELP_SOURCELESS_WAIT_MS). */
void pl_help_button_set_sourceless_wait_ms_for_test(unsigned ms);
/* The tests: how long a kept failure may wait to be shown (0: PL_HELP_FAILED_SHOW_MS). */
void pl_help_button_set_failed_show_ms_for_test(unsigned ms);
/* The tests: how many clicks' hand-overs to the opener's watcher are not freed yet (0 once every answer is in). */
long pl_help_button_waits_live_for_test(void);
/* The tests: the references held on the hand-over ctx (the click's and help_wait_done's). Only for a ctx known to be
 * alive (pl_help_button_waits_live_for_test says so first). */
long pl_help_button_wait_refs_for_test(void *ctx);
/* The tests: the event a click in Properties without a source waits on cannot be made (os_event_init fails). */
void pl_help_button_fail_event_init_for_test(bool fail);
#endif

#ifdef __cplusplus
}
#endif
