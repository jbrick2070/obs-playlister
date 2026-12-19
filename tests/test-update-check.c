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

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define SEP "\\"
#else
#include <unistd.h>
#define SEP "/"
#endif

#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>

#include "test-common.h"

#include "core/text.h"
#include "obs/update-check.h"

static void write_raw(const char *path, const char *text)
{
	FILE *f = pl_test_fopen(path, "wb");
	assert(f != NULL);
	size_t len = strlen(text);
	assert(fwrite(text, 1, len, f) == len);
	fclose(f);
}

static void test_reply(void)
{
	char version[PL_VERSION_TEXT_SIZE] = "keep";

	const char *r1 = "{\"tag_name\":\"1.10.0\",\"name\":\"x\"}";
	assert(pl_update_parse_reply(r1, strlen(r1), version, sizeof(version)));
	assert(strcmp(version, "1.10.0") == 0);

	const char *r2 = "{\"tag_name\":\"v2.0.0\"}";
	assert(pl_update_parse_reply(r2, strlen(r2), version, sizeof(version)));
	assert(strcmp(version, "2.0.0") == 0);

	const char *bad[] = {
		"{\"tag_name\":\"1.10.0-rc1\"}", "{\"tag_name\":\"1.10\"}", "{\"tag_name\":5}", "{}", "[]", "{", "",
	};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		snprintf(version, sizeof(version), "kept");
		assert(!pl_update_parse_reply(bad[i], strlen(bad[i]), version, sizeof(version)));
		assert(strcmp(version, "kept") == 0);
	}

	assert(!pl_update_parse_reply(NULL, 10, version, sizeof(version)));
	assert(!pl_update_parse_reply(r1, strlen(r1), NULL, sizeof(version)));
	assert(!pl_update_parse_reply(r1, strlen(r1), version, PL_VERSION_TEXT_SIZE - 1));
	assert(!pl_update_parse_reply(r1, PL_UPDATE_MAX_REPLY + 1, version, sizeof(version)));

	/* NUL byte embedded before size */
	const char with_nul[] = "{\"tag_name\":\"1.10.0\"}\0extra";
	assert(!pl_update_parse_reply(with_nul, sizeof(with_nul) - 1, version, sizeof(version)));

	/* closing bracket at depth 0 */
	const char *leading_close = "]{\"tag_name\":\"1.10.0\"}";
	assert(!pl_update_parse_reply(leading_close, strlen(leading_close), version, sizeof(version)));

	/* exact depth 32 passes (1 for root object + 31 nested arrays) */
	struct dstr deep = {0};
	dstr_copy(&deep, "{\"tag_name\":\"1.10.0\",\"a\":");
	for (int i = 0; i < 31; i++)
		dstr_cat(&deep, "[");
	for (int i = 0; i < 31; i++)
		dstr_cat(&deep, "]");
	dstr_cat(&deep, "}");
	assert(pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	assert(strcmp(version, "1.10.0") == 0);
	dstr_free(&deep);

	/* depth 33 fails */
	dstr_copy(&deep, "{\"tag_name\":\"1.10.0\",\"a\":");
	for (int i = 0; i < 32; i++)
		dstr_cat(&deep, "[");
	for (int i = 0; i < 32; i++)
		dstr_cat(&deep, "]");
	dstr_cat(&deep, "}");
	assert(!pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	dstr_free(&deep);

	/* 2000 unclosed '[': rejected without stack overflow */
	for (int i = 0; i < 2000; i++)
		dstr_cat(&deep, "[");
	assert(!pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	dstr_free(&deep);

	/* 100 '[' inside a JSON string do not count toward nesting depth */
	dstr_copy(&deep, "{\"tag_name\":\"1.10.0\",\"s\":\"");
	for (int i = 0; i < 100; i++)
		dstr_cat(&deep, "[");
	dstr_cat(&deep, "\"}");
	assert(pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	assert(strcmp(version, "1.10.0") == 0);
	dstr_free(&deep);

	/* escaped backslash at end of string ("\\") ends the string properly so nesting after it is counted */
	dstr_copy(&deep, "{\"s\":\"\\\\\",\"a\":");
	for (int i = 0; i < 32; i++)
		dstr_cat(&deep, "[");
	for (int i = 0; i < 32; i++)
		dstr_cat(&deep, "]");
	dstr_cat(&deep, ",\"tag_name\":\"1.10.0\"}");
	assert(!pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	dstr_free(&deep);

	dstr_copy(&deep, "{\"s\":\"\\\\\",\"a\":");
	for (int i = 0; i < 31; i++)
		dstr_cat(&deep, "[");
	for (int i = 0; i < 31; i++)
		dstr_cat(&deep, "]");
	dstr_cat(&deep, ",\"tag_name\":\"1.10.0\"}");
	assert(pl_update_parse_reply(deep.array, deep.len, version, sizeof(version)));
	assert(strcmp(version, "1.10.0") == 0);
	dstr_free(&deep);
}

static void test_store(void)
{
	char root[512];
#ifdef _WIN32
	char temp[MAX_PATH];
	GetTempPathA(sizeof(temp), temp);
	snprintf(root, sizeof(root), "%splaylister-update-check-%lu", temp, (unsigned long)GetCurrentProcessId());
#else
	const char *temp = getenv("TMPDIR");
	if (!temp || !*temp)
		temp = "/tmp";
	size_t len = strlen(temp);
	while (len > 1 && temp[len - 1] == '/')
		len--;
	snprintf(root, sizeof(root), "%.*s/playlister-update-check-%ld", (int)len, temp, (long)getpid());
#endif
	char sub[600];
	char file[640];
	char bak[660];
	char tmp[660];
	snprintf(sub, sizeof(sub), "%s" SEP "nested", root);
	snprintf(file, sizeof(file), "%s" SEP "%s", sub, PL_UPDATE_STORE_FILE);
	snprintf(bak, sizeof(bak), "%s.bak", file);
	snprintf(tmp, sizeof(tmp), "%s.tmp", file);

	/* cleanup any leftover from a previous aborted run */
	os_unlink(file);
	os_unlink(bak);
	os_unlink(tmp);
	os_rmdir(sub);
	os_rmdir(root);

	struct pl_update_store store = {false, 42, "9.9.9"};
	pl_update_store_load(file, &store);
	assert(store.enabled && store.last_check == 0 && store.latest_seen[0] == '\0');

	/* NULL / empty paths */
	store.enabled = false;
	store.last_check = 123;
	snprintf(store.latest_seen, sizeof(store.latest_seen), "1.2.3");
	pl_update_store_load(NULL, &store);
	assert(store.enabled && store.last_check == 0 && store.latest_seen[0] == '\0');
	store.enabled = false;
	pl_update_store_load("", &store);
	assert(store.enabled && store.last_check == 0 && store.latest_seen[0] == '\0');
	assert(!pl_update_store_save(file, NULL));
	assert(!pl_update_store_save(NULL, &store));
	assert(!pl_update_store_save("", &store));
	assert(!os_file_exists(file));

	/* round-trip creates missing parent folders */
	store.enabled = false;
	store.last_check = 1800000000;
	snprintf(store.latest_seen, sizeof(store.latest_seen), "1.10.0");
	assert(pl_update_store_save(file, &store));

	struct pl_update_store loaded = {true, 0, ""};
	pl_update_store_load(file, &loaded);
	assert(!loaded.enabled && loaded.last_check == 1800000000 && strcmp(loaded.latest_seen, "1.10.0") == 0);

	/* remove .bak before writing hand-crafted fixtures so safe-load reads our fixture, not an older backup */
	os_unlink(bak);
	write_raw(file, "{\"enabled\": false}");
	pl_update_store_load(file, &loaded);
	assert(!loaded.enabled && loaded.last_check == 0 && loaded.latest_seen[0] == '\0');

	write_raw(file, "{\"latest_seen\": \"1.10\"}");
	pl_update_store_load(file, &loaded);
	assert(loaded.enabled && loaded.last_check == 0 && loaded.latest_seen[0] == '\0');

	write_raw(file, "not json");
	pl_update_store_load(file, &loaded);
	assert(loaded.enabled && loaded.last_check == 0 && loaded.latest_seen[0] == '\0');

	write_raw(file, "{\"last_check\": -9223372036854775807}");
	pl_update_store_load(file, &loaded);
	assert(loaded.enabled && loaded.last_check == 0 && loaded.latest_seen[0] == '\0');
	assert(pl_update_due(&loaded, 1800000000));

	os_unlink(file);
	os_unlink(bak);
	os_unlink(tmp);
	os_rmdir(sub);
	os_rmdir(root);
}

static void test_due(void)
{
	const int64_t now = 1800000000;
	struct pl_update_store store = {true, 0, ""};
	assert(pl_update_due(&store, now));
	store.last_check = now - 3600;
	assert(!pl_update_due(&store, now));
	store.last_check = now - 86399;
	assert(!pl_update_due(&store, now));
	store.last_check = now - 86400;
	assert(pl_update_due(&store, now));
	store.last_check = now + 10;
	assert(pl_update_due(&store, now));
}

static const char *html_test_lookup(const char *key)
{
	if (strcmp(key, "Update.Available") == 0)
		return "<b>%2</b> & %1";
	if (strcmp(key, "Update.Download") == 0)
		return "\"Get\"";
	return NULL;
}

static void test_line_html(void)
{
	struct dstr out = {0};
	pl_text_set_lookup(NULL);
	pl_update_line_html(&out, "1.10.0", NULL);
	assert(strcmp(out.array, "Playlister 1.10.0 is out. <a href=\"" PL_UPDATE_PAGE_URL "\">Download</a>") == 0);
	dstr_free(&out);

	pl_text_set_lookup(html_test_lookup);
	pl_update_line_html(&out, "1.10.0", NULL);
	assert(strcmp(out.array, "&lt;b&gt;1.10.0&lt;/b&gt; &amp; Playlister <a href=\"" PL_UPDATE_PAGE_URL
				 "\">&quot;Get&quot;</a>") == 0);
	dstr_free(&out);
	pl_text_set_lookup(NULL);

	pl_update_line_html(&out, "1.10.0", "#e9a84a");
	assert(strcmp(out.array, "Playlister 1.10.0 is out. <a href=\"" PL_UPDATE_PAGE_URL
				 "\" style=\"color: #e9a84a;\">Download</a>") == 0);
	dstr_free(&out);
}

int main(void)
{
	pl_test_no_crash_dialogs();
	long allocations = bnum_allocs();
	test_reply();
	test_store();
	test_due();
	test_line_html();
	assert(bnum_allocs() == allocations);
	printf("test-update-check: all passed\n");
	return 0;
}
