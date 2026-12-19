The staged diff has no bugs. It moves `platform_api` from file scope (old line 37) into the `#ifdef PL_UPDATER_TEST_HOOKS` block (now line 328), changing nothing else in the file. I read the cards in `SPRINTS.md`, and the diff is a no-op at run time.

- **Why it's needed:** the only use of `platform_api` is line 338, inside `pl_updater_use_fetch_api`, so the table is only referenced in test builds. In a release build the old file-scope definition was an unused static, which gives an unused-variable warning (`-Wunused-const-variable`). Moving it fixes that.
- **Production default is unchanged:** `g_fetch_api` (lines 46–51) still starts as `{pl_fetch_open, pl_fetch_get_info, pl_fetch_read, pl_fetch_close}`. The card's step 2 asks for exactly that default.
- **Test hook is unchanged:** `pl_updater_use_fetch_api(NULL)` still resets to the platform table, as step 1 asks.
- **Not affected:** the move touches no locks, ownership or queue code, so nothing changes for R-ID-4, R-BEH-1, R-LNX-11 or R-STD-7.
- **Wiring check:** the `check-update-wiring` rules in step 15 look for strings like `os_task_queue_create(` and `os_task_queue_destroy(`, and ban `provider-kinds.h`. The diff touches none of them.

While reading all of `updater.c`, I traced the card's rules through the code (steps 3 to 9). They hold:

- **Locks:** `save_lock` is always taken before `state_lock`. `state_lock` is never held during a fetch, a file write or `os_task_queue_destroy`.
- **Stop and close:** `check_task` copies `g_stop` under the lock and returns at once if it's NULL or set. `pl_updater_close` clears `g_stop` only after the destroy has joined the queue thread, so the task never uses a freed stop.
- **Result handling:** the `status == 0` retry, the silent `PL_FETCH_CANCELLED` case, the failed-with-status log line and the "answer kept only when enabled and not stopped" rule all match step 7.

I did not build or run anything, since the review was read-only.

VERDICT: PASS. The diff is a safe warning fix with no behaviour change, and I found nothing to block the commit.
