# Run log: update check
RUNNING 2026-12-19T00:24Z
Baseline: all pass
Round 1 start commit: 3ca16423e428c505787d9d5f40abe0f85980a7e3
RUNNING 2026-12-19T00:26Z
Sprint 1 fail-first test-fetch: Assertion failed: info->status == 301 && info->redirects == 0 (tests/test-fetch.c:534)
Sprint 1: 57/57 ctest pass; review PASS (no real bugs).
RUNNING 2026-12-19T00:33Z
INFO Owner override: working directly on main (no branches/PRs); fast-forwarded Sprint 1 onto main and deleted local feat/update-check.
Sprint 2 fail-first check-update-wiring: update wiring: obs_module_free_locale has no pl_updater_close();
Sprint 2: 59/59 ctest pass; review PASS (3 non-blocking notes left: close/open never concurrent in OBS; fetch==NULL already sets PL_FETCH_NETWORK_ERROR; all 14 card tests present).
RUNNING 2026-12-19T00:40Z
Round 1: 2026-12-19T00:42Z - Sprints 1-2 complete (clean build, 59/59 ctest, formatters/BOM/CRLF/banned clean, both Sonnet 5.5 reviews PASS); pushing main.
Sprint 2 fix: moved platform_api under PL_UPDATER_TEST_HOOKS to fix -Wunused-const-variable on Linux/macOS CI (59/59 ctest, review PASS).
