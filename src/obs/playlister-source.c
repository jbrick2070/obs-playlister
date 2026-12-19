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

#include "playlister-source.h"

#include <stdlib.h>
#include <time.h>

#include "core/filter.h"
#include "core/keys.h"
#include "core/merge.h"
#include "core/modes.h"
#include "core/row-kind.h"
#include "core/sort.h"
#include "core/source-size.h"
#include "core/url.h"
#include "dock-feed.h"
#include "providers/fold-key.h"
#include "update-check.h"
#include "updater.h"
#include "vendor.h"

/* the audio queue's planes go straight into struct obs_source_audio */
_Static_assert(PL_AUDIO_MAX_PLANES == MAX_AV_PLANES, "the audio queue must have as many planes as libobs");

static const char *media_filter =
	" (*.mp4 *.mpg *.m4v *.ts *.mov *.mxf *.flv *.mkv *.avi *.gif *.webm *.mp3 *.m4a *.ogg"
	" *.aac *.wav *.opus *.flac *.jpg *.jpeg *.png *.webp *.bmp);;";
static const char *video_filter = " (*.mp4 *.mpg *.m4v *.ts *.mov *.mxf *.flv *.mkv *.avi *.gif *.webm);;";
static const char *audio_filter = " (*.mp3 *.m4a *.mka *.aac *.ogg *.wav *.opus *.flac);;";
/* R-UP-10: the stills the extension filter knows (core/filter.c), held for the still duration (R-DIR-9) */
static const char *still_filter = " (*.jpg *.jpeg *.png *.webp *.bmp);;";
/* Phase 3a: playlist files, read by the list provider (R-UP-10, R-LIST-1) */
static const char *playlist_filter = " (*.m3u *.m3u8 *.pls);;";

static void set_current_media_index(struct media_playlist_source *mps, size_t index);
static size_t get_total_file_count(const struct media_playlist_source *mps);

static inline void reset_folder_item_index(struct media_playlist_source *mps);

static void clear_media_source(void *data);
static void update_media_source(void *data, bool forced);
static void cancel_resume(struct media_playlist_source *mps);
static bool key_pending(const struct media_file_data *row, const char *key);
static void retry_failed_on_request(struct media_playlist_source *mps);
static bool nothing_playable(struct media_playlist_source *mps);
static bool item_is_still(const struct media_file_data *item);
static bool hold_shown(struct media_playlist_source *mps);
static bool state_stopped(enum obs_media_state state);
static bool holds_picture_for(struct media_playlist_source *mps, const struct media_file_data *next);
static void drop_playing_copy(struct media_playlist_source *mps);
static enum obs_media_state media_state(struct media_playlist_source *mps);

static bool select_index_proc_(struct media_playlist_source *mps, size_t media_index, size_t folder_item_index);

static void select_index_proc(void *data, calldata_t *cd);
static void play_folder_item_at_index(void *data, size_t index);
static void play_media_at_index(void *data, size_t index, bool play_last_folder_item, bool backward);

static size_t find_folder_item_index(struct darray *array, const char *key, uint32_t occurrence);

static void set_media_state(void *data, enum obs_media_state state);
static enum obs_media_state mps_get_state(void *data);

static void end_reached_locked(struct media_playlist_source *mps);

static void media_source_ended(void *data, calldata_t *cd);
void mps_audio_callback(void *data, obs_source_t *source, const struct audio_data *audio_data, bool muted);
static bool play_selected_clicked(obs_properties_t *props, obs_property_t *property, void *data);
static void show_status_block(struct media_playlist_source *mps, obs_property_t *p, obs_data_t *edited,
			      const char *note);
static bool row_playable(const struct media_playlist_source *mps, const struct media_file_data *row);
static size_t skip_empty_folder_rows(struct media_playlist_source *mps, size_t index, bool backward);

static void play_pause_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
static void restart_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
static void stop_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
static void next_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);
static void previous_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed);

static const char *mps_getname(void *unused);
static int64_t mps_get_duration(void *data);
static int64_t mps_get_time(void *data);
static void mps_set_time(void *data, int64_t ms);
static void mps_play_pause(void *data, bool pause);
static void mps_restart(void *data);
static void mps_stop(void *data);
static void mps_playlist_next(void *data);
static void mps_playlist_prev(void *data);
static void mps_activate(void *data);
static void mps_deactivate(void *data);
static void *mps_create(obs_data_t *settings, obs_source_t *source);
static void mps_destroy(void *data);
static void mps_video_render(void *data, gs_effect_t *effect);
static enum gs_color_space mps_get_color_space(void *data, size_t count, const enum gs_color_space *preferred_spaces);
static void mps_video_tick(void *data, float seconds);
static void mps_enum_sources(void *data, obs_source_enum_proc_t cb, void *param);
static uint32_t mps_width(void *data);
static uint32_t mps_height(void *data);
static void mps_defaults(obs_data_t *settings);
static obs_properties_t *mps_properties(void *data);
static void mps_update(void *data, obs_data_t *settings);
static void mps_save(void *data, obs_data_t *settings);
static void missing_file_callback(void *src, const char *new_path, void *data);
static obs_missing_files_t *mps_missingfiles(void *data);

static void set_parents(struct darray *array);
static void add_file(struct darray *array, const char *path, const char *id, enum pl_row_kind kind);
static void free_files(struct darray *array);

struct obs_source_info media_playlist_source_info = {
	.id = "obs_playlister_source",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_AUDIO | OBS_SOURCE_CONTROLLABLE_MEDIA,
	.get_name = mps_getname,
	.create = mps_create,
	.destroy = mps_destroy,
	.update = mps_update,
	.save = mps_save,
	.activate = mps_activate,
	.deactivate = mps_deactivate,
	.video_render = mps_video_render,
	.video_tick = mps_video_tick,
	.enum_active_sources = mps_enum_sources,
	.get_width = mps_width,
	.get_height = mps_height,
	.get_defaults = mps_defaults,
	.get_properties = mps_properties,
	.missing_files = mps_missingfiles,
	.icon_type = OBS_ICON_TYPE_MEDIA,
	.media_play_pause = mps_play_pause,
	.media_restart = mps_restart,
	.media_stop = mps_stop,
	.media_next = mps_playlist_next,
	.media_previous = mps_playlist_prev,
	.media_get_state = mps_get_state,
	.media_get_duration = mps_get_duration,
	.media_get_time = mps_get_time,
	.media_set_time = mps_set_time,
	.video_get_color_space = mps_get_color_space,
};

#define S_PLAYLIST "playlist"
#define S_LOOP "loop"
#define S_SHUFFLE "shuffle"
#define S_VISIBILITY_BEHAVIOR "visibility_behavior"
#define S_RESTART_BEHAVIOR "restart_behavior"
#define S_CURRENT_FILE_NAME "current_file_name"
#define S_NEXT_FILE_NAME "next_file_name" /* as current_file_name: written on updates, saves and button presses */
#define S_SELECT_FILE "select_file"

#define S_CURRENT_MEDIA_INDEX "current_media_index"
#define S_CURRENT_FOLDER_ITEM_FILENAME "current_folder_item_filename" /* read by the 0 -> 1 migration only */
/* Phase 2 settings (PLAN section 3.4) */
#define S_SCHEMA_VERSION "schema_version"
#define S_CURRENT_ROW_UUID "current_row_uuid"
#define S_CURRENT_ITEM_KEY "current_item_key"
#define S_CURRENT_ITEM_OCCURRENCE "current_item_occurrence"
#define S_INCLUDE_SUBFOLDERS "include_subfolders"
#define S_EXTENSION_FILTER "extension_filter"
#define S_SORT_KEY "sort_key"
#define S_SORT_DESCENDING "sort_descending"
/* The Order list of Properties: sort_key and sort_descending as one choice, sort_key * 2 + sort_descending. The two
 * keys above stay what is saved and what scripts set; order_synced is the value the list last agreed with them on,
 * which tells a change of the list from a change of the keys (sync_order). */
#define S_ORDER "order"
#define S_ORDER_SYNCED "order_synced"
#define S_CONTAINER_MODE "container_mode"
#define S_NEWEST_COUNT "newest_count"
#define S_STILL_DURATION "still_duration_s"
#define S_FOLDER_CHECK_ENABLED "folder_check_enabled"
#define S_FOLDER_CHECK_INTERVAL "folder_check_interval_s"
#define S_LOCK_LIST_AT_START "lock_list_at_start"
#define S_REMOTE_REFRESH "remote_refresh_s"
/* 0.4.1 settings, written by save only (R-BEH-7) */
#define S_LAST_WIDTH "last_width"
#define S_LAST_HEIGHT "last_height"
#define S_ROW_KINDS "row_kinds"                 /* row uuid -> {"kind": "folder", "path": ...} (R-LIST-1) */
#define S_FOLDER_OPTIONS "folder_options"       /* the Properties group (R-LIST-3), no setting */
#define S_APPLY_WAITING "apply_waiting_changes" /* the Properties button (R-DIR-11), no setting */
#define S_ROW_STATUS "row_status"               /* the status block (R-LIST-5), an info text; no setting */
#define S_UPDATE_LINE "update_line"             /* the newer-version line (R-ID-4), an info text; no setting */
#define S_PLUGIN_VERSION "plugin_version"       /* the version line (R-LIST-6), an info text; no setting */
#define S_REFRESH_HINT "refresh_hint"           /* what Refresh updates (R-UX-2), an info text; no setting */
#define S_HOTKEYS_HINT "hotkeys_hint"           /* where the hotkeys are (R-UX-6), an info text; no setting */
#define S_LIVE_NOTE "live_note"                 /* changes go live at once (R-UX-3), an info text; no setting */
#define S_SPEED_WARNING "speed_warning"         /* a Speed change restarts the item, an info text; no setting */
#define S_PLAY_SELECTED "play_selected"         /* the Play now button; no setting */
/* Properties shows the playlist, its status and the few options most people use; the rest appears with this box
 * ticked (R-UX-10). Saved with the source like any setting, but it only changes the window. */
#define S_SHOW_ADVANCED "show_advanced"
#define ROW_KIND_FOLDER "folder"
#define SCHEMA_VERSION 1
#define S_ID "uuid"
#define S_IS_URL "is_url"
#define S_SPEED "speed_percent"
#define S_REFRESH_FILENAME "refresh_filename"

/* Settings this source shares with the child media source, which player.c writes */
#define S_FFMPEG_HW_DECODE "hw_decode"
#define S_FFMPEG_CLOSE_WHEN_INACTIVE "close_when_inactive"

#define T_(text) obs_module_text(text)
#define T_PLAYLIST T_("Playlist")
#define T_LOOP T_("LoopPlaylist")
#define T_SHUFFLE T_("Shuffle")
#define T_VISIBILITY_BEHAVIOR T_("VisibilityBehavior")
#define T_VISIBILITY_BEHAVIOR_STOP_RESTART T_("VisibilityBehavior.StopRestart")
#define T_VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE T_("VisibilityBehavior.PauseUnpause")
#define T_VISIBILITY_BEHAVIOR_ALWAYS_PLAY T_("VisibilityBehavior.AlwaysPlay")
#define T_VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT T_("VisibilityBehavior.StopPlayNext")
#define T_RESTART_BEHAVIOR T_("RestartBehavior")
#define T_RESTART_BEHAVIOR_CURRENT_FILE T_("RestartBehavior.CurrentFile")
#define T_RESTART_BEHAVIOR_FIRST_FILE T_("RestartBehavior.FirstFile")
#define T_CURRENT_FILE_NAME T_("CurrentFileName")
#define T_NEXT_FILE_NAME T_("NextFileName")
#define T_NEXT_FILE_NAME_SHUFFLE T_("NextFileName.Shuffle")
#define T_SELECT_FILE T_("SelectFile")
#define T_NO_FILE_SELECTED T_("NoFileSelected")
#define T_SELECT_FILE_STALE T_("SelectFileStale")
#define T_USE_HARDWARE_DECODING T_("UseHardwareDecoding")
#define T_USE_HARDWARE_DECODING_TOOLTIP T_("UseHardwareDecoding.Tooltip")
#define T_VISIBILITY_BEHAVIOR_TOOLTIP T_("VisibilityBehavior.Tooltip")
#define T_LIVE_NOTE T_("LiveNote")
#define T_SHOW_ADVANCED T_("ShowAdvanced")
#define T_FFMPEG_CLOSE_WHEN_INACTIVE T_("CloseFileWhenInactive")
#define T_FFMPEG_CLOSE_WHEN_INACTIVE_TOOLTIP T_("CloseFileWhenInactive.Tooltip")
#define T_SPEED T_("Speed")
#define T_SPEED_WARNING T_("SpeedWarning")
#define T_REFRESH_FILENAME T_("RefreshFilename")
#define T_FOLDER_OPTIONS T_("FolderOptions")
#define T_INCLUDE_SUBFOLDERS T_("IncludeSubfolders")
#define T_EXTENSION_FILTER T_("ExtensionFilter")
#define T_EXTENSION_FILTER_TOOLTIP T_("ExtensionFilter.Tooltip")
#define T_ORDER T_("Order")
#define T_ORDER_TOOLTIP T_("Order.Tooltip")
#define T_ORDER_NAME_ASCENDING T_("Order.NameAscending")
#define T_ORDER_NAME_DESCENDING T_("Order.NameDescending")
#define T_ORDER_DATE_ASCENDING T_("Order.DateAscending")
#define T_ORDER_DATE_DESCENDING T_("Order.DateDescending")
#define T_ORDER_LIST_ASCENDING T_("Order.ListAscending")
#define T_ORDER_LIST_DESCENDING T_("Order.ListDescending")
#define T_CONTAINER_MODE T_("ContainerMode")
#define T_CONTAINER_MODE_FULL T_("ContainerMode.Full")
#define T_CONTAINER_MODE_NEWEST_ONLY T_("ContainerMode.NewestOnly")
#define T_CONTAINER_MODE_NEWEST_N T_("ContainerMode.NewestN")
#define T_NEWEST_COUNT T_("NewestCount")
#define T_STILL_DURATION T_("StillDuration")
#define T_FOLDER_CHECK_ENABLED T_("FolderCheckEnabled")
#define T_FOLDER_CHECK_ENABLED_TOOLTIP T_("FolderCheckEnabled.Tooltip")
#define T_FOLDER_CHECK_INTERVAL T_("FolderCheckInterval")
#define T_LOCK_LIST_AT_START T_("LockListAtStart")
#define T_LOCK_LIST_AT_START_TOOLTIP T_("LockListAtStart.Tooltip")
#define T_REMOTE_REFRESH T_("RemoteRefresh")
#define T_REMOTE_REFRESH_TOOLTIP T_("RemoteRefresh.Tooltip")
#define T_APPLY_WAITING T_("ApplyWaitingChanges")
#define T_APPLY_WAITING_TOOLTIP T_("ApplyWaitingChanges.Tooltip")
#define T_ROW_STATUS T_("RowStatus")
#define T_PLUGIN_VERSION T_("PluginVersion")
#define T_PLAY_SELECTED_FILE T_("PlaySelectedFile")
#define T_ROW_KIND_FILE T_("RowKind.File")
#define T_ROW_KIND_URL T_("RowKind.Url")
#define T_ROW_KIND_FOLDER T_("RowKind.Folder")
#define T_ROW_KIND_PLAYLIST T_("RowKind.Playlist")
#define T_ROW_KIND_REMOTE T_("RowKind.Remote")
#define T_ROW_STATUS_SCANNING T_("RowStatus.Scanning")
#define T_ROW_STATUS_SCANNING_SLOW T_("RowStatus.ScanningSlow")
#define T_ROW_STATUS_EMPTY T_("RowStatus.Empty")
#define T_ROW_STATUS_FOLDER_EMPTY T_("RowStatus.FolderEmpty")
#define T_ROW_STATUS_FOLDER_EMPTY_HERE T_("RowStatus.FolderEmptyHere")
#define T_ROW_STATUS_NO_MATCHING_FILES T_("RowStatus.NoMatchingFiles")
#define T_ROW_STATUS_ONE_FILE T_("RowStatus.OneFile")
#define T_ROW_STATUS_FILES T_("RowStatus.Files")
#define T_ROW_STATUS_FILES_OF_MEMBERS T_("RowStatus.FilesOfMembers")
#define T_ROW_STATUS_ONE_ITEM T_("RowStatus.OneItem")
#define T_ROW_STATUS_ITEMS T_("RowStatus.Items")
#define T_ROW_STATUS_ITEMS_OF_MEMBERS T_("RowStatus.ItemsOfMembers")
#define T_ROW_STATUS_NEW_ROW T_("RowStatus.NewRow")
#define T_ROW_STATUS_WAITING_FOR_PROGRAM T_("RowStatus.WaitingForProgram")
#define T_ROW_STATUS_WAITING_ONE T_("RowStatus.WaitingForOneFile")
#define T_ROW_STATUS_WAITING T_("RowStatus.WaitingForFiles")
#define T_ROW_STATUS_ONE_CHANGE T_("RowStatus.OneChangeWaiting")
#define T_ROW_STATUS_CHANGES T_("RowStatus.ChangesWaiting")
#define T_ROW_STATUS_FAILED_NO_START T_("RowStatus.FailedNoStart")
#define T_ROW_STATUS_FAILED_TIMEOUT T_("RowStatus.FailedTimeout")
#define T_ROW_STATUS_ONE_FAILED T_("RowStatus.OneFileFailed")
#define T_ROW_STATUS_FILES_FAILED T_("RowStatus.FilesFailed")
#define T_ROW_STATUS_LAST_LIST T_("RowStatus.LastList")
#define T_ROW_STATUS_NOT_WATCHED T_("RowStatus.NotWatched")
#define T_ROW_STATUS_NOT_READ T_("RowStatus.NotRead")
#define T_ROW_STATUS_ALL_FAILED T_("RowStatus.AllFailed")
#define T_ROW_STATUS_EMPTY_LIST T_("RowStatus.EmptyList")
#define T_ROW_STATUS_TOTAL T_("RowStatus.Total")
#define T_ROW_STATUS_APPLYING T_("RowStatus.ApplyingWaiting")
#define T_ROW_STATUS_NOTHING_WAITING T_("RowStatus.NothingWaiting")
#define T_RESTART_BEHAVIOR_TOOLTIP T_("RestartBehavior.Tooltip")
#define T_REFRESH_HINT T_("RefreshHint")
#define T_HOTKEYS_HINT T_("HotkeysHint")

#define T_PLAY_PAUSE T_("PlayPause")
#define T_RESTART T_("Restart")
#define T_STOP T_("Stop")

/* The resume point is saved from video_tick, never under the list lock (R-UP-43, R-UP-62) */
static inline void mark_save_dirty(struct media_playlist_source *mps)
{
	os_atomic_set_bool(&mps->save_dirty, true);
	/* whatever moved the resume point moved what plays or what comes next (mark_now_next_dirty) */
	os_atomic_set_bool(&mps->now_next_dirty, true);
}

/* What plays, what comes next or the worst row status may have changed: video_tick looks, and tells whoever listens
 * if it did (R-UX-11). Set wherever one of the three can change; telling twice costs nothing, as the tick compares. */
static inline void mark_now_next_dirty(struct media_playlist_source *mps)
{
	os_atomic_set_bool(&mps->now_next_dirty, true);
}

/* The lines of the Play item list changed (a row, an item, a failure mark): the dock reads them again (R-DOCK). Not set
 * on an item load, which changes none of them. */
static inline void mark_list_changed(struct media_playlist_source *mps)
{
	os_atomic_inc_long(&mps->list_revision);
}

/* Keeps the playing folder item's identity (R-KEY-1) to find it again after a rescan; a file row or no item keeps
 * none. The caller holds the list lock. */
static void remember_item(struct media_playlist_source *mps, const struct media_file_data *item)
{
	bfree(mps->current_item_key);
	mps->current_item_key = NULL;
	mps->current_item_occurrence = 1;
	if (item && item->parent_id) {
		mps->current_item_key = bstrdup(item->entry ? item->entry->key : item->filename);
		mps->current_item_occurrence = item->entry ? item->entry->occurrence : 1;
	}
}

/* R-DIR-4: a folder item rewritten in place keeps its place while its new version is gated (PLAN step 5), but it is
 * not loaded until that version is admitted */
static bool item_pending(const struct media_file_data *item)
{
	return item && item->parent && item->entry && key_pending(item->parent, item->entry->key);
}

/* R-BEH-5: what a failure mark is kept by. A folder item's location with its size and date, so a replaced file is
 * tried again; a file row or URL by its location, until the list changes. */
static char *failure_key(const struct media_file_data *item)
{
	struct dstr key = {0};
	if (item->entry && item->parent)
		dstr_printf(&key, "%s\x1f%llu\x1f%lld", item->path, (unsigned long long)item->entry->size,
			    (long long)item->entry->date_unix_ms);
	else
		dstr_printf(&key, "%s", item->path);
	return key.array;
}

/* The item's mark, also one whose wait is over (R-UP-92), or NULL */
static struct failure_mark *find_mark(const struct media_playlist_source *mps, const struct media_file_data *item)
{
	if (!mps->failed.num || !item)
		return NULL;
	char *key = failure_key(item);
	struct failure_mark *found = NULL;
	for (size_t i = 0; i < mps->failed.num && !found; i++) {
		if (strcmp(mps->failed.array[i].key, key) == 0)
			found = &mps->failed.array[i];
	}
	bfree(key);
	return found;
}

/* The item's failure mark, or NULL when it has not failed or may be tried again */
static const struct failure_mark *find_failure(const struct media_playlist_source *mps,
					       const struct media_file_data *item)
{
	const struct failure_mark *mark = find_mark(mps, item);
	return mark && (mark->for_good || mark->retry.waiting) ? mark : NULL;
}

static bool item_failed(const struct media_playlist_source *mps, const struct media_file_data *item)
{
	return find_failure(mps, item) != NULL;
}

/* ended: it ended before it played; otherwise its startup window ran out (R-UX-4). What may start later is left out for
 * a while only, longer each time (R-UP-92). */
static void mark_failed(struct media_playlist_source *mps, const struct media_file_data *item, bool ended)
{
	struct failure_mark *mark = find_mark(mps, item);
	if (!mark) {
		mark = da_push_back_new(mps->failed);
		mark->key = failure_key(item);
	}
	mark->ended = ended;
	mark->for_good = !pl_retry_worth_it(ended, item_is_still(item),
					    pl_startup_is_slow(item->path, item->is_url, pl_path_on_network_drive));
	if (!mark->for_good)
		pl_retry_put_off(&mark->retry, (int64_t)(os_gettime_ns() / 1000000));
	mark_list_changed(mps);
}

/* The item played: what it did before no longer counts (R-UP-92) */
static void unmark(struct media_playlist_source *mps, const struct media_file_data *item)
{
	struct failure_mark *mark = find_mark(mps, item);
	if (!mark)
		return;
	mark_list_changed(mps);
	bfree(mark->key);
	da_erase_item(mps->failed, mark);
}

static void clear_failures(struct media_playlist_source *mps)
{
	if (mps->failed.num)
		mark_list_changed(mps);
	for (size_t i = 0; i < mps->failed.num; i++)
		bfree(mps->failed.array[i].key);
	da_free(mps->failed);
}

/* Neither being rewritten (R-DIR-4) nor failed to play (R-BEH-5): auto-advance and navigation may load it */
static bool item_loadable(const struct media_playlist_source *mps, const struct media_file_data *item)
{
	return item && !item_pending(item) && !item_failed(mps, item);
}

/* The first item of the row at index or after it (before it when backward) that may be loaded, or DARRAY_INVALID */
static size_t loadable_item(const struct media_playlist_source *mps, const struct media_file_data *row, size_t index,
			    bool backward)
{
	for (size_t i = index; i < row->folder_items.num; i = backward ? i - 1 : i + 1) {
		if (item_loadable(mps, &row->folder_items.array[i]))
			return i;
		if (backward && i == 0)
			break;
	}
	return DARRAY_INVALID;
}

/* A file row that has not failed, or a folder row with an item that may be loaded */
static bool row_playable(const struct media_playlist_source *mps, const struct media_file_data *row)
{
	if (!row->is_folder)
		return !item_failed(mps, row);
	return loadable_item(mps, row, 0, false) != DARRAY_INVALID;
}

static inline void set_current_media_index(struct media_playlist_source *mps, size_t index)
{
	if (get_total_file_count(mps) > 0) {
		if (index >= mps->files.num) {
			index = 0;
		}
		mps->current_media_index = index;
		mps->current_media = &mps->files.array[index];
	} else {
		mps->current_media_index = 0;
		mps->current_media = NULL;
		mps->actual_media = NULL;
		mps->current_folder_item_index = 0;
		remember_item(mps, NULL);
	}
}

static size_t get_total_file_count(const struct media_playlist_source *mps)
{
	size_t count = 0;
	struct media_file_data item;

	for (size_t i = 0; i < mps->files.num; i++) {
		item = mps->files.array[i];
		if (item.is_folder) {
			count += item.folder_items.num;
		} else {
			count += 1;
		}
	}

	return count;
}

/* Requires setting current media index first
 */
static inline void set_current_folder_item_index(struct media_playlist_source *mps, size_t index)
{
	remember_item(mps, NULL);
	if (mps->current_media) {
		if (!mps->current_media->is_folder) {
			mps->current_folder_item_index = 0;
			mps->actual_media = mps->current_media;
			return;
		}

		if (!mps->current_media->folder_items.num) {
			/* R-UP-64: an empty folder row has no item to point at */
			mps->current_folder_item_index = 0;
			mps->actual_media = NULL;
			return;
		}
		if (index < mps->current_media->folder_items.num) {
			mps->current_folder_item_index = index;
		} else {
			mps->current_folder_item_index = index = 0;
		}
		mps->actual_media = &mps->current_media->folder_items.array[index];
		remember_item(mps, mps->actual_media);
	} else {
		mps->current_folder_item_index = 0;
		mps->actual_media = NULL;
	}
}

static inline void reset_folder_item_index(struct media_playlist_source *mps)
{
	mps->current_folder_item_index = 0;
	remember_item(mps, NULL);
}

/* What an item or a row is called where a person reads it (a failed row's or file's status line, and what is
 * published for controllers, R-UX-11): a playlist entry's own title when it has one, else its file name; of a web
 * address its last part, or its host when it has no path, without the user name, password and query an address can
 * carry (pl_location_split). bmem. */
static char *item_name(const struct media_file_data *item)
{
	/* a title may itself be an address, or hold some: no password of them is shown or published */
	if (item->entry && item->entry->title && *item->entry->title)
		return pl_text_redacted(item->entry->title);
	char *name;
	char *container;
	pl_location_split(item->path, &name, &container);
	bfree(container);
	return name;
}

/* The item Play or Restart would load from where the position stands, or NULL. The caller holds the list lock. */
static const struct media_file_data *position_item(const struct media_playlist_source *mps)
{
	const struct media_file_data *row = mps->current_media;
	if (!row)
		return NULL;
	if (!row->is_folder)
		return item_failed(mps, row) ? NULL : row;
	size_t index = loadable_item(mps, row, mps->current_folder_item_index, false);
	if (index == DARRAY_INVALID)
		index = loadable_item(mps, row, 0, false);
	return index != DARRAY_INVALID ? &row->folder_items.array[index] : NULL;
}

static bool shuffle_may_play(void *param, const struct media_file_data *item)
{
	return item_loadable(param, item);
}

