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

/* Three-part version parsing, formatting and comparison for the update check (R-ID-4). Pure C. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* "65535.65535.65535" and its terminating NUL */
#define PL_VERSION_TEXT_SIZE 18

/* True only for exactly three non-negative integers joined by ".", optionally after one lower-case "v", each 1 to 5
 * ASCII digits, no leading zero unless "0", each at most 65535, nothing before or after. parts is written only on
 * true. */
bool pl_version_parse(const char *text, uint32_t parts[3]);

/* Formats parts as "x.y.z" into out. */
void pl_version_format(const uint32_t parts[3], char *out, size_t size);

/* True when both parse and candidate is strictly greater than own, part by part from the first. */
bool pl_version_is_newer(const char *candidate, const char *own);

#ifdef __cplusplus
}
#endif
