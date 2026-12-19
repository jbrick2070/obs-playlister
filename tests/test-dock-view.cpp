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

/* The Playlist dock's panel drawn off screen (R-DOCK-10): its parts, its colours and its signals. No OBS runs: the
 * panel makes no OBS call. With PL_DOCK_SCREENSHOTS naming a folder, its pictures are saved there. */

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMouseEvent>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStyle>

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "core/dock-model.h"
#include "core/text.h"

#include "ui/console-frame.hpp"
#include "ui/dock-theme.hpp"
#include "ui/playlist-dock-view.hpp"

#define REQUIRE(cond)                                                                        \
	do {                                                                                 \
		if (!(cond)) {                                                               \
			std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			std::exit(1);                                                        \
		}                                                                            \
	} while (0)

namespace {

using namespace pl_dock_theme;

QString screenshotDir()
{
	return QString::fromLocal8Bit(qgetenv("PL_DOCK_SCREENSHOTS"));
}

void saveShot(QWidget *widget, const char *name)
{
	const QString dir = screenshotDir();
	if (dir.isEmpty())
		return;
	QApplication::processEvents();
	const QPixmap picture = widget->grab();
	REQUIRE(!picture.isNull());
	REQUIRE(picture.save(QDir(dir).filePath(QString::fromLatin1(name)), "PNG"));
	std::printf("  saved %s (%dx%d)\n", name, picture.width(), picture.height());
}

/* the colour at a logical point of a grabbed widget, on any scale */
QColor pixelAt(const QImage &image, const QPoint &point)
{
	const qreal ratio = image.devicePixelRatio();
	return image.pixelColor(qRound(point.x() * ratio + ratio / 2 - 0.5),
				qRound(point.y() * ratio + ratio / 2 - 0.5));
}

void showOffScreen(QWidget *widget)
{
	widget->setAttribute(Qt::WA_DontShowOnScreen, true);
	widget->resize(widget->minimumSizeHint().expandedTo(QSize(320, 160)));
	widget->show();
	QApplication::processEvents();
}

QList<PlaylistDockView::SourceChoice> twoSources()
{
	return {{QStringLiteral("Morning loop"), QStringLiteral("uuid-a")},
		{QStringLiteral("Weiter Clips"), QStringLiteral("uuid-b")}};
}

void testSources()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setSources(twoSources(), QStringLiteral("uuid-b"));
	REQUIRE(view.picker()->count() == 2);
	REQUIRE(view.picker()->currentIndex() == 1);
	REQUIRE(view.picker()->currentData().toString() == QStringLiteral("uuid-b"));
	REQUIRE(view.frame()->title() == QStringLiteral("WEITER CLIPS"));
	REQUIRE(!view.picker()->isHidden());
	REQUIRE(view.noSourceLabel()->isHidden());

	/* no chosen uuid among them: a first entry asks to choose, with no data */
	view.setSources(twoSources(), QStringLiteral("uuid-gone"));
	REQUIRE(view.picker()->count() == 3);
	REQUIRE(view.picker()->currentIndex() == 0);
	REQUIRE(view.picker()->itemData(0).toString().isEmpty());
	REQUIRE(view.picker()->itemText(0) == QStringLiteral("Choose a Playlister"));
	REQUIRE(view.frame()->title() == QStringLiteral("PLAYLISTER"));

	view.setSources(twoSources(), QStringLiteral("uuid-b"));
	showOffScreen(&view);
	saveShot(&view, "dock-sources.png");
}

void testEmpty()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setSources({}, {});
	REQUIRE(view.picker()->isHidden());
	REQUIRE(!view.noSourceLabel()->isHidden());
	REQUIRE(view.noSourceLabel()->text() == QStringLiteral("Add a Playlister under Sources first."));
	REQUIRE(view.frame()->title() == QStringLiteral("PLAYLISTER"));
	showOffScreen(&view);
	REQUIRE(view.noSourceLabel()->isVisible());
	REQUIRE(!view.picker()->isVisible());
	saveShot(&view, "dock-empty.png");
}

void testCaps()
{
	REQUIRE(dockCaps(QStringLiteral("Weiter"), QStringLiteral("de-DE")) == QStringLiteral("WEITER"));
	REQUIRE(dockCaps(QStringLiteral("Döngü"), QStringLiteral("tr-TR")) == QStringLiteral("Döngü"));
}

