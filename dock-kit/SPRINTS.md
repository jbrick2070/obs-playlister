# Playlister: the Playlist dock (Sprints 1 to 5)

The plan, the rules and the cards for a dock panel in OBS that shows and runs one Playlister source. The R-DOCK
requirement rows, the hand-test rows and the new locale keys are in the appendices at the end of this file.

## Playlist dock plan, Sprints 1 to 5 (agreed 2026-12-18)

**What the owner wants**
- A panel in OBS's **Docks** menu that shows and runs a Playlister source. agy proposed the contents (kit
  `reviews/agy-ui-idea.json`); the cards keep its "must" list and leave out seek, list editing and thumbnails.
- One panel with a picker at the top that chooses which Playlister it shows. The choice is saved with the scene
  collection.
- The Fadester colours: purple `#9146FF` and deep gold `#E9A84A` on near-black `#08070B`. The look of a starship
  console: rounded elbow frames, coloured bars, pill buttons, condensed capitals. Use no names, fonts or words from
  any film or TV series in code, UI, docs or commits.
- One `main` branch, and the update pushed everywhere: GitHub release (Windows, Mac, Ubuntu), the Arch file, and the
  Suite Setup pins with the help page. The owner chose to **release right away**: no hand test before publishing.

**Nobody has built this.** The cards come from reading the code at commit `946a6f1` (main, Playlister 1.8.0). Nothing
in them has been compiled or run. You write the code and the tests. The steps name functions that exist today. If
a step does not fit the code, the card's "Done when" decides.

**Who does what**
- agy leads: writes the code and the tests from the cards, runs the checks, commits, pushes the branch, and does the
  release in Sprint 5. Nobody else commits or pushes.
- Claude Sonnet 5.5 does the QA of each sprint's staged diff before its commit (REQUIREMENTS R-STD-9). The command is
  in the rules, "Review".
- CI checks every push of the branch on all systems: Windows (GitHub's runner), macOS (the owner's Mac mini, a
  self-hosted runner, online on 2026-12-18), Ubuntu 24.04 with the OBS runtime harness, and Arch Linux.
- Not available: Codex (out of credits until 2026-12-18 20:44). The run does not need it.

**The branch.** `release/1.9.0`, cut from `origin/main` at the plan's merge (its first parent is `946a6f1`). A push to a `release/` branch runs the full
Push workflow (build, ctest and the installers on all systems); a push to any other branch name runs no CI at all
(`.github/workflows/push.yaml`). CI's format check runs only on `main` and on pull requests, so the kit's check runs
the same formatters (clang-format 17.0.3, gersemi 0.21.0) on every change. Never push `main` except in Sprint 5, and only by merging the pull request.

**Rounds.** In this order.
- Round 1: Sprints 1 and 2. A **Playlister** entry in OBS's Docks menu opens a panel in the Fadester look; it lists
  the scene collection's Playlisters and remembers the choice. Controllers get two new commands (`play_item`,
  `apply_waiting`). This round also switches the build to Qt and the frontend API on all three systems: the risky part.
- Round 2: Sprint 3. Now playing, the time and a progress bar, Next, the state, the play buttons, Loop, Shuffle,
  Properties and Help.
- Round 3: Sprint 4. The whole list, with what plays and what comes next marked, failed and waiting items marked, a
  find box, Follow, double-click or Enter to play, and Apply waiting changes.
- Release: Sprint 5. Version 1.9.0 on `main`, tagged and published, then the Arch file and the Suite Setup pins.

**Before Round 1:** run the check (rules, "Testing") once on the untouched branch and log in `RUN-LOG.md` what
already fails. Those failures are not yours to chase.

**One round, step by step**
1. Note the commit you start from. That is `<base>` for the round.
2. Do the cards in order. For each card: write its code, tests, locale lines, docs and `CHANGELOG.md` line; stage
   everything (`git add -A`); run the check (rules, "Testing"); have the staged diff reviewed (rules, "Review"); fix
   what is real and run the check again; then commit. One card, one commit.
3. The last card's passing check is the round's check.
4. Push the branch (rules, "Pushing") and wait for CI. Fix a red CI in new commits, each with its own QA.
5. Write one entry for the round in `RUN-LOG.md` (in the kit folder; it goes in with the next commit) and tell the owner in two or
   three plain sentences what people will now see, what the QA and CI said, and what you skipped.

**If a step doesn't fit the code,** the card's "Done when" still decides. Reach it the smallest way and log what you
did differently.

**If a card is blocked,** do its "If something doesn't fit" version. That counts as finished. If that fails too,
undo its commit with `git revert`, log `BLOCKED` with the reason, and stop the run there: every later card needs the
one before it. Sprint 5 runs only when Sprints 1 to 4 are committed (full or smaller version) and the last CI run of
the branch is green on every job.

**What nobody has tested yet.** The dock in a real OBS on Windows, macOS and Linux: how it looks, the Docks menu, a
floating and a docked panel, switching scene collections, the Turkish capitals, any Linux OBS but the one the CI harness runs.
CI builds it and runs the tests, and the UI test draws the panel off screen; that is all. Never write in a log, a
card, the docs, the changelog or the release notes that it was tried in OBS or on a computer by a person.

## Playlist dock rules, Sprints 1 to 5

