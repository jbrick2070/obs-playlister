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

/* What the player does with a change of the child's settings (R-UP-87): a change that would open the media again
 * and start it is written only while the child plays; on a child that is paused, stopped or at its end it waits */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "test-common.h"

#include "core/child-settings.h"

/* the settings a child has: hardware decoding on, speed 100; restart_on_activate as the visibility behavior sets it */
static struct pl_child_settings has(bool restart_on_activate)
{
	struct pl_child_settings settings = {
		.hw_decode = true,
		.close_when_inactive = false,
		.restart_on_activate = restart_on_activate,
		.speed_percent = 100,
	};
	return settings;
}

static enum pl_child_settings_action act(const struct pl_child_settings *applied,
					 const struct pl_child_settings *wanted, bool loaded, bool loaded_url,
					 bool child_active, bool running)
{
	struct pl_child_situation situation = {loaded, loaded_url, child_active, running};
	return pl_child_settings_action(applied, wanted, &situation);
}

static void test_speed_and_decoder(void)
{
	struct pl_child_settings applied = has(true);
	struct pl_child_settings faster = applied;
	faster.speed_percent = 150;
	struct pl_child_settings software = applied;
	software.hw_decode = false;

	/* playing in Program: the clip starts again at once, as the Properties window says (R-UX-3) */
	assert(act(&applied, &faster, true, false, true, true) == PL_CHILD_SETTINGS_SEND);
	assert(act(&applied, &software, true, false, true, true) == PL_CHILD_SETTINGS_SEND);

	/* paused, stopped or at its end in Program: the two that restart wait, the others are written */
	assert(act(&applied, &faster, true, false, true, false) == PL_CHILD_SETTINGS_SEND_KEPT);
	assert(act(&applied, &software, true, false, true, false) == PL_CHILD_SETTINGS_SEND_KEPT);

	/* not in Program under Stop/restart or Stop/play next: the child opens the file and waits to be shown, so the
	 * item loaded for the return gets its speed now */
	assert(act(&applied, &faster, true, false, false, false) == PL_CHILD_SETTINGS_SEND);

	/* not in Program under Pause/unpause or Always play (restart_on_activate off): the child would start it */
	applied = has(false);
	faster = applied;
	faster.speed_percent = 150;
	assert(act(&applied, &faster, true, false, false, false) == PL_CHILD_SETTINGS_SEND_KEPT);
	assert(act(&applied, &faster, true, false, false, true) == PL_CHILD_SETTINGS_SEND);
	assert(act(&applied, &faster, true, false, true, false) == PL_CHILD_SETTINGS_SEND_KEPT);

	/* nothing loaded: nothing can start */
	assert(act(&applied, &faster, false, false, true, false) == PL_CHILD_SETTINGS_SEND);
}

static void test_other_settings(void)
{
	/* close_when_inactive and restart_on_activate alone never restart a file */
	struct pl_child_settings applied = has(true);
	struct pl_child_settings wanted = applied;
	wanted.close_when_inactive = true;
	wanted.restart_on_activate = false;
	assert(act(&applied, &wanted, true, false, true, false) == PL_CHILD_SETTINGS_SEND);
	assert(act(&applied, &wanted, true, false, false, false) == PL_CHILD_SETTINGS_SEND);
	assert(act(&applied, &wanted, true, false, true, true) == PL_CHILD_SETTINGS_SEND);

	/* the visibility behavior and the speed in one update: whether the child starts is read from the new settings */
	wanted.speed_percent = 50;
	assert(act(&applied, &wanted, true, false, false, false) == PL_CHILD_SETTINGS_SEND_KEPT);
	wanted.restart_on_activate = true;
	assert(act(&applied, &wanted, true, false, false, false) == PL_CHILD_SETTINGS_SEND);
}

static void test_url(void)
{
	/* any update opens a URL again, also one that changes nothing the child reads */
	struct pl_child_settings applied = has(true);
	struct pl_child_settings wanted = applied;
	wanted.close_when_inactive = true;
	struct pl_child_situation paused = {.loaded = true, .loaded_url = true, .child_active = true, .paused = true};
	assert(act(&applied, &wanted, true, true, true, true) == PL_CHILD_SETTINGS_SEND);
	assert(pl_child_settings_action(&applied, &wanted, &paused) == PL_CHILD_SETTINGS_TAKE_OUT);
	assert(act(&applied, &wanted, true, true, false, false) == PL_CHILD_SETTINGS_SEND);
	wanted.restart_on_activate = false;
	paused.child_active = false;
	assert(pl_child_settings_action(&applied, &wanted, &paused) == PL_CHILD_SETTINGS_TAKE_OUT);
	/* it waits to be shown, and the behavior changes to Always play: it starts */
	assert(act(&applied, &wanted, true, true, false, false) == PL_CHILD_SETTINGS_SEND);
	/* after a clear nothing is loaded */
	assert(act(&applied, &wanted, false, false, true, false) == PL_CHILD_SETTINGS_SEND);
}

static void test_reopen(void)
{
	struct pl_child_settings applied = has(true);
	struct pl_child_settings wanted = applied;
	struct pl_child_situation file = {.loaded = true};
	struct pl_child_situation url = {.loaded = true, .loaded_url = true};
	struct pl_child_situation nothing = {0};
	assert(!pl_child_settings_reopen(&applied, &wanted, &file));
	assert(pl_child_settings_reopen(&applied, &wanted, &url));
	wanted.speed_percent = 99;
	assert(pl_child_settings_reopen(&applied, &wanted, &file));
	assert(!pl_child_settings_reopen(&applied, &wanted, &nothing));
	wanted = applied;
	wanted.hw_decode = false;
	assert(pl_child_settings_reopen(&applied, &wanted, &file));
}

int main(void)
{
	pl_test_no_crash_dialogs();

	test_speed_and_decoder();
	test_other_settings();
	test_url();
	test_reopen();
	printf("child settings tests: passed\n");
	return 0;
}
