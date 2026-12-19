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

#include <QAbstractListModel>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QString>
#include <QStyledItemDelegate>
#include <QVector>
#include <QWidget>

#include <cstdint>

#include "core/dock-model.h"

class ConsoleFrame;
class QComboBox;
class QHideEvent;
class QLineEdit;
class QListView;
class QProgressBar;
class QPushButton;
class QShowEvent;
class QSortFilterProxyModel;
class QTimer;

enum class DockMediaState { None, Playing, Opening, Paused, Stopped, Ended, Error };
enum class DockTransport { Previous, PlayPause, Next, Restart, Stop };

/* A label that shows at most maxLines lines of its text, each elided at the right, with the whole text as its tooltip
 * when anything is cut. Its width never holds the panel wide. */
class DockElidedLabel : public QLabel {
public:
	explicit DockElidedLabel(int maxLines = 1, QWidget *parent = nullptr);
	void setFullText(const QString &text);
	QString fullText() const { return full_; }
	QSize minimumSizeHint() const override;
	QSize sizeHint() const override;

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	void refit();
	QString full_;
	int maxLines_;
};

/* A pill whose text keeps its size while it fits and gets smaller, down to 6.5 pt, where the system's font is wider
 * (on Linux the panel falls back to DejaVu): its text is never cut, in any language (R-DOCK-8) */
class DockPill : public QPushButton {
public:
	explicit DockPill(QWidget *parent = nullptr);
	void setPillText(const QString &text);
	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void resizeEvent(QResizeEvent *event) override;

private:
	int textWidth(qreal pointSize) const;
	void refit();
};

/* The lines of the list, as Properties' Play item list has them, with what plays and what comes next. Rows and items
 * count from 1, as in pl_dock_now; row 0 is none. */
class DockListModel : public QAbstractListModel {
public:
	enum Role {
		PlaceRole = Qt::UserRole + 1,
		LabelRole,
		IdentityRole,
		RowRole,
		ItemRole,
		FlagsRole,
		FindRole, /* place and label, what the find box looks in */
		PlayingRole,
		NextRole,
	};

	explicit DockListModel(QObject *parent = nullptr);
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

	/* A copy of the lines (a reset); the marks follow their row and item */
	void setLines(const struct pl_dock_line *lines, size_t count);
	/* The playing and the next line by row and item; dataChanged for the old and new lines only. True when the
	 * playing line changed. */
	bool setPositions(size_t playingRow, size_t playingItem, size_t nextRow, size_t nextItem);
	/* the model row of an identity, or -1 */
	int find(const QString &identity) const;
	/* the model row of the playing line, or -1 */
	int playingLine() const { return playing_; }

private:
	struct Line {
		QString place;
		QString label;
		QString find; /* what the find box searches: made once, not at every key */
		QString identity;
		size_t row = 0;
		size_t item = 0;
		uint32_t flags = 0;
	};
	int lineOf(size_t row, size_t item) const;
	void mark(int line);

	QVector<Line> lines_;
	size_t playingRow_ = 0;
	size_t playingItem_ = 0;
	size_t nextRow_ = 0;
	size_t nextItem_ = 0;
	int playing_ = -1;
	int next_ = -1;
};

/* Paints one line: the place in gold, the label in lilac; the playing line on purple, the next one with a gold bar,
 * a failed one in red and a waiting one dim, each with its word */
