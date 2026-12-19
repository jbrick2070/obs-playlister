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

#include "ui/update-menu.h"

#include <obs-frontend-api.h>

#include <QAction>
#include <QApplication>

#include "core/text.h"
#include "obs/updater.h"

void pl_update_menu_load(void)
{
	if (!QApplication::instance() || !pl_updater_is_open())
		return;
	auto *action = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction(
		pl_text("Update.ToolsCheckDaily", "Playlister: check for updates once a day")));
	if (!action)
		return;
	action->setCheckable(true);
	action->setChecked(pl_updater_enabled());
	QObject::connect(action, &QAction::toggled, [](bool on) { pl_updater_set_enabled(on); });
}
