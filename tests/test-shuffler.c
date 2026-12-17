/*
obs-playlister (based on Media Playlist Source)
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

/* Runs the upstream shuffler self-tests (the TEST_SHUFFLER block in shuffler.c) and the
 * obs-playlister regression tests below as a ctest executable. shuffler.c is included so the
 * tests can reach its private helpers. NDEBUG is undefined first because every check is an
 * assert(), which release builds would otherwise compile away. */

#undef NDEBUG
#define TEST_SHUFFLER
#include "shuffler.c"

#include <stdio.h>
#include <stdlib.h>
#include <util/platform.h>
#include "test-common.h"

static void print_state(const struct shuffler *shuffler)
{
	fprintf(stderr, "shuffler state: head %zu, next %zu, history %zu, num %zu\n", shuffler->head, shuffler->next,
		shuffler->history, shuffler->shuffled_files.num);
}

/* What every operation keeps: history never drops below head (as shuffler_update_files documents), and next points
 * past the array only when every item is determined, where shuffler_next starts a new cycle */
static void assert_invariant(struct shuffler *shuffler)
{
	bool ok = shuffler->head <= shuffler->history && shuffler->history <= shuffler->shuffled_files.num &&
		  (shuffler->next < shuffler->shuffled_files.num || shuffler->next == shuffler->head);
	if (!ok)
		print_state(shuffler);
	assert(ok);
}

/* What a list update leaves (R-UP-76): the current item, at next - 1, is a determined one or one of the last
 * cycle's history. Previous right after a reshuffle can leave it undetermined, as in VLC's randomizer; that is
 * harmless, and the next update puts it back in range. */
static void assert_next_in_cycle(struct shuffler *shuffler)
{
	bool ok = shuffler->next <= shuffler->head ||
		  (shuffler->next > shuffler->history && shuffler->next < shuffler->shuffled_files.num);
	if (!ok)
		print_state(shuffler);
	assert(ok);
}

static void play_next_items(struct shuffler *shuffler, int count)
{
	for (int i = 0; i < count; i++) {
		assert(shuffler_has_next(shuffler));
		struct media_file_data *item = shuffler_next(shuffler);
		assert(item);
		assert_invariant(shuffler);
	}
}

/* Loop on: plays every item once, then the first item of the second cycle. The other items are the last
 * cycle's history, still unplayed in the new cycle. */
static void setup_second_cycle(struct shuffler *shuffler, struct darray *items, size_t count)
{
	shuffler_init(shuffler);
	shuffler_set_loop(shuffler, true);
	ArrayInit(items, count);
	shuffler_update_files(shuffler, items);

	for (size_t i = 0; i <= count; i++) {
		assert(shuffler_has_next(shuffler));
		struct media_file_data *item = shuffler_next(shuffler);
		assert(item);
	}
	assert(shuffler->head == 1);
	assert(shuffler->next == 1);
	assert(shuffler->history == 1);
}

/* Removes the file that started the second cycle from the list. Only last-cycle history is left, so history
 * becomes 0. The copy shares the other items' strings, so it is freed with da_free. */
static void remove_playing_item(struct shuffler *shuffler, struct darray *items, struct darray *remaining)
{
	DARRAY(struct media_file_data) all;
	DARRAY(struct media_file_data) kept;
	all.da = *items;
	kept.da = *remaining;

	struct media_file_data *playing = shuffler->shuffled_files.array[0];
	for (size_t i = 0; i < all.num; i++) {
		if (&all.array[i] != playing)
			da_push_back(kept, &all.array[i]);
	}
	*remaining = kept.da;

	shuffler_update_files(shuffler, remaining);
	assert(shuffler->shuffled_files.num == all.num - 1);
	assert(shuffler->head == 0);
	assert(shuffler->next == 0);
	assert(shuffler->history == 0);
}

/* R-UP-75: Play Selected File on the only file the second cycle has not played yet empties the last cycle's
 * history (history == num), so the next item starts a new cycle instead of running past the end */
static void test_select_last_history_item(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) items;
	da_init(items);
	setup_second_cycle(&shuffler, &items.da, 2);

	shuffler_select(&shuffler, shuffler.shuffled_files.array[1]);
	assert(shuffler.head == 2);
	assert(shuffler.next == 2);
	assert(shuffler.history == 2);
	play_next_items(&shuffler, 4);

	shuffler_destroy(&shuffler);
	ArrayDestroy(&items.da);
}

/* R-UP-75: with history 0 every item is last-cycle history, so the selection mps_update makes after the list
 * update takes the item out of it, and head never passes history */
static void test_select_with_history_zero(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) items;
	DARRAY(struct media_file_data) remaining;
	da_init(items);
	da_init(remaining);
	setup_second_cycle(&shuffler, &items.da, 3);
	remove_playing_item(&shuffler, &items.da, &remaining.da);

	/* the removed file is not found, so mps_update selects the first file of the list */
	shuffler_select(&shuffler, &remaining.array[0]);
	assert(shuffler.head == 1);
	assert(shuffler.next == 1);
	assert(shuffler.history == 1);
	play_next_items(&shuffler, 6);

	shuffler_destroy(&shuffler);
	da_free(remaining);
	ArrayDestroy(&items.da);
}