class DockLineDelegate : public QStyledItemDelegate {
public:
	explicit DockLineDelegate(QObject *parent = nullptr);
	void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
	/* made once: every painted line uses them */
	QFont font_;
	QFontMetrics metrics_;
	QString failed_;
	QString waiting_;
};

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

	/* The state pill, the time and the progress; Play/Pause reads Pause while it plays or opens */
	void setMediaState(DockMediaState state, int64_t timeMs, int64_t durationMs);
	/* Now playing, Next, Loop and Shuffle; the status lines only when now.has_status (else the last ones stay) */
	void setNow(const struct pl_dock_now &now);
	/* No source: nothing shown, every pill but Help off */
	void clearSource();
	/* A line under the footer that hides again after 10 s */
	void showNotice(const QString &text);
	/* the newer-version line under the footer; an empty version hides it; the same version again changes nothing */
	void setUpdateLine(const QString &version);
	/* Every pill but Help; Play/Pause stays off on an error */
	void setControlsEnabled(bool on);
	/* The list (a reset); the selected line and the top line stay where they were, by identity */
	void setLines(const struct pl_dock_line *lines, size_t count);
	/* The marks; none for the playing item when it was evicted. With Follow on, a new playing line is scrolled into
	 * view. */
	void setPositions(size_t playingRow, size_t playingItem, bool playingEvicted, size_t nextRow, size_t nextItem);

	ConsoleFrame *frame() const { return frame_; }
	QComboBox *picker() const { return picker_; }
	QLabel *noSourceLabel() const { return noSource_; }
	QLabel *stateLabel() const { return state_; }
	QLabel *timeLabel() const { return time_; }
	QProgressBar *progressBar() const { return progress_; }
	QString nowText() const { return nowName_->fullText(); }
	QString nextText() const { return nextName_->fullText(); }
	QString statusText() const { return status_->fullText(); }
	QLabel *updateLabel() const { return update_; }
	QLabel *noticeLabel() const { return notice_; }
	QPushButton *transportPill(DockTransport action) const;
	QPushButton *loopPill() const { return loop_; }
	QPushButton *shufflePill() const { return shuffle_; }
	QPushButton *propertiesPill() const { return properties_; }
	QPushButton *helpPill() const { return help_; }
	QPushButton *followPill() const { return follow_; }
	QPushButton *applyPill() const { return apply_; }
	QLineEdit *findBox() const { return find_; }
	QListView *listView() const { return list_; }
	DockListModel *listModel() const { return model_; }
	QSortFilterProxyModel *listProxy() const { return proxy_; }
	/* every pill, for the tests */
	QList<QPushButton *> pills() const;

Q_SIGNALS:
	/* a person (or a test) picked a source in the picker */
	void sourceChosen(const QString &uuid);
	/* the panel was shown or hidden: the controller reads only while it is shown */
	void shownChanged(bool shown);
	void transportPressed(DockTransport action);
	void loopToggled(bool on);
	void shuffleToggled(bool on);
	void propertiesPressed();
	void helpPressed();
	/* the line's Download link; it carries no address */
	void updatePressed();
	/* a line was double-clicked, or Enter or Return pressed on it */
	void itemActivated(const QString &identity);
	void applyWaitingPressed();

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;

private:
	QString caps(const QString &text) const;
	QPushButton *makePill(const QString &text, const QString &tooltip, const char *role);
	void setPillText(QPushButton *pill, const QString &text);
	void updatePlayPause();
	void setStatus(const QString &text, enum pl_dock_level level);
	void followPlaying();
	void activate(const QModelIndex &index);

	QString locale_;
	ConsoleFrame *frame_;
	QComboBox *picker_;
	QLabel *noSource_;
	QLabel *state_;
	QLabel *time_;
	QProgressBar *progress_;
	DockElidedLabel *nowName_;
	DockElidedLabel *nextName_;
	DockElidedLabel *status_;
	QLabel *update_;
	QLabel *notice_;
	QTimer *noticeTimer_;
	QPushButton *previous_;
	QPushButton *playPause_;
	QPushButton *next_;
	QPushButton *restart_;
	QPushButton *stop_;
	QPushButton *loop_;
	QPushButton *shuffle_;
	QPushButton *properties_;
	QPushButton *help_;
	QPushButton *follow_;
	QPushButton *apply_;
	QLineEdit *find_;
	QListView *list_;
	DockListModel *model_;
	QSortFilterProxyModel *proxy_;
	DockMediaState mediaState_ = DockMediaState::None;
	bool controlsEnabled_ = false;
	/* what the state pill and the status were last styled for: a style sheet is set again only when it changes */
	int styledState_ = -1;
	int styledLevel_ = -1;
	QString updateVersion_;
	QString linkColour_;
};
