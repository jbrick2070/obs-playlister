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

/* What the Playlist dock shows (R-DOCK): its lines, made as the Play item list makes them, times and progress */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <util/bmem.h>

#include "test-common.h"

#include "core/dock-model.h"
#include "core/keys.h"
#include "core/url.h"

static void expect_string(const char *what, const char *found, const char *expected)
{
	if (!found || strcmp(found, expected) != 0) {
		fprintf(stderr, "%s: \"%s\", expected \"%s\"\n", what, found ? found : "(null)", expected);
		assert(false);
	}
}

static void set_line(struct pl_dock_raw_line *line, const char *uuid, uint32_t occurrence, const char *key,
		     const char *title, const char *location, size_t row, size_t item, uint32_t flags)
{
	line->row_uuid = bstrdup(uuid);
	line->occurrence = occurrence;
	line->key = key ? bstrdup(key) : NULL;
	line->title = title ? bstrdup(title) : NULL;
	line->location = bstrdup(location);
	line->row = row;
	line->item = item;
	line->flags = flags;
}

static void test_lines(void)
{
	struct pl_dock_list raw = {0};
	raw.count = 3;
	raw.lines = bzalloc(sizeof(*raw.lines) * raw.count);
	set_line(&raw.lines[0], "aaaa-1", 0, NULL, NULL, "D:/shows/clip.mp4", 1, 0, 0);
	set_line(&raw.lines[1], "bbbb-2", 1, "intro.mp4", "Intro", "D:/shows/loops/intro.mp4", 2, 3, PL_DOCK_FAILED);
	set_line(&raw.lines[2], "cccc-3", 1, "https://example.com/a/b.mp4", NULL,
		 "https://user:secret@example.com/a/b.mp4?k=v", 3, 1, PL_DOCK_PENDING);

	struct pl_dock_line *lines = NULL;
	size_t count = 0;
	assert(pl_dock_lines_build(&raw, &lines, &count));
	assert(count == 3);
	expect_string("place 1", lines[0].place, "1");
	expect_string("place 2", lines[1].place, "2-3");
	expect_string("place 3", lines[2].place, "3-1");
	for (size_t i = 0; i < count; i++) {
		char *label = pl_location_label(raw.lines[i].title, raw.lines[i].location);
		expect_string("label", lines[i].label, label);
		bfree(label);
		char *identity = pl_selection_format(raw.lines[i].row_uuid, raw.lines[i].occurrence, raw.lines[i].key);
		expect_string("identity", lines[i].identity, identity);
		bfree(identity);
		assert(lines[i].flags == raw.lines[i].flags);
		assert(lines[i].row == raw.lines[i].row && lines[i].item == raw.lines[i].item);
	}
	assert(strstr(lines[2].label, "secret") == NULL);
	assert(strstr(lines[1].label, "Intro") != NULL);
	assert(pl_dock_line_find(lines, count, 2, 3) == 1);
	assert(pl_dock_line_find(lines, count, 2, 4) == SIZE_MAX);
	assert(pl_dock_line_find(lines, count, 1, 0) == 0);
	pl_dock_lines_free(lines, count);
	pl_dock_list_free(&raw);
	assert(raw.lines == NULL && raw.count == 0);

	struct pl_dock_list empty = {0};
	lines = (struct pl_dock_line *)1;
	count = 7;
	assert(pl_dock_lines_build(&empty, &lines, &count));
	assert(lines == NULL && count == 0);
	assert(pl_dock_line_find(NULL, 0, 1, 0) == SIZE_MAX);
	assert(!pl_dock_lines_build(NULL, &lines, &count));
}

static void expect_time(int64_t ms, const char *expected)
{
	char text[32];
	pl_dock_time_format(ms, text, sizeof(text));
	if (strcmp(text, expected) != 0) {
		fprintf(stderr, "pl_dock_time_format(%lld): \"%s\", expected \"%s\"\n", (long long)ms, text, expected);
		assert(false);
	}
}

static void test_time(void)
{
	expect_time(0, "0:00");
	expect_time(999, "0:00");
	expect_time(61000, "1:01");
	expect_time(3599999, "59:59");
	expect_time(3600000, "1:00:00");
	expect_time(3725000, "1:02:05");
	expect_time(-5000, "-0:05");
	expect_time(-500, "0:00");
	expect_time(-1000, "-0:01");
	expect_time(INT64_MIN, "-2562047788015:12:55");
}

static void test_progress(void)
{
	assert(pl_dock_progress(30000, 120000) == 250);
	assert(pl_dock_progress(5, 0) == 0);
	assert(pl_dock_progress(5, -10) == 0);
	assert(pl_dock_progress(200, 100) == 1000);
	assert(pl_dock_progress(-5, 100) == 0);
	assert(pl_dock_progress(0, 100) == 0);
	assert(pl_dock_progress(99, 100) == 990);
}

static void test_now_free(void)
{
	struct pl_dock_now now = {0};
	now.playing = bstrdup("a");
	now.next = bstrdup("b");
	now.status = bstrdup("c");
	now.waiting = 3;
	pl_dock_now_free(&now);
	assert(!now.playing && !now.next && !now.status && now.waiting == 0);
	pl_dock_now_free(NULL);
	pl_dock_list_free(NULL);
}

int main(void)
{
	pl_test_no_crash_dialogs();
	test_lines();
	test_time();
	test_progress();
	test_now_free();
	printf("test-dock-model: all passed\n");
	return 0;
}
