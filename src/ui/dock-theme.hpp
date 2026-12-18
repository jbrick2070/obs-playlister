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

/* The Playlist dock's look (R-DOCK-7): the Fadester colours on near black, a frame of bars and rounded elbows, pill
 * buttons and condensed capitals from the system's fonts (none is shipped). Sizes are pixels. */

#include <QColor>
#include <QFont>
#include <QString>
#include <QStringList>

namespace pl_dock_theme {

inline const QColor background{0x08, 0x07, 0x0B};
inline const QColor frame{0x91, 0x46, 0xFF};
inline const QColor deep{0x6D, 0x28, 0xD9};
inline const QColor lilac{0xC9, 0xA2, 0xFF};
inline const QColor gold{0xE9, 0xA8, 0x4A};
inline const QColor text{0xF4, 0xEE, 0xFF};
inline const QColor onColor{0x08, 0x07, 0x0B};
inline const QColor track{0x20, 0x14, 0x2E};
inline const QColor dim{0x6B, 0x5A, 0x86};
inline const QColor error{0xFF, 0x5C, 0x5C};

constexpr int kBar = 14;
constexpr int kSideBar = 28;
constexpr int kElbowOuter = 24;
constexpr int kElbowInner = 10;
constexpr int kGap = 4;
constexpr int kPillRadius = 11;
constexpr int kPillPadX = 12;
/* a pill's border, transparent until it has keyboard focus: the room for its text is the same either way */
constexpr int kPillBorder = 1;

/* A condensed face where the system has one, else the default family */
inline QFont dockFont(int pointSize, bool bold)
{
	QFont font;
	const QString fallback = font.defaultFamily();
	font.setFamilies({QStringLiteral("Bahnschrift SemiCondensed"), QStringLiteral("Avenir Next Condensed"),
			  QStringLiteral("Roboto Condensed"), QStringLiteral("DejaVu Sans Condensed"),
			  QStringLiteral("Noto Sans Condensed"), fallback});
	font.setPointSize(pointSize);
	font.setBold(bold);
	return font;
}

/* Capitals, except in Turkish, whose dotted and dotless i Qt's toUpper gets wrong (R-DOCK-8) */
inline QString dockCaps(const QString &text, const QString &obsLocale)
{
	if (obsLocale.startsWith(QStringLiteral("tr"), Qt::CaseInsensitive))
		return text;
	return text.toUpper();
}

} // namespace pl_dock_theme
