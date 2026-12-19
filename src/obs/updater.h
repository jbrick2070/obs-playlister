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

/* Runs the daily GitHub update check on libobs's task queue without timers (R-ID-4). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "providers/fetch.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The fetch functions the updater calls: the platform's, or a test's stand-in */
struct pl_update_fetch_api {
	struct pl_fetch *(*open)(const char *url, const struct pl_fetch_options *options, enum pl_fetch_result *result);
	const struct pl_fetch_info *(*get_info)(const struct pl_fetch *fetch);
	enum pl_fetch_result (*read)(struct pl_fetch *fetch, size_t limit, bool prefix, char **body, size_t *size);
	void (*close)(struct pl_fetch *fetch);
};

/* Opens the updater, reads the store file and creates its stop signal; starts no thread yet */
bool pl_updater_open(const char *store_path, const char *own_version);

/* True while the updater is open */
bool pl_updater_is_open(void);

/* A moment that may queue a check when open, enabled, idle and due; safe from any thread and never waits */
void pl_updater_moment(void);

/* True when open and the update check switch is on */
bool pl_updater_enabled(void);

/* Turns the update check switch on or off and saves the store on the calling thread */
void pl_updater_set_enabled(bool on);

/* True with "x.y.z" in version when open, enabled and latest_seen is newer than the own version */
bool pl_updater_newer(char *version, size_t size);

/* Stops any running check, destroys and joins the task queue, and frees state; safe to call any number of times */
void pl_updater_close(void);

#ifdef PL_UPDATER_TEST_HOOKS
/* Replaces the fetch functions for tests; NULL restores the platform's and stays set across close/open */
void pl_updater_use_fetch_api(const struct pl_update_fetch_api *api);

/* Replaces the wall clock (Unix seconds) for tests; NULL restores pl_utc_now_ms() / 1000 */
void pl_updater_set_clock_for_test(int64_t (*clock)(void));

/* Runs after the schedule is saved, before the worker decides whether to start the request. */
void pl_updater_set_before_fetch_for_test(void (*before_fetch)(void));

/* Waits until every task currently queued has finished; returns at once when no queue exists */
void pl_updater_wait_for_test(void);
#endif

#ifdef __cplusplus
}
#endif