/* What plays after the playing item, without moving anything: the way playlist_next_locked would go. While nothing
 * plays (stopped, ended, or nothing loaded) it is the item Play starts. NULL when nothing follows. With Shuffle on the
 * shuffler chooses the next item here and keeps to it, without drawing it, so that a jump to another item does not
 * leave it out of the pass. *undecided is set where it cannot choose: nothing left of the pass may play now. The
 * caller holds the list lock. */
static const struct media_file_data *peek_next_locked(struct media_playlist_source *mps, bool *undecided)
{
	*undecided = false;
	if (!get_total_file_count(mps) || !mps->current_media)
		return NULL;
	if (!mps->actual_media || state_stopped(media_state(mps)))
		return position_item(mps);
	if (mps->shuffle) {
		const struct media_file_data *drawn = shuffler_announce_next(&mps->shuffler, shuffle_may_play, mps);
		*undecided = !drawn && shuffler_has_next(&mps->shuffler);
		return drawn;
	}

	const struct media_file_data *row = mps->current_media;
	/* R-DIR-8: after an evicted item, its row goes on with the first item of its new visible list */
	if (mps->playing_copy_active && mps->actual_media == &mps->playing_copy && row->is_folder) {
		size_t first = loadable_item(mps, row, 0, false);
		if (first != DARRAY_INVALID)
			return &row->folder_items.array[first];
	}
	if (row->is_folder && row->folder_items.num > 0 && mps->current_folder_item_index < row->folder_items.num - 1) {
		size_t next_item = loadable_item(mps, row, mps->current_folder_item_index + 1, false);
		if (next_item != DARRAY_INVALID)
			return &row->folder_items.array[next_item];
	}
	size_t next;
	if (mps->current_media_index < mps->files.num - 1)
		next = mps->current_media_index + 1;
	else if (mps->loop)
		next = 0;
	else
		return NULL;
	next = skip_empty_folder_rows(mps, next, false);
	if (next >= mps->files.num)
		return NULL;
	const struct media_file_data *next_row = &mps->files.array[next];
	if (!next_row->is_folder)
		return next_row;
	size_t first = loadable_item(mps, next_row, 0, false);
	return first != DARRAY_INVALID ? &next_row->folder_items.array[first] : NULL;
}

/* An item as Now playing and Next show it: its place, "N" for a row or "N-M" for an item of a folder or playlist row,
 * then its location, of a web address without its user name, password and query (R-UX-23): the two lines are settings,
 * so what they show is also saved. A local path is as it is, without a \\?\ prefix (pl_path_shown). */
static void describe_item(const struct media_file_data *item, struct dstr *text)
{
	if (item->parent)
		dstr_printf(text, "%zu-%zu", item->parent->index + 1, item->index + 1);
	else
		dstr_printf(text, "%zu", item->index + 1);
	char *plain = pl_path_shown(item->path);
	char *shown = pl_url_redacted(plain);
	dstr_catf(text, ": %s", shown);
	bfree(shown);
	bfree(plain);
}

/* Now playing and Next, as Properties shows them: info texts that show a setting, written here on every update, save
 * and button press (they are not pushed into an open window, R-BEH-2). The caller holds the list lock. */
static void update_current_filename_setting(struct media_playlist_source *mps, obs_data_t *data)
{
	struct dstr long_desc = {0};
	if (!mps || !data)
		return;
	bool undecided = false;
	const struct media_file_data *next = peek_next_locked(mps, &undecided);
	if (next)
		describe_item(next, &long_desc);
	else if (undecided)
		dstr_copy(&long_desc, T_NEXT_FILE_NAME_SHUFFLE);
	obs_data_set_string(data, S_NEXT_FILE_NAME, long_desc.len ? long_desc.array : " ");
	dstr_free(&long_desc);

	if (!mps->actual_media) {
		obs_data_set_string(data, S_CURRENT_FILE_NAME, " ");
		return;
	} else if (mps->actual_media == &mps->playing_copy) {
		/* an evicted item has no place in its row's list now: the row only (R-DIR-8) */
		char *plain = pl_path_shown(mps->actual_media->path);
		char *shown = pl_url_redacted(plain);
		dstr_catf(&long_desc, "%zu: %s", mps->actual_media->parent->index + 1, shown);
		bfree(shown);
		bfree(plain);
	} else {
		describe_item(mps->actual_media, &long_desc);
	}
	obs_data_set_string(data, S_CURRENT_FILE_NAME, long_desc.array);
	dstr_free(&long_desc);
}

/* Empties path selected in media source,
 * for when there is no item in the list
 * (the player stops the child, not this source, R-UP-72)
 */
static void clear_media_source(void *data)
{
	struct media_playlist_source *mps = data;
	pl_player_clear(&mps->player);
	/* nothing is playing now; get_state and video_render go by this (R-UP-78). Callers hold the list lock. */
	mps->actual_media = NULL;
	set_media_state(mps, OBS_MEDIA_STATE_STOPPED);
	/* stopped for want of anything to play: a list change that brings something starts it */
	mps->stopped_by_request = false;
	mps->play_on_show = false;
	mark_now_next_dirty(mps);
}

/* How the source stands should a list change take its loaded item away (core/standstill.h). The caller holds the
 * list lock. */
static enum pl_standstill standstill(struct media_playlist_source *mps, enum obs_media_state state)
{
	struct pl_standstill_input input = {
		.playback = state == OBS_MEDIA_STATE_PAUSED    ? PL_PLAYBACK_PAUSED
			    : state == OBS_MEDIA_STATE_ENDED   ? PL_PLAYBACK_ENDED
			    : state == OBS_MEDIA_STATE_PLAYING ? PL_PLAYBACK_PLAYING
							       : PL_PLAYBACK_STOPPED,
		.stopped_by_request = mps->stopped_by_request,
		.pause_when_hidden = mps->visibility_behavior == VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE,
		.active = obs_source_active(mps->source),
	};
	return pl_standstill_decide(&input);
}

/* The loaded item went away while the source stood still (decision is not PL_STANDSTILL_NONE): the child lets go of
 * it, so it can never be resumed with sound and no picture, and nothing loads; the position, which the caller has
 * set or sets, waits for Play or Restart. After the end of the list the state stays ENDED, which keeps that
 * position on the first item (apply_snapshot). The caller holds the list lock. */
static void park_position(struct media_playlist_source *mps, enum obs_media_state state, enum pl_standstill decision)
{
	pl_player_clear(&mps->player);
	mps->actual_media = NULL;
	if (state != OBS_MEDIA_STATE_ENDED)
		set_media_state(mps, OBS_MEDIA_STATE_STOPPED);
	mps->stopped_by_request = true;
	mps->play_on_show = decision == PL_STANDSTILL_PARK_TO_SHOW;
	cancel_resume(mps);
	mark_now_next_dirty(mps);
}

/* Checks if the media source has to be updated, because updating its
 * settings causes it to restart. Can also force update it.
 * Should first call set_current_media_index before calling this
 *
 * Forced updates:
 * * Using play_folder_item_at_index
 * * Using play_media_at_index
 * * during mps_update (files/folders can be changed)
 */
static void update_media_source(void *data, bool forced)
{
	struct media_playlist_source *mps = data;
	if (mps->current_media->is_folder) {
		assert(mps->current_folder_item_index < mps->current_media->folder_items.num);
		mps->actual_media = &mps->current_media->folder_items.array[mps->current_folder_item_index];
	} else {
		mps->current_folder_item_index = 0;
		mps->actual_media = mps->current_media;
	}

	/* The player thread updates the child (R-THR-1). It writes the speed and the other child settings with the
	 * path, and unloads first, so an unchanged path restarts too (upstream's should_restart). */
	if (forced) {
		pl_player_load(&mps->player, mps->actual_media->path, mps->actual_media->is_url,
			       item_is_still(mps->actual_media), holds_picture_for(mps, mps->actual_media));
		set_media_state(mps, OBS_MEDIA_STATE_PLAYING);
		/* any load decides what plays, so a wait for a folder row to settle is over (R-KEY-2), and a stop after
		 * everything failed is lifted (R-BEH-5) */
		cancel_resume(mps);
		mps->all_failed = false;
		mps->stopped_by_request = false;
		mps->play_on_show = false;
	}
	/* what plays now is an item of the list; an evicted item's copy is done with (R-DIR-8) */
	drop_playing_copy(mps);
	mark_now_next_dirty(mps);
}

/* Returns whether a selection was played. The caller holds the list lock. */
static bool select_index_locked(struct media_playlist_source *mps, size_t media_index, size_t folder_item_index)
{
	bool played = false;
	if (media_index < mps->files.num && mps->files.array[media_index].is_folder &&
	    !mps->files.array[media_index].folder_items.num) {
		/* R-UP-64: nothing to play in an empty folder row; the current item keeps playing */
		obs_log(LOG_INFO, "select_index: row %zu is an empty folder; ignored", media_index + 1);
	} else if (media_index < mps->files.num && mps->files.array[media_index].is_folder &&
		   item_pending(&mps->files.array[media_index]
					 .folder_items
					 .array[folder_item_index < mps->files.array[media_index].folder_items.num
							? folder_item_index
							: 0])) {
		obs_log(LOG_INFO, "select_index: item %zu-%zu is still being written; ignored", media_index + 1,
			folder_item_index + 1);
	} else if (media_index < mps->files.num) {
		set_current_media_index(mps, media_index);
		set_current_folder_item_index(mps, folder_item_index);
		if (mps->actual_media) {
			update_media_source(mps, true);
			if (mps->shuffle) {
				shuffler_select(&mps->shuffler, mps->actual_media);
			}
			mark_save_dirty(mps);
			played = true;
		}
	} else {
		/* R-UP-5: a row past the end does nothing, and says so */
		obs_log(LOG_INFO, "select_index: row %zu is out of range (%zu rows); ignored", media_index + 1,
			mps->files.num);
	}
	return played;
}

/* Returns whether a selection was played */
static bool select_index_proc_(struct media_playlist_source *mps, size_t media_index, size_t folder_item_index)
{
	pthread_mutex_lock(&mps->mutex);
	bool played = select_index_locked(mps, media_index, folder_item_index);
	pthread_mutex_unlock(&mps->mutex);
	return played;
}

/* R-UP-20: the row and item a Select File identity names, exactly: an item whose occurrence is gone is not replaced
 * by another of its key, since the choice was that item. The caller holds the list lock. */
static bool find_selection(struct media_playlist_source *mps, const char *text, size_t *media_index,
			   size_t *folder_item_index)
{
	struct pl_selection selection;
	if (!pl_selection_parse(&selection, text))
		return false;

	bool found = false;
	for (size_t i = 0; i < mps->files.num && !found; i++) {
		struct media_file_data *row = &mps->files.array[i];
		if (strcmp(row->id, selection.row_uuid) != 0)
			continue;
		if (selection.occurrence == 0) {
			found = !row->is_folder;
			*media_index = i;
			*folder_item_index = 0;
			break;
		}
		for (size_t j = 0; row->is_folder && j < row->folder_items.num; j++) {
			const struct pl_entry *entry = row->folder_items.array[j].entry;
			if (entry && entry->occurrence == selection.occurrence &&
			    strcmp(entry->key, selection.item_key) == 0) {
				*media_index = i;
				*folder_item_index = j;
				found = true;
				break;
			}
		}
		break;
	}
	pl_selection_free(&selection);
	return found;
}

/* Tells listeners that the source moved to another item, with the calldata libobs gives its own media signals.
 * Raised with no plugin lock held. */
static void signal_media_next(struct media_playlist_source *mps)
{
	calldata_t cd = {0};
	calldata_set_ptr(&cd, "source", mps->source);
	signal_handler_signal(obs_source_get_signal_handler(mps->source), "media_next", &cd);
	calldata_free(&cd);
}

static void select_index_proc(void *data, calldata_t *cd)
{
	struct media_playlist_source *mps = data;
	long long media_index = 0;
	long long folder_item_index = 0;
	calldata_get_int(cd, "media_index", &media_index);
	calldata_get_int(cd, "folder_item_index", &folder_item_index);
	/* R-UP-5: a negative row would become a huge index; it does nothing, and says so */
	if (media_index < 0) {
		obs_log(LOG_INFO, "select_index: media_index %lld is out of range; ignored", media_index);
		return;
	}
	select_index_proc_(mps, media_index, folder_item_index);
}

static void play_folder_item_at_index(void *data, size_t index)
{
	struct media_playlist_source *mps = data;
	if (mps->current_media->is_folder && index < mps->current_media->folder_items.num) {
		mps->current_folder_item_index = index;
		mps->actual_media = &mps->current_media->folder_items.array[index];
		remember_item(mps, mps->actual_media);
		update_media_source(mps, true);
		mark_save_dirty(mps);
	}
}

/* R-UP-61: skips empty folder rows in the direction of travel, wrapping only with loop on. Upstream asked its own
 * source for next/previous instead; on OBS 33 that only queues a media action (obs-source.c), which moved on one
 * tick later, and with synchronous media calls it would have re-entered next/previous under the list lock.
 * Returns files.num when no row qualifies. */
static size_t skip_empty_folder_rows(struct media_playlist_source *mps, size_t index, bool backward)
{
	size_t num = mps->files.num;
	for (size_t tries = 0; index < num && tries < num; tries++) {
		struct media_file_data *row = &mps->files.array[index];
		/* a folder row whose only items are being rewritten counts as empty for now (R-DIR-4) */
		if (row_playable(mps, row))
			return index;
		if (backward)
			index = index > 0 ? index - 1 : (mps->loop ? num - 1 : num);
		else
			index = index + 1 < num ? index + 1 : (mps->loop ? 0 : num);
	}
	return num;
}

static void play_media_at_index(void *data, size_t index, bool play_last_folder_item, bool backward)
{
	struct media_playlist_source *mps = data;
	index = skip_empty_folder_rows(mps, index, backward);
	if (index >= mps->files.num) {
		/* Nothing playable in that direction. With nothing playable at all, clear the child (R-UP-33); otherwise
		 * leave the current item playing, as upstream did at the end of a list without loop. */
		if (!get_total_file_count(mps)) {
			set_current_media_index(mps, 0);
			clear_media_source(mps);
		}
		return;
	}
	/* index is a playable row, so the loads below set actual_media. Upstream tested actual_media here, before
	 * anything set it: a stale or cleared pointer then decided between loading and clearing. */
	set_current_media_index(mps, index);

	if (mps->current_media->is_folder) {
		// when Previous Item is clicked to go back to a folder
		/* the first (or last) item that may be loaded; the row is playable, so there is one */
		if (play_last_folder_item) {
			mps->current_folder_item_index =
				loadable_item(mps, mps->current_media, mps->current_media->folder_items.num - 1, true);
		} else {
			mps->current_folder_item_index = loadable_item(mps, mps->current_media, 0, false);
		}

		play_folder_item_at_index(mps, mps->current_folder_item_index);
		return;
	}
	update_media_source(mps, true);
	remember_item(mps, mps->actual_media);
	mark_save_dirty(mps);
}

/* By key and occurrence (R-KEY-1); an item without an entry is matched by its file name, as upstream did */
static size_t find_folder_item_index(struct darray *array, const char *key, uint32_t occurrence)
{
	DARRAY(struct media_file_data) files;
	files.da = *array;

	size_t same_key = DARRAY_INVALID;
	for (size_t i = 0; i < files.num; i++) {
		const struct media_file_data *item = &files.array[i];
		if (!item->entry) {
			if (strcmp(item->filename, key) == 0)
				return i;
			continue;
		}
		if (strcmp(item->entry->key, key) != 0)
			continue;
		if (item->entry->occurrence == occurrence)
			return i;
		if (same_key == DARRAY_INVALID)
			same_key = i;
	}

	/* the saved occurrence is gone but the key is there: that item (R-KEY-2) */
	return same_key;
}

/* ------------------------------------------------------------------------- */

static void set_media_state(void *data, enum obs_media_state state)
{
	struct media_playlist_source *mps = data;
	os_atomic_set_long(&mps->state, (long)state);
}

/* The source's own media state; read without the list lock by video_tick, the hotkey and the media callbacks */
static enum obs_media_state media_state(struct media_playlist_source *mps)
{
	return (enum obs_media_state)os_atomic_load_long(&mps->state);
}

static enum obs_media_state mps_get_state(void *data)
{
	struct media_playlist_source *mps = data;
	pthread_mutex_lock(&mps->mutex);
	bool has_files = get_total_file_count(mps) > 0;
	/* R-UP-78: after a clear nothing is loaded (no playing item), but the child keeps the state of the media it
	 * had, PLAYING included: its stop acts only on media it still has */
	bool loaded = mps->actual_media != NULL;
	pthread_mutex_unlock(&mps->mutex);
	if (!has_files)
		return OBS_MEDIA_STATE_NONE;
	if (!loaded)
		return OBS_MEDIA_STATE_STOPPED;
	/* a held still is playing or paused by our own state (R-DIR-9) */
	if (hold_shown(mps))
		return media_state(mps) == OBS_MEDIA_STATE_PAUSED ? OBS_MEDIA_STATE_PAUSED : OBS_MEDIA_STATE_PLAYING;
	if (pl_player_url_out(&mps->player))
		return media_state(mps);
	return obs_source_media_get_state(mps->current_media_source);
}

/* The end of the list, with the list lock held: ENDED, and back to the first playable row, so Play or Restart starts
 * there at item 1. Set in the same hold of the lock as the decision that nothing follows, so a selection made
 * meanwhile comes after it. The caller raises the parent's media_ended once the lock is released. */
static void end_reached_locked(struct media_playlist_source *mps)
{
	set_media_state(mps, OBS_MEDIA_STATE_ENDED);
	size_t first = skip_empty_folder_rows(mps, 0, false);
	set_current_media_index(mps, first < mps->files.num ? first : 0);
	reset_folder_item_index(mps);
	/* R-UP-83: a used-up shuffler would make Play play one clip and end again. A new pass starts with nothing drawn
	 * yet; the item that Play or Restart loads from here is selected first (start_after_end_locked), and the rest of
	 * the pass follows in a new random order. */
	if (mps->shuffle)
		shuffler_reshuffle(&mps->shuffler);
	mark_save_dirty(mps);
}

static long loads_requested(struct media_playlist_source *mps)
{
	return os_atomic_load_long(&mps->player.loads_requested);
}

/* After Play or Restart from the end of the list, with the list lock held: the item it loaded is the first of the new
 * pass (R-UP-83). Nothing loaded (loads_before unchanged), nothing is selected. */
static void start_after_end_locked(struct media_playlist_source *mps, bool was_ended, long loads_before)
{
	if (was_ended && mps->shuffle && loads_requested(mps) != loads_before && mps->actual_media &&
	    mps->actual_media != &mps->playing_copy)
		shuffler_select(&mps->shuffler, mps->actual_media);
}

/* The child's media_ended handler takes no lock and only records the end (R-THR-1); video_tick decides what
 * follows. Ends caused by our own stop, hide or reload never advance, because those requests withdraw the
 * load's eligibility first (R-BEH-6). That replaces upstream's sticky user_stopped flag (R-UP-41): in OBS 33 a
 * deactivate still reports ENDED (obs-ffmpeg-source.c media_stopped), and the flag could swallow a real end. */
static void media_source_ended(void *data, calldata_t *cd)
{
	UNUSED_PARAMETER(cd);
	struct media_playlist_source *mps = data;
	pl_player_child_ended(&mps->player);
}

void mps_audio_callback(void *data, obs_source_t *source, const struct audio_data *audio_data, bool muted)
{
	UNUSED_PARAMETER(muted);
	UNUSED_PARAMETER(source);
	struct media_playlist_source *mps = data;
	pl_player_child_audio(&mps->player);
	pl_audio_queue_push(&mps->audio, audio_data->data, audio_data->frames, audio_data->timestamp);
}

static bool play_selected_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct media_playlist_source *mps = data;
	obs_data_t *settings = obs_source_get_settings(mps->source);
	bool played = false;
	/* "0" is No File Selected, also the default, and an empty value is no choice either (R-UP-65) */
	const char *choice = obs_data_get_string(settings, S_SELECT_FILE);
	bool chosen = *choice && strcmp(choice, "0") != 0;
	pthread_mutex_lock(&mps->mutex);
	size_t media_index = 0;
	size_t folder_item_index = 0;
	/* R-UP-20: the identity is looked up and played under one hold of the lock, so the list cannot change between */
	bool stale = chosen && !find_selection(mps, choice, &media_index, &folder_item_index);
	if (chosen && !stale)
		played = select_index_locked(mps, media_index, folder_item_index);
	/* the item is gone or moved since Properties listed it (or the value predates identities): no guess. The
	 * status block says so (R-LIST-5) until a choice is played or Refresh is pressed. */
	if (chosen)
		mps->stale_choice = stale;
	if (stale) {
		obs_log(LOG_INFO, "play selected: the chosen item is no longer in the list; refresh and choose again");
		/* the dropdown has no entry for that value; it shows No File Selected until another item is chosen */
		obs_data_set_string(settings, S_SELECT_FILE, "0");
	}
	update_current_filename_setting(mps, settings);
	pthread_mutex_unlock(&mps->mutex);
	/* the click redraws the open Properties without building it again: its status block is updated here, so a
	 * stale choice shows (R-UP-20) */
	show_status_block(mps, obs_properties_get(props, S_ROW_STATUS), NULL, NULL);
	/* released after its last use (R-UP-71) */
	obs_data_release(settings);

	/* R-UP-71: only a selection that was played is a move to another item */
	if (played)
		signal_media_next(mps);
	return true;
}

static bool refresh_filename_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(props);
	UNUSED_PARAMETER(property);
	struct media_playlist_source *mps = data;
	obs_data_t *settings = obs_source_get_settings(mps->source);
	pthread_mutex_lock(&mps->mutex);
	update_current_filename_setting(mps, settings);
	mps->stale_choice = false;
	pthread_mutex_unlock(&mps->mutex);
	/* Properties is built again, and with it the status block (R-LIST-5) */
	obs_source_update_properties(mps->source);
	obs_data_release(settings);
	return true;
}

/* ------------------------------------------------------------------------- */

static const char *mps_getname(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("OBSPlaylister");
}

static void free_entry(struct pl_entry *entry)
{
	if (entry) {
		pl_entry_free(entry);
		bfree(entry);
	}
}

/* ---- the status block (R-LIST-5) ---- */

static void free_report(struct row_report *report)
{
	bfree(report->message);
	bfree(report->logged);
	memset(report, 0, sizeof(*report));
}

/* R-LIST-5: what the row's line in the status block is made of */
static void store_report(struct media_file_data *row, const struct pl_snapshot *snapshot)
{
	struct row_report *report = &row->report;
	report->listed = snapshot->initial_scan_complete;
	report->level = snapshot->level;
	bfree(report->message);
	report->message = snapshot->status_message ? bstrdup(snapshot->status_message) : NULL;
	report->member_count = snapshot->count;
	report->held_changes = snapshot->held_changes;
	report->stale = snapshot->stale;
	report->last_ok_unix_ms = snapshot->last_ok_unix_ms;
	report->unfiltered_count = snapshot->unfiltered_count;
}

/* Appends a locale text with %1 and %2 replaced by numbers; one is the text for a count of 1 */
static void cat_count(struct dstr *out, const char *one, const char *many, size_t count, size_t second)
{
	struct dstr text = {0};
	char number[32];
	dstr_copy(&text, count == 1 && one ? one : many);
	snprintf(number, sizeof(number), "%zu", count);
	dstr_replace(&text, "%1", number);
	snprintf(number, sizeof(number), "%zu", second);
	dstr_replace(&text, "%2", number);
	dstr_cat_dstr(out, &text);
	dstr_free(&text);
}

/* Starts the next part of a status: parts are joined by "; " */
static struct dstr *next_part(struct dstr *status)
{
	if (status->len)
		dstr_cat(status, "; ");
	return status;
}

/* R-BEH-3: the time of the last good list, in local time */
static void cat_last_list(struct dstr *out, int64_t unix_ms)
{
	time_t seconds = (time_t)(unix_ms / 1000);
	struct tm local;
	char when[32] = "";
#ifdef _WIN32
	bool converted = localtime_s(&local, &seconds) == 0;
#else
	bool converted = localtime_r(&seconds, &local) != NULL;
#endif
	if (converted)
		strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &local);
	struct dstr text = {0};
	dstr_copy(&text, T_ROW_STATUS_LAST_LIST);
	dstr_replace(&text, "%1", when);
	dstr_cat_dstr(out, &text);
	dstr_free(&text);
}

#define FAILED_NAMES_SHOWN 3 /* a folder row names this many of its failed items; the count tells the rest */

/* Items of a folder row marked failed (R-BEH-5), and the names of the first of them, "a.mp4, b.mov", with ", ..."
 * when there are more than are named (R-UX-20): which file it was is the first thing an operator asks */
static size_t failed_items(const struct media_playlist_source *mps, const struct media_file_data *row,
			   struct dstr *names)
{
	size_t count = 0;
	for (size_t i = 0; mps->failed.num && i < row->folder_items.num; i++) {
		const struct media_file_data *item = &row->folder_items.array[i];
		if (!item_failed(mps, item))
			continue;
		if (++count > FAILED_NAMES_SHOWN)
			continue;
		char *name = item_name(item);
		dstr_cat(names, count > 1 ? ", " : "");
		dstr_cat(names, name);
		bfree(name);
	}
	if (count > FAILED_NAMES_SHOWN)
		dstr_cat(names, ", ...");
	return count;
}

#define SLOW_READ_NS (5ULL * 1000000000ULL) /* a row not listed after this long says the drive is slow to answer */

/* One row's status, "kind" or "kind - status" (R-LIST-5), and its level. A file or web address row that failed to
 * play is named, with the likely cause and what happened (R-UX-4). A folder, playlist or web list row says whether
 * it is read yet ("reading", R-BEH-2, and after 5 s that the drive is slow to answer), how many files or items it
 * plays (of how many, in a newest mode) or why it has none (R-UX-12), the files still being written (R-DIR-4), the
 * changes the locked list keeps (R-DIR-11), its failed files, the provider's own message (missing folder, access
 * denied, cloud-only files, each with what happens next) and the time of the last list it keeps after a failure
 * (R-BEH-3). The caller holds the list lock. */
