I've finished reading the staged diff and checked the `choose` fix, so this is my report.

**`choose` fix (`src/ui/playlist-dock.cpp`, `PlaylistDockController::choose`): correct.**
- **Playlister source:** `obs_get_source_by_uuid` returns one strong reference. `obs_source_get_weak_source` takes its own weak reference. The single `obs_source_release(source)` then drops the strong one, and `releaseSource()` later drops the weak one.
- **Source that is no Playlister:** `weak_` stays null and the same single release runs, so the leak is closed.
- **NULL source:** `pl_dock_is_playlister` handles NULL, the `&&` short-circuits, and `obs_source_release(NULL)` is a no-op.
- **Double release:** none. The `releaseSource()` at the top of `choose` runs before the new lookup.
- **Unknown or non-Playlister choice:** `chosen_` is kept, but `weak_` stays null, so `strongSource()` returns null and nothing is driven. That is intended.

**Rest of the staged diff, checked against my previous QA:**
- **`read` and `readNow`:** `readNow` now takes `revision` as a parameter, and `read` already computes it from the same strong reference.
- **Loop/Shuffle hold:** `forgetReadings()` resets the hold state, so a source change cannot carry a held value over.
- **`playItem`:** `"played"` and `"stale"` are both set by the source (`playlister-source.c:3196-3197`). The two notice strings exist in all 13 locale files, and `showNotice` exists.
- **`pl_dock_read_list`:**
  - The `failed` array holds borrowed `mark->key` pointers, and every use is under `mps->mutex`.
  - Only the pointer array is freed, after the unlock.
  - It is NULL-safe when there are no failed marks.
  - The filter `for_good || retry.waiting` plus `failure_key` matches `find_failure`, assuming failure keys are unique.
- **View caching:** the guards on `setPillText`, `setFullText`, `styledState_` and `styledLevel_` are correct. The state and level caches start at -1.
- **`DockLineDelegate`:** it caches the font, metrics and the two words at construction. This is fine as long as the locale is set before the dock is built, which is the same assumption the old code made on first paint.
- **`kPillBorder`:** it is defined in `dock-theme.hpp` and used consistently in the stylesheet, the size hints, `refit` and the test.

I found no real faults.

VERDICT: PASS — the reference leak is fixed on every path and nothing else in the staged diff regressed.
