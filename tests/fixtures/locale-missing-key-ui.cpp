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

/* Fixture for the negative locale-key ctest in C++: scanned, never compiled. The key below is not in en-US.ini, so
 * check-locale-keys.cmake must fail on it, though the call is wrapped after pl_text( as clang-format may wrap it. */
// clang-format off
static const char *fixture_label = pl_text(
	"LocaleKeyThatIsNotInTheLocaleFileUi", "x");
// clang-format on