/* R-UP-73: a further list update while history is 0 must stop its backward walk at index 0 */
static void test_update_files_with_history_zero(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) items;
	DARRAY(struct media_file_data) remaining;
	da_init(items);
	da_init(remaining);
	setup_second_cycle(&shuffler, &items.da, 3);
	remove_playing_item(&shuffler, &items.da, &remaining.da);

	shuffler_update_files(&shuffler, &remaining.da);
	assert(shuffler.shuffled_files.num == 2);
	assert(shuffler.history == 0);
	assert_invariant(&shuffler);
	play_next_items(&shuffler, 4);

	shuffler_destroy(&shuffler);
	da_free(remaining);
	ArrayDestroy(&items.da);
}

/* R-UP-73: before R-UP-75, shuffler_select_index could leave head == next == num with history == 0, which
 * puts every item in both ranges; removing an item then must not underflow next */
static void test_update_files_with_overlapping_ranges(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) items;
	DARRAY(struct media_file_data) remaining;
	da_init(items);
	da_init(remaining);
	shuffler_init(&shuffler);
	shuffler_set_loop(&shuffler, true);
	ArrayInit(&items.da, 2);
	shuffler_update_files(&shuffler, &items.da);
	shuffler.head = 2;
	shuffler.next = 2;
	shuffler.history = 0;

	/* keep only the first item; the copy shares its strings, so it is freed with da_free */
	da_push_back(remaining, &items.array[0]);
	shuffler_update_files(&shuffler, &remaining.da);
	assert(shuffler.shuffled_files.num == 1);
	assert_invariant(&shuffler);

	for (int i = 0; i < 3; i++) {
		assert(shuffler_has_next(&shuffler));
		struct media_file_data *item = shuffler_next(&shuffler);
		assert(item == &remaining.array[0]);
	}

	shuffler_destroy(&shuffler);
	da_free(remaining);
	ArrayDestroy(&items.da);
}

/* R-UP-76: a finished pass, Previous twice (back into the last cycle's history), then one list update that removes
 * the item the previous pass ended with, and no select after it, as mps_update makes none for an edited current row
 * or an empty current folder. next used to be left at num, and the next shuffler_next read past the array. */
static void test_update_files_without_select_keeps_next_in_range(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) items;
	DARRAY(struct media_file_data) remaining;
	da_init(items);
	da_init(remaining);
	setup_second_cycle(&shuffler, &items.da, 4);

	struct media_file_data *pass_end = shuffler_prev(&shuffler);
	shuffler_prev(&shuffler);
	assert(shuffler.next == 3);
	assert_invariant(&shuffler);
	/* R-UP-84: the current item and the one that follows it, by id, so it holds whatever rand() picked */
	const char *current = shuffler.shuffled_files.array[2]->id;
	const char *following = shuffler.shuffled_files.array[0]->id;

	/* the copy shares the other items' strings, so it is freed with da_free */
	for (size_t i = 0; i < items.num; i++) {
		if (&items.array[i] != pass_end)
			da_push_back(remaining, &items.array[i]);
	}
	shuffler_update_files(&shuffler, &remaining.da);
	assert(shuffler.shuffled_files.num == 3);
	assert_next_in_cycle(&shuffler);
	assert_invariant(&shuffler);
	size_t num = shuffler.shuffled_files.num;
	size_t at = shuffler.next ? shuffler.next - 1 : num - 1;
	bool in_place = strcmp(shuffler.shuffled_files.array[at]->id, current) == 0;
	if (!in_place)
		print_state(&shuffler);
	assert(in_place);
	assert(strcmp(shuffler_next(&shuffler)->id, following) == 0);

	for (int i = 0; i < 8; i++) {
		assert(shuffler_has_next(&shuffler));
		struct media_file_data *item = shuffler_next(&shuffler);
		assert(item >= remaining.array && item < remaining.array + remaining.num);
		assert_invariant(&shuffler);
	}

	shuffler_destroy(&shuffler);
	da_free(remaining);
	ArrayDestroy(&items.da);
}

/* R-UP-76: the clamp leaves a valid next alone. An update with the same items in new storage keeps head, next and
 * history, with the current item determined (one step back) and with it in the last cycle's history (two back). */
static void test_identity_update_keeps_valid_next(void)
{
	for (int back = 1; back <= 2; back++) {
		struct shuffler shuffler;
		DARRAY(struct media_file_data) items;
		DARRAY(struct media_file_data) copy;
		da_init(items);
		da_init(copy);
		setup_second_cycle(&shuffler, &items.da, 4);
		for (int i = 0; i < back; i++)
			shuffler_prev(&shuffler);
		size_t head = shuffler.head, next = shuffler.next, history = shuffler.history;
		if (back == 1)
			assert(next <= head);
		else
			assert(next > history && next < shuffler.shuffled_files.num);

		/* the copy shares the items' strings, so it is freed with da_free */
		da_copy(copy, items);
		shuffler_update_files(&shuffler, &copy.da);
		assert(shuffler.head == head && shuffler.next == next && shuffler.history == history);

		shuffler_destroy(&shuffler);
		da_free(copy);
		ArrayDestroy(&items.da);
	}
}

/* R-UP-82: Previous twice in a later cycle goes back past the cycle's start into the last cycle's history; an update
 * that then adds undetermined items, with no select after it (apply_snapshot makes none), moves that range under
 * next. One item added used to replay the current item; two left next at history, which the R-UP-76 clamp sent back
 * to head, skipping the rest of that history. Checked by id, so it holds whatever rand() picks. */
