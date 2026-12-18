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

#include "ui/playlist-dock-view.hpp"

#include <QComboBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

#include "core/text.h"
#include "ui/console-frame.hpp"
#include "ui/dock-theme.hpp"

using namespace pl_dock_theme;

namespace {

constexpr int kNoticeMs = 10000;
/* a pill's text size, and the smallest it gets where the font is wider */
constexpr qreal kPillPoints = 9;
constexpr qreal kPillMinPoints = 6.5;

QFont pillFont(qreal points)
{
	QFont font = dockFont(9, true);
	font.setPointSizeF(points);
	return font;
}

QString qtext(const char *translated)
{
	return QString::fromUtf8(translated);
}

QString panelStyleSheet()
{
	/* on the panel only, never on the application (R-DOCK-7) */
	const QString pill = QStringLiteral("QPushButton[pill=\"%1\"] { background: %2; color: %3; }");
	QString sheet =
		QStringLiteral(
			"QLabel { color: %1; background: transparent; }"
			"QComboBox { color: %1; background: %2; border: 1px solid %3; border-radius: %4px;"
			" padding: 2px %5px; }"
			"QComboBox:focus { border-color: %6; }"
			"QComboBox QAbstractItemView { color: %1; background: %2; selection-background-color: %3;"
			" selection-color: %7; }"
			"QProgressBar { background: %2; border: none; border-radius: 3px; }"
			"QProgressBar::chunk { background: %6; border-radius: 3px; }"
			"QPushButton { border: none; border-radius: %4px; padding: 2px %5px; min-height: %8px; }")
			.arg(pl_dock_theme::text.name(), track.name(), frame.name(), QString::number(kPillRadius),
			     QString::number(kPillPadX), gold.name(), onColor.name(),
			     QString::number(2 * kPillRadius - 4));
	sheet += pill.arg(QStringLiteral("gold"), gold.name(), onColor.name());
	sheet += pill.arg(QStringLiteral("frame"), frame.name(), onColor.name());
	sheet += pill.arg(QStringLiteral("deep"), deep.name(), onColor.name());
	sheet += pill.arg(QStringLiteral("lilac"), lilac.name(), onColor.name());
	sheet += pill.arg(QStringLiteral("toggle"), track.name(), lilac.name());
	sheet += QStringLiteral("QPushButton[pill=\"toggle\"]:checked { background: %1; color: %2; }")
			 .arg(gold.name(), onColor.name());
	sheet += QStringLiteral("QPushButton:disabled, QPushButton[pill=\"toggle\"]:checked:disabled"
				" { background: %1; color: %2; }")
			 .arg(track.name(), dim.name());
	sheet += QStringLiteral("QPushButton:focus { outline: none; border: 1px solid %1; }")
			 .arg(pl_dock_theme::text.name());
	return sheet;
}

QString stateWord(DockMediaState state)
{
	switch (state) {
	case DockMediaState::Playing:
		return qtext(pl_text("Dock.State.Playing", "Playing"));
	case DockMediaState::Opening:
		return qtext(pl_text("Dock.State.Opening", "Opening"));
	case DockMediaState::Paused:
		return qtext(pl_text("Dock.State.Paused", "Paused"));
	case DockMediaState::Stopped:
		return qtext(pl_text("Dock.State.Stopped", "Stopped"));
	case DockMediaState::Ended:
		return qtext(pl_text("Dock.State.Ended", "Ended"));
	case DockMediaState::Error:
		return qtext(pl_text("Dock.State.Error", "Error"));
	case DockMediaState::None:
	default:
		return qtext(pl_text("Dock.State.None", "Idle"));
	}
}

QColor stateColour(DockMediaState state)
{
	switch (state) {
	case DockMediaState::Playing:
		return gold;
	case DockMediaState::Paused:
	case DockMediaState::Opening:
		return lilac;
	case DockMediaState::Error:
		return error;
	default:
		return deep;
	}
}

QLabel *caption(const QString &words)
{
	auto *label = new QLabel(words);
	label->setFont(dockFont(8, false));
	label->setStyleSheet(QStringLiteral("color: %1;").arg(lilac.name()));
	return label;
}

} // namespace

DockPill::DockPill(QWidget *parent) : QPushButton(parent)
{
	setFont(pillFont(kPillPoints));
}

