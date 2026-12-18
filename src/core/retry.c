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

#include "retry.h"

bool pl_retry_worth_it(bool ended, bool still, bool over_network)
{
	return over_network || (!ended && !still);
}

int64_t pl_retry_wait_ms(unsigned int failures)
{
	int64_t wait_ms = PL_RETRY_FIRST_MS;
	for (unsigned int i = 1; i < failures && wait_ms < PL_RETRY_MOST_MS; i++)
		wait_ms *= 2;
	return wait_ms < PL_RETRY_MOST_MS ? wait_ms : PL_RETRY_MOST_MS;
}

void pl_retry_put_off(struct pl_retry *retry, int64_t now_ms)
{
	retry->failures++;
	retry->waiting = true;
	retry->due_ms = now_ms + pl_retry_wait_ms(retry->failures);
}

bool pl_retry_end_wait(struct pl_retry *retry, int64_t now_ms)
{
	if (!retry->waiting || now_ms < retry->due_ms)
		return false;
	retry->waiting = false;
	return true;
}
