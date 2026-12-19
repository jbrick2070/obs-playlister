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

#include "obs/updater.h"

#include <stdio.h>
#include <string.h>

#include <util/base.h>
#include <util/bmem.h>
#include <util/task.h>
#include <util/threading.h>
#include <plugin-support.h>

#include "core/version.h"
#include "obs/update-check.h"
#include "providers/os.h"

static pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t save_lock = PTHREAD_MUTEX_INITIALIZER;

static bool g_open;
static struct pl_update_store g_store;
static char *g_path;
static char g_own[PL_VERSION_TEXT_SIZE];
static char g_agent[64];
static bool g_checking;
static int64_t g_check_start;
static os_task_queue_t *g_queue;
static struct pl_stop *g_stop;
static struct pl_update_fetch_api g_fetch_api = {
	pl_fetch_open,
	pl_fetch_get_info,
	pl_fetch_read,
	pl_fetch_close,
};
static int64_t (*g_clock)(void);
#ifdef PL_UPDATER_TEST_HOOKS
static void (*g_before_fetch)(void);
#endif

static int64_t now_seconds_locked(void)
{
	return g_clock ? g_clock() : pl_utc_now_ms() / 1000;
}

static void save_store(void)
{
	pthread_mutex_lock(&save_lock);
	pthread_mutex_lock(&state_lock);
	if (!g_path) {
		pthread_mutex_unlock(&state_lock);
		pthread_mutex_unlock(&save_lock);
		return;
	}
	struct pl_update_store copy = g_store;
	char *path_copy = bstrdup(g_path);
	pthread_mutex_unlock(&state_lock);

	bool ok = pl_update_store_save(path_copy, &copy);
	if (!ok)
		obs_log(LOG_WARNING, "update check: could not write %s", path_copy);
	bfree(path_copy);
	pthread_mutex_unlock(&save_lock);
}

static void check_task(void *unused)
{
	UNUSED_PARAMETER(unused);

	pthread_mutex_lock(&state_lock);
	struct pl_stop *stop = g_stop;
	if (!g_open || !g_store.enabled || !stop || pl_stop_is_set(stop)) {
		g_checking = false;
		pthread_mutex_unlock(&state_lock);
		return;
	}
	int64_t started = g_check_start;
	int64_t previous = g_store.last_check;
	g_store.last_check = started;
	char agent[sizeof(g_agent)];
	memcpy(agent, g_agent, sizeof(agent));
	struct pl_update_fetch_api api = g_fetch_api;
#ifdef PL_UPDATER_TEST_HOOKS
	void (*before_fetch)(void) = g_before_fetch;
#endif
	pthread_mutex_unlock(&state_lock);

	save_store();
#ifdef PL_UPDATER_TEST_HOOKS
	if (before_fetch)
		before_fetch();
#endif

	struct pl_fetch_options options;
	pl_fetch_default_options(&options);
	options.user_agent = agent;
	options.stop = stop;
	options.deadline_ms = 15000;
	options.connect_ms = 10000;
	options.receive_ms = 15000;
	options.max_redirects = 0;
	options.accept = PL_UPDATE_ACCEPT;
	options.no_cookies = true;

	/* A user may have switched checks off during the save. Keep the previous schedule if we skip the request. */
	pthread_mutex_lock(&state_lock);
	if (!g_open || !g_store.enabled || pl_stop_is_set(stop)) {
		g_store.last_check = previous;
		g_checking = false;
		pthread_mutex_unlock(&state_lock);
		save_store();
		return;
	}
	pthread_mutex_unlock(&state_lock);

	obs_log(LOG_INFO, "update check: asking GitHub for the newest version");
	enum pl_fetch_result result = PL_FETCH_NETWORK_ERROR;
	struct pl_fetch *fetch = api.open(PL_UPDATE_API_URL, &options, &result);
	uint32_t status = 0;
	if (fetch) {
		const struct pl_fetch_info *info = api.get_info(fetch);
		if (info)
			status = info->status;
	}

	char *body = NULL;
	size_t body_size = 0;
	if (result == PL_FETCH_OK) {
		if (fetch)
			result = api.read(fetch, PL_UPDATE_MAX_REPLY, false, &body, &body_size);
		else
			result = PL_FETCH_NETWORK_ERROR;
	}
	if (fetch)
		api.close(fetch);

	if (result == PL_FETCH_CANCELLED) {
		pthread_mutex_lock(&state_lock);
		if (status == 0)
			g_store.last_check = started - PL_UPDATE_DAY_S + PL_UPDATE_RETRY_S;
		g_checking = false;
		pthread_mutex_unlock(&state_lock);
	} else if (result != PL_FETCH_OK) {
		if (status == 0) {
			pthread_mutex_lock(&state_lock);
			g_store.last_check = started - PL_UPDATE_DAY_S + PL_UPDATE_RETRY_S;
			g_checking = false;
			pthread_mutex_unlock(&state_lock);
			obs_log(LOG_WARNING, "update check: no answer; trying again in an hour");
		} else {
			pthread_mutex_lock(&state_lock);
			g_checking = false;
			pthread_mutex_unlock(&state_lock);
			obs_log(LOG_WARNING, "update check: failed (result %d, HTTP status %u)", (int)result,
				(unsigned)status);
		}
	} else {
		char parsed[PL_VERSION_TEXT_SIZE];
		if (!pl_update_parse_reply(body, body_size, parsed, sizeof(parsed))) {
			pthread_mutex_lock(&state_lock);
			g_checking = false;
			pthread_mutex_unlock(&state_lock);
			obs_log(LOG_WARNING, "update check: the reply had no usable version");
		} else {
			obs_log(LOG_INFO, "update check: the newest version is %s", parsed);
			pthread_mutex_lock(&state_lock);
			if (g_store.enabled && !pl_stop_is_set(stop))
				memcpy(g_store.latest_seen, parsed, sizeof(g_store.latest_seen));
			g_checking = false;
			pthread_mutex_unlock(&state_lock);
		}
	}

	bfree(body);
	save_store();
}