static void test_update_files_adding_keeps_place_in_history(void)
{
	for (size_t added = 1; added <= 2; added++) {
		struct shuffler shuffler;
		DARRAY(struct media_file_data) items;
		DARRAY(struct media_file_data) grown;
		da_init(items);
		da_init(grown);
		setup_second_cycle(&shuffler, &items.da, 4);
		shuffler_prev(&shuffler);
		shuffler_prev(&shuffler);
		assert(shuffler.next == 3);
		const char *current = shuffler.shuffled_files.array[2]->id;
		const char *following = shuffler.shuffled_files.array[3]->id;

		/* new storage with the same ids (the strings are shared), and new rows "5" and "6" */
		da_copy(grown, items);
		ArrayInitOffset(&grown.da, added, 4);
		shuffler_update_files(&shuffler, &grown.da);
		assert_invariant(&shuffler);
		bool in_place = shuffler.next > 0 &&
				strcmp(shuffler.shuffled_files.array[shuffler.next - 1]->id, current) == 0;
		if (!in_place)
			print_state(&shuffler);
		assert(in_place);
		assert(strcmp(shuffler_next(&shuffler)->id, following) == 0);

		shuffler_destroy(&shuffler);
		for (size_t i = 4; i < grown.num; i++)
			bfree(grown.array[i].id);
		da_free(grown);
		ArrayDestroy(&items.da);
	}
}

/* R-UP-83: loop off, a finished pass leaves the shuffler used up. At the end of the list it is reset with nothing
 * drawn, and the item Play then loads (row 1, or any other) is selected: the rest of the pass plays every other item
 * once, then the list ends. Every size from 1 to 4 and every first item, so no rand() pick can hide a skip. */
static void test_new_pass_after_used_up_pass(void)
{
	for (size_t count = 1; count <= 4; count++) {
		for (size_t first = 0; first < count; first++) {
			struct shuffler shuffler;
			DARRAY(struct media_file_data) items;
			da_init(items);
			shuffler_init(&shuffler);
			ArrayInit(&items.da, count);
			shuffler_update_files(&shuffler, &items.da);
			for (size_t i = 0; i < count; i++)
				shuffler_next(&shuffler);
			assert(!shuffler_has_next(&shuffler));

			shuffler_reshuffle(&shuffler);                   /* end_reached_locked */
			shuffler_select(&shuffler, &items.array[first]); /* start_after_end_locked */
			assert_invariant(&shuffler);
			bool seen[4] = {false, false, false, false};
			seen[first] = true;
			for (size_t i = 1; i < count; i++) {
				assert(shuffler_has_next(&shuffler));
				struct media_file_data *item = shuffler_next(&shuffler);
				size_t idx = (size_t)(item - items.array);
				assert(idx < count && !seen[idx]);
				seen[idx] = true;
				assert_invariant(&shuffler);
			}
			assert(!shuffler_has_next(&shuffler));

			shuffler_destroy(&shuffler);
			ArrayDestroy(&items.da);
		}
	}
}

/* R-KEY-1: folder items with entries match by key and occurrence across a rescan, whatever their file names */
static void test_update_files_matches_keys(void)
{
	struct pl_entry entries[2] = {{.key = "CLIP.MP4", .occurrence = 1}, {.key = "CLIP.MP4", .occurrence = 2}};
	struct pl_entry rescanned_entries[2] = {{.key = "CLIP.MP4", .occurrence = 1},
						{.key = "CLIP.MP4", .occurrence = 2}};
	struct media_file_data items[2] = {{.filename = "clip.mp4", .parent_id = "F", .entry = &entries[0]},
					   {.filename = "CLIP.mp4", .parent_id = "F", .entry = &entries[1]}};
	struct media_file_data rescanned[2] = {{.filename = "a.mp4", .parent_id = "F", .entry = &rescanned_entries[0]},
					       {.filename = "b.mp4", .parent_id = "F", .entry = &rescanned_entries[1]}};
	DARRAY(struct media_file_data) rows;
	DARRAY(struct media_file_data) rescanned_rows;
	da_init(rows);
	da_init(rescanned_rows);
	struct media_file_data row = {.id = "F", .is_folder = true};
	row.folder_items.array = items;
	row.folder_items.num = 2;
	da_push_back(rows, &row);
	struct media_file_data rescanned_row = row;
	rescanned_row.folder_items.array = rescanned;
	da_push_back(rescanned_rows, &rescanned_row);

	struct shuffler shuffler;
	shuffler_init(&shuffler);
	shuffler_set_loop(&shuffler, true);
	shuffler_update_files(&shuffler, &rows.da);
	shuffler_select(&shuffler, &items[1]);
	assert(shuffler.head == 1 && shuffler.shuffled_files.array[0] == &items[1]);

	/* the second CLIP.MP4 is still the selected one, by occurrence, though no file name matches */
	shuffler_update_files(&shuffler, &rescanned_rows.da);
	assert(shuffler.head == 1 && shuffler.shuffled_files.array[0] == &rescanned[1]);
	assert_next_in_cycle(&shuffler);

	/* an item without an entry on either side is matched by file name, as upstream */
	rescanned[1].entry = NULL;
	struct media_file_data by_name[2] = {{.filename = "a.mp4", .parent_id = "F"},
					     {.filename = "b.mp4", .parent_id = "F"}};
	DARRAY(struct media_file_data) by_name_rows;
	da_init(by_name_rows);
	struct media_file_data by_name_row = row;
	by_name_row.folder_items.array = by_name;
	da_push_back(by_name_rows, &by_name_row);
	shuffler_update_files(&shuffler, &by_name_rows.da);
	assert(shuffler.head == 1 && shuffler.shuffled_files.array[0] == &by_name[1]);
	da_free(by_name_rows);

	shuffler_destroy(&shuffler);
	da_free(rows);
	da_free(rescanned_rows);
}

