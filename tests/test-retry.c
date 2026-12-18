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

/* R-UP-92: which items that did not start are tried again, and the growing wait before it */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "test-common.h"

#include "core/retry.h"

#define MINUTE_MS (60 * 1000LL)

static void test_worth_it(void)
{
	/* too slow: wherever it comes from */
	assert(pl_retry_worth_it(false, false, false));
	assert(pl_retry_worth_it(false, false, true));
	/* failed at once: the network may be down, but a local file is missing or broken */
	assert(pl_retry_worth_it(true, false, true));
	assert(!pl_retry_worth_it(true, false, false));
	/* a picture on this machine shows at once or never: too slow or ended, it is broken */
	assert(!pl_retry_worth_it(false, true, false));
	assert(!pl_retry_worth_it(true, true, false));
	/* a picture over the network may come back */
	assert(pl_retry_worth_it(false, true, true));
	assert(pl_retry_worth_it(true, true, true));
}

static void test_wait_grows(void)
{
	const int64_t minutes[] = {5, 10, 20, 40, 60, 60, 60};
	for (unsigned int i = 0; i < sizeof(minutes) / sizeof(minutes[0]); i++)
		assert(pl_retry_wait_ms(i + 1) == minutes[i] * MINUTE_MS);
	/* a source left running for years */
	assert(pl_retry_wait_ms(1000000) == 60 * MINUTE_MS);
}

static void test_wait_ends_once(void)
{
	struct pl_retry retry = {0};
	/* nothing waits: nothing ends */
	assert(!pl_retry_end_wait(&retry, 1000));

	pl_retry_put_off(&retry, 1000);
	assert(retry.waiting && retry.failures == 1);
	assert(!pl_retry_end_wait(&retry, 1000 + 5 * MINUTE_MS - 1) && retry.waiting);
	assert(pl_retry_end_wait(&retry, 1000 + 5 * MINUTE_MS) && !retry.waiting);
	assert(!pl_retry_end_wait(&retry, 1000 + 6 * MINUTE_MS));

	/* tried, and it failed again: twice as long */
	pl_retry_put_off(&retry, 400000);
	assert(retry.waiting && retry.failures == 2);
	assert(!pl_retry_end_wait(&retry, 400000 + 10 * MINUTE_MS - 1));
	assert(pl_retry_end_wait(&retry, 400000 + 10 * MINUTE_MS));
}

int main(void)
{
	pl_test_no_crash_dialogs();

	test_worth_it();
	test_wait_grows();
	test_wait_ends_once();
	printf("retry tests: passed\n");
	return 0;
}
