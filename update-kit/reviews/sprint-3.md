I found no real bugs in the staged diff. I read the code against Sprint 3 and the differences list. I did not build it or run any tests, and `clang-format` isn't installed here, so formatting is unchecked.

**What I checked**
- **Steps 1 to 14 of the card:** each is present, with the expected wording, order and file placement.
  - `pl_update_line_html` escapes `&`, `<`, `>` and `"` in both the sentence and the link text. It always uses `PL_UPDATE_PAGE_URL`, never an address from the reply.
  - The anchor gets an inline colour only when `link_colour` is set. Properties passes NULL and the panel passes gold.
- **Locale files:** all 13 gain the same four keys, with the same `%1`/`%2` placeholders as the card's table (R-I18N-2, R-I18N-3, R-I18N-4). The key `Update.CheckDaily` is correctly absent. The line endings are right: `en-US.ini` is CRLF in the index (184 CR over 184 lines) and the other files are LF. `playlister-source.c` stays CRLF.
- **Threading (R-DOCK-6):**
  - The panel polls on the UI thread. `refreshUpdateLine` runs at the top of `tick()`, and `pl_updater_moment` runs in `onShown(true)`, so the view reads no updater state itself.
  - The browser-wait callback `dock_update_waited` only logs, which is safe on `pl_help_open`'s background thread.
  - The menu toggle calls `pl_updater_set_enabled` on the UI thread, as the card says.
  - The Properties call to `pl_updater_moment` and `pl_updater_newer` is safe from any thread (Sprint 2).
- **Ownership:** each `dstr` is freed on every path. `pl_text` results are used and not freed. The Tools-menu `QAction` is owned by the menu, and the toggle lambda captures nothing.
- **R-LIST-6, R-UX-24, R-DOCK-4:** the update line sits before the version line and the Help rows. It is only added when a newer version is known, so Properties is unchanged otherwise. `check-help-row` enforces the order. The panel keeps its 11 pills, and the new label sits before `notice_`, which stays last.
- **Tests:**
  - `tests/CMakeLists.txt` adds `update-check.c` and `version.c` to `test-dock-view`.
  - `testFit` covers the line in all 13 languages at 320 px with "10.100.1000".
  - `check-update-wiring` has the three new checks, including `pl_update_menu_load();` after `pl_updater_open(`.

**Observations, not bugs**
- The comment above `mps_properties` in `src/obs/playlister-source.c` now runs about 150 columns. The repo sets `ReflowComments: false`, so `clang-format` should not change it or fail on it. Re-wrap it if you like.
- The Tools item's checked state is read once at load. It cannot drift, because the menu is the only thing that changes the switch.
- Per the differences list, an already-open Properties window keeps the line after the check is switched off. The card accepts this.

VERDICT: PASS — no bugs found; the diff matches Sprint 3 and the claimed requirements.
