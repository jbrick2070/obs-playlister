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

/* What the Playlist dock shows of one source (R-DOCK), as plain data: what plays and what comes next, and the lines of
 * the Play item list. Rows and items count from 1; item 0 is a file row. Every string is bmem. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the worst row status, in the order of enum pl_status_level */
enum pl_dock_level { PL_DOCK_OK, PL_DOCK_WARNING, PL_DOCK_ERROR };

/* a line's item is marked as failed to play (R-BEH-5) */
#define PL_DOCK_FAILED 1u
/* a line's item is still being written (R-DIR-4) */
#define PL_DOCK_PENDING 2u

/* What plays and what comes next, read under one hold of the list lock */
struct pl_dock_now {
	char *playing;            /* its name, "" when nothing is loaded */
	char *next;               /* "" when nothing follows or it is not decided */
	bool next_decided;        /* false only when nothing left of the pass may play now */
	size_t playing_row;       /* 0 when nothing is loaded */
	size_t playing_item;      /* 0 for a file row, and for an evicted item */
	bool playing_evicted;     /* the playing item is no longer in its row's list (R-DIR-8) */
	size_t next_row;          /* 0 when nothing follows */
	size_t next_item;         /* 0 for a file row */
	bool loop, shuffle;       /* the two options as the source has them */
	size_t waiting;           /* changes the providers hold while the list is frozen */
	bool has_status;          /* level and status were read */
	enum pl_dock_level level; /* the worst row status */
	char *status;             /* the Status block, "" when it has no line; NULL without has_status */
};

/* One line of the Play item list as the source has it */
struct pl_dock_raw_line {
	char *row_uuid;
	uint32_t occurrence; /* 0 for a file row */
	char *key;           /* NULL for a file row */
	char *title;         /* a playlist entry's own title, or NULL */
	char *location;
	size_t row, item;
	uint32_t flags; /* PL_DOCK_FAILED, PL_DOCK_PENDING */
};

struct pl_dock_list {
	struct pl_dock_raw_line *lines;
	size_t count;
};

/* One line as the dock shows it */
struct pl_dock_line {
	char *place;    /* "N" or "N-M" */
	char *label;    /* pl_location_label: no user name, password or query of an address */
	char *identity; /* pl_selection_format, what play_item takes */
	size_t row, item;
	uint32_t flags;
};

/* Frees the strings of now and empties it; NULL is ignored */
void pl_dock_now_free(struct pl_dock_now *now);
/* Frees every raw line and empties the list; NULL is ignored */
void pl_dock_list_free(struct pl_dock_list *list);
/* The shown lines of a raw list, in its order; *lines is NULL for an empty list. False only when raw is NULL. */
bool pl_dock_lines_build(const struct pl_dock_list *raw, struct pl_dock_line **lines, size_t *count);
/* Frees lines made by pl_dock_lines_build */
void pl_dock_lines_free(struct pl_dock_line *lines, size_t count);
/* The index of the line of row and item, or SIZE_MAX when there is none */
size_t pl_dock_line_find(const struct pl_dock_line *lines, size_t count, size_t row, size_t item);
/* A time as "m:ss" under an hour, "h:mm:ss" from an hour, rounded down to the second, "-" before a negative one */
void pl_dock_time_format(int64_t ms, char *out, size_t size);
/* How far a time is in its duration, 0 to 1000; 0 when the duration is 0 or less */
int pl_dock_progress(int64_t time_ms, int64_t duration_ms);

#ifdef __cplusplus
}
#endif