void testColours()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setSources(twoSources(), QStringLiteral("uuid-a"));
	view.setAttribute(Qt::WA_DontShowOnScreen, true);
	view.resize(view.minimumSizeHint());
	view.show();
	QApplication::processEvents();
	ConsoleFrame *console = view.frame();
	const QImage image = console->grab().toImage();
	REQUIRE(!image.isNull());
	const QRect bar = console->topBarRect();
	REQUIRE(bar.width() >= 2 * kBar);
	REQUIRE(bar.height() == kBar);
	REQUIRE(pixelAt(image, bar.center()) == frame);
	const QRect body = console->bodyRect();
	const QPoint margin(body.left() - kGap, body.center().y());
	REQUIRE(pixelAt(image, margin) == background);
	/* the body is inside the left bar and its margin */
	REQUIRE(body.left() >= kSideBar + 2 * kGap);
}

void testSignals()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	int chosen = 0;
	QString last;
	QObject::connect(&view, &PlaylistDockView::sourceChosen, [&](const QString &uuid) {
		chosen++;
		last = uuid;
	});
	view.setSources(twoSources(), QStringLiteral("uuid-b"));
	view.setSources(twoSources(), QStringLiteral("uuid-a"));
	view.setSources({}, {});
	view.setSources(twoSources(), QStringLiteral("uuid-gone"));
	REQUIRE(chosen == 0);
	view.picker()->setCurrentIndex(2);
	REQUIRE(chosen == 1);
	REQUIRE(last == QStringLiteral("uuid-b"));
	/* the entry that asks to choose carries no source */
	view.picker()->setCurrentIndex(0);
	REQUIRE(chosen == 1);

	int shown = 0;
	int hidden = 0;
	QObject::connect(&view, &PlaylistDockView::shownChanged, [&](bool on) { on ? shown++ : hidden++; });
	view.setAttribute(Qt::WA_DontShowOnScreen, true);
	view.show();
	QApplication::processEvents();
	view.hide();
	QApplication::processEvents();
	REQUIRE(shown == 1 && hidden == 1);
}

/* A pl_dock_now as the feed fills it; the strings stay owned by the caller */
struct pl_dock_now sampleNow(const char *playing, const char *next, bool decided)
{
	struct pl_dock_now now = {};
	now.playing = const_cast<char *>(playing);
	now.next = const_cast<char *>(next);
	now.next_decided = decided;
	return now;
}

/* (a) the names: Next is the shuffle text while undecided, and the end of the list when nothing follows */
void testNow()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setNow(sampleNow("clip-14.mp4", "intro.mov", true));
	REQUIRE(view.nowText() == QStringLiteral("clip-14.mp4"));
	REQUIRE(view.nextText() == QStringLiteral("intro.mov"));
	view.setNow(sampleNow("clip-14.mp4", "", false));
	REQUIRE(view.nextText() == QStringLiteral("chosen when it starts (Shuffle is on)"));
	view.setNow(sampleNow("clip-14.mp4", "", true));
	REQUIRE(view.nextText() == QStringLiteral("End of the list"));
	view.setNow(sampleNow("", "", true));
	REQUIRE(view.nowText() == QStringLiteral("Nothing is playing"));

	/* the status only with has_status; otherwise the last one stays */
	struct pl_dock_now now = sampleNow("clip-14.mp4", "intro.mov", true);
	now.has_status = true;
	now.level = PL_DOCK_WARNING;
	now.status = const_cast<char *>("1 item could not be played");
	view.setNow(now);
	REQUIRE(view.statusText() == QStringLiteral("1 item could not be played"));
	view.setNow(sampleNow("clip-14.mp4", "intro.mov", true));
	REQUIRE(view.statusText() == QStringLiteral("1 item could not be played"));
}