/* A new row for the randomized test: a file row, or a folder row with up to three items */
static void add_random_row(struct darray *rows, size_t *last_id)
{
	DARRAY(struct media_file_data) list;
	struct media_file_data row = {0};
	struct dstr id = {0};
	list.da = *rows;
	dstr_printf(&id, "%zu", ++*last_id);
	row.id = id.array;
	da_init(row.folder_items);
	if (rand() % 3 == 0) {
		row.is_folder = true;
		for (int n = rand() % 4; n > 0; n--) {
			struct media_file_data item = {0};
			struct dstr filename = {0};
			dstr_printf(&filename, "item%zu", ++*last_id);
			item.filename = filename.array;
			item.parent_id = row.id;
			da_push_back(row.folder_items, &item);
		}
	}
	da_push_back(list, &row);
	*rows = list.da;
}

/* A kept row in a list edit, with new folder item storage as mps_update builds it; the folder may lose a file
 * or gain one */
static struct media_file_data copy_row(const struct media_file_data *row, size_t *last_id)
{
	struct media_file_data copy = *row;
	da_init(copy.folder_items);
	for (size_t j = 0; j < row->folder_items.num; j++) {
		if (rand() % 8 == 0)
			continue;
		struct media_file_data item = row->folder_items.array[j];
		item.filename = bstrdup(item.filename);
		da_push_back(copy.folder_items, &item);
	}
	if (row->is_folder && rand() % 8 == 0) {
		struct media_file_data item = {0};
		struct dstr filename = {0};
		dstr_printf(&filename, "item%zu", ++*last_id);
		item.filename = filename.array;
		item.parent_id = copy.id;
		da_push_back(copy.folder_items, &item);
	}
	return copy;
}

static void free_folder_items(struct media_file_data *row)
{
	for (size_t j = 0; j < row->folder_items.num; j++)
		bfree(row->folder_items.array[j].filename);
	da_free(row->folder_items);
}

/* The playable item at flattened position index: a file row or a folder item */
static struct media_file_data *flattened_item(struct darray *rows, size_t index)
{
	DARRAY(struct media_file_data) list;
	list.da = *rows;
	for (size_t i = 0; i < list.num; i++) {
		struct media_file_data *row = &list.array[i];
		size_t count = row->is_folder ? row->folder_items.num : 1;
		if (index < count)
			return row->is_folder ? &row->folder_items.array[index] : row;
		index -= count;
	}
	return NULL;
}

static size_t flattened_count(struct darray *rows)
{
	DARRAY(struct media_file_data) list;
	size_t count = 0;
	list.da = *rows;
	for (size_t i = 0; i < list.num; i++)
		count += list.array[i].is_folder ? list.array[i].folder_items.num : 1;
	return count;
}

static bool is_list_item(struct darray *rows, const struct media_file_data *item)
{
	for (size_t i = 0, count = flattened_count(rows); i < count; i++) {
		if (flattened_item(rows, i) == item)
			return true;
	}
	return false;
}

/* R-UP-73, R-UP-75, R-UP-76: random edits of short lists of file and folder rows (each followed by a loop setting
 * and, usually, a selection, as in mps_update), selections, next and previous keep the invariant, and next and
 * previous return list items */
static bool any_may_play(void *param, const struct media_file_data *item)
{
	(void)param;
	return item != NULL;
}

/* R-UP-94: announcing moves nothing, says the same when asked again, and finds an item whenever one follows */
static struct media_file_data *announce(struct shuffler *shuffler)
{
	struct shuffler before = *shuffler;
	struct media_file_data *item = shuffler_announce_next(shuffler, any_may_play, NULL);
	assert(shuffler->head == before.head && shuffler->next == before.next && shuffler->history == before.history);
	assert((item != NULL) == shuffler_has_next(shuffler));
	assert(shuffler_announce_next(shuffler, any_may_play, NULL) == item);
	return item;
}

