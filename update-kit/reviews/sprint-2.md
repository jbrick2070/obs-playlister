I read the whole staged diff against the Sprint 2 card and found no bug that would fail in normal use. Several points are loose, and one is a real race that the load order keeps from happening in practice. I did not build or run anything (this session is read-only).

**Checked against the card, no mismatch**
- **`updater.c`, steps 2–9:**
  - The two locks are taken in one order only (`save_lock`, then `state_lock`), and `state_lock` is never held across a fetch, a file write, `os_task_queue_destroy` or a wait.
  - `check_task` returns at once, with no save, log or open, when the stop is set.
  - The status-0 retry (`started - DAY + RETRY`) and the 3599/3600 test cases agree with each other.
  - A `PL_FETCH_CANCELLED` result logs nothing and still applies the status-0 rule.
  - `latest_seen` is kept only when the switch is on and the stop is not set.
  - `close` sets the stop before it joins, and frees the path, stop and state only after the join.
  - `memcpy` into and out of `latest_seen` is the same size as `PL_VERSION_TEXT_SIZE`, so there is no over-read.
- **`plugin-main.c`, steps 10–12:** the callback is added after `pl_dock_load`, and `pl_updater_close` is the first line of `obs_module_free_locale`. Unload removes the callback, then closes. A second `close` does nothing.
- **Harness, steps 16–17:** both scripts write `{"enabled": false}` at the path the plugin reads, and the PowerShell restore logic matches the user.ini one.
- **Wiring check and CMake:** these match steps 13–15.
- **Claimed requirements:** R-ID-4 is met (the only network call goes to the fixed GitHub API URL). R-LNX-11's "joined within 1 s" is tested with a stub that hangs until the stop. R-STD-7 is met by `test-updater` and `check-update-wiring`. R-BEH-1 is met (no hidden gate; every failure logs).

**Findings**

1. **`src/obs/updater.c`, `pl_updater_close` (about lines 297–315) against `pl_updater_open`.** `g_open` is cleared first, but `g_path`, `g_stop` and `g_store` are cleaned up only after the join. An `open` on another thread in that window passes the `g_open` check and installs a new path and stop. `close` then frees that new path and wipes the new store. Nothing calls `open` after load, so this cannot happen in OBS today. It would matter if Sprint 3 ever re-opens the updater, or if a test does it from a second thread.
2. **`check_task`, the `result == PL_FETCH_OK` branch.** If a fetcher returns a NULL handle with `result` left at OK, `body` is NULL and the code logs "no usable version" with the full day kept, where it should count as no answer. The real fetchers do not do this, so it is a hardening point only.
3. **`tests/test-updater.c`, coverage.**
   - Step 7's rule that the answer is not kept when the switch is turned off during a check has no test.
   - Case 12 is labelled "never creates a queue" but asserts only that there were no opens.
   - The "cancelled with an HTTP status" path has no test.
   - None of this is a bug in the code.

Worth knowing: `check-update-wiring` pins `pl_updater_close();` before `pl_text_set_lookup(NULL);` and its own first-run failure is logged in `update-kit/RUN-LOG.md`. I did not look at the rest of the run log or at Sprint 5's `update-kit/release-1.10.0/notes.md`, because this step does not touch Sprint 5.

VERDICT: PASS — no blocking bug; findings 1–3 are non-blocking (finding 1 is a close/re-open race that nothing triggers today).