/* (b) the time, the progress and the Play/Pause pill by state; clearSource leaves only Help */
void testMediaState()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setControlsEnabled(true);
	QPushButton *playPause = view.transportPill(DockTransport::PlayPause);
	view.setMediaState(DockMediaState::Playing, 83000, 296000);
	REQUIRE(view.timeLabel()->text() == QStringLiteral("1:23 / 4:56"));
	REQUIRE(view.progressBar()->value() == 280);
	REQUIRE(playPause->text() == QStringLiteral("PAUSE"));
	REQUIRE(playPause->isEnabled());
	REQUIRE(view.stateLabel()->text() == QStringLiteral("PLAYING"));
	view.setMediaState(DockMediaState::Opening, 0, 0);
	REQUIRE(playPause->text() == QStringLiteral("PAUSE"));
	REQUIRE(view.timeLabel()->text() == QStringLiteral("0:00"));
	view.setMediaState(DockMediaState::Stopped, 0, 296000);
	REQUIRE(playPause->text() == QStringLiteral("PLAY"));
	view.setMediaState(DockMediaState::Error, 0, 0);
	REQUIRE(!playPause->isEnabled());
	view.setMediaState(DockMediaState::Paused, 1000, 2000);
	REQUIRE(playPause->isEnabled());
	REQUIRE(playPause->text() == QStringLiteral("PLAY"));

	view.clearSource();
	for (QPushButton *pill : view.pills())
		REQUIRE(pill->isEnabled() == (pill == view.helpPill()));
	REQUIRE(view.nowText() == QStringLiteral("Nothing is playing"));
	REQUIRE(view.nextText().isEmpty());
	REQUIRE(view.timeLabel()->text().isEmpty());
	REQUIRE(view.progressBar()->value() == 0);
}

/* (c) Loop set by the source checks the pill and emits nothing; a click emits once */
void testLoop()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setControlsEnabled(true);
	int toggled = 0;
	bool last = true;
	QObject::connect(&view, &PlaylistDockView::loopToggled, [&](bool on) {
		toggled++;
		last = on;
	});
	struct pl_dock_now now = sampleNow("clip-14.mp4", "intro.mov", true);
	now.loop = true;
	view.setNow(now);
	REQUIRE(view.loopPill()->isChecked());
	REQUIRE(toggled == 0);
	view.loopPill()->click();
	REQUIRE(toggled == 1);
	REQUIRE(!last);
	REQUIRE(!view.loopPill()->isChecked());

	int shuffled = 0;
	QObject::connect(&view, &PlaylistDockView::shuffleToggled, [&](bool) { shuffled++; });
	now.shuffle = true;
	view.setNow(now);
	REQUIRE(view.shufflePill()->isChecked());
	REQUIRE(shuffled == 0);
}

/* (d) each transport pill emits its action; Properties and Help their own signals */
void testTransport()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setControlsEnabled(true);
	QList<DockTransport> pressed;
	QObject::connect(&view, &PlaylistDockView::transportPressed,
			 [&](DockTransport action) { pressed.append(action); });
	const QList<DockTransport> actions = {DockTransport::Previous, DockTransport::PlayPause, DockTransport::Next,
					      DockTransport::Restart, DockTransport::Stop};
	for (DockTransport action : actions)
		view.transportPill(action)->click();
	REQUIRE(pressed == actions);
	int properties = 0;
	int help = 0;
	QObject::connect(&view, &PlaylistDockView::propertiesPressed, [&]() { properties++; });
	QObject::connect(&view, &PlaylistDockView::helpPressed, [&]() { help++; });
	view.propertiesPill()->click();
	view.helpPill()->click();
	REQUIRE(properties == 1 && help == 1);
	/* Help works with no source chosen */
	view.clearSource();
	view.helpPill()->click();
	REQUIRE(help == 2);
}

/* One locale file's Key="Value" lines, for the lookup below */
std::map<std::string, std::string> g_texts;

const char *fileLookup(const char *key)
{
	const auto found = g_texts.find(key);
	return found == g_texts.end() ? nullptr : found->second.c_str();
}