**The kit folder** is `dock-kit` in the repo, on `main` since the plan's pull request. `SPRINTS.md`, `START-NOW.md`,
`check.ps1` and `ref\` are the plan: don't change them. `ref\` holds read-only copies of the outside files the cards
name (`.ref` added to their names so the format checks skip them). Your run files go in `dock-kit` too and ride along
with the sprint commits (`git add -A` takes them): `RUN-LOG.md`, `reviews\qa-*.md`, `screens\`, `NEEDS-OWNER.md`. Its
`.gitignore` keeps `logs\`, `downloads\` and the Suite Setup clone out, and the check leaves `dock-kit` out of its
file checks. Changes only in `dock-kit` never count as an unfinished sprint.

For these sprints, the owner has agreed that the plan above and these rules win over `PLAN.md`, `REQUIREMENTS.md`,
the 1.8.0 sprint kit and earlier instructions on these points only:
- **Pushing:** agy pushes the branch `release/1.9.0` after each round that passed its check, and in Sprint 5 merges
  the pull request into `main`, tags `1.9.0`, publishes the release and merges the two follow-up pull requests. The
  owner approved this on 2026-12-18 ("Release right away"). No force push, ever.
- **No hand test before the release.** The owner chose to publish without one. `TESTING.md` still gets the hand-test
  rows, marked Pending.
- **Qt and the frontend API are on in every build** (R-DOCK-2). `R-UX-24` says the Help row uses neither; that stays
  true for the Help row in Properties.
- **Formatting:** R-STD-3's "CI's format check is authoritative" does not apply: CI checks formatting only on `main`
  and pull requests, so the kit's check runs the formatters on every card (rules, "Testing" 6).
- **Changed files that the 1.8.0 kit froze:** `data/locale`, `.github/workflows/build-project.yaml`,
  `CMakePresets.json`, `buildspec.json` (Sprint 5), `packaging/arch/PKGBUILD` (Sprint 5). The check in this kit allows
  them.

Everything about safety, saved settings, licences, git history and the R-STD rules still applies in full. R-STD-9
(QA before each commit) and R-STD-4 (one push attempt; if it fails, write the PowerShell block for the owner in
`NEEDS-OWNER.md` and stop) apply as written.

**Building**
1. One card, one commit, message `Sprint N: <card title>` and a second paragraph
   `QA: Claude Sonnet 5.5 reviewed the staged diff (R-STD-9): <what it found, what you fixed>.` Sprint 5's commits
   (this repo and `streamdeck-fadester`) use the messages its steps give, each with the same QA paragraph; a fix
   after CI uses `Sprint N: fix <what>`.
2. Files that are CRLF in git stay CRLF: `src/obs/playlister-source.c`, `src/obs/playlister-source.h`,
   `src/playlist.h`, `data/locale/en-US.ini`. Every new file and every other changed file is LF. The check counts 8
   CRLF files.
3. Every new source file starts with the GPL header that `src/core/url.c` has (copyright line, GPL-2.0-or-later
   text). CMake and Lua files start with the 3-line header of `tests/obs/run-harness.ps1` in their own comment style.
4. No bundled font, no Qt library shipped, no private Qt header, no Qt API newer than 6.4 (Ubuntu 24.04 has Qt
   6.4.2). Use `Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT`: the plugin builds with `QT_NO_KEYWORDS`.
5. Every user-visible string goes through `pl_text("Key", "English")` with both as plain literals, so
   `check-locale-keys` sees it. New keys go into all 13 files in `data/locale` in the same commit (Appendix C).
6. Never change: saved setting names, the identity format (`pl_selection_format`), the existing procs, signals and
   obs-websocket requests, the source id. If a card seems to need one, the card is blocked.

**Testing**
1. After each card: stage everything (`git add -A`; the line-ending check reads git's index), then the check below.
   It builds from scratch, runs ctest, installs and checks the file formats and the formatting.
   It prints `CHECK PASSED` and exits 0 when all is well. From the repo folder:
   `powershell -NoProfile -ExecutionPolicy Bypass -File dock-kit\check.ps1`
2. ctest failures are rerun up to 3 times, alone, by the check itself. `test-fetch` alone failing again counts only
   when its code changed (the check says so). Any other test that fails again is real: fix it.
3. The runtime harness (`tests/obs/playlister-harness.lua`) runs in CI on Ubuntu ("Runtime harness in OBS on Ubuntu").
   Its new checks are read in that job's log after each push. There is no portable OBS on this PC for it.
4. The UI test writes its pictures when `PL_DOCK_SCREENSHOTS` names a folder; the check sets it to `screens\` in this
   kit. Open the pictures of the round and log one line about each: what it shows, and anything cut off or
   overlapping.
5. If a QA fix changes code, run the check again before the commit.
6. The check runs clang-format 17.0.3 and gersemi 0.21.0 through `uvx` (installed on this PC, 0.10.9, checked
   2026-12-18). CI checks formatting only on `main` and on pull requests, so the check is what catches it on this
   branch: R-STD-3's "CI's format check is authoritative" does not apply to these sprints. If `uvx` is missing or
   cannot fetch the formatters, write that in `NEEDS-OWNER.md` and stop.

**Review** (R-STD-9, each card, before its commit). Stage everything with `git add -A`, then from the repo folder,
with `$n` the sprint number. It reads only and takes up to 15 minutes:

```powershell
$kit = (Resolve-Path dock-kit).Path; $n = 1   # from the repo folder; keep $kit for the Suite Setup QA
$q = "You are the QA (REQUIREMENTS.md R-STD-9) for Sprint $n of the Playlist dock, staged and not yet committed in this repo. Read it with git diff --cached. Read only, change nothing. The card is 'Sprint $n' in $kit\SPRINTS.md; the R-DOCK rows are its Appendix A. Compare the diff with the card, REQUIREMENTS.md and PLAN.md. Report only real faults, each with file, symbol, the steps that trigger it and what goes wrong: correctness, a missing requirement, threads and the list lock, Qt object ownership and lifetimes, OBS reference counts, the R-STD rules. No style points. End with one line that starts with VERDICT."
$q | claude -p --model claude-sonnet-5-5 --permission-mode plan --add-dir $kit --allowedTools "Bash(git diff:*),Bash(git show:*),Bash(git log:*),Read,Grep,Glob" | Tee-Object "$kit\reviews\qa-sprint-$n.md"
```

Check each finding in the code. Fix the real ones (with a test where one can show it), then rerun the check. Log
what you left and why. A fix after CI gets its own QA the same way, with `qa-sprint-$n-fix-<k>.md`. Sprint 5's
commits get it too, saved as `qa-sprint-5-version.md`, `qa-sprint-5-arch.md` and (run from `dock-kit\streamdeck-fadester`,
with "this repo" meaning that one) `qa-sprint-5-suite.md`.

**Pushing** (after a round's check passed)
1. `git push -u origin release/1.9.0` (later rounds: `git push origin release/1.9.0`). One attempt (R-STD-4).
2. `git fetch origin` and check `git rev-parse HEAD` equals `git rev-parse origin/release/1.9.0` (R-STD-5).
3. Find the run: `gh run list --repo jbrick2070/obs-playlister --branch release/1.9.0 --limit 1 --json databaseId,headSha,status`.
   Its `headSha` must be your HEAD; if the list shows an older run, wait 20 s and ask again.
4. `gh run watch <databaseId> --repo jbrick2070/obs-playlister --exit-status`. CI takes about 5 minutes (the last
   runs on main, 2026-12-18). `gh run watch` has no time limit: if the run is still `queued` or a job still waits
   after 10 minutes, look with `gh run view <databaseId> --repo jbrick2070/obs-playlister --json status,jobs` every
   minute instead, so a job queued for over 30 minutes is seen (rules, "Never skip").
5. Red: read the failed job's log (`gh run view <databaseId> --repo jbrick2070/obs-playlister --log-failed`), fix,
   QA, check, push again. After the third red run of the same round, stop: write what fails in `NEEDS-OWNER.md` in
   this kit and release nothing.

**Never skip:** the QA before each commit, the check before each push of `release/1.9.0` (the Arch pull request is
checked by its CI, the Suite Setup one by `npm run check:help` and its CI), a green CI run before the next round, and
a green CI run before any merge into `main`. A CI job that waits in the queue for over 30 minutes (the Mac mini
runner may be off) is a stop: write it in `NEEDS-OWNER.md`.

## Cards

### Sprint 1: The source tells the dock what it has

**Rules first:** find "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `946a6f1`.
Expect to adjust them.

**What people will see:** nothing in OBS yet. Controllers and scripts get two commands: play an item by its identity
(`play_item`), and apply the waiting changes (`apply_waiting`).

**Needs first:** nothing.

**Read first**
- `src/obs/playlister-source.c` `read_now_next`, `get_now_next_proc`: the reading under one hold of the list lock
  that the new `pl_dock_read_now` extends.
- `src/obs/playlister-source.c` `add_media_to_selection`: the lines of the Play item list, which `pl_dock_read_list`
  mirrors one for one (items without an `entry` are skipped, a folder row has no line of its own).
- `src/obs/playlister-source.c` `play_selected_clicked`, `find_selection`, `select_index_proc`, `signal_media_next`:
  the identity lookup and play that `play_item` mirrors, without the Properties settings.
- `src/obs/playlister-source.c` `apply_waiting_clicked`: what `apply_waiting` mirrors.
- `src/obs/playlister-source.c` `mark_failed`, `unmark`, `clear_failures`, `tend_retries`, `apply_snapshot`,
  `mps_update`: the places where the list a person sees changes.
- `src/obs/playlister-source.c` `mps_create`: where the procs are registered (after `get_now_next`).
- `tests/obs/playlister-harness.lua` steps "resume by uuid and key", "a new file waits", "waiting changes applied", and
  `select_index` (the Lua proc call pattern).
- `src/core/url.h` `pl_location_label`, `src/core/keys.h` `pl_selection_format`.

**Know this first**
- `mps_video_tick` waits for `mps->mutex` and runs on the graphics thread. Under the lock the new functions do no more
  than `read_now_next` and `add_media_to_selection` already do there: copy fields and strings and call the existing
  helpers (`item_name`, `peek_next_locked`, `item_failed`, `build_status_block`). No logging, no signals, no
  `obs_source_media_*` calls. `signal_media_next` is called after the unlock.
- `build_status_block` walks every item when some have failed (`items_to_play` calls `item_failed`, which makes a
  key and frees it, for each item), so it is the costly part: `pl_dock_read_now` builds it only when asked
  (`with_status`), and Sprint 3 asks only when something it shows may have changed. The source already builds it in
  `mps_video_tick` at each change of now and next (`tell_now_next`). It writes `" "` for an empty block.
- `update_media_source` calls `mark_now_next_dirty` on every item load, so the list revision must not be bumped there:
  it would make the dock copy the whole list on every advance.
- `PL_SOURCE_ID` ("obs_playlister_source") is in `src/obs/vendor.h`, which `playlister-source.c` includes.
- A file row's identity is `pl_selection_format(row->id, 0, NULL)`; a folder item's is
  `pl_selection_format(row->id, entry->occurrence, entry->key)`. The harness already sees them as `f1:0:` and
  `media:1:2.MP4` (through `K()`).
- `select_index_locked` returns false only for an item still being written (`item_pending`) or an empty folder row:
  `play_item` then answers `played=false, stale=false`. A failed item is played when it is chosen, as Play now does.

**Steps**
1. `src/core/dock-model.h` (new, pure C, `#pragma once`, `extern "C"` guards for C++, includes only `<stdbool.h>`,
   `<stddef.h>`, `<stdint.h>`). Declare:
   `enum pl_dock_level { PL_DOCK_OK, PL_DOCK_WARNING, PL_DOCK_ERROR };` (same order as `enum pl_status_level`);
   flags `#define PL_DOCK_FAILED 1u` and `#define PL_DOCK_PENDING 2u`;
   `struct pl_dock_now { char *playing; char *next; bool next_decided; size_t playing_row, playing_item; bool playing_evicted; size_t next_row, next_item; bool loop, shuffle; size_t waiting; bool has_status; enum pl_dock_level level; char *status; };`
   `struct pl_dock_raw_line { char *row_uuid; uint32_t occurrence; char *key; char *title; char *location; size_t row, item; uint32_t flags; };`
   `struct pl_dock_list { struct pl_dock_raw_line *lines; size_t count; };`
   `struct pl_dock_line { char *place; char *label; char *identity; size_t row, item; uint32_t flags; };`
   and the functions `void pl_dock_now_free(struct pl_dock_now *now);`, `void pl_dock_list_free(struct pl_dock_list *list);`,
   `bool pl_dock_lines_build(const struct pl_dock_list *raw, struct pl_dock_line **lines, size_t *count);`,
   `void pl_dock_lines_free(struct pl_dock_line *lines, size_t count);`,
   `size_t pl_dock_line_find(const struct pl_dock_line *lines, size_t count, size_t row, size_t item);` (SIZE_MAX when
   none), `void pl_dock_time_format(int64_t ms, char *out, size_t size);`, `int pl_dock_progress(int64_t time_ms, int64_t duration_ms);`.
   Comment each in one line: row and item count from 1, item 0 is a file row; strings are bmem.
2. `src/core/dock-model.c` (new): implement them. `place` is `"%zu"` for item 0, else `"%zu-%zu"`. `label` is
   `pl_location_label(title, location)`. `identity` is `pl_selection_format(row_uuid, occurrence, key)`.
   `pl_dock_time_format`: the magnitude in whole seconds, rounded down, `"m:ss"` under an hour, `"h:mm:ss"` from an
   hour, and a leading `-` when the value is negative and its magnitude is at least one second (-500 is `"0:00"`). `pl_dock_progress`: 0 to 1000, 0 when the duration is 0 or less, clamped.
3. `src/obs/dock-feed.h` (new, `#pragma once`, `extern "C"` guards, includes `<obs.h>` and `"core/dock-model.h"`).
   Declare: `bool pl_dock_is_playlister(obs_source_t *source);`, `long pl_dock_list_revision(obs_source_t *source);`
   (-1 when not a Playlister), `bool pl_dock_read_now(obs_source_t *source, bool with_status, struct pl_dock_now *now);`,
   `bool pl_dock_read_list(obs_source_t *source, struct pl_dock_list *list);`. Say in its comment: any thread, never
   with the list lock held, the caller holds a reference to the source.
4. `src/obs/playlister-source.h` `struct media_playlist_source`: add `volatile long list_revision;` after
   `now_next_told`, with the comment "bumped when the lines of the Play item list change (the dock re-reads them)".
5. `src/obs/playlister-source.c`: after `mark_now_next_dirty`, add
   `static inline void mark_list_changed(struct media_playlist_source *mps)` that does
   `os_atomic_inc_long(&mps->list_revision);`.
6. Call `mark_list_changed(mps)` in exactly these places: `mps_update`, right after `mps->files.da = new_files.da;`;
   `apply_snapshot`, beside its last `mark_now_next_dirty(mps)`; at the end of `mark_failed`; in `unmark` after its
   `if (!mark) return;`; in `clear_failures` only when it had marks (`mps->failed.num` was not 0 at its start); in
   `tend_retries` inside `if (any)`, beside
   `mark_now_next_dirty(mps)`.
7. `src/obs/playlister-source.c`, after `tell_now_next`: implement the four functions of step 3. The source's data is
   `obs_obj_get_data(source)` once `pl_dock_is_playlister` (unversioned id equals `PL_SOURCE_ID`) is true; NULL data
   answers false or -1. `pl_dock_read_now` fills, under one hold of `mps->mutex`: `playing`, `next`, `next_decided`,
   `playing_row` and `playing_item` exactly as `read_now_next` does; `playing_evicted` is
   `mps->actual_media == &mps->playing_copy`; `next_row` and `next_item` from the next item's `parent` and `index` the
   way `read_now_next` numbers the playing one (0 and 0 when there is none); `loop` and `shuffle` from `mps->loop` and
   `mps->shuffle`; `waiting` is the sum `apply_waiting_clicked` makes. Only when `with_status` is true:
   `has_status = true`, `level` from `build_status_block(mps, &block, NULL)` (as `read_now_next` gets it) and `status`
   its text, `""` when the block is the single `" "`; otherwise `has_status = false`, `status` NULL, and no
   `build_status_block` call. `pl_dock_read_list` copies, under one hold, one raw line
   for each line `add_media_to_selection` would add, in the same order, with `flags` `PL_DOCK_FAILED` when
   `item_failed(mps, item)` and `PL_DOCK_PENDING` when `item_pending(item)`.
