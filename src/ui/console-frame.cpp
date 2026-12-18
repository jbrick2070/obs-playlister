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

#include "ui/console-frame.hpp"

#include <QEvent>
#include <QFontMetrics>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>

#include <algorithm>

#include "ui/dock-theme.hpp"

using namespace pl_dock_theme;

namespace {

constexpr int kElbowWidth = kSideBar + kElbowInner;
constexpr int kTopElbowHeight = kBar + kElbowInner;
constexpr int kBottomBar = kBar / 2;
constexpr int kBottomElbowHeight = kBottomBar + kElbowInner;
/* the narrowest frame: the elbow, the shortest top bar, the title's gap with some text, the end cap */
constexpr int kMinFrameWidth = kSideBar + kElbowInner + 4 * kBar + 2 * kGap + 60;

QFont titleFont()
{
	return dockFont(10, true);
}

/* An elbow: the corner of a rectangle with its outer corner rounded by kElbowOuter and the inner corner, where the two
 * bars meet, by kElbowInner. top: the elbow at the top left, else at the bottom left. */
QPainterPath elbowPath(const QRect &box, int barHeight, bool top)
{
	QPainterPath outer;
	QRectF round =
		top ? QRectF(box.left(), box.top(), box.width() + 2 * kElbowOuter, box.height() + 2 * kElbowOuter)
		    : QRectF(box.left(), box.bottom() + 1 - box.height() - 2 * kElbowOuter,
			     box.width() + 2 * kElbowOuter, box.height() + 2 * kElbowOuter);
	outer.addRoundedRect(round, kElbowOuter, kElbowOuter);
	QPainterPath clip;
	clip.addRect(QRectF(box));
	outer = outer.intersected(clip);

	QPainterPath inner;
	const qreal innerLeft = box.left() + kSideBar;
	QRectF hole = top ? QRectF(innerLeft, box.top() + barHeight, box.width() + 2 * kElbowInner,
				   box.height() + 2 * kElbowInner)
			  : QRectF(innerLeft, box.bottom() + 1 - barHeight - box.height() - 2 * kElbowInner,
				   box.width() + 2 * kElbowInner, box.height() + 2 * kElbowInner);
	inner.addRoundedRect(hole, kElbowInner, kElbowInner);
	return outer.subtracted(inner);
}

} // namespace

ConsoleFrame::ConsoleFrame(QWidget *parent) : QWidget(parent), body_(new QWidget(this))
{
	body_->setObjectName(QStringLiteral("plDockBody"));
	setObjectName(QStringLiteral("plDockFrame"));
	/* the frame paints every pixel itself */
	setAttribute(Qt::WA_OpaquePaintEvent, true);
}

void ConsoleFrame::setTitle(const QString &title)
{
	if (title == title_)
		return;
	title_ = title;
	placeBody();
	update();
}

int ConsoleFrame::titleOverhang() const
{
	const int height = QFontMetrics(titleFont()).height();
	return std::max(0, (height - kBar + 1) / 2);
}

/* Where the title text stands: it ends 2 * kBar before the right edge and starts after the shortest top bar the frame
 * keeps (2 * kBar) and the gap, or later when it is short. Centred on the top bar. */
QRect ConsoleFrame::titleRect() const
{
	const QFontMetrics metrics(titleFont());
	const int right = width() - 2 * kBar;
	const int earliest = kElbowWidth + 2 * kBar + kGap;
	const int room = std::max(0, right - earliest);
	const int wanted = metrics.horizontalAdvance(shownTitle());
	const int textWidth = std::min(room, wanted);
	const int height = metrics.height();
	return QRect(right - textWidth, kBar / 2 - height / 2, textWidth, height);
}

QString ConsoleFrame::shownTitle() const
{
	const QFontMetrics metrics(titleFont());
	const int room = std::max(0, width() - 2 * kBar - (kElbowWidth + 2 * kBar + kGap));
	return metrics.elidedText(title_, Qt::ElideRight, room);
}

