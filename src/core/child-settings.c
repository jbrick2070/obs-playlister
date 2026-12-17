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

#include "child-settings.h"

bool pl_child_settings_reopen(const struct pl_child_settings *applied, const struct pl_child_settings *wanted,
			      const struct pl_child_situation *situation)
{
	if (!situation->loaded)
		return false;
	return situation->loaded_url || applied->speed_percent != wanted->speed_percent ||
	       applied->hw_decode != wanted->hw_decode;
}

enum pl_child_settings_action pl_child_settings_action(const struct pl_child_settings *applied,
						       const struct pl_child_settings *wanted,
						       const struct pl_child_situation *situation)
{
	if (!pl_child_settings_reopen(applied, wanted, situation))
		return PL_CHILD_SETTINGS_SEND;
	/* the child starts what it opened unless it waits to be shown (restart_on_activate, read from the update) */
	bool starts = !wanted->restart_on_activate || situation->child_active;
	/* opened but not started (an item loaded while hidden), or playing anyway: as before */
	if (!starts || situation->running)
		return PL_CHILD_SETTINGS_SEND;
	if (!situation->loaded_url)
		return PL_CHILD_SETTINGS_SEND_KEPT;
	/* any update opens a URL again. One that was stopped or ended has left the child already, so a URL that is in it
	 * and not paused waits to be shown, and the new visibility behavior lets it play now. */
	return situation->paused ? PL_CHILD_SETTINGS_TAKE_OUT : PL_CHILD_SETTINGS_SEND;
}