static void test_random_operations_keep_invariant(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) rows;
	size_t last_id = 0;
	shuffler_init(&shuffler);
	da_init(rows);
	/* the test's own choices, and the shuffler's draws, are the same on every run */
	srand(20261024);
	pl_random_seed_with(20261024);

	for (int step = 0; step < 50000; step++) {
		int op = rand() % 8;
		size_t playable = flattened_count(&rows.da);
		struct media_file_data *announced = rand() % 2 ? announce(&shuffler) : NULL;
		if (op < 2 || !playable) {
			/* keep each row with probability 3/4, then add up to two new ones */
			DARRAY(struct media_file_data) edited;
			da_init(edited);
			for (size_t i = 0; i < rows.num; i++) {
				if (rand() % 4) {
					struct media_file_data copy = copy_row(&rows.array[i], &last_id);
					da_push_back(edited, &copy);
				}
			}
			for (int added = rand() % 3; added > 0; added--)
				add_random_row(&edited.da, &last_id);

			if (rand() % 8 == 0)
				shuffler_reshuffle(&shuffler); /* shuffle turned on again */
			shuffler_set_loop(&shuffler, rand() % 4 != 0);
			shuffler_update_files(&shuffler, &edited.da);
			assert_next_in_cycle(&shuffler);
			/* the shuffler now points into the edited list; the old rows' folder items and the dropped rows'
			 * ids are unused */
			for (size_t i = 0; i < rows.num; i++) {
				bool kept = false;
				for (size_t j = 0; j < edited.num && !kept; j++)
					kept = edited.array[j].id == rows.array[i].id;
				if (!kept)
					bfree(rows.array[i].id);
				free_folder_items(&rows.array[i]);
			}
			da_free(rows);
			rows.da = edited.da;
			/* mps_update selects the current item, except for an edited current row or an empty current
			 * folder */
			playable = flattened_count(&rows.da);
			if (playable && rand() % 4)
				shuffler_select(&shuffler, flattened_item(&rows.da, rand() % playable));
		} else if (op < 5) {
			if (shuffler_has_next(&shuffler)) {
				struct media_file_data *item = shuffler_next(&shuffler);
				assert(is_list_item(&rows.da, item));
				assert(!announced || item == announced);
			}
		} else if (op < 7) {
			if (shuffler_has_prev(&shuffler)) {
				struct media_file_data *item = shuffler_prev(&shuffler);
				assert(is_list_item(&rows.da, item));
			}
		} else {
			/* Play Selected File: an item announced but not drawn still comes next, unless it is the one */
			struct media_file_data *selected = flattened_item(&rows.da, rand() % playable);
			announced = announce(&shuffler);
			const bool drawn = shuffler.next != shuffler.head; /* after Previous */
			shuffler_select(&shuffler, selected);
			if (announced && !drawn && announced != selected)
				assert(announce(&shuffler) == announced);
		}
		assert_invariant(&shuffler);
	}

	shuffler_destroy(&shuffler);
	for (size_t i = 0; i < rows.num; i++) {
		bfree(rows.array[i].id);
		free_folder_items(&rows.array[i]);
	}
	da_free(rows);
}

/* ---- R-UP-94: the item announced as next ---- */

#define ANNOUNCE_ITEMS 6

static void announce_setup(struct shuffler *shuffler, struct darray *rows)
{
	shuffler_init(shuffler);
	shuffler_set_loop(shuffler, true);
	darray_init(rows);
	ArrayInit(rows, ANNOUNCE_ITEMS);
	shuffler_update_files(shuffler, rows);
}

static size_t place_of(const struct media_file_data *item)
{
	assert(item && item->index < ANNOUNCE_ITEMS);
	return item->index;
}

/* Every pass plays every item once, whatever was announced and whatever the operator jumped to */
static void test_announced_items_stay_in_the_pass(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) rows;
	announce_setup(&shuffler, &rows.da);
	size_t last = ANNOUNCE_ITEMS;
	for (int pass = 0; pass < 2000; pass++) {
		int played[ANNOUNCE_ITEMS] = {0};
		const int jump_at = 1 + rand() % (ANNOUNCE_ITEMS - 1);
		for (int i = 0; i < ANNOUNCE_ITEMS; i++) {
			struct media_file_data *announced = announce(&shuffler);
			struct media_file_data *item = NULL;
			if (i == jump_at) {
				/* to an item that has not played in this pass and is not the announced one, if there is one */
				for (size_t j = 0; j < ANNOUNCE_ITEMS && !item; j++) {
					if (!played[j] && &rows.array[j] != announced)
						item = &rows.array[j];
				}
			}
			if (item) {
				shuffler_select(&shuffler, item);
				assert(announce(&shuffler) == announced);
			} else {
				item = shuffler_next(&shuffler);
				assert(item == announced);
			}
			assert(i > 0 || place_of(item) != last); /* not the same item twice in a row */
			played[place_of(item)]++;
			last = place_of(item);
		}
		for (size_t j = 0; j < ANNOUNCE_ITEMS; j++)
			assert(played[j] == 1);
	}
	shuffler_destroy(&shuffler);
	ArrayDestroy(&rows.da);
}

/* Each item opens a pass, and follows each other item, about equally often */
static void test_announced_items_are_even(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) rows;
	announce_setup(&shuffler, &rows.da);
	const int passes = 60000;
	int opened[ANNOUNCE_ITEMS] = {0};
	int followed[ANNOUNCE_ITEMS][ANNOUNCE_ITEMS] = {{0}};
	for (int pass = 0; pass < passes; pass++) {
		size_t before = ANNOUNCE_ITEMS;
		for (int i = 0; i < ANNOUNCE_ITEMS; i++) {
			announce(&shuffler);
			size_t now = place_of(shuffler_next(&shuffler));
			if (i == 0)
				opened[now]++;
			else
				followed[before][now]++;
			before = now;
		}
	}
	for (size_t a = 0; a < ANNOUNCE_ITEMS; a++) {
		const int open_share = passes / ANNOUNCE_ITEMS;
		assert(opened[a] > open_share * 95 / 100 && opened[a] < open_share * 105 / 100);
		for (size_t b = 0; b < ANNOUNCE_ITEMS; b++) {
			const int follow_share = passes / ANNOUNCE_ITEMS;
			if (a != b)
				assert(followed[a][b] > follow_share * 95 / 100 &&
				       followed[a][b] < follow_share * 105 / 100);
		}
	}
	shuffler_destroy(&shuffler);
	ArrayDestroy(&rows.da);
}

static bool is_not(void *param, const struct media_file_data *item)
{
	return item != param;
}

