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

/* Adds the checkable Tools menu switch for the daily update check (R-ID-4). */

#ifdef __cplusplus
extern "C" {
#endif

/* Adds the checkable item to OBS's Tools menu when the frontend and updater are ready */
void pl_update_menu_load(void);

#ifdef __cplusplus
}
#endif
