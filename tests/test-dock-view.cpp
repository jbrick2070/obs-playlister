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
#include <QGuiApplication>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QString>

#include <cstdio>
#include <cstdlib>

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

} // namespace

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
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
	std::printf("test-dock-view: all passed\n");
	return 0;
}
