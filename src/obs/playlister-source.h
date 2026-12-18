/*
obs-playlister (based on Media Playlist Source)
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
#include <util/threading.h>
#include <util/platform.h>
#include <util/darray.h>
#include <util/dstr.h>
#include <util/deque.h>
#include <plugin-support.h>
#include "playlist.h"
#include "player.h"
#include "shuffler.h"
#include "help-button.h"
#include "core/audio-queue.h"
#include "core/frame-hold.h"
#include "core/retry.h"
#include "core/standstill.h"
#include "core/startup.h"
#include "providers/provider.h"

/* A folder row's provider (PLAN section 3.2). It stays across updates while the row keeps its uuid and path; the
 * registry changes only under the list lock in update, and providers are created and destroyed outside it
 * (R-THR-3). */
struct row_provider {
	char *row_uuid;
	char *location;
	enum pl_row_kind kind; /* a row whose kind changes gets a new provider */
	bool include_subfolders;
	uint64_t instance_id;         /* the only instance whose snapshots the row accepts (R-THR-2) */
	struct pl_provider *provider; /* NULL until created, or when it could not be */
};

/* What a row's worker found its path to be (a PL_ROW_UNKNOWN row, provider.h), so the disk is never asked on the
 * graphics thread. A folder's answer is final and also saved with the source (row_kinds). "Not a folder" is also
 * what a drive that is not connected or a share that is offline answers, so it only stands until the next update:
 * every later update keeps the row a file row and asks again on a worker (struct kind_recheck), and the row becomes a
 * folder row when the answer changes. fresh: the answer came for the update now due, which does not ask again. */
struct kind_answer {
	char *row_uuid;
	char *path;
	bool directory;
	bool fresh;
};

/* A file row's kind being asked again: a provider of its own, as for a row of unknown kind, but not the row's (a
 * file row has none). Under the list lock; the provider is created and retired with no lock held. */
struct kind_recheck {
	uint64_t instance_id;
	char *row_uuid;
	char *path;
	struct pl_provider *provider; /* NULL until created */
	bool done;                    /* it has answered: retired by the next update */
};

/* R-BEH-5: an entry that failed to play, and why, for its status line (R-UX-4) */
struct failure_mark {
	char *key;             /* failure_key */
	bool ended;            /* it ended before it played; otherwise its startup window ran out */
	bool for_good;         /* left out until the list changes or Play is pressed */
	struct pl_retry retry; /* otherwise the entry is left out only while this waits (R-UP-92) */
};

/* R-KEY-2: where playback resumes once a folder row that was not listed yet settles */
struct resume_target {
	bool pending;
	bool from_start; /* the source's first update: a row that settles empty or missing is passed over */
	char *row_uuid;
	char *item_key; /* NULL: the row's first item */
	uint32_t item_occurrence;
	uint64_t wait_until_ns; /* the item is still being written: waited for until then (0: not waiting) */
	bool row_unavailable;   /* from the start, the row settled empty or its folder is missing */
};

/* clang-format off */

enum visibility_behavior {
	VISIBILITY_BEHAVIOR_STOP_RESTART,
	VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE,
	VISIBILITY_BEHAVIOR_ALWAYS_PLAY,
	VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT,
};

enum restart_behavior {
	RESTART_BEHAVIOR_CURRENT_FILE,
	RESTART_BEHAVIOR_FIRST_FILE,
};

/* clang-format on */

struct media_playlist_source {
	obs_source_t *source;
	obs_source_t *current_media_source;

	struct pl_player player;
	volatile bool next_from_hide; /* the next Next is the one a hide asked for (R-UP-88) */
	volatile bool save_dirty;     /* set after an index change; video_tick saves at most once a second */
	uint64_t last_save_ns;        /* video_tick only */
	/* R-UX-11: what plays, what comes next or the worst row status may have changed; video_tick tells the listeners
	 * when it did. now_next_told is what they were last told (video_tick only). */
	volatile bool now_next_dirty;
	char *now_next_told;
	volatile long list_revision; /* bumped when the lines of the Play item list change (the dock re-reads them) */

