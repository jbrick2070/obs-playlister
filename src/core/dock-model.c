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

#include "dock-model.h"

#include <stdio.h>
#include <string.h>
#include <util/bmem.h>

#include "keys.h"
#include "url.h"

void pl_dock_now_free(struct pl_dock_now *now)
{
	if (!now)
		return;
	bfree(now->playing);
	bfree(now->next);
	bfree(now->status);
	memset(now, 0, sizeof(*now));
}

void pl_dock_list_free(struct pl_dock_list *list)
{
	if (!list)
		return;
	for (size_t i = 0; i < list->count; i++) {
		bfree(list->lines[i].row_uuid);
		bfree(list->lines[i].key);
		bfree(list->lines[i].title);
		bfree(list->lines[i].location);
	}
	bfree(list->lines);
	list->lines = NULL;
	list->count = 0;
}

bool pl_dock_lines_build(const struct pl_dock_list *raw, struct pl_dock_line **lines, size_t *count)
{
	*lines = NULL;
	*count = 0;
	if (!raw)
		return false;
	if (!raw->count)
		return true;
	struct pl_dock_line *built = bzalloc(sizeof(*built) * raw->count);
	for (size_t i = 0; i < raw->count; i++) {
		const struct pl_dock_raw_line *from = &raw->lines[i];
		struct pl_dock_line *line = &built[i];
		char place[48];
		if (from->item)
			snprintf(place, sizeof(place), "%zu-%zu", from->row, from->item);
		else
			snprintf(place, sizeof(place), "%zu", from->row);
		line->place = bstrdup(place);
		line->label = pl_location_label(from->title, from->location ? from->location : "");
		line->identity = pl_selection_format(from->row_uuid ? from->row_uuid : "", from->occurrence, from->key);
		line->row = from->row;
		line->item = from->item;
		line->flags = from->flags;
	}
	*lines = built;
	*count = raw->count;
	return true;
}

void pl_dock_lines_free(struct pl_dock_line *lines, size_t count)
{
	if (!lines)
		return;
	for (size_t i = 0; i < count; i++) {
		bfree(lines[i].place);
		bfree(lines[i].label);
		bfree(lines[i].identity);
	}
	bfree(lines);
}

size_t pl_dock_line_find(const struct pl_dock_line *lines, size_t count, size_t row, size_t item)
{
	for (size_t i = 0; lines && i < count; i++) {
		if (lines[i].row == row && lines[i].item == item)
			return i;
	}
	return SIZE_MAX;
}

void pl_dock_time_format(int64_t ms, char *out, size_t size)
{
	if (!out || !size)
		return;
	/* the magnitude, so a negative time rounds toward zero as a positive one does */
	uint64_t magnitude = ms < 0 ? (uint64_t)(-(ms + 1)) + 1 : (uint64_t)ms;
	uint64_t seconds = magnitude / 1000;
	const char *sign = ms < 0 && seconds > 0 ? "-" : "";
	uint64_t hours = seconds / 3600;
	uint64_t minutes = seconds / 60 % 60;
	uint64_t secs = seconds % 60;
	if (hours)
		snprintf(out, size, "%s%llu:%02llu:%02llu", sign, (unsigned long long)hours,
			 (unsigned long long)minutes, (unsigned long long)secs);
	else
		snprintf(out, size, "%s%llu:%02llu", sign, (unsigned long long)minutes, (unsigned long long)secs);
}

int pl_dock_progress(int64_t time_ms, int64_t duration_ms)
{
	if (duration_ms <= 0 || time_ms <= 0)
		return 0;
	if (time_ms >= duration_ms)
		return 1000;
	/* below the duration here; a double keeps the product of any duration */
	return (int)((double)time_ms * 1000.0 / (double)duration_ms);
}