static enum pl_status_level row_status(const struct media_playlist_source *mps, const struct media_file_data *row,
				       struct dstr *line)
{
	enum pl_status_level level = PL_STATUS_OK;
	struct dstr status = {0};
	if (!row->is_folder) {
		dstr_copy(line, row->is_url ? T_ROW_KIND_URL : T_ROW_KIND_FILE);
		/* R-UX-4: which file, and why it failed, as skip_failed_load judged it */
		const struct failure_mark *failure = find_failure(mps, row);
		if (failure) {
			char *name = item_name(row);
			dstr_catf(line, " %s", name);
			bfree(name);
			dstr_copy(&status, failure->ended ? T_ROW_STATUS_FAILED_NO_START : T_ROW_STATUS_FAILED_TIMEOUT);
			level = PL_STATUS_ERROR;
		}
	} else {
		const struct row_report *report = &row->report;
		/* a playlist's and a web list's entries are items: they may be streams and addresses, not files */
		const bool list = row->kind == PL_ROW_PLAYLIST || row->kind == PL_ROW_REMOTE;
		/* a row whose kind its worker is still finding out has none to name yet */
		dstr_copy(line, row->kind == PL_ROW_PLAYLIST  ? T_ROW_KIND_PLAYLIST
				: row->kind == PL_ROW_REMOTE  ? T_ROW_KIND_REMOTE
				: row->kind == PL_ROW_UNKNOWN ? ""
							      : T_ROW_KIND_FOLDER);
		level = report->level;
		size_t visible = row->folder_items.num;
		if (row->awaiting) {
			bool slow = row->awaiting_since_ns && os_gettime_ns() - row->awaiting_since_ns > SLOW_READ_NS;
			dstr_copy(&status, slow ? T_ROW_STATUS_SCANNING_SLOW : T_ROW_STATUS_SCANNING);
		} else if (report->listed && !visible) {
			/* R-UX-12: nothing to play, and why. A folder with files on their way says so below instead. */
			if (list) {
				dstr_copy(&status, T_ROW_STATUS_EMPTY);
			} else if (!row->pending_count) {
				/* (with its first files still being written, "waiting for ..." below says it all) */
				const char *empty = mps->container_options.include_subfolders
							    ? T_ROW_STATUS_FOLDER_EMPTY
							    : T_ROW_STATUS_FOLDER_EMPTY_HERE;
				dstr_copy(&status, report->unfiltered_count ? T_ROW_STATUS_NO_MATCHING_FILES : empty);
			}
		} else if (report->listed && visible == report->member_count) {
			cat_count(&status, list ? T_ROW_STATUS_ONE_ITEM : T_ROW_STATUS_ONE_FILE,
				  list ? T_ROW_STATUS_ITEMS : T_ROW_STATUS_FILES, visible, 0);
		} else if (report->listed) {
			cat_count(&status, NULL, list ? T_ROW_STATUS_ITEMS_OF_MEMBERS : T_ROW_STATUS_FILES_OF_MEMBERS,
				  visible, report->member_count);
		}
		if (row->pending_count)
			cat_count(next_part(&status), T_ROW_STATUS_WAITING_ONE, T_ROW_STATUS_WAITING,
				  row->pending_count, 0);
		if (report->held_changes)
			cat_count(next_part(&status), T_ROW_STATUS_ONE_CHANGE, T_ROW_STATUS_CHANGES,
				  report->held_changes, 0);
		struct dstr failed_names = {0};
		size_t failed = failed_items(mps, row, &failed_names);
		if (failed) {
			cat_count(next_part(&status), T_ROW_STATUS_ONE_FAILED, T_ROW_STATUS_FILES_FAILED, failed, 0);
			dstr_catf(&status, " (%s)", failed_names.array);
			if (level < PL_STATUS_WARNING)
				level = PL_STATUS_WARNING;
		}
		dstr_free(&failed_names);
		if (report->message)
			dstr_cat(next_part(&status), report->message);
		if (report->stale && report->last_ok_unix_ms)
			cat_last_list(next_part(&status), report->last_ok_unix_ms);
	}
	if (status.len) {
		if (line->len)
			dstr_cat(line, " - ");
		dstr_cat_dstr(line, &status);
	}
	dstr_free(&status);
	return level;
}

/* R-UX-13: the source has something to play and plays none of it because it is not in Program, where its
 * visibility option stops it: a new source in a Studio Mode preview scene, or one whose scene is not on air. The
 * caller holds the list lock. */
static bool waiting_for_program(const struct media_playlist_source *mps)
{
	return (mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_RESTART ||
		mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT) &&
	       !mps->all_failed && get_total_file_count(mps) > 0 && !obs_source_active(mps->source);
}

/* The row of the list that a row of the settings is: the same uuid and the same path, or NULL for a row the source
 * has not been given yet */
static const struct media_file_data *settings_row(const struct media_playlist_source *mps, obs_data_t *item)
{
	const char *id = obs_data_get_string(item, S_ID);
	const char *path = obs_data_get_string(item, "value");
	for (size_t i = 0; *id && i < mps->files.num; i++) {
		const struct media_file_data *row = &mps->files.array[i];
		if (strcmp(row->id, id) == 0 && strcmp(row->path, path) == 0)
			return row;
	}
	return NULL;
}

/* R-UX-21: the items the list plays as it stands: what each row shows after its filter and mode, without those marked
 * as failed. Not the files a folder holds: "1 of 5 files" counts one. The caller holds the list lock. */
static size_t items_to_play(const struct media_playlist_source *mps)
{
	size_t count = 0;
	for (size_t i = 0; i < mps->files.num; i++) {
		const struct media_file_data *row = &mps->files.array[i];
		if (!row->is_folder) {
			count += !item_failed(mps, row);
			continue;
		}
		for (size_t j = 0; j < row->folder_items.num; j++)
			count += !item_failed(mps, &row->folder_items.array[j]);
	}
	return count;
}

/* The status block: one line per row, "N: kind - status", or what to do when there is no row (R-UX-1), then how many
 * items the rows play (R-UX-21), a line when auto-advance stopped because nothing may play (R-BEH-5), one when
 * the source waits for Program (R-UX-13) and one when the last Play now choice was stale (R-UP-20); returns the
 * worst level.
 *
 * edited is NULL for the list the source has. While Properties is open it is the window's own settings, whose
 * Playlist the user may just have changed: OBS hands an edit to the source half a second later, so the rows are
 * taken from those settings, each with the status of the source's row it still is, and a row the source does not
 * have yet says so (R-UX-2). The caller holds the list lock. */
static enum pl_status_level build_status_block(const struct media_playlist_source *mps, struct dstr *block,
					       obs_data_t *edited)
{
	enum pl_status_level worst = PL_STATUS_OK;
	struct dstr line = {0};
	obs_data_array_t *rows = edited ? obs_data_get_array(edited, S_PLAYLIST) : NULL;
	size_t count = rows ? obs_data_array_count(rows) : mps->files.num;
	size_t shown = 0;
	bool all_known = true;
	bool all_read = true;
	for (size_t i = 0; i < count; i++) {
		const struct media_file_data *row = rows ? NULL : &mps->files.array[i];
		if (rows) {
			obs_data_t *item = obs_data_array_item(rows, i);
			/* a row with an empty path is no row (R-UP-77) */
			bool blank = !*obs_data_get_string(item, "value");
			row = blank ? NULL : settings_row(mps, item);
			obs_data_release(item);
			if (blank)
				continue;
		}
		shown++;
		if (block->len)
			dstr_cat(block, "\n");
		if (!row) {
			all_known = false;
			dstr_catf(block, "%zu: %s", shown, T_ROW_STATUS_NEW_ROW);
			continue;
		}
		/* a row that keeps its last good list after a failure, or is in error, is not read as it is now */
		if (row->is_folder &&
		    (row->awaiting || !row->report.listed || row->report.stale || row->report.level == PL_STATUS_ERROR))
			all_read = false;
		enum pl_status_level level = row_status(mps, row, &line);
		if (level > worst)
			worst = level;
		dstr_catf(block, "%zu: %s", shown, line.array);
	}
	obs_data_array_release(rows);
	if (!shown)
		dstr_copy(block, T_ROW_STATUS_EMPTY_LIST);
	/* the lines about playback are the source's, which has not seen an edited list yet */
	bool current = all_known && shown == mps->files.num;
	/* R-UX-21: with more than one row, how many items they play. After the rows, so that line N stays row N; and
	 * only when it is the whole truth: every row read and none in error, and the list the one the source has. */
	size_t total = current && shown > 1 && all_read ? items_to_play(mps) : 0;
	if (total > 1) {
		dstr_cat(block, "\n");
		cat_count(block, NULL, T_ROW_STATUS_TOTAL, total, 0);
	}
	if (current && mps->all_failed) {
		if (block->len)
			dstr_cat(block, "\n");
		dstr_cat(block, T_ROW_STATUS_ALL_FAILED);
		worst = PL_STATUS_ERROR;
	}
	if (current && shown && waiting_for_program(mps)) {
		dstr_cat(block, "\n");
		dstr_cat(block, T_ROW_STATUS_WAITING_FOR_PROGRAM);
	}
	if (mps->stale_choice) {
		if (block->len)
			dstr_cat(block, "\n");
		dstr_cat(block, T_SELECT_FILE_STALE);
		if (worst < PL_STATUS_WARNING)
			worst = PL_STATUS_WARNING;
	}
	if (!block->len)
		dstr_copy(block, " ");
	dstr_free(&line);
	return worst;
}

/* Puts the status block into its Properties info text: as its long description, which Properties shows as plain lines
 * when the text has no value (with a value, the long description becomes a tooltip and the lines are folded), colored
 * by the worst level. Never written to the settings: Properties copies them before it builds itself, and a value
 * written while it builds makes it ask to save changes nobody made. edited: build_status_block. note, when not NULL,
 * is a last line that answers the button just pressed and is gone with the next build of the block (R-UX-22). */
static void show_status_block(struct media_playlist_source *mps, obs_property_t *p, obs_data_t *edited,
			      const char *note)
{
	if (!p)
		return;
	struct dstr block = {0};
	pthread_mutex_lock(&mps->mutex);
	enum pl_status_level worst = build_status_block(mps, &block, edited);
	pthread_mutex_unlock(&mps->mutex);
	if (note) {
		dstr_cat(&block, "\n");
		dstr_cat(&block, note);
	}
	obs_property_set_long_description(p, block.array);
	obs_property_text_set_info_type(p, worst == PL_STATUS_ERROR     ? OBS_TEXT_INFO_ERROR
					   : worst == PL_STATUS_WARNING ? OBS_TEXT_INFO_WARNING
									: OBS_TEXT_INFO_NORMAL);
	dstr_free(&block);
}

/* R-BEH-2: a folder row's status goes to the log whenever it changes; Properties shows it only when opened or
 * refreshed. The caller holds the list lock. */
static void log_row_status(const struct media_playlist_source *mps, struct media_file_data *row, size_t row_index)
{
	struct dstr line = {0};
	enum pl_status_level level = row_status(mps, row, &line);
	if (!row->report.logged || strcmp(row->report.logged, line.array) != 0) {
		obs_log(level == PL_STATUS_OK ? LOG_INFO : LOG_WARNING, "row %zu: %s", row_index + 1, line.array);
		bfree(row->report.logged);
		row->report.logged = bstrdup(line.array);
	}
	dstr_free(&line);
}

static void free_files(struct darray *array)
{
	DARRAY(struct media_file_data) files;
	files.da = *array;

	for (size_t i = 0; i < files.num; i++) {
		struct media_file_data *file = &files.array[i];
		bfree(file->filename);
		bfree(file->path);
		bfree(file->id);
		free_entry(file->entry);
		for (size_t k = 0; k < file->pending_count; k++)
			bfree(file->pending_keys[k]);
		bfree(file->pending_keys);
		free_report(&file->report);
		if (file->is_folder) {
			for (size_t j = 0; j < file->folder_items.num; j++) {
				struct media_file_data *folder_item = &file->folder_items.array[j];
				bfree(folder_item->filename);
				bfree(folder_item->path);
				bfree(folder_item->id);
				free_entry(folder_item->entry);
			}
		}
		da_free(file->folder_items);
	}

	da_free(files);
}

/* R-DIR-9: while a still is held the source reports the hold, not the child (which ended at once) */
static int64_t mps_get_duration(void *data)
{
	struct media_playlist_source *mps = data;

	if (hold_shown(mps))
		return os_atomic_load_long(&mps->hold_duration_ms);
	/* a still's child reports ffmpeg's "no timestamp" as a large negative duration: no duration is 0 */
	int64_t duration = obs_source_media_get_duration(mps->current_media_source);
	return duration > 0 ? duration : 0;
}

static int64_t mps_get_time(void *data)
{
	struct media_playlist_source *mps = data;

	if (hold_shown(mps))
		return os_atomic_load_long(&mps->hold_elapsed_ms);
	return obs_source_media_get_time(mps->current_media_source);
}

static void mps_set_time(void *data, int64_t ms)
{
	struct media_playlist_source *mps = data;

	/* nothing to seek in a still (R-DIR-9) */
	if (hold_shown(mps))
		return;
	pl_player_set_time(&mps->player, ms);
}

static bool state_stopped(enum obs_media_state state)
{
	return state == OBS_MEDIA_STATE_STOPPED || state == OBS_MEDIA_STATE_ENDED || state == OBS_MEDIA_STATE_NONE;
}

/* Stopped by our own state, set when a request is made, or by the child's, set when it ran: the child applies
 * queued actions a tick or more later, and reports PLAYING or PAUSED even for media it ignored. A held still goes by
 * our own state alone, as the child ended at once (R-DIR-9), and so does a URL that was taken out (R-UP-87). */
static bool playback_stopped(struct media_playlist_source *mps, bool held)
{
	if (held || pl_player_url_out(&mps->player))
		return state_stopped(media_state(mps));
	return state_stopped(media_state(mps)) || state_stopped(obs_source_media_get_state(mps->current_media_source));
}

/* R-DIR-9: the hold is the source's playback while its load is the current one and the source is not stopped (the
 * flag itself is cleared by the next tick) */
static bool hold_shown(struct media_playlist_source *mps)
{
	return os_atomic_load_bool(&mps->hold_active) &&
	       pl_player_load_eligible(&mps->player, os_atomic_load_long(&mps->hold_epoch)) &&
	       !state_stopped(media_state(mps));
}

/* R-BEH-8: a load made now replaces an item whose picture is on screen: the source plays or is paused (a stop, clear,
 * failure or end that nothing followed took the picture away) and is shown somewhere. Read before the load sets the
 * state; the caller holds the list lock. */
static bool picture_on_screen(struct media_playlist_source *mps)
{
	return !state_stopped(media_state(mps)) && obs_source_showing(mps->source);
}

/* Whether the picture on screen stays until the next item has its own (R-BEH-8). An audio file has none, so the old
 * picture would stand for the whole second that a hold may last, with the new sound under it (R-UP-93). */
static bool holds_picture_for(struct media_playlist_source *mps, const struct media_file_data *next)
{
	return picture_on_screen(mps) && !pl_location_audio_only(next->path);
}

/* R-DIR-8: with an evicted item's copy current, Restart and Play from stopped start that item again rather than
 * the row's first item; true when it did */
static bool restart_playing_copy(struct media_playlist_source *mps)
{
	if (!mps->playing_copy_active || mps->actual_media != &mps->playing_copy)
		return false;
	pl_player_load(&mps->player, mps->playing_copy.path, mps->playing_copy.is_url,
		       item_is_still(&mps->playing_copy), holds_picture_for(mps, &mps->playing_copy));
	set_media_state(mps, OBS_MEDIA_STATE_PLAYING);
	cancel_resume(mps);
	mps->all_failed = false;
	mps->stopped_by_request = false;
	mps->play_on_show = false;
	return true;
}

/* Whether the current item can be loaded. In a folder row an item being rewritten is passed for the next one that
 * may be loaded, from the row's start if none follows (R-DIR-4); the index moves to it. */
static bool point_at_playable_item(struct media_playlist_source *mps)
{
	if (!mps->current_media)
		return false;
	if (!mps->current_media->is_folder)
		return true;
	size_t index = loadable_item(mps, mps->current_media, mps->current_folder_item_index, false);
	if (index == DARRAY_INVALID)
		index = loadable_item(mps, mps->current_media, 0, false);
	if (index == DARRAY_INVALID)
		return false;
	mps->current_folder_item_index = index;
	return true;
}

/* R-UP-42: a hotkey acts only while the source is shown somewhere (Program, a Studio Mode preview, a projector or
 * Properties), as the hotkeys of OBS's own Media Source do. A press that is passed over says so in the log, since
 * nothing on screen does (R-UX-6); the source toolbar and controllers act on a hidden source too. */
static bool hotkey_acts(struct media_playlist_source *mps, bool pressed, const char *what)
{
	if (!pressed)
		return false;
	if (obs_source_showing(mps->source))
		return true;
	obs_log(LOG_INFO, "hotkey %s ignored: '%s' is not shown (Program, Preview, a projector or Properties)", what,
		obs_source_get_name(mps->source));
	return false;
}

static void play_pause_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	struct media_playlist_source *mps = data;

	if (hotkey_acts(mps, pressed, "Play/Pause"))
		obs_source_media_play_pause(mps->source, media_state(mps) == OBS_MEDIA_STATE_PLAYING);
}

static void restart_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	struct media_playlist_source *mps = data;

	if (hotkey_acts(mps, pressed, "Restart"))
		obs_source_media_restart(mps->source);
}

static void stop_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	struct media_playlist_source *mps = data;

	if (hotkey_acts(mps, pressed, "Stop"))
		obs_source_media_stop(mps->source);
}

static void next_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	struct media_playlist_source *mps = data;

	if (hotkey_acts(mps, pressed, "Next"))
		obs_source_media_next(mps->source);
}

static void previous_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);

	struct media_playlist_source *mps = data;

	if (hotkey_acts(mps, pressed, "Previous"))
		obs_source_media_previous(mps->source);
}

static void mps_play_pause(void *data, bool pause)
{
	struct media_playlist_source *mps = data;

	pthread_mutex_lock(&mps->mutex);
	/* Play while stopped, ended or empty is a new load of the current item, as OBS's own media controls do with
	 * restart: the child ignores an unpause once stopped, and a new load may auto-advance again (R-BEH-6). A pause
	 * then would only make the child report PAUSED for media that cannot resume, so it is ignored. */
	/* read once: the hold can start between two reads */
	bool held = hold_shown(mps);
	/* a load that has not reached the child yet (just requested by an update, Play, Restart or Next): the child's
	 * state is still the old media's, so the source's own decides, and a pause is queued behind the load, which the
	 * player holds until the new media starts (R-UP-79) */
	bool loading = pl_player_load_pending(&mps->player) && !state_stopped(media_state(mps));
	bool stopped = !loading && playback_stopped(mps, held);
	if (!pause) {
		if (!stopped) {
			/* the child of a held still has ended: only the hold resumes (R-DIR-9) */
			if (!held)
				pl_player_play_pause(&mps->player, false);
			set_media_state(mps, OBS_MEDIA_STATE_PLAYING);
		} else if (restart_playing_copy(mps)) {
			os_atomic_set_bool(&mps->release_held, true);
		} else {
			const bool was_ended = media_state(mps) == OBS_MEDIA_STATE_ENDED;
			const long loads_before = loads_requested(mps);
			retry_failed_on_request(mps);
			if (point_at_playable_item(mps)) {
				/* Play from stopped or ended is a playback trigger: kept folder lists are published (R-DIR-11) */
				os_atomic_set_bool(&mps->release_held, true);
				update_media_source(mps, true);
				start_after_end_locked(mps, was_ended, loads_before);
			}
		}
	} else if (!stopped) {
		if (!held)
			pl_player_play_pause(&mps->player, true);
		set_media_state(mps, OBS_MEDIA_STATE_PAUSED);
	}
	pthread_mutex_unlock(&mps->mutex);
}

static void mps_restart(void *data)
{
	struct media_playlist_source *mps = data;

	/* a playback trigger: kept folder lists are published (R-DIR-11); video_tick asks the providers */
	os_atomic_set_bool(&mps->release_held, true);
	pthread_mutex_lock(&mps->mutex);
	const bool was_ended = media_state(mps) == OBS_MEDIA_STATE_ENDED;
	const long loads_before = loads_requested(mps);
	retry_failed_on_request(mps);
	/* RESTART is a new load (R-BEH-6); after the list ended, the current item is the first one, as upstream did.
	 * The loads set the PLAYING state; nothing playable leaves it as it was. */
	if (mps->restart_behavior == RESTART_BEHAVIOR_FIRST_FILE) {
		play_media_at_index(mps, 0, false, false);
		start_after_end_locked(mps, was_ended, loads_before);
	} else if (mps->restart_behavior == RESTART_BEHAVIOR_CURRENT_FILE) {
		if (!restart_playing_copy(mps) && point_at_playable_item(mps)) {
			update_media_source(mps, true);
			start_after_end_locked(mps, was_ended, loads_before);
		}
	}
	pthread_mutex_unlock(&mps->mutex);
}

static void mps_stop(void *data)
{
	struct media_playlist_source *mps = data;

	/* the stop withdraws the load's eligibility before the child sees it, so the ENDED that may follow does not
	 * advance (R-BEH-6) */
	pthread_mutex_lock(&mps->mutex);
	pl_player_stop(&mps->player);
	/* after the list ended, ENDED stays: under the list lock it means the end-of-list position holds, so a later
	 * snapshot keeps Play and Restart on item 1 (apply_snapshot); state_stopped counts it as stopped all the same */
	if (media_state(mps) != OBS_MEDIA_STATE_ENDED)
		set_media_state(mps, OBS_MEDIA_STATE_STOPPED);
	/* a user stop: a folder row that settles later does not start by itself (R-KEY-2), nor does a list change after
	 * everything failed (R-BEH-5), nor an edit of the current row (core/standstill.h) */
	cancel_resume(mps);
	/* the stop of a hide that asks for Next is no user stop: entries that may start later are still tried again once
	 * the source is back (R-UP-92) */
	if (!os_atomic_load_bool(&mps->next_from_hide))
		mps->all_failed = false;
	mps->stopped_by_request = true;
	mps->play_on_show = false;
	pthread_mutex_unlock(&mps->mutex);
}

/* Moves to the next item and queues its load, with the list lock held. Returns false when there is none: the end
 * of the list without loop, only empty folder rows ahead, or the shuffle used up. That answer is also the
 * end-of-list test for automatic advance (R-UP-63), so a folder row's remaining items and the shuffler count. */
static bool playlist_next_locked(struct media_playlist_source *mps)
{
	if (!get_total_file_count(mps))
		return false;

	if (mps->shuffle) {
		/* an item being rewritten is passed over, at most once round the list (R-DIR-4); a passed item comes again
		 * in a later round. With nothing loadable at all the shuffler is left alone. */
		bool any_loadable = false;
		for (size_t i = 0; i < mps->files.num && !any_loadable; i++)
			any_loadable = row_playable(mps, &mps->files.array[i]);
		if (!any_loadable)
			return false;
		struct media_file_data *next = NULL;
		for (size_t tries = get_total_file_count(mps); tries > 0 && !next; tries--) {
			if (!shuffler_has_next(&mps->shuffler))
				return false;
			next = shuffler_next(&mps->shuffler);
			if (!item_loadable(mps, next))
				next = NULL;
		}
		if (!next)
			return false;
		mps->actual_media = next;
		remember_item(mps, mps->actual_media);
		if (mps->actual_media->parent_id) {
			mps->current_media = mps->actual_media->parent;
			mps->current_folder_item_index = mps->actual_media->index;
		} else {
			mps->current_media = mps->actual_media;
			mps->current_folder_item_index = 0;
		}
		mps->current_media_index = mps->current_media->index;
		update_media_source(mps, true);
		mark_save_dirty(mps);
		return true;
	}

	/* R-DIR-8: after an evicted item, its row goes on with the first item of its new visible list */
	if (mps->playing_copy_active && mps->actual_media == &mps->playing_copy && mps->current_media->is_folder) {
		size_t first = loadable_item(mps, mps->current_media, 0, false);
		if (first != DARRAY_INVALID) {
			mps->current_folder_item_index = first;
			play_folder_item_at_index(mps, first);
			return true;
		}
	}
	if (mps->current_media->is_folder && mps->current_media->folder_items.num > 0 &&
	    mps->current_folder_item_index < mps->current_media->folder_items.num - 1) {
		size_t next_item = loadable_item(mps, mps->current_media, mps->current_folder_item_index + 1, false);
		if (next_item != DARRAY_INVALID) {
			mps->current_folder_item_index = next_item;
			play_folder_item_at_index(mps, mps->current_folder_item_index);
			return true;
		}
	}

	size_t next;
	if (mps->current_media_index < mps->files.num - 1) {
		next = mps->current_media_index + 1;
	} else if (mps->loop) {
		next = 0;
	} else {
		return false;
	}
	/* the index moves only to a playable row; with only empty folder rows ahead and loop off, the current item
	 * keeps playing, as at the end of the list */
	next = skip_empty_folder_rows(mps, next, false);
	if (next >= mps->files.num)
		return false;
	mps->current_media_index = next;
	play_media_at_index(mps, next, false, false);
	return true;
}

/* R-UP-88: the Next of a hide under "stop; play the next item when it returns", with the list lock held: it loads
 * what plays when the source is shown again. With nothing next (the last item without loop, or a list that had ended)
 * the child would keep its last clip and start it again by itself when it is shown (restart_on_activate,
 * obs-ffmpeg-source.c), under a source that says stopped. The list is over then, and coming back starts it again, as
 * it does under "stop; start again when it returns": the item Play would start is loaded. */
static void load_for_return_locked(struct media_playlist_source *mps)
{
	const bool was_ended = media_state(mps) == OBS_MEDIA_STATE_ENDED;
	if (!was_ended && playlist_next_locked(mps))
		return;
	/* no item, or none that may play (R-BEH-5): what is stopped or cleared stays so */
	if (nothing_playable(mps))
		return;
	if (!was_ended)
		end_reached_locked(mps);
	const long loads_before = loads_requested(mps);
	if (point_at_playable_item(mps)) {
		update_media_source(mps, true);
		remember_item(mps, mps->actual_media);
	} else {
		/* the first row has nothing to play any more: the first one that has */
		play_media_at_index(mps, 0, false, false);
	}
	start_after_end_locked(mps, true, loads_before);
}

static void mps_playlist_next(void *data)
{
	struct media_playlist_source *mps = data;
	const bool from_hide = os_atomic_exchange_bool(&mps->next_from_hide, false);

	pthread_mutex_lock(&mps->mutex);
	if (from_hide)
		load_for_return_locked(mps);
	else
		playlist_next_locked(mps);
	pthread_mutex_unlock(&mps->mutex);
}

static void mps_playlist_prev(void *data)
{
	struct media_playlist_source *mps = data;
	bool is_first_folder_item = false;

	pthread_mutex_lock(&mps->mutex);
	if (!get_total_file_count(mps))
		goto end;

	if (mps->shuffle) {
		/* an item being rewritten is passed; with nothing loadable back there, the shuffler stays where it was */
		size_t position = mps->shuffler.next;
		struct media_file_data *prev = NULL;
		for (size_t tries = get_total_file_count(mps); tries > 0 && !prev && shuffler_has_prev(&mps->shuffler);
		     tries--) {
			prev = shuffler_prev(&mps->shuffler);
			if (!item_loadable(mps, prev))
				prev = NULL;
		}
		if (!prev)
			mps->shuffler.next = position;
		if (prev) {
			mps->actual_media = prev;
			remember_item(mps, mps->actual_media);
			if (mps->actual_media->parent_id) {
				mps->current_media = mps->actual_media->parent;
				mps->current_folder_item_index = mps->actual_media->index;
			} else {
				mps->current_media = mps->actual_media;
				mps->current_folder_item_index = 0;
			}
			mps->current_media_index = mps->current_media->index;
			update_media_source(mps, true);
			mark_save_dirty(mps);
		}
		goto end;
	}

	if (mps->current_media->is_folder) {
		size_t prev_item =
			mps->current_folder_item_index > 0
				? loadable_item(mps, mps->current_media, mps->current_folder_item_index - 1, true)
				: DARRAY_INVALID;
		if (prev_item != DARRAY_INVALID) {
			mps->current_folder_item_index = prev_item;
			play_folder_item_at_index(mps, mps->current_folder_item_index);
			goto end;
		} else {
			is_first_folder_item = true;
		}
	}

	if (!mps->current_media->is_folder || is_first_folder_item) {
		size_t prev;
		if (mps->current_media_index > 0) {
			prev = mps->current_media_index - 1;
		} else if (mps->loop) {
			prev = mps->files.num - 1;
		} else {
			goto end;
		}
		prev = skip_empty_folder_rows(mps, prev, true);
		if (prev >= mps->files.num)
			goto end;
		mps->current_media_index = prev;
		/* a folder row is entered from its end, whichever row Previous leaves (R-UP-89) */
		play_media_at_index(mps, prev, true, true);
	}

end:
	pthread_mutex_unlock(&mps->mutex);
}

