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

#include <QRect>
#include <QSize>
#include <QString>
#include <QWidget>

/* The painted frame of the Playlist dock (R-DOCK-7): a purple elbow at the top left with a bar to the right edge, the
 * title in gold capitals in a gap of that bar, a purple bar down the left side and a deep purple elbow and bar at the
 * bottom. The content is body(), inset inside the bars. */
class ConsoleFrame : public QWidget {
	Q_OBJECT

public:
	explicit ConsoleFrame(QWidget *parent = nullptr);

	/* shown as it is given: the caller makes the capitals */
	void setTitle(const QString &title);
	QString title() const { return title_; }
	QWidget *body() const { return body_; }

	/* the purple part of the top bar between the elbow and the title's gap */
	QRect topBarRect() const;
	/* where body() is */
	QRect bodyRect() const;

	QSize minimumSizeHint() const override;
	QSize sizeHint() const override;

protected:
	bool event(QEvent *event) override;
	void paintEvent(QPaintEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;

private:
	int titleOverhang() const;
	QRect titleRect() const;
	QString shownTitle() const;
	void placeBody();

	QString title_;
	QWidget *body_;
};