int DockPill::textWidth(qreal pointSize) const
{
	return QFontMetrics(pillFont(pointSize)).horizontalAdvance(text());
}

void DockPill::setPillText(const QString &words)
{
	setText(words);
	updateGeometry();
	refit();
}

/* by the full size, and the room the text needs at its smallest */
QSize DockPill::sizeHint() const
{
	return QSize(textWidth(kPillPoints) + 2 * kPillPadX, QPushButton::sizeHint().height());
}

QSize DockPill::minimumSizeHint() const
{
	return QSize(textWidth(kPillMinPoints) + 2 * kPillPadX, QPushButton::minimumSizeHint().height());
}

void DockPill::resizeEvent(QResizeEvent *event)
{
	QPushButton::resizeEvent(event);
	refit();
}

void DockPill::refit()
{
	const int room = width() - 2 * kPillPadX;
	qreal points = kPillPoints;
	while (points > kPillMinPoints && textWidth(points) > room)
		points -= 0.5;
	if (font().pointSizeF() != points)
		setFont(pillFont(points));
}

DockElidedLabel::DockElidedLabel(int maxLines, QWidget *parent) : QLabel(parent), maxLines_(maxLines < 1 ? 1 : maxLines)
{
	setTextFormat(Qt::PlainText);
	setWordWrap(false);
}

void DockElidedLabel::setFullText(const QString &text)
{
	full_ = text;
	refit();
	updateGeometry();
}

QSize DockElidedLabel::minimumSizeHint() const
{
	const int lines = std::max<qsizetype>(1, std::min<qsizetype>(maxLines_, full_.split(QLatin1Char('\n')).size()));
	return QSize(0, fontMetrics().lineSpacing() * lines + contentsMargins().top() + contentsMargins().bottom());
}

QSize DockElidedLabel::sizeHint() const
{
	return minimumSizeHint();
}

void DockElidedLabel::resizeEvent(QResizeEvent *event)
{
	QLabel::resizeEvent(event);
	refit();
}

void DockElidedLabel::refit()
{
	const QFontMetrics metrics(font());
	const int room = std::max(0, contentsRect().width());
	const QStringList lines = full_.split(QLatin1Char('\n'));
	QStringList shown;
	bool cut = lines.size() > maxLines_;
	for (qsizetype i = 0; i < lines.size() && i < maxLines_; i++) {
		QString line = lines[i];
		if (i == maxLines_ - 1 && lines.size() > maxLines_)
			line += QStringLiteral(" …");
		const QString elided = metrics.elidedText(line, Qt::ElideRight, room);
		cut = cut || elided != line;
		shown << elided;
	}
	QLabel::setText(shown.join(QLatin1Char('\n')));
	setToolTip(cut ? full_ : QString());
}

