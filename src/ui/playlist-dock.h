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

/* The Playlist dock in OBS's Docks menu (R-DOCK-1) */

#ifdef __cplusplus
extern "C" {
#endif

/* From obs_module_load: adds the dock when OBS has a frontend */
void pl_dock_load(void);
/* From obs_module_unload: takes the dock away if OBS's exit has not; nothing twice */
void pl_dock_unload(void);

#ifdef __cplusplus
}
#endif
