I found no fault that blocks the commit. I read the diff against the Sprint 4 card, Appendix A (R-DOCK-4 to 6, 8, 9), Appendix B/C, the source procs `play_item`/`apply_waiting` and `pl_dock_read_list`/`pl_dock_read_now`, and the controller. I did not build or run the tests, so everything below comes from reading the code.

**Real faults, minor**

1. **Held Enter replays the item.**
   - Where: `PlaylistDockView::eventFilter`, `src/ui/playlist-dock-view.cpp`.
   - Steps: select a line, then hold Enter or Return.
   - What goes wrong: the filter does not check `QKeyEvent::isAutoRepeat()`. Each repeat emits `itemActivated`, and each one calls `play_item`, so the item restarts about 30 times a second.
   - R-UX-19 wants one deliberate play per Enter.
   - Fix: ignore auto-repeat events and still return true for them.

2. **The old source's list stays on screen after a new choice.**
   - Where: `PlaylistDockController::choose` calls `forgetReadings()` and `setControlsEnabled(true)` but not `view_->clearSource()`. The list is read only on the next tick.
   - Steps: pick another Playlister in the picker.
   - What goes wrong: for up to 250 ms, or longer if the panel is hidden, the previous source's lines and marks stay visible and double-clickable. The card says "A new source choice reads the list at once."
   - Impact: a double-click in that window sends the old identity to the new source, which answers `stale`. The result is harmless, a wasted `play_item` call.
   - Fix: call `readList` from `choose`, or clear the model there.

**Checked and found fine**

- **Threads and locks:** every call runs on the UI thread. The source is taken once per tick and released on every path. `calldata` is freed. `pl_dock_lines_free(nullptr, 0)` is safe. `play_item` and `apply_waiting` take the list lock themselves, and the dock holds none.
- **Qt ownership:** the model and proxy are children of the view, and the delegate is a child of the list. `find_`, `list_` and the pills are reparented by their layouts. Destroying the model before the list is the normal Qt case.
- **Marks:** `lineOf` matches `pl_dock_now` (rows and items count from 1, 0 for file rows and evicted items) and the item numbering in `dock_add_line`. The `setPositions` shortcut is sound.
- **Scroll after a reset:** `setCurrentIndex` autoscrolls, but the later `scrollTo(PositionAtTop)` wins, as the card asks.
- **Requirements:**
  - A single click and `activated` play nothing.
  - The 500 ms throttle and revision gate follow R-DOCK-6.
  - Both procs and their out-values are used correctly.
  - All 9 locale keys are in all 13 files (117 added lines).
  - D.10 to D.13, the CHANGELOG bullet and the README line match the card.
  - The tests cover cases (a) to (f).
- **Apply pill text:** `Dock.Apply` is longer than 14 characters in many languages (French is 25). The card calls 14 a starting value and leaves it to the fit test, and that test now runs with `waiting` 1.

**Not part of the diff**
- `dock-kit/screens/dock-list.png` is untracked, and the four older screenshots are modified but unstaged. If they are meant to travel with this commit, they are not staged. `.gitignore` does not block them.

VERDICT: PASS WITH MINOR NOTES — no blocking fault; fix the auto-repeat Enter (1), consider the stale list on source switch (2), and stage the screenshots if they belong in the commit.