void loadLocale(const QString &path)
{
	g_texts.clear();
	QFile file(path);
	REQUIRE(file.open(QIODevice::ReadOnly | QIODevice::Text));
	while (!file.atEnd()) {
		const QString line = QString::fromUtf8(file.readLine()).trimmed();
		const qsizetype equals = line.indexOf(QLatin1Char('='));
		if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')) ||
		    equals < 1)
			continue;
		QString value = line.mid(equals + 1);
		if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
			value = value.mid(1, value.size() - 2);
		value.replace(QStringLiteral("\\n"), QStringLiteral("\n"))
			.replace(QStringLiteral("\\\""), QStringLiteral("\""));
		g_texts[line.left(equals).toStdString()] = value.toStdString();
	}
	REQUIRE(!g_texts.empty());
	pl_text_set_lookup(fileLookup);
}

/* the panel as it reads a playing list, 320 px wide (starting value: a narrow dock) */
void fillNow(PlaylistDockView &view, size_t waiting = 0)
{
	view.setSources(twoSources(), QStringLiteral("uuid-a"));
	view.setControlsEnabled(true);
	view.setMediaState(DockMediaState::Playing, 83000, 296000);
	struct pl_dock_now now = sampleNow("clip-14.mp4", "intro.mov", true);
	now.loop = true;
	now.has_status = true;
	now.level = PL_DOCK_OK;
	now.status = const_cast<char *>("12 items");
	now.waiting = waiting;
	view.setNow(now);
}

void showNarrow(PlaylistDockView &view)
{
	view.setAttribute(Qt::WA_DontShowOnScreen, true);
	view.resize(320, std::max(view.minimumSizeHint().height(), 420));
	view.show();
	QApplication::processEvents();
}

void testUpdateLine()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	REQUIRE(view.updateLabel()->isHidden());
	view.setUpdateLine(QStringLiteral("1.10.0"));
	REQUIRE(!view.updateLabel()->isHidden());
	REQUIRE(view.updateLabel()->textFormat() == Qt::RichText);
	REQUIRE(!view.updateLabel()->openExternalLinks());
	const QString text = view.updateLabel()->text();
	REQUIRE(text.contains(QStringLiteral("Playlister 1.10.0 is out.")));
	REQUIRE(text.contains(QStringLiteral("href=\"https://github.com/jbrick2070/obs-playlister/releases/latest\"")));
	REQUIRE(text.contains(QStringLiteral("style=\"color: #")));
	int pressed = 0;
	QObject::connect(&view, &PlaylistDockView::updatePressed, [&]() { pressed++; });
	Q_EMIT view.updateLabel()->linkActivated(QStringLiteral("https://example.invalid/"));
	REQUIRE(pressed == 1);
	view.setUpdateLine(QString());
	REQUIRE(view.updateLabel()->isHidden());
	REQUIRE(view.pills().size() == 11);

	fillNow(view);
	view.setUpdateLine(QStringLiteral("1.10.0"));
	showNarrow(view);
	saveShot(&view, "dock-update.png");
}

/* every text that is cut, in every language, is reported before the test fails: one run shows them all */
int g_cut = 0;

void checkPillsFit(const PlaylistDockView &view, const QString &file)
{
	for (QPushButton *pill : view.pills()) {
		if (!pill->isVisible())
			continue;
		const int advance = pill->fontMetrics().horizontalAdvance(pill->text());
		/* the room inside the padding and the border, focused or not */
		if (advance > pill->width() - 2 * (kPillPadX + kPillBorder)) {
			std::fprintf(stderr, "FAIL %s: \"%s\" needs %d px, the pill has %d\n", qPrintable(file),
				     qPrintable(pill->text()), advance, pill->width() - 2 * (kPillPadX + kPillBorder));
			g_cut++;
		}
	}
}

