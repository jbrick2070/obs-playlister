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
#include <QFile>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QString>
#include <QStyle>

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <string>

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
void fillNow(PlaylistDockView &view)
{
	view.setSources(twoSources(), QStringLiteral("uuid-a"));
	view.setControlsEnabled(true);
	view.setMediaState(DockMediaState::Playing, 83000, 296000);
	struct pl_dock_now now = sampleNow("clip-14.mp4", "intro.mov", true);
	now.loop = true;
	now.has_status = true;
	now.level = PL_DOCK_OK;
	now.status = const_cast<char *>("12 items");
	view.setNow(now);
}

void showNarrow(PlaylistDockView &view)
{
	view.setAttribute(Qt::WA_DontShowOnScreen, true);
	view.resize(320, std::max(view.minimumSizeHint().height(), 420));
	view.show();
	QApplication::processEvents();
}

/* no visible pill text is cut */
/* every text that is cut, in every language, is reported before the test fails: one run shows them all */
int g_cut = 0;

void checkPillsFit(const PlaylistDockView &view, const QString &file)
{
	for (QPushButton *pill : view.pills()) {
		if (!pill->isVisible())
			continue;
		const int advance = pill->fontMetrics().horizontalAdvance(pill->text());
		if (advance > pill->width() - 2 * kPillPadX) {
			std::fprintf(stderr, "FAIL %s: \"%s\" needs %d px, the pill has %d\n", qPrintable(file),
				     qPrintable(pill->text()), advance, pill->width() - 2 * kPillPadX);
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
		fillNow(view);
		showNarrow(view);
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
	testFit();
	testNowColours();
	std::printf("test-dock-view: all passed\n");
	return 0;
}
