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

/* Tests the daily update check on libobs's task queue through a stand-in fetcher: no request leaves the test. */

#undef NDEBUG
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <util/bmem.h>
#include <util/platform.h>
#include <util/threading.h>

#ifdef _WIN32
#include <windows.h>
#define SEP "\\"
#else
#include <unistd.h>
#define SEP "/"
#endif

#include "test-common.h"

#include "core/version.h"
#include "obs/update-check.h"
#include "obs/updater.h"
#include "providers/os.h"

struct pl_fetch {
	struct pl_fetch_info info;
	enum pl_fetch_result read_result;
	const char *body;
};

static pthread_mutex_t stub_lock = PTHREAD_MUTEX_INITIALIZER;
static long stub_opens;
static enum pl_fetch_result stub_open_result = PL_FETCH_OK;
static enum pl_fetch_result stub_read_result = PL_FETCH_OK;
static uint32_t stub_status = 200;
static const char *stub_body = "";
static bool stub_hang;
static bool stub_entered;
static bool stub_saw_stop;

static char last_url[256];
static char last_agent[128];
static char last_accept[128];
static bool last_no_cookies;
static uint32_t last_deadline_ms;
static uint32_t last_connect_ms;
static uint32_t last_receive_ms;
static uint32_t last_max_redirects;
static bool last_had_stop;

static int64_t g_test_now = 1800000000;

static int64_t test_clock(void)
{
	pthread_mutex_lock(&stub_lock);
	int64_t now = g_test_now;
	pthread_mutex_unlock(&stub_lock);
	return now;
}

static void set_clock(int64_t now)
{
	pthread_mutex_lock(&stub_lock);
	g_test_now = now;
	pthread_mutex_unlock(&stub_lock);
}

static void set_stub(enum pl_fetch_result open_res, enum pl_fetch_result read_res, uint32_t status, const char *body,
		     bool hang)
{
	pthread_mutex_lock(&stub_lock);
	stub_open_result = open_res;
	stub_read_result = read_res;
	stub_status = status;
	stub_body = body ? body : "";
	stub_hang = hang;
	stub_entered = false;
	stub_saw_stop = false;
	pthread_mutex_unlock(&stub_lock);
}

static long get_opens(void)
{
	pthread_mutex_lock(&stub_lock);
	long n = stub_opens;
	pthread_mutex_unlock(&stub_lock);
	return n;
}

static bool wait_entered(void)
{
	for (int i = 0; i < 500; i++) {
		pthread_mutex_lock(&stub_lock);
		bool entered = stub_entered;
		pthread_mutex_unlock(&stub_lock);
		if (entered)
			return true;
		os_sleep_ms(10);
	}
	return false;
}

static struct pl_fetch *stub_open(const char *url, const struct pl_fetch_options *options, enum pl_fetch_result *result)
{
	struct pl_fetch *fetch = bzalloc(sizeof(*fetch));
	pthread_mutex_lock(&stub_lock);
	stub_opens++;
	stub_entered = true;
	snprintf(last_url, sizeof(last_url), "%s", url ? url : "");
	snprintf(last_agent, sizeof(last_agent), "%s", options && options->user_agent ? options->user_agent : "");
	snprintf(last_accept, sizeof(last_accept), "%s", options && options->accept ? options->accept : "");
	last_no_cookies = options ? options->no_cookies : false;
	last_deadline_ms = options ? options->deadline_ms : 0;
	last_connect_ms = options ? options->connect_ms : 0;
	last_receive_ms = options ? options->receive_ms : 0;
	last_max_redirects = options ? options->max_redirects : 0;
	last_had_stop = options && options->stop != NULL;

	bool hang = stub_hang;
	enum pl_fetch_result open_res = stub_open_result;
	enum pl_fetch_result read_res = stub_read_result;
	uint32_t status = stub_status;
	const char *body = stub_body;
	pthread_mutex_unlock(&stub_lock);

	if (hang) {
		enum pl_wait_result w = pl_wait(options->stop, NULL, 30000);
		pthread_mutex_lock(&stub_lock);
		stub_saw_stop = (w == PL_WAIT_STOP);
		pthread_mutex_unlock(&stub_lock);
		fetch->info.status = 0;
		*result = PL_FETCH_CANCELLED;
		return fetch;
	}