	struct shuffler shuffler;
	bool shuffle;
	bool loop;
	bool use_hw_decoding;
	bool close_when_inactive;
	pthread_mutex_t mutex;
	bool mutex_ready;           /* mutex was made: mps_destroy destroys it only then */
	struct pl_help_button help; /* the Help rows of Properties (R-UX-24) */
	DARRAY(struct media_file_data) files;
	struct media_file_data *current_media; // only for file/folder in the list
	struct media_file_data *actual_media;  // for both files and folder items
	size_t current_media_index;
	/* the playing folder item's identity within its row (R-KEY-1), to find it again after a rescan; NULL for a file
	 * row */
	char *current_item_key;
	uint32_t current_item_occurrence;
	// to know if current_folder_item_index will be used, check if current file is a folder
	size_t current_folder_item_index;
	long long speed;
	bool first_update;

	obs_hotkey_id play_pause_hotkey;
	obs_hotkey_id restart_hotkey;
	obs_hotkey_id stop_hotkey;
	obs_hotkey_id next_hotkey;
	obs_hotkey_id prev_hotkey;
	bool hotkeys_registered; /* destroy unregisters them, before anything is torn down */

	/* enum obs_media_state; read without the list lock (video_tick, the hotkey, get_state/duration/time): only through
	 * media_state() and set_media_state() */
	volatile long state;
	/* Under the list lock. stopped_by_request: the STOPPED state came from a stop that was asked for (Stop, a hide)
	 * or from a list change that took the item away while nothing played, not from having nothing to play; a list
	 * change then starts nothing (core/standstill.h). play_on_show: the item went away while the source was paused
	 * because it was hidden; showing it plays from the position. */
	bool stopped_by_request;
	bool play_on_show;
	bool parked_for_kind; /* mps_update only, under the list lock: see there */
	enum visibility_behavior visibility_behavior;
	enum restart_behavior restart_behavior;

	struct pl_audio_queue audio;  /* the child's audio, from its capture callback to video_tick (R-UP-60) */
	DARRAY(char *) missing_paths; /* owned copies given to missing-file callbacks, freed in destroy (R-UP-67) */

	/* folder rows (PLAN section 3.3), under the list lock */
	DARRAY(struct row_provider) providers;
	uint64_t last_instance_id;
	struct pl_container_options container_options; /* extension_filter points at container_filter */
	char *container_filter;
	struct resume_target resume;
	DARRAY(struct kind_answer) kind_answers;   /* under the list lock */
	DARRAY(struct kind_recheck) kind_rechecks; /* under the list lock */
	volatile bool release_held; /* a playback trigger: video_tick has the providers publish kept lists (R-DIR-11) */

	/* R-BEH-5 */
	struct pl_startup startup;          /* the startup of the load that applied last; video_tick only */
	DARRAY(struct failure_mark) failed; /* entries that failed to play, under the list lock */
	bool all_failed;                    /* nothing may play: auto-advance stopped until something changes */
	int64_t last_retry_check_ms;        /* video_tick only */

	/* R-DIR-9: the still being held, set by video_tick and read by the media callbacks */
	volatile bool hold_active;
	volatile long hold_elapsed_ms;
	volatile long hold_duration_ms;
	volatile long hold_epoch; /* the held load */
	int64_t hold_last_ms;     /* video_tick only */
	long still_duration_ms;   /* the still duration option */

	/* R-DIR-8: a playing item that a newest mode left out of its row plays to its end from this copy (its id holds
	 * the row's uuid); under the list lock */
	struct media_file_data playing_copy;
	bool playing_copy_active;

	/* R-BEH-7: the size the child last had, packed as width << 16 | height (both at most 16384), and the number of
	 * rows; read without the list lock, as libobs asks for the size with its own locks held (R-UP-72) */
	volatile long kept_size;
	volatile long row_count;

	/* R-BEH-8: the replaced item's last picture, drawn until the new item has its first frame; graphics thread only
	 * (video_render, and video_tick while hidden), which frees the texture when a hold ends (destroy frees one left
	 * over) */
	struct pl_frame_hold frame_hold;
	bool render_has_media; /* whether an item was loaded when video_render last got the list lock */
	gs_texrender_t *held_frame;
	enum gs_color_space held_space; /* the color space the held frame was drawn in */

	/* R-UP-20: the last Play Selected choice was no longer in the list; the status block says so until the next
	 * choice is played or Refresh is pressed (R-LIST-5); under the list lock */
	bool stale_choice;
};