/* (e) every language at 320 px: the panel asks no more, and no pill text is cut */
void testFit()
{
	const QDir dir(QString::fromUtf8(PL_LOCALE_DIR));
	const QStringList files = dir.entryList({QStringLiteral("*.ini")}, QDir::Files, QDir::Name);
	REQUIRE(files.size() == 13);
	for (const QString &name : files) {
		loadLocale(dir.filePath(name));
		PlaylistDockView view(QFileInfo(name).completeBaseName());
		fillNow(view, 1); /* the Apply pill is shown and measured too */
		view.setUpdateLine(QStringLiteral("10.100.1000"));
		REQUIRE(!view.applyPill()->isHidden());
		showNarrow(view);
		REQUIRE(!view.updateLabel()->isHidden());
		if (view.minimumSizeHint().width() > 320) {
			std::fprintf(stderr, "FAIL %s: the panel needs %d px\n", qPrintable(name),
				     view.minimumSizeHint().width());
			g_cut++;
		}
		checkPillsFit(view, name);
		/* the no-browser notice, with its address as one long word, does not widen the panel */
		view.showNotice(QStringLiteral(
			"No web browser opened. The help is at "
			"https://jbrick2070.github.io/streamdeck-fadester/help/playlister.html?lang=ru"));
		QApplication::processEvents();
		REQUIRE(view.noticeLabel()->isVisible());
		if (view.minimumSizeHint().width() > 320) {
			std::fprintf(stderr, "FAIL %s: with the notice the panel needs %d px\n", qPrintable(name),
				     view.minimumSizeHint().width());
			g_cut++;
		}
		view.setMediaState(DockMediaState::Paused, 83000, 296000);
		QApplication::processEvents();
		checkPillsFit(view, name);
		std::printf("  %s measured\n", qPrintable(name));
	}
	pl_text_set_lookup(nullptr);
	REQUIRE(g_cut == 0);
}

/* (f) the Play/Pause pill is gold while it plays; the pictures */
void testNowColours()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	fillNow(view);
	showNarrow(view);
	QPushButton *pill = view.transportPill(DockTransport::PlayPause);
	const QImage image = pill->grab().toImage();
	REQUIRE(!image.isNull());
	REQUIRE(pixelAt(image, QPoint(kPillPadX / 2, pill->height() / 2)) == gold);
	saveShot(&view, "dock-now.png");

	loadLocale(QDir(QString::fromUtf8(PL_LOCALE_DIR)).filePath(QStringLiteral("de-DE.ini")));
	PlaylistDockView german(QStringLiteral("de-DE"));
	fillNow(german);
	showNarrow(german);
	saveShot(&german, "dock-now-de.png");
	pl_text_set_lookup(nullptr);
}

/* The fixture: file row 1, folder items 2-1 to 2-3 (2-2 failed, 2-3 still being written) and a web address row 3 */
struct ListFixture {
	struct pl_dock_line *lines = nullptr;
	size_t count = 0;

	ListFixture()
	{
		char uuidA[] = "row-a", uuidB[] = "row-b", uuidC[] = "row-c";
		char keyA[] = "a.mp4", keyB[] = "b.mp4", keyC[] = "c.mp4";
		char intro[] = "D:/shows/intro.mp4", a[] = "D:/clips/a.mp4", b[] = "D:/clips/b.mp4",
		     c[] = "D:/clips/c.mp4", web[] = "https://user:secret@example.com/live.m3u8?token=x";
		struct pl_dock_raw_line raw[5] = {};
		raw[0] = {uuidA, 0, nullptr, nullptr, intro, 1, 0, 0};
		raw[1] = {uuidB, 1, keyA, nullptr, a, 2, 1, 0};
		raw[2] = {uuidB, 1, keyB, nullptr, b, 2, 2, PL_DOCK_FAILED};
		raw[3] = {uuidB, 1, keyC, nullptr, c, 2, 3, PL_DOCK_PENDING};
		raw[4] = {uuidC, 0, nullptr, nullptr, web, 3, 0, 0};
		struct pl_dock_list list = {raw, 5};
		REQUIRE(pl_dock_lines_build(&list, &lines, &count));
		REQUIRE(count == 5);
	}
	~ListFixture() { pl_dock_lines_free(lines, count); }
	ListFixture(const ListFixture &) = delete;
	ListFixture &operator=(const ListFixture &) = delete;
};

QString placeAt(const PlaylistDockView &view, int row)
{
	return view.listProxy()->index(row, 0).data(DockListModel::PlaceRole).toString();
}