static void mps_activate(void *data)
{
	struct media_playlist_source *mps = data;
	pthread_mutex_lock(&mps->mutex);
	bool has_files = get_total_file_count(mps) > 0;
	pthread_mutex_unlock(&mps->mutex);
	if (!has_files)
		return;

	if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_RESTART) {
		obs_source_media_restart(mps->source);
	} else if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE) {
		/* a plain unpause, as upstream: a source the user stopped stays stopped when it is shown again. Our own
		 * state counts too, because the hide's pause may still be on its way to the child. */
		pthread_mutex_lock(&mps->mutex);
		if (mps->play_on_show) {
			/* the paused item went away while the source was hidden: there is nothing to unpause, so the item
			 * the position waits on plays (core/standstill.h) */
			mps->play_on_show = false;
			if (point_at_playable_item(mps)) {
				os_atomic_set_bool(&mps->release_held, true);
				update_media_source(mps, true);
			}
		} else if (mps->actual_media &&
			   (media_state(mps) == OBS_MEDIA_STATE_PAUSED ||
			    (!pl_player_url_out(&mps->player) &&
			     obs_source_media_get_state(mps->current_media_source) == OBS_MEDIA_STATE_PAUSED))) {
			/* only with an item loaded: after a clear the child still reports the state of the media it had. So
			 * it does for a URL that was taken out of it (R-UP-87): one the user stopped then stays stopped. */
			pl_player_play_pause(&mps->player, false);
			set_media_state(mps, OBS_MEDIA_STATE_PLAYING);
		}
		pthread_mutex_unlock(&mps->mutex);
	} else if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT) {
		// we only play next when the source is deactivated so we don't do anything here
		/* showing it is still a playback trigger for kept folder lists (R-DIR-11) */
		os_atomic_set_bool(&mps->release_held, true);
	}
}

static void mps_deactivate(void *data)
{
	struct media_playlist_source *mps = data;

	/* A hide-stop withdraws auto-advance now, in this tick and before video_tick looks for an end: the child's own
	 * deactivate stops its media and can report ENDED (obs-ffmpeg-source.c), while the stop below is a media action
	 * that runs at this source's next tick (R-BEH-6) */
	if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_RESTART) {
		pl_player_withdraw(&mps->player);
		obs_source_media_stop(mps->source);
	} else if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE) {
		obs_source_media_play_pause(mps->source, true);
	} else if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT) {
		pl_player_withdraw(&mps->player);
		/* media actions run in order at this source's next tick, so these are the first Stop and Next after the mark */
		os_atomic_set_bool(&mps->next_from_hide, true);
		obs_source_media_stop(mps->source);
		obs_source_media_next(mps->source);
	}
}

/* ------------------------------------------------------------------------- */
/* Folder rows and their providers (PLAN section 3.3). The callers hold the list lock unless a function says
 * otherwise. */

#define RESUME_WAIT_NS (30ULL * 1000000000ULL) /* R-KEY-2: how long a saved item still being written is waited for */

struct provider_start {
	char *row_uuid;
	char *location;
	enum pl_row_kind kind;
	uint64_t instance_id;
};

static void cancel_resume(struct media_playlist_source *mps)
{
	bfree(mps->resume.row_uuid);
	bfree(mps->resume.item_key);
	memset(&mps->resume, 0, sizeof(mps->resume));
}

static void start_resume(struct media_playlist_source *mps, const char *row_uuid, const char *item_key,
			 uint32_t item_occurrence, bool from_start)
{
	cancel_resume(mps);
	mps->resume.pending = true;
	mps->resume.from_start = from_start;
	mps->resume.row_uuid = bstrdup(row_uuid);
	mps->resume.item_key = item_key ? bstrdup(item_key) : NULL;
	mps->resume.item_occurrence = item_occurrence;
}

/* The folder row with this uuid, or NULL */
static struct media_file_data *folder_row(struct media_playlist_source *mps, const char *row_uuid, size_t *index)
{
	for (size_t i = 0; i < mps->files.num; i++) {
		struct media_file_data *row = &mps->files.array[i];
		if (row->is_folder && strcmp(row->id, row_uuid) == 0) {
			if (index)
				*index = i;
			return row;
		}
	}
	return NULL;
}

static bool key_pending(const struct media_file_data *row, const char *key)
{
	for (size_t i = 0; i < row->pending_count; i++) {
		if (strcmp(row->pending_keys[i], key) == 0)
			return true;
	}
	return false;
}

/* The item with exactly this key and occurrence, or DARRAY_INVALID: the playing item is that file or none */
static size_t exact_item_index(const struct media_file_data *row, const char *key, uint32_t occurrence)
{
	for (size_t i = 0; i < row->folder_items.num; i++) {
		const struct pl_entry *entry = row->folder_items.array[i].entry;
		if (entry && entry->occurrence == occurrence && strcmp(entry->key, key) == 0)
			return i;
	}
	return DARRAY_INVALID;
}

/* Frees the evicted item's copy (R-DIR-8); a pointer to it is cleared */
static void drop_playing_copy(struct media_playlist_source *mps)
{
	if (!mps->playing_copy_active)
		return;
	if (mps->actual_media == &mps->playing_copy)
		mps->actual_media = NULL;
	bfree(mps->playing_copy.filename);
	bfree(mps->playing_copy.path);
	bfree(mps->playing_copy.id);
	free_entry(mps->playing_copy.entry);
	memset(&mps->playing_copy, 0, sizeof(mps->playing_copy));
	mps->playing_copy_active = false;
}

/* R-DIR-8: the playing item left the visible list but is still a member; it plays on from the source's own copy,
 * which actual_media points at (no shuffler selection is made for it) */
static void keep_playing_copy(struct media_playlist_source *mps, const struct media_file_data *item,
			      struct media_file_data *row)
{
	struct media_file_data copy = {0};
	copy.path = bstrdup(item->path);
	copy.is_url = item->is_url;
	copy.filename = bstrdup(item->filename);
	copy.id = bstrdup(row->id);
	copy.parent = row;
	copy.parent_id = row->id;
	copy.index = item->index;
	if (item->entry) {
		copy.entry = bzalloc(sizeof(*copy.entry));
		pl_entry_copy(copy.entry, item->entry);
	}
	drop_playing_copy(mps);
	mps->playing_copy = copy;
	mps->playing_copy_active = true;
	mps->actual_media = &mps->playing_copy;
}

static void free_items(struct darray *array)
{
	DARRAY(struct media_file_data) items;
	items.da = *array;
	for (size_t i = 0; i < items.num; i++) {
		bfree(items.array[i].filename);
		bfree(items.array[i].path);
		bfree(items.array[i].id);
		free_entry(items.array[i].entry);
	}
	da_free(items);
	*array = items.da;
}

/* The row's items become the snapshot's visible entries, in display order (R-DIR-6, R-DIR-7), and its pending keys
 * the snapshot's */
static void install_items(struct media_file_data *row, const struct pl_snapshot *snapshot)
{
	DARRAY(struct media_file_data) items;
	da_init(items);
	da_reserve(items, snapshot->visible_count);
	for (size_t v = 0; v < snapshot->visible_count; v++) {
		const struct pl_entry *entry = &snapshot->entries[snapshot->visible[v]];
		struct media_file_data item = {0};
		item.path = bstrdup(entry->location);
		/* a playlist entry may be a URL: it loads as one, with the longer startup window (R-BEH-5) */
		item.is_url = strstr(entry->location, "://") != NULL;
		const char *name = entry->location;
		for (const char *c = entry->location; *c; c++) {
			if (*c == '/' || *c == '\\')
				name = c + 1;
		}
		item.filename = bstrdup(name);
		item.parent_id = row->id;
		item.index = v;
		item.entry = bzalloc(sizeof(*item.entry));
		pl_entry_copy(item.entry, entry);
		/* a rename is carried once, when the snapshot is applied */
		bfree(item.entry->previous_key);
		item.entry->previous_key = NULL;
		da_push_back(items, &item);
	}
	row->folder_items.da = items.da;

	for (size_t i = 0; i < row->pending_count; i++)
		bfree(row->pending_keys[i]);
	bfree(row->pending_keys);
	row->pending_keys = bmalloc((snapshot->pending_count ? snapshot->pending_count : 1) * sizeof(char *));
	for (size_t i = 0; i < snapshot->pending_count; i++)
		row->pending_keys[i] = bstrdup(snapshot->pending_keys[i]);
	row->pending_count = snapshot->pending_count;
}

/* R-DIR-8: before the shuffler matches old items with new ones, the old items take the keys they were renamed to,
 * all renames of the snapshot at once (a swap swaps); one a rename overwrote matches nothing. The remembered and
 * resume identities follow too. */
static void follow_renames(struct media_playlist_source *mps, struct media_file_data *row, struct darray *old_array,
			   const struct pl_snapshot *snapshot)
{
	DARRAY(struct media_file_data) old_items;
	old_items.da = *old_array;
	/* a shallow view: the rekey replaces (and frees) key strings, which go back into the items, an overwritten
	 * one as "" so it matches nothing */
	struct pl_entry *view = bmalloc((old_items.num ? old_items.num : 1) * sizeof(*view));
	for (size_t i = 0; i < old_items.num; i++)
		view[i] = *old_items.array[i].entry;
	pl_merge_rekey(view, old_items.num, snapshot->entries, snapshot->count);
	for (size_t i = 0; i < old_items.num; i++)
		old_items.array[i].entry->key = view[i].key ? view[i].key : bstrdup("");
	bfree(view);

	if (mps->current_media == row && mps->current_item_key) {
		struct pl_item_id id = {mps->current_item_key, mps->current_item_occurrence};
		if (pl_merge_follow_rename(&id, snapshot->entries, snapshot->count)) {
			char *key = bstrdup(id.key);
			bfree(mps->current_item_key);
			mps->current_item_key = key;
			mps->current_item_occurrence = id.occurrence;
		}
	}
	/* the evicted item playing from its copy follows its rename: same file, new key and path (R-DIR-8) */
	if (mps->playing_copy_active && mps->playing_copy.parent == row && mps->playing_copy.entry) {
		struct pl_entry *copy = mps->playing_copy.entry;
		for (size_t i = 0; i < snapshot->count; i++) {
			const struct pl_entry *renamed = &snapshot->entries[i];
			if (!renamed->previous_key || strcmp(renamed->previous_key, copy->key) != 0)
				continue;
			bfree(copy->key);
			copy->key = bstrdup(renamed->key);
			copy->occurrence = renamed->occurrence;
			bfree(mps->playing_copy.path);
			mps->playing_copy.path = bstrdup(renamed->location);
			break;
		}
	}
	if (mps->resume.pending && mps->resume.item_key && strcmp(mps->resume.row_uuid, row->id) == 0) {
		struct pl_item_id id = {mps->resume.item_key, mps->resume.item_occurrence};
		if (pl_merge_follow_rename(&id, snapshot->entries, snapshot->count)) {
			char *key = bstrdup(id.key);
			bfree(mps->resume.item_key);
			mps->resume.item_key = key;
			mps->resume.item_occurrence = id.occurrence;
		}
	}
}

/* R-DIR-8: the playing item left its row (deleted, moved away or filtered out). Playback moves to the first item
 * that followed it in the previous order and is still listed (with shuffle on, the shuffler's next), else on past
 * the row as at its end; with nothing to go on to, the child is cleared. */
static void move_past_removed(struct media_playlist_source *mps, struct media_file_data *row, size_t row_index,
			      const struct darray *old_array, size_t first_candidate)
{
	DARRAY(struct media_file_data) old_items;
	old_items.da = *old_array;
	if (!mps->shuffle) {
		for (size_t j = first_candidate; j < old_items.num; j++) {
			const struct pl_entry *entry = old_items.array[j].entry;
			size_t successor = exact_item_index(row, entry->key, entry->occurrence);
			if (successor != DARRAY_INVALID && item_loadable(mps, &row->folder_items.array[successor])) {
				obs_log(LOG_INFO, "row %zu: the playing item is gone; playing the one that followed it",
					row_index + 1);
				play_folder_item_at_index(mps, successor);
				return;
			}
		}
		/* as at the row's end */
		mps->current_folder_item_index = row->folder_items.num ? row->folder_items.num - 1 : 0;
	}
	obs_log(LOG_INFO, "row %zu: the playing item is gone; going on past it", row_index + 1);
	if (!playlist_next_locked(mps))
		clear_media_source(mps);
}

/* Plays the resume target in its settled row: the saved item, or with it still being written a wait of up to 30 s,
 * or else the row's first item, each fallback logged (R-KEY-2) */
static void resume_in_row(struct media_playlist_source *mps, struct media_file_data *row, size_t row_index)
{
	size_t found = mps->resume.item_key ? find_folder_item_index(&row->folder_items.da, mps->resume.item_key,
								     mps->resume.item_occurrence)
					    : DARRAY_INVALID;
	/* still being written, whether new or rewritten in place (then its old version is listed, but not loaded) */
	if (mps->resume.item_key && key_pending(row, mps->resume.item_key)) {
		if (!mps->resume.wait_until_ns) {
			mps->resume.wait_until_ns = os_gettime_ns() + RESUME_WAIT_NS;
			obs_log(LOG_INFO, "row %zu: the saved item is still being written; waiting up to 30 s for it",
				row_index + 1);
		}
		return;
	}
	if (found == DARRAY_INVALID) {
		if (mps->resume.item_key)
			obs_log(LOG_INFO, "row %zu: the saved item is not there; starting at the row's first item",
				row_index + 1);
		found = loadable_item(mps, row, 0, false);
		/* every item is being rewritten: the snapshot that admits one comes back here */
		if (found == DARRAY_INVALID)
			return;
	}
	set_current_media_index(mps, row_index);
	set_current_folder_item_index(mps, found);
	if (mps->shuffle)
		shuffler_select(&mps->shuffler, mps->actual_media);
	/* the load ends the resume */
	update_media_source(mps, true);
	mark_save_dirty(mps);
}

/* From the start, the saved row has nothing to play (it settled empty, or its folder is missing): the next row with
 * something to play starts, as for an empty folder row at startup (R-UP-33); with none yet, the first row that
 * settles with items does (R-KEY-2) */
static void resume_after_row(struct media_playlist_source *mps, size_t row_index)
{
	size_t num = mps->files.num;
	for (size_t step = 1; step <= num; step++) {
		size_t index = (row_index + step) % num;
		const struct media_file_data *candidate = &mps->files.array[index];
		if (row_playable(mps, candidate)) {
			obs_log(LOG_INFO, "row %zu has nothing to play; starting at row %zu", row_index + 1, index + 1);
			play_media_at_index(mps, index, false, false);
			return;
		}
	}
}

/* The resume target's row has nothing to play: it settled empty, its folder is missing, or it cannot be watched.
 * From the start it is passed over (R-UP-33); after an edit the child is cleared, as upstream (R-UP-78). */
static void resume_row_has_nothing(struct media_playlist_source *mps, size_t target_index)
{
	if (!mps->resume.from_start) {
		cancel_resume(mps);
		clear_media_source(mps);
		return;
	}
	mps->resume.row_unavailable = true;
	resume_after_row(mps, target_index);
}

/* After a snapshot of row (at row_index) was applied: settle the resume target if it waits on this row, or on a
 * row that had nothing to play */
static void settle_resume(struct media_playlist_source *mps, struct media_file_data *row, size_t row_index,
			  const struct pl_snapshot *snapshot)
{
	size_t target_index = 0;
	struct media_file_data *target = folder_row(mps, mps->resume.row_uuid, &target_index);
	if (!target) {
		cancel_resume(mps);
		return;
	}
	if (target == row) {
		bool settled = snapshot->initial_scan_complete;
		bool missing = !settled && snapshot->level == PL_STATUS_ERROR;
		if (settled && row->folder_items.num) {
			resume_in_row(mps, row, row_index);
			return;
		}
		if (!settled && !missing)
			return;
		resume_row_has_nothing(mps, target_index);
		return;
	}
	if (mps->resume.row_unavailable)
		resume_after_row(mps, target_index);
}

/* ---- rows whose kind only the disk can tell (R-LIST-1 rule 5) ---- */

/* The answer kept for this row and path, or NULL. The caller holds the list lock. */
static struct kind_answer *find_kind_answer(const struct media_playlist_source *mps, const char *row_uuid,
					    const char *path)
{
	for (size_t i = 0; i < mps->kind_answers.num; i++) {
		struct kind_answer *answer = &mps->kind_answers.array[i];
		if (strcmp(answer->row_uuid, row_uuid) == 0 && strcmp(answer->path, path) == 0)
			return answer;
	}
	return NULL;
}

/* The caller holds the list lock */
static void keep_kind_answer(struct media_playlist_source *mps, const char *row_uuid, const char *path, bool directory)
{
	if (find_kind_answer(mps, row_uuid, path))
		return;
	struct kind_answer answer = {bstrdup(row_uuid), bstrdup(path), directory, true};
	da_push_back(mps->kind_answers, &answer);
}

/* ---- asking again about a row that was "not a folder" (struct kind_answer) ---- */

struct kind_question {
	char *row_uuid;
	char *path;
	uint64_t instance_id;
};

static void apply_snapshot(void *owner, struct pl_snapshot *snapshot);

/* Under the list lock, in an update. Takes out the rechecks that have answered or whose row is gone or has another
 * path (their providers come back in retired_out, to be retired once the lock is released), and registers one for
 * each question that has none running (they come back in asked_out with their instance ids, to be created then).
 * Takes the questions' strings. */
static void reconcile_kind_rechecks(struct media_playlist_source *mps, const struct darray *rows_array,
				    struct darray *questions_array, struct darray *retired_out)
{
	DARRAY(struct media_file_data) rows;
	DARRAY(struct kind_question) questions;
	DARRAY(struct pl_provider *) retired;
	rows.da = *rows_array;
	questions.da = *questions_array;
	da_init(retired);

	for (size_t i = mps->kind_rechecks.num; i-- > 0;) {
		struct kind_recheck *check = &mps->kind_rechecks.array[i];
		bool wanted = false;
		for (size_t j = 0; j < rows.num && !wanted; j++)
			wanted = strcmp(rows.array[j].id, check->row_uuid) == 0 &&
				 strcmp(rows.array[j].path, check->path) == 0;
		if (wanted && !check->done)
			continue;
		if (check->provider)
			da_push_back(retired, &check->provider);
		bfree(check->row_uuid);
		bfree(check->path);
		da_erase(mps->kind_rechecks, i);
	}
	for (size_t i = questions.num; i-- > 0;) {
		struct kind_question *question = &questions.array[i];
		bool running = false;
		for (size_t j = 0; j < mps->kind_rechecks.num && !running; j++)
			running = strcmp(mps->kind_rechecks.array[j].row_uuid, question->row_uuid) == 0 &&
				  strcmp(mps->kind_rechecks.array[j].path, question->path) == 0;
		if (running) {
			bfree(question->row_uuid);
			bfree(question->path);
			da_erase(questions, i);
			continue;
		}
		question->instance_id = ++mps->last_instance_id;
		struct kind_recheck check = {question->instance_id, bstrdup(question->row_uuid),
					     bstrdup(question->path), NULL, false};
		da_push_back(mps->kind_rechecks, &check);
	}
	*questions_array = questions.da;
	*retired_out = retired.da;
}

/* With no lock held, after reconcile_kind_rechecks: retires what it took out and starts what it registered. Frees
 * both arrays. */
static void start_and_stop_kind_rechecks(struct media_playlist_source *mps, struct darray *questions_array,
					 struct darray *retired_array, const struct pl_container_options *options)
{
	DARRAY(struct kind_question) questions;
	DARRAY(struct pl_provider *) retired;
	questions.da = *questions_array;
	retired.da = *retired_array;
	for (size_t i = 0; i < retired.num; i++)
		pl_provider_request_stop(retired.array[i]);
	for (size_t i = 0; i < retired.num; i++)
		pl_provider_retire(retired.array[i]);
	da_free(retired);

	for (size_t i = 0; i < questions.num; i++) {
		struct kind_question *question = &questions.array[i];
		struct pl_provider *provider = pl_provider_create(PL_ROW_UNKNOWN, question->path, question->row_uuid,
								  question->instance_id, options, apply_snapshot, mps);
		bool stored = false;
		pthread_mutex_lock(&mps->mutex);
		for (size_t j = mps->kind_rechecks.num; j-- > 0;) {
			struct kind_recheck *check = &mps->kind_rechecks.array[j];
			if (check->instance_id != question->instance_id)
				continue;
			if (provider) {
				check->provider = provider;
				stored = true;
			} else {
				/* no worker to ask: the row stays a file row, and the next update asks again */
				bfree(check->row_uuid);
				bfree(check->path);
				da_erase(mps->kind_rechecks, j);
			}
		}
		pthread_mutex_unlock(&mps->mutex);
		if (provider && !stored)
			pl_provider_retire(provider);
		bfree(question->row_uuid);
		bfree(question->path);
	}
	da_free(questions);
	*questions_array = questions.da;
	*retired_array = retired.da;
}

/* The answer of a recheck, from apply_snapshot under the list lock: true when the row turned out to be a folder
 * after all, and the list has to be built again. The provider stays until the next update retires it (a publish
 * callback must not). */
static bool take_kind_recheck(struct media_playlist_source *mps, const struct pl_snapshot *snapshot)
{
	for (size_t i = 0; i < mps->kind_rechecks.num; i++) {
		struct kind_recheck *check = &mps->kind_rechecks.array[i];
		if (check->instance_id != snapshot->instance_id || check->done)
			continue;
		check->done = true;
		struct kind_answer *answer = find_kind_answer(mps, check->row_uuid, check->path);
		if (answer && !answer->directory && snapshot->probe == PL_PROBE_FOLDER) {
			answer->directory = true;
			answer->fresh = true;
			return true;
		}
		return false;
	}
	return false;
}

/* Drops the answers of rows that are gone or whose path changed (all of them with rows NULL). The caller holds the
 * list lock. */
static void prune_kind_answers(struct media_playlist_source *mps, const struct darray *rows_array)
{
	DARRAY(struct media_file_data) rows;
	if (rows_array)
		rows.da = *rows_array;
	else
		da_init(rows);
	for (size_t i = mps->kind_answers.num; i-- > 0;) {
		struct kind_answer *answer = &mps->kind_answers.array[i];
		bool used = false;
		for (size_t j = 0; j < rows.num && !used; j++)
			used = strcmp(rows.array[j].id, answer->row_uuid) == 0 &&
			       strcmp(rows.array[j].path, answer->path) == 0;
		if (used)
			continue;
		bfree(answer->row_uuid);
		bfree(answer->path);
		da_erase(mps->kind_answers, i);
	}
}

/* The publish callback (PLAN section 3.3), on the provider's worker: under the list lock the snapshot replaces the
 * row's items, unless it comes from an instance the row no longer expects (R-THR-2). The playing item keeps
 * playing, found by key and occurrence (R-DIR-8), and the shuffler follows (R-THR-4). */
static void apply_snapshot(void *owner, struct pl_snapshot *snapshot)
{
	struct media_playlist_source *mps = owner;
	pthread_mutex_lock(&mps->mutex);
	const struct row_provider *registration = NULL;
	for (size_t i = 0; i < mps->providers.num && !registration; i++) {
		if (mps->providers.array[i].instance_id == snapshot->instance_id)
			registration = &mps->providers.array[i];
	}
	size_t row_index = 0;
	struct media_file_data *row = registration ? folder_row(mps, registration->row_uuid, &row_index) : NULL;
	if (!row) {
		/* no row's provider: a file row's kind asked again, perhaps (struct kind_recheck) */
		bool became_folder = snapshot->probe != PL_PROBE_NONE && take_kind_recheck(mps, snapshot);
		pthread_mutex_unlock(&mps->mutex);
		pl_snapshot_free(snapshot);
		if (became_folder)
			obs_source_update(mps->source, NULL);
		return;
	}
	if (snapshot->probe != PL_PROBE_NONE) {
		/* the worker of a row of unknown kind has its answer: it is kept, and the list is built again with it. The
		 * update is only asked for here; libobs runs it at the source's next tick, as it runs an edit made in
		 * Properties. */
		bool asked = row->kind == PL_ROW_UNKNOWN;
		if (asked)
			keep_kind_answer(mps, row->id, row->path, snapshot->probe == PL_PROBE_FOLDER);
		pthread_mutex_unlock(&mps->mutex);
		pl_snapshot_free(snapshot);
		if (asked)
			obs_source_update(mps->source, NULL);
		return;
	}

	bool current_row = mps->current_media == row;
	/* the item loaded last, whatever the state (after the list ended it stays on the last item); it is followed by
	 * its own identity, which the renames below update */
	struct media_file_data *loaded = mps->actual_media && mps->actual_media->parent == row ? mps->actual_media
											       : NULL;
	/* where its successors start in the previous visible list: after it, or for an evicted item's copy, which is
	 * no longer in that list, at its start (R-DIR-8) */
	size_t first_successor = !loaded || loaded == &mps->playing_copy ? 0 : loaded->index + 1;

	DARRAY(struct media_file_data) old_items;
	old_items.da = row->folder_items.da;
	follow_renames(mps, row, &old_items.da, snapshot);
	install_items(row, snapshot);
	/* a listing settles the row (R-KEY-2), and so does a missing folder: it shows its error and is passed over
	 * until the folder comes back, rather than being waited for */
	if (snapshot->initial_scan_complete || snapshot->level == PL_STATUS_ERROR)
		row->awaiting = false;
	store_report(row, snapshot);
	set_parents(&mps->files.da);
	shuffler_update_files(&mps->shuffler, &mps->files.da);

	if (loaded) {
		size_t found = loaded->entry ? exact_item_index(row, loaded->entry->key, loaded->entry->occurrence)
					     : DARRAY_INVALID;
		bool evicted = false;
		if (found == DARRAY_INVALID && loaded->entry) {
			struct pl_item_id id = {loaded->entry->key, loaded->entry->occurrence};
			evicted = pl_merge_current_fate(snapshot->entries, snapshot->count, snapshot->visible,
							snapshot->visible_count, id, NULL) == PL_CURRENT_EVICTED;
		}
		/* read once for the branches below; under the list lock, ENDED means the end-of-list position holds */
		enum obs_media_state state = media_state(mps);
		bool playing_or_paused = state == OBS_MEDIA_STATE_PLAYING || state == OBS_MEDIA_STATE_PAUSED;
		if (found != DARRAY_INVALID) {
			mps->actual_media = &row->folder_items.array[found];
			/* after the list ended the position stays on the first row's first item (end_reached_locked), so Play
			 * and Restart start there */
			if (current_row && state != OBS_MEDIA_STATE_ENDED)
				mps->current_folder_item_index = found;
			/* back in the visible list: the copy is done with */
			drop_playing_copy(mps);
		} else if (evicted && current_row && playing_or_paused) {
			/* R-DIR-8: still a member, only left out by the mode (newest only or N): it plays to its end, then
			 * the row goes on with its first visible item */
			if (loaded != &mps->playing_copy) {
				obs_log(LOG_INFO,
					"row %zu: the playing item is no longer among the newest; it plays to its end",
					row_index + 1);
				keep_playing_copy(mps, loaded, row);
			}
			mps->current_folder_item_index = 0;
		} else {
			mps->actual_media = NULL;
			if (current_row && state == OBS_MEDIA_STATE_PLAYING) {
				move_past_removed(mps, row, row_index, &old_items.da, first_successor);
			} else if (current_row && state != OBS_MEDIA_STATE_ENDED) {
				/* stopped or paused: nothing starts by itself; Play goes on from the item that followed
				 * it, if that is still listed. After the list ended the position stays on the first row's
				 * first item (end_reached_locked), so Play and Restart start there. */
				mps->current_folder_item_index = 0;
				for (size_t j = first_successor; j < old_items.num; j++) {
					const struct pl_entry *entry = old_items.array[j].entry;
					size_t successor = exact_item_index(row, entry->key, entry->occurrence);
					if (successor != DARRAY_INVALID &&
					    item_loadable(mps, &row->folder_items.array[successor])) {
						mps->current_folder_item_index = successor;
						break;
					}
				}
				remember_item(mps, mps->current_folder_item_index < row->folder_items.num
							   ? &row->folder_items.array[mps->current_folder_item_index]
							   : NULL);
			}
			/* a paused item that is gone must not stay loaded: Play would resume it, with its sound and no
			 * picture, and its end would then skip the item the position is on. The child lets go of it, and
			 * Play loads from the position (core/standstill.h). */
			if (state == OBS_MEDIA_STATE_PAUSED) {
				obs_log(LOG_INFO,
					"row %zu: the paused item is gone; Play goes on from the one that followed",
					row_index + 1);
				park_position(mps, state, standstill(mps, state));
			}
			mark_save_dirty(mps);
			if (!mps->actual_media || mps->actual_media != &mps->playing_copy)
				drop_playing_copy(mps);
		}
	} else if (current_row && mps->current_item_key) {
		/* nothing of this row loaded: its position follows the remembered item */
		size_t found = find_folder_item_index(&row->folder_items.da, mps->current_item_key,
						      mps->current_item_occurrence);
		mps->current_folder_item_index = found != DARRAY_INVALID ? found : 0;
	}
	free_items(&old_items.da);

	if (mps->resume.pending)
		settle_resume(mps, row, row_index, snapshot);
	/* R-BEH-5: after everything failed, a listing with something that may play resumes playback */
	if (mps->all_failed && !nothing_playable(mps)) {
		size_t first = skip_empty_folder_rows(mps, 0, false);
		obs_log(LOG_INFO, "row %zu changed and has something to play; playing again", row_index + 1);
		play_media_at_index(mps, first, false, false);
	}
	/* the first items of a list that had none: the first row with something becomes the current one, without a
	 * load (with no current row, next and previous would have nothing to go from) */
	if (!mps->current_media && get_total_file_count(mps)) {
		size_t first = skip_empty_folder_rows(mps, 0, false);
		set_current_media_index(mps, first < mps->files.num ? first : 0);
		reset_folder_item_index(mps);
	}
	log_row_status(mps, row, row_index);
	/* the row's items or its status changed: what comes next, or the worst status, may have */
	mark_now_next_dirty(mps);
	mark_list_changed(mps);
	pthread_mutex_unlock(&mps->mutex);
	pl_snapshot_free(snapshot);
}