PlaylistDockView::PlaylistDockView(const QString &obsLocale, QWidget *parent)
	: QWidget(parent),
	  locale_(obsLocale),
	  frame_(new ConsoleFrame(this)),
	  picker_(new QComboBox),
	  noSource_(new QLabel),
	  state_(new QLabel),
	  time_(new QLabel),
	  progress_(new QProgressBar),
	  nowName_(new DockElidedLabel(1)),
	  nextName_(new DockElidedLabel(1)),
	  status_(new DockElidedLabel(3)),
	  notice_(new QLabel),
	  noticeTimer_(new QTimer(this))
{
	setObjectName(QStringLiteral("plDockView"));
	setStyleSheet(panelStyleSheet());

	auto *outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	outer->setSpacing(0);
	outer->addWidget(frame_);

	picker_->setObjectName(QStringLiteral("plDockPicker"));
	picker_->setFont(dockFont(11, false));
	picker_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
	picker_->setMinimumContentsLength(12);
	noSource_->setObjectName(QStringLiteral("plDockNoSource"));
	noSource_->setFont(dockFont(11, false));
	noSource_->setWordWrap(true);
	noSource_->setText(qtext(pl_text("Dock.NoSource", "Add a Playlister under Sources first.")));

	state_->setObjectName(QStringLiteral("plDockState"));
	state_->setFont(dockFont(8, true));
	state_->setAlignment(Qt::AlignCenter);
	time_->setObjectName(QStringLiteral("plDockTime"));
	time_->setFont(dockFont(10, false));
	time_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	auto *stateRow = new QHBoxLayout;
	stateRow->setContentsMargins(0, 0, 0, 0);
	stateRow->addWidget(state_);
	stateRow->addStretch(1);
	stateRow->addWidget(time_);

	progress_->setObjectName(QStringLiteral("plDockProgress"));
	progress_->setRange(0, 1000);
	progress_->setTextVisible(false);
	progress_->setFixedHeight(6);

	nowName_->setObjectName(QStringLiteral("plDockNow"));
	nowName_->setFont(dockFont(11, false));
	nextName_->setObjectName(QStringLiteral("plDockNext"));
	nextName_->setFont(dockFont(11, false));
	nextName_->setStyleSheet(QStringLiteral("color: %1;").arg(gold.name()));
	status_->setObjectName(QStringLiteral("plDockStatus"));
	status_->setFont(dockFont(8, false));
	notice_->setObjectName(QStringLiteral("plDockNotice"));
	notice_->setFont(dockFont(8, false));
	notice_->setWordWrap(true);
	/* plain text that can be selected: the help address can be copied where no browser opens */
	notice_->setTextFormat(Qt::PlainText);
	notice_->setTextInteractionFlags(Qt::TextSelectableByMouse);
	/* an address is one long word: it must not hold the panel wide (its right-click menu copies all of it) */
	notice_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	notice_->setStyleSheet(QStringLiteral("color: %1;").arg(gold.name()));
	notice_->setVisible(false);
	noticeTimer_->setSingleShot(true);
	noticeTimer_->setInterval(kNoticeMs);
	connect(noticeTimer_, &QTimer::timeout, notice_, &QWidget::hide);

	previous_ = makePill(qtext(pl_text("Dock.Previous", "Previous")), qtext(pl_text("PlaylistPrev", "Previous")),
			     "frame");
	playPause_ = makePill(qtext(pl_text("Dock.Play", "Play")), qtext(pl_text("PlayPause", "Play/Pause")), "gold");
	next_ = makePill(qtext(pl_text("Dock.Next", "Next")), qtext(pl_text("PlaylistNext", "Next")), "frame");
	restart_ = makePill(qtext(pl_text("Restart", "Restart")), qtext(pl_text("Restart", "Restart")), "deep");
	stop_ = makePill(qtext(pl_text("Stop", "Stop")), qtext(pl_text("Stop", "Stop")), "deep");
	loop_ = makePill(qtext(pl_text("Dock.Loop", "Loop")), qtext(pl_text("LoopPlaylist", "Loop playlist")),
			 "toggle");
	shuffle_ = makePill(qtext(pl_text("Dock.Shuffle", "Shuffle")), qtext(pl_text("Shuffle", "Shuffle")), "toggle");
	properties_ = makePill(qtext(pl_text("Dock.Properties", "Properties")),
			       qtext(pl_text("Dock.Properties", "Properties")), "lilac");
	help_ = makePill(qtext(pl_text("Help", "Help")),
			 qtext(pl_text("Help.Tooltip", "Open Fadester Help about Playlister in your web browser")),
			 "lilac");
	loop_->setCheckable(true);
	shuffle_->setCheckable(true);

	auto *grid = new QGridLayout;
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setHorizontalSpacing(kGap);
	grid->setVerticalSpacing(kGap);
	for (int column = 0; column < 6; column++)
		grid->setColumnStretch(column, 1);
	grid->addWidget(previous_, 0, 0, 1, 2);
	grid->addWidget(playPause_, 0, 2, 1, 2);
	grid->addWidget(next_, 0, 4, 1, 2);
	grid->addWidget(restart_, 1, 0, 1, 3);
	grid->addWidget(stop_, 1, 3, 1, 3);
	grid->addWidget(loop_, 2, 0, 1, 3);
	grid->addWidget(shuffle_, 2, 3, 1, 3);

	auto *footer = new QHBoxLayout;
	footer->setContentsMargins(0, 0, 0, 0);
	footer->setSpacing(kGap);
	footer->addWidget(properties_, 1);
	footer->addWidget(help_, 1);

	auto *body = new QVBoxLayout(frame_->body());
	body->setContentsMargins(0, 0, 0, 0);
	body->setSpacing(kGap);
	body->addWidget(picker_);
	body->addWidget(noSource_);
	body->addLayout(stateRow);
	body->addWidget(progress_);
	body->addWidget(caption(caps(qtext(pl_text("CurrentFileName", "Now playing")))));
	body->addWidget(nowName_);
	body->addWidget(caption(caps(qtext(pl_text("NextFileName", "Next")))));
	body->addWidget(nextName_);
	body->addStretch(1);
	body->addLayout(grid);
	body->addWidget(status_);
	body->addLayout(footer);
	body->addWidget(notice_);

	connect(picker_, &QComboBox::currentIndexChanged, this, [this](int index) {
		const QString uuid = index >= 0 ? picker_->itemData(index).toString() : QString();
		if (!uuid.isEmpty())
			Q_EMIT sourceChosen(uuid);
	});
	connect(previous_, &QPushButton::clicked, this, [this]() { Q_EMIT transportPressed(DockTransport::Previous); });
	connect(playPause_, &QPushButton::clicked, this,
		[this]() { Q_EMIT transportPressed(DockTransport::PlayPause); });
	connect(next_, &QPushButton::clicked, this, [this]() { Q_EMIT transportPressed(DockTransport::Next); });
	connect(restart_, &QPushButton::clicked, this, [this]() { Q_EMIT transportPressed(DockTransport::Restart); });
	connect(stop_, &QPushButton::clicked, this, [this]() { Q_EMIT transportPressed(DockTransport::Stop); });
	connect(loop_, &QPushButton::toggled, this, [this](bool on) { Q_EMIT loopToggled(on); });
	connect(shuffle_, &QPushButton::toggled, this, [this](bool on) { Q_EMIT shuffleToggled(on); });
	connect(properties_, &QPushButton::clicked, this, [this]() { Q_EMIT propertiesPressed(); });
	connect(help_, &QPushButton::clicked, this, [this]() { Q_EMIT helpPressed(); });

	setSources({}, {});
	clearSource();
}