	fetch->info.status = status;
	fetch->read_result = read_res;
	fetch->body = body;
	*result = open_res;
	return fetch;
}

static const struct pl_fetch_info *stub_get_info(const struct pl_fetch *fetch)
{
	return &fetch->info;
}

static enum pl_fetch_result stub_read(struct pl_fetch *fetch, size_t limit, bool prefix, char **body, size_t *size)
{
	if (fetch->read_result != PL_FETCH_OK)
		return fetch->read_result;
	const char *src = fetch->body ? fetch->body : "";
	size_t len = strlen(src);
	if (len > limit && !prefix)
		return PL_FETCH_TOO_LARGE;
	if (len > limit)
		len = limit;
	*body = bstrdup_n(src, len);
	*size = len;
	return PL_FETCH_OK;
}

static void stub_close(struct pl_fetch *fetch)
{
	bfree(fetch);
}

static const struct pl_update_fetch_api stub_api = {
	stub_open,
	stub_get_info,
	stub_read,
	stub_close,
};

static void make_folder(char *out, size_t size, const char *name)
{
#ifdef _WIN32
	char temp[MAX_PATH];
	DWORD n = GetTempPathA(sizeof(temp), temp);
	assert(n > 0 && n < sizeof(temp));
	snprintf(out, size, "%spl-%s-%lu", temp, name, (unsigned long)GetCurrentProcessId());
#else
	const char *temp = getenv("TMPDIR");
	if (!temp || !*temp)
		temp = "/tmp";
	snprintf(out, size, "%s/pl-%s-%lu", temp, name, (unsigned long)getpid());
#endif
	assert(os_mkdirs(out) != MKDIR_ERROR);
}

static void write_file(const char *path, const char *text)
{
	FILE *f = pl_test_fopen(path, "wb");
	assert(f != NULL);
	size_t len = strlen(text);
	assert(fwrite(text, 1, len, f) == len);
	assert(fclose(f) == 0);
}

static void remove_store_files(const char *path)
{
	char side[600];
	os_unlink(path);
	snprintf(side, sizeof(side), "%s.bak", path);
	os_unlink(side);
	snprintf(side, sizeof(side), "%s.tmp", path);
	os_unlink(side);
}

static void disable_before_fetch(void)
{
	pl_updater_set_enabled(false);
}