/* R-THR-3, under the list lock: the new list's folder rows keep their providers, and their items, while their uuid
 * and path are unchanged; a new folder row, or one whose path changed, gets a new instance id registered here, for
 * the caller to create once the lock is released; the providers of rows that are gone come back to be destroyed. A
 * change of include-subfolders re-creates every provider, and the rows keep their items until the new instances
 * publish (R-THR-4). */
static void reconcile_providers(struct media_playlist_source *mps, struct darray *new_rows_array,
				bool include_subfolders, struct darray *starts_out, struct darray *retired_out)
{
	DARRAY(struct media_file_data) new_rows;
	DARRAY(struct row_provider) kept;
	DARRAY(struct provider_start) starts;
	DARRAY(struct pl_provider *) retired;
	new_rows.da = *new_rows_array;
	da_init(kept);
	da_init(starts);
	da_init(retired);

	for (size_t i = 0; i < new_rows.num; i++) {
		struct media_file_data *row = &new_rows.array[i];
		if (!row->is_folder)
			continue;
		struct row_provider *same = NULL;
		for (size_t j = 0; j < mps->providers.num && !same; j++) {
			struct row_provider *candidate = &mps->providers.array[j];
			if (candidate->row_uuid && strcmp(candidate->row_uuid, row->id) == 0 &&
			    strcmp(candidate->location, row->path) == 0 && candidate->kind == row->kind)
				same = candidate;
		}
		struct row_provider entry;
		if (same) {
			entry = *same;
			memset(same, 0, sizeof(*same));
			/* the items move from the old row; pointers into them stay valid */
			struct media_file_data *old_row = folder_row(mps, row->id, NULL);
			if (old_row) {
				row->folder_items.da = old_row->folder_items.da;
				da_init(old_row->folder_items);
				row->awaiting = old_row->awaiting;
				row->awaiting_since_ns = old_row->awaiting_since_ns;
				row->pending_keys = old_row->pending_keys;
				row->pending_count = old_row->pending_count;
				old_row->pending_keys = NULL;
				old_row->pending_count = 0;
				row->report = old_row->report;
				memset(&old_row->report, 0, sizeof(old_row->report));
			}
			/* include-subfolders matters to folders only */
			if (row->kind == PL_ROW_FOLDER && entry.include_subfolders != include_subfolders) {
				if (entry.provider)
					da_push_back(retired, &entry.provider);
				entry.provider = NULL;
				entry.include_subfolders = include_subfolders;
				entry.instance_id = ++mps->last_instance_id;
			}
		} else {
			entry.row_uuid = bstrdup(row->id);
			entry.location = bstrdup(row->path);
			entry.kind = row->kind;
			entry.include_subfolders = include_subfolders;
			entry.instance_id = ++mps->last_instance_id;
			entry.provider = NULL;
		}
		if (!entry.provider) {
			struct provider_start start = {bstrdup(entry.row_uuid), bstrdup(entry.location), entry.kind,
						       entry.instance_id};
			da_push_back(starts, &start);
		}
		da_push_back(kept, &entry);
	}
	/* rows that are gone, or whose path changed */
	for (size_t j = 0; j < mps->providers.num; j++) {
		struct row_provider *gone = &mps->providers.array[j];
		if (gone->provider)
			da_push_back(retired, &gone->provider);
		bfree(gone->row_uuid);
		bfree(gone->location);
	}
	da_free(mps->providers);
	mps->providers.da = kept.da;
	*starts_out = starts.da;
	*retired_out = retired.da;
}

/* With no lock held: the retired providers are handed to the module's background thread, which joins them (this runs
 * on the graphics thread, which must not wait for a worker inside a call on a slow share), then the new ones are
 * created, each stored in its registration if that still expects it (R-THR-3) */
static void start_and_stop_providers(struct media_playlist_source *mps, struct darray *starts_array,
				     struct darray *retired_array, const struct pl_container_options *options)
{
	DARRAY(struct provider_start) starts;
	DARRAY(struct pl_provider *) retired;
	starts.da = *starts_array;
	retired.da = *retired_array;
	/* every one is asked to stop before any is cut off from this source */
	for (size_t i = 0; i < retired.num; i++)
		pl_provider_request_stop(retired.array[i]);
	for (size_t i = 0; i < retired.num; i++)
		pl_provider_retire(retired.array[i]);
	da_free(retired);

	for (size_t i = 0; i < starts.num; i++) {
		struct provider_start *start = &starts.array[i];
		struct pl_provider *provider = pl_provider_create(start->kind, start->location, start->row_uuid,
								  start->instance_id, options, apply_snapshot, mps);
		if (!provider) {
			/* a URL row's credentials and signed query stay out of the log */
			char *shown = pl_url_redacted(start->location);
			obs_log(LOG_ERROR,
				"row %s cannot be read: its worker could not be started; the row stays empty", shown);
			bfree(shown);
		}
		pthread_mutex_lock(&mps->mutex);
		size_t row_index = 0;
		struct media_file_data *row = provider ? NULL : folder_row(mps, start->row_uuid, &row_index);
		if (row) {
			/* never listed: not waited for, but passed over like a missing folder */
			row->awaiting = false;
			row->report.level = PL_STATUS_ERROR;
			bfree(row->report.message);
			row->report.message =
				bstrdup(row->kind == PL_ROW_FOLDER ? T_ROW_STATUS_NOT_WATCHED : T_ROW_STATUS_NOT_READ);
			log_row_status(mps, row, row_index);
			if (mps->resume.pending && strcmp(mps->resume.row_uuid, row->id) == 0)
				resume_row_has_nothing(mps, row_index);
		}
		bool stored = false;
		for (size_t j = 0; j < mps->providers.num && provider; j++) {
			if (mps->providers.array[j].instance_id == start->instance_id &&
			    !mps->providers.array[j].provider) {
				mps->providers.array[j].provider = provider;
				stored = true;
			}
		}
		pthread_mutex_unlock(&mps->mutex);
		if (provider && !stored)
			pl_provider_retire(provider);
		bfree(start->row_uuid);
		bfree(start->location);
	}
	da_free(starts);
	*starts_array = starts.da;
	*retired_array = retired.da;
}

/* The shared container options (R-LIST-3, PLAN section 3.4), each clamped to its range; extension_filter points
 * into settings */
static void read_container_options(obs_data_t *settings, struct pl_container_options *options)
{
	memset(options, 0, sizeof(*options));
	options->include_subfolders = obs_data_get_bool(settings, S_INCLUDE_SUBFOLDERS);
	options->extension_filter = obs_data_get_string(settings, S_EXTENSION_FILTER);
	long long sort = obs_data_get_int(settings, S_SORT_KEY);
	options->sort_key = sort == PL_SORT_LIST || sort == PL_SORT_NAME ? (enum pl_sort_key)sort : PL_SORT_DATE;
	options->sort_descending = obs_data_get_bool(settings, S_SORT_DESCENDING);
	long long mode = obs_data_get_int(settings, S_CONTAINER_MODE);
	options->mode = mode == PL_MODE_NEWEST_ONLY || mode == PL_MODE_NEWEST_N ? (enum pl_mode)mode : PL_MODE_FULL;
	long long newest = obs_data_get_int(settings, S_NEWEST_COUNT);
	options->newest_count = newest < 1 ? 1 : newest > 1000 ? 1000 : (uint32_t)newest;
	options->folder_check_enabled = obs_data_get_bool(settings, S_FOLDER_CHECK_ENABLED);
	long long interval = obs_data_get_int(settings, S_FOLDER_CHECK_INTERVAL);
	options->folder_check_interval_s = interval < 2 ? 2 : interval > 3600 ? 3600 : (uint32_t)interval;
	options->lock_list_at_start = obs_data_get_bool(settings, S_LOCK_LIST_AT_START);
	long long refresh = obs_data_get_int(settings, S_REMOTE_REFRESH);
	options->remote_refresh_s = refresh < 30 ? 30 : refresh > 86400 ? 86400 : (uint32_t)refresh;
}

/* Whether the running providers need these options (include-subfolders re-creates them instead) */
static bool container_options_changed(const struct media_playlist_source *mps,
				      const struct pl_container_options *options)
{
	const struct pl_container_options *kept = &mps->container_options;
	return !mps->container_filter || strcmp(mps->container_filter, options->extension_filter) != 0 ||
	       kept->sort_key != options->sort_key || kept->sort_descending != options->sort_descending ||
	       kept->mode != options->mode || kept->newest_count != options->newest_count ||
	       kept->folder_check_enabled != options->folder_check_enabled ||
	       kept->folder_check_interval_s != options->folder_check_interval_s ||
	       kept->lock_list_at_start != options->lock_list_at_start ||
	       kept->remote_refresh_s != options->remote_refresh_s;
}

static void keep_container_options(struct media_playlist_source *mps, const struct pl_container_options *options)
{
	bfree(mps->container_filter);
	mps->container_filter = bstrdup(options->extension_filter);
	mps->container_options = *options;
	mps->container_options.extension_filter = mps->container_filter;
}

static void mps_destroy(void *data)
{
	struct media_playlist_source *mps = data;

	/* the hotkeys first: libobs releases a source's hotkeys only after this function has returned, so a key pressed
	 * during the teardown, or after the free at its end, would call back into this source. Unregistering waits for a
	 * callback in flight (libobs calls hotkeys under the lock this takes). Only if they were registered: on the
	 * create error path the ids are still zero, which is some other hotkey's id. */
	if (mps->hotkeys_registered) {
		obs_hotkey_unregister(mps->play_pause_hotkey);
		obs_hotkey_unregister(mps->restart_hotkey);
		obs_hotkey_unregister(mps->stop_hotkey);
		obs_hotkey_unregister(mps->next_hotkey);
		obs_hotkey_unregister(mps->prev_hotkey);
	}

	/* R-THR-3: every provider first, so none publishes into a source being torn down; no lock is held, as a
	 * worker inside its publish waits for the list lock. All are asked to stop before any is waited for, and the
	 * wait here is only for a publish in flight: the workers are joined by the module's background thread, so a
	 * folder on a slow share holds up neither this source's teardown nor the ones after it. */
	for (size_t i = 0; i < mps->providers.num; i++)
		pl_provider_request_stop(mps->providers.array[i].provider);
	for (size_t i = 0; i < mps->providers.num; i++) {
		pl_provider_retire(mps->providers.array[i].provider);
		bfree(mps->providers.array[i].row_uuid);
		bfree(mps->providers.array[i].location);
	}
	da_free(mps->providers);
	for (size_t i = 0; i < mps->kind_rechecks.num; i++)
		pl_provider_request_stop(mps->kind_rechecks.array[i].provider);
	for (size_t i = 0; i < mps->kind_rechecks.num; i++) {
		pl_provider_retire(mps->kind_rechecks.array[i].provider);
		bfree(mps->kind_rechecks.array[i].row_uuid);
		bfree(mps->kind_rechecks.array[i].path);
	}
	da_free(mps->kind_rechecks);
	prune_kind_answers(mps, NULL);
	da_free(mps->kind_answers);
	cancel_resume(mps);
	bfree(mps->container_filter);
	clear_failures(mps);
	drop_playing_copy(mps);

	/* R-UP-70: stop the player thread, disconnect the child's handler and audio callback (both wait for a
	 * callback in flight), and only then release the child */
	pl_player_shutdown(&mps->player);
	if (mps->current_media_source) {
		signal_handler_t *sh = obs_source_get_signal_handler(mps->current_media_source);
		signal_handler_disconnect(sh, "media_ended", media_source_ended, mps);
		obs_source_remove_audio_capture_callback(mps->current_media_source, mps_audio_callback, mps);
	}
	obs_source_release(mps->current_media_source);
	if (mps->held_frame) {
		obs_enter_graphics();
		gs_texrender_destroy(mps->held_frame);
		obs_leave_graphics();
	}
	shuffler_destroy(&mps->shuffler);
	free_files(&mps->files.da);
	pl_audio_queue_free(&mps->audio);
	for (size_t i = 0; i < mps->missing_paths.num; i++)
		bfree(mps->missing_paths.array[i]);
	da_free(mps->missing_paths);
	if (mps->mutex_ready)
		pthread_mutex_destroy(&mps->mutex); /* not one whose init failed */
	pl_help_button_free(&mps->help);
	bfree(mps->current_item_key);
	bfree(mps->now_next_told);
	bfree(mps);
}

/* ---- what plays now and what comes next, for controllers and scripts (R-UX-11) ---- */

/* An operator needs both at a glance, and Properties is no place to look during a show. They are published three
 * ways, all from the same reading: the proc get_now_next on the source, the signal playlister_now_next on the
 * source when one of them or the worst row status changes, and through obs-websocket, where a controller such as a
 * Stream Deck plugin can ask (vendor request) and listen (vendor event); obs/vendor.c. Only names leave the plugin,
 * never paths: a path or an address can carry things that do not belong on a key or in a log. */
struct now_next {
	char *playing; /* "" when nothing is loaded */
	char *next;    /* "" when nothing follows, or when it is not decided yet */
	bool next_decided;
	enum pl_status_level level; /* the worst of the rows, as the Status block colors it */
	size_t row;                 /* the playing item's row, from 1; 0 when nothing is loaded */
	size_t item;                /* its place in a folder or playlist row, from 1; 0 for a file row */
	size_t items;               /* everything the list has to play */
};

static void free_now_next(struct now_next *reading)
{
	bfree(reading->playing);
	bfree(reading->next);
	memset(reading, 0, sizeof(*reading));
}

/* With no lock held */
static void read_now_next(struct media_playlist_source *mps, struct now_next *reading)
{
	memset(reading, 0, sizeof(*reading));
	struct dstr block = {0};
	pthread_mutex_lock(&mps->mutex);
	const struct media_file_data *playing = mps->actual_media;
	reading->playing = playing ? item_name(playing) : bstrdup("");
	if (playing && playing->parent) {
		reading->row = playing->parent->index + 1;
		/* an evicted item playing from its copy has no place in its row any more (R-DIR-8) */
		reading->item = playing == &mps->playing_copy ? 0 : playing->index + 1;
	} else if (playing) {
		reading->row = playing->index + 1;
	}
	bool undecided = false;
	const struct media_file_data *next = peek_next_locked(mps, &undecided);
	reading->next = next ? item_name(next) : bstrdup("");
	reading->next_decided = !undecided;
	reading->items = get_total_file_count(mps);
	reading->level = build_status_block(mps, &block, NULL);
	pthread_mutex_unlock(&mps->mutex);
	dstr_free(&block);
}

static const char *level_word(enum pl_status_level level)
{
	return level == PL_STATUS_ERROR ? "error" : level == PL_STATUS_WARNING ? "warning" : "ok";
}

static const char *state_word(enum obs_media_state state)
{
	switch (state) {
	case OBS_MEDIA_STATE_PLAYING:
		return "playing";
	case OBS_MEDIA_STATE_OPENING:
	case OBS_MEDIA_STATE_BUFFERING:
		return "opening";
	case OBS_MEDIA_STATE_PAUSED:
		return "paused";
	case OBS_MEDIA_STATE_STOPPED:
		return "stopped";
	case OBS_MEDIA_STATE_ENDED:
		return "ended";
	case OBS_MEDIA_STATE_ERROR:
		return "error";
	default:
		return "none";
	}
}

/* void get_now_next(out string playing, out string next, out bool next_decided, out string state, out string status,
 * out int row, out int item, out int items): README, "For controllers". Any thread. */
static void get_now_next_proc(void *data, calldata_t *cd)
{
	struct media_playlist_source *mps = data;
	struct now_next reading;
	read_now_next(mps, &reading);
	calldata_set_string(cd, "playing", reading.playing);
	calldata_set_string(cd, "next", reading.next);
	calldata_set_bool(cd, "next_decided", reading.next_decided);
	/* the source's own get_state, which takes the list lock: after read_now_next has let go of it */
	calldata_set_string(cd, "state", state_word(obs_source_media_get_state(mps->source)));
	calldata_set_string(cd, "status", level_word(reading.level));
	calldata_set_int(cd, "row", (long long)reading.row);
	calldata_set_int(cd, "item", (long long)reading.item);
	calldata_set_int(cd, "items", (long long)reading.items);
	free_now_next(&reading);
}

/* From video_tick, once something marked it (mark_now_next_dirty): tells the listeners, if what they were last told
 * no longer holds. No timer and no poll: the mark is set by the change itself, and the tick is where this source
 * does what must not be done under the list lock. */
static void tell_now_next(struct media_playlist_source *mps)
{
	struct now_next reading;
	read_now_next(mps, &reading);
	struct dstr told = {0};
	dstr_printf(&told, "%s\x1f%s\x1f%d\x1f%d", reading.playing, reading.next, (int)reading.next_decided,
		    (int)reading.level);
	bool changed = !mps->now_next_told || strcmp(mps->now_next_told, told.array) != 0;
	if (changed) {
		bfree(mps->now_next_told);
		mps->now_next_told = told.array;
		calldata_t cd = {0};
		calldata_set_ptr(&cd, "source", mps->source);
		calldata_set_string(&cd, "playing", reading.playing);
		calldata_set_string(&cd, "next", reading.next);
		calldata_set_bool(&cd, "next_decided", reading.next_decided);
		calldata_set_string(&cd, "status", level_word(reading.level));
		signal_handler_signal(obs_source_get_signal_handler(mps->source), "playlister_now_next", &cd);
		calldata_free(&cd);
		pl_vendor_now_next_changed(mps->source);
	} else {
		dstr_free(&told);
	}
	free_now_next(&reading);
}

/* The Playlist dock's reading of a source (dock-feed.h, R-DOCK) */

static struct media_playlist_source *dock_source_data(obs_source_t *source)
{
	return pl_dock_is_playlister(source) ? obs_obj_get_data(source) : NULL;
}

bool pl_dock_is_playlister(obs_source_t *source)
{
	const char *id = source ? obs_source_get_unversioned_id(source) : NULL;
	return id && strcmp(id, PL_SOURCE_ID) == 0;
}

long pl_dock_list_revision(obs_source_t *source)
{
	struct media_playlist_source *mps = dock_source_data(source);
	return mps ? os_atomic_load_long(&mps->list_revision) : -1;
}

/* The changes the providers hold while the list is frozen (R-DIR-11). The caller holds the list lock. */
static size_t waiting_changes(const struct media_playlist_source *mps)
{
	size_t waiting = 0;
	for (size_t i = 0; i < mps->providers.num; i++) {
		if (mps->providers.array[i].provider)
			waiting += pl_provider_held_changes(mps->providers.array[i].provider);
	}
	return waiting;
}

bool pl_dock_read_now(obs_source_t *source, bool with_status, struct pl_dock_now *now)
{
	memset(now, 0, sizeof(*now));
	struct media_playlist_source *mps = dock_source_data(source);
	if (!mps)
		return false;
	struct dstr block = {0};
	pthread_mutex_lock(&mps->mutex);
	/* as read_now_next reads them */
	const struct media_file_data *playing = mps->actual_media;
	now->playing = playing ? item_name(playing) : bstrdup("");
	if (playing && playing->parent) {
		now->playing_row = playing->parent->index + 1;
		now->playing_item = playing == &mps->playing_copy ? 0 : playing->index + 1;
	} else if (playing) {
		now->playing_row = playing->index + 1;
	}
	now->playing_evicted = playing && playing == &mps->playing_copy;
	bool undecided = false;
	const struct media_file_data *next = peek_next_locked(mps, &undecided);
	now->next = next ? item_name(next) : bstrdup("");
	now->next_decided = !undecided;
	if (next && next->parent) {
		now->next_row = next->parent->index + 1;
		now->next_item = next->index + 1;
	} else if (next) {
		now->next_row = next->index + 1;
	}
	now->loop = mps->loop;
	now->shuffle = mps->shuffle;
	now->waiting = waiting_changes(mps);
	if (with_status) {
		now->has_status = true;
		now->level = (enum pl_dock_level)build_status_block(mps, &block, NULL);
	}
	pthread_mutex_unlock(&mps->mutex);
	if (with_status)
		now->status = bstrdup(block.len && strcmp(block.array, " ") != 0 ? block.array : "");
	dstr_free(&block);
	return true;
}

