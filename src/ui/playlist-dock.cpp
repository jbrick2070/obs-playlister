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
#include <plugin-support.h>
#include <util/dstr.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <algorithm>
#include <cstring>

#include "core/text.h"
#include "obs/dock-feed.h"
#include "obs/help-open.h"
#include "obs/help-url.h"
#include "obs/update-check.h"
#include "obs/updater.h"
#include "ui/playlist-dock-view.hpp"

namespace {

constexpr const char *kDockId = "obs_playlister_dock";
constexpr const char *kModuleData = "obs-playlister";
constexpr const char *kDockSource = "dock_source";
constexpr int kTickMs = 250;
/* the sources are listed every 4th tick, once a second */
constexpr int kEnumerateEvery = 4;
/* what plays and what comes next every 2nd tick, 500 ms */
constexpr int kNowEvery = 2;
/* the status block at least this often while shown */
constexpr qint64 kStatusAtLeastMs = 10000;
/* the list at most this often, and only when its revision changed (starting value) */
constexpr qint64 kListEveryMs = 500;
/* a Loop or Shuffle press shows as pressed this long, whatever a reading says: the source carries the change out at
 * its next video tick, and a reading before that still has the old value */
constexpr qint64 kOptionHeldMs = 1000;

using SourceChoice = PlaylistDockView::SourceChoice;

DockMediaState dockState(enum obs_media_state state)
{
	switch (state) {
	case OBS_MEDIA_STATE_PLAYING:
		return DockMediaState::Playing;
	case OBS_MEDIA_STATE_OPENING:
	case OBS_MEDIA_STATE_BUFFERING:
		return DockMediaState::Opening;
	case OBS_MEDIA_STATE_PAUSED:
		return DockMediaState::Paused;
	case OBS_MEDIA_STATE_STOPPED:
		return DockMediaState::Stopped;
	case OBS_MEDIA_STATE_ENDED:
		return DockMediaState::Ended;
	case OBS_MEDIA_STATE_ERROR:
		return DockMediaState::Error;
	case OBS_MEDIA_STATE_NONE:
	default:
		return DockMediaState::None;
	}
}

/* pl_help_open's later answer, from another thread: it only logs; the panel is not touched there */
void dock_help_waited(void *ctx, bool ok)
{
	(void)ctx;
	if (!ok)
		obs_log(LOG_WARNING, "Help: no web browser opened");
}

void dock_update_waited(void *ctx, bool ok)
{
	(void)ctx;
	if (!ok)
		obs_log(LOG_WARNING, "update check: no web browser opened");
}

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
		connect(view_, &PlaylistDockView::transportPressed, this,
			[this](DockTransport action) { transport(action); });
		connect(view_, &PlaylistDockView::loopToggled, this, [this](bool on) { setOption("loop", on); });
		connect(view_, &PlaylistDockView::shuffleToggled, this, [this](bool on) { setOption("shuffle", on); });
		connect(view_, &PlaylistDockView::propertiesPressed, this, [this]() { openProperties(); });
		connect(view_, &PlaylistDockView::helpPressed, this, [this]() { openHelp(); });
		connect(view_, &PlaylistDockView::updatePressed, this, [this]() { openUpdatePage(); });
		connect(view_, &PlaylistDockView::itemActivated, this,
			[this](const QString &identity) { playItem(identity); });
		connect(view_, &PlaylistDockView::applyWaitingPressed, this, [this]() { applyWaiting(); });
		view_->clearSource();
	}

	~PlaylistDockController() override { releaseSource(); }

	/* The only way a choice is made: by a pick, by the scene collection's saved data, or automatically */
	void choose(const QString &uuid)
	{
		chosen_ = uuid;
		releaseSource();
		if (!uuid.isEmpty()) {
			obs_source_t *source = obs_get_source_by_uuid(uuid.toUtf8().constData());
			/* a saved choice may name a source that is no Playlister: the panel never drives one */
			if (source && pl_dock_is_playlister(source))
				weak_ = obs_source_get_weak_source(source);
			obs_source_release(source); /* takes NULL too */
		}
		view_->setSources(sources_, chosen_);
		forgetReadings();
		/* nothing of the source before stays shown, its list least of all: a double-click there would name an item of
		 * another source; the next tick reads the new one */
		view_->clearSource();
		if (weak_)
			view_->setControlsEnabled(true);
	}

	QString chosen() const { return chosen_; }

	/* the scene collection goes: nothing of it may be held or shown */
	void collectionCleanup()
	{
		releaseSource();
		chosen_.clear();
		sources_.clear();
		view_->setSources({}, {});
		view_->clearSource();
		forgetReadings();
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
		statusDue_ = true;
		if (!timer_.isActive())
			timer_.start();
		pl_updater_moment();
		tick();
	}

	void tick()
	{
		refreshUpdateLine();
		ticks_++;
		const bool fresh = fresh_;
		if (fresh || enumerateNow_ || ticks_ % kEnumerateEvery == 0)
			enumerate();
		fresh_ = false;
		enumerateNow_ = false;
		read(fresh || namesDue_ || ticks_ % kNowEvery == 0);
	}

	/* A strong reference to the chosen source for this tick or press; a source that is gone clears the choice */
	obs_source_t *strongSource()
	{
		if (!weak_)
			return nullptr;
		obs_source_t *source = obs_weak_source_get_source(weak_);
		if (!source) {
			releaseSource();
			chosen_.clear();
			view_->clearSource();
			forgetReadings();
			enumerateNow_ = true;
		}
		return source;
	}

	/* R-DOCK-6: the media state and time every tick; with names, what plays and what comes next, and the status
	 * block only when something it shows may have changed, and at least every 10 s */
	void read(bool names)
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		view_->setMediaState(dockState(obs_source_media_get_state(source)), obs_source_media_get_time(source),
				     obs_source_media_get_duration(source));
		const bool active = obs_source_active(source);
		if (active != lastActive_) {
			lastActive_ = active;
			statusDue_ = true;
		}
		const long revision = pl_dock_list_revision(source);
		if (listDue_ ||
		    (revision != listRevision_ && (!listClock_.isValid() || listClock_.elapsed() >= kListEveryMs)))
			readList(source, revision);
		if (names)
			readNow(source, revision);
		obs_source_release(source);
	}

	/* The whole list, as Properties' Play item list has it; revision was read before it, so a change during the
	 * read brings another read */
	void readList(obs_source_t *source, long revision)
	{
		struct pl_dock_list raw = {};
		if (pl_dock_read_list(source, &raw)) {
			struct pl_dock_line *lines = nullptr;
			size_t count = 0;
			if (pl_dock_lines_build(&raw, &lines, &count))
				view_->setLines(lines, count);
			pl_dock_lines_free(lines, count);
		}
		pl_dock_list_free(&raw);
		listRevision_ = revision;
		listDue_ = false;
		listClock_.start();
	}

	void readNow(obs_source_t *source, long revision)
	{
		namesDue_ = false;
		const bool withStatus = statusDue_ || revision != statusRevision_ || !statusClock_.isValid() ||
					statusClock_.elapsed() >= kStatusAtLeastMs;
		struct pl_dock_now now = {};
		if (pl_dock_read_now(source, withStatus, &now)) {
			const QString playing = QString::fromUtf8(now.playing);
			const QString next = QString::fromUtf8(now.next);
			const bool moved = playing != lastPlaying_ || next != lastNext_ ||
					   now.next_decided != lastDecided_;
			lastPlaying_ = playing;
			lastNext_ = next;
			lastDecided_ = now.next_decided;
			holdOptions(now);
			view_->setNow(now);
			if (withStatus) {
				/* read together with these names: it is current */
				statusDue_ = false;
				statusRevision_ = revision;
				statusClock_.start();
			} else if (moved) {
				/* what plays or comes next changed: the status follows at the next reading */
				statusDue_ = true;
			}
		}
		pl_dock_now_free(&now);
	}

	/* a Loop or Shuffle press stays shown until the source has carried it out */
	void holdOptions(struct pl_dock_now &now)
	{
		if (!optionClock_.isValid())
			return;
		if (optionClock_.elapsed() >= kOptionHeldMs) {
			optionClock_.invalidate();
			holdLoop_ = false;
			holdShuffle_ = false;
			return;
		}
		if (holdLoop_)
			now.loop = heldLoop_;
		if (holdShuffle_)
			now.shuffle = heldShuffle_;
	}

	/* the next reading is a first one */
	void forgetReadings()
	{
		optionClock_.invalidate();
		holdLoop_ = false;
		holdShuffle_ = false;
		namesDue_ = true;
		listDue_ = true;
		listRevision_ = -1;
		listClock_.invalidate();
		statusDue_ = true;
		statusRevision_ = -1;
		statusClock_.invalidate();
		lastPlaying_.clear();
		lastNext_.clear();
		lastDecided_ = true;
	}

	/* the buttons do what OBS's media controls do (R-DOCK-5) */
	void transport(DockTransport action)
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		switch (action) {
		case DockTransport::Previous:
			obs_source_media_previous(source);
			break;
		case DockTransport::Next:
			obs_source_media_next(source);
			break;
		case DockTransport::Restart:
			obs_source_media_restart(source);
			break;
		case DockTransport::Stop:
			obs_source_media_stop(source);
			break;
		case DockTransport::PlayPause:
			playPause(source);
			break;
		}
		obs_source_release(source);
		statusDue_ = true;
	}

	/* by the state at the press, as OBS's Play/Pause, and a clip that is still opening pauses too */
	static void playPause(obs_source_t *source)
	{
		switch (obs_source_media_get_state(source)) {
		case OBS_MEDIA_STATE_STOPPED:
		case OBS_MEDIA_STATE_ENDED:
			obs_source_media_restart(source);
			break;
		case OBS_MEDIA_STATE_PLAYING:
		case OBS_MEDIA_STATE_OPENING:
		case OBS_MEDIA_STATE_BUFFERING:
			/* a pause while a load is pending is queued (R-UP-79) */
			obs_source_media_play_pause(source, true);
			break;
		case OBS_MEDIA_STATE_PAUSED:
		case OBS_MEDIA_STATE_NONE:
			/* from None, Playlister's Play starts the list */
			obs_source_media_play_pause(source, false);
			break;
		case OBS_MEDIA_STATE_ERROR:
		default:
			break;
		}
	}

	/* Loop or Shuffle, as a change in Properties: only that setting, and the source's update runs */
	void setOption(const char *name, bool on)
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		obs_data_t *data = obs_data_create();
		obs_data_set_bool(data, name, on);
		obs_source_update(source, data);
		obs_data_release(data);
		obs_source_release(source);
		if (strcmp(name, "loop") == 0) {
			holdLoop_ = true;
			heldLoop_ = on;
		} else {
			holdShuffle_ = true;
			heldShuffle_ = on;
		}
		optionClock_.start();
		statusDue_ = true;
	}

	void openProperties()
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		obs_frontend_open_source_properties(source);
		obs_source_release(source);
		statusDue_ = true;
	}

	/* a double-click or Enter on a line: play_item. What did not play says so: an item no longer listed (stale; the
	 * list is read again at the next tick), or one that cannot play now (still being written, or nothing to load). */
	void playItem(const QString &identity)
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		calldata_t cd;
		calldata_init(&cd);
		calldata_set_string(&cd, "identity", identity.toUtf8().constData());
		proc_handler_call(obs_source_get_proc_handler(source), "play_item", &cd);
		const bool played = calldata_bool(&cd, "played");
		const bool stale = calldata_bool(&cd, "stale");
		calldata_free(&cd);
		obs_source_release(source);
		if (stale) {
			listDue_ = true;
			view_->showNotice(
				QString::fromUtf8(pl_text("Dock.ItemGone", "That item is no longer in the list.")));
		} else if (!played) {
			view_->showNotice(QString::fromUtf8(
				pl_text("Dock.ItemNotPlayed", "That item cannot be played right now.")));
		}
		namesDue_ = true;
		statusDue_ = true;
	}

	void applyWaiting()
	{
		obs_source_t *source = strongSource();
		if (!source)
			return;
		calldata_t cd;
		calldata_init(&cd);
		proc_handler_call(obs_source_get_proc_handler(source), "apply_waiting", &cd);
		const long long waiting = calldata_int(&cd, "waiting");
		calldata_free(&cd);
		obs_source_release(source);
		view_->showNotice(QString::fromUtf8(
			waiting > 0 ? pl_text("Dock.ApplyingWaiting", "The waiting changes are being applied.")
				    : pl_text("Dock.NothingWaiting", "No changes were waiting.")));
		namesDue_ = true;
		statusDue_ = true;
	}

	/* R-UX-24's page in the web browser; it works with no source chosen */
	void openHelp()
	{
		char url[512];
		pl_help_page_url(obs_get_locale(), PL_HELP_PAGE, url, sizeof(url));
		obs_log(LOG_INFO, "Help: opening %s", url);
		if (pl_help_open(url, dock_help_waited, nullptr) != PL_HELP_OPEN_FAILED)
			return;
		obs_log(LOG_WARNING, "Help: no web browser opened; the help is at %s", url);
		struct dstr notice = {};
		const char *values[] = {url};
		pl_text_cat(&notice, pl_text("HelpNoBrowser", "No web browser opened. The help is at %1"), values, 1);
		view_->showNotice(QString::fromUtf8(notice.array ? notice.array : url));
		dstr_free(&notice);
	}

	void refreshUpdateLine()
	{
		char version[PL_VERSION_TEXT_SIZE];
		view_->setUpdateLine(pl_updater_newer(version, sizeof(version)) ? QString::fromUtf8(version)
										: QString());
	}

	void openUpdatePage()
	{
		obs_log(LOG_INFO, "update check: opening %s", PL_UPDATE_PAGE_URL);
		if (pl_help_open(PL_UPDATE_PAGE_URL, dock_update_waited, nullptr) != PL_HELP_OPEN_FAILED)
			return;
		obs_log(LOG_WARNING, "update check: no web browser opened; the download page is at %s",
			PL_UPDATE_PAGE_URL);
		struct dstr notice = {};
		const char *values[] = {PL_UPDATE_PAGE_URL};
		pl_text_cat(&notice, pl_text("Update.NoBrowser", "No web browser opened. The download page is at %1"),
			    values, 1);
		view_->showNotice(QString::fromUtf8(notice.array ? notice.array : PL_UPDATE_PAGE_URL));
		dstr_free(&notice);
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
	/* the status block: read at the next reading, the list revision and the time of the last read */
	bool statusDue_ = true;
	long statusRevision_ = -1;
	QElapsedTimer statusClock_;
	bool lastActive_ = false;
	QString lastPlaying_;
	QString lastNext_;
	bool lastDecided_ = true;
	/* the names at the next tick, not the 2nd */
	bool namesDue_ = true;
	/* the list: read at the next tick, the revision and the time of the last read */
	bool listDue_ = true;
	long listRevision_ = -1;
	QElapsedTimer listClock_;
	/* a Loop or Shuffle press: which, its value, and when (kOptionHeldMs) */
	bool holdLoop_ = false;
	bool heldLoop_ = false;
	bool holdShuffle_ = false;
	bool heldShuffle_ = false;
	QElapsedTimer optionClock_;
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