QString PlaylistDockView::caps(const QString &words) const
{
	return dockCaps(words, locale_);
}

QPushButton *PlaylistDockView::makePill(const QString &words, const QString &tooltip, const char *role)
{
	auto *pill = new DockPill;
	pill->setProperty("pill", QString::fromLatin1(role));
	pill->setToolTip(tooltip);
	pill->setFocusPolicy(Qt::TabFocus);
	setPillText(pill, words);
	return pill;
}

void PlaylistDockView::setPillText(QPushButton *pill, const QString &words)
{
	/* every pill is made by makePill */
	static_cast<DockPill *>(pill)->setPillText(caps(words));
	pill->setAccessibleName(words);
}

QPushButton *PlaylistDockView::transportPill(DockTransport action) const
{
	switch (action) {
	case DockTransport::Previous:
		return previous_;
	case DockTransport::PlayPause:
		return playPause_;
	case DockTransport::Next:
		return next_;
	case DockTransport::Restart:
		return restart_;
	case DockTransport::Stop:
	default:
		return stop_;
	}
}

QList<QPushButton *> PlaylistDockView::pills() const
{
	return {previous_, playPause_, next_, restart_, stop_, loop_, shuffle_, properties_, help_};
}

void PlaylistDockView::setSources(const QList<SourceChoice> &sources, const QString &chosenUuid)
{
	const QSignalBlocker blocker(picker_);
	picker_->clear();
	QString title = qtext(pl_text("Dock.Title", "Playlister"));
	if (sources.isEmpty()) {
		picker_->setVisible(false);
		noSource_->setVisible(true);
		frame_->setTitle(caps(title));
		return;
	}
	noSource_->setVisible(false);
	picker_->setVisible(true);
	int chosen = -1;
	for (const SourceChoice &source : sources) {
		if (!chosenUuid.isEmpty() && source.uuid == chosenUuid) {
			chosen = picker_->count();
			title = source.name;
		}
		picker_->addItem(source.name, source.uuid);
	}
	if (chosen < 0) {
		picker_->insertItem(0, qtext(pl_text("Dock.Choose", "Choose a Playlister")), QString());
		chosen = 0;
	}
	picker_->setCurrentIndex(chosen);
	frame_->setTitle(caps(title));
}

