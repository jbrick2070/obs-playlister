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

/* Where the Help button of Playlister's Properties leads (Fadester 1.6.0, help everywhere, design v2 A6): Playlister's
 * page of Fadester Help, the Fadester suite's help home, in the language OBS runs in. The language pick is a copy of
 * Midi Fadester's (src/core/help-url.c there, mfd_help_lang), and both are tested against the suite's shared vector
 * file, tests/vectors/help-lang.tsv. Pure C: no OBS call, so the tests run it without OBS. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PL_HELP_BASE "https://jbrick2070.github.io/streamdeck-fadester/help/"
#define PL_HELP_PAGE "playlister"

/* The help home's language folder for an OBS locale ("de-DE" -> "de", "pt-PT" -> "pt-BR", "zh-HK" -> "zh-TW"; "_" is
 * read as "-", any case): "en" for English, for NULL or "" and for a language the help is not written in. */
const char *pl_help_lang(const char *obs_locale);

/* A page of the help home for that locale: page is its file name without ".html" (PL_HELP_PAGE for Playlister). */
void pl_help_page_url(const char *obs_locale, const char *page, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif
