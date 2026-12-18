**Final QA, Playlister 1.9.0 (Playlist dock): read only, nothing built or run**

The staged fix changed while I was reading (18 files became 25, and `Dock.ItemWriting` became `Dock.ItemNotPlayed`). This report covers the index as it stood at the end: `git diff --cached | git hash-object --stdin` = `2badb43819bd16f6d763d93cc3bee7470d14dad1`, on top of `ed4cb83`.

## 1. BUGS

**B1. The panel's minimum size never follows its content** (medium; from reading Qt's layout rules, not run)
- Where: `src/ui/console-frame.cpp`, `ConsoleFrame` (`placeBody`, `minimumSizeHint`).
- Trigger: `body_` is placed by hand and `ConsoleFrame` has no layout. When the body's minimum grows after the first show (Apply pill, status lines, the notice), nothing calls `updateGeometry()` on the frame.
- What goes wrong: the view's outer layout keeps the size it measured for the empty panel. A dock sized near its minimum then squeezes the body below its minimum, so pills and the list overlap or are cut.
- It also makes the "with the notice the panel needs" check in `testFit` read a stale cached value, so that check proves nothing.
- Change: give `ConsoleFrame` a real `QVBoxLayout` with contents margins equal to the `bodyRect()` insets and drop `placeBody`. Smaller alternative: handle `QEvent::LayoutRequest` with `updateGeometry(); placeBody();`.

**B2. The staged set is not ready to commit as it stands** (blocks the commit, trivial)
- `dock-kit/reviews/qa-sprint-4-fix-1.md` starts with a UTF-8 BOM (R-STD-1). It is the only review file that does; rewrite it without one.
- The five `dock-kit/screens/*.png` are modified but not staged, so the committed pictures would not match the staged pill border.
- `release/RelWithDebInfo/.../locale` still has `Dock.ItemWriting`, so the last build predates the last staged change. The kit check has to run again before the commit (rules, Testing 5).

**B3. Nothing tests the controller, and the release has no hand test** (the main release risk)
- Where: `src/ui/playlist-dock.cpp`, all of `PlaylistDockController`, `on_save`, `on_frontend_event`, `teardown`.
- No ctest touches the tick cadence, `choose`, the save and load of `dock_source`, a collection switch or the teardown. The harness only shows that the dock loads and leaks nothing.
- I checked these paths against OBS 33.0.0 in `.deps` and found no fault:
  - `on_event` iterates backwards over a copy, so removing the callback inside EXIT is safe.
  - Saving is disabled before `ClearSceneData` at exit, so the emptied choice is never saved.
  - `on_load` runs before `SCENE_COLLECTION_CHANGED`.
  - `RemoveDockWidget` deletes the dock, the view and the controller.
- Change: none in code; say in the release notes that D.1 to D.14 are untested. They are the only proof of R-DOCK-1, 3 and 6.

**B4. Tests that do not prove what they claim**
- `tests/obs/playlister-harness.lua`, `apply_waiting`: the Properties button is pressed in the same step first, so the later "applied" step never shows that the proc itself releases anything. Only the count is checked. Add a step where only the proc is called.
- Same file, `play_item`: `media_next` on a successful play (R-DOCK-9) is never asserted, and the not-played, not-stale path is never reached. The card admits both.
- `tests/test-dock-model.c`, `test_lines`: labels and identities are compared with the same functions the code calls. Compare with literal strings ("Intro - intro.mp4 (D:/shows/loops)").
- `tests/test-dock-view.cpp`, `testLargeList`: it times only `setLines` on ready-made lines. The costly parts (`pl_dock_read_list` under the lock, `pl_dock_lines_build`) are not measured.
- `testActivate` emits `doubleClicked` itself, so it proves the connection, not a real double-click.
- Nothing checks that `setLines` restores the selection and the top line, which its comment promises.

**B5. Loop and Shuffle pills can flip back for half a second** (low)
- Where: `playlist-dock.cpp`, `setOption`, with `setNow` in the view.
- Trigger: `obs_source_update` is carried out at the source's next video tick. A reading that falls inside that frame still sees the old value and unchecks the pill until the next reading.
- Change: after a toggle, skip taking `loop` and `shuffle` from the next reading, or hold the pressed value until the source reports it.

**B6. `choose()` accepts any source's uuid** (low)
- Where: `playlist-dock.cpp`, `choose`.
- Trigger: a `dock_source` in the collection's JSON that names a non-Playlister source, with no Playlister in the collection.
- What goes wrong: the pills are enabled and Previous, Next, Stop and Restart drive that other source.
- Change: keep the weak reference only when `pl_dock_is_playlister(source)`.

**B7. Docs against the code** (low)
- `README.md`, "Playlist panel": no word on the find box, Follow, Apply changes, the failed and waiting marks, the status lines or the notices.
- `TESTING.md`, "After publishing 1.9.0": names only `pkgver` and the sha256. Sprint 5 step 6 also adds `qt6-base` and `checkdepends=('ttf-dejavu')`. Until then `packaging/arch/PKGBUILD` has neither (R-DOCK-2), as planned.
- `TESTING.md` D.11 expects Follow to act "at the next item", but `followPlaying()` runs at once when Follow is turned on.
- `TESTING.md` D.12 says "Apply waiting changes appears", but the pill reads "Apply changes".