8. `src/obs/playlister-source.c`: add `static void play_item_proc(void *data, calldata_t *cd)`: read `identity` with
   `calldata_get_string`; an empty or missing one answers `played=false, stale=true`; else, under one hold,
   `find_selection` then `select_index_locked`; set `played` and `stale` with `calldata_set_bool`; after the unlock,
   `signal_media_next(mps)` when played; log one `LOG_INFO` line when stale, like `play_selected_clicked` does. It does
   not touch the settings, `stale_choice` or `select_file`.
9. `src/obs/playlister-source.c`: add `static void apply_waiting_proc(void *data, calldata_t *cd)`: the sum, the log
   line and `os_atomic_set_bool(&mps->release_held, true)` of `apply_waiting_clicked`, then
   `calldata_set_int(cd, "waiting", (long long)waiting)`. Properties is not touched.
10. `src/obs/playlister-source.c` `mps_create`, after the `get_now_next` registration:
    `proc_handler_add(ph, "void play_item(string identity, out bool played, out bool stale)", play_item_proc, mps);` and
    `proc_handler_add(ph, "void apply_waiting(out int waiting)", apply_waiting_proc, mps);`.
11. `CMakeLists.txt` `target_sources`: add `src/core/dock-model.c` beside the other `src/core` files.
12. `tests/CMakeLists.txt`, after the `test-url` line:
    `obs_playlister_add_test(test-dock-model test-dock-model.c "${_core}/dock-model.c" "${_core}/url.c" "${_core}/keys.c" "${_core}/sort.c" "${_core}/natural.c")`.
13. `tests/obs/playlister-harness.lua`: add `local function play_item(identity)` and `local function apply_waiting()`
    right after `local function play_selected` (a Lua `local` is not seen by the steps written above it, so not next
    to `select_index`), with the calldata pattern of `select_index`, reading `obs.calldata_bool(cd, "played")`,
    `obs.calldata_bool(cd, "stale")` and `obs.calldata_int(cd, "waiting")` before `obs.calldata_destroy(cd)`.
    In step "resume by uuid and key", after its last check: `play_item(K("media:2:2.MP4"))` and `play_item("media:0:")`
    must answer `played=false, stale=true` and leave `dur() == D[3]` and `media_next_count` unchanged (two checks;
    nothing reloads, so the 1000 ms step "stale choice" after it still holds). In step "a new file waits", after the
    check "Apply waiting changes is answered in Status": `apply_waiting()` answers 1 (check "apply_waiting reports the
    one waiting change"; the button's release is not drained before this step returns, since steps run on the
    graphics thread between ticks). The button and the proc set the same flag, so the next step proves that one of
    them applied the change; the button's own answer is proven by the check before. In step "waiting
    changes applied", before `remove_source()`: `apply_waiting()` answers 0 (check "apply_waiting reports none when
    nothing waits"), then `play_item(K("media:1:6.MP4"))`, the file that was just added, answers `played=true,
    stale=false` (check "play_item plays an item by its identity"), and move that step's `remove_source()` into a new
    step "play item by identity" right after it: `step("play item by identity", 500, 15000, function() return
    current_file_name():find("/6.mp4", 1, true) ~= nil and st() == PLAYING end, function() ... end)`, whose check
    "the item play_item named plays" holds the same condition, then `remove_source()`. Six new checks in all. The
    harness counts `media_next` only on the source of "resume by uuid and key", so a played item's `media_next` is not
    counted here; the two stale checks show it does not rise when nothing plays.
14. `REQUIREMENTS.md`: add the section "## 11d. Playlist dock (2026-12-18)" after section 11c's table, before
    "## 12. Code and repo standards", with the table of Appendix A (all ten rows; later sprints build what they say).
15. `PLAN.md`: add one line under the last "Update" line at the top: "Update 2026-12-18 (1.9.0): the Playlist dock,
    REQUIREMENTS section 11d; the work is in Sprints 1 to 5 of the dock plan; none of it has run in a live OBS yet."
16. `docs/CONTROLLERS.md` section "In OBS (scripts and plugins)": add `play_item` and `apply_waiting` with their fields,
    what `played` and `stale` mean (stale: no item has that identity now; played false and stale false: the item is
    there but is still being written), and one C call each, in the style of the `select_index` example there.
17. `README.md` "For controllers and scripts": name the procs `play_item` and `apply_waiting` in the sentence that
    names `get_now_next` and `select_index`.
18. `CHANGELOG.md`: add `## [Unreleased]` above `## [1.8.0]` with `### Added` and one bullet for the two procs.

**New:** `src/core/dock-model.h`, `src/core/dock-model.c`, `src/obs/dock-feed.h`, `tests/test-dock-model.c`, `list_revision`, `mark_list_changed`, `pl_dock_is_playlister`, `pl_dock_list_revision`, `pl_dock_read_now` (with its argument `with_status`), `pl_dock_read_list`, `pl_dock_now_free`, `pl_dock_list_free`, `pl_dock_lines_build`, `pl_dock_lines_free`, `pl_dock_line_find`, `pl_dock_time_format`, `pl_dock_progress`, `play_item_proc`, `apply_waiting_proc`, `play_item`, `apply_waiting`, `pl_dock_level`, `pl_dock_now` (with its fields `has_status`, `playing_row`, `playing_evicted`), `pl_dock_raw_line`, `pl_dock_list`, `pl_dock_line`, `PL_DOCK_FAILED`, `PL_DOCK_PENDING`.

**Keep as is**
- `select_index`, `get_now_next`, `playlister_now_next`, the vendor request and event: unchanged.
- `play_selected_clicked` and `apply_waiting_clicked` keep their Properties behaviour, including `stale_choice`.
- `mark_now_next_dirty` and `mark_save_dirty` stay as they are (no revision bump there).

**Tests to write**
- `tests/test-dock-model.c`: a raw list of a file row `D:/shows/clip.mp4` (row 1), a folder item with title "Intro"
  (row 2, item 3, flags FAILED), and a web address `https://user:secret@example.com/a/b.mp4?k=v` (row 3, item 1).
  `pl_dock_lines_build` gives places "1", "2-3", "3-1"; each label equals what `pl_location_label` returns for the same
  title and location; the third label does not contain "secret"; each identity equals what `pl_selection_format`
  returns for the same three values; flags are carried. `pl_dock_line_find` finds (2,3) at index 1 and gives SIZE_MAX
  for (2,4). `pl_dock_time_format`: 0 "0:00", 999 "0:00", 61000 "1:01", 3600000 "1:00:00", -5000 "-0:05", -500 "0:00".
  `pl_dock_progress`: (30000, 120000) 250, (5, 0) 0, (200, 100) 1000. An empty raw list gives 0 lines and true.
- `tests/obs/playlister-harness.lua`: the six checks and the one new step of step 13.
- Run: the check (rules, "Testing"); then CI's Ubuntu harness job after the push.

**Done when**
- The check prints `CHECK PASSED`; `test-dock-model` is in the ctest list and passes.
- After Round 1's push: CI's "Runtime harness in OBS on Ubuntu" log has `PASS` for the six new checks, and the job
  is green.
- The QA's VERDICT has no fault left open, or each one left is logged with the reason.

**If something doesn't fit:** leave out `apply_waiting` and its two harness checks (the dock's Apply button then
waits for a later version and Sprint 4 leaves it out). `play_item` and the feed are needed by everything after.

### Sprint 2: A Playlister panel in OBS's Docks menu

**Rules first:** find "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `946a6f1`.
Expect to adjust them.

**What people will see:** **Docks → Playlister** in OBS opens a panel in the Fadester look: a purple elbow frame, a
gold title, and a picker with the scene collection's Playlisters. With none, it says "Add a Playlister under Sources
first." The choice is kept with the scene collection.

**Needs first:** Sprint 1.

**Read first**
- `CMakeLists.txt`: the `ENABLE_FRONTEND_API` and `ENABLE_QT` options and their `if` blocks; `target_sources`.
- `CMakePresets.json` preset `template`: the two `false` entries.
- `cmake/linux/defaults.cmake`: the `obs-frontend-api` fallback under `if(ENABLE_FRONTEND_API)`.
- `.github/workflows/build-project.yaml` jobs `ubuntu-obs-harness` and `arch-build`: their package lists.
- `src/plugin-main.c` `obs_module_load`, `obs_module_unload`.
- `dock-kit\ref\midi-fadester\src\ui\mfd-desk-dock.cpp.ref` `mfd_desk_dock_init`, `remove_dock`, `on_frontend_event`: the
  registration and teardown to copy.
- `dock-kit\ref\midi-fadester\tests\CMakeLists.txt.ref` from `set(_qt_plugins_dir "")` to the `QT_PLUGIN_PATH` line, and
  `dock-kit\ref\midi-fadester\tests\test-ui-dialog.cpp.ref` (QApplication, `grab()`, the platform check): the Qt test pattern.
- `tests/check-locale-keys.cmake` and its two tests in `tests/CMakeLists.txt`.

**Know this first**
- `obs_frontend_add_dock_by_id(id, title, widget)` (OBS 33) wraps the widget in a hidden, floating dock, adds it to
  the Docks menu and returns false without a frontend. Register it in `obs_module_load`: OBS restores saved dock
  positions after the modules load. Guard with `QApplication::instance()` as Midi Fadester does.
- OBS owns the dock and the widget once added; `obs_frontend_remove_dock(id)` deletes them. The controller is a
  child `QObject` of the view, so it goes with it.
- The template's buildspec already downloads Qt 6 for Windows and macOS. Ubuntu's template job already installs
  `qt6-base-dev`; the harness job and the Arch job do not.
- Ubuntu 24.04 has Qt 6.4.2; Windows and macOS build with obs-deps Qt 6 (2026-10-23). Arch has its current Qt.
- With `QT_QPA_PLATFORM=offscreen` a Qt test needs no display; the Linux CI jobs install OBS, which brings Qt's
  platform plugins, and run ctest under `xvfb-run`. The Arch job runs in the `archlinux:latest` container, which has
  no fonts at all: without one, text measures and paints as nothing. Ubuntu's runner has DejaVu. Neither has CJK
  fonts, so Japanese, Korean and Chinese measure as boxes there, about as wide as the real glyphs; Windows and macOS
  measure the real ones.
