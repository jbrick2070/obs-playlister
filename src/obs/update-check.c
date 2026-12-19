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

#include "obs/update-check.h"

#include <string.h>

#include <obs-data.h>
#include <util/bmem.h>
#include <util/platform.h>

#include "core/text.h"

void pl_update_store_load(const char *path, struct pl_update_store *store)
{
	if (!store)
		return;
	store->enabled = true;
	store->last_check = 0;
	store->latest_seen[0] = '\0';
	if (!path || !*path)
		return;

	obs_data_t *data = obs_data_create_from_json_file_safe(path, "bak");
	if (!data)
		return;

	obs_data_set_default_bool(data, "enabled", true);
	store->enabled = obs_data_get_bool(data, "enabled");
	long long last = obs_data_get_int(data, "last_check");
	store->last_check = last < 0 ? 0 : (int64_t)last;
	const char *seen = obs_data_get_string(data, "latest_seen");
	uint32_t parts[3];
	if (pl_version_parse(seen, parts))
		pl_version_format(parts, store->latest_seen, sizeof(store->latest_seen));
	obs_data_release(data);
}

bool pl_update_store_save(const char *path, const struct pl_update_store *store)
{
	if (!store || !path || !*path)
		return false;

	char *dir = bstrdup(path);
	char *slash = strrchr(dir, '/');
	char *backslash = strrchr(dir, '\\');
	char *cut = slash && backslash ? (slash > backslash ? slash : backslash) : (slash ? slash : backslash);
	if (cut) {
		*cut = '\0';
		if (dir[0] != '\0')
			os_mkdirs(dir);
	}
	bfree(dir);

	obs_data_t *data = obs_data_create();
	obs_data_set_bool(data, "enabled", store->enabled);
	obs_data_set_int(data, "last_check", (long long)store->last_check);
	obs_data_set_string(data, "latest_seen", store->latest_seen);
	bool ok = obs_data_save_json_safe(data, path, "tmp", "bak");
	obs_data_release(data);
	return ok;
}

bool pl_update_due(const struct pl_update_store *store, int64_t now_s)
{
	if (!store)
		return false;
	if (now_s < store->last_check)
		return true;
	return (uint64_t)now_s - (uint64_t)store->last_check >= (uint64_t)PL_UPDATE_DAY_S;
}

static bool nesting_too_deep(const char *body, size_t size)
{
	size_t depth = 0;
	bool in_string = false;
	bool escaped = false;
	for (size_t i = 0; i < size; i++) {
		unsigned char c = (unsigned char)body[i];
		if (in_string) {
			if (escaped) {
				escaped = false;
			} else if (c == '\\') {
				escaped = true;
			} else if (c == '"') {
				in_string = false;
			}
			continue;
		}
		if (c == '"') {
			in_string = true;
		} else if (c == '[' || c == '{') {
			depth++;
			if (depth > PL_UPDATE_MAX_DEPTH)
				return true;
		} else if (c == ']' || c == '}') {
			if (depth == 0)
				return true;
			depth--;
		}
	}
	return false;
}

bool pl_update_parse_reply(const char *body, size_t size, char *version, size_t version_size)
{
	if (!version || version_size < PL_VERSION_TEXT_SIZE)
		return false;
	if (!body || size == 0 || size > PL_UPDATE_MAX_REPLY)
		return false;
	if (memchr(body, '\0', size) != NULL)
		return false;
	if (nesting_too_deep(body, size))
		return false;

	char *text = bstrdup_n(body, size);
	obs_data_t *data = obs_data_create_from_json(text);
	bfree(text);
	if (!data)
		return false;

	const char *tag = obs_data_get_string(data, "tag_name");
	uint32_t parts[3];
	bool ok = pl_version_parse(tag, parts);
	if (ok)
		pl_version_format(parts, version, version_size);
	obs_data_release(data);
	return ok;
}

static void cat_escaped(struct dstr *out, const char *text)
{
	if (!text)
		return;
	for (const char *p = text; *p; p++) {
		switch (*p) {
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
			dstr_cat_ch(out, *p);
			break;
		}
	}
}

void pl_update_line_html(struct dstr *out, const char *version, const char *link_colour)
{
	if (!out || !version)
		return;
	struct dstr sentence = {0};
	const char *values[] = {PL_UPDATE_PRODUCT, version};
	pl_text_cat(&sentence, pl_text("Update.Available", "%1 %2 is out."), values, 2);
	cat_escaped(out, sentence.array ? sentence.array : "");
	dstr_free(&sentence);

	dstr_cat(out, " <a href=\"" PL_UPDATE_PAGE_URL "\"");
	if (link_colour) {
		dstr_cat(out, " style=\"color: ");
		cat_escaped(out, link_colour);
		dstr_cat(out, ";\"");
	}
	dstr_cat(out, ">");
	cat_escaped(out, pl_text("Update.Download", "Download"));
	dstr_cat(out, "</a>");
}