QRect ConsoleFrame::topBarRect() const
{
	const QRect title = titleRect();
	const int gapLeft = title.width() > 0 ? title.left() - kGap : width() - 2 * kBar;
	return QRect(kElbowWidth, 0, std::max(0, gapLeft - kElbowWidth), kBar);
}

QRect ConsoleFrame::bodyRect() const
{
	const int left = kSideBar + 2 * kGap;
	const int top = kBar + titleOverhang() + 2 * kGap;
	const int right = 2 * kGap;
	const int bottom = kBottomBar + 2 * kGap;
	return QRect(left, top, std::max(0, width() - left - right), std::max(0, height() - top - bottom));
}

QSize ConsoleFrame::minimumSizeHint() const
{
	const QSize inner = body_->minimumSizeHint().expandedTo(QSize(0, 0));
	const int width = kSideBar + 4 * kGap + inner.width();
	const int height = kBar + titleOverhang() + kBottomBar + 4 * kGap + inner.height();
	return QSize(std::max(width, kMinFrameWidth), std::max(height, kTopElbowHeight + kBottomElbowHeight + kBar));
}

QSize ConsoleFrame::sizeHint() const
{
	const QSize inner = body_->sizeHint().expandedTo(QSize(0, 0));
	const int width = kSideBar + 4 * kGap + inner.width();
	const int height = kBar + titleOverhang() + kBottomBar + 4 * kGap + inner.height();
	return QSize(width, height).expandedTo(minimumSizeHint());
}

void ConsoleFrame::placeBody()
{
	body_->setGeometry(bodyRect());
}

/* The body is placed by hand, so the frame has no layout: when the body's size hints change (the Apply pill, status
 * lines, a notice), Qt posts the frame a layout request, and the frame's own hints, which add the bars to the body's,
 * change with them */
bool ConsoleFrame::event(QEvent *event)
{
	if (event->type() == QEvent::LayoutRequest) {
		updateGeometry();
		placeBody();
	}
	return QWidget::event(event);
}

void ConsoleFrame::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	placeBody();
}

void ConsoleFrame::paintEvent(QPaintEvent *event)
{
	Q_UNUSED(event);
	QPainter painter(this);
	painter.fillRect(rect(), background);
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.setPen(Qt::NoPen);

	const int w = width();
	const int h = height();

	/* the top elbow and the bar to the right edge, purple */
	painter.setBrush(frame);
	painter.drawPath(elbowPath(QRect(0, 0, kElbowWidth, kTopElbowHeight), kBar, true));
	painter.fillRect(QRect(kElbowWidth, 0, std::max(0, w - kElbowWidth), kBar), frame);

	/* the left bar between the two elbows */
	const int sideTop = kTopElbowHeight;
	const int sideBottom = h - kBottomElbowHeight;
	if (sideBottom > sideTop)
		painter.fillRect(QRect(0, sideTop, kSideBar, sideBottom - sideTop), frame);

	/* the bottom elbow and bar, deep purple */
	painter.setBrush(deep);
	painter.drawPath(elbowPath(QRect(0, std::max(0, h - kBottomElbowHeight), kElbowWidth, kBottomElbowHeight),
				   kBottomBar, false));
	painter.fillRect(QRect(kElbowWidth, h - kBottomBar, std::max(0, w - kElbowWidth), kBottomBar), deep);

	/* the title in a gap cut into the top bar; right of the gap the bar goes on as an end cap */
	const QRect titleBox = titleRect();
	if (titleBox.width() > 0) {
		const QRect gap(titleBox.left() - kGap, 0, titleBox.width() + 2 * kGap,
				std::max(kBar, titleBox.bottom() + 1));
		painter.fillRect(gap, background);
		painter.setFont(titleFont());
		painter.setPen(gold);
		painter.drawText(titleBox, Qt::AlignLeft | Qt::AlignVCenter, shownTitle());
	}
}