- macOS CI builds with Xcode and warnings as errors (`cmake/macos/xcode.cmake`: `GCC_TREAT_WARNINGS_AS_ERRORS`,
  `CLANG_WARN_COMMA`, `CLANG_WARN_QUOTED_INCLUDE_IN_FRAMEWORK_HEADER`) for every target. Qt's framework headers set off
  the last two, so the plugin's Qt block turns them off with `-Wno-quoted-include-in-framework-header -Wno-comma`; a
  Qt test target needs the same.
- The Ubuntu harness starts a real OBS with the plugin, so the dock is created there too, and
  `tests/obs/harness-verdict.sh` fails on any leak ("Number of memory leaks: 0"). Everything the dock takes with
  `bmalloc`, `obs_data_create`, `obs_source_get_weak_source` or `obs_get_source_by_uuid` is given back by EXIT.

**Steps**
1. `CMakeLists.txt`: change both options to default `ON`; right after them add
   `if(NOT ENABLE_FRONTEND_API OR NOT ENABLE_QT)` `message(FATAL_ERROR "Playlister needs the OBS frontend API and Qt 6 (the Playlist dock, REQUIREMENTS R-DOCK-2)")` `endif()`.
   In the Qt block: `find_package(Qt6 COMPONENTS Widgets Gui Core REQUIRED)`, link `Qt6::Core Qt6::Gui Qt6::Widgets`,
   add `target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE QT_NO_KEYWORDS)`. Keep the AUTOMOC line.
2. `CMakeLists.txt` `target_sources`: add `src/ui/console-frame.cpp`, `src/ui/playlist-dock-view.cpp`,
   `src/ui/playlist-dock.cpp`.
3. `CMakePresets.json` preset `template`: delete the two entries and the then empty `cacheVariables` object.
4. `.github/workflows/build-project.yaml`: add `qt6-base-dev` to the `apt-get install` line of `ubuntu-obs-harness`,
   and `qt6-base ttf-dejavu` to the `pacman` line of `arch-build`.