static void test_announced_item_may_not_play(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) rows;
	announce_setup(&shuffler, &rows.da);
	struct media_file_data *first = announce(&shuffler);
	/* it failed meanwhile: another is announced, and that one comes */
	struct media_file_data *other = shuffler_announce_next(&shuffler, is_not, first);
	assert(other && other != first);
	assert(shuffler_next(&shuffler) == other);
	/* only the failed one is left of the pass: nothing can be named, though something follows */
	for (int i = 2; i < ANNOUNCE_ITEMS; i++) {
		struct media_file_data *next = shuffler_announce_next(&shuffler, is_not, first);
		assert(next && next != first && shuffler_next(&shuffler) == next);
	}
	assert(!shuffler_announce_next(&shuffler, is_not, first) && shuffler_has_next(&shuffler));
	assert(announce(&shuffler) == first);

	/* without loop, nothing follows the last item of the pass */
	shuffler_set_loop(&shuffler, false);
	assert(shuffler_next(&shuffler) == first);
	assert(!announce(&shuffler));
	/* a new pass forgets what was announced for the old one */
	shuffler_set_loop(&shuffler, true);
	assert(announce(&shuffler) != first);
	shuffler_reshuffle(&shuffler);
	assert(!shuffler.announced);
	shuffler_destroy(&shuffler);
	ArrayDestroy(&rows.da);
}

static const struct media_file_data *unplayable[ANNOUNCE_ITEMS];

static bool is_playable(void *param, const struct media_file_data *item)
{
	UNUSED_PARAMETER(param);
	for (size_t i = 0; i < ANNOUNCE_ITEMS; i++) {
		if (unplayable[i] == item)
			return false;
	}
	return true;
}

/* After Previous the next items are drawn already. Those that may not play are passed over, as the source does, and
 * the announced item is the one that comes. */
static void test_announced_after_previous(void)
{
	for (int run = 0; run < 500; run++) {
		struct shuffler shuffler;
		DARRAY(struct media_file_data) rows;
		announce_setup(&shuffler, &rows.da);
		for (size_t i = 0; i < ANNOUNCE_ITEMS; i++)
			unplayable[i] = NULL;
		struct media_file_data *played[4];
		for (int i = 0; i < 4; i++)
			played[i] = shuffler_next(&shuffler);
		for (int i = 0; i < 3; i++)
			shuffler_prev(&shuffler);
		assert(announce(&shuffler) == played[1]);
		/* the one that follows fails, then all that were drawn */
		for (int failed = 0; failed < 3; failed++) {
			unplayable[failed] = played[1 + failed];
			struct media_file_data *announced = shuffler_announce_next(&shuffler, is_playable, NULL);
			assert(announced && is_playable(NULL, announced));
			assert(failed == 2 || announced == played[2 + failed]);
			assert(shuffler_announce_next(&shuffler, is_playable, NULL) == announced);
		}
		struct media_file_data *announced = shuffler_announce_next(&shuffler, is_playable, NULL);
		struct media_file_data *next = shuffler_next(&shuffler);
		while (!is_playable(NULL, next))
			next = shuffler_next(&shuffler);
		assert(next == announced);
		shuffler_destroy(&shuffler);
		ArrayDestroy(&rows.da);
	}
}

/* The announced item stays announced when the list changes around it, and goes with its row */
static void test_announced_item_in_a_new_list(void)
{
	struct shuffler shuffler;
	DARRAY(struct media_file_data) rows;
	DARRAY(struct media_file_data) copy;
	announce_setup(&shuffler, &rows.da);
	play_next_items(&shuffler, 2);
	size_t announced = place_of(announce(&shuffler));
	da_init(copy);
	ArrayDeepCopy(&rows.da, &copy.da);
	shuffler_update_files(&shuffler, &copy.da);
	ArrayDestroy(&rows.da);
	assert(announce(&shuffler) == &copy.array[announced]);

	da_init(rows);
	ArrayDeepCopy(&copy.da, &rows.da);
	bfree(rows.array[announced].id);
	da_free(rows.array[announced].folder_items);
	da_erase(rows, announced);
	shuffler_update_files(&shuffler, &rows.da);
	ArrayDestroy(&copy.da);
	assert(!shuffler.announced);
	struct media_file_data *next = announce(&shuffler);
	assert(next && shuffler_next(&shuffler) == next);
	shuffler_destroy(&shuffler);
	ArrayDestroy(&rows.da);
}

/* ---- Q-05: the indexed match of old items with new ones ---- */

/* Lists of rows and folder items, with entries (as the plugin has them) or without (as upstream's tests have them) */
struct match_list {
	DARRAY(struct media_file_data) rows;
	size_t last_id;
};

static void match_free_item(struct media_file_data *item)
{
	bfree(item->filename);
	if (item->entry) {
		bfree(item->entry->key);
		bfree(item->entry);
	}
}

static void match_free_row(struct media_file_data *row)
{
	for (size_t j = 0; j < row->folder_items.num; j++)
		match_free_item(&row->folder_items.array[j]);
	da_free(row->folder_items);
	bfree(row->id);
}

static void match_free(struct match_list *list)
{
	for (size_t i = 0; i < list->rows.num; i++)
		match_free_row(&list->rows.array[i]);
	da_free(list->rows);
}

