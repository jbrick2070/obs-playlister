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

/* Pure OBS-data parts of the once-a-day update check: settings file, schedule and GitHub reply parser (R-ID-4). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <util/dstr.h>

#include "core/version.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Playlister's own values; a copy for another plugin changes only these */
/* GitHub API endpoint that returns the newest published release */
#define PL_UPDATE_API_URL "https://api.github.com/repos/jbrick2070/obs-playlister/releases/latest"
/* Fixed web page opened when the user clicks Download (never taken from the reply) */
#define PL_UPDATE_PAGE_URL "https://github.com/jbrick2070/obs-playlister/releases/latest"
/* Product id sent in the User-Agent header ("<agent>/<version>") */
#define PL_UPDATE_AGENT_NAME "obs-playlister"
/* Product name shown in the update-available line */
#define PL_UPDATE_PRODUCT "Playlister"

/* Accept header requested by the GitHub REST API */
#define PL_UPDATE_ACCEPT "application/vnd.github+json"
/* File name inside obs_module_config_path() holding the update check's state */
#define PL_UPDATE_STORE_FILE "update-check.json"
/* Normal interval between checks (24 hours in seconds) */
#define PL_UPDATE_DAY_S 86400
/* Retry interval after a check that received no HTTP status at all (1 hour in seconds) */
#define PL_UPDATE_RETRY_S 3600
/* Maximum accepted GitHub JSON response size (256 KiB) */
#define PL_UPDATE_MAX_REPLY (256 * 1024)
/* Maximum JSON nesting depth allowed before parsing so a crafted reply cannot exhaust the stack */
#define PL_UPDATE_MAX_DEPTH 32

/* Persisted state of the update check (update-check.json) */
struct pl_update_store {
	bool enabled;
	int64_t last_check;                     /* Unix seconds, UTC; 0 for never */
	char latest_seen[PL_VERSION_TEXT_SIZE]; /* "x.y.z" or "" */
};

/* Loads the store from path (defaults to {true, 0, ""} when missing, unreadable or invalid). */
void pl_update_store_load(const char *path, struct pl_update_store *store);

/* Saves the store atomically to path, creating its parent folders first; false on failure. */
bool pl_update_store_save(const char *path, const struct pl_update_store *store);

/* True when 24 hours have passed since store->last_check, or the clock was set back (ignores enabled). */
bool pl_update_due(const struct pl_update_store *store, int64_t now_s);

/* Parses tag_name from a GitHub latest-release JSON reply into version ("x.y.z"); false on any fault. */
bool pl_update_parse_reply(const char *body, size_t size, char *version, size_t version_size);

/* Appends the localised rich-text newer-version line and Download link to out; link_colour may be NULL. */
void pl_update_line_html(struct dstr *out, const char *version, const char *link_colour);

#ifdef __cplusplus
}
#endif
