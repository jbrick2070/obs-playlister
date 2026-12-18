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

#include <QList>
#include <QString>
#include <QWidget>

class ConsoleFrame;
class QComboBox;
class QHideEvent;
class QLabel;
class QShowEvent;

/* The Playlist dock's panel (R-DOCK): what a person sees and presses, with no OBS call in it. The controller
 * (playlist-dock.cpp) reads the source and fills it; the panel tells it what was pressed. UI thread only. */
class PlaylistDockView : public QWidget {
	Q_OBJECT

public:
	struct SourceChoice {
		QString name;
		QString uuid;
	};

	/* obsLocale: the language OBS runs in, for its capitals (dockCaps) */
	explicit PlaylistDockView(const QString &obsLocale, QWidget *parent = nullptr);

	/* The picker's entries, by name, and the chosen one; emits nothing. With no source the picker is hidden and a line
	 * says to add one; with sources and no chosen uuid among them, a first entry asks to choose. */
	void setSources(const QList<SourceChoice> &sources, const QString &chosenUuid);

	ConsoleFrame *frame() const { return frame_; }
	QComboBox *picker() const { return picker_; }
	QLabel *noSourceLabel() const { return noSource_; }

Q_SIGNALS:
	/* a person (or a test) picked a source in the picker */
	void sourceChosen(const QString &uuid);
	/* the panel was shown or hidden: the controller reads only while it is shown */
	void shownChanged(bool shown);

protected:
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;

private:
	QString caps(const QString &text) const;

	QString locale_;
	ConsoleFrame *frame_;
	QComboBox *picker_;
	QLabel *noSource_;
};