**B8. Translations** (low)
- All 13 files have the same 179 keys, with no duplicates, and every `pl_text` key in `src/ui` is present.
- `ru-RU` `Dock.State.None="Простой"` reads as "Simple" to most readers; "Ожидание" is clearer.
- `de-DE` `Dock.State.None="Bereit"` means "Ready", where the other languages say "Inactive".
- `de-DE` `Dock.Next="Weiter"` (and it-IT `Avanti`, ru-RU `Далее`) reads as "Continue" beside a Play pill.
- `Dock.Waiting` ("waiting") marks a file still being written, while "waiting changes" means something else in the same panel. A reader may expect Apply changes to clear those lines.

**Checked and found correct**
- The six `mark_list_changed` calls are exactly the card's list, and every writer of `for_good`, `retry.waiting` and `pending_keys` is covered.
- Strong and weak references, calldata and `obs_data` are balanced.
- `pl_provider_held_changes` is an atomic read, so no second lock is taken under the list lock.
- `"loop"` and `"shuffle"` are the real setting keys.
- Version 1.9.0 is in `buildspec.json`, `CHANGELOG.md` and `TESTING.md`.

## 2. SLOP

1. `ConsoleFrame`: the hand-placed `body_`, `placeBody` and the inset sums in two size hints. A layout with margins replaces all of it (and fixes B1).
2. `pl_dock_line_find` (`dock-model.c`) is used only by its test; the view has its own `lineOf`. Remove one.
3. `DockListModel`: `RowRole` and `ItemRole` are never read, and `DisplayRole` and `FindRole` build almost the same string.
4. `apply_waiting_proc` copies the body of `apply_waiting_clicked`, which still has its own loop beside the new `waiting_changes`. Share one helper for count, log line and flag.
5. `pl_dock_read_now` repeats the first half of `read_now_next` line for line. Extract one locked helper that both call.
6. `playlist-dock.cpp`, `readNow`: reads `pl_dock_list_revision` again though `read()` just did. Pass it in.
7. `playItem` comment names "an empty folder row", which `find_selection` can never return (it answers stale). The proc's comment and CONTROLLERS.md say something else.
8. `CMakeLists.txt`: the two options stay, followed by a `FATAL_ERROR` when either is off, and the `if(ENABLE_QT)` blocks stay conditional. Remove the options.
9. `pl_dock_read_now`: `(enum pl_dock_level)` cast rests on a comment about enum order. Add a static assert.
10. `playlist-dock-view.hpp`: the pill members are `QPushButton *`, so `setPillText` needs a `static_cast<DockPill *>`. Type them `DockPill *`. Also `class QPushButton;` is declared after its include.
11. `pillFont`: `dockFont(9, true)` then `setPointSizeF`; the 9 duplicates `kPillPoints`.
12. `Dock.Choose`: `enumerate()` always picks the first source, so the entry shows for at most a second.
13. `test-dock-view.cpp` lines 382 to 383: a leftover first comment above `g_cut`.

## 3. OPTIMIZATIONS

Costs are estimates from the code, not measured.

1. **`pl_dock_read_list` under the list lock** (`playlister-source.c`, `dock_add_line`)
   - Trigger: every revision change, at most twice a second, on the UI thread, while `video_tick` waits for the same lock.
   - Cost: three to five `bstrdup` per line, roughly 5 ms for 20000 lines and 30 ms for 100000.
   - Once any failure mark exists, `item_failed` also formats a key per line and compares it with every mark. 20000 lines with 1000 marks is about 20 million string compares, a few hundred ms with the graphics thread blocked. A folder of broken files triggers this at each new failure.
   - Change: copy the marks' keys once and set the flags outside the lock in `pl_dock_lines_build`; copy the row uuid once per row, not per line.
2. **`mps_update` bumps the revision on every update**
   - Trigger: each Loop or Shuffle press, or any other setting change.
   - Cost: the whole list is copied, converted and reset in the model. The card accepts this.
   - Change: bump only when the rows or their order changed.
3. **`DockElidedLabel::setFullText` has no same-text return**
   - Trigger: Now and Next twice a second, and Status at each status read.
   - Cost: split, elide, `setText`, `setToolTip` and `updateGeometry` each time, which re-lays out the body and re-measures 11 pills. Well under a millisecond, but constant while the panel shows.
   - Change: `if (text == full_) return;`.
4. **`setMediaState` every 250 ms**
   - Cost: three locale lookups, a `toUpper` and several string allocations per tick, though the text changes once a second. `setAccessibleName` also runs each tick; whether Qt 6.4 returns early on an equal name I did not check.
   - Change: return early when the state and the whole seconds are unchanged; set the accessible name inside `DockPill::setPillText`'s guard.
5. **`DockLineDelegate::paint`**
   - Cost: builds `dockFont` (six families plus `defaultFamily()`) and a `QFontMetrics` per painted line, plus a locale lookup per failed or waiting line.
   - Change: keep the font, metrics and two words as members.
6. **Find box**
   - Cost: each keystroke filters every line, and `data(FindRole)` concatenates two strings per line. About 100000 allocations per keystroke on a full list.
   - Change: store the find text once per line in `setLines`.
7. **`PlaylistDockView::setLines`**
   - Cost: two linear searches by identity string after every reset, to restore the selection and the top line.
   - Change: a `QHash` from identity to row, built during the copy.

VERDICT: no fault found that must stop the merge. Before the commit, fix B2 (BOM, unstaged pictures, rerun the check); B1 and optimization 1 are the two worth fixing before publishing, since nothing in the release tests the panel in a live OBS.
