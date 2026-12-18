**Fault 1: reference leak in `choose()`** (`src/ui/playlist-dock.cpp:132-151`, `PlaylistDockController::choose`)

- **Cause:** `obs_get_source_by_uuid` returns a strong reference. The new guard is `if (source && pl_dock_is_playlister(source)) { weak_ = ...; obs_source_release(source); }`. When `source` exists but is not a Playlister, nothing releases it.
- **Steps:**
  1. Have the scene collection's saved data, or a pick, name the UUID of an existing non-Playlister source. The guard was added for exactly this case.
  2. `choose(uuid)` runs. `pl_dock_is_playlister` returns false.
  3. The reference taken by `obs_get_source_by_uuid` is never released.
- **What goes wrong:** the source's refcount stays one too high for the rest of the session. OBS can't destroy it when the user removes it, and it leaks until exit. The fix is to call `obs_source_release(source)` outside the `if`, after the weak reference is taken, for every non-null `source`.

I found no other real faults in the areas you listed:

- **`pl_dock_read_list` against `item_failed` / `find_failure`:** the filter is `for_good || retry.waiting`, which is the same predicate as `find_failure`. `dock_add_line` uses the same `failure_key` as `find_mark`. `find_mark` makes sure keys are unique, so first match and bsearch agree. The key pointers are borrowed and only used under the lock, `failed` is freed after unlock, and a `NULL` array only occurs when `failed_count` is 0.
- **`ConsoleFrame::event`:** a child's `updateGeometry` posts `LayoutRequest` to the frame, and the frame's own `updateGeometry` posts only to its parent. There is no loop.
- **Loop/Shuffle hold:** the clock is cleared in `forgetReadings`, so `choose` and `collectionCleanup` reset it. Expiry is only checked at a reading, which is harmless. `setNow` blocks signals, so the held value can't re-emit a toggle.
- **`readNow(source, revision)`:** it takes the revision read before the list read. A change in between only brings an extra status read.
- **`setFullText` and `setPillText` early returns:** `setPillText` compares against the already-capitalised text. Width changes still go through `resizeEvent`, so nothing stale is shown.
- **Cached state:** the cached state and level style sheets have no other writer. The cached delegate font and words are only read in `paint`.
- **Pill border:** `kPillBorder` is applied consistently in the style sheet, both size hints, `refit`, and the test.
- **Locale:** all 13 files have both new keys. German "Inaktiv" and Russian "Не активен" are in place.
- **Docs against code:** the 10 s notice matches `kNoticeMs`. D.11 matches `followPlaying` on toggle. The "Apply changes" label matches `Dock.Apply`. The README and TESTING texts match the code.

VERDICT: Not clean to commit as staged. Release the strong reference for a non-Playlister source in `choose()` first. I found no other faults.
