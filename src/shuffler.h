/*
Media Playlist Source
Copyright (C) 2023 Ian Rodriguez ianlemuelr@gmail.com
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

#include <obs-module.h>
#include <util/darray.h>
#include "playlist.h"

struct media_file_data;

struct shuffler {
	// we only need pointers
	DARRAY(struct media_file_data *) shuffled_files;
	bool loop;
	size_t head;
	size_t next;
	size_t history;
	/* what the next draw picks, once it was announced (shuffler_announce_next), or NULL; not drawn yet, so a jump to
	 * another item leaves it in the pass */
	struct media_file_data *announced;
};

/* Whether an item may be played now */
typedef bool (*shuffler_may_play_fn)(void *param, const struct media_file_data *item);

void shuffler_init(struct shuffler *s);
void shuffler_destroy(struct shuffler *s);
void shuffler_reshuffle(struct shuffler *s);
static inline void shuffler_determine_one_(struct shuffler *s, size_t avoid_last_n);
static inline void shuffler_determine_one(struct shuffler *s);
static void shuffler_auto_reshuffle(struct shuffler *s);
bool shuffler_has_prev(struct shuffler *s);
bool shuffler_has_next(struct shuffler *s);
struct media_file_data *shuffler_peek_prev(struct shuffler *s);
struct media_file_data *shuffler_peek_next(struct shuffler *s);
struct media_file_data *shuffler_prev(struct shuffler *s);
struct media_file_data *shuffler_next(struct shuffler *s);
/* R-UX-11: the item shuffler_next will return, without moving anything: the order, the history and what is left of the
 * pass stay as they are. The answer stays the same until that item is played, goes or may not be played any more. NULL
 * when nothing follows, or when nothing that is left of the pass may be played. */
struct media_file_data *shuffler_announce_next(struct shuffler *s, shuffler_may_play_fn may_play, void *param);
static void shuffler_select_index(struct shuffler *s, size_t index);
void shuffler_select(struct shuffler *s, const struct media_file_data *data);
void shuffler_clear(struct shuffler *s);

// Utility functions
void build_shuffled_files(struct darray *src, struct darray *dst);
size_t find_media_index(struct darray *array, struct media_file_data *data, size_t offset);
void shuffler_update_files(struct shuffler *s, struct darray *array);
void shuffler_set_loop(struct shuffler *s, bool loop);

#ifdef TEST_SHUFFLER
int test_shuffler();
#endif // TEST_SHUFFLER
