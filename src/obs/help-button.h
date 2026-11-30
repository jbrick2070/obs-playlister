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
 * row: "No web browser opened. The help is at <address>".
 *
 * When the browser fails at once (Windows, or an opener that cannot start), the click shows the row itself. When "open"
 * or "xdg-open" fails after starting, the watcher thread finds the source again through a weak reference, keeps the
 * address here and calls obs_source_update_properties: OBS queues the rebuild to the Properties window's thread, and
 * the rebuilt window shows the row once (the address is taken when it is shown, so reopening Properties hides it). */

#include <obs-module.h>
#include <util/threading.h>

#include "help-open.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PL_HELP_PROPERTY "help"                       /* the Help button; no setting */
#define PL_HELP_NO_BROWSER_PROPERTY "help_no_browser" /* the address when no browser opened; an info text */

struct pl_help_button {
	obs_source_t *source; /* the source the rows belong to (not a reference: the button lives inside its data) */
	pthread_mutex_t mutex;
	bool mutex_ready; /* mutex was made (pl_help_button_free destroys only then) */
	char *failed_url; /* the address of a failed open not shown yet, or NULL; under mutex */
};

/* Before the source's data can be reached by any callback; false: the mutex could not be made. */
bool pl_help_button_init(struct pl_help_button *b, obs_source_t *source);
/* In the source's destroy (every callback that reaches b holds a strong reference, so none is running then). */
void pl_help_button_free(struct pl_help_button *b);

/* Adds the Help button and the HelpNoBrowser row to props, last: the row is shown when a failed open is waiting to be
 * shown, and that address is then taken. b may be NULL (Properties without a source). */
void pl_help_button_add(obs_properties_t *props, struct pl_help_button *b);

typedef enum pl_help_open_result (*pl_help_opener_fn)(const char *url, pl_help_wait_fn wait, void *ctx);

#ifdef PL_HELP_TEST_HOOKS /* defined for the test programs only (tests/CMakeLists.txt), never in the plugin */
/* The tests: the opener the button calls (pl_help_open when NULL). */
void pl_help_button_set_opener_for_test(pl_help_opener_fn opener);
/* The tests: called just before the button asks OBS to rebuild a source's Properties (a later failure, the source still
 * there), so a test can tell "not asked" even after the source and its signals are gone. NULL: none. */
void pl_help_button_set_rebuild_observer_for_test(void (*observer)(void));
#endif

#ifdef __cplusplus
}
#endif