static void match_add_item(struct match_list *list, struct media_file_data *row, bool entries)
{
	struct media_file_data item = {0};
	struct dstr name = {0};
	dstr_printf(&name, "item-%zu.mp4", ++list->last_id);
	item.filename = name.array;
	if (entries) {
		item.entry = bzalloc(sizeof(*item.entry));
		/* now and then the same key again, told apart by its occurrence */
		item.entry->key = bstrdup(rand() % 5 ? item.filename : "SAME.MP4");
		item.entry->occurrence = 1;
		for (size_t j = 0; j < row->folder_items.num; j++) {
			const struct pl_entry *other = row->folder_items.array[j].entry;
			if (strcmp(other->key, item.entry->key) == 0 && other->occurrence >= item.entry->occurrence)
				item.entry->occurrence = other->occurrence + 1;
		}
	}
	da_push_back(row->folder_items, &item);
}

static void match_add_row(struct match_list *list, bool folder, bool entries)
{
	struct media_file_data row = {0};
	struct dstr id = {0};
	dstr_printf(&id, "row-%zu", ++list->last_id);
	row.id = id.array;
	row.is_folder = folder;
	da_init(row.folder_items);
	for (int n = folder ? rand() % 6 : 0; n > 0; n--)
		match_add_item(list, &row, entries);
	da_push_back(list->rows, &row);
}

/* a deep copy with its own strings: the old list is freed after the update, as the plugin does */
static void match_copy(struct match_list *dst, const struct match_list *src)
{
	da_init(dst->rows);
	dst->last_id = src->last_id;
	for (size_t i = 0; i < src->rows.num; i++) {
		const struct media_file_data *from = &src->rows.array[i];
		struct media_file_data row = {0};
		row.id = bstrdup(from->id);
		row.is_folder = from->is_folder;
		da_init(row.folder_items);
		for (size_t j = 0; j < from->folder_items.num; j++) {
			const struct media_file_data *item_from = &from->folder_items.array[j];
			struct media_file_data item = {0};
			item.filename = bstrdup(item_from->filename);
			if (item_from->entry) {
				item.entry = bzalloc(sizeof(*item.entry));
				item.entry->key = bstrdup(item_from->entry->key);
				item.entry->occurrence = item_from->entry->occurrence;
			}
			da_push_back(row.folder_items, &item);
		}
		da_push_back(dst->rows, &row);
	}
}

static void match_set_parents(struct match_list *list)
{
	for (size_t i = 0; i < list->rows.num; i++) {
		struct media_file_data *row = &list->rows.array[i];
		row->index = i;
		for (size_t j = 0; j < row->folder_items.num; j++) {
			row->folder_items.array[j].parent = row;
			row->folder_items.array[j].parent_id = row->id;
			row->folder_items.array[j].index = j;
		}
	}
}

/* The index gives exactly what the scan it replaced gave. A shuffler is taken through draws, selections and list
 * changes (rows added, removed and moved, folder items added and removed); at every list change a copy of it is
 * updated with the scan, and the two must agree in head, next, history and every place of the order. */
static void test_indexed_update_matches_the_scan(bool entries)
{
	struct match_list list = {0};
	struct shuffler shuffler;
	da_init(list.rows);
	shuffler_init(&shuffler);
	shuffler_set_loop(&shuffler, true);
	srand(20261120);
	pl_random_seed_with(20261120);
	size_t searched = 0;

	for (int step = 0; step < 6000; step++) {
		struct match_list next;
		match_copy(&next, &list);
		for (int edits = rand() % 4; edits > 0; edits--) {
			int kind = rand() % 7;
			/* the list stays short, so the scan the index is compared with stays quick */
			if (next.rows.num > 24)
				kind = 2;
			if (kind < 2 || !next.rows.num) {
				match_add_row(&next, rand() % 2, entries);
			} else if (kind == 2) {
				size_t at = (size_t)rand() % next.rows.num;
				match_free_row(&next.rows.array[at]);
				da_erase(next.rows, at);
			} else if (kind == 3) {
				size_t from = (size_t)rand() % next.rows.num;
				size_t to = (size_t)rand() % next.rows.num;
				da_move_item(next.rows, from, to);
			} else {
				struct media_file_data *row = &next.rows.array[(size_t)rand() % next.rows.num];
				if (row->is_folder && row->folder_items.num && kind == 4) {
					size_t at = (size_t)rand() % row->folder_items.num;
					match_free_item(&row->folder_items.array[at]);
					da_erase(row->folder_items, at);
				} else if (row->is_folder) {
					match_add_item(&next, row, entries);
				}
			}
		}
		match_set_parents(&next);

		struct shuffler scanned = shuffler;
		da_init(scanned.shuffled_files);
		da_copy(scanned.shuffled_files, shuffler.shuffled_files);
		searched += shuffler.head + (shuffler.shuffled_files.num - shuffler.history);
		shuffler_update_files_(&shuffler, &next.rows.da, true);
		shuffler_update_files_(&scanned, &next.rows.da, false);
		bool same = shuffler.head == scanned.head && shuffler.next == scanned.next &&
			    shuffler.history == scanned.history &&
			    shuffler.shuffled_files.num == scanned.shuffled_files.num;
		for (size_t i = 0; same && i < shuffler.shuffled_files.num; i++)
			same = shuffler.shuffled_files.array[i] == scanned.shuffled_files.array[i];
		if (!same) {
			fprintf(stderr, "step %d: the indexed update differs from the scan\n", step);
			print_state(&shuffler);
			print_state(&scanned);
			assert(false);
		}
		shuffler_destroy(&scanned);
		assert_invariant(&shuffler);
		match_free(&list);
		list = next;

		for (int moves = rand() % 8; moves > 0 && shuffler.shuffled_files.num; moves--) {
			int move = rand() % 5;
			if (move < 3 && shuffler_has_next(&shuffler))
				shuffler_next(&shuffler);
			else if (move == 3 && shuffler_has_prev(&shuffler))
				shuffler_prev(&shuffler);
			else if (move == 4)
				shuffler_select_index(&shuffler, (size_t)rand() % shuffler.shuffled_files.num);
		}
	}
	/* the run did look old items up, and plenty of them */
	assert(searched > 10000);
	shuffler_destroy(&shuffler);
	match_free(&list);
}

