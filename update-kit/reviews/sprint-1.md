No real bugs in the staged diff; I'd commit it. I did not build or run anything, so the checks below are all from reading the code.

**What I checked against the Sprint 1 card:**
- **Fetch options:** `accept` and `no_cookies` default to NULL and false through the existing `memset`, so the list provider's options are unchanged. The card's `git grep` over `provider-list.c` should print nothing.
- **WinHTTP:**
  - The cookie option and the `Accept` header go on the request handle in `start`, so the 401 resend in `exchange` carries them.
  - `max_redirects == 0` skips `WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS` and uses `WINHTTP_OPTION_REDIRECT_POLICY_NEVER`.
  - The existing 3xx check then gives `PL_FETCH_TOO_MANY_REDIRECTS` with the status kept (`src/providers/fetch-winhttp.c:721`).
- **libcurl:**
  - The `curl_slist` lives in `struct pl_fetch` and is freed after `curl_easy_cleanup`.
  - A refused redirect arrives as `CURLE_TOO_MANY_REDIRECTS` and `take_headers` still runs, so the status is set. The new 3xx branch (`src/providers/fetch-curl.c:451`) covers the paused-body case, and `header_location_value` resets at each status line.
  - A 304 or a 3xx without a Location still gives `PL_FETCH_HTTP_STATUS`.
- **`pl_version_*`:** `parse` follows the card (leading-zero, 5-digit, 65535 and trailing-byte rules; `parts` written only on success), and `is_newer` is correct. `version.c` uses only the C library, which meets R-TST-1.
- **`update-check.c`:**
  - `nesting_too_deep` matches the card's string and escape handling and its 32-deep limit.
  - `parse_reply` rejects NUL bytes and oversize bodies before parsing and parses from a NUL-terminated copy that is freed on every path.
  - The store load clamps a negative `last_check` to 0, falls back to the `.bak` file, and re-normalizes `latest_seen`.
  - The save makes the parent folder, writes through `obs_data_save_json_safe`, and fails cleanly on a NULL argument.
  - `pl_update_due` uses unsigned arithmetic and handles a clock set back.
  - The file never calls `obs_log` or `obs_module_*`.
- **Threading and ownership:** nothing in this sprint starts a thread or holds shared state, so there is nothing to race. Every `bstrdup`, `bstrdup_n` and `obs_data_t` is released, and the tests check `bnum_allocs()` returns to its start.
- **Tests:** every case the card lists is present, including the 31/32 depth pair, the `"\\"` escape pair, the store round trip with folder creation, `last_check` of -9223372036854775807, and cleanup of `.bak` and `.tmp`. `test-fetch` has the five new routes, `test_redirect_refused` (`moved_to_requests` stays 0) and `test_accept_and_cookies`.
- **Other rules:**
  - R-STD-7: covered by `ctest`.
  - R-STD-8: no new top-level file or folder.
  - R-STD-2: no banned word in the diff.
  - R-ID-4 and R-REM-5: the wording changes belong to Sprint 4, and the card says so.
  - The new files have the GPL header and `extern "C"` guards.
  - `git diff --cached --check` printed nothing.

**Gaps that are not bugs:**
- No test covers the libcurl-only branch where a 3xx without a Location (or a 304) must stay `PL_FETCH_HTTP_STATUS`. The card doesn't ask for one, and CI is the only place that code compiles.
- `pl_update_store_load` with a NULL `store` is not exercised. The code returns early, so it is safe.

VERDICT: no blocking findings; the diff meets the Sprint 1 card.