/* (a) and (b): the lines in order, and the find box */
void testList()
{
	ListFixture fixture;
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setLines(fixture.lines, fixture.count);
	REQUIRE(view.listModel()->rowCount() == 5);
	const QStringList places = {QStringLiteral("1"), QStringLiteral("2-1"), QStringLiteral("2-2"),
				    QStringLiteral("2-3"), QStringLiteral("3")};
	for (int row = 0; row < 5; row++)
		REQUIRE(placeAt(view, row) == places[row]);
	/* an address shows no user name, password or query */
	const QString web = view.listModel()->index(4).data(DockListModel::LabelRole).toString();
	REQUIRE(!web.contains(QStringLiteral("secret")) && !web.contains(QStringLiteral("token")));

	view.findBox()->setText(QStringLiteral("2-"));
	REQUIRE(view.listProxy()->rowCount() == 3);
	view.findBox()->setText(QStringLiteral("zzz"));
	REQUIRE(view.listProxy()->rowCount() == 0);
	view.findBox()->setText(QString());
	REQUIRE(view.listProxy()->rowCount() == 5);
	view.findBox()->setText(QStringLiteral("B.MP4"));
	REQUIRE(view.listProxy()->rowCount() == 1);
	REQUIRE(placeAt(view, 0) == QStringLiteral("2-2"));
	view.findBox()->clear();

	/* the list read again keeps the selected line, by its identity */
	view.listView()->setCurrentIndex(view.listProxy()->index(2, 0));
	view.setLines(fixture.lines, fixture.count);
	REQUIRE(view.listView()->currentIndex().data(DockListModel::IdentityRole).toString() ==
		view.listModel()->index(2).data(DockListModel::IdentityRole).toString());
	REQUIRE(view.listView()->currentIndex().row() == 2);

	view.clearSource();
	REQUIRE(view.listModel()->rowCount() == 0);
	REQUIRE(view.findBox()->text().isEmpty());
}

/* (c) the marks, by row and item from 1 */
void testPositions()
{
	ListFixture fixture;
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setLines(fixture.lines, fixture.count);
	view.setPositions(2, 1, false, 2, 3);
	DockListModel *model = view.listModel();
	for (int row = 0; row < 5; row++) {
		REQUIRE(model->index(row).data(DockListModel::PlayingRole).toBool() == (row == 1));
		REQUIRE(model->index(row).data(DockListModel::NextRole).toBool() == (row == 3));
	}
	/* the marks stay on their lines through a new copy of the list */
	view.setLines(fixture.lines, fixture.count);
	REQUIRE(model->index(1).data(DockListModel::PlayingRole).toBool());
	/* an evicted playing item has no mark */
	view.setPositions(2, 1, true, 2, 3);
	for (int row = 0; row < 5; row++)
		REQUIRE(!model->index(row).data(DockListModel::PlayingRole).toBool());
	REQUIRE(model->index(3).data(DockListModel::NextRole).toBool());
}

/* (d) a double-click or Enter plays; a single click only selects */
void testActivate()
{
	ListFixture fixture;
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setControlsEnabled(true);
	view.setLines(fixture.lines, fixture.count);
	showNarrow(view);
	QStringList played;
	QObject::connect(&view, &PlaylistDockView::itemActivated,
			 [&](const QString &identity) { played.append(identity); });
	QListView *list = view.listView();
	const QModelIndex second = view.listProxy()->index(1, 0);
	const QString identity = second.data(DockListModel::IdentityRole).toString();
	REQUIRE(!identity.isEmpty());

	Q_EMIT list->doubleClicked(second);
	REQUIRE(played == QStringList({identity}));

	/* activated fires on a single click under some Linux styles: it plays nothing */
	Q_EMIT list->activated(second);
	REQUIRE(played.size() == 1);

	const QModelIndex third = view.listProxy()->index(2, 0);
	const QPoint at = list->visualRect(third).center();
	REQUIRE(list->viewport()->rect().contains(at));
	const QPointF local(at);
	const QPointF global(list->viewport()->mapToGlobal(at));
	QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(list->viewport(), &press);
	QApplication::sendEvent(list->viewport(), &release);
	REQUIRE(list->currentIndex() == third);
	REQUIRE(played.size() == 1);

	QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
	QApplication::sendEvent(list, &enter);
	REQUIRE(played.size() == 2);
	REQUIRE(played[1] == third.data(DockListModel::IdentityRole).toString());
	QKeyEvent keypad(QEvent::KeyPress, Qt::Key_Enter, Qt::KeypadModifier);
	QApplication::sendEvent(list, &keypad);
	REQUIRE(played.size() == 3);
	/* a held key plays once: its repeats play nothing */
	QKeyEvent held(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QString(), true);
	QApplication::sendEvent(list, &held);
	REQUIRE(played.size() == 3);
}

