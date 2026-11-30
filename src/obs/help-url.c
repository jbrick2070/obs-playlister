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

#include "help-url.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* ASCII only: locale tags are ASCII, and tolower() follows the C library's locale (a Turkish one folds 'I' to a
 * dotless i, so "IT-IT" would not be Italian). */
static char ascii_lower(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

/* The end of the tag proper: a POSIX locale may go on with ".UTF-8" (a charset) or "@euro" (a modifier). */
static bool tag_end(char c)
{
	return c == '\0' || c == '.' || c == '@';
}

/* True when locale's language part is lang (lang in lower case). */
static bool same_language(const char *locale, const char *lang)
{
	size_t n = strlen(lang);
	for (size_t i = 0U; i < n; ++i) {
		if (ascii_lower(locale[i]) != lang[i]) {
			return false;
		}
	}
	return tag_end(locale[n]) || locale[n] == '-' || locale[n] == '_';
}

/* True when one of the "-" or "_" separated subtags after the language is tag (any case), up to a POSIX ".charset" or
 * "@modifier": "zh-Hant-TW" and "zh_TW.UTF-8" have "TW", "zh-CN" has neither, and no subtag such as "TWX" counts. */
static bool has_subtag(const char *rest, const char *tag)
{
	size_t n = strlen(tag);
	while (!tag_end(*rest)) {
		while (*rest == '-' || *rest == '_') {
			++rest;
		}
		size_t len = strcspn(rest, "-_.@");
		if (len == n) {
			bool same = true;
			for (size_t i = 0U; i < n; ++i) {
				if (ascii_lower(rest[i]) != ascii_lower(tag[i])) {
					same = false;
					break;
				}
			}
			if (same) {
				return true;
			}
		}
		rest += len;
	}
	return false;
}

const char *pl_help_lang(const char *obs_locale)
{
	if (!obs_locale || obs_locale[0] == '\0') {
		return "en";
	}
	if (same_language(obs_locale, "zh")) {
		/* The script decides first: Hans is Simplified and Hant is Traditional whatever the region; without one,
		 * Traditional for Taiwan, Hong Kong and Macao, Simplified otherwise. */
		const char *rest = obs_locale + 2;
		if (has_subtag(rest, "Hans")) {
			return "zh-CN";
		}
		if (has_subtag(rest, "Hant") || has_subtag(rest, "TW") || has_subtag(rest, "HK") ||
		    has_subtag(rest, "MO")) {
			return "zh-TW";
		}
		return "zh-CN";
	}
	if (same_language(obs_locale, "pt")) {
		return "pt-BR"; /* the one Portuguese the suite is written in */
	}
	static const char *const k_short[] = {"de", "es", "fr", "it", "ja", "ko", "nl", "ru", "tr"};
	for (size_t i = 0U; i < sizeof(k_short) / sizeof(k_short[0]); ++i) {
		if (same_language(obs_locale, k_short[i])) {
			return k_short[i];
		}
	}
	return "en";
}

void pl_help_page_url(const char *obs_locale, const char *page, char *out, size_t out_size)
{
	if (!out || out_size == 0U) {
		return;
	}
	snprintf(out, out_size, PL_HELP_BASE "%s/%s.html", pl_help_lang(obs_locale), page ? page : "index");
}
