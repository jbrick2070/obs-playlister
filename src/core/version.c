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

#include "version.h"

#include <stdio.h>

bool pl_version_parse(const char *text, uint32_t parts[3])
{
	if (!text || !*text)
		return false;

	const char *p = text;
	if (*p == 'v')
		p++;

	uint32_t parsed[3] = {0, 0, 0};
	for (int i = 0; i < 3; i++) {
		if (*p < '0' || *p > '9')
			return false;
		if (*p == '0' && p[1] >= '0' && p[1] <= '9')
			return false;
		uint32_t value = 0;
		int digits = 0;
		while (*p >= '0' && *p <= '9') {
			if (++digits > 5)
				return false;
			value = value * 10u + (uint32_t)(*p - '0');
			p++;
		}
		if (value > 65535u)
			return false;
		parsed[i] = value;
		if (i < 2) {
			if (*p != '.')
				return false;
			p++;
		}
	}
	if (*p != '\0')
		return false;

	if (parts) {
		parts[0] = parsed[0];
		parts[1] = parsed[1];
		parts[2] = parsed[2];
	}
	return true;
}

void pl_version_format(const uint32_t parts[3], char *out, size_t size)
{
	if (!out || size == 0)
		return;
	if (!parts) {
		out[0] = '\0';
		return;
	}
	snprintf(out, size, "%u.%u.%u", parts[0], parts[1], parts[2]);
}

bool pl_version_is_newer(const char *candidate, const char *own)
{
	uint32_t a[3];
	uint32_t b[3];
	if (!pl_version_parse(candidate, a) || !pl_version_parse(own, b))
		return false;
	for (int i = 0; i < 3; i++) {
		if (a[i] != b[i])
			return a[i] > b[i];
	}
	return false;
}