static int compare_keys(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/* One raw line of the Play item list, as add_media_to_selection adds it. failed: the keys of the marks item_failed
 * counts, sorted, so a line's mark is found by a binary search, not by a scan of every mark. The caller holds the list
 * lock. */
static void dock_add_line(struct pl_dock_list *list, const struct media_file_data *data, const char **failed,
			  size_t failed_count)
{
	struct pl_dock_raw_line *line = &list->lines[list->count++];
	memset(line, 0, sizeof(*line));
	if (data->parent) {
		line->row_uuid = bstrdup(data->parent->id);
		line->occurrence = data->entry->occurrence;
		line->key = bstrdup(data->entry->key);
		line->row = data->parent->index + 1;
		line->item = data->index + 1;
	} else {
		line->row_uuid = bstrdup(data->id);
		line->row = data->index + 1;
	}
	if (data->entry && data->entry->title)
		line->title = bstrdup(data->entry->title);
	line->location = bstrdup(data->path);
	bool is_failed = false;
	if (failed_count) {
		char *key = failure_key(data);
		is_failed = bsearch(&key, failed, failed_count, sizeof(*failed), compare_keys) != NULL;
		bfree(key);
	}
	line->flags = (is_failed ? PL_DOCK_FAILED : 0u) | (item_pending(data) ? PL_DOCK_PENDING : 0u);
}

bool pl_dock_read_list(obs_source_t *source, struct pl_dock_list *list)
{
	memset(list, 0, sizeof(*list));
	struct media_playlist_source *mps = dock_source_data(source);
	if (!mps)
		return false;
	pthread_mutex_lock(&mps->mutex);
	size_t lines = 0;
	for (size_t i = 0; i < mps->files.num; i++) {
		const struct media_file_data *row = &mps->files.array[i];
		if (!row->is_folder) {
			lines++;
			continue;
		}
		for (size_t j = 0; j < row->folder_items.num; j++)
			lines += row->folder_items.array[j].entry != NULL;
	}
	list->lines = lines ? bzalloc(sizeof(*list->lines) * lines) : NULL;
	/* the marks find_failure counts: kept for good, or waiting to be tried again */
	const char **failed = mps->failed.num ? bmalloc(sizeof(*failed) * mps->failed.num) : NULL;
	size_t failed_count = 0;
	for (size_t i = 0; i < mps->failed.num; i++) {
		const struct failure_mark *mark = &mps->failed.array[i];
		if (mark->for_good || mark->retry.waiting)
			failed[failed_count++] = mark->key;
	}
	if (failed_count > 1)
		qsort(failed, failed_count, sizeof(*failed), compare_keys);
	for (size_t i = 0; i < mps->files.num; i++) {
		const struct media_file_data *row = &mps->files.array[i];
		if (!row->is_folder) {
			dock_add_line(list, row, failed, failed_count);
			continue;
		}
		/* a folder row has no line of its own, and an item without an entry none either (R-UP-66) */
		for (size_t j = 0; j < row->folder_items.num; j++) {
			if (row->folder_items.array[j].entry)
				dock_add_line(list, &row->folder_items.array[j], failed, failed_count);
		}
	}
	pthread_mutex_unlock(&mps->mutex);
	bfree((void *)failed);
	return true;
}

/* void play_item(string identity, out bool played, out bool stale): plays the item an identity names (R-UP-20), as
 * Play now does, without the Properties settings. stale: no item has that identity now; played false and stale false:
 * the item is there but is still being written. Any thread. */
static void play_item_proc(void *data, calldata_t *cd)
{
	struct media_playlist_source *mps = data;
	const char *identity = NULL;
	calldata_get_string(cd, "identity", &identity);
	bool played = false;
	bool stale = true;
	if (identity && *identity) {
		size_t media_index = 0;
		size_t folder_item_index = 0;
		pthread_mutex_lock(&mps->mutex);
		/* looked up and played under one hold of the lock, so the list cannot change between */
		stale = !find_selection(mps, identity, &media_index, &folder_item_index);
		if (!stale)
			played = select_index_locked(mps, media_index, folder_item_index);
		pthread_mutex_unlock(&mps->mutex);
	}
	calldata_set_bool(cd, "played", played);
	calldata_set_bool(cd, "stale", stale);
	if (stale)
		obs_log(LOG_INFO, "play_item: no item has that identity now; ignored");
	if (played)
		signal_media_next(mps);
}

/* void apply_waiting(out int waiting): what the Apply waiting changes button does (R-DIR-11), without Properties.
 * waiting is how many changes the providers held at the call; the request is made either way. Any thread. */
static void apply_waiting_proc(void *data, calldata_t *cd)
{
	struct media_playlist_source *mps = data;
	pthread_mutex_lock(&mps->mutex);
	size_t waiting = waiting_changes(mps);
	pthread_mutex_unlock(&mps->mutex);
	obs_log(LOG_INFO, "apply waiting changes: the folders and playlists apply the lists they kept (%zu waiting)",
		waiting);
	os_atomic_set_bool(&mps->release_held, true);
	calldata_set_int(cd, "waiting", (long long)waiting);
}

/* R-BEH-7: a size kept in one atomic, so width and height are read as a pair */
static long pack_size(struct pl_size size)
{
	return (long)(size.width << 16 | size.height);
}

static struct pl_size unpack_size(long packed)
{
	return (struct pl_size){(uint32_t)packed >> 16, (uint32_t)packed & 0xffff};
}

static void *mps_create(obs_data_t *settings, obs_source_t *source)
{
	struct media_playlist_source *mps = bzalloc(sizeof(*mps));

	mps->first_update = true;
	mps->source = source;
	/* R-BEH-7: the size saved with the source, so it has its box before it ever plays in this session */
	long long saved_width = obs_data_get_int(settings, S_LAST_WIDTH);
	long long saved_height = obs_data_get_int(settings, S_LAST_HEIGHT);
	if (saved_width > 0 && saved_width <= PL_SOURCE_SIZE_MAX && saved_height > 0 &&
	    saved_height <= PL_SOURCE_SIZE_MAX)
		mps->kept_size = pack_size((struct pl_size){(uint32_t)saved_width, (uint32_t)saved_height});

	shuffler_init(&mps->shuffler);

	/* before any callback that takes them is registered. The list lock holds a valid value before its init, because
	 * the error path destroys it; the audio queue frees nothing it did not set up; the Help state destroys only what
	 * it made (R-UX-24). */
	pthread_mutex_init_value(&mps->mutex);
	if (!pl_help_button_init(&mps->help, source))
		goto error;
	mps->mutex_ready = pthread_mutex_init(&mps->mutex, NULL) == 0;
	if (!mps->mutex_ready)
		goto error;
	/* R-UP-60: the channel count is known from the start, so no chunk is queued with zero planes. OBS changes it
	 * only on a restart, and creates sources only once its audio output exists. */
	if (!obs_get_audio()) {
		obs_log(LOG_ERROR, "OBS has no audio output; the source cannot be created");
		goto error;
	}
	if (!pl_audio_queue_init(&mps->audio, audio_output_get_channels(obs_get_audio())))
		goto error;

	/* Internal media source */
	obs_data_t *media_source_data = obs_data_create();
	obs_data_set_bool(media_source_data, "log_changes", false);
	mps->current_media_source =
		obs_source_create_private("ffmpeg_source", "current_media_source", media_source_data);
	obs_data_release(media_source_data);
	/* R-UP-86: the child is on no track of its own. Its sound reaches the mix only through this source, which the
	 * capture callback feeds and which has the fader, the mute and the tracks. OBS mixes a source that it meets twice
	 * in the active tree (a fade between two scenes that hold this one, two copies in a scene, a second canvas) straight
	 * into the output, the child included (obs-audio.c, push_audio_tree2). The callback gets the sound all the same. */
	obs_source_set_audio_mixers(mps->current_media_source, 0);
	obs_source_add_active_child(mps->source, mps->current_media_source);
	obs_source_add_audio_capture_callback(mps->current_media_source, mps_audio_callback, mps);

	signal_handler_t *sh_media_source = obs_source_get_signal_handler(mps->current_media_source);
	signal_handler_connect(sh_media_source, "media_ended", media_source_ended, mps);

	/* before the first update, which queues the first load, and before the hotkeys and the proc are registered: if
	 * it fails, the source is freed, and nothing registered with OBS may still point at it */
	if (!pl_player_start(&mps->player, mps->current_media_source))
		goto error;

	mps->play_pause_hotkey = obs_hotkey_register_source(source, "OBSPlaylister.PlayPause",
							    obs_module_text("PlayPause"), play_pause_hotkey, mps);

	mps->restart_hotkey = obs_hotkey_register_source(source, "OBSPlaylister.Restart", obs_module_text("Restart"),
							 restart_hotkey, mps);

	mps->stop_hotkey =
		obs_hotkey_register_source(source, "OBSPlaylister.Stop", obs_module_text("Stop"), stop_hotkey, mps);

	mps->next_hotkey = obs_hotkey_register_source(source, "OBSPlaylister.PlaylistNext",
						      obs_module_text("PlaylistNext"), next_hotkey, mps);

	mps->prev_hotkey = obs_hotkey_register_source(source, "OBSPlaylister.PlaylistPrev",
						      obs_module_text("PlaylistPrev"), previous_hotkey, mps);
	mps->hotkeys_registered = true;

	proc_handler_t *ph = obs_source_get_proc_handler(source);
	proc_handler_add(ph, "void select_index(int media_index, int folder_item_index)", select_index_proc, mps);
	proc_handler_add(
		ph,
		"void get_now_next(out string playing, out string next, out bool next_decided, out string state, "
		"out string status, out int row, out int item, out int items)",
		get_now_next_proc, mps);
	proc_handler_add(ph, "void play_item(string identity, out bool played, out bool stale)", play_item_proc, mps);
	proc_handler_add(ph, "void apply_waiting(out int waiting)", apply_waiting_proc, mps);
	signal_handler_add(obs_source_get_signal_handler(source),
			   "void playlister_now_next(ptr source, string playing, string next, bool next_decided, "
			   "string status)");

	obs_source_update(source, NULL);

	return mps;

error:
	mps_destroy(mps);
	return NULL;
}

/* R-BEH-8: draws the child's picture into the held frame, in the color space the source is being drawn in, the way
 * libobs draws a source into a texture for a filter (obs_source_process_filter_begin_with_color_space): premultiplied
 * alpha on a clear target. Graphics thread. */
static bool capture_child(void *param)
{
	struct media_playlist_source *mps = param;
	uint32_t cx = obs_source_get_width(mps->current_media_source);
	uint32_t cy = obs_source_get_height(mps->current_media_source);
	enum gs_color_space space = gs_get_color_space();
	enum gs_color_format format = gs_get_format_from_space(space);
	if (mps->held_frame && gs_texrender_get_format(mps->held_frame) != format) {
		gs_texrender_destroy(mps->held_frame);
		mps->held_frame = NULL;
	}
	if (!mps->held_frame)
		mps->held_frame = gs_texrender_create(format, GS_ZS_NONE);
	if (!mps->held_frame)
		return false;
	/* a texrender draws once until reset; a capture can follow another within one frame */
	gs_texrender_reset(mps->held_frame);
	if (!gs_texrender_begin_with_color_space(mps->held_frame, cx, cy, space))
		return false;
	struct vec4 clear_color;
	vec4_zero(&clear_color);
	gs_clear(GS_CLEAR_COLOR, &clear_color, 0.0f, 0);
	gs_ortho(0.0f, (float)cx, 0.0f, (float)cy, -100.0f, 100.0f);
	gs_blend_state_push();
	gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	obs_source_video_render(mps->current_media_source);
	gs_blend_state_pop();
	gs_texrender_end(mps->held_frame);
	mps->held_space = space;
	return true;
}

/* R-BEH-8: draws the held frame where the child would be drawn, converted to the current color space as libobs
 * converts an async frame (core/frame-hold.c), with premultiplied alpha as libobs draws a scene item's texture */
static void draw_held_frame(struct media_playlist_source *mps)
{
	gs_texture_t *texture = gs_texrender_get_texture(mps->held_frame);
	if (!texture)
		return;
	struct pl_hold_draw draw;
	pl_frame_hold_draw_choice(mps->held_space, gs_get_color_space(), gs_get_linear_srgb(), &draw);
	float multiplier = 1.0f;
	if (draw.multiplier == PL_HOLD_MULTIPLIER_TO_SCRGB)
		multiplier = obs_get_video_sdr_white_level() / 80.0f;
	else if (draw.multiplier == PL_HOLD_MULTIPLIER_FROM_SCRGB)
		multiplier = 80.0f / obs_get_video_sdr_white_level();

	const bool previous = gs_set_linear_srgb(draw.linear_srgb);
	gs_effect_t *effect = obs_get_base_effect(OBS_EFFECT_DEFAULT);
	gs_effect_set_float(gs_effect_get_param_by_name(effect, "multiplier"), multiplier);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	while (gs_effect_loop(effect, draw.tech))
		obs_source_draw(texture, 0, 0, 0, 0, false);
	gs_blend_state_pop();
	gs_set_linear_srgb(previous);
}

static void mps_video_render(void *data, gs_effect_t *effect)
{
	struct media_playlist_source *mps = data;
	/* only the check is locked; rendering the child must not hold the list lock. And a frame never waits for that
	 * lock: while a list change holds it (a snapshot of a large folder being installed), the answer of the last
	 * frame stands for this one. */
	if (pthread_mutex_trylock(&mps->mutex) == 0) {
		mps->render_has_media = mps->actual_media != NULL;
		pthread_mutex_unlock(&mps->mutex);
	}
	bool has_media = mps->render_has_media;

	/* R-BEH-8: the child has a picture while libobs has a frame of it to draw; it has none from the start of a new
	 * file until that file's first frame, and none after a stop or blank */
	/* taken in this order, before the input is built: a release raised before a request is never taken after it */
	bool release = pl_player_take_frame_release(&mps->player);
	bool capture_requested = pl_player_take_capture_request(&mps->player);
	struct pl_frame_hold_input input = {
		.release = release,
		.has_media = has_media,
		.capture_requested = capture_requested,
		.child_has_picture = obs_source_get_width(mps->current_media_source) &&
				     obs_source_get_height(mps->current_media_source),
		.applied_epoch = os_atomic_load_long(&mps->player.applied_epoch),
		.now_ms = (int64_t)(os_gettime_ns() / 1000000),
	};
	bool holding = pl_frame_hold_render(&mps->frame_hold, &input, capture_child, mps);
	if (input.capture_requested)
		pl_player_capture_answered(&mps->player);
	/* the texture is as big as the item (66 MB for 4K in 16-bit float): kept only while a hold lasts */
	if (!holding && mps->held_frame) {
		gs_texrender_destroy(mps->held_frame);
		mps->held_frame = NULL;
	}

	if (holding) {
		draw_held_frame(mps);
	} else if (has_media) {
		obs_source_video_render(mps->current_media_source);
	} else {
		obs_source_video_render(NULL);
	}

	UNUSED_PARAMETER(effect);
}

/* R-UP-91: without an answer OBS takes the source for SDR and cuts an HDR item down to it before any filter or the
 * canvas sees it. The child knows its item's space; a held frame keeps the one it was captured in. Graphics thread,
 * like video_render. */
static enum gs_color_space mps_get_color_space(void *data, size_t count, const enum gs_color_space *preferred_spaces)
{
	struct media_playlist_source *mps = data;
	if (!mps->frame_hold.holding || !mps->held_frame)
		return obs_source_get_color_space(mps->current_media_source, count, preferred_spaces);
	/* as libobs answers for an async source: its own space, or the last of the caller's when it is none of them */
	enum gs_color_space space = mps->held_space;
	for (size_t i = 0; i < count; i++) {
		space = preferred_spaces[i];
		if (space == mps->held_space)
			break;
	}
	return space;
}

/* A still ends at once by nature (R-DIR-9) */
static bool item_is_still(const struct media_file_data *item)
{
	if (!item)
		return false;
	if (item->entry)
		return item->entry->kind == PL_ENTRY_STILL;
	return pl_location_kind(item->path) == PL_ENTRY_STILL;
}

/* Nothing in the list may play now (everything failed, is being rewritten, or is an empty or awaiting row) */
static bool nothing_playable(struct media_playlist_source *mps)
{
	for (size_t i = 0; i < mps->files.num; i++) {
		if (row_playable(mps, &mps->files.array[i]))
			return false;
	}
	return true;
}

/* R-BEH-5: the loaded entry did not play. It is logged, marked and skipped; when nothing is left that may play, auto-
 * advance stops and the child is cleared instead of cycling through a broken list. Called from video_tick with no
 * lock held. */
static void skip_failed_load(struct media_playlist_source *mps, long epoch, bool ended)
{
	pthread_mutex_lock(&mps->mutex);
	/* a snapshot apply or a stop may have replaced the load since it was judged: then it is no longer ours */
	if (!pl_player_load_eligible(&mps->player, epoch)) {
		pthread_mutex_unlock(&mps->mutex);
		return;
	}
	if (mps->actual_media) {
		pl_player_log_location(LOG_WARNING,
				       ended ? "skipped, as it ended before playing:"
					     : "skipped, as it did not start playing within its startup window:",
				       mps->actual_media->path);
		mark_failed(mps, mps->actual_media, ended);
	}
	/* its end, if it ended, belongs to this failure, not to a normal advance */
	pl_load_tracker_withdraw(&mps->player.tracker);
	bool moved = playlist_next_locked(mps);
	bool stopped = false;
	if (!moved && nothing_playable(mps)) {
		obs_log(LOG_WARNING,
			"nothing in the list could be played; stopped until the list changes, Play is pressed or, with Loop, an item that may start later is due again");
		clear_media_source(mps);
		mps->all_failed = true;
		stopped = true;
	} else if (!moved) {
		/* the end of the list: a load that timed out may still start later (OBS retries a URL by itself), so the
		 * child is stopped rather than left to play under an ended source */
		pl_player_stop(&mps->player);
		end_reached_locked(mps);
	}
	pthread_mutex_unlock(&mps->mutex);
	if (moved)
		signal_media_next(mps);
	else if (!stopped)
		obs_source_media_ended(mps->source);
}

/* Whether the source plays what it has now: it is on air, or plays on while it is not */
static bool plays_now(const struct media_playlist_source *mps)
{
	return obs_source_active(mps->source) ||
	       (mps->visibility_behavior == VISIBILITY_BEHAVIOR_ALWAYS_PLAY && !mps->close_when_inactive);
}

#define RETRY_CHECK_MS 1000

/* R-UP-92: entries that did not start but may later get their turn again once their wait is over. When everything had
 * failed, playback starts again with them by itself, but only where it would have gone on by itself: with Loop, and
 * while the source plays (a stop by the user clears all_failed, so it is no such case). Until then their waits last. */
static void tend_retries(struct media_playlist_source *mps)
{
	int64_t now_ms = (int64_t)(os_gettime_ns() / 1000000);
	if (now_ms - mps->last_retry_check_ms < RETRY_CHECK_MS)
		return;
	const bool playing_now = plays_now(mps);
	/* the graphics thread does not wait for the list lock for this; the next tick asks again */
	if (pthread_mutex_trylock(&mps->mutex) != 0)
		return;
	mps->last_retry_check_ms = now_ms;
	const bool waits_end = !mps->all_failed || (mps->loop && playing_now);
	bool any = false;
	for (size_t i = 0; waits_end && i < mps->failed.num; i++)
		any |= pl_retry_end_wait(&mps->failed.array[i].retry, now_ms);
	if (any) {
		mark_now_next_dirty(mps);
		mark_list_changed(mps);
	}
	if (any && mps->all_failed && !nothing_playable(mps)) {
		obs_log(LOG_INFO, "trying again the entries whose wait is over");
		play_media_at_index(mps, skip_empty_folder_rows(mps, 0, false), false, false);
	}
	pthread_mutex_unlock(&mps->mutex);
}

/* Play or Restart when nothing may play because everything failed: the user asks, so the failed entries are tried
 * again (R-BEH-5) */
static void retry_failed_on_request(struct media_playlist_source *mps)
{
	if (mps->failed.num && nothing_playable(mps)) {
		obs_log(LOG_INFO, "trying the entries that failed to play again");
		clear_failures(mps);
	}
}

/* R-BEH-5: judges the startup of the load that applied last, before its end is consumed. Evidence is progress only:
 * the media time past 0, or audio after the load; the window runs while the source plays and is active, or plays
 * hidden (Always play without close-when-inactive). */
static void judge_startup(struct media_playlist_source *mps)
{
	long applied = os_atomic_load_long(&mps->player.applied_epoch);
	int64_t now_ms = (int64_t)(os_gettime_ns() / 1000000);
	if (applied && applied != mps->startup.epoch) {
		pthread_mutex_lock(&mps->mutex);
		const struct media_file_data *loaded = mps->actual_media;
		bool long_window = loaded && pl_startup_is_slow(loaded->path, loaded->is_url, pl_path_on_network_drive);
		bool still = item_is_still(loaded);
		pthread_mutex_unlock(&mps->mutex);
		pl_startup_begin(&mps->startup, applied, long_window, still, now_ms);
	}
	if (!mps->startup.epoch || mps->startup.settled)
		return;
	/* stopped, cleared, hidden or replaced: not judged */
	if (!pl_player_load_eligible(&mps->player, mps->startup.epoch)) {
		mps->startup.settled = true;
		return;
	}
	struct pl_startup_evidence evidence = {
		.media_time = obs_source_media_get_time(mps->current_media_source),
		.audio = os_atomic_load_long(&mps->player.audio_epoch) == mps->startup.epoch,
		.ended = pl_player_load_ended(&mps->player, mps->startup.epoch),
		.may_advance = media_state(mps) == OBS_MEDIA_STATE_PLAYING && plays_now(mps),
	};
	enum pl_startup_verdict verdict = pl_startup_evaluate(&mps->startup, &evidence, now_ms);
	if (verdict == PL_STARTUP_FAILED) {
		/* a still fails only by its window, whether or not it ended */
		skip_failed_load(mps, mps->startup.epoch, evidence.ended && !mps->startup.still);
		return;
	}
	if (verdict != PL_STARTUP_SUCCEEDED)
		return;
	pthread_mutex_lock(&mps->mutex);
	if (pl_player_load_eligible(&mps->player, mps->startup.epoch))
		unmark(mps, mps->actual_media);
	pthread_mutex_unlock(&mps->mutex);
	if (mps->startup.still) {
		/* R-DIR-9: the still is on screen; it is held for the still duration */
		os_atomic_set_long(&mps->hold_epoch, mps->startup.epoch);
		mps->hold_last_ms = now_ms;
		os_atomic_set_long(&mps->hold_elapsed_ms, 0);
		os_atomic_set_long(&mps->hold_duration_ms, mps->still_duration_ms);
		os_atomic_set_bool(&mps->hold_active, true);
	}
}

/* The held still's time is up: playback moves on as after an end, and at the end of the list the child is stopped,
 * which takes the still off the screen as a media file's end does. With no lock held. */
static void advance_after_hold(struct media_playlist_source *mps, long epoch)
{
	pthread_mutex_lock(&mps->mutex);
	/* a stop, next or selection may have come since the hold ran out: then the advance is not ours to make */
	if (!pl_player_load_eligible(&mps->player, epoch)) {
		pthread_mutex_unlock(&mps->mutex);
		return;
	}
	/* the child's end, kept waiting during the hold, belongs to this advance */
	pl_load_tracker_withdraw(&mps->player.tracker);
	bool moved = playlist_next_locked(mps);
	if (!moved) {
		pl_player_stop(&mps->player);
		end_reached_locked(mps);
	}
	pthread_mutex_unlock(&mps->mutex);
	if (moved)
		signal_media_next(mps);
	else
		obs_source_media_ended(mps->source);
}

/* R-DIR-9: the hold runs while the source plays; a pause freezes it (a hide does too under Pause/unpause), and a stop,
 * clear, hide that stops, or any new load ends it */
static void tend_still_hold(struct media_playlist_source *mps)
{
	if (!os_atomic_load_bool(&mps->hold_active))
		return;
	long epoch = os_atomic_load_long(&mps->hold_epoch);
	if (!pl_player_load_eligible(&mps->player, epoch)) {
		os_atomic_set_bool(&mps->hold_active, false);
		return;
	}
	int64_t now_ms = (int64_t)(os_gettime_ns() / 1000000);
	int64_t step = now_ms > mps->hold_last_ms ? now_ms - mps->hold_last_ms : 0;
	mps->hold_last_ms = now_ms;
	if (media_state(mps) != OBS_MEDIA_STATE_PLAYING)
		return;
	long elapsed = os_atomic_load_long(&mps->hold_elapsed_ms) + (long)step;
	long duration = os_atomic_load_long(&mps->hold_duration_ms);
	os_atomic_set_long(&mps->hold_elapsed_ms, elapsed < duration ? elapsed : duration);
	if (elapsed >= duration) {
		os_atomic_set_bool(&mps->hold_active, false);
		advance_after_hold(mps, epoch);
	}
}

/* An end waits while the load it may belong to is not judged yet: the newest load before its startup began (its end
 * can come before the player records it), or a still before its progress or window decides (a still ends at once,
 * and a corrupt one must fail rather than advance at tick rate) */
static bool end_waits_for_startup(struct media_playlist_source *mps)
{
	if (os_atomic_load_long(&mps->player.tracker.load_epoch) != mps->startup.epoch)
		return true;
	/* a held still's end waits for the hold (R-DIR-9) */
	if (os_atomic_load_bool(&mps->hold_active))
		return true;
	return mps->startup.epoch && !mps->startup.settled && mps->startup.still;
}

/* R-BEH-8: a source that is not shown draws nothing, so a held frame would only use memory (66 MB for 4K in 16-bit
 * float) until it is shown again; it is let go and its texture freed. Graphics thread, like video_render. */
static void let_go_of_hidden_frame(struct media_playlist_source *mps)
{
	if (obs_source_showing(mps->source) || (!mps->frame_hold.holding && !mps->held_frame))
		return;
	pl_frame_hold_release(&mps->frame_hold);
	if (mps->held_frame) {
		obs_enter_graphics();
		gs_texrender_destroy(mps->held_frame);
		obs_leave_graphics();
		mps->held_frame = NULL;
	}
}

static void mps_video_tick(void *data, float seconds)
{
	struct media_playlist_source *mps = data;
	UNUSED_PARAMETER(seconds);

	/* R-UP-60: every field is set, the planes past the channel count are NULL, and each chunk comes out of the
	 * queue whole even where it wraps around the end of a ring buffer */
	const struct audio_output_info *aoi = audio_output_get_info(obs_get_audio());
	if (aoi) {
		struct obs_source_audio audio = {0};
		audio.format = aoi->format;
		audio.samples_per_sec = aoi->samples_per_sec;
		audio.speakers = aoi->speakers;
		while (pl_audio_queue_pop(&mps->audio, audio.data, &audio.frames, &audio.timestamp))
			obs_source_output_audio(mps->source, &audio);
	}

	judge_startup(mps);
	tend_retries(mps);
	tend_still_hold(mps);
	let_go_of_hidden_frame(mps);

	/* Automatic advance is decided here, from the end the child recorded, and executed by the player thread, so
	 * nothing recurses on the media thread and the graphics thread never waits on a load (R-THR-1). Next runs
	 * directly rather than as a queued media action, so a stop queued meanwhile still comes after it; the
	 * parent's next and ended signals are raised with no plugin lock held. */
	if (os_atomic_load_long(&mps->player.tracker.ended_epoch) != 0 && !end_waits_for_startup(mps)) {
		/* the end is taken and acted on under the list lock, so a selection made meanwhile either withdraws it
		 * first or comes after the advance, or after the end of the list; never both */
		pthread_mutex_lock(&mps->mutex);
		bool ended = pl_player_take_end(&mps->player);
		bool moved = ended && playlist_next_locked(mps);
		if (ended && !moved) {
			/* the child keeps its last frame at its end for a seamless cut (R-BEH-8); none follows */
			pl_player_blank(&mps->player);
			end_reached_locked(mps);
		} else if (!ended && state_stopped(media_state(mps)) && !pl_player_load_pending(&mps->player)) {
			/* R-BEH-8: an end that does not count while nothing plays, for example the child replaying its file by
			 * itself when shown again under Stop/play next with nothing next: nothing follows, so its last frame
			 * comes off the screen. Not while a load is pending, which keeps the frame for the cut. */
			pl_player_blank(&mps->player);
		}
		pthread_mutex_unlock(&mps->mutex);
		if (moved) {
			signal_media_next(mps);
		} else if (ended) {
			obs_source_media_ended(mps->source);
		}
	}

	/* R-KEY-2: a saved item still being written is waited for 30 s at most, then the row starts at its first item */
	if (mps->resume.wait_until_ns && os_gettime_ns() >= mps->resume.wait_until_ns) {
		pthread_mutex_lock(&mps->mutex);
		size_t row_index = 0;
		struct media_file_data *row = mps->resume.pending && mps->resume.wait_until_ns &&
							      os_gettime_ns() >= mps->resume.wait_until_ns
						      ? folder_row(mps, mps->resume.row_uuid, &row_index)
						      : NULL;
		if (row) {
			obs_log(LOG_INFO,
				"row %zu: the saved item did not finish writing within 30 s; starting at the row's first item",
				row_index + 1);
			bfree(mps->resume.item_key);
			mps->resume.item_key = NULL;
			mps->resume.wait_until_ns = 0;
			if (row->folder_items.num)
				resume_in_row(mps, row, row_index);
		}
		pthread_mutex_unlock(&mps->mutex);
	}

	/* R-DIR-11: after a playback trigger, every provider publishes the list it kept; release only sets a request,
	 * and providers change only in update and destroy, neither of which runs during a tick */
	if (os_atomic_load_bool(&mps->release_held)) {
		os_atomic_set_bool(&mps->release_held, false);
		pthread_mutex_lock(&mps->mutex);
		for (size_t i = 0; i < mps->providers.num; i++) {
			if (mps->providers.array[i].provider)
				pl_provider_release_held(mps->providers.array[i].provider);
		}
		pthread_mutex_unlock(&mps->mutex);
	}

	/* R-UX-11: what plays now and next, told to whoever listens when it changed; no plugin lock held */
	if (os_atomic_load_bool(&mps->now_next_dirty)) {
		os_atomic_set_bool(&mps->now_next_dirty, false);
		tell_now_next(mps);
	}

	/* the resume point, at most once a second and with no plugin lock held (R-UP-43, R-UP-62) */
	if (os_atomic_load_bool(&mps->save_dirty)) {
		uint64_t now = os_gettime_ns();
		if (now - mps->last_save_ns >= 1000000000ULL) {
			os_atomic_set_bool(&mps->save_dirty, false);
			mps->last_save_ns = now;
			obs_source_save(mps->source);
		}
	}
}

static void mps_enum_sources(void *data, obs_source_enum_proc_t cb, void *param)
{
	struct media_playlist_source *mps = data;

	/* no lock: the child pointer never changes after create, and libobs calls this with its own locks held
	 * (R-UP-72) */
	cb(mps->source, mps->current_media_source, param);
}

/* R-BEH-7: the child's size while it has one, which is also kept; else the kept size, else the canvas while the list
 * has rows, so a source outside the live scene is a box that can be placed (R-UP-81). No list lock (R-UP-72). */
static struct pl_size reported_size(struct media_playlist_source *mps)
{
	struct pl_size child = {obs_source_get_width(mps->current_media_source),
				obs_source_get_height(mps->current_media_source)};
	if (pl_size_known(child))
		os_atomic_set_long(&mps->kept_size, pack_size(child));
	struct pl_size canvas = {0, 0};
	struct obs_video_info ovi;
	if (obs_get_video_info(&ovi))
		canvas = (struct pl_size){ovi.base_width, ovi.base_height};
	return pl_source_size(child, unpack_size(os_atomic_load_long(&mps->kept_size)), canvas,
			      os_atomic_load_long(&mps->row_count) > 0);
}

static uint32_t mps_width(void *data)
{
	return reported_size(data).width;
}

static uint32_t mps_height(void *data)
{
	return reported_size(data).height;
}

static void mps_defaults(obs_data_t *settings)
{
	obs_data_set_default_bool(settings, S_LOOP, true);
	obs_data_set_default_bool(settings, S_SHUFFLE, false);
	obs_data_set_default_int(settings, S_VISIBILITY_BEHAVIOR, VISIBILITY_BEHAVIOR_STOP_RESTART);
	obs_data_set_default_int(settings, S_RESTART_BEHAVIOR, RESTART_BEHAVIOR_CURRENT_FILE);
	obs_data_set_default_string(settings, S_CURRENT_FILE_NAME, " ");
	obs_data_set_default_string(settings, S_NEXT_FILE_NAME, " ");
	obs_data_set_default_bool(settings, S_SHOW_ADVANCED, false);
	/* No File Selected (R-UP-65); upstream left it empty */
	obs_data_set_default_string(settings, S_SELECT_FILE, "0");
	obs_data_set_default_int(settings, S_SPEED, 100);
	/* GPU decoding by default (operator decision D-11); upstream left it off */
	obs_data_set_default_bool(settings, S_FFMPEG_HW_DECODE, true);

	/* Phase 2 (PLAN section 3.4). A missing schema_version means 0, so upstream and Phase 1 settings migrate
	 * (R-LIST-4). The container options take effect with the folder provider (step 5) and appear in Properties
	 * in step 7. */
	obs_data_set_default_int(settings, S_SCHEMA_VERSION, 0);
	obs_data_set_default_string(settings, S_CURRENT_ROW_UUID, "");
	obs_data_set_default_string(settings, S_CURRENT_ITEM_KEY, "");
	obs_data_set_default_int(settings, S_CURRENT_ITEM_OCCURRENCE, 1);
	obs_data_set_default_bool(settings, S_INCLUDE_SUBFOLDERS, false);
	obs_data_set_default_string(settings, S_EXTENSION_FILTER, PL_FILTER_DEFAULT);
	/* oldest first, as the Directory Sorter script played a folder. It stays the default: a playlist file has no
	 * dates, so in this order it plays as it is written, which name order would not give it. */
	obs_data_set_default_int(settings, S_SORT_KEY, PL_SORT_DATE);
	obs_data_set_default_bool(settings, S_SORT_DESCENDING, false);
	obs_data_set_default_int(settings, S_ORDER, PL_SORT_DATE * 2);
	obs_data_set_default_int(settings, S_ORDER_SYNCED, PL_SORT_DATE * 2);
	obs_data_set_default_int(settings, S_CONTAINER_MODE, PL_MODE_FULL);
	obs_data_set_default_int(settings, S_NEWEST_COUNT, 5);
	obs_data_set_default_int(settings, S_STILL_DURATION, 10);
	obs_data_set_default_bool(settings, S_FOLDER_CHECK_ENABLED, true);
	obs_data_set_default_int(settings, S_FOLDER_CHECK_INTERVAL, 10);
	obs_data_set_default_bool(settings, S_LOCK_LIST_AT_START, false);
	obs_data_set_default_int(settings, S_REMOTE_REFRESH, 300);
}

/* Each item is shown by its position and its name, "N: name (folder)" or "N-M: name (folder)", a playlist entry
 * with a title of its own as "N-M: title - name (folder)", and stored by its identity (R-UP-20). The name comes first
 * because a narrow window cuts the text at its end, where the full path had the one part that tells items apart. */
static void add_media_to_selection(obs_property_t *list, struct media_file_data *data)
{
	struct dstr name = {0};
	char *identity = NULL;

	if (data->parent) {
		if (!data->entry)
			return;
		dstr_printf(&name, "%zu-%zu", data->parent->index + 1, data->index + 1);
		identity = pl_selection_format(data->parent->id, data->entry->occurrence, data->entry->key);
	} else if (data->is_folder) {
		/* R-UP-66: a folder lists its items, so an empty one lists nothing; upstream listed it as a file */
		for (size_t i = 0; i < data->folder_items.num; i++) {
			add_media_to_selection(list, &data->folder_items.array[i]);
		}
		return;
	} else {
		dstr_printf(&name, "%zu", data->index + 1);
		identity = pl_selection_format(data->id, 0, NULL);
	}
	dstr_cat(&name, ": ");
	/* a playlist entry's own title (#EXTINF, PLS TitleN) first, then the file it names and the folder or address
	 * that is in, as a person reads them: no user name, password or query of a web address (pl_location_label) */
	char *label = pl_location_label(data->entry ? data->entry->title : NULL, data->path);
	dstr_cat(&name, label);
	bfree(label);
	obs_property_list_add_string(list, name.array, identity);
	dstr_free(&name);
	bfree(identity);
}

/* N is asked for only in the newest N mode (R-DIR-7) */
static bool container_mode_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	obs_property_set_visible(obs_properties_get(props, S_NEWEST_COUNT),
				 obs_data_get_int(settings, S_CONTAINER_MODE) == PL_MODE_NEWEST_N);
	return true;
}

