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

/* Row classification (R-LIST-1): the rules apply in order, and only the last one asks the disk; and a plain row's
 * still or media kind by its location (R-DIR-9) */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <util/bmem.h>
#include "test-common.h"

#include "core/row-kind.h"

/* A stand-in disk: these paths are directories, and every question is counted */
struct fake_disk {
	const char *const *directories;
	size_t count;
	int questions;
};

static bool fake_is_directory(const char *path, void *context)
{
	struct fake_disk *disk = context;
	disk->questions++;
	for (size_t i = 0; i < disk->count; i++) {
		if (strcmp(disk->directories[i], path) == 0)
			return true;
	}
	return false;
}

static void expect(const struct pl_filter *filter, const char *path, bool saved_folder, enum pl_row_kind kind,
		   int questions)
{
	static const char *const directories[] = {"C:/media/shows", "C:/media/season.2", "C:/media/clips.mp4",
						  "D:\\renders"};
	struct fake_disk disk = {directories, sizeof(directories) / sizeof(directories[0]), 0};
	enum pl_row_kind found = pl_classify_row(path, saved_folder, filter, fake_is_directory, &disk);
	if (found != kind || disk.questions != questions) {
		fprintf(stderr, "%s (saved folder %d): kind %d, %d disk questions; expected kind %d, %d\n", path,
			saved_folder, found, disk.questions, kind, questions);
		assert(false);
	}
}

static void test_order(void)
{
	struct pl_filter filter;
	pl_filter_parse(&filter, PL_FILTER_DEFAULT);

	/* URLs: never folders and never on disk, whatever was saved; http(s) by extension, the query left out */
	expect(&filter, "https://example.com/show/ep1", false, PL_ROW_REMOTE, 0);
	expect(&filter, "https://example.com/feed", true, PL_ROW_REMOTE, 0);
	expect(&filter, "http://example.com", false, PL_ROW_REMOTE, 0);
	expect(&filter, "https://example.com/show/ep1.mp4?token=a.m3u", false, PL_ROW_FILE, 0);
	expect(&filter, "HTTPS://example.com/clip.MKV", false, PL_ROW_FILE, 0);
	expect(&filter, "https://example.com/list.m3u?x=1.mp4", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "https://example.com/live/index.m3u8", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "http://radio.example.com/listen.PLS", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "https://example.com/doc.pdf", false, PL_ROW_REMOTE, 0);
	/* other schemes go to the child as they are */
	expect(&filter, "rtmp://example.com/live", false, PL_ROW_FILE, 0);
	expect(&filter, "srt://example.com:9000/list.m3u", false, PL_ROW_FILE, 0);

	/* playlist files by extension, without a disk question, before the filter and the disk (R-LIST-1 rule 2) */
	expect(&filter, "C:/lists/show.m3u", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "C:/lists/live.M3U8", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "\\\\server\\share\\radio.pls", false, PL_ROW_PLAYLIST, 0);
	expect(&filter, "C:/lists/gone.m3u", false, PL_ROW_PLAYLIST, 0);
	/* a saved folder kind still wins */
	expect(&filter, "C:/lists/odd.m3u", true, PL_ROW_FOLDER, 0);

	/* a saved folder kind wins without a disk question, even for a name that looks like media or is absent now */
	expect(&filter, "C:/media/gone", true, PL_ROW_FOLDER, 0);
	expect(&filter, "C:/media/clips.mp4", true, PL_ROW_FOLDER, 0);

	/* a media or still extension in the filter is a file without a disk question, in any case */
	expect(&filter, "C:/media/ep1.mp4", false, PL_ROW_FILE, 0);
	expect(&filter, "C:/media/EP1.MKV", false, PL_ROW_FILE, 0);
	expect(&filter, "C:/media/poster.jpeg", false, PL_ROW_FILE, 0);
	/* so is a folder whose name ends in one, unless its kind was saved (R-LIST-1, rule 3) */
	expect(&filter, "C:/media/clips.mp4", false, PL_ROW_FILE, 0);

	/* anything else asks the disk once: a directory is a folder, anything else a file */
	expect(&filter, "C:/media/shows", false, PL_ROW_FOLDER, 1);
	expect(&filter, "C:/media/season.2", false, PL_ROW_FOLDER, 1);
	expect(&filter, "D:\\renders", false, PL_ROW_FOLDER, 1);
	expect(&filter, "C:/media/notes.xyz", false, PL_ROW_FILE, 1);
	expect(&filter, "C:/media/moved", false, PL_ROW_FILE, 1);
	/* a share is a folder without a disk question (its provider decides on its worker), unless the name is media */
	expect(&filter, "\\\\server\\share\\shows", false, PL_ROW_FOLDER, 0);
	expect(&filter, "//server/share/shows", false, PL_ROW_FOLDER, 0);
	expect(&filter, "\\\\?\\UNC\\server\\share\\shows", false, PL_ROW_FOLDER, 0);
	expect(&filter, "\\\\server\\share\\ep1.mp4", false, PL_ROW_FILE, 0);
	/* a prefixed local path is not a share */
	expect(&filter, "\\\\?\\C:\\media\\notes", false, PL_ROW_FILE, 1);
	/* a trailing separator leaves the last component without an extension, so the disk decides */
	expect(&filter, "C:/media/shows/", false, PL_ROW_FILE, 1);
	expect(&filter, "C:/media/clips.mp4\\", false, PL_ROW_FILE, 1);

	pl_filter_free(&filter);
}

