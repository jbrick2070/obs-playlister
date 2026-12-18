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

#include "ui/playlist-dock.h"

#include <obs-frontend-api.h>
#include <obs.h>

#include <QApplication>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <algorithm>

#include "core/text.h"
#include "obs/dock-feed.h"
#include "ui/playlist-dock-view.hpp"

namespace {

constexpr const char *kDockId = "obs_playlister_dock";
constexpr const char *kModuleData = "obs-playlister";
constexpr const char *kDockSource = "dock_source";
constexpr int kTickMs = 250;
/* the sources are listed every 4th tick, once a second */
constexpr int kEnumerateEvery = 4;

using SourceChoice = PlaylistDockView::SourceChoice;

bool sameSources(const QList<SourceChoice> &a, const QList<SourceChoice> &b)
{
	if (a.size() != b.size())
		return false;
	for (qsizetype i = 0; i < a.size(); i++) {
		if (a[i].name != b[i].name || a[i].uuid != b[i].uuid)
			return false;
	}
	return true;
}

/* Reads the chosen source for the panel and carries out what is pressed in it (R-DOCK-6). It lives on OBS's UI
 * thread, as a child of the view, and goes with it. It holds only a weak reference to its source. */
class PlaylistDockController : public QObject {
public:
	explicit PlaylistDockController(PlaylistDockView *view) : QObject(view), view_(view)
	{
		timer_.setInterval(kTickMs);
		connect(&timer_, &QTimer::timeout, this, [this]() { tick(); });
		connect(view_, &PlaylistDockView::shownChanged, this, [this](bool shown) { onShown(shown); });
		/* queued: the picker is rebuilt by the choice, which must not happen inside its own signal */
		connect(
			view_, &PlaylistDockView::sourceChosen, this, [this](const QString &uuid) { choose(uuid); },
			Qt::QueuedConnection);
	}

	~PlaylistDockController() override { releaseSource(); }

	/* The only way a choice is made: by a pick, by the scene collection's saved data, or automatically */
	void choose(const QString &uuid)
	{
		chosen_ = uuid;
		releaseSource();
		if (!uuid.isEmpty()) {
			obs_source_t *source = obs_get_source_by_uuid(uuid.toUtf8().constData());
			if (source) {
				weak_ = obs_source_get_weak_source(source);
				obs_source_release(source);
			}
		}
		view_->setSources(sources_, chosen_);
	}

	QString chosen() const { return chosen_; }

	/* the scene collection goes: nothing of it may be held or shown */
	void collectionCleanup()
	{
		releaseSource();
		chosen_.clear();
		sources_.clear();
		view_->setSources({}, {});
	}

	/* another scene collection: the next tick lists its sources at once */
	void collectionChanged() { enumerateNow_ = true; }

	void stop() { timer_.stop(); }

	void releaseSource()
	{
		obs_weak_source_release(weak_);
		weak_ = nullptr;
	}

private:
	void onShown(bool shown)
	{
		if (!shown) {
			timer_.stop();
			return;
		}
		/* the first tick after it is shown does every read */
		fresh_ = true;
		if (!timer_.isActive())
			timer_.start();
		tick();
	}

	void tick()
	{
		ticks_++;
		if (fresh_ || enumerateNow_ || ticks_ % kEnumerateEvery == 0)
			enumerate();
		fresh_ = false;
		enumerateNow_ = false;
	}

	/* The scene collection's Playlisters by name; the picker is rebuilt only when they changed */
	void enumerate()
	{
		QList<SourceChoice> found;
		obs_enum_sources(
			[](void *param, obs_source_t *source) {
				if (pl_dock_is_playlister(source)) {
					auto *list = static_cast<QList<SourceChoice> *>(param);
					list->append({QString::fromUtf8(obs_source_get_name(source)),
						      QString::fromUtf8(obs_source_get_uuid(source))});
				}
				return true;
			},
			&found);
		std::stable_sort(found.begin(), found.end(), [](const SourceChoice &a, const SourceChoice &b) {
			const int byName = a.name.compare(b.name, Qt::CaseInsensitive);
			return byName != 0 ? byName < 0 : a.uuid < b.uuid;
		});
		const bool changed = !sameSources(found, sources_);
		sources_ = found;
		const bool valid = std::any_of(sources_.cbegin(), sources_.cend(),
					       [this](const SourceChoice &source) { return source.uuid == chosen_; });
		if (!valid && !sources_.isEmpty())
			choose(sources_.first().uuid); /* saved with the collection like any choice */
		else if (changed)
			view_->setSources(sources_, valid ? chosen_ : QString());
	}

	PlaylistDockView *view_;
	QTimer timer_;
	QString chosen_;
	obs_weak_source_t *weak_ = nullptr;
	QList<SourceChoice> sources_;
	int ticks_ = 0;
	bool fresh_ = true;
	bool enumerateNow_ = true;
};

/* What teardown needs once the view, and with it the controller, may be gone */
QPointer<PlaylistDockController> g_controller;
bool g_registered = false;
bool g_callbacks = false;
bool g_torn_down = false;

void on_save(obs_data_t *save_data, bool saving, void *unused);
void on_frontend_event(enum obs_frontend_event event, void *unused);

void teardown()
{
	if (g_torn_down)
		return;
	g_torn_down = true;
	if (g_controller)
		g_controller->stop();
	if (g_callbacks) {
		g_callbacks = false;
		obs_frontend_remove_save_callback(on_save, nullptr);
		obs_frontend_remove_event_callback(on_frontend_event, nullptr);
	}
	if (g_controller)
		g_controller->releaseSource();
	if (g_registered) {
		g_registered = false;
		obs_frontend_remove_dock(kDockId); /* OBS deletes the view it adopted, and the controller with it */
	}
	g_controller.clear();
}

/* R-DOCK-3: the choice is kept in the scene collection's module data */
void on_save(obs_data_t *save_data, bool saving, void *unused)
{
	(void)unused;
	if (!g_controller)
		return;
	if (saving) {
		obs_data_t *data = obs_data_create();
		obs_data_set_string(data, kDockSource, g_controller->chosen().toUtf8().constData());
		obs_data_set_obj(save_data, kModuleData, data);
		obs_data_release(data);
		return;
	}
	obs_data_t *data = obs_data_get_obj(save_data, kModuleData);
	const QString uuid = data ? QString::fromUtf8(obs_data_get_string(data, kDockSource)) : QString();
	obs_data_release(data);
	g_controller->choose(uuid);
}

void on_frontend_event(enum obs_frontend_event event, void *unused)
{
	(void)unused;
	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
		if (g_controller)
			g_controller->collectionCleanup();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		if (g_controller)
			g_controller->collectionChanged();
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		teardown();
		break;
	default:
		break;
	}
}

} // namespace

void pl_dock_load(void)
{
	if (g_registered || g_torn_down || !QApplication::instance())
		return;
	auto *view = new PlaylistDockView(QString::fromUtf8(obs_get_locale()));
	auto *controller = new PlaylistDockController(view);
	if (!obs_frontend_add_dock_by_id(kDockId, pl_text("Dock.Title", "Playlister"), view)) {
		delete view; /* OBS did not adopt it (no frontend, or the id is taken); the controller goes with it */
		return;
	}
	g_registered = true;
	g_controller = controller;
	obs_frontend_add_event_callback(on_frontend_event, nullptr);
	obs_frontend_add_save_callback(on_save, nullptr);
	g_callbacks = true;
}

void pl_dock_unload(void)
{
	if (g_registered || g_callbacks)
		teardown();
}