bool pl_updater_open(const char *store_path, const char *own_version)
{
	pthread_mutex_lock(&state_lock);
	if (g_open) {
		pthread_mutex_unlock(&state_lock);
		return true;
	}
	pthread_mutex_unlock(&state_lock);

	uint32_t parts[3];
	if (!store_path || store_path[0] == '\0' || !own_version || own_version[0] == '\0' ||
	    strlen(own_version) >= PL_VERSION_TEXT_SIZE || !pl_version_parse(own_version, parts)) {
		obs_log(LOG_WARNING, "update check: could not start");
		return false;
	}

	struct pl_update_store loaded;
	pl_update_store_load(store_path, &loaded);

	char own_norm[PL_VERSION_TEXT_SIZE];
	pl_version_format(parts, own_norm, sizeof(own_norm));
	char agent[sizeof(g_agent)];
	snprintf(agent, sizeof(agent), "%s/%s", PL_UPDATE_AGENT_NAME, own_norm);

	char *path_copy = bstrdup(store_path);
	struct pl_stop *stop = pl_stop_create();
	if (!stop) {
		bfree(path_copy);
		obs_log(LOG_WARNING, "update check: could not start");
		return false;
	}

	pthread_mutex_lock(&state_lock);
	if (g_open) {
		pthread_mutex_unlock(&state_lock);
		pl_stop_destroy(stop);
		bfree(path_copy);
		return true;
	}
	g_store = loaded;
	g_path = path_copy;
	memcpy(g_own, own_norm, sizeof(g_own));
	memcpy(g_agent, agent, sizeof(g_agent));
	g_checking = false;
	g_check_start = 0;
	g_queue = NULL;
	g_stop = stop;
	g_open = true;
	pthread_mutex_unlock(&state_lock);
	return true;
}

bool pl_updater_is_open(void)
{
	pthread_mutex_lock(&state_lock);
	bool open = g_open;
	pthread_mutex_unlock(&state_lock);
	return open;
}

