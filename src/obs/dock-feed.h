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

/* What the Playlist dock reads of a Playlister source (R-DOCK). Each function may be called on any thread, never with
 * the source's list lock held; the caller holds a reference to the source for the whole call. */

#include <obs.h>

#include "core/dock-model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Whether the source is a Playlister (its unversioned id) */
bool pl_dock_is_playlister(obs_source_t *source);
/* Goes up whenever the lines of the Play item list change; -1 when the source is not a Playlister */
long pl_dock_list_revision(obs_source_t *source);
/* What plays and what comes next; the Status block and its level only with with_status, as they cost a walk of
 * every item. False, with now emptied, when the source is not a Playlister. Free with pl_dock_now_free. */
bool pl_dock_read_now(obs_source_t *source, bool with_status, struct pl_dock_now *now);
/* The lines of the Play item list, in its order. False, with list emptied, when the source is not a Playlister. Free
 * with pl_dock_list_free. */
bool pl_dock_read_list(obs_source_t *source, struct pl_dock_list *list);

#ifdef __cplusplus
}
#endif