5. `src/core/text.h`: wrap the declarations in `#ifdef __cplusplus extern "C" { #endif` and the closing block.
6. `src/ui/dock-theme.hpp` (new): `namespace pl_dock_theme` with `inline const QColor` values background `#08070B`,
   frame `#9146FF`, deep `#6D28D9`, lilac `#C9A2FF`, gold `#E9A84A`, text `#F4EEFF`, onColor `#08070B`, track
   `#20142E`, dim `#6B5A86`, error `#FF5C5C` (the last three are starting values); sizes `kBar = 14`, `kSideBar = 28`,
   `kElbowOuter = 24`, `kElbowInner = 10`, `kGap = 4`, `kPillRadius = 11`, `kPillPadX = 12` (px, starting values);
   `QFont dockFont(int pointSize, bool bold)` using `QFont::setFamilies` with "Bahnschrift SemiCondensed",
   "Avenir Next Condensed", "Roboto Condensed", "DejaVu Sans Condensed", "Noto Sans Condensed" and the default family
   last; `QString dockCaps(const QString &text, const QString &obsLocale)`: `text.toUpper()`, except unchanged when
   `obsLocale` starts with "tr" (Qt's `toUpper` makes the Turkish dotted i wrong).
7. `src/ui/console-frame.hpp/.cpp` (new): `class ConsoleFrame : public QWidget` with `setTitle(const QString &)`,
   `QWidget *body()` (the content widget, inset inside the bars), `QRect topBarRect() const` and
   `QRect bodyRect() const` (for the test). `paintEvent` fills the background with background colour, then draws:
   the top elbow (outer radius `kElbowOuter`, inner `kElbowInner`) and the top bar `kBar` high in frame purple, to the
   right edge; the title in gold capitals on the background in a gap cut into the top bar, ending `2 * kBar` before the
   right edge, with `kGap` on both sides (the bar's part right of the gap is a frame purple end cap); the left bar
   `kSideBar` wide in frame purple between the two elbows; the bottom elbow and the bottom bar `kBar / 2` high in deep
   purple, to the right edge. `topBarRect()` is the purple part of the top bar between the elbow and the title gap.
   `body()` sits inside the bars with a margin of `2 * kGap` on every side; `bodyRect()` is its geometry. The margin
   between the left bar and `body()` is never painted on by anything but the background. The title uses
   `dockFont(10, true)`, centred on the top bar (the bar stays `kBar` high; the title may stand over it), elided at the
   right so `topBarRect()` keeps at least `2 * kBar` of width. `minimumSizeHint()`: the body's minimum plus the bars
   and margins, and at least `kSideBar + kElbowInner + 4 * kBar + 2 * kGap + 60` px wide (starting values). Other fonts (starting
   values): small captions `dockFont(8, false)`, names `dockFont(11, false)`, pills `dockFont(9, true)`.
8. `src/ui/playlist-dock-view.hpp/.cpp` (new): `class PlaylistDockView : public QWidget` with no OBS calls. Constructor
   `PlaylistDockView(const QString &obsLocale, QWidget *parent = nullptr)`. A `ConsoleFrame` fills it; in the body, a
   `QComboBox` picker and a `QLabel` for the no-source line (Appendix C, `Dock.NoSource`). Public
   `struct SourceChoice { QString name; QString uuid; };` and `void setSources(const QList<SourceChoice> &sources, const QString &chosenUuid);`:
   rebuilds the combo under a `QSignalBlocker`, item data the uuid; with no sources the combo is hidden and the line
   shown; with sources and no chosen uuid in the list the combo shows `Dock.Choose` as a first item with empty data.
   Signals `void sourceChosen(const QString &uuid);` and `void shownChanged(bool shown);` (from `showEvent` and
   `hideEvent`). `sourceChosen` is emitted from the combo's `currentIndexChanged` when the new item's data is not
   empty; `setSources` blocks the combo's signals while it rebuilds, so only a user's pick (or a test's
   `setCurrentIndex`) emits it. The frame title is the chosen source's name, or `Dock.Title` when none. A style sheet
   set on the view only (never on the application) colours the combo and labels with the theme. Accessors for the
   test: `ConsoleFrame *frame() const`, `QComboBox *picker() const`, `QLabel *noSourceLabel() const`.
9. `src/ui/playlist-dock.h` (new, `extern "C"`): `void pl_dock_load(void);` and `void pl_dock_unload(void);`.
10. `src/ui/playlist-dock.cpp` (new): `class PlaylistDockController : public QObject`, parent the view. It keeps the
    chosen uuid and an `obs_weak_source_t *`. A `QTimer` with interval 250 ms (starting value) runs only while the
    view is shown (`shownChanged`); the first tick after it is shown does every read at once. In Sprint 2 each 4th
    tick (1 s) enumerates `obs_enum_sources` for `pl_dock_is_playlister`, sorts by name (case-insensitive) and calls
    `setSources` only when the (name, uuid) list changed. One controller function `choose(const QString &uuid)` is
    the only way a choice is made: it stores the uuid, swaps the weak reference (release the old one;
    `obs_get_source_by_uuid`, then `obs_source_get_weak_source`, then `obs_source_release` of the strong one) and
    calls `setSources` with the new choice. `sourceChosen`, the load in the save callback and the automatic choice all
    call it. With no valid choice and at least one Playlister, the tick calls `choose` with the first, so that choice
    is saved too. It does not save by itself: OBS calls the save callback below whenever it saves the scene
    collection, at the latest when it closes.
    `pl_dock_load`: as `mfd_desk_dock_init`, id `"obs_playlister_dock"`, title `pl_text("Dock.Title", "Playlister")`,
    adds `obs_frontend_add_event_callback` and `obs_frontend_add_save_callback`. The save callback writes, when
    saving, an object `"obs-playlister"` with `"dock_source"` = the chosen uuid into `save_data`; when loading, reads it
    and sets the choice; a collection without the `"obs-playlister"` object (or without `"dock_source"`) sets the
    choice to empty. Events: `OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP` drops the weak reference, empties the
    chosen uuid and calls `setSources({}, {})`; `OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED` makes the next tick
    enumerate the sources at once; `OBS_FRONTEND_EVENT_EXIT` tears down in this order: stop the timer, remove the save
    callback and then the event callback, release the weak reference, and last `obs_frontend_remove_dock`, which
    deletes the view and with it the controller (as Midi Fadester's `remove_dock`). What teardown needs after that
    (whether the dock was added, whether teardown ran) lives in static variables of `playlist-dock.cpp`, never in the
    controller. `pl_dock_unload` does the same when EXIT never came, and nothing twice.
11. `src/plugin-main.c`: `#include "ui/playlist-dock.h"`; `pl_dock_load();` after `obs_register_source(...)`;
    `pl_dock_unload();` as the first line of `obs_module_unload` (before `pl_vendor_unload();`). Leave
    `pl_help_open_shutdown();` where it is (`check-help-row` reads it).
12. `tests/check-locale-keys.cmake`: glob also `"${SOURCE_DIR}/src/*.cpp"` and `"${SOURCE_DIR}/src/*.hpp"`, and in
    both regular expressions (`MATCHALL` and `REPLACE`) change each `[ \t]*` to `[ \t\r\n]*`, so a call that
    clang-format wraps after `pl_text(` is still read; say both in the header comment.
    `tests/fixtures/locale-missing-key-ui.cpp` (new): under the fixture comment of `locale-missing-key.c`, between
    `// clang-format off` and `// clang-format on`, the call wrapped on purpose:
    `static const char *fixture_label = pl_text(` then, on the next line, `"LocaleKeyThatIsNotInTheLocaleFileUi", "x");`. `tests/CMakeLists.txt`: a test `check-locale-keys-fails-on-missing-key-in-cpp`
    like `check-locale-keys-fails-on-missing-key`, with that fixture and `PASS_REGULAR_EXPRESSION`
    `"LocaleKeyThatIsNotInTheLocaleFileUi \\(.*locale-missing-key-ui\\.cpp\\)"`.
13. `tests/CMakeLists.txt`, in Midi Fadester's order (its file is the model): (1) its `set(_qt_plugins_dir "")` and
    `Qt6::Core` loop right after this file's libobs loop, so the Qt bin folder is in `_test_dll_dirs` before
    `_test_environment` is built (otherwise Windows can't find `Qt6Core.dll`); (2) in the `obs-deps` prefix loop, its
    `qwindows.dll` check; (3) `list(REMOVE_DUPLICATES _test_dll_dirs)` before the `_test_environment` loop; (4) after
    that loop, its `_ui_test_environment` block with the macOS `libqcocoa.dylib` search and `QT_PLUGIN_PATH`, and on
    Linux also `QT_QPA_PLATFORM=set:offscreen`. Add the executable
    `test-dock-view` from `test-dock-view.cpp`, `src/ui/playlist-dock-view.cpp`, `src/ui/console-frame.cpp`,
    `src/core/dock-model.c`, `src/core/text.c`, `src/core/url.c`, `src/core/keys.c`, `src/core/sort.c`,
    `src/core/natural.c`; `AUTOMOC ON`; include `src`; link `OBS::libobs Qt6::Core Qt6::Gui Qt6::Widgets`;
    `QT_NO_KEYWORDS`; compile definition `PL_LOCALE_DIR="${CMAKE_SOURCE_DIR}/data/locale"`;
    `target_compile_options(test-dock-view PRIVATE $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header -Wno-comma>)`;
    `add_test` with `_ui_test_environment`.
14. `data/locale/*.ini`: the Sprint 2 keys of Appendix C in all 13 files.
15. `TESTING.md`: a section "## Playlist dock (1.9.0)" before "## Known residual risks", with the table header of
    "Help button (1.7.0)" and rows D.1 to D.4 of Appendix B, all Pending. Under "Known residual risks", add the two
    dock lines of Appendix B.
16. `CHANGELOG.md` `## [Unreleased]`: under `### Added`, a bullet "A Playlister panel in OBS's Docks menu ..." (one
    sentence; Sprints 3 and 4 extend this bullet); under `### Changed`, "Playlister now uses OBS's own Qt 6 and its
    frontend API on every system (Arch: `qt6-base`)".
17. Build needs: `docs/BUILDING.md` table row "Linux": add "Qt 6 Widgets' development files (`qt6-base-dev` on
    Ubuntu, `qt6-base` on Arch)"; `README.md`, the Arch build without makepkg: "(needs `cmake`, `ninja`, `simde`,
    `curl` and `qt6-base`)".

**New:** `src/ui/dock-theme.hpp`, `src/ui/console-frame.hpp`, `src/ui/console-frame.cpp`, `src/ui/playlist-dock-view.hpp`, `src/ui/playlist-dock-view.cpp`, `src/ui/playlist-dock.h`, `src/ui/playlist-dock.cpp`, `tests/test-dock-view.cpp`, `tests/fixtures/locale-missing-key-ui.cpp`, `ConsoleFrame`, `PlaylistDockView`, `PlaylistDockController`, `pl_dock_load`, `pl_dock_unload`, `dockCaps`, `dockFont`, `pl_dock_theme`, `check-locale-keys-fails-on-missing-key-in-cpp`, `test-dock-view`, `obs_playlister_dock`, `SourceChoice`, `setSources`, `sourceChosen`, `shownChanged`, `topBarRect`, `bodyRect`, `kPillRadius`, `kPillPadX`, `onColor`, `_ui_test_environment`, `PL_LOCALE_DIR`, `PL_DOCK_SCREENSHOTS`, `dock_source`, and the Sprint 2 keys of Appendix C.

**Keep as is**
- The Help row in Properties (`help-button.c`, `help-open.c`): no Qt there.
- `check-help-row`: `pl_help_open_shutdown();` stays inside `obs_module_unload`.
- No setting of a source changes; the dock's choice lives in the scene collection's module data only.

**Tests to write**
- `tests/test-dock-view.cpp`: `QApplication`; require the platform "windows" on Windows, "cocoa" on macOS,
  "offscreen" on Linux. Build the view with English (no lookup set). (a) Two sources, the second chosen: the picker
  has 2 items and shows the second; the frame title is its name in capitals. (b) No sources: the picker is hidden,
  the no-source label is visible. (c) `dockCaps("Weiter", "de-DE") == "WEITER"`, `dockCaps("Döngü", "tr-TR") == "Döngü"`.
  (d) Set `Qt::WA_DontShowOnScreen`, then `resize(minimumSizeHint())`, `show()` and `processEvents()`; `grab()` the
  frame into a `QImage` and read pixels at logical points times `img.devicePixelRatio()` (Windows and macOS CI may
  scale): the centre of `topBarRect()` is `#9146FF`, and the point `kGap` left of `bodyRect()`'s left edge at its
  vertical centre is `#08070B`. Every test that shows a widget sets `Qt::WA_DontShowOnScreen` first. (e) Picking an item in the
  combo by code (`setCurrentIndex`) emits `sourceChosen` once with its uuid; `setSources` emits nothing. When
  `PL_DOCK_SCREENSHOTS` is set, save `dock-sources.png` and `dock-empty.png` there.
- Change `tests/check-locale-keys.cmake`: scans `.cpp` and `.hpp` too; the new negative test proves the pattern in C++.
- Run: the check; then CI after the push (all four systems).

**Done when**
- The check prints `CHECK PASSED`; `test-dock-view` and `check-locale-keys-fails-on-missing-key-in-cpp` pass.
- After Round 1's push: CI is green on every job: Windows, macOS, Ubuntu (build, ctest and the harness), Arch; the
  harness log still says `Number of memory leaks: 0`.
- `screens\dock-sources.png` shows the frame, the gold title and the picker; logged in `RUN-LOG.md`.

**If something doesn't fit:** if CI's Linux jobs cannot find `obs-frontend-api` through CMake, move the fallback in
`cmake/linux/defaults.cmake` out of its `if(NOT TARGET OBS::libobs)` so it also runs when libobs was found by its
config, and wrap `find_package(obs-frontend-api REQUIRED)` in `CMakeLists.txt` in `if(NOT TARGET OBS::obs-frontend-api)`. If the painted frame is the trouble, draw plain bars with style sheets and log it; the colours and the picker
are what must be there.

### Sprint 3: What plays, what comes next, and the buttons

**Rules first:** find "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `946a6f1`.
Expect to adjust them.

**What people will see:** the panel shows the state (Playing, Paused, ...), the time and a gold progress bar, Now
playing and Next, and the status lines. Pill buttons: Previous, Play or Pause, Next, Restart, Stop, Loop, Shuffle,
Properties and Help.

**Needs first:** Sprints 1 and 2.

**Read first**
- `src/ui/playlist-dock-view.cpp` and `src/ui/playlist-dock.cpp` as Sprint 2 left them.
- `.deps/obs-studio-33.0.0/frontend/components/MediaControls.cpp` `on_playPauseButton_clicked`: the states OBS's own button handles; the dock also pauses a clip that is still
  opening (step 5).
- `src/obs/help-url.h` `pl_help_page_url`, `PL_HELP_PAGE`; `src/obs/help-open.h` `pl_help_open`.
- `src/obs/help-button.c`: how Properties builds the URL (`char url[512]`, `obs_get_locale()`) and the no-browser
  text (`HelpNoBrowser`, `pl_text_cat`).
- `src/obs/playlister-source.c` `S_LOOP`, `S_SHUFFLE`: the setting names "loop" and "shuffle".
- `data/locale/en-US.ini`: the keys this card reuses (Appendix C).

**Know this first**
- `obs_source_media_*` calls are queued by OBS 33 and safe from the UI thread. Never call them with the list lock held
  (the dock never holds it).
- `pl_help_open` may answer `PL_HELP_OPEN_WAITING` and call its wait function later on another thread. Give it a
  static function that only logs a failure, with a NULL context. Only `PL_HELP_OPEN_FAILED` shows the notice.
- `pl_dock_read_now(source, true, ...)` builds the status block, as `get_now_next` does: with failed items it walks
  the whole list under the lock (`items_to_play`). So the names are read every 500 ms, and the status only when
  something it shows may have changed, and at least every 10 s.
- `obs_source_update(source, data)` merges `data` into the settings and runs the source's update, like a change in
  Properties.

**Steps**
1. `src/ui/playlist-dock-view.hpp/.cpp`: below the picker add, top to bottom: a row with the state pill (`QLabel`)
   and the time (`QLabel`, right-aligned, `"1:23 / 4:56"` from `pl_dock_time_format`, only the left part when the
   duration is 0 or less); a `QProgressBar` (range 0 to 1000, no text, 6 px high, track and gold chunk by style
   sheet); "NOW PLAYING" (`CurrentFileName`, caps, lilac, small) over the name (text colour, larger, elided at the
   right with the full name as tooltip); "NEXT" (`NextFileName`) over the next name (gold); a `QGridLayout` of pills
   with 6 columns of equal stretch: row 1 Previous, Play/Pause, Next, each 2 columns wide; row 2 Restart, Stop and
   row 3 Loop, Shuffle (checkable), each 3 columns wide; the status label (up to 3
   lines elided, full text as tooltip, colour by level: lilac, gold, error red); a footer row with Properties and
   Help; and a notice label, hidden, that hides again 10 s after `showNotice`.
2. Pills are `QPushButton`s styled on the view: radius `kPillRadius`, horizontal padding `kPillPadX`, the font of
   `dockFont`, text in `onColor`. Colours: Play/Pause gold; Previous and Next frame purple; Restart and Stop deep
   purple; Loop and Shuffle gold when checked, track with lilac text when not; Properties and Help lilac. Disabled:
   track with dim text. Each pill's text is `dockCaps(text, locale)`; its accessible name and tooltip use the
   normal-case text (tooltips: `PlaylistPrev`, `PlayPause`, `PlaylistNext`, `Restart`, `Stop`, `LoopPlaylist`,
   `Shuffle`, `Dock.Properties`, `Help.Tooltip`). Pill texts: `PlaylistPrev`, `Dock.Play` or `Dock.Pause`,
   `PlaylistNext`, `Restart`, `Stop`, `Dock.Loop`, `Dock.Shuffle`, `Dock.Properties`, `Help`.
3. View API: `void setMediaState(DockMediaState state, int64_t timeMs, int64_t durationMs);` with
   `enum class DockMediaState { None, Playing, Opening, Paused, Stopped, Ended, Error };` (the pill shows
   `Dock.State.*`; Playing gold, Paused lilac, Opening lilac, Error red, the rest deep purple; Play/Pause reads
   `Dock.Pause` while Playing or Opening, else `Dock.Play`, and is disabled while Error);
   `void setNow(const struct pl_dock_now &now);` (names,
   `Dock.Nothing` when `playing` is empty, `NextFileName.Shuffle` when `!next_decided`, `Dock.EndOfList` when `next`
   is empty and decided, Loop and Shuffle checked state under a `QSignalBlocker`; the status text and level only when
   `has_status`, otherwise the last ones stay); `void clearSource();` (state None, time empty, progress 0,
   `Dock.Nothing` as the name, the Next name empty, status empty, `setControlsEnabled(false)`);
   `void showNotice(const QString &text);`; `void setControlsEnabled(bool on);` (all pills but Help off while no
   source is chosen). Signals: `void transportPressed(DockTransport action);` with
   `enum class DockTransport { Previous, PlayPause, Next, Restart, Stop };`, `void loopToggled(bool on);`,
   `void shuffleToggled(bool on);`, `void propertiesPressed();`, `void helpPressed();`.
4. `src/ui/playlist-dock.cpp` timer: every tick, with a strong reference from the weak one (released at the end of
   the tick), read `obs_source_media_get_state`, `get_time` and `get_duration` and call `setMediaState` (convert the
   OBS state with a `switch`; `BUFFERING` reads as Opening). Every 2nd tick (500 ms), `pl_dock_read_now` then
   `setNow`, then `pl_dock_now_free`. `with_status` is true when one of these holds, false otherwise: the first read
   after the dock is shown or a source chosen; `pl_dock_list_revision` differs from the one of the last status read;
   the playing name, the next name or `next_decided` differs from the last reading; `obs_source_active(source)`
   (read every tick, outside any lock) changed; a button of the dock was pressed since; 10 s passed since the last
   status read (starting value). A source that is gone (weak reference empty) clears the
   choice and calls `clearSource`.
5. `src/ui/playlist-dock.cpp` actions: Previous, Next, Restart, Stop call `obs_source_media_previous`, `_next`,
   `_restart`, `_stop`; Play/Pause, by the OBS state read at the press: Stopped or Ended →
   `obs_source_media_restart`; Playing, Opening or Buffering → `obs_source_media_play_pause(source, true)` (a pause
   while a load is pending is queued, `mps_play_pause`, R-UP-79); Paused or None →
   `obs_source_media_play_pause(source, false)` (from None, Playlister's Play starts the list); Error → nothing (the
   pill is disabled). Loop and Shuffle:
   a new `obs_data_t` with only `"loop"` (or `"shuffle"`) set, `obs_source_update(source, data)`, release.
   Properties: `obs_frontend_open_source_properties(source)`. Help: `char url[512];`
   `pl_help_page_url(obs_get_locale(), PL_HELP_PAGE, url, sizeof(url));` then `pl_help_open(url, dock_help_waited, NULL)`;
   on `PL_HELP_OPEN_FAILED`, `showNotice` with `HelpNoBrowser` and the URL as `%1` (`pl_text_cat`). Help works with
   no source chosen.
6. `data/locale/*.ini`: the Sprint 3 keys of Appendix C in all 13 files. `Dock.Properties` is OBS 33's own
   translation of `Properties`, listed in Appendix C (R-I18N-6).
7. `README.md`: a section "## Playlist panel" between "## Hotkeys" and "## Languages", at most 4 lines: where it is
   (**Docks → Playlister**), that the picker chooses the source, and what the buttons do. R-UX-18 stays as it is:
   R-DOCK-1 records the new section.
8. `TESTING.md`: rows D.5 to D.9 of Appendix B. `CHANGELOG.md`: extend the Sprint 2 bullet with "now playing, next,
   time, the play buttons, Loop, Shuffle, Properties and Help".

**New:** `DockMediaState`, `DockTransport`, `setMediaState`, `setNow`, `clearSource`, `showNotice`, `setControlsEnabled`, `transportPressed`, `loopToggled`, `shuffleToggled`, `propertiesPressed`, `helpPressed`, `dock_help_waited`.

**Keep as is**
- The Properties window, its Help button and its Now playing and Next settings.
- The 250 ms tick reads only the three media calls and `obs_source_active`; the names every 500 ms; the status block
  only on a change, and at least every 10 s.

**Tests to write**
- `tests/test-dock-view.cpp`, new cases: (a) `setNow` with playing "clip-14.mp4", next "intro.mov", decided: both
  names shown; with next "" and `next_decided` false: the Next line is the `NextFileName.Shuffle` English text; with
  next "" and decided: "End of the list". (b) `setMediaState(Playing, 83000, 296000)`: time "1:23 / 4:56", progress
  280, Play/Pause reads "PAUSE"; `Stopped`: it reads "PLAY"; `Error`: it is disabled. `clearSource()`: every pill but
  Help is disabled and the name reads "Nothing is playing". (c) Loop on in `setNow` checks the Loop pill and emits no
  `loopToggled`; a click on it emits `loopToggled(false)` once. (d) A click on each transport pill emits
  `transportPressed` with its action. (e) Fit, for each of the 13 locale files under `PL_LOCALE_DIR`: set a lookup
  that reads that file's `Key="Value"` lines (a small parser in the test), build the view, show it (not on screen)
  320 px wide (starting value: a narrow dock) and check that `minimumSizeHint().width() <= 320`, then once with
  `setMediaState(Playing, ...)` and once with `Paused`, for every visible pill,
  `fontMetrics().horizontalAdvance(text) <= width() - 2 * kPillPadX`. (f) Sample the Play/Pause pill (state Playing)
  at `(kPillPadX / 2, height() / 2)`, in its padding where no text is, times the image's `devicePixelRatio()`: gold.
  Save `dock-now.png` and `dock-now-de.png` when `PL_DOCK_SCREENSHOTS` is set.
- Run: the check; then CI.

**Done when**
- The check prints `CHECK PASSED`; the new `test-dock-view` cases pass on all four CI systems.
- No pill text is cut in any of the 13 languages (test e).
- `screens\dock-now.png` and `dock-now-de.png` are logged in `RUN-LOG.md`.

**If something doesn't fit:** leave out the progress bar and the status label (keep the time and the state). If the
fit test fails for a language, shorten that language's `Dock.*` text (never a reused key: Properties shows those) and
log it. If a reused pill text (`PlaylistPrev`, `PlaylistNext`, `Restart`, `Stop`, `Help`; at most 13 characters in
any of the 13 files today) does not fit, give that pill a new `Dock.*` text in all 13 files and keep the reused key as
its tooltip.

### Sprint 4: The list, and playing an item from it

**Rules first:** find "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `946a6f1`.
Expect to adjust them.

**What people will see:** the panel lists every item, as Properties' Play item list does ("2-14: Intro - clip.mp4
(D:/shows)"). The playing item is a purple bar, the next one has a gold mark, failed items are red, waiting ones dim.
A find box narrows the list, Follow keeps the playing item in view, and a double-click or Enter plays an item. When
folders hold waiting changes, an Apply waiting changes pill appears.

**Needs first:** Sprints 1 to 3.

**Read first**
- `src/core/dock-model.h` `struct pl_dock_line`, `pl_dock_lines_build`, `pl_dock_line_find`.
- `src/obs/dock-feed.h` `pl_dock_list_revision`, `pl_dock_read_list`.
- `src/ui/playlist-dock-view.cpp` and `src/ui/playlist-dock.cpp` as Sprint 3 left them.
- `REQUIREMENTS.md` R-UX-19: a list that played on every change of its selection would play on a turn of the mouse
  wheel, live.

**Know this first**
- `QAbstractItemView::activated` fires on a single click under some Linux desktop styles. Use `doubleClicked` and
  the Enter and Return keys only.
- A list can hold up to 100000 entries per playlist (`PL_MAX_ENTRIES`). Use a model with `setUniformItemSizes(true)`,
  not a `QListWidget`, and read the list only when its revision changed.
- After a model reset the selection and scroll position are gone. Before `setLines`, note the selected line's
  identity and the identity of the top visible line (`indexAt(QPoint(0, 0))`); after it, select the first by identity
  again and `scrollTo` the second with `PositionAtTop`. When Follow is on and the playing line changed, Follow's
  scroll wins.
- A Loop or Shuffle click runs the source's update, which raises the list revision: the list is read once again. That
  is expected.

**Steps**
1. `src/ui/playlist-dock-view.cpp`: a `QAbstractListModel` subclass `DockListModel` holding the lines as `QString`s
   (place, label, identity) plus row, item and flags, roles for each, and a role "find text" (place + " " + label);
   `void setLines(const struct pl_dock_line *lines, size_t count)` copies them (reset); `setPositions` sets the
   playing and next line and emits `dataChanged` for the old and new ones only.
2. `src/ui/playlist-dock-view.cpp`: a `QSortFilterProxyModel` on the find-text role, case-insensitive, fed by a
   `QLineEdit` (placeholder `Dock.Filter`, `setClearButtonEnabled(true)`); a `QListView` with
   `setUniformItemSizes(true)`, tooltip `Dock.List.Tooltip`; a checkable Follow pill (`Dock.Follow`, tooltip
   `Dock.Follow.Tooltip`, on at start); and a `QStyledItemDelegate` subclass `DockLineDelegate` that paints a line
   22 px high (starting value): the place in gold, the label in lilac; the playing line on a frame-purple fill with
   text in `onColor`; the next line with a 6 px gold bar at its left; a failed line's label in error red with
   `Dock.Failed` after it; a waiting line in dim with `Dock.Waiting` after it.
3. Place the list between the Next name and the pill grid; it takes the stretch. The find box and Follow sit in one
   row above it. Add the Apply pill (text `Dock.Apply`, tooltip `ApplyWaitingChanges.Tooltip`, gold) as pill row 4,
   all 6 columns wide, shown only while `now.waiting > 0`.
4. View API: `void setLines(const struct pl_dock_line *lines, size_t count);`,
   `void setPositions(size_t playingRow, size_t playingItem, bool playingEvicted, size_t nextRow, size_t nextItem);`
   (no playing mark when evicted; Follow on scrolls the playing line into view with `EnsureVisible` when the playing
   line changed); `clearSource()` now also empties the list and the find box, and the controller forgets the list
   revision it read, signals `void itemActivated(const QString &identity);` (double-click, Enter, Return) and
   `void applyWaitingPressed();`. `setNow` calls `setPositions` with the fields of `pl_dock_now`.
5. `src/ui/playlist-dock.cpp` timer: every tick, `pl_dock_list_revision`; when it differs from the last one read and
   500 ms passed since the last list read (starting value), `pl_dock_read_list`, `pl_dock_lines_build`,
   `setLines`, free both. A new source choice reads the list at once.
6. `src/ui/playlist-dock.cpp`: `itemActivated` calls the proc `play_item` through
   `proc_handler_call(obs_source_get_proc_handler(source), "play_item", &cd)`; when it answers stale, the next tick
   re-reads the list (force a read). `applyWaitingPressed` calls `apply_waiting` and shows `Dock.ApplyingWaiting` when
   `waiting` > 0, else `Dock.NothingWaiting`, through `showNotice`.
7. `data/locale/*.ini`: the Sprint 4 keys of Appendix C in all 13 files.
8. `TESTING.md`: rows D.10 to D.13 of Appendix B. `CHANGELOG.md`: extend the bullet with "the whole list, find,
   Follow, double-click to play, Apply waiting changes". `README.md` "Playlist panel": one more line on the list.

**New:** `DockListModel`, `DockLineDelegate`, `setLines`, `setPositions`, `itemActivated`, `applyWaitingPressed`.

**Keep as is**
- The lines, their order and their labels are those of Properties' Play item list (`add_media_to_selection`).
- A single click only selects; nothing plays without a double-click or Enter.

**Tests to write**
- `tests/test-dock-view.cpp`, new cases with a fixture of 5 lines built by `pl_dock_lines_build` (file row 1, folder
  items 2-1 to 2-3 with 2-2 FAILED, 2-3 PENDING, and a web address row 3; model rows 0 to 4 are places "1", "2-1",
  "2-2", "2-3", "3"): (a) the view lists 5 lines in order; (b) find text "2-" leaves 3 lines, "zzz" none, "" all 5;
  (c) `setPositions(2, 1, false, 2, 3)` (row and item count from 1, as `pl_dock_now` does): the model's playing role is
  true on model row 1 (place "2-1") only and its next role on model row 3 (place "2-3") only; (d) a double-click on
  model row 1 (QTest or `doubleClicked` emitted by code) emits `itemActivated` with its identity once; Enter on the
  selected line does too; a single click emits nothing; (e) the Apply pill is hidden with `waiting` 0 and shown with 1;
  Sprint 3's fit test (e) now also runs with `waiting` 1, so the Apply pill is measured; (f) `setLines` with 100000 lines
  takes under 1 s (log the time; a starting value). Save `dock-list.png` when `PL_DOCK_SCREENSHOTS` is set.
- Run: the check; then CI.

**Done when**
- The check prints `CHECK PASSED`; the new cases pass on all four CI systems.
- `screens\dock-list.png` shows the purple playing line, the gold next mark, a red and a dim line; logged.

**If something doesn't fit:** leave out the find box and Follow (keep the list, the marks and double-click to play).
Without `apply_waiting` (Sprint 1's smaller version), leave the Apply pill out.

### Sprint 5: Release 1.9.0 everywhere

**Rules first:** find "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has run these steps for this release. They follow how 1.8.0 was released on 2026-12-17
(tag `1.8.0`, PR #32 for the Arch file, Suite Setup PR #107).

**What people will see:** Playlister 1.9.0 on GitHub with the Windows installer, the Mac package and the Ubuntu
package; the Arch file on 1.9.0; Suite Setup installing 1.9.0; one sentence about the panel on the help page.

**Needs first:** Sprints 1 to 4 committed, and the last CI run of `release/1.9.0` green on every job.

**Read first**
- `buildspec.json` `version`; `.github/workflows/push.yaml` jobs `check-release-version` and `create-release`.
- `CHANGELOG.md` `## [1.8.0]`; `TESTING.md` lines that say "(1.8.0 now)" and the "Playlister 1.8.0" version lines.
- `dock-kit\ref\playlister-1.8.0\live.md`: the shape of the release notes.
- `packaging/arch/PKGBUILD`; `git show 9251b4b` (how the 1.8.0 Arch commit looked).
- `dock-kit\streamdeck-fadester` (the Suite Setup repo). If that folder is missing, first `git clone
  https://github.com/jbrick2070/streamdeck-fadester.git dock-kit\streamdeck-fadester`, then `npm ci` in it (`npm run check:help`
  needs it). There: `git show 51b3727f` (the 1.8.0 pins), `installer/update-pins.mjs`,
  `installer/macos/components.json`, `docs/help-src/locales/en.json` `pages.playlister.steps.transport.text`.

**Know this first**
- The tag must equal `buildspec.json`'s version (R-CI-1), or the release job fails. Tags here are annotated.
- The tag push builds a **draft** release with 8 files: Windows zip, Portable zip, Installer exe, Mac pkg and tar.xz,
  Ubuntu deb and ddeb, source tar.xz.
- The PKGBUILD downloads the tag's GitHub archive, so its sha256 can be set only after the tag exists.
- `streamdeck-fadester` is another repo with its own CI; its `main` may have moved since `287077cc`. Pull first.
- The help site publishes itself (Pages workflow) when `docs/help-src/**` changes on its `main`.

**Steps**
1. On `release/1.9.0`: `buildspec.json` version `1.9.0`; `CHANGELOG.md` `## [Unreleased]` becomes
   `## [1.9.0] - <today, YYYY-MM-DD>` with a first paragraph of one sentence: "The Playlist panel. None of it has been
   tried by hand in OBS yet (TESTING.md, "Playlist dock (1.9.0)")."; `TESTING.md`: "(1.8.0 now)" becomes "(1.9.0 now)"
   and the expected version lines read "Playlister 1.9.0"; under "After publishing a release", the 1.8.0 line becomes
   the same line for 1.9.0. Stage, run the check, QA (`qa-sprint-5-version.md`), commit `Version 1.9.0`, push, wait
   for green CI.
2. `gh pr create --repo jbrick2070/obs-playlister --base main --head release/1.9.0 --title "Playlister 1.9.0: the Playlist panel" --body-file <kit>\pr-body.md`
   (write `pr-body.md`: what the panel does in four lines, the rounds, the QA files, "not tried by hand in OBS").
   GitHub needs a moment to start the checks: ask `gh pr checks <number> --repo jbrick2070/obs-playlister` every
   20 s until it lists at least one check (at most 5 minutes; then `NEEDS-OWNER.md`), then
   `gh pr checks <number> --repo jbrick2070/obs-playlister --watch --fail-fast`. Green: `gh pr merge <number> --repo jbrick2070/obs-playlister --merge --delete-branch`.
   From here `release/1.9.0` is gone: the start prompt's restart rules say how a new run finds its place.
3. `git switch main`, `git pull --ff-only`. Wait for the Push run on `main` for that commit: as rules "Pushing" 3,
   with `--branch main`, until its `headSha` is `git rev-parse HEAD`; then `gh run watch <id> --exit-status`, green.
4. `git tag -a 1.9.0 -m "Playlister 1.9.0"` on that `main` commit (if the tag is already there from an earlier run,
   on that commit, don't tag again); `git push origin 1.9.0`. Find its run as rules "Pushing" 3 with `--branch 1.9.0`
   until its `headSha` is the tagged commit; `gh run watch <id> --exit-status`, green. The tag's build is the first
   one in `Release` instead of `RelWithDebInfo`.
   `gh release view 1.9.0 --repo jbrick2070/obs-playlister --json isDraft,assets` lists 8 assets.
5. Write `dock-kit\release-1.9.0\live.md` in the shape of 1.8.0's: a bold first line, "Close OBS
   first. Needs OBS Studio 33.0.0 or newer." (as 1.8.0's says it), at most 4 bullets on the panel (where it is, what it shows, the buttons,
   the list), the Downloads block with 1.9.0 names, the Arch line, the Issues line, and Checksums from
   `gh release download 1.9.0 --repo jbrick2070/obs-playlister --dir dock-kit\downloads` and `Get-FileHash -Algorithm SHA256`.
   Then `gh release edit 1.9.0 --repo jbrick2070/obs-playlister --notes-file <that file> --draft=false --latest`.
6. Arch: `git switch -c packaging/arch-1.9.0 origin/main`; `packaging/arch/PKGBUILD`: `pkgver=1.9.0`, `depends` add
   `'qt6-base'`, a new line `checkdepends=('ttf-dejavu')` after `makedepends` (`check()` runs the UI test, which needs
   a font), the sha256 of `https://github.com/jbrick2070/obs-playlister/archive/refs/tags/1.9.0.tar.gz` (download it
   twice, both hashes equal), its comment line "the GitHub archive of tag 1.9.0 (checked twice, <date>)". Stage, QA
   (`qa-sprint-5-arch.md`), commit `Update Arch PKGBUILD to 1.9.0`, push, PR to `main`, wait for its checks as in step
   2, green, merge with `--delete-branch`, `git switch main`, `git pull --ff-only`.
7. Suite Setup, in `dock-kit\streamdeck-fadester` (cloned in "Read first"): `git status` clean, `git switch main`, `git pull --ff-only`,
   `git switch -c pins/playlister-1.9.0`; `node installer/update-pins.mjs --playlister 1.9.0`; in
   `installer/macos/components.json` the `playlister` entry's version, file, url and sha256 (of the published pkg);
   `CHANGELOG.md`, `PUBLISHING.md` and `installer/README.md` as `51b3727f` changed them, for 1.9.0.
8. Help page, same branch: in all 13 `docs/help-src/locales/*.json`, add one sentence at the end of
   `pages.playlister.steps.transport.text`: "Or click **{{ui:obsDocks}}** in the menu bar at the top, then
   **Playlister**: that panel shows what plays and what comes next, with the same buttons." (translated; keep the
   token and the bold marks). `npm run check:help` passes. Stage, QA (`qa-sprint-5-suite.md`), commit `Suite Setup:
   pin Playlister 1.9.0; help: the Playlist panel`, push, PR, wait for its checks as in step 2, green, merge with
   `--delete-branch`, `git switch main`, `git pull --ff-only`.
9. `RUN-LOG.md`: the release entry (links of the release and the three pull requests). Then write `FINISHED.md` in
   this kit (Appendix D). On `main` (pulled): `git switch -c run-log/1.9.0`, `git add dock-kit`, commit `Playlist dock:
   run log and release notes`, push, PR to `main`. Only `dock-kit` changed, so no checks run (`.md` and kit files):
   merge it with `gh pr merge <number> --repo jbrick2070/obs-playlister --merge --admin --delete-branch`, then
   `git switch main`, `git pull --ff-only`.

**New:** `1.9.0`, `packaging/arch-1.9.0`, `pins/playlister-1.9.0`, `run-log/1.9.0`, `pr-body.md`, `dock-kit\release-1.9.0\live.md`, `FINISHED.md`.

**Keep as is**
- The Suite installer release and its Mac signing, and the Elgato listing: those stay the owner's.
- Midi Fadester and the other products keep their versions.

**Tests to write**
- None new. The release rests on CI: the branch, the pull request, `main`, the tag, and the two follow-up pull
  requests, each green.
- Run: the check before the version commit's push; `npm run check:help` before the Suite Setup push.

**Done when**
- `gh release view 1.9.0 --repo jbrick2070/obs-playlister` shows a published release, not a draft, with 8 assets.
- `main` has the merge, the tag `1.9.0` points at a commit on `main`, and `git ls-remote --heads origin release/1.9.0`
  prints nothing.
- The Arch and Suite Setup pull requests are merged and their branches deleted.

**If something doesn't fit:** a red step stops the release where it is: nothing after it runs. Write what happened and
the exact next command in `NEEDS-OWNER.md`. Never delete or move a published tag or release.

## Appendix A: R-DOCK rows for REQUIREMENTS.md section 11d

```markdown
## 11d. Playlist dock (2026-12-18)

| ID | Requirement |
|----|-------------|
| R-DOCK-1 | A panel in OBS's **Docks** menu, titled "Playlister" (`Dock.Title`), id `obs_playlister_dock`, registered in `obs_module_load` through `obs_frontend_add_dock_by_id` so OBS restores where it was; removed at OBS's exit event or at module unload, whichever comes first, once. README has a short "Playlist panel" section after Hotkeys (this adds to R-UX-18). |
| R-DOCK-2 | Qt 6 Widgets and the OBS frontend API are part of every build, on every system; there is no option to build without them (R-BEH-1). Only public Qt API, none newer than Qt 6.4 (Ubuntu 24.04 has 6.4.2). No Qt library or font is shipped: the plugin uses OBS's own Qt, so a future OBS on another major Qt needs a new build. Arch depends on `qt6-base`. The Help row in Properties still uses neither (R-UX-24). |
| R-DOCK-3 | A picker at the top chooses which Playlister the panel shows, among the scene collection's Playlisters by name. The choice is saved in the scene collection (module data `obs-playlister`, `dock_source`: the source's uuid). With no valid choice the first Playlister by name is chosen; with none, the panel says so. |
| R-DOCK-4 | The panel shows the state, the time and its progress, Now playing and Next as names (R-UX-11; Next as Properties says it with Shuffle on), the status lines of Properties' Status block, and the whole Play item list with its labels (R-UX-19), the playing and the next item marked, failed and waiting items marked. |
| R-DOCK-5 | Buttons: Previous, Play or Pause (Pause while it plays or opens, a pause during a load is queued as R-UP-79 says; Play when paused or idle; Restart when stopped or ended; off on an error), Next, Restart, Stop, Loop, Shuffle, Properties, Help (R-UX-24's page and browser), and Apply waiting changes while changes wait. An item plays on a double-click or Enter, never on a single click or a selection change (R-UX-19). |
| R-DOCK-6 | Threads: everything in the panel runs on OBS's UI thread. It holds only a weak reference to its source and takes a strong one per tick. It reads by polling while it is visible: media state and time every 250 ms, the playing and next names twice a second, the status block only when something it shows may have changed and at least every 10 s, the list only when its revision changed (`list_revision`, bumped where the lines change, never on an advance) and at most twice a second. Under its list lock the source does only what it already does there for Now playing, Next and Status: copies fields and strings and calls those helpers (`item_name`, `peek_next_locked`, `build_status_block`); no logging, no signals, no media calls. No source signal is connected. |
| R-DOCK-7 | The look: Fadester purple `#9146FF` and deep gold `#E9A84A` on `#08070B`, a painted frame of bars and rounded elbows, pill buttons, condensed capitals from the system's fonts. Style sheets are set on the panel only, never on the application. |
| R-DOCK-8 | Every text is a locale key in all 13 languages (R-I18N-6); `check-locale-keys` scans `.cpp` and `.hpp` too. Capitals are made with `toUpper`, except in Turkish, which keeps its own case. Properties is OBS's own word for it. |
| R-DOCK-9 | Two procs on each source, for the panel and for controllers: `play_item(string identity, out bool played, out bool stale)` plays an item by its identity (R-UP-20) and raises `media_next` when it did (R-UP-71); `apply_waiting(out int waiting)` does what **Apply waiting changes** does and answers how many changes waited. docs/CONTROLLERS.md has both. |
| R-DOCK-10 | Tests: `test-dock-model` (lines, labels, identities, time), `test-dock-view` (the panel drawn off screen on Windows, macOS and Linux: its parts, its colours, its signals, no button text cut in any of the 13 languages), the harness checks of both procs. The panel in a live OBS is a hand test (TESTING.md, "Playlist dock (1.9.0)"). |
```

## Appendix B: TESTING.md rows

Table header as in "Help button (1.7.0)": `| # | Check | Expected | Result |`. Every row's Result is `Pending`.

| # | Check | Expected |
|---|-------|----------|
| D.1 | Start OBS with this build; open the **Docks** menu | an entry **Playlister**; clicking it shows a floating panel with a purple frame and a gold title |
| D.2 | With no Playlister in the scene collection, open the panel | "Add a Playlister under Sources first."; add one: the picker shows it within a second |
| D.3 | Add two Playlisters, choose the second in the picker; close and start OBS again | the panel shows the second again; switch to another scene collection and back: each keeps its own choice |
| D.4 | Dock the panel into OBS's window, then make it float again; restart OBS | it stays where it was put, docked or floating |
| D.5 | Play a list; watch the panel | state, time, gold bar, Now playing and Next match OBS's own media controls and Properties |
| D.6 | Press each pill: Previous, Play/Pause, Next, Restart, Stop | each does what OBS's own media controls do (Play/Pause also pauses a clip that is still opening), and the panel follows within half a second |
| D.7 | Press Loop and Shuffle in the panel; open Properties | the checkboxes there changed the same way; with Shuffle on, Next in the panel says what Properties' Next says |
| D.8 | Press Properties, then Help | Properties of the chosen source opens; Help opens Playlister's help page in OBS's language |
| D.9 | Set OBS to Turkish, then German, then Japanese; open the panel | Turkish keeps its normal case; German is in capitals; no button text is cut in either |
| D.10 | A list of a folder with 20 files; double-click the 5th | it plays; the purple bar moves to it; a single click alone plays nothing |
| D.11 | Type part of a name in the find box; turn Follow off and scroll away; turn it on | the list narrows; Follow brings the playing line back into view at the next item |
| D.12 | Make one file fail (rename it while it is listed) and add a new file to a folder with Freeze the list during playback on | the failed line is red; Apply waiting changes appears; pressing it adds the file and says so |
| D.13 | A folder of 20000 files | the panel opens it in under 2 seconds and OBS's video does not stutter when an item changes |

Two lines for "Known residual risks":
- The Playlist panel uses OBS's own Qt; an OBS built on another major version of Qt needs a new Playlister build. On
  Linux it ran only in CI, with the OBS the Ubuntu harness installs.
- The panel copies the whole list under the source's lock when the list changes; for lists of tens of thousands of
  items that copy is not measured (D.13).

## Appendix C: locale keys

Reused, already in all 13 files: `CurrentFileName`, `NextFileName`, `NextFileName.Shuffle`, `Shuffle`, `LoopPlaylist`,
`PlaylistPrev`, `PlaylistNext`, `PlayPause`, `Restart`, `Stop`, `Help`, `Help.Tooltip`, `HelpNoBrowser`,
`ApplyWaitingChanges.Tooltip`.

New (en-US text; translate into the other 12, same placeholders, UTF-8 without BOM):

| Sprint | Key | English |
|--------|-----|---------|
| 2 | `Dock.Title` | Playlister (the product name, the same in every language) |
| 2 | `Dock.NoSource` | Add a Playlister under Sources first. ("Sources" as OBS 33 says it, below) |
| 2 | `Dock.Choose` | Choose a Playlister |
| 3 | `Dock.Nothing` | Nothing is playing |
| 3 | `Dock.EndOfList` | End of the list |
| 3 | `Dock.State.None` | Idle |
| 3 | `Dock.State.Playing` | Playing |
| 3 | `Dock.State.Opening` | Opening |
| 3 | `Dock.State.Paused` | Paused |
| 3 | `Dock.State.Stopped` | Stopped |
| 3 | `Dock.State.Ended` | Ended |
| 3 | `Dock.State.Error` | Error |
| 3 | `Dock.Play` | Play |
| 3 | `Dock.Pause` | Pause |
| 3 | `Dock.Loop` | Loop |
| 3 | `Dock.Shuffle` | Shuffle (one short word; the Properties text `Shuffle` is too long for a pill in some languages) |
| 3 | `Dock.Properties` | Properties (OBS 33's own translation, below) |
| 4 | `Dock.Apply` | Apply changes |
| 4 | `Dock.ApplyingWaiting` | The waiting changes are being applied. |
| 4 | `Dock.NothingWaiting` | No changes were waiting. |
| 4 | `Dock.Filter` | Find in the list |
| 4 | `Dock.Follow` | Follow |
| 4 | `Dock.Follow.Tooltip` | Keep the playing item in view |
| 4 | `Dock.Failed` | failed |
| 4 | `Dock.Waiting` | waiting |
| 4 | `Dock.List.Tooltip` | Double-click an item, or select it and press Enter, to play it now. |

`Dock.Properties` in each language, copied from OBS 33's `frontend/data/locale/<lang>.ini`, key `Properties`:
de-DE `Eigenschaften`, en-US `Properties`, es-ES `Propiedades`, fr-FR `Propriétés`, it-IT `Proprietà`, ja-JP
`プロパティ`, ko-KR `속성`, nl-NL `Eigenschappen`, pt-BR `Propriedades`, ru-RU `Свойства`, tr-TR `Özellikler`, zh-CN
`设置`, zh-TW `屬性`.

OBS 33's word for its Sources panel (`Basic.Main.Sources`), to use in `Dock.NoSource`: de-DE `Quellen`, en-US
`Sources`, es-ES `Fuentes`, fr-FR `Sources` (OBS has no French text; it shows the English word), it-IT `Fonti`, ja-JP
`ソース`, ko-KR `소스 목록`, nl-NL `Bronnen`, pt-BR `Fontes`, ru-RU `Источники`, tr-TR `Kaynaklar`, zh-CN `源`, zh-TW `來源`.

Pill texts (`Dock.Play`, `Dock.Pause`, `Dock.Loop`, `Dock.Shuffle`, `Dock.Apply`) stay short: at most 14 characters
(starting value; Sprint 3's fit test decides).

## Appendix D: FINISHED.md

One line per sprint (done, smaller version, or blocked, with the commit), what the QA found in each, the CI run links,
the release and pull request links, the pictures in `screens\` worth a look, and what needs the owner: the hand tests
of TESTING.md "Playlist dock (1.9.0)", the Suite installer release, the Elgato listing.