/* One list change with all count items drawn, the worst case for the update, timed: the indexed update, or the scan
 * it replaced. The drawn order comes through unchanged, item for item, each now in the changed list. */
static double timed_update(size_t count, bool indexed)
{
	struct match_list list = {0}, changed = {0};
	da_init(list.rows);
	struct media_file_data row = {0};
	row.id = bstrdup("folder");
	row.is_folder = true;
	da_init(row.folder_items);
	for (size_t i = 0; i < count; i++) {
		struct media_file_data item = {0};
		struct dstr name = {0};
		dstr_printf(&name, "a-long-folder-name/clip-%zu.mp4", i);
		item.filename = name.array;
		item.entry = bzalloc(sizeof(*item.entry));
		item.entry->key = bstrdup(item.filename);
		item.entry->occurrence = 1;
		da_push_back(row.folder_items, &item);
	}
	da_push_back(list.rows, &row);
	match_set_parents(&list);

	struct shuffler shuffler;
	shuffler_init(&shuffler);
	shuffler_update_files(&shuffler, &list.rows.da);
	for (size_t i = 0; i < count; i++)
		shuffler_next(&shuffler);
	assert(shuffler.head == count);
	/* the drawn order, by name */
	const char **order = bmalloc(count * sizeof(*order));
	for (size_t i = 0; i < count; i++)
		order[i] = shuffler.shuffled_files.array[i]->filename;

	match_copy(&changed, &list);
	match_set_parents(&changed);
	uint64_t start = os_gettime_ns();
	shuffler_update_files_(&shuffler, &changed.rows.da, indexed);
	double seconds = (double)(os_gettime_ns() - start) / 1e9;
	assert(shuffler.head == count && shuffler.shuffled_files.num == count);
	/* every drawn item kept its place in the order */
	const struct media_file_data *items = changed.rows.array[0].folder_items.array;
	for (size_t i = 0; i < count; i++) {
		const struct media_file_data *item = shuffler.shuffled_files.array[i];
		if (item < items || item >= items + count || strcmp(item->filename, order[i]) != 0) {
			fprintf(stderr, "drawn place %zu: %s, not %s\n", i, item->filename, order[i]);
			assert(false);
		}
	}
	assert_invariant(&shuffler);
	bfree(order);
	shuffler_destroy(&shuffler);
	match_free(&list);
	match_free(&changed);
	return seconds;
}

/* A list change with every item drawn is quick however long the list is: one sort, not a scan per item. The scan
 * grows with the square of the count (20,000 items took it several seconds). A wall-clock limit fails on a slow or
 * busy machine, so the update is timed against the scan on the same machine: with 10,000 items it must be more than
 * five times as quick (here it is about 35 times; the best of three tries counts). 20,000 items get a limit only a
 * broken update reaches. */
static void test_update_files_is_quick(void)
{
	double indexed = 1e9;
	for (int i = 0; i < 3; i++) {
		double seconds = timed_update(10000, true);
		indexed = seconds < indexed ? seconds : indexed;
	}
	double scanned = timed_update(10000, false);
	printf("updating 10000 drawn items: %.4f s, with the scan %.4f s\n", indexed, scanned);
	if (indexed * 5 > scanned) {
		fprintf(stderr, "the update took %.4f s, the scan %.4f s\n", indexed, scanned);
		assert(false);
	}
	double many = timed_update(20000, true);
	printf("updating 20000 drawn items: %.4f s\n", many);
	assert(many < 10.0);
}

int main(void)
{
	pl_test_no_crash_dialogs();

	test_shuffler();
	printf("upstream shuffler self-tests: passed\n");

	printf("test_select_last_history_item\n");
	test_select_last_history_item();
	printf("test_select_with_history_zero\n");
	test_select_with_history_zero();
	printf("test_update_files_with_history_zero\n");
	test_update_files_with_history_zero();
	printf("test_update_files_with_overlapping_ranges\n");
	test_update_files_with_overlapping_ranges();
	printf("test_update_files_without_select_keeps_next_in_range\n");
	test_update_files_without_select_keeps_next_in_range();
	printf("test_update_files_matches_keys\n");
	test_update_files_matches_keys();
	printf("test_identity_update_keeps_valid_next\n");
	test_identity_update_keeps_valid_next();
	printf("test_update_files_adding_keeps_place_in_history\n");
	test_update_files_adding_keeps_place_in_history();
	test_new_pass_after_used_up_pass();
	printf("test_random_operations_keep_invariant\n");
	test_random_operations_keep_invariant();
	printf("announced items\n");
	test_announced_items_stay_in_the_pass();
	test_announced_items_are_even();
	test_announced_item_may_not_play();
	test_announced_after_previous();
	test_announced_item_in_a_new_list();
	printf("test_indexed_update_matches_the_scan\n");
	test_indexed_update_matches_the_scan(true);
	test_indexed_update_matches_the_scan(false);
	printf("test_update_files_is_quick\n");
	test_update_files_is_quick();
	printf("obs-playlister shuffler regression tests: passed\n");
	return 0;
}