static void test_empty_filter(void)
{
	/* an empty filter field is the usual types (core/filter.h), so a media name is a file without the disk */
	struct pl_filter filter;
	pl_filter_parse(&filter, "");
	expect(&filter, "C:/media/ep1.mp4", false, PL_ROW_FILE, 0);
	expect(&filter, "C:/media/clips.mp4", false, PL_ROW_FILE, 0);
	pl_filter_free(&filter);
	/* a filter that names other types only: even a media name goes to the disk */
	pl_filter_parse(&filter, "xyz");
	expect(&filter, "C:/media/ep1.mp4", false, PL_ROW_FILE, 1);
	expect(&filter, "C:/media/clips.mp4", false, PL_ROW_FOLDER, 1);
	pl_filter_free(&filter);
}

static void test_unc(void)
{
	assert(pl_path_is_unc("\\\\server\\share"));
	assert(pl_path_is_unc("//server/share/x"));
	assert(pl_path_is_unc("\\/server\\share"));
	assert(pl_path_is_unc("\\\\?\\UNC\\server\\share"));
	assert(pl_path_is_unc("//?/unc/server/share"));
	assert(!pl_path_is_unc("\\\\?\\C:\\media"));
	assert(!pl_path_is_unc("\\\\.\\C:\\media"));
	assert(!pl_path_is_unc("\\\\?\\"));
	assert(!pl_path_is_unc("\\\\"));
	assert(!pl_path_is_unc("\\\\\\server"));
	assert(!pl_path_is_unc("C:\\media"));
	assert(!pl_path_is_unc("/media"));
	assert(!pl_path_is_unc(""));
}

/* R-DIR-9: a plain URL row is a still by its path's extension, whatever its query or fragment says; a local name keeps
 * "#" and "?", which file names may contain */
static void test_location_kind(void)
{
	assert(pl_location_kind("https://host.example.com/video.mp4?poster=cover.png") == PL_ENTRY_MEDIA);
	assert(pl_location_kind("https://host.example.com/slide.png?token=x") == PL_ENTRY_STILL);
	assert(pl_location_kind("https://host.example.com/slide.JPG#t=1") == PL_ENTRY_STILL);
	assert(pl_location_kind("C:/a/photo#1.png") == PL_ENTRY_STILL);
	assert(pl_location_kind("/home/me/what?.png") == PL_ENTRY_STILL);
	assert(pl_location_kind("https://host.example.com/") == PL_ENTRY_MEDIA);
}

/* R-UP-93: what is known to bring no picture */
static void test_audio_only(void)
{
	assert(pl_location_audio_only("C:/a/song.mp3") && pl_location_audio_only("C:\\a\\Song.WAV"));
	assert(pl_location_audio_only("/music/a.flac") && pl_location_audio_only("a.b.opus"));
	assert(pl_location_audio_only("https://host.example.com/live.aac?token=x#t=1"));
	assert(!pl_location_audio_only("C:/a/clip.mp4") && !pl_location_audio_only("C:/a/both.mka"));
	assert(!pl_location_audio_only("C:/a/cover.png") && !pl_location_audio_only("C:/a/mp3"));
	assert(!pl_location_audio_only("https://radio.example.com/stream"));
	assert(!pl_location_audio_only("https://host.example.com/play?file=a.mp3") && !pl_location_audio_only(""));
}

int main(void)
{
	pl_test_no_crash_dialogs();

	long allocations = bnum_allocs();
	test_order();
	test_empty_filter();
	test_unc();
	test_location_kind();
	test_audio_only();
	assert(bnum_allocs() == allocations);
	printf("row kind tests: passed\n");
	return 0;
}
