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

#include <stdbool.h>

#include "filter.h"

/* R-LIST-1: a row's kind is detected, not chosen */
enum pl_row_kind {
	PL_ROW_FILE,     /* handed to the child: a local file, an http(s) URL with a media extension, any other URL */
	PL_ROW_FOLDER,   /* listed as a folder */
	PL_ROW_PLAYLIST, /* an .m3u, .m3u8 or .pls file or http(s) URL, read by the list provider */
	PL_ROW_REMOTE,   /* any other http(s) URL: its first response says what it is */
	/* a local path whose kind only the disk can tell (file or folder), not asked yet: pl_classify_row never gives
	 * this. The source uses it for a row it must not ask about on the graphics thread; a worker asks, and the row is
	 * classified again when the answer is there (provider.h). */
	PL_ROW_UNKNOWN,
};

/* Whether path is an existing directory: the only disk access classification makes */
typedef bool (*pl_is_directory_fn)(const char *path, void *context);

/* A row with a path, in R-LIST-1's order. A URL ("scheme://") is decided without the network: http(s) with an .m3u,
 * .m3u8 or .pls extension (query and fragment removed) is a playlist, with an extension in the filter a file, else a
 * remote row; any other scheme is a file row. Otherwise a folder kind saved for this row with an unchanged path
 * wins, so a watched folder that is absent when OBS starts is still a folder; an .m3u, .m3u8 or .pls name is a
 * playlist; a name whose extension is in the filter is a file; a UNC path is a folder, decided by its provider on its
 * worker; any other path is a folder when is_directory says so, else a file (upstream, so a moved or mistyped file
 * still reaches the missing-files dialog). Only that last rule touches the disk. */
enum pl_row_kind pl_classify_row(const char *path, bool saved_folder, const struct pl_filter *filter,
				 pl_is_directory_fn is_directory, void *context);

/* A network share path: \\server\share\... (either separator), or the \\?\UNC\ form */
bool pl_path_is_unc(const char *path);

/* R-DIR-9: still or media by the extension of the path; a URL's query and fragment do not count */
enum pl_entry_kind pl_location_kind(const char *location);

/* R-UP-93: sound without a picture, by the extension of the path: such an item brings no first frame to wait for. An
 * address without an extension (web radio) and a container that may hold either (mka, mp4) are not known to be. */
bool pl_location_audio_only(const char *location);
