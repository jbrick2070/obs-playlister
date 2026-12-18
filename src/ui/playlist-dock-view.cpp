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
#include <QHideEvent>
#include <QLabel>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "core/text.h"
#include "ui/console-frame.hpp"
#include "ui/dock-theme.hpp"

using namespace pl_dock_theme;

namespace {

QString styleSheet()
{
	/* on the panel only, never on the application (R-DOCK-7) */
	return QStringLiteral("QLabel { color: %1; background: transparent; }"
			      "QComboBox { color: %1; background: %2; border: 1px solid %3; border-radius: %4px;"
			      " padding: 2px %5px; }"
			      "QComboBox:focus { border-color: %6; }"
			      "QComboBox QAbstractItemView { color: %1; background: %2; selection-background-color: %3;"
			      " selection-color: %7; }")
		.arg(text.name(), track.name(), frame.name(), QString::number(kPillRadius), QString::number(kPillPadX),
		     gold.name(), onColor.name());
}

} // namespace

PlaylistDockView::PlaylistDockView(const QString &obsLocale, QWidget *parent)
	: QWidget(parent),
	  locale_(obsLocale),
	  frame_(new ConsoleFrame(this)),
	  picker_(new QComboBox),
	  noSource_(new QLabel)
{
	setObjectName(QStringLiteral("plDockView"));
	setStyleSheet(styleSheet());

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
	noSource_->setText(QString::fromUtf8(pl_text("Dock.NoSource", "Add a Playlister under Sources first.")));

	auto *body = new QVBoxLayout(frame_->body());
	body->setContentsMargins(0, 0, 0, 0);
	body->setSpacing(kGap * 2);
	body->addWidget(picker_);
	body->addWidget(noSource_);
	body->addStretch(1);

	connect(picker_, &QComboBox::currentIndexChanged, this, [this](int index) {
		const QString uuid = index >= 0 ? picker_->itemData(index).toString() : QString();
		if (!uuid.isEmpty())
			Q_EMIT sourceChosen(uuid);
	});

	setSources({}, {});
}

QString PlaylistDockView::caps(const QString &text) const
{
	return dockCaps(text, locale_);
}

void PlaylistDockView::setSources(const QList<SourceChoice> &sources, const QString &chosenUuid)
{
	const QSignalBlocker blocker(picker_);
	picker_->clear();
	QString title = QString::fromUtf8(pl_text("Dock.Title", "Playlister"));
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
		picker_->insertItem(0, QString::fromUtf8(pl_text("Dock.Choose", "Choose a Playlister")), QString());
		chosen = 0;
	}
	picker_->setCurrentIndex(chosen);
	frame_->setTitle(caps(title));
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