/* (e) the Apply pill only while changes wait, and its signal */
void testApply()
{
	PlaylistDockView view(QStringLiteral("en-US"));
	view.setControlsEnabled(true);
	int pressed = 0;
	QObject::connect(&view, &PlaylistDockView::applyWaitingPressed, [&]() { pressed++; });
	struct pl_dock_now now = sampleNow("clip-14.mp4", "intro.mov", true);
	view.setNow(now);
	REQUIRE(view.applyPill()->isHidden());
	now.waiting = 1;
	view.setNow(now);
	REQUIRE(!view.applyPill()->isHidden());
	view.applyPill()->click();
	REQUIRE(pressed == 1);
	view.clearSource();
	REQUIRE(view.applyPill()->isHidden());
}

/* (f) 100000 lines in under a second (a starting value), and the picture */
void testLargeList()
{
	constexpr size_t kLines = 100000;
	std::vector<std::string> texts;
	texts.reserve(3 * kLines);
	std::vector<struct pl_dock_line> lines(kLines);
	for (size_t i = 0; i < kLines; i++) {
		texts.push_back("1-" + std::to_string(i + 1));
		texts.push_back("clip-" + std::to_string(i + 1) + ".mp4 (D:/big)");
		texts.push_back("row-a:1:clip-" + std::to_string(i + 1) + ".mp4");
	}
	for (size_t i = 0; i < kLines; i++) {
		lines[i].place = texts[3 * i].data();
		lines[i].label = texts[3 * i + 1].data();
		lines[i].identity = texts[3 * i + 2].data();
		lines[i].row = 1;
		lines[i].item = i + 1;
		lines[i].flags = 0;
	}
	PlaylistDockView view(QStringLiteral("en-US"));
	showNarrow(view);
	QElapsedTimer clock;
	clock.start();
	view.setLines(lines.data(), lines.size());
	view.setPositions(1, kLines, false, 1, 1);
	QApplication::processEvents();
	const qint64 took = clock.elapsed();
	std::printf("  setLines with %zu lines took %lld ms\n", kLines, static_cast<long long>(took));
	REQUIRE(view.listModel()->rowCount() == static_cast<int>(kLines));
	REQUIRE(took < 1000);
	/* Follow scrolled the last line, the playing one, into view */
	const QModelIndex last = view.listProxy()->index(static_cast<int>(kLines) - 1, 0);
	REQUIRE(view.listView()->viewport()->rect().intersects(view.listView()->visualRect(last)));
}

void testListPicture()
{
	ListFixture fixture;
	PlaylistDockView view(QStringLiteral("en-US"));
	fillNow(view);
	showNarrow(view);
	view.setLines(fixture.lines, fixture.count);
	view.setPositions(2, 1, false, 2, 3);
	view.listView()->setCurrentIndex(
		view.listProxy()->index(0, 0)); /* the top line: selecting it scrolls nothing */
	REQUIRE(view.listView()->indexAt(QPoint(0, 0)) == view.listProxy()->index(0, 0));
	saveShot(&view, "dock-list.png");
}

} // namespace

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
	/* OBS 33 runs its UI on Fusion (OBSApp_Themes.cpp, OBSProxyStyle("Fusion")): the panel is drawn on the same */
	QApplication::setStyle(QStringLiteral("Fusion"));
#if defined(_WIN32)
	REQUIRE(QGuiApplication::platformName() == QStringLiteral("windows"));
#elif defined(__APPLE__)
	REQUIRE(QGuiApplication::platformName() == QStringLiteral("cocoa"));
#else
	REQUIRE(QGuiApplication::platformName() == QStringLiteral("offscreen"));
#endif
	testCaps();
	testSources();
	testEmpty();
	testColours();
	testSignals();
	testNow();
	testMediaState();
	testLoop();
	testTransport();
	testUpdateLine();
	testFit();
	testNowColours();
	testList();
	testPositions();
	testActivate();
	testApply();
	testLargeList();
	testListPicture();
	std::printf("test-dock-view: all passed\n");
	return 0;
}
