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

#include "command-queue.h"

/* R-UP-87: what the player does with a change of the child's settings. OBS's media source opens its media again, and
 * starts it, when its speed or its decoder changes, and a URL on any update (obs-ffmpeg-source.c,
 * ffmpeg_source_update). On a child that is paused, stopped or at its end that would put a clip on air that nobody
 * started, so such a change waits: for the next load, which writes every setting, or for the Play that ends a pause.
 * A URL cannot wait in the child: whatever is not written then (restart_on_activate) starts it when the source is shown
 * again. So it is taken out, and the Play that ends the pause opens it again. This is the decision; the player writes
 * the settings. */

enum pl_child_settings_action {
	PL_CHILD_SETTINGS_SEND,      /* write them all now */
	PL_CHILD_SETTINGS_SEND_KEPT, /* write them with the speed and decoder the child has: those two wait */
	PL_CHILD_SETTINGS_TAKE_OUT,  /* take the media out of the child, then write them all */
};

/* What the player knows of the child when the change arrives */
struct pl_child_situation {
	bool loaded;       /* the child has a path */
	bool loaded_url;   /* ... and it is a URL */
	bool child_active; /* libobs counts the child as active (obs_source_active) */
	bool running;      /* the child plays, opens or buffers, and no pause is asked for */
	bool paused;       /* a pause is asked for */
};

/* Whether writing wanted to a child that has applied would open its media again */
bool pl_child_settings_reopen(const struct pl_child_settings *applied, const struct pl_child_settings *wanted,
			      const struct pl_child_situation *situation);

enum pl_child_settings_action pl_child_settings_action(const struct pl_child_settings *applied,
						       const struct pl_child_settings *wanted,
						       const struct pl_child_situation *situation);