/* the interval counts only while the folder check is on (R-DIR-3) */
static bool folder_check_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	obs_property_set_enabled(obs_properties_get(props, S_FOLDER_CHECK_INTERVAL),
				 obs_data_get_bool(settings, S_FOLDER_CHECK_ENABLED));
	return true;
}

/* the Apply button is there only while the list is frozen, when it has something to apply (R-DIR-11); a greyed-out
 * button said nothing about why */
static bool lock_list_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	obs_property_set_visible(obs_properties_get(props, S_APPLY_WAITING),
				 obs_data_get_bool(settings, S_LOCK_LIST_AT_START));
	return true;
}

/* R-UX-10: the options few people change are shown only with "Show advanced options" ticked. The folder options
 * are hidden as one group; what each of its members shows inside is its own business (above). */
static bool show_advanced_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	static const char *const advanced[] = {S_VISIBILITY_BEHAVIOR, S_RESTART_BEHAVIOR,
					       S_FFMPEG_HW_DECODE,    S_FFMPEG_CLOSE_WHEN_INACTIVE,
					       S_FOLDER_OPTIONS,      S_SPEED,
					       S_SPEED_WARNING};
	bool show = obs_data_get_bool(settings, S_SHOW_ADVANCED);
	for (size_t i = 0; i < sizeof(advanced) / sizeof(advanced[0]); i++)
		obs_property_set_visible(obs_properties_get(props, advanced[i]), show);
	return true;
}

/* The Order list and the two settings it stands for (S_ORDER). Whichever changed since they last agreed decides: the
 * list, when the user chose another entry; else the keys, when a script or an older version set them, and the list
 * follows. Nothing is written when they agree, so a window that only opens changes no setting. Returns whether it
 * wrote. Called for every update, and by the list's own callback while Properties is open. */
static bool sync_order(obs_data_t *settings)
{
	long long key = obs_data_get_int(settings, S_SORT_KEY);
	if (key != PL_SORT_LIST && key != PL_SORT_NAME)
		key = PL_SORT_DATE;
	long long from_keys = key * 2 + (obs_data_get_bool(settings, S_SORT_DESCENDING) ? 1 : 0);
	long long order = obs_data_get_int(settings, S_ORDER);
	long long synced = obs_data_get_int(settings, S_ORDER_SYNCED);
	bool order_valid = order >= 0 && order <= 5;
	if (order_valid && order != synced) {
		if (order != from_keys) {
			obs_data_set_int(settings, S_SORT_KEY, order / 2);
			obs_data_set_bool(settings, S_SORT_DESCENDING, order % 2 == 1);
		}
		obs_data_set_int(settings, S_ORDER_SYNCED, order);
		return true;
	}
	if (order != from_keys || synced != from_keys) {
		obs_data_set_int(settings, S_ORDER, from_keys);
		obs_data_set_int(settings, S_ORDER_SYNCED, from_keys);
		return true;
	}
	return false;
}

static bool order_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(props);
	UNUSED_PARAMETER(property);
	return sync_order(settings);
}

/* R-UX-2: the Status block follows an edit of the Playlist at once. The edit reaches the source half a second later,
 * so the block is built from the window's own settings (build_status_block). On the UI thread, like every callback
 * of Properties; nothing is pushed into the window from a worker (R-BEH-2). */
static bool playlist_modified(void *data, obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	show_status_block(data, obs_properties_get(props, S_ROW_STATUS), settings, NULL);
	return true;
}

/* R-DIR-11: the lists the folders kept while locked are applied now, mid-show, without stopping; the same request
 * as a playback trigger, which video_tick hands to every provider.
 *
 * R-UX-22: the press is answered in Status, which is redrawn. The request is carried out at a later tick and the
 * providers publish after that, so the rows read here are still the ones from before the press: the answer is that
 * the changes are being applied and that Refresh shows them, or that none were waiting, never a new count. Whether
 * any were waiting is asked of the providers themselves, which know before a row's report does; a change a provider
 * is finding this instant is in neither, so the other answer speaks of the moment of the press and names Refresh,
 * and the request is made either way. */
static bool apply_waiting_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct media_playlist_source *mps = data;
	size_t waiting = 0;
	pthread_mutex_lock(&mps->mutex);
	for (size_t i = 0; i < mps->providers.num; i++) {
		if (mps->providers.array[i].provider)
			waiting += pl_provider_held_changes(mps->providers.array[i].provider);
	}
	pthread_mutex_unlock(&mps->mutex);
	obs_log(LOG_INFO, "apply waiting changes: the folders and playlists apply the lists they kept (%zu waiting)",
		waiting);
	/* asked for also when none is waiting: a change found this instant is not counted yet */
	os_atomic_set_bool(&mps->release_held, true);
	show_status_block(mps, obs_properties_get(props, S_ROW_STATUS), NULL,
			  waiting ? T_ROW_STATUS_APPLYING : T_ROW_STATUS_NOTHING_WAITING);
	return true;
}

/* The shared "Folders and playlist files" group (R-LIST-3, D-7, R-UX-7): one set of options for every folder row of
 * the source, with the ranges of PLAN section 3.4 */
static void add_folder_options(obs_properties_t *props, struct media_playlist_source *mps)
{
	obs_properties_t *group = obs_properties_create();
	obs_property_t *p;

	obs_properties_add_bool(group, S_INCLUDE_SUBFOLDERS, T_INCLUDE_SUBFOLDERS);

	p = obs_properties_add_text(group, S_EXTENSION_FILTER, T_EXTENSION_FILTER, OBS_TEXT_DEFAULT);
	obs_property_set_long_description(p, T_EXTENSION_FILTER_TOOLTIP);

	/* one list for the sort key and its direction, every pair of them: two controls were easy to misread, and
	 * "Descending" meant nothing without the row above it */
	p = obs_properties_add_list(group, S_ORDER, T_ORDER, OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T_ORDER_NAME_ASCENDING, PL_SORT_NAME * 2);
	obs_property_list_add_int(p, T_ORDER_NAME_DESCENDING, PL_SORT_NAME * 2 + 1);
	obs_property_list_add_int(p, T_ORDER_DATE_ASCENDING, PL_SORT_DATE * 2);
	obs_property_list_add_int(p, T_ORDER_DATE_DESCENDING, PL_SORT_DATE * 2 + 1);
	obs_property_list_add_int(p, T_ORDER_LIST_ASCENDING, PL_SORT_LIST * 2);
	obs_property_list_add_int(p, T_ORDER_LIST_DESCENDING, PL_SORT_LIST * 2 + 1);
	obs_property_set_long_description(p, T_ORDER_TOOLTIP);
	obs_property_set_modified_callback(p, order_modified);

	p = obs_properties_add_list(group, S_CONTAINER_MODE, T_CONTAINER_MODE, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T_CONTAINER_MODE_FULL, PL_MODE_FULL);
	obs_property_list_add_int(p, T_CONTAINER_MODE_NEWEST_ONLY, PL_MODE_NEWEST_ONLY);
	obs_property_list_add_int(p, T_CONTAINER_MODE_NEWEST_N, PL_MODE_NEWEST_N);
	obs_property_set_modified_callback(p, container_mode_modified);
	obs_properties_add_int(group, S_NEWEST_COUNT, T_NEWEST_COUNT, 1, 1000, 1);

	p = obs_properties_add_int(group, S_STILL_DURATION, T_STILL_DURATION, 1, 3600, 1);
	obs_property_int_set_suffix(p, " s");

	p = obs_properties_add_bool(group, S_FOLDER_CHECK_ENABLED, T_FOLDER_CHECK_ENABLED);
	obs_property_set_long_description(p, T_FOLDER_CHECK_ENABLED_TOOLTIP);
	obs_property_set_modified_callback(p, folder_check_modified);
	p = obs_properties_add_int(group, S_FOLDER_CHECK_INTERVAL, T_FOLDER_CHECK_INTERVAL, 2, 3600, 1);
	obs_property_int_set_suffix(p, " s");

	/* R-REM-4: how often a playlist or address on the web is fetched again; local playlist files go by the folder
	 * check above (D-12 b) */
	p = obs_properties_add_int(group, S_REMOTE_REFRESH, T_REMOTE_REFRESH, 30, 86400, 1);
	obs_property_int_set_suffix(p, " s");
	obs_property_set_long_description(p, T_REMOTE_REFRESH_TOOLTIP);

	p = obs_properties_add_bool(group, S_LOCK_LIST_AT_START, T_LOCK_LIST_AT_START);
	obs_property_set_long_description(p, T_LOCK_LIST_AT_START_TOOLTIP);
	obs_property_set_modified_callback(p, lock_list_modified);
	p = obs_properties_add_button2(group, S_APPLY_WAITING, T_APPLY_WAITING, apply_waiting_clicked, mps);
	obs_property_set_long_description(p, T_APPLY_WAITING_TOOLTIP);

	obs_properties_add_group(props, S_FOLDER_OPTIONS, T_FOLDER_OPTIONS, OBS_GROUP_NORMAL, group);
}

/* The Properties window (R-UX-10), top to bottom: that changes go live; the Playlist and its Status with Refresh; Loop
 * and Shuffle; what plays now and next; the jump to an item; then, only with "Show advanced options" ticked, the
 * options few people change; where the hotkeys are; a newer version when one is out; the version. A new source opens on the one thing to do: press
 * "+" at the Playlist. No setting changed its name or its meaning, so saved scenes are untouched. */
static obs_properties_t *mps_properties(void *data)
{
	obs_properties_t *props = obs_properties_create();
	struct media_playlist_source *mps = data;
	struct dstr filter = {0};
	struct dstr path = {0};
	obs_property_t *p;

	/* R-UX-3: nothing here waits for OK; said first, where it is read before anything is touched */
	p = obs_properties_add_text(props, S_LIVE_NOTE, T_LIVE_NOTE, OBS_TEXT_INFO);
	obs_property_text_set_info_type(p, OBS_TEXT_INFO_WARNING);

	// get last directory opened for editable list
	if (mps) {
		pthread_mutex_lock(&mps->mutex);
		if (mps->files.num) {
			struct media_file_data *last = da_end(mps->files);
			const char *slash;

			dstr_copy(&path, last->path);
			dstr_replace(&path, "\\", "/");
			slash = strrchr(path.array, '/');
			if (slash)
				dstr_resize(&path, slash - path.array + 1);
		}
		pthread_mutex_unlock(&mps->mutex);
	}

	dstr_copy(&filter, obs_module_text("MediaFileFilter.AllMediaFiles"));
	dstr_cat(&filter, media_filter);
	dstr_cat(&filter, obs_module_text("MediaFileFilter.VideoFiles"));
	dstr_cat(&filter, video_filter);
	dstr_cat(&filter, obs_module_text("MediaFileFilter.AudioFiles"));
	dstr_cat(&filter, audio_filter);
	dstr_cat(&filter, obs_module_text("MediaFileFilter.StillImages"));
	dstr_cat(&filter, still_filter);
	dstr_cat(&filter, obs_module_text("MediaFileFilter.Playlists"));
	dstr_cat(&filter, playlist_filter);
	dstr_cat(&filter, obs_module_text("MediaFileFilter.AllFiles"));
	dstr_cat(&filter, " (*.*)");

	p = obs_properties_add_editable_list(props, S_PLAYLIST, T_PLAYLIST, OBS_EDITABLE_LIST_TYPE_FILES_AND_URLS,
					     filter.array, path.array);
	dstr_free(&path);
	dstr_free(&filter);
	/* R-UX-2: the Status block below follows an edit of the list (playlist_modified) */
	if (mps)
		obs_property_set_modified_callback2(p, playlist_modified, mps);

	/* R-LIST-5: built here, so when Properties opens and when Refresh builds it again, and again when the list is
	 * edited; never pushed from a worker (R-BEH-2) */
	p = obs_properties_add_text(props, S_ROW_STATUS, T_ROW_STATUS, OBS_TEXT_INFO);
	if (mps)
		show_status_block(mps, p, NULL, NULL);
	/* R-UX-2: Refresh sits with what it updates, and the hint under it names all three */
	obs_properties_add_button2(props, S_REFRESH_FILENAME, T_REFRESH_FILENAME, refresh_filename_clicked, mps);
	/* A name of its own: OBS refuses a second property with the same name. */
	obs_properties_add_text(props, S_REFRESH_HINT, T_REFRESH_HINT, OBS_TEXT_INFO);

	obs_properties_add_bool(props, S_LOOP, T_LOOP);
	obs_properties_add_bool(props, S_SHUFFLE, T_SHUFFLE);

	/* R-UX-11: what an operator needs at a glance; both show a setting the source writes (update_current_filename_
	 * setting) */
	obs_properties_add_text(props, S_CURRENT_FILE_NAME, T_CURRENT_FILE_NAME, OBS_TEXT_INFO);
	obs_properties_add_text(props, S_NEXT_FILE_NAME, T_NEXT_FILE_NAME, OBS_TEXT_INFO);

	p = obs_properties_add_list(props, S_SELECT_FILE, T_SELECT_FILE, OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, T_NO_FILE_SELECTED, "0");
	if (mps) {
		pthread_mutex_lock(&mps->mutex);
		for (size_t i = 0; i < mps->files.num; i++) {
			add_media_to_selection(p, &mps->files.array[i]);
		}
		pthread_mutex_unlock(&mps->mutex);
	}

	obs_properties_add_button2(props, S_PLAY_SELECTED, T_PLAY_SELECTED_FILE, play_selected_clicked, mps);

	p = obs_properties_add_bool(props, S_SHOW_ADVANCED, T_SHOW_ADVANCED);
	obs_property_set_modified_callback(p, show_advanced_modified);

	/* ---- advanced (show_advanced_modified) ---- */

	p = obs_properties_add_list(props, S_VISIBILITY_BEHAVIOR, T_VISIBILITY_BEHAVIOR, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T_VISIBILITY_BEHAVIOR_STOP_RESTART, VISIBILITY_BEHAVIOR_STOP_RESTART);
	obs_property_list_add_int(p, T_VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT, VISIBILITY_BEHAVIOR_STOP_PLAY_NEXT);
	obs_property_list_add_int(p, T_VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE, VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE);
	obs_property_list_add_int(p, T_VISIBILITY_BEHAVIOR_ALWAYS_PLAY, VISIBILITY_BEHAVIOR_ALWAYS_PLAY);
	/* R-UX-13: "not in Program" is libobs's "not active": the scene is not on air, or the source is hidden in it */
	obs_property_set_long_description(p, T_VISIBILITY_BEHAVIOR_TOOLTIP);

	p = obs_properties_add_list(props, S_RESTART_BEHAVIOR, T_RESTART_BEHAVIOR, OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T_RESTART_BEHAVIOR_CURRENT_FILE, RESTART_BEHAVIOR_CURRENT_FILE);
	obs_property_list_add_int(p, T_RESTART_BEHAVIOR_FIRST_FILE, RESTART_BEHAVIOR_FIRST_FILE);
	/* R-UX-5: it also decides what plays when a source that starts again in Program returns there (mps_activate) */
	obs_property_set_long_description(p, T_RESTART_BEHAVIOR_TOOLTIP);

	p = obs_properties_add_bool(props, S_FFMPEG_HW_DECODE, T_USE_HARDWARE_DECODING);
	obs_property_set_long_description(p, T_USE_HARDWARE_DECODING_TOOLTIP);

	p = obs_properties_add_bool(props, S_FFMPEG_CLOSE_WHEN_INACTIVE, T_FFMPEG_CLOSE_WHEN_INACTIVE);
	obs_property_set_long_description(p, T_FFMPEG_CLOSE_WHEN_INACTIVE_TOOLTIP);

	add_folder_options(props, mps);

	p = obs_properties_add_int_slider(props, S_SPEED, T_SPEED, 1, 200, 1);
	obs_property_int_set_suffix(p, "%");
	/* R-UX-3: said at the control that does it */
	p = obs_properties_add_text(props, S_SPEED_WARNING, T_SPEED_WARNING, OBS_TEXT_INFO);
	obs_property_text_set_info_type(p, OBS_TEXT_INFO_WARNING);

	/* ---- always shown again ---- */

	/* R-UX-6: where the hotkeys are set, and that they act only while the source is shown (R-UP-42) */
	obs_properties_add_text(props, S_HOTKEYS_HINT, T_HOTKEYS_HINT, OBS_TEXT_INFO);

	pl_updater_moment();
	char newer[PL_VERSION_TEXT_SIZE];
	if (pl_updater_newer(newer, sizeof(newer))) {
		struct dstr line = {0};
		pl_update_line_html(&line, newer, NULL);
		obs_properties_add_text(props, S_UPDATE_LINE, line.array, OBS_TEXT_INFO);
		dstr_free(&line);
	}

	/* R-LIST-6: which version is running, at a glance; a label, never a setting */
	struct dstr version = {0};
	dstr_copy(&version, T_PLUGIN_VERSION);
	dstr_replace(&version, "%1", PLUGIN_VERSION);
	obs_properties_add_text(props, S_PLUGIN_VERSION, version.array, OBS_TEXT_INFO);
	dstr_free(&version);

	/* R-UX-24: Help, one click to Playlister's page of Fadester Help, and under it the address when no browser opened */
	pl_help_button_add(props, mps ? &mps->help : NULL);

	return props;
}

/* Sets the parent field of each media_file_data. This is necessary to be
 * called AFTER the darray is size is modified (because of array reallocation)
 * (and after a row's items moved to the row that replaced it, whose id string is its own)
 */
static void set_parents(struct darray *array)
{
	DARRAY(struct media_file_data) files;
	files.da = *array;
	for (size_t i = 0; i < files.num; i++) {
		struct media_file_data *item = &files.array[i];
		for (size_t j = 0; j < item->folder_items.num; j++) {
			struct media_file_data *folder_item = &item->folder_items.array[j];
			folder_item->parent = item;
			folder_item->parent_id = item->id;
		}
	}
}

/* R-LIST-1 rule 5: whether a row's path is a folder, which only the disk can tell. The update that asks runs on the
 * graphics thread (libobs applies an edit made in Properties, and a source's first settings, at the source's next
 * tick), and the disk can take as long as a drive that is spinning up or a share that has gone quiet: so the disk
 * is never asked here. The answer is the one the row's worker found earlier (apply_snapshot), and without one the
 * row is of unknown kind for now (unknown is set): mps_update gives it a worker that asks, and classifies it again
 * when the answer comes. Upstream opened the folder here, on every update. */
struct kind_lookup {
	struct media_playlist_source *mps;
	const char *row_uuid;
	bool unknown;
	/* the answer was "not a folder" and is not this update's own: it stands for now, and is asked again on a
	 * worker (struct kind_answer), as upstream asked on every update */
	bool ask_again;
};

static bool path_is_directory(const char *path, void *context)
{
	struct kind_lookup *lookup = context;
	pthread_mutex_lock(&lookup->mps->mutex);
	struct kind_answer *answer = find_kind_answer(lookup->mps, lookup->row_uuid, path);
	bool known = answer != NULL;
	bool directory = answer && answer->directory;
	if (answer && !answer->directory) {
		lookup->ask_again = !answer->fresh;
		answer->fresh = false;
	}
	pthread_mutex_unlock(&lookup->mps->mutex);
	if (!known)
		lookup->unknown = true;
	return directory;
}

/* A folder kind saved for this row with an unchanged path (R-LIST-1, rule 1) */
static bool saved_folder_kind(obs_data_t *row_kinds, const char *id, const char *path)
{
	if (!row_kinds || !*id)
		return false;
	obs_data_t *saved = obs_data_get_obj(row_kinds, id);
	bool folder = saved && strcmp(obs_data_get_string(saved, "kind"), ROW_KIND_FOLDER) == 0 &&
		      strcmp(obs_data_get_string(saved, "path"), path) == 0;
	obs_data_release(saved);
	return folder;
}

static void save_folder_kind(obs_data_t *row_kinds, const char *id, const char *path)
{
	obs_data_t *kind = obs_data_create();
	obs_data_set_string(kind, "kind", ROW_KIND_FOLDER);
	obs_data_set_string(kind, "path", path);
	obs_data_set_obj(row_kinds, id, kind);
	obs_data_release(kind);
}

/* A container row (a folder, a playlist or a remote row) starts with no items: its provider lists it on its own worker
 * (PLAN section 3.3), and until then the row is awaiting (R-KEY-2). Upstream listed folders here, on the graphics
 * thread, on every update. */
static void add_file(struct darray *array, const char *path, const char *id, enum pl_row_kind kind)
{
	DARRAY(struct media_file_data) new_files;
	new_files.da = *array;
	struct media_file_data *data = da_push_back_new(new_files);

	data->id = bstrdup(id);
	data->index = new_files.num - 1;
	data->path = bstrdup(path);
	data->is_url = strstr(path, "://") != NULL;
	data->kind = kind;
	data->is_folder = kind != PL_ROW_FILE;
	data->awaiting = data->is_folder;
	data->awaiting_since_ns = data->is_folder ? os_gettime_ns() : 0;
	da_init(data->folder_items);

	*array = new_files.da;
}

/* Every row gets a uuid of its own: one saved without it (by an older OBS or a script), or with the uuid of a row
 * above it (copied settings), is given one here, written into the row, so resume, Select File, row_kinds and the
 * folder providers can name it (R-KEY-2, R-UP-20, R-LIST-1, R-THR-2). Upstream matched every such row to the first
 * of them. */
