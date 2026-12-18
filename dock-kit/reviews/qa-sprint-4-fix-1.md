I found no blocking fault in the staged diff. I read it and the surrounding code only; I did not build or run the tests.

**Fault 1: the "still being written" notice is shown for cases that are not that.**
- **Where:** `src/ui/playlist-dock.cpp`, `playItem`; the other half is `select_index_locked` in `src/obs/playlister-source.c`.
- **Cause:** `play_item` answers `played=false, stale=false` for three different reasons:
  - an empty folder row (R-UP-64);
  - a pending item;
  - an item whose `actual_media` is NULL.

  `playItem` shows `Dock.ItemWriting` for all three.
- **Steps to trigger:** double-click a line whose entry exists but has no `actual_media`, or an item in an empty folder row.
- **What goes wrong:** the panel says "That item is still being written." when it isn't. The double-click does now get feedback, which was the point of the fix, but the words can be wrong.
- **Severity:** low.
- **Fix:** have the proc report "pending" as its own out value, or word the notice generally, for example "That item could not be played yet."

**Fault 2: nothing covers the new notice paths (R-STD-7, R-DOCK-10).**
- **Where:** `tests/test-dock-view.cpp` and `TESTING.md`.
- **Gap:** the staged test change only adjusts the pill-fit arithmetic. Nothing exercises `showNotice` after `play_item` answers `stale` or `!played`. The code that picks the notice lives in `playlist-dock.cpp`, so it needs a `TESTING.md` hand-test item. My grep of `TESTING.md` and the tests found no mention of these notices. No new `TESTING.md` change is staged.
- **Severity:** a process gap, not a runtime bug.

**Checked and fine**
- **Style-sheet caching:** `styledState_` and `styledLevel_` start at -1, so the first call always styles. `clearSource` goes through `setMediaState(None)` and `setStatus(OK)`, so both reset in step.
- **Focus border:** `QPushButton:focus` comes last and ties the property rules on specificity, so it wins. A transparent border on a button that has a background paints cleanly, and the box size is the same focused or not. The `sizeHint`, `minimumSizeHint`, `refit` and test arithmetic all use `kPillPadX + kPillBorder` consistently.
- **`setPillText` early return:** `makePill` still runs the full path on the first call, and the accessible name is still set every time.
- **Locale:**
  - Both keys are present in all 13 files, each with a matching pair.
  - `pl_text` fallbacks equal the en-US text.
  - The translations are accurate. French, Italian and Turkish use a typographic apostrophe, which already appears elsewhere in those files.
- **Lifetimes:**
  - `view_` and `noticeTimer_` are not used after the source is released.
  - `calldata_bool` is read before `calldata_free`.

VERDICT: ship after one low-severity fix (wrong notice for non-pending `played=false` cases) and a `TESTING.md` hand-test line for the two notices; no blocking faults.