int main(void)
{
	pl_test_no_crash_dialogs();
	long allocs_before = bnum_allocs();

	char root[512];
	char subdir[540];
	char store_path[580];
	make_folder(root, sizeof(root), "updater");
	snprintf(subdir, sizeof(subdir), "%s%sconf", root, SEP);
	snprintf(store_path, sizeof(store_path), "%s%s%s", subdir, SEP, PL_UPDATE_STORE_FILE);
	remove_store_files(store_path);
	os_rmdir(subdir);

	pl_updater_use_fetch_api(&stub_api);
	pl_updater_set_clock_for_test(test_clock);

	char ver[PL_VERSION_TEXT_SIZE];

	/* 1. Off: disabled store does not open the fetcher */
	assert(os_mkdirs(subdir) != MKDIR_ERROR);
	write_file(store_path, "{\"enabled\": false}");
	assert(pl_updater_open(store_path, "1.9.0"));
	assert(pl_updater_is_open());
	assert(!pl_updater_enabled());
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == 0);
	strcpy(ver, "sentinel");
	assert(!pl_updater_newer(ver, sizeof(ver)));
	assert(ver[0] == '\0');
	pl_updater_close();

	/* 2. Fresh: missing file, asks GitHub with exact options, sees 1.10.0 */
	remove_store_files(store_path);
	os_rmdir(subdir);
	int64_t t = 1800000000;
	set_clock(t);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 200, "{\"tag_name\":\"1.10.0\"}", false);
	assert(pl_updater_open(store_path, "1.9.0"));
	assert(pl_updater_enabled());
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == 1);
	assert(strcmp(last_url, PL_UPDATE_API_URL) == 0);
	assert(strcmp(last_agent, "obs-playlister/1.9.0") == 0);
	assert(strcmp(last_accept, PL_UPDATE_ACCEPT) == 0);
	assert(last_no_cookies);
	assert(last_deadline_ms == 15000);
	assert(last_connect_ms == 10000);
	assert(last_receive_ms == 15000);
	assert(last_max_redirects == 0);
	assert(last_had_stop);
	assert(pl_updater_newer(ver, sizeof(ver)));
	assert(strcmp(ver, "1.10.0") == 0);

	/* 3. 24-hour rule and clock set back */
	set_clock(t + 3600);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == 1);

	t += PL_UPDATE_DAY_S;
	set_clock(t);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == 2);

	t -= 10;
	set_clock(t);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == 3);

	/* 4. Errors with HTTP status or unusable body keep latest_seen and full day */
	struct {
		enum pl_fetch_result open_res;
		enum pl_fetch_result read_res;
		uint32_t status;
		const char *body;
	} error_cases[] = {
		{PL_FETCH_HTTP_STATUS, PL_FETCH_OK, 403, ""},
		{PL_FETCH_HTTP_STATUS, PL_FETCH_OK, 429, ""},
		{PL_FETCH_TOO_MANY_REDIRECTS, PL_FETCH_OK, 301, ""},
		{PL_FETCH_OK, PL_FETCH_TOO_LARGE, 200, ""},
		{PL_FETCH_OK, PL_FETCH_OK, 200, "{"},
		{PL_FETCH_OK, PL_FETCH_OK, 200, "{\"tag_name\":\"1.10\"}"},
	};
	long expected_opens = 3;
	for (size_t i = 0; i < sizeof(error_cases) / sizeof(error_cases[0]); i++) {
		t += PL_UPDATE_DAY_S;
		set_clock(t);
		set_stub(error_cases[i].open_res, error_cases[i].read_res, error_cases[i].status, error_cases[i].body,
			 false);
		pl_updater_moment();
		pl_updater_wait_for_test();
		expected_opens++;
		assert(get_opens() == expected_opens);
		assert(pl_updater_newer(ver, sizeof(ver)));
		assert(strcmp(ver, "1.10.0") == 0);
	}

	/* 5. No answer (status 0): retry in an hour; an HTTP status restores the full day */
	t += PL_UPDATE_DAY_S;
	int64_t s = t;
	set_clock(s);
	set_stub(PL_FETCH_NETWORK_ERROR, PL_FETCH_OK, 0, "", false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);
	struct pl_update_store loaded;
	pl_update_store_load(store_path, &loaded);
	assert(loaded.last_check == s - PL_UPDATE_DAY_S + PL_UPDATE_RETRY_S);

	set_clock(s + 3599);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == expected_opens);

	set_clock(s + 3600);
	set_stub(PL_FETCH_HTTP_STATUS, PL_FETCH_OK, 403, "", false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);

	t = s + 3600 + 3600;
	set_clock(t);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == expected_opens);

	/* 6. Same and older versions clear newer */
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 200, "{\"tag_name\":\"1.9.0\"}", false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);
	assert(!pl_updater_newer(ver, sizeof(ver)));

	t += PL_UPDATE_DAY_S;
	set_clock(t);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 200, "{\"tag_name\":\"v1.8.5\"}", false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);
	assert(!pl_updater_newer(ver, sizeof(ver)));

	/* 7. Restart preserves last_check, latest_seen and test hooks */
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 200, "{\"tag_name\":\"1.10.0\"}", false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);
	pl_updater_close();

	pl_update_store_load(store_path, &loaded);
	assert(loaded.last_check == t);
	assert(strcmp(loaded.latest_seen, "1.10.0") == 0);

	t += 60;
	set_clock(t);
	assert(pl_updater_open(store_path, "1.9.0"));
	assert(pl_updater_newer(ver, sizeof(ver)));
	assert(strcmp(ver, "1.10.0") == 0);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == expected_opens);

	/* 8. Switch off saves immediately, hides newer, skips checks; switch back on restores newer and checks */
	pl_updater_set_enabled(false);
	assert(!pl_updater_newer(ver, sizeof(ver)));
	pl_update_store_load(store_path, &loaded);
	assert(!loaded.enabled);

	t += PL_UPDATE_DAY_S;
	set_clock(t);
	pl_updater_moment();
	pl_updater_wait_for_test();
	assert(get_opens() == expected_opens);

	pl_updater_close();
	assert(pl_updater_open(store_path, "1.9.0"));
	assert(!pl_updater_enabled());
	pl_updater_set_enabled(true);
	assert(pl_updater_newer(ver, sizeof(ver)));
	assert(strcmp(ver, "1.10.0") == 0);
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);

	/* Opting out after saving but before fetching must not send a request or spend the daily check. */
	int64_t previous = t;
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	pl_updater_set_before_fetch_for_test(disable_before_fetch);
	pl_updater_moment();
	pl_updater_wait_for_test();
	pl_updater_set_before_fetch_for_test(NULL);
	assert(get_opens() == expected_opens);
	assert(!pl_updater_enabled());
	pl_update_store_load(store_path, &loaded);
	assert(!loaded.enabled && loaded.last_check == previous);
	assert(strcmp(loaded.latest_seen, "1.10.0") == 0);

	pl_updater_set_enabled(true);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);

	/* 9. Deep JSON: 2000 '[' characters refused before parsing without crash */
	char deep[2001];
	memset(deep, '[', 2000);
	deep[2000] = '\0';
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 200, deep, false);
	pl_updater_moment();
	pl_updater_wait_for_test();
	expected_opens++;
	assert(get_opens() == expected_opens);
	assert(pl_updater_newer(ver, sizeof(ver)));
	assert(strcmp(ver, "1.10.0") == 0);

	/* 10. Stop during a hanging fetch ends within 1 s and sets retry in an hour */
	t += PL_UPDATE_DAY_S;
	int64_t h = t;
	set_clock(h);
	set_stub(PL_FETCH_OK, PL_FETCH_OK, 0, "", true);
	pl_updater_moment();
	assert(wait_entered());
	uint64_t close_start = os_gettime_ns();
	pl_updater_close();
	uint64_t close_ns = os_gettime_ns() - close_start;
	assert(close_ns < 1000000000ULL);
	expected_opens++;
	assert(get_opens() == expected_opens);
	pthread_mutex_lock(&stub_lock);
	bool saw_stop = stub_saw_stop;
	pthread_mutex_unlock(&stub_lock);
	assert(saw_stop);
	pl_update_store_load(store_path, &loaded);
	assert(loaded.last_check == h - PL_UPDATE_DAY_S + PL_UPDATE_RETRY_S);

	/* 11. After close: moment and newer do nothing, second close is safe */
	t += PL_UPDATE_DAY_S;
	set_clock(t);
	pl_updater_moment();
	assert(get_opens() == expected_opens);
	assert(!pl_updater_newer(ver, sizeof(ver)));
	pl_updater_close();

	/* 12. Lazy queue: disabled updater never creates a queue */
	remove_store_files(store_path);
	write_file(store_path, "{\"enabled\": false}");
	assert(pl_updater_open(store_path, "1.9.0"));
	pl_updater_moment();
	pl_updater_wait_for_test();
	pl_updater_moment();
	pl_updater_wait_for_test();
	pl_updater_close();
	assert(get_opens() == expected_opens);

	/* 13. Bad arguments while closed */
	assert(!pl_updater_open(NULL, "1.9.0"));
	assert(!pl_updater_is_open());
	assert(!pl_updater_open("", "1.9.0"));
	assert(!pl_updater_is_open());
	assert(!pl_updater_open(store_path, NULL));
	assert(!pl_updater_is_open());
	assert(!pl_updater_open(store_path, ""));
	assert(!pl_updater_is_open());
	assert(!pl_updater_open(store_path, "1.9"));
	assert(!pl_updater_is_open());
	assert(!pl_updater_open(store_path, "1.2.3456789012345678"));
	assert(!pl_updater_is_open());
	assert(!pl_updater_newer(NULL, 32));
	char tiny[4] = "abc";
	assert(!pl_updater_newer(tiny, sizeof(tiny)));
	assert(strcmp(tiny, "abc") == 0);

	/* 14. Clean up temp files/folders and verify no leaks */
	remove_store_files(store_path);
	os_rmdir(subdir);
	os_rmdir(root);
	assert(bnum_allocs() == allocs_before);

	return 0;
}