static void assign_missing_row_uuids(obs_data_t *settings)
{
	obs_data_array_t *playlist = obs_data_get_array(settings, S_PLAYLIST);
	size_t count = obs_data_array_count(playlist);
	DARRAY(char *) seen;
	da_init(seen);
	for (size_t i = 0; i < count; i++) {
		obs_data_t *row = obs_data_array_item(playlist, i);
		const char *id = obs_data_get_string(row, S_ID);
		bool repeated = false;
		for (size_t j = 0; j < seen.num && *id && !repeated; j++)
			repeated = strcmp(seen.array[j], id) == 0;
		if (!*id || repeated) {
			char *uuid = os_generate_uuid();
			obs_log(LOG_INFO, "playlist row %zu had %s; it now has %s", i + 1,
				repeated ? "the uuid of a row above it" : "no uuid", uuid);
			obs_data_set_string(row, S_ID, uuid);
			bfree(uuid);
			id = obs_data_get_string(row, S_ID);
		}
		char *copy = bstrdup(id);
		da_push_back(seen, &copy);
		obs_data_release(row);
	}
	for (size_t j = 0; j < seen.num; j++)
		bfree(seen.array[j]);
	da_free(seen);
	obs_data_array_release(playlist);
}

/* R-LIST-4: upstream and Phase 1 settings (schema 0) become schema 1 in the settings object itself, once, when they
 * carry a playlist. current_folder_item_filename becomes the folded current_item_key (a top-level folder item has
 * no subfolder part), and current_row_uuid is the row at current_media_index, counted as the source counts rows:
 * rows with an empty path are left out. Every row that opens as a folder now has its kind saved (R-LIST-1), so a
 * folder whose name ends in a media extension stays a folder as it was upstream. Idempotent: schema 1 is left
 * alone. */
static void migrate_settings(obs_data_t *settings)
{
	if (obs_data_get_int(settings, S_SCHEMA_VERSION) != 0 || !obs_data_has_user_value(settings, S_PLAYLIST))
		return;

	char *key = pl_fold_key(obs_data_get_string(settings, S_CURRENT_FOLDER_ITEM_FILENAME));
	obs_data_set_string(settings, S_CURRENT_ITEM_KEY, key);
	bfree(key);
	obs_data_set_int(settings, S_CURRENT_ITEM_OCCURRENCE, 1);

	long long index = obs_data_get_int(settings, S_CURRENT_MEDIA_INDEX);
	obs_data_array_t *playlist = obs_data_get_array(settings, S_PLAYLIST);
	size_t count = obs_data_array_count(playlist);
	long long position = 0;
	obs_data_t *row_kinds = obs_data_create();
	for (size_t i = 0; i < count; i++) {
		obs_data_t *row = obs_data_array_item(playlist, i);
		const char *path = obs_data_get_string(row, "value");
		const char *id = obs_data_get_string(row, S_ID);
		if (path && *path) {
			if (position++ == index)
				obs_data_set_string(settings, S_CURRENT_ROW_UUID, id);
			/* the one place the disk is still asked during an update: once per source, when settings saved by
			 * upstream's Media Playlist Source or by Phase 1 are taken over, for the rows they hold. Never a
			 * share, by its \\server\share path or a drive letter mapped to it, which would hold the graphics
			 * thread while it is offline: such a row's kind is asked on its worker (R-LIST-1 rule 5). */
			if (*id && !strstr(path, "://") && !pl_path_is_unc(path) && !pl_path_on_network_drive(path) &&
			    pl_folder_is_directory(path))
				save_folder_kind(row_kinds, id, path);
		}
		obs_data_release(row);
	}
	obs_data_set_obj(settings, S_ROW_KINDS, row_kinds);
	obs_data_release(row_kinds);
	obs_data_array_release(playlist);
	obs_data_set_int(settings, S_SCHEMA_VERSION, SCHEMA_VERSION);
	obs_log(LOG_INFO, "settings migrated to schema %d", SCHEMA_VERSION);
}

static void mps_update(void *data, obs_data_t *settings)
{
	DARRAY(struct media_file_data) new_files;
	DARRAY(struct media_file_data) old_files;
	struct media_playlist_source *mps = data;
	obs_data_array_t *array;
	size_t count;
	bool shuffle = false;
	bool shuffle_changed = false;
	bool loop = false;
	enum visibility_behavior visibility_behavior = mps->visibility_behavior;
	bool visibility_behavior_changed = false;
	bool item_edited = false;
	bool resumed_row = false; /* first update: the saved row was found, or there is no uuid and the index stands */
	bool restart_on_activate = true;
	long long new_speed;

	/* ------------------------------------- */
	/* get settings data */

	/* before the migration, which names the current row by its uuid */
	assign_missing_row_uuids(settings);
	migrate_settings(settings);
	/* the Order list of Properties and the two settings it stands for, brought to agree before they are read */
	sync_order(settings);
	da_init(new_files);

	mps->visibility_behavior = obs_data_get_int(settings, S_VISIBILITY_BEHAVIOR);
	if (mps->visibility_behavior != visibility_behavior) {
		visibility_behavior_changed = true;
	}
	mps->restart_behavior = obs_data_get_int(settings, S_RESTART_BEHAVIOR);
	/* shuffle and loop are list state and are applied under the list lock below */
	shuffle = obs_data_get_bool(settings, S_SHUFFLE);
	loop = obs_data_get_bool(settings, S_LOOP);
	new_speed = obs_data_get_int(settings, S_SPEED);
	mps->speed = new_speed;
	/* R-DIR-9, PLAN section 3.4: 1 to 3600 s; a hold in progress keeps the length it started with */
	long long still_s = obs_data_get_int(settings, S_STILL_DURATION);
	mps->still_duration_ms = (long)(still_s < 1 ? 1 : still_s > 3600 ? 3600 : still_s) * 1000;

	/* Internal media source settings */
	mps->use_hw_decoding = obs_data_get_bool(settings, S_FFMPEG_HW_DECODE);
	mps->close_when_inactive = obs_data_get_bool(settings, S_FFMPEG_CLOSE_WHEN_INACTIVE);
	if (mps->visibility_behavior == VISIBILITY_BEHAVIOR_ALWAYS_PLAY ||
	    mps->visibility_behavior == VISIBILITY_BEHAVIOR_PAUSE_UNPAUSE) {
		restart_on_activate = false;
	}
	/* the player thread applies these to the child and writes them again with every load */
	struct pl_child_settings child_settings = {
		.hw_decode = mps->use_hw_decoding,
		.close_when_inactive = mps->close_when_inactive,
		.restart_on_activate = restart_on_activate,
		.speed_percent = mps->speed,
	};
	pl_player_set_child_settings(&mps->player, &child_settings);
	/* the child's state is only read here; our own state is set when requests are made. This calls our own
	 * get_state, which takes the list lock, so it must stay before the lock below. */
	enum obs_media_state child_state = obs_source_media_get_state(mps->source);
	if (visibility_behavior_changed && !obs_source_active(mps->source) &&
	    (child_state == OBS_MEDIA_STATE_PLAYING || child_state == OBS_MEDIA_STATE_PAUSED)) {
		mps_deactivate(mps);
	}

	array = obs_data_get_array(settings, S_PLAYLIST);
	count = obs_data_array_count(array);

	/* The new list, folder listings included, is built before the lock, so nothing waits on disk I/O through it.
	 * Each row's kind is detected (R-LIST-1), and the folder kinds are saved again for the rows that have them, so
	 * row_kinds keeps no row that is gone or whose path changed. */
	obs_data_t *row_kinds = obs_data_get_obj(settings, S_ROW_KINDS);
	obs_data_t *new_row_kinds = obs_data_create();
	struct pl_filter filter;
	pl_filter_parse(&filter, obs_data_get_string(settings, S_EXTENSION_FILTER));
	DARRAY(struct kind_question) kind_questions;
	DARRAY(struct pl_provider *) kind_retired;
	da_init(kind_questions);
	for (size_t i = 0; i < count; i++) {
		obs_data_t *item = obs_data_array_item(array, i);
		const char *path = obs_data_get_string(item, "value");
		const char *id = obs_data_get_string(item, S_ID);

		if (path && *path) {
			struct kind_lookup lookup = {mps, id, false, false};
			enum pl_row_kind kind = pl_classify_row(path, saved_folder_kind(row_kinds, id, path), &filter,
								path_is_directory, &lookup);
			/* only the disk can tell, and it has not been asked yet: the row's worker asks (R-LIST-1 rule 5) */
			if (lookup.unknown)
				kind = PL_ROW_UNKNOWN;
			if (lookup.ask_again) {
				struct kind_question question = {bstrdup(id), bstrdup(path), 0};
				da_push_back(kind_questions, &question);
			}
			add_file(&new_files.da, path, id, kind);
			if (kind == PL_ROW_FOLDER && *id)
				save_folder_kind(new_row_kinds, id, path);
		}
		obs_data_release(item);
	}
	pl_filter_free(&filter);
	obs_data_set_obj(settings, S_ROW_KINDS, new_row_kinds);
	obs_data_release(new_row_kinds);
	obs_data_release(row_kinds);
	set_parents(&new_files.da);
	struct pl_container_options container_options;
	read_container_options(settings, &container_options);

	/* R-UP-44, R-THR-1: the list, the current-item pointers and the shuffler change together under the list lock,
	 * and the old list is freed only after every pointer has moved to the new one */
	pthread_mutex_lock(&mps->mutex);
	shuffle_changed = mps->shuffle != shuffle;
	mps->shuffle = shuffle;
	mps->loop = loop;
	shuffler_set_loop(&mps->shuffler, loop);
	/* R-BEH-5: a list change tries the entries that failed again */
	clear_failures(mps);
	prune_kind_answers(mps, &new_files.da);
	reconcile_kind_rechecks(mps, &new_files.da, &kind_questions.da, &kind_retired.da);
	if (mps->first_update) {
		/* R-KEY-2: the row by its uuid (current_media_index only when the uuid is gone), and in a folder row the
		 * item by key and occurrence */
		const char *row_uuid = obs_data_get_string(settings, S_CURRENT_ROW_UUID);
		mps->current_media_index = obs_data_get_int(settings, S_CURRENT_MEDIA_INDEX);
		/* a row saved without a uuid (an old row the migration could not name) is found by its index alone */
		resumed_row = !*row_uuid;
		for (size_t i = 0; *row_uuid && i < new_files.num; i++) {
			if (strcmp(new_files.array[i].id, row_uuid) == 0) {
				mps->current_media_index = i;
				resumed_row = true;
				break;
			}
		}
		const char *item_key = obs_data_get_string(settings, S_CURRENT_ITEM_KEY);
		long long occurrence = obs_data_get_int(settings, S_CURRENT_ITEM_OCCURRENCE);
		bfree(mps->current_item_key);
		mps->current_item_key = *item_key ? bstrdup(item_key) : NULL;
		mps->current_item_occurrence = occurrence >= 1 && occurrence <= UINT32_MAX ? (uint32_t)occurrence : 1;
	}

	/* how the source stands before this update changes anything: paused, stopped on request or at the end of the
	 * list, an edit that takes the current row away or changes its path loads nothing (core/standstill.h). Not on the
	 * first update, and not with an empty list, where the change is what starts playback. */
	const enum obs_media_state state_before = media_state(mps);
	/* parked_for_kind: the last update parked with no current row, because the only rows it had were of unknown kind
	 * (below); the stand still counts for the update their answer brings */
	const enum pl_standstill stand = !mps->first_update && (mps->current_media || mps->parked_for_kind)
						 ? standstill(mps, state_before)
						 : PL_STANDSTILL_NONE;
	mps->parked_for_kind = false;
	/* where the current row was, for the row that takes its place if it is deleted while the source stands still */
	const size_t index_before = mps->current_media_index;

	bool found = false;
	if (!mps->first_update && mps->current_media) {
		// check for current_media->id only if media isn't changed, allowing scripts to set the index.
		/* The index is the row's position in the new list, which leaves out rows with an empty path (R-UP-77) */
		for (size_t i = 0; i < new_files.num; i++) {
			if (strcmp(new_files.array[i].id, mps->current_media->id) == 0) {
				mps->current_media_index = i;
				found = true;
				/* a row whose kind changed is another thing to play too: a row of unknown kind that
				 * turned out to be a file is loaded like an edited one */
				item_edited = strcmp(mps->current_media->path, new_files.array[i].path) != 0 ||
					      mps->current_media->kind != new_files.array[i].kind;
			}
		}
	}

	/* Folder rows keep their providers and items while their uuid and path stay (R-THR-3); the options reach the
	 * running providers once the lock is released */
	DARRAY(struct provider_start) starts;
	DARRAY(struct pl_provider *) retired;
	DARRAY(struct pl_provider *) option_targets;
	da_init(option_targets);
	reconcile_providers(mps, &new_files.da, container_options.include_subfolders, &starts.da, &retired.da);
	set_parents(&new_files.da);
	if (container_options_changed(mps, &container_options)) {
		keep_container_options(mps, &container_options);
		for (size_t i = 0; i < mps->providers.num; i++) {
			if (mps->providers.array[i].provider)
				da_push_back(option_targets, &mps->providers.array[i].provider);
		}
	}

	/* R-KEY-2: playback waits for a folder row its provider has not listed yet; what plays keeps playing. A wait
	 * already on keeps its target while that row is still in the list. */
	bool defer = false;
	if (mps->resume.pending) {
		struct media_file_data *resume_row = NULL;
		for (size_t i = 0; i < new_files.num && !resume_row; i++) {
			if (new_files.array[i].is_folder && strcmp(new_files.array[i].id, mps->resume.row_uuid) == 0)
				resume_row = &new_files.array[i];
		}
		if (resume_row)
			defer = true;
		else
			cancel_resume(mps);
	}
	if (!defer) {
		size_t target_index = found || mps->first_update ? mps->current_media_index : 0;
		if (target_index >= new_files.num)
			target_index = 0;
		struct media_file_data *target = new_files.num ? &new_files.array[target_index] : NULL;
		/* standing still, the position only moves there (below): no wait that would start the row once listed */
		bool parks = stand != PL_STANDSTILL_NONE && (!found || item_edited);
		if (target && target->is_folder && target->awaiting && !parks) {
			/* the saved or playing item's key, unless the row is not the one it was kept for */
			bool same_row = mps->first_update ? resumed_row : found && !item_edited;
			start_resume(mps, target->id, same_row ? mps->current_item_key : NULL,
				     mps->current_item_occurrence, mps->first_update);
			defer = true;
		}
	}

	/* the item key belongs to the row it was kept for: on another row (the playing row was deleted, or the saved row
	 * is gone) a file of the same name is a different item, so that row starts at its first item */
	if (!found && !resumed_row)
		remember_item(mps, NULL);

	/* R-THR-4: the shuffler follows every list change, shuffle on or off, while the old items are still alive */
	if (mps->shuffle && shuffle_changed)
		shuffler_reshuffle(&mps->shuffler);
	shuffler_update_files(&mps->shuffler, &new_files.da);
	/* only while the playing row is still there: a deleted row's item must not be remembered for another row */
	if (!mps->shuffle && shuffle_changed && found)
		remember_item(mps, mps->actual_media);
	old_files.da = mps->files.da;
	mps->files.da = new_files.da;
	mark_list_changed(mps);
	os_atomic_set_long(&mps->row_count, (long)mps->files.num);
	/* points into the old list until a branch below sets it again; none may leave it dangling */
	mps->actual_media = NULL;

	if (found || mps->first_update) {
		set_current_media_index(mps, mps->current_media_index);
	} else {
		set_current_media_index(mps, 0);
	}

	bool handled = false;
	/* R-DIR-8: an evicted item playing from its copy keeps playing through an update that keeps its row; the copy
	 * is pointed at the row that replaced the old one (which is freed after the lock) */
	bool keep_copy = mps->playing_copy_active && found && !item_edited && mps->current_media &&
			 mps->current_media->is_folder && strcmp(mps->current_media->id, mps->playing_copy.id) == 0;
	if (keep_copy) {
		mps->playing_copy.parent = mps->current_media;
		mps->playing_copy.parent_id = mps->current_media->id;
		mps->actual_media = &mps->playing_copy;
		mps->current_folder_item_index = 0;
	} else {
		drop_playing_copy(mps);
	}
	if (keep_copy) {
		/* nothing to load or re-point: the copy plays on */
	} else if (defer) {
		/* nothing loads here; the snapshot that settles the row does. After an edit the playing row is gone or
		 * moved, so the child is cleared now rather than left playing an item the list no longer has. A target
		 * with nothing to play from the start lets any row with something to play start now. */
		size_t resume_index = 0;
		if (!mps->resume.from_start)
			clear_media_source(mps);
		else if (mps->resume.row_unavailable && folder_row(mps, mps->resume.row_uuid, &resume_index))
			resume_after_row(mps, resume_index);
	} else if (stand != PL_STANDSTILL_NONE && (!found || item_edited) && get_total_file_count(mps)) {
		/* The current row was deleted or its path edited while the source stood still (paused, stopped on request,
		 * or at the end of the list): nothing starts by itself. The child lets go of the old item and the position
		 * waits on the row that took its place: the edited row itself, or after a deletion the row now at the
		 * deleted row's place in the list (the one that followed it; the first row when it was the last). A row
		 * not listed yet is waited on as it is; otherwise the position is the first row from there with something
		 * to play, at its first item that may be loaded. Play or Restart loads it. After the end of the list the
		 * position is the first row, as always there (end_reached_locked). */
		if (!found && state_before != OBS_MEDIA_STATE_ENDED)
			set_current_media_index(mps, index_before < mps->files.num ? index_before : 0);
		if (!(mps->current_media->is_folder && mps->current_media->awaiting)) {
			size_t playable = skip_empty_folder_rows(mps, mps->current_media_index, false);
			if (playable < mps->files.num)
				set_current_media_index(mps, playable);
		}
		size_t first = mps->current_media->is_folder ? loadable_item(mps, mps->current_media, 0, false)
							     : DARRAY_INVALID;
		mps->current_folder_item_index = first != DARRAY_INVALID ? first : 0;
		remember_item(mps, first != DARRAY_INVALID ? &mps->current_media->folder_items.array[first] : NULL);
		park_position(mps, state_before, stand);
		obs_log(LOG_INFO, "the current row was removed or changed while nothing played; Play starts at row %zu",
			mps->current_media_index + 1);
	} else if (get_total_file_count(mps)) {
		if (item_edited) {
			mps->current_folder_item_index = 0;
		} else if (mps->current_media && mps->current_media->is_folder) {
			/* without the remembered item, the first item that may be loaded (R-DIR-4) */
			size_t first = loadable_item(mps, mps->current_media, 0, false);
			mps->current_folder_item_index = first != DARRAY_INVALID ? first : 0;

			/* Find that file in the folder */
			if (mps->current_item_key) {
				// some files may have been added/deleted so current file index is changed
				mps->current_folder_item_index =
					find_folder_item_index(&mps->current_media->folder_items.da,
							       mps->current_item_key, mps->current_item_occurrence);
				if (mps->current_folder_item_index == DARRAY_INVALID) {
					mps->current_folder_item_index = first != DARRAY_INVALID ? first : 0;
					found = false;
				}
			}

			if (!row_playable(mps, mps->current_media)) {
				/* the current folder row has nothing to play now (empty, or only items being rewritten): move
				 * on, or clear when nothing follows */
				if (!playlist_next_locked(mps))
					clear_media_source(mps);
				handled = true;
			} else {
				set_current_folder_item_index(mps, mps->current_folder_item_index);
				/* the item found may be another occurrence of the key, when the saved one is gone */
				remember_item(mps, mps->actual_media);
				if (mps->shuffle)
					shuffler_select(&mps->shuffler, mps->actual_media);
			}
		} else {
			mps->actual_media = mps->current_media;
			if (mps->shuffle)
				shuffler_select(&mps->shuffler, mps->actual_media);
		}

		if (!handled && (mps->first_update || !found || item_edited)) {
			/* Clear if last file is a folder and is empty */
			if (mps->current_media->is_folder && mps->current_media->folder_items.num == 0) {
				clear_media_source(mps);
			} else if (stand != PL_STANDSTILL_NONE) {
				/* the remembered item of the current folder row is gone, and the source stands still: the
				 * position stays on the item found above, and nothing loads (core/standstill.h) */
				park_position(mps, state_before, stand);
			} else {
				update_media_source(mps, true);
				remember_item(mps, mps->actual_media);
			}
		}
	} else if (!mps->first_update) {
		remember_item(mps, NULL);
		/* nothing to play, but the current row may be one whose kind is still being found out. With the source
		 * standing still (core/standstill.h) it must not start when the row turns out to be a file: the stand is
		 * kept, as park_position keeps it, so the update the answer brings parks too. */
		bool waits_for_kind = false;
		for (size_t i = 0; stand != PL_STANDSTILL_NONE && i < mps->files.num && !waits_for_kind; i++)
			waits_for_kind = mps->files.array[i].kind == PL_ROW_UNKNOWN;
		if (waits_for_kind) {
			park_position(mps, state_before, stand);
			mps->parked_for_kind = true;
		} else {
			clear_media_source(mps);
		}
	}
	/* R-BEH-5: stopped after everything failed, and this update loaded nothing: the list changed, so play again */
	if (mps->all_failed && !nothing_playable(mps)) {
		size_t first = skip_empty_folder_rows(mps, 0, false);
		play_media_at_index(mps, first, false, false);
	}
	mark_save_dirty(mps);

	/* So Current File Name is updated */
	update_current_filename_setting(mps, settings);
	mps->first_update = false;
	pthread_mutex_unlock(&mps->mutex);

	free_files(&old_files.da);
	/* R-THR-3: providers are destroyed and created with no lock held; the options reach the running ones */
	start_and_stop_providers(mps, &starts.da, &retired.da, &container_options);
	start_and_stop_kind_rechecks(mps, &kind_questions.da, &kind_retired.da, &container_options);
	for (size_t i = 0; i < option_targets.num; i++)
		pl_provider_set_options(option_targets.array[i], &container_options);
	da_free(option_targets);
	obs_data_array_release(array);
}

static void mps_save(void *data, obs_data_t *settings)
{
	struct media_playlist_source *mps = data;
	pthread_mutex_lock(&mps->mutex);
	/* R-UP-80: until the first update has applied the saved resume point, the settings still hold it, and the
	 * source's own state is empty; a scene-collection save in that window must not overwrite it (nor the schema,
	 * which would skip the migration) */
	if (mps->first_update) {
		pthread_mutex_unlock(&mps->mutex);
		return;
	}
	/* the resume point (R-KEY-2); current_folder_item_filename is no longer written (R-LIST-4). While playback waits
	 * for a folder row to settle, the point it waits for is the one saved. */
	obs_data_set_int(settings, S_SCHEMA_VERSION, SCHEMA_VERSION);
	size_t resume_index = 0;
	if (mps->resume.pending && folder_row(mps, mps->resume.row_uuid, &resume_index)) {
		obs_data_set_int(settings, S_CURRENT_MEDIA_INDEX, resume_index);
		obs_data_set_string(settings, S_CURRENT_ROW_UUID, mps->resume.row_uuid);
		obs_data_set_string(settings, S_CURRENT_ITEM_KEY, mps->resume.item_key ? mps->resume.item_key : "");
		obs_data_set_int(settings, S_CURRENT_ITEM_OCCURRENCE, mps->resume.item_occurrence);
	} else {
		obs_data_set_int(settings, S_CURRENT_MEDIA_INDEX, mps->current_media_index);
		obs_data_set_string(settings, S_CURRENT_ROW_UUID, mps->current_media ? mps->current_media->id : "");
		obs_data_set_string(settings, S_CURRENT_ITEM_KEY, mps->current_item_key ? mps->current_item_key : "");
		obs_data_set_int(settings, S_CURRENT_ITEM_OCCURRENCE, mps->current_item_occurrence);
	}
	update_current_filename_setting(mps, settings);
	pthread_mutex_unlock(&mps->mutex);
	/* R-BEH-7: only a size the child has had, so a source that never played keeps a saved one */
	struct pl_size kept = unpack_size(os_atomic_load_long(&mps->kept_size));
	if (pl_size_known(kept)) {
		obs_data_set_int(settings, S_LAST_WIDTH, kept.width);
		obs_data_set_int(settings, S_LAST_HEIGHT, kept.height);
	}
}

static void missing_file_callback(void *src, const char *new_path, void *data)
{
	struct media_playlist_source *mps = src;
	const char *orig_path = data;

	obs_source_t *source = mps->source;
	obs_data_t *settings = obs_source_get_settings(source);
	obs_data_array_t *files = obs_data_get_array(settings, S_PLAYLIST);

	size_t l = obs_data_array_count(files);
	for (size_t i = 0; i < l; i++) {
		obs_data_t *file = obs_data_array_item(files, i);
		const char *path = obs_data_get_string(file, "value");

		if (strcmp(path, orig_path) == 0) {
			if (new_path && *new_path)
				obs_data_set_string(file, "value", new_path);
			else
				obs_data_array_erase(files, i);

			obs_data_release(file);
			break;
		}

		obs_data_release(file);
	}

	obs_source_update(source, settings);

	obs_data_array_release(files);
	obs_data_release(settings);
}

static obs_missing_files_t *mps_missingfiles(void *data)
{
	struct media_playlist_source *mps = data;
	obs_missing_files_t *missing_files = obs_missing_files_create();

	obs_source_t *source = mps->source;
	obs_data_t *settings = obs_source_get_settings(source);
	obs_data_array_t *files = obs_data_get_array(settings, S_PLAYLIST);
	obs_data_t *row_kinds = obs_data_get_obj(settings, S_ROW_KINDS);

	size_t l = obs_data_array_count(files);
	for (size_t i = 0; i < l; i++) {
		obs_data_t *item = obs_data_array_item(files, i);
		const char *path = obs_data_get_string(item, "value");

		/* R-UP-34: local file rows only; the relocation dialog takes files, an absent folder row waits for its
		 * folder (R-LIST-1), and asking about a share here, by its \\server\share path or a drive letter mapped
		 * to it, would hold up the UI while it is offline */
		if (strcmp(path, "") != 0 && !pl_path_is_unc(path) && !pl_path_on_network_drive(path) &&
		    !saved_folder_kind(row_kinds, obs_data_get_string(item, S_ID), path)) {
			if (!os_file_exists(path) && strstr(path, "://") == NULL) {
				/* R-UP-67: the callback can run long after this, when the settings no longer hold path, so
				 * it gets a copy that lives as long as the source; a path reported before reuses its copy */
				char *owned_path = NULL;
				pthread_mutex_lock(&mps->mutex);
				for (size_t j = 0; j < mps->missing_paths.num && !owned_path; j++) {
					if (strcmp(mps->missing_paths.array[j], path) == 0)
						owned_path = mps->missing_paths.array[j];
				}
				if (!owned_path) {
					owned_path = bstrdup(path);
					da_push_back(mps->missing_paths, &owned_path);
				}
				pthread_mutex_unlock(&mps->mutex);
				obs_missing_file_t *file = obs_missing_file_create(
					path, missing_file_callback, OBS_MISSING_FILE_SOURCE, source, owned_path);

				obs_missing_files_add_file(missing_files, file);
			}
		}

		obs_data_release(item);
	}

	obs_data_release(row_kinds);
	obs_data_array_release(files);
	obs_data_release(settings);

	return missing_files;
}
