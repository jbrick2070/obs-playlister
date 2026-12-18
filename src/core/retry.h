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

#include <stdbool.h>
#include <stdint.h>

/* R-UP-92: when an item that did not start may be loaded again. A share or a server that was down comes back, so such an
 * item is left out for a while, not for good: 5 minutes after the first time, then 10, 20, 40, and an hour from then
 * on, so that one that never answers costs its startup window once an hour. */

#define PL_RETRY_FIRST_MS (5 * 60 * 1000)
#define PL_RETRY_MOST_MS (60 * 60 * 1000)

struct pl_retry {
	unsigned int failures; /* times in a row it did not start */
	bool waiting;          /* left out until due_ms */
	int64_t due_ms;        /* monotonic time */
};

/* Whether an item that did not start is worth another try. ended: it ended before it played; otherwise it took too long.
 * still: a picture (R-DIR-9). over_network: it comes from a web address or a network drive (pl_startup_is_slow). What
 * the network brings may fail at once while the network is down; a file on this machine that ended at once is missing
 * or broken. A picture on this machine shows at once or never, so its window running out says the same. */
bool pl_retry_worth_it(bool ended, bool still, bool over_network);

/* How long an item is left out after this many failures in a row (1 or more) */
int64_t pl_retry_wait_ms(unsigned int failures);

/* It did not start once more: it is left out from now on */
void pl_retry_put_off(struct pl_retry *retry, int64_t now_ms);

/* Ends a wait that is over; true when this call ended it */
bool pl_retry_end_wait(struct pl_retry *retry, int64_t now_ms);