void PlaylistDockView::setMediaState(DockMediaState state, int64_t timeMs, int64_t durationMs)
{
	mediaState_ = state;
	state_->setText(caps(stateWord(state)));
	state_->setStyleSheet(QStringLiteral("color: %1; background: %2; border-radius: %3px; padding: 1px %4px;")
				      .arg(onColor.name(), stateColour(state).name(), QString::number(kPillRadius / 2),
					   QString::number(kPillPadX / 2)));
	char now[32];
	pl_dock_time_format(timeMs, now, sizeof(now));
	QString shown = QString::fromUtf8(now);
	if (durationMs > 0) {
		char total[32];
		pl_dock_time_format(durationMs, total, sizeof(total));
		shown += QStringLiteral(" / ") + QString::fromUtf8(total);
	}
	time_->setText(shown);
	progress_->setValue(pl_dock_progress(timeMs, durationMs));
	updatePlayPause();
}

void PlaylistDockView::updatePlayPause()
{
	const bool pause = mediaState_ == DockMediaState::Playing || mediaState_ == DockMediaState::Opening;
	setPillText(playPause_, pause ? qtext(pl_text("Dock.Pause", "Pause")) : qtext(pl_text("Dock.Play", "Play")));
	playPause_->setEnabled(controlsEnabled_ && mediaState_ != DockMediaState::Error);
}

void PlaylistDockView::setNow(const struct pl_dock_now &now)
{
	const QString playing = QString::fromUtf8(now.playing ? now.playing : "");
	const QString next = QString::fromUtf8(now.next ? now.next : "");
	nowName_->setFullText(playing.isEmpty() ? qtext(pl_text("Dock.Nothing", "Nothing is playing")) : playing);
	if (!now.next_decided)
		nextName_->setFullText(qtext(pl_text("NextFileName.Shuffle", "chosen when it starts (Shuffle is on)")));
	else if (next.isEmpty())
		nextName_->setFullText(qtext(pl_text("Dock.EndOfList", "End of the list")));
	else
		nextName_->setFullText(next);
	{
		const QSignalBlocker loopBlocker(loop_);
		const QSignalBlocker shuffleBlocker(shuffle_);
		loop_->setChecked(now.loop);
		shuffle_->setChecked(now.shuffle);
	}
	if (now.has_status)
		setStatus(QString::fromUtf8(now.status ? now.status : ""), now.level);
}

void PlaylistDockView::setStatus(const QString &lines, enum pl_dock_level level)
{
	const QColor colour = level == PL_DOCK_ERROR ? error : level == PL_DOCK_WARNING ? gold : lilac;
	status_->setStyleSheet(QStringLiteral("color: %1;").arg(colour.name()));
	status_->setFullText(lines);
	status_->setVisible(!lines.isEmpty());
}

void PlaylistDockView::clearSource()
{
	setMediaState(DockMediaState::None, 0, 0);
	time_->clear();
	progress_->setValue(0);
	nowName_->setFullText(qtext(pl_text("Dock.Nothing", "Nothing is playing")));
	nextName_->setFullText(QString());
	setStatus(QString(), PL_DOCK_OK);
	{
		const QSignalBlocker loopBlocker(loop_);
		const QSignalBlocker shuffleBlocker(shuffle_);
		loop_->setChecked(false);
		shuffle_->setChecked(false);
	}
	setControlsEnabled(false);
}

void PlaylistDockView::showNotice(const QString &words)
{
	notice_->setText(words);
	notice_->setToolTip(words);
	notice_->setVisible(true);
	noticeTimer_->start();
}

void PlaylistDockView::setControlsEnabled(bool on)
{
	controlsEnabled_ = on;
	for (QPushButton *pill : pills()) {
		if (pill != help_)
			pill->setEnabled(on);
	}
	updatePlayPause();
}

void PlaylistDockView::showEvent(QShowEvent *event)
{
	QWidget::showEvent(event);
	Q_EMIT shownChanged(true);
}

void PlaylistDockView::hideEvent(QHideEvent *event)
{
	QWidget::hideEvent(event);
	Q_EMIT shownChanged(false);
}