void pl_updater_moment(void)
{
	pthread_mutex_lock(&state_lock);
	int64_t now = now_seconds_locked();
	if (!g_open || !g_store.enabled || g_checking || !pl_update_due(&g_store, now)) {
		pthread_mutex_unlock(&state_lock);
		return;
	}
	if (!g_queue) {
		g_queue = os_task_queue_create();
		if (!g_queue) {
			pthread_mutex_unlock(&state_lock);
			obs_log(LOG_WARNING, "update check: could not start its thread");
			return;
		}
	}
	g_checking = true;
	g_check_start = now;
	if (!os_task_queue_queue_task(g_queue, check_task, NULL)) {
		g_checking = false;
		pthread_mutex_unlock(&state_lock);
		obs_log(LOG_WARNING, "update check: could not queue the check");
		return;
	}
	pthread_mutex_unlock(&state_lock);
}

bool pl_updater_enabled(void)
{
	pthread_mutex_lock(&state_lock);
	bool enabled = g_open && g_store.enabled;
	pthread_mutex_unlock(&state_lock);
	return enabled;
}

void pl_updater_set_enabled(bool on)
{
	bool changed = false;
	pthread_mutex_lock(&state_lock);
	if (g_open && g_store.enabled != on) {
		g_store.enabled = on;
		changed = true;
	}
	pthread_mutex_unlock(&state_lock);
	if (changed)
		save_store();
}

bool pl_updater_newer(char *version, size_t size)
{
	if (!version || size < PL_VERSION_TEXT_SIZE)
		return false;
	version[0] = '\0';

	pthread_mutex_lock(&state_lock);
	bool newer = g_open && g_store.enabled && pl_version_is_newer(g_store.latest_seen, g_own);
	if (newer)
		memcpy(version, g_store.latest_seen, sizeof(g_store.latest_seen));
	pthread_mutex_unlock(&state_lock);
	return newer;
}

void pl_updater_close(void)
{
	pthread_mutex_lock(&state_lock);
	if (!g_open) {
		pthread_mutex_unlock(&state_lock);
		return;
	}
	g_open = false;
	os_task_queue_t *queue = g_queue;
	g_queue = NULL;
	struct pl_stop *stop = g_stop;
	pthread_mutex_unlock(&state_lock);

	if (stop)
		pl_stop_set(stop);
	os_task_queue_destroy(queue);

	pthread_mutex_lock(&save_lock);
	pthread_mutex_lock(&state_lock);
	bfree(g_path);
	g_path = NULL;
	g_stop = NULL;
	memset(&g_store, 0, sizeof(g_store));
	memset(g_own, 0, sizeof(g_own));
	memset(g_agent, 0, sizeof(g_agent));
	g_checking = false;
	g_check_start = 0;
	pthread_mutex_unlock(&state_lock);
	pthread_mutex_unlock(&save_lock);

	pl_stop_destroy(stop);
}

#ifdef PL_UPDATER_TEST_HOOKS
static const struct pl_update_fetch_api platform_api = {
	pl_fetch_open,
	pl_fetch_get_info,
	pl_fetch_read,
	pl_fetch_close,
};

void pl_updater_use_fetch_api(const struct pl_update_fetch_api *api)
{
	pthread_mutex_lock(&state_lock);
	g_fetch_api = api ? *api : platform_api;
	pthread_mutex_unlock(&state_lock);
}

void pl_updater_set_clock_for_test(int64_t (*clock)(void))
{
	pthread_mutex_lock(&state_lock);
	g_clock = clock;
	pthread_mutex_unlock(&state_lock);
}

void pl_updater_set_before_fetch_for_test(void (*before_fetch)(void))
{
	pthread_mutex_lock(&state_lock);
	g_before_fetch = before_fetch;
	pthread_mutex_unlock(&state_lock);
}

void pl_updater_wait_for_test(void)
{
	pthread_mutex_lock(&state_lock);
	os_task_queue_t *queue = g_queue;
	pthread_mutex_unlock(&state_lock);
	if (queue)
		os_task_queue_wait(queue);
}
#endif
