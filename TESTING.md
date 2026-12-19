# obs-playlister -- Manual test checklist

Automated tests run with:

```
ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --no-tests=error
```

### Windows-only tests: also run by hand before a release

CI runs `ctest` on Windows, macOS, Ubuntu and Arch for every pull request and every push to main, so the tests below (and every `#ifdef _WIN32` part
of the others) run on the Windows runner. Two cases depend on the machine and are skipped where it cannot provide
them: the mapped case of `test_network_drive` and `test_admin_share`. So that they run unskipped, `ctest` is also run
by hand on Windows, with the command above, before every release:

- `test-provider-folder`, its Windows-only cases: `test_replaced_folder` (a folder renamed away while another takes
  its name), `test_prefixed_row` (a row typed with `\\?\`), `test_names_ending_in_dot` (folders whose names end
  in a dot or a space), `test_subfolder_that_fails` (a subfolder held open without sharing: left out at once with
  no good list yet, kept stale for two failed listings, left out at the third, back when readable),
  `test_network_drive`'s mapped case (defines a free drive letter for the session; skipped where none is free,
  the definition is refused or the letter is no network drive), `test_admin_share` (skipped where
  `\\localhost\C$` cannot be reached), and the Windows halves of `test_network_drive` and
  `test_subfolder_error_kinds`;
- `test-fold-key` and `test-fetch` as built on Windows (`fold-key-win.c`, WinHTTP).

| Date | Machine | Build | Result |
|------|---------|-------|--------|
| 2026-11-27 | Windows 11 Home 26200, Visual Studio 2022 Build Tools | branch `review-fixes-2026-11-27`, RelWithDebInfo | 40 of 40 passed (with `test-subfolder-failures`, which CI runs too); the mapped case of `test_network_drive` and `test_admin_share` ran (not skipped). One earlier full run had `test-fetch` (not changed on the branch) fail once; it passed when run again and in the next full runs |
| 2026-11-27 | Windows 11 Home 26200, Visual Studio 2022 Build Tools | branch `release/1.5.1` (version 1.5.1), RelWithDebInfo | 40 of 40 passed in one full run; the mapped case of `test_network_drive` and `test_admin_share` ran (not skipped) |
| 2026-12-17 | Windows 11 Home 26200, Visual Studio 2022 Build Tools | branch `release/1.8.0` (version 1.8.0), RelWithDebInfo | 52 of 52 passed in one full run; the mapped case of `test_network_drive` and `test_admin_share` ran (not skipped) |

### After publishing a release

- After publishing 1.9.0: set pkgver=1.9.0, add `qt6-base` to depends and `checkdepends=('ttf-dejavu')`, and the
  sha256 in packaging/arch/PKGBUILD (the sha256 of the GitHub archive of tag 1.9.0), in a commit of its own. The PKGBUILD downloads the tag's archive, so this cannot be done before.

## Runtime harness (automated, needs OBS)

`tests/obs/run-harness.ps1` runs `tests/obs/playlister-harness.lua` inside a portable OBS 33 and drives one
Playlister source through: play, auto-advance at the end of a file, next and previous, stop (no advance),
Play then Pause at once from stop (both happen: the item reloads and stays paused), Play again, pause, seek, restart, a speed change, hide and show (stop/restart and stop/play-next), end of
the list with loop off, wrap-around with loop on, next then pause in a row, Properties (the Select File list,
Refresh, the identities Select File stores, Play Selected File with nothing chosen, with a position
saved before Phase 2 (reported, not played) and with item 1 chosen, counting `media_next` signals)
and save, and removal; then a second source whose saved current row is an empty folder: it must move on to the
next row, the Select File list must leave the empty folder out, next and wrap must pass over the empty row, next
with shuffle on and loop off must leave the last row, removing the playing row while turning shuffle off must fall
back past the empty row, a row with an empty path added above the playing row must neither move nor restart it,
editing the playing row's path must play the new file, and when the playing row becomes an empty folder the
source must report stopped and next must still play the file after it. The runner fails the run if the empty
folder is ever loaded as a file. A third source has a folder row (the runner makes a temporary folder of hard links
to the three files): settings saved before Phase 2 must migrate and resume on the saved file, save must write the
new resume keys, and a restarted source must resume by row uuid and key, save the folder row's kind, list the
folder items by identity, report a choice whose occurrence is gone (or a folder row's own identity) and play a
folder item it names, then keep playing it while a file in its folder is renamed (the list follows in name
order) and while a new file is copied in (it joins once admitted), pass over a harness copy rewritten in place while it is
still being written and play it once admitted, and with loop off keep the ended last item through a folder change; a
source with that folder as its only row then ends on the folder's last item, takes in a new file and must start Play
at item 1 rather than at the ended item, must ignore `select_index` one past the last row and at -1 (the runner fails
the run unless the log says so for both), and must play and pause a selection made after the end; a
newest-only source on the same folder then plays that copy, keeps playing it when a newer copy arrives and takes its
place in the list, and plays the newer one after its end (R-DIR-8); its migrated predecessor uses a junction named like a media file, which only the kind the
migration saves keeps a folder. A fourth source has a row saved as a folder that does not exist: it must stay a
folder and be passed over (the runner fails the run if a folder path is ever loaded as a file), and a row saved
without a uuid must be given one and play when chosen by it. Two more sources check R-BEH-5: a missing file and a
file that is no media are skipped for the file after them, and a list of only those stops instead of cycling (Play
tries them once more and stops again); a corrupt still fails by its 5 s startup window and the list stops; the runner
fails the run unless the corrupt file was loaded exactly 3 times and the corrupt still once. A last source holds a
valid still the runner makes (R-DIR-9) for 4 s: playing with the hold as its duration and on screen, a seek inside it
ignored, a pause that freezes the hold, a stop after which nothing moves on, Play that holds it again from the start,
and then the next row. After the newest-only source, a source with Hold changes until the next Play on the harness folder
shows the folder options as one labeled group in Properties (ranges, tooltips and the Browse dialog's still images
checked; N, the interval and the Apply button follow their options), keeps a new file waiting for 5 s while it
plays, and adds it, without a reload, once Apply waiting changes now is pressed (R-LIST-3, R-DIR-11, R-UP-10).
Along the way the status block (R-LIST-5) is read as Properties shows it: file rows with nothing to report, a stale
choice as a warning right after Play Selected, an empty folder row, a folder's file still being written, "1 of 5
files" in the newest mode, the locked list's waiting change and its absence once applied, the missing folder as an
error, failed rows as errors, the line saying why playback stopped, and no setting holding it. It needs a portable
OBS 33 (with `portable_mode.txt`) and three local media files of different durations, and exits with 0 only
when every check passed.

```
.\tests\obs\run-harness.ps1 -ObsRoot <portable OBS 33 folder> -Files <a.mp4>, <b.mp4>, <c.mp4>
```

The script installs the current build into `<ObsRoot>\plugins\obs-playlister`. A plain folder there is replaced. If
that folder is a junction or symbolic link (a test OBS that loads the installed plugin from
`C:\ProgramData\obs-studio\plugins\obs-playlister`), the script stops with a message instead, because deleting
through the link can empty the real plugin folder and replacing it with a copy breaks the link (both happened on
2026-11-08). `-InstallIntoLinkedPlugin` copies the build through the link instead, overwriting files and deleting
nothing: that installs the build into the real plugin folder, and the script says so.

On Linux, `tests/obs/run-harness.sh` does the same with the installed OBS, after `sudo cmake --install build`
(Linux port step 6). It makes its own three videos with ffmpeg (30 s, 45 s, 20 s), runs OBS with a configuration of its
own (`XDG_CONFIG_HOME` in a temporary folder, so the user's OBS settings are never touched), starts Xvfb when there is
no display and asks Mesa for software OpenGL, and stops OBS with SIGINT once the script is done:

```
tests/obs/run-harness.sh
HARNESS_LOG_COPY=/tmp/harness-log.txt TIMEOUT_SECONDS=600 tests/obs/run-harness.sh
```

The CI job `ubuntu-obs-harness` runs it under Xvfb on every push; it passed there first on run 41258893885 (check V25). Expected keys are folded per platform (`K()` in the script).

Since the 2026-11-20 review the Linux runner fails a run not only on a failed check but also when OBS has to be ended after the 30 s it gets to exit (a hang on exit), when OBS does not report `Number of memory leaks: 0`, and when the number of passed checks is not the number the script declares. `playlister-harness.lua` reads its own text when it is done, counts every `check("name",` and `check_status("name",` in it, logs a FAIL for each declared check that did not run and writes the number declared with `HARNESS DONE`, so no count is kept by hand. The same review added the steps "source for edits while standing still" to "first file added" (a list edit while paused or stopped starts nothing; Play starts the row now in that place); they have not been run yet. The verdict is in `tests/obs/harness-verdict.sh`, and `tests/obs/test-harness-verdict.sh` (a ctest on Linux and macOS) proves each of those failures is caught, from made-up logs. `run-harness.ps1` is unchanged: it still reports a leak without failing, except for the Phase 3a acceptance.

| Date | OBS | Build | Result |
|------|-----|-------|--------|
| 2026-10-24 | 33.0.0 portable | Phase 2 step 1.2 | 23 passed, 0 failed, no memory leaks |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 1.3 | 37 passed, 0 failed, no memory leaks. Mutation checks: with upstream's `actual_media` test put back into `play_media_at_index`, 5 checks fail; with upstream's settings-array index in `update` (R-UP-77), 3 fail |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 1.4 | 44 passed, 0 failed, no memory leaks. Mutation checks: with Play Selected raising `media_next` every time (R-UP-71), 1 check fails; with upstream's folder test in the Select File list (R-UP-66) and upstream's `get_state` (R-UP-78), 2 fail. Upstream's Play Selected with nothing chosen (R-UP-65) crashes, so it was not run |
| 2026-10-24 | 33.0.0 portable, beside a running OBS 33 | Phase 2 step 4 (part 1) | 52 passed, 0 failed, no memory leaks, in three runs in a row. Mutation check: without the R-UP-80 save guard the resume chain fails (5 checks). With another OBS running the portable copy's video thread sometimes stalls for seconds ("the media source has not applied an update for 2 s"); load waits allow 15 s. After the second QA pass (pause held across newer commands, progress as a third distinct time): 52 passed, 0 failed, no memory leaks, three runs in a row, no OBS running beside it, no startup-window warning |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 4 (part 2) | 69 passed, 0 failed, no memory leaks, three runs in a row; the runner's temporary folders and junction removed and the three media files unchanged. Mutation check: without the migration saving folder kinds, 5 checks fail and the runner reports the junction loaded as a file (314 loads, as loop is on and the unopenable row is the only one: the full-pass stop of R-BEH-5 is Phase 2 step 6) |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 5 (part 2) | 76 passed, 0 failed, no memory leaks, three runs in a row; folder rows now come from the folder provider asynchronously, and every earlier folder check passed unchanged |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 5 (part 3) | 79 passed, 0 failed, no memory leaks, three runs in a row. Mutation check: with the pending check disabled, Next loads the file still being rewritten (1 check fails) |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 6 (part 1) | 84 passed, 0 failed, no memory leaks, three runs in a row (before the QA fixes; see the next row); the corrupt file loaded 3 times. Mutation check: with the failure marks ignored, the list of failing entries cycles (31 loads of the corrupt file) and 2 checks plus the runner's load guard fail |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 6 (part 1), after QA | 86 passed, 0 failed, no memory leaks, three runs in a row; the corrupt file loaded exactly 3 times and the corrupt still once. Mutation check: without a still's end waiting for its startup, the corrupt still loads 50 times and the run fails |
| 2026-10-24 | 33.0.0 portable | Phase 2 step 6 (part 2) | 95 passed, 0 failed, no memory leaks, three runs in a row; the still held 4 s, paused and resumed, stayed stopped after a stop, and was held again after Play |
| 2026-10-25 | 33.0.0 portable | Phase 2 step 6 (part 3) | 101 passed, 0 failed, no memory leaks, three runs in a row; the evicted item played on, restarted from its copy with Current File naming its row alone, and the newer file followed its end. Mutation check: with the eviction treated as a deletion, playback stops when the newer file arrives and 3 checks fail |
| 2026-10-25 | 33.0.0 portable | Phase 2 step 7 (part 1) | 105 passed, 0 failed, no memory leaks, three runs in a row; the new file waited 5 s with the list locked and joined within one poll of the button. Mutation checks: with the button's request removed, the file is still waiting 15 s later (1 check fails); with the lock option ignored, the file joins at once (1 check fails) |
| 2026-10-25 | 33.0.0 portable | Phase 2 step 7 (part 2) | 116 passed, 0 failed, no memory leaks, three runs in a row, and once more after the stale-choice check also read the info type. Mutation checks: with the snapshot's change count left at 0, the waiting-change check fails; without the status update in Play Selected, the stale notice is missing from the open Properties and 2 checks fail. How the dialog draws the block is item 2.1 |
| 2026-10-25 | 33.0.0 portable | Phase 2 step 8 (part 2) | 117 passed, 0 failed, no memory leaks, four runs (the last after the QA fixes); Play then Pause at once from stop left item 2 paused at 120 ms. Mutation check: without the pending-load rule the pause is dropped and the item plays on to 2.4 s (1 check fails) |
| 2026-10-25 | 33.0.0 portable | 0.3.0 (version bump) | 117 passed, 0 failed, no memory leaks; the load line reads `plugin loaded successfully (version 0.3.0)` |
| 2026-10-25 | 33.0.0 portable | 0.3.1 (renamed Playlister) | 117 passed, 0 failed, no memory leaks; the load line reads `plugin loaded successfully (version 0.3.1)`; the sources are found by their unchanged id |
| 2026-10-28 | 33.0.0 portable | Phase 3a step 5 (part 1), ecc1439 | 117 passed, 0 failed, no memory leaks, twice. Every run on 2026-10-27/28 before this failed with media time stuck at 40 ms: Studio Mode was on in this portable OBS (it is shared with other projects' tests), so the harness sources sat in a preview scene that never played. With Studio Mode on the same build failed 11 checks; with it off, nothing failed. The runner now turns Studio Mode off for its run and restores user.ini |
| 2026-10-28 | 33.0.0 portable | 0.4.0 (version bump) | 117 passed, 0 failed, no memory leaks; the load line reads `plugin loaded successfully (version 0.4.0)` |
| 2026-10-28 | 33.0.0 portable | 0.4.1 step 4 (R-BEH-7) | 123 passed, 0 failed, no memory leaks. New: a hidden source keeps the size it had (1920x1080); a stopped still keeps its own size (320x180, smaller than the canvas, so not the canvas fallback); save writes the size the source reports (320x180); in a scene that is not live a source that never played (state none) reports the canvas size (1920x1080), one with a saved size reports it (640x360) and one with no rows 0x0. Mutation check: with only the child's size reported, as before 0.4.1, 5 checks fail (0x0 for each) |
| 2026-10-31 | 33.0.0 portable | Linux port, the version line (R-LIST-6) | 124 passed, 0 failed, no memory leaks. New: Properties names the running version ("Playlister 0.4.0" before the bump) and no setting holds it. Earlier Linux port steps 1, 2 and 5 left the harness at 123 passed, and the Phase 2 and Phase 3a acceptance at 38 and 41 |
| 2026-11-01 | 32.2.0 (Ubuntu 24.04, OBS PPA), RunPod CPU pod, Xvfb and Mesa software OpenGL | Linux port step 6, 6a83b2a with run-harness.sh | 124 passed, 0 failed, no memory leaks: the first run inside OBS on Linux (`tests/obs/run-harness.sh`; ctest 24 of 24 on the same machine) |
| 2026-11-01 | 32.2.0 (Ubuntu 24.04, OBS PPA), GitHub Actions runner, Xvfb and Mesa software OpenGL | Linux port step 6, 4fa0ec0 (CI run 41258893885) | 124 passed, 0 failed (check V25 passed: the harness runs in OBS in CI; the job now fails the run on a failure) |
| 2026-11-01 | 33.0.0 portable | 0.5.0 (version bump) | 124 passed, 0 failed, no memory leaks; the load line reads "plugin loaded successfully (version 0.5.0)" and Properties ends with "Playlister 0.5.0" |

## Phase 2 acceptance (automated, needs OBS)

`tests/obs/phase2-acceptance.lua` runs the PLAN step 8 items that can be staged on this machine against the real
render folder:

```powershell
.\tests\obs\run-harness.ps1 -ObsRoot C:\Users\jeffr\OBS-Studio-33-Portable -Files $files `
  -Script phase2-acceptance.lua -Otr C:\Users\jeffr\Documents\ComfyUI\output\otr\obs -TimeoutSeconds 600
```

The runner makes a temporary folder of hard links to every render (a link shares its file's dates, and removing it
leaves the file), lists their names in date order, prepares a folder of two links to move away and back and an empty
folder with a deny-read entry for the current user on that folder alone (removed afterwards), and checks whether this
machine reaches its own admin share. Everything the script writes into the link folder it removes again. The runner refuses a render folder holding a file named `zz-...` (the script's own names), and
the script refuses a link folder the runner did not make.

| # | Check | Expected |
|---|-------|----------|
| 2.2 | The render folder as a folder row, default options; then newest only; then newest 5 | first listing in seconds; the list in date order, oldest first, exactly as the folder's dates sort (Directory Sorter parity, R-DIR-12); "1: folder - N files"; the oldest plays first; newest only lists the newest render alone ("1 of N files"); newest 5 lists the five newest, oldest first |
| 2.3 | A new render copied in | joins within about 3 s, as the newest |
| 2.4 | The producer contract: written as `.mp4.part`, then renamed to `.mp4` | not listed under the partial name; joins once renamed |
| 2.5 | A file growing 1 MB every 100 ms for 8 s; a file held open for writing | neither is listed while written; the held file is counted ("waiting for 1 file to finish writing") and playback goes on; each joins within about 3 s once complete |
| 2.6 | A case-only rename; A -> B -> C with shuffle on and Hold changes until the next Play, then Apply waiting changes now; renaming and deleting the playing render | the renamed item keeps its place and shows its new name; the renames wait ("N changes waiting") and are applied at once as one renamed item while playback goes on; Windows refuses to rename or delete the playing file (the child holds it open; every run so far) and playback goes on |
| 2.7 | Sort by name, descending, mid-play | the list follows natural order, descending; playback keeps its place |
| 2.8 | 2,000 small text files at once, with the folder check off | a render copied in afterwards joins within 12 s (about 3 s by notification; after a run of overflows the folder is listed on the 10 s interval instead, and a dead watch would wait for the 60 s safety net); the text files are not listed. The burst can overflow the change buffer (the log says "more changes than the buffer holds" when it does); in these runs it did not, and the overflow path is covered by `test-folder-state` and by 2.11 |
| 2.9 | A watched folder moved away, then back | "folder not found (deleted, drive removed or share offline); checking again every <n> s; using the list read at <time>" as an error, the list kept; back to "2 files" when it returns |
| 2.10 | A folder the user may not read, added as a row | still a folder row (by its attributes), "access denied (permissions or security software)" as an error; the log names Win32 error 5 (the runner fails the run without that line) |
| 2.11 | The media folder by a UNC path (`\\localhost\C$\...`) | listed, plays, and still listed 12 s later, past the folder check; the share's overflow right after the first listing is logged and listed again |
| 2.14 | A folder listed for the first time while a render is still being copied into it (the plugin's side of OBS starting during a copy) | the admitted renders play within about 3 s; the copy is counted as being written and not listed while it grows; it joins within about 3 s once complete |
| 2.19 | A corrupt still in a source shown in no scene (Pause when not visible), then shown; a valid file with Close file when inactive and Always play in a source shown in no scene, then shown | hidden for 10 s, the still is not failed, and once shown it fails within its 5 s window; the hidden file is not failed and plays once shown. (A paused source's window waits too, checked by `test-startup`; a pause is ignored for a child that has already failed, as for a stopped one) |

| Date | OBS | Build | Result |
|------|-----|-------|--------|
| 2026-10-25 | 33.0.0 portable | Phase 2 step 8 (part 1) | 29 passed, 0 failed, no memory leaks, in four runs (the last on the final code); the first listing of 177 renders took 91 to 699 ms; one overflow logged per run (the share's, right after its first listing); the renders unchanged afterwards (177 files, none written, one link each). The first runs, before the fixes, failed 2.10 (the denied folder became a file row) and 2.11 (the UNC row flapped with Win32 error 234) |
| 2026-10-25 | 33.0.0 portable | Phase 2 step 8 (part 2) | 38 passed, 0 failed, no memory leaks, three runs (the last after the QA fixes); the admitted renders played 0.2 s after a first listing during a copy, and the copy joined 2.6 s after it was complete; the hidden still failed 5.0 s after it was shown; the renders unchanged and nothing left behind |
| 2026-10-28 | 33.0.0 portable | Phase 3a step 5 (part 1), ecc1439 | 38 passed, 0 failed, no memory leaks; folder publishing moved to `providers/publication.c` in Phase 3a step 3, and every item passed unchanged (the render folder now holds 30 files; first listing 199 ms) |

## OBS 33 child behavior (Phase 2 step 6 spike)

`tests/obs/spike-child-signals.lua` (run with `run-harness.ps1 -Script spike-child-signals.lua`, with
`PLAYLISTER_SPIKE_JPG` naming a valid JPEG) drives a plain Media Source and logs every media signal and every change
of state, time, duration and size against the moment of each update. Recorded 2026-10-24 in portable OBS 33.0.0:

| Case | What OBS 33 does |
| --- | --- |
| Any load | `obs_source_update` returns at once; on the next tick the update is applied, `media_started` fires (for every case below, a missing file included) and then the `update` signal |
| Valid mp4 | media time past 0 about 30 ms after the update, video size about 100 ms after |
| Missing file | `media_ended` about 20 ms after the update; state ENDED, time 0, size 0 |
| Corrupt mp4 | `media_ended` about 3 ms after the update; time 0 |
| Valid jpg, `clear_on_media_end` on (the default) | `media_ended` about 3 ms after the update; time 40 afterwards; the size never shows (the frame is cleared at the end) |
| Valid jpg, `clear_on_media_end` off | ends the same way; time 40, and the size stays (320x180) |
| Empty path after a kept jpg | the size stays: an unload does not blank a latched still |
| `obs_source_media_stop` after a kept jpg | `media_stopped`, state STOPPED, size 0 |
| Corrupt jpg | `media_ended` about 2 ms after the update; time 0 |
| Dead URL (`http://127.0.0.1:9/...`) | reports PLAYING with time 0 for 5.5 s, then `media_ended`; OBS starts it again by itself about 10 s later (another `media_started`) |
| Valid mp4 after the URL | for about 60 ms the size reads the earlier jpg's (320x180), then the mp4's |

So `media_started` proves nothing (R-BEH-5), the media time separates every case (a valid jpg reads 40, a corrupt one
0), and the video size is no evidence: it can come back from an earlier still. The player judges startup by the time
(or audio) only, so it needs no blanking call; `obs_source_media_stop` would blank, but as a queued media action it
could reach the next load.

## Manual checks

This file lists what needs OBS itself. Each item names the expected
`[obs-playlister]` log line where there is one (REQUIREMENTS R-TST-6). OBS logs
are in `%APPDATA%\obs-studio\logs\` (macOS: `~/Library/Application Support/obs-studio/logs/`). Record the date, OBS version and result
next to each item.

## Phase 1 (version 0.2.0)

Setup: OBS Studio 33.0.0 installed (D-1). Plugin copied to
`C:\ProgramData\obs-studio\plugins\obs-playlister\` from
`release/RelWithDebInfo/obs-playlister`, so the folder holds exactly
`obs-playlister.dll`, `obs-playlister.pdb`, `data\manifest.json` and
`data\locale\en-US.ini`. From Phase 2 on these run on the current build (the waiver in PLAN section 7), so the
version expected in 1.1 and 1.2 is that build's (1.9.0 now).

| # | Check | Expected | Result |
|---|-------|----------|--------|
| 1.1 | Start OBS 33 and open the log | `[obs-playlister] plugin loaded successfully (version 0.2.0)` on the Phase 1 build, the current build's version on later ones; module list shows `obs-playlister.dll`; source list shows `'Playlister' (obs_playlister_source)` | 2026-10-24, OBS 33.0.0 portable (plugin in `plugins\obs-playlister\`): pass. Load line logged; the Plugin Manager's modules.json lists OBS Playlister 0.2.0 with source `obs_playlister_source`; clean exit, 0 leaks. 2026-10-24, OBS 33.0.0 system install (plugin in `C:\ProgramData\obs-studio\plugins\obs-playlister\`, Phase 1 build): pass. Load line logged next to `[media-playlist-source] plugin loaded successfully (version 0.1.3)`. |
| 1.2 | Tools > Plugin Manager | "Playlister" ("OBS Playlister" before 0.3.1), version 0.2.0 on the Phase 1 build and the current build's version on later ones, no Legacy chip; Media Playlist Source still shows its Legacy chip. Note which manifest fields are displayed (PLAN V7) and whether the Discover tab is still "Coming soon" (D-10) | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.3 | Windows security (R-PLAT-10) | `Get-AuthenticodeSignature` on the DLL reports NotSigned; Windows Security protection history and the Code Integrity log show nothing for `obs64.exe` or `obs-playlister.dll` | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.4 | Add a "Playlister" source; open Properties | Labels read "Loop Playlist", "Shuffle", "Use hardware decoding when available" (checked by default, D-11), never raw keys | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.5 | Add two video files; play | first file plays; Current File shows `1: <path>` after Refresh | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.6 | Hardware decoding | Task Manager > GPU shows "Video Decode" activity while a file plays | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.7 | Next / Previous (media controls and hotkeys) | moves between the two files; hotkeys appear under the source as "Next" / "Previous" | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.8 | Loop on, let the last file end | wraps to the first file | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.9 | Loop off, let the last file end | stops; restart plays again as A restart plays says | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.10 | Shuffle on, Loop on, two files: both play once, then one starts the second pass; pick the other file in Select File, press Play Selected File and let it play to the end (R-UP-75) | no crash; a new shuffled pass starts | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.11 | Shuffle on, Loop on, three files: all three play once; while the fourth file plays (the first of the second pass), remove it from the list, then add it back (R-UP-73) | no crash at either edit; playback continues | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.12 | Speed 50% and 150% | playback speed changes (the video restarts, as the warning says) | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.13 | Each visibility behavior: hide and show the source | Stop/restart, Pause/unpause, Always play, Stop/play next behave as named | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.14 | A restart plays: current file vs first file | Restart replays the current file, or starts at file 1 | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.15 | Add a folder row; play | its files play in order; Select File lists them as `N-M: <path>` | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.16 | Play Selected File with a chosen item | jumps to that item | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.17 | Move a listed file away, restart OBS | the missing-files dialog offers to find or remove it | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.17a | As 1.17, but before acting in the dialog add a row to the playlist and apply, then point the dialog at the moved file (R-UP-67, Phase 2 step 1.4 build) | the row is relocated; no crash | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.17b | Add a folder row and apply, close OBS, rename that folder, start OBS (R-UP-34, R-LIST-1; Phase 2 step 4 build) | the missing-files dialog does not list the folder; the folder row is passed over; renaming the folder back and pressing OK in Properties plays its files again | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.18 | Close OBS while item 2 plays, start OBS again | item 2 resumes | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.19 | Script `select_index` with `media_index` past the end | nothing happens; the log says `select_index: row N is out of range (M rows); ignored` (R-UP-5) | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.20 | Both plugins at once | a Media Playlist Source and a Playlister source work side by side | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 1.21 | Packaging (D-2, PLAN V9) | each zip extracts to the layout above; the Inno installer (unsigned, SmartScreen prompt expected) installs the same tree; the portable zip loads in a portable OBS 33 | 2026-10-24, Phase 1 build (CI run 40134077740): partial. Both zip layouts are as above, and the CI portable zip loads in a portable OBS 33.0.0. The Inno installer was not run (it needs an administrator); that part is pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |

## Phase 2 (version 0.3.0)

Setup as Phase 1, with the Phase 2 build. Items the runtime harness covers are not repeated here.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| 2.1 | Open Properties of a source whose list has a file, a folder and a missing file; press Esc without changing anything; then choose an item, remove it from the folder, press Play Selected File | the Status block under the playlist shows one row per line (`1: file`, `2: folder - N files`, `3: file - could not be played` once it failed), in the error color when a row failed; Esc closes Properties without asking to save; after Play Selected File the block shows the "list changed" notice in the warning color, and Refresh clears it | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.12 | Close OBS while a folder item plays; start it again | the same folder item resumes, not the folder's first item | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.13 | OBS hotkeys for Play/Pause, Restart, Stop, Next and Previous on a folder row; Next then Play/Pause at once | each acts as its button does; the load and the pause both happen; Stop never advances | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.15 | A watched folder on a removable drive: unplug it, plug it back | "folder not found (deleted, drive removed or share offline)" with the last list kept; the row recovers when the drive is back | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.16 | A watched folder on another machine's share; stall the share (pull its network) during a scan, then remove the source | the row shows the error and keeps its list; removing the source returns at once (otherwise record a residual risk); on a share without change notifications the log says `rescan-only` and the 10 s check still finds a new render | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.17 | A OneDrive folder with cloud-only files as a folder row | "N files are only in the cloud; ..." as a warning; no download starts | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.18 | A still followed by a video in a folder row | no still frame lingers into the video | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.20 | The operator's OTR scene: replace the Directory Sorter script with a folder row on the render folder, default options | the same order as the script gave (date modified, ascending); a new render joins in about 3 s; the script is no longer needed | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.21 | A render held open for writing for a whole session (a stuck render process), then an OBS restart | the other renders play and the list resumes where it was; the held file joins once released | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |
| 2.22 | Start OBS while a 300 MB render is being copied into the watched folder (with Defender scanning it) | the admitted renders play within about 3 s; the new one joins when its copy and the scan finish (2.14 checks the plugin's side) | Pending: not run yet; the version was bumped to 0.3.0 without it (operator decision, 2026-10-25) |

## Phase 3a (playlists and URL rows, version 0.4.0)

Setup as Phase 2, with the Phase 3a build (commit f44900c or later). The Phase 2 runtime harness and acceptance
script pass on this build (2026-10-28; the stuck playback of the night before was Studio Mode left on, see the
harness table). Run the harness again after any change, and go on only when it passes. The parsers,
the fetching and the list provider are covered by `ctest` (`test-url`, `test-parse-m3u`, `test-parse-pls`,
`test-fetch`, `test-provider-list`); these items check them in OBS.

`tests/obs/phase3a-acceptance.lua` runs every item that needs no internet, no certificate and no eyes (all but 3.8,
3.16, 3.17 and the real feed of 3.9), in about 3 minutes:

```powershell
.\tests\obs\run-harness.ps1 -ObsRoot C:\Users\jeffr\OBS-Studio-33-Portable -Files $files `
  -Script phase3a-acceptance.lua -TimeoutSeconds 900
```

The runner copies `tests/fixtures/playlists` into a temporary server root with hard links to the three files in
`media/`, and serves it with `tests/manual/serve-fixtures.ps1` twice, on free localhost ports: one copy for lists, one
for media (`/media/1` to `/media/3`, as `video/mp4` from addresses without an extension, with byte ranges). Each
logs each request when it starts and each media body when it ends, with the user agent and the bytes read for the client, so 3.7 can see that the plugin read only the headers. The three files must be on the same NTFS volume as the temp folder (they are hard-linked), and the first must play for more than about 40 s. The
script writes its own lists into the root and edits them there; the runner stops both servers and removes the root.
For the manual items, start the server by hand with `powershell -NoProfile -File tests\manual\serve-fixtures.ps1`
(port 8765).

An error row reads "web address - empty; <the error>": the row is listed and holds nothing. The checks accept that.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| 3.1 | A local .m3u of three files (relative names with either separator, one #EXTINF title) as a row | "1: playlist - 3 items"; listed in list order and the first one plays; the Play item list shows the title before the file name | Passed (acceptance) |
| 3.2 | Edit that .m3u while it plays (add a line) | the new entry joins within the folder check interval; the playing item is not restarted | Passed (acceptance; joined after 6.7 s, playback went on) |
| 3.3 | Delete the .m3u, then put it back | the row keeps its list and shows "playlist file not found" with the last-list time; it recovers when the file is back | Passed (acceptance) |
| 3.4 | A local .pls with File2 before File1, and a VLC-style .m3u (file:/// lines) | entries in File order; the file: entries are listed as the files on disk and play | Passed (acceptance) |
| 3.5 | /fixtures/vlc.m3u from the server as a row | "1: playlist - 1 item; ...; 2 lines could not be used": a list on a server may not name files on this computer, so only its radio stream entry stays | Passed (acceptance) |
| 3.6 | /extensionless-m3u and /extensionless-pls as rows | "web address"; read as M3U and PLS by Content-Type | Passed (acceptance) |
| 3.7 | A direct MP4 URL without an extension, served with Content-Type video/mp4 | plays at once; the plugin makes one request and closes it after the headers, then the child fetches the media itself | Passed (acceptance; playing 3.5 s after the source was made, the plugin's request ended after 64-128 KB were read for it, of a 50 MB file) |
| 3.8 | A live HLS URL (.m3u8) and an internet radio stream URL | each plays as one entry; the HLS row is not fetched again on the interval | Pending (manual, needs the internet) |
| 3.9 | A podcast RSS feed | "web address - ...; a podcast feed (not supported)" | Passed (acceptance, a local feed); a public feed is pending |
| 3.10 | A refused port, a name that does not resolve, /status/429, /html; a served list that answers 429 after a good fetch | each row shows its error ("could not be reached", "server name could not be found", "HTTP 429", "a web page ...") and nothing plays from it; the 429 after a good fetch keeps the last list and playback goes on | Passed (acceptance) |
| 3.11 | /gzip-at-cap and /gzip-over-cap | at the cap the list loads (empty: the body is comments); over it, "the list is over 16 MB" | Passed (acceptance) |
| 3.12 | /redirect/5 and /redirect/6 | five redirects load the list; six show "too many redirects" | Passed (acceptance) |
| 3.13 | /hang as a row; then /hang again, removed after 5 s | "the server did not answer in time" after about 30 s (the receive timeout: the server takes the request and never answers; the 60 s deadline is for a body that keeps trickling, covered by `test-fetch`); removing the source returns at once and OBS stays responsive | Passed (acceptance; timed out after 31-34 s, removal took 0 ms, next tick after 0.1 s) |
| 3.14 | "Time between web list checks" changed to 30 s while a served list plays, then the list edited on disk | the interval change does not restart playback; the change appears within 30 s (plus the fetch) | Passed (acceptance; appeared after 25.6 s) |
| 3.15 | Freeze the list during playback on, with a playlist row whose file is edited during playback | "1 change waiting" until Apply waiting changes, which adds it without a restart | Passed (acceptance) |
| 3.16 | An HTTPS playlist on a real server, and one with an expired or self-signed certificate | the first loads; the second shows "secure connection failed" | Pending (manual) |
| 3.17 | The Browse dialog | a Playlists group lists .m3u, .m3u8 and .pls files | Pending (manual) |
| 3.18 | Studio Mode on: add a second Playlister to the preview scene, with other videos than the first; then a Playlister to a scene that is not shown (R-UP-81, 0.4.1) | each is selected as a box of its own video's size (the canvas size before it ever played), whose handles can be dragged to move and resize it, not a tiny box at the top left; after a transition it plays in that box. The harness checks the sizes; this checks how OBS draws them | Pending (manual) |

| Date | OBS | Build | Result |
|------|-----|-------|--------|
| 2026-10-28 | 33.0.0 portable | Phase 3a step 5 (part 1), ecc1439 | 40 passed (41 checks after the QA pass; see the next row), 0 failed, no memory leaks, three runs in a row; the servers stopped and the root removed after each. Mutation checks: with a media response read as a list, the 3.7 address does not play and the plugin's request reads 16 MB (3 checks fail); with the last good list dropped on an error, 3.3 and the 429 after a good fetch lose the list and playback stops (4 checks fail) |
| 2026-10-28 | 33.0.0 portable | Phase 3a step 5 (part 1), ecc1439, after the QA fixes | 41 passed, 0 failed, no memory leaks, three runs in a row; the plugin's request to the media address ended after 64-128 KB were read for it, the player made 3 requests of its own; timed out after 32.7-34.5 s |

## Linux (version 0.5.0)

Linux builds and runs `ctest` on every push in CI (and the runtime harness passed in OBS 32.2 on Ubuntu 24.04, 2026-11-01; see the harness table): Ubuntu 24.04 (against the OBS Project's PPA) and Arch Linux (in an
`archlinux` container, against Arch's `obs-studio` package). There, `test-provider-folder` drives real folders with
inotify and the read-lease probe, `test-fetch` runs every fetch case against libcurl and a server inside the test,
`test-provider-list` reads local playlists with the POSIX path rules (R-LNX-10), and `test-url` checks both path
rule sets. The checks below need eyes or a real desktop and have not run yet.

Setup: an Arch Linux or Ubuntu 24.04 machine with OBS 33, the plugin built and installed as README.md says, and a
folder of two or three short videos of different lengths.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| L.1 | OBS starts with the plugin installed (Arch: `makepkg -si`; Ubuntu: the `.deb`) | the log has `[obs-playlister] plugin loaded`; Tools > Plugin Manager lists Playlister (record whether it is flagged Legacy, V22) | Pending |
| L.2 | Add a Playlister with the video folder as a row | the folder's videos play in order; the row's status line reads "1: folder - N files" | Pending |
| L.3 | Copy a large video into the folder while the source plays | it joins once the copy has finished; the playing video is not restarted | Pending |
| L.4 | Rename a video in the folder; delete another; rename the playing video twice within half a second (`mv a.mp4 b.mp4; mv b.mp4 c.mp4`) | the renamed one keeps its place; the deleted one leaves; playback goes on; the video renamed twice keeps playing (R-DIR-8) | Pending |
| L.5 | A hidden file (`.name.mp4`) and a hidden folder with subfolders on | both are left out | Pending |
| L.6 | Move the watched folder away, then back | the row keeps its list; its status gives the reason and "using the list read at <time>"; it recovers within the check interval | Pending |
| L.7 | A local .m3u with relative names (one with a colon, such as `Show:Ep1.mp4`) and a `file:///` line | the entries resolve next to the list, the name with a colon too; the `file:` line plays the file it names | Pending |
| L.8 | An http(s) .m3u on a real server, and a direct video URL | the list loads (HTTPS included); the video plays | Pending |
| L.9 | A folder on a network share (NFS or SMB) | the log line of the mode change says it is a network file system; new files show up within the check interval | Pending |
| L.10 | Hardware decoding on and off; the Properties dialog and the Browse dialog | both play; the dialogs look and work as on Windows | Pending |
| L.11 | Open Properties of any Playlister (Linux and Windows) | the version line reads "Playlister 1.9.0" as plain text, without a help icon, and the only thing after it is the Help button (H.1); Esc closes Properties without asking to save (R-LIST-6; the harness checks the line exists and is no setting) | Pending |
| L.12 | A folder row with subfolders on. Note `sysctl fs.inotify.max_queued_events`, then `sudo sysctl fs.inotify.max_queued_events=64`; in one burst create 500 files and a new subfolder in the folder, then add a video to that subfolder. Restore the sysctl afterwards | the log shows the overflow ("more changes than the buffer holds; listing it again"), and the new video joins within about 3 s, not only at the next check (R-LNX-3) | Pending |
| L.13 | A folder row with subfolders on. Note `sysctl fs.inotify.max_user_watches`, then `sudo sysctl fs.inotify.max_user_watches=<just above the tree's folder count>`; create a new subfolder holding a video (made elsewhere and moved in). Restore the sysctl afterwards | the log says "notifications cannot be armed; rescanning instead", and the video still joins within about 3 s (the debounce plus the write-complete wait), not only at the next check (R-DIR-3) | Pending |

## Translations (version 0.5.1)

`ctest` checks every language file against `en-US.ini` (`check-locale-files`: the same keys, the same `%1`..`%9`,
valid UTF-8 without a BOM, no stray quote). In OBS, `locale-check.lua` starts OBS in another language for one run
(user.ini is restored afterwards), adds a Playlister whose row is a missing .m3u and checks that Properties shows that
language's text: the Play Selected File label, the row kind and the provider's "not found" message in the status
block, and the version line. Run it once in a Latin-script and once in a CJK language:

```
.\tests\obs\run-harness.ps1 -ObsRoot <portable OBS> -Files <three videos> -Script locale-check.lua -Language de-DE
.\tests\obs\run-harness.ps1 -ObsRoot <portable OBS> -Files <three videos> -Script locale-check.lua -Language ja-JP
```

| # | Check | Expected | Result |
|---|-------|----------|--------|
| T.1 | `locale-check.lua` with `-Language de-DE` | every check passes | Pass (2026-10-31, OBS 33.0.0 portable, 5 of 5) |
| T.2 | `locale-check.lua` with `-Language ja-JP` | every check passes | Pass (2026-10-31, OBS 33.0.0 portable, 5 of 5) |
| T.3 | By eye, OBS set to a language you read: Properties, the Browse dialog's filter names, a row's status line | the text is in that language, fits its controls and reads naturally | Pending |
| T.4 | `locale-check.lua` with `-Language nl-NL` (Dutch, added 2026-11-01) | every check passes | Pass (2026-11-01, OBS 33.0.1 portable, 5 of 5) |

## Ease of use (version 0.5.1)

The wording of REQUIREMENTS section 11b. `ctest` checks that every new key is in every language file; the runtime
harness checks the failed-row reasons, the all-failed line and the stale-choice line word for word. The rest is by
eye:

| # | Check | Expected | Result |
|---|-------|----------|--------|
| U.1 | Add a new Playlister source; look at Status before adding anything | "Nothing to play yet. Press + at the right of Playlist, then Add Files, Add Directory (a folder) or Add Path/URL (a web address)." (R-UX-1, R-UX-15) | Pending |
| U.2 | Properties of any source, from top to bottom | the Refresh button (no longer Refresh Filename) with the line about Status, Current File and Select File under it; the hover help of Current File and of A restart plays; the warning under Speed in full; the hotkeys line above the version line; the folder group's new labels; every long text wraps inside the window (R-UX-2, R-UX-3, R-UX-5, R-UX-6, R-UX-7) | Pending |
| U.3 | A list with a missing file, then a URL that never answers (for example `http://10.255.255.1/x.mp4`), each with a playable file after it; press Refresh after each fails | the missing file reads "file <name> - could not be played (missing, moved, or not a format OBS can play); skipped"; the URL reads the reason that matches its `[obs-playlister]` log line: "skipped, as it ended before playing" gives "could not be played (...)", "skipped, as it did not start playing within its startup window" gives "took too long to start (slow drive or address); skipped" (R-UX-4, R-UX-15) | Pending |
| U.4 | OBS in German and in Japanese (T.1, T.2), U.1 and U.2 again | the new texts are in that language and fit their controls | Pending |

## Second pass (2026-11-20)

REQUIREMENTS section 11c. The labels of Properties changed, so the older tables on this page use names that are
gone: "Visibility behavior" is **When not in Program**, "A restart plays" is **Restart goes to**, "Current File" is
**Now playing**, "Select File" and "Play Selected File" are **Play item** and **Play now**, "Hold changes until the
next Play" is **Freeze the list during playback**, "Apply waiting changes now" is **Apply waiting changes**, "Sort
by" and "Descending" are **Order**, "Files to play" is **Play**, "File types to play" is **File types**, and
everything but the Playlist, Status, Loop, Shuffle, Now playing, Next and Play item is behind **Show advanced
options**. A playlist or web address row counts "items". The status texts quoted in the older tables were brought
up to the current wording on 2026-11-20; a result marked "Passed" there was passed with the wording of its day.

`ctest` covers: the Content-Type parser and the character sets (`test-url`, `test-parse-m3u`, `test-fold-key`,
`test-provider-list`, the last also on Linux now), credentials with and without redirects, the refused redirect
and the environment's proxy against the test's own server (`test-fetch`),
a row of unknown kind (`test-provider-folder`), the empty File types field (`test-filter`, `test-row-kind`) and
Italian (`check-locale-files`). The three Lua scripts in `tests/obs/` were changed to the new texts and the new
window but have not been run since: the first run will show whether a text or a wait is off. Nothing in this
section was run inside OBS.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| S.1 | Add a new Playlister source in a scene that is in Program; look at the window | Top to bottom: "Changes here go live at once.", Playlist, Status ("Nothing to play yet. Press + at the right of Playlist, ..."), Refresh, "Press Refresh to update Status, Now playing, Next and the Play item list.", Loop playlist, Shuffle, Now playing, Next, Play item, Play now, Show advanced options, the hotkeys line, "Playlister 1.9.0", the Help button. Nothing else (the warning row under Help appears only after a failed open, H.3) | Pending |
| S.2 | Press + at the right of Playlist, Add Files, pick two videos | Status changes at once, without Refresh, to two lines "1: new; press Refresh for its status" and "2: new; ..."; the first video plays; after Refresh: "1: file", "2: file", Now playing "1: <path>", Next "2: <path>" | Pending |
| S.3 | Tick Show advanced options; untick it | The advanced options appear under the box and go away again; with Freeze the list during playback off there is no Apply waiting changes button, with it on there is | Pending |
| S.4 | Studio Mode on. Add a Playlister to the Preview scene, add a file, press OK. Open Properties again | Nothing plays in Preview. Status ends with "Waiting: plays when its scene is in Program." Fade the scene to Program: it plays, and after Refresh the line is gone | Pending |
| S.5 | Order: choose each of the six entries with a folder row of files with different dates | The Play item list (after Refresh) is in that order. Close and open OBS: the choice is kept. In the scene collection JSON `sort_key` and `sort_descending` hold it | Pending |
| S.6 | Empty the File types field with a folder row | The folder keeps playing its video, audio and image files | Pending |
| S.7 | A folder that holds only `.txt` files; an empty folder; a folder with files only in a subfolder, Include subfolders off | "no files of the types to play (see File types)"; "no files here yet; files in subfolders need Include subfolders" for the other two | Pending |
| S.8 | A file row whose file was deleted, with a playable file after it; Refresh | "1: file <name> - could not be played (missing, moved, or not a format OBS can play); skipped" | Pending |
| S.9 | A folder row; rename the folder on disk; Refresh | "folder not found (deleted, drive removed or share offline); checking again every 10 s; using the list read at <time>". Rename it back: the row recovers within the interval | Pending |
| S.10 | Add a folder row and a file with an unusual extension (for example `.mts`) while another item plays | The picture does not stutter; both rows read "reading" for an instant at most and then "folder - N files" and "file" | Pending |
| S.11 | Stop the source. In Properties add a row by Add Path/URL with a local path to a video whose extension is not in File types, as the only row | Nothing starts by itself; Play starts it | Pending |
| S.12 | With obs-websocket on (Tools > WebSocket Server Settings) and a client such as obs-websocket-js: `CallVendorRequest` with vendorName `obs-playlister`, requestType `get_now_next`, no data | `sources` lists every Playlister with `playing`, `next`, `state`, `status`, `row`, `item`, `items`. Press Next in OBS: one `VendorEvent` `now_next_changed` arrives with the new names. The OBS log has "obs-websocket vendor obs-playlister: request get_now_next, event now_next_changed" at start | Pending |
| S.13 | Shuffle on, five files, press Refresh, then Next, and the same again a few times. Then play another file with **Play item**, **Play now**, and press Refresh | Next names a file, and that file plays when Next is pressed. After the jump, Next names the same file as before it. The event has that name in `next` and `next_decided` true | Pending |
| S.14 | Bind the Next hotkey; switch to a scene without the source (not in Preview either); press it | Nothing moves; the OBS log has "hotkey Next ignored: '<name>' is not shown (...)" | Pending |
| S.15 | A web address row for a list served as `text/plain; charset=windows-1251` with Cyrillic file names | The names are right in the Play item list | Pending |
| S.16 | A web address row with a user name and password in it, against a server that asks for Basic authentication (answers 401 without them), on Windows and on a Mac: directly; with the http address redirecting to https on the same host; with a redirect to another host | Directly the list loads on both. After the redirects the row reads "the server answered HTTP 401" on both: the user name and password are not sent to another scheme, port or host | Pending |
| S.16b | `http_proxy` set to a working proxy before OBS starts, on Windows and on a Mac or Linux, with a web address row for an http list | The proxy's log shows the list being fetched through it; with the list's host in `no_proxy` it is fetched directly | Pending |
| S.16c | A folder row for a path on a USB drive that is not plugged in, typed with Add Path/URL; then plug the drive in and change any setting of the source (for example tick and untick Shuffle) | First "file ... could not be played"; after the change the row becomes "folder - N files" and plays | Pending |
| S.17 | Mac or Linux with libcurl 7.87 or later: point DNS at an address that does not answer, add a web address row, quit OBS within two seconds | OBS quits at once | Pending |
| S.18 | OBS in Italian (Settings > General > Language, restart) | Every text of the window, the status lines and the hotkey names are Italian; nothing is cut off | Pending |
| S.19 | OBS in German and in Russian: the whole window, advanced options shown | No label is cut off at 1080p with 150 % scaling | Pending |
| S.20 | Run `tests/obs/run-harness.ps1` on Windows | Every check passes; `HARNESS DONE checks=` names the same number run and expected | Pending |

## Third pass (2026-11-20)

REQUIREMENTS R-UX-19 to R-UX-23. `ctest` covers the label of the Play item list and the names in status lines
(`test-url`, `test_location`), that the user name and password of an address are left out and a valid address is otherwise shown as it is
(`test_redacted`, `test_redacted_long` with a text of 100 000 bytes), the addresses inside a title
(`test_text_redacted`, `test_text_redacted_long`) and the three new texts in all thirteen languages (`check-locale-files`). The Lua
scripts got four new checks (the total line, that it leaves out rows that could not be played, a label of the
Play item list, the answer to Apply waiting changes), one check with a new condition (no total beside a folder
that went away) and one changed text; like the rest of the second pass they have not been run. Nothing here was run inside OBS.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| P.1 | A folder row of several videos and a file row. In Properties, at the top, open the **Play item** list | Each entry reads place, name, folder: "1-2: clip-02.mp4 (D:/shows/loops)", "2: intro.mp4 (D:/shows)". In a narrow window the name is still readable | Pending |
| P.2 | A playlist row whose `.m3u` has `#EXTINF` titles; a web address row for a stream with no path (for example `https://example.com`) | The playlist's entries read "1-1: <title> - <file name> (<folder or address>)"; the stream reads "2: example.com" | Pending |
| P.3 | Two or more rows, all read; press **Refresh** under Status | After the row lines, one line "N items to play", N being the sum of what the rows play. With a single row, or fewer than 2 items in all, there is no such line | Pending |
| P.3b | A folder row and a file row, both read. Rename the folder on disk, wait for "folder not found", Refresh. Then set **Play** to "Only the newest file" with a folder of five files and a file row, Refresh | While the folder row reads "... folder not found ...; using the list read at ..." there is no "items to play" line. In the newest mode the rows read "1: folder - 1 of 5 files", "2: file" and the line reads "2 items to play" | Pending |
| P.4 | A folder row with two files that cannot play (for example text files renamed to `.mp4`) and one that can; let it play through once; Refresh | The row reads "... 3 files; 2 files could not be played (<name>, <name>)" in the warning colour | Pending |
| P.5 | Tick **Show advanced options**, then **Freeze the list during playback**. Hover over the checkbox | The tooltip is one sentence. The button **Apply waiting changes** appears under it; untick the box and it is gone (never greyed out) | Pending |
| P.6 | With the list frozen and a folder row playing, copy a file into the folder and delete another; wait 5 s; Refresh | The row reads "... 2 changes waiting" | Pending |
| P.7 | Press **Apply waiting changes** | Status keeps its lines and gets a last one: "The waiting changes are being applied. Press Refresh to see the list." Playback does not stop. Press Refresh: the new file is in the Play item list, the deleted one is not, and nothing is waiting | Pending |
| P.8 | Press **Apply waiting changes** again, with nothing waiting | The last line of Status reads "No changes were waiting. Press Refresh to check again." | Pending |
| P.9 | OBS in German and in Japanese: P.3, P.7 and P.8 | The three lines are in that language | Pending |
| P.10 | A web address row typed as `https://user:secret@<a server you have>/<a video>`, and a web list row typed the same way; let each play; Refresh; look at Status, **Now playing**, **Next**, the Play item list and the OBS log (Help > Log Files > View Current Log); then save and open the scene collection file | None of them shows "user" or "secret": the address reads `https://<server>/<video>`. In the scene collection file, `current_file_name` and `next_file_name` hold the address without them (the Playlist row, `select_file` and `current_item_key` keep what was typed, so a search of the file for "secret" finds it there) | Pending |
| P.10b | A file row typed as `http://<server>:8080/media/clip@2x.mp4` (a port, and an "@" in the name) | Now playing reads "1: http://<server>:8080/media/clip@2x.mp4", the address whole. The Play item list reads "1: clip@2x.mp4 (http://<server>:8080/media)", the name first and then where it is | Pending |
| P.11 | An `.m3u` with the entry `file:///<full path to a video>` | The Play item list shows the file name first and the `file:///...` folder after it; it plays | Pending |

## macOS (0.5.2)

macOS builds as one universal binary (arm64 and x86_64) and runs `ctest` on every push in CI (`macos-26`, Xcode 26;
REQUIREMENTS section 2b). There, `test-provider-folder` drives real folders through the FSEvents watch (renames
paired by inode, a rename chain, subfolders, a missing folder) and the shared-lock probe, `test-fold-key` checks the
macOS key folding (upper case, NFC, backslash kept), `test-fetch` runs every fetch case against the system libcurl,
and `test-provider-list` reads local playlists with the POSIX path rules. CI has no display and no OBS for the
runtime harness, so these checks are for the owner on a real Mac (R-MAC-6). A first check of an earlier CI build (0.5.1) was made
on 2026-11-16 in OBS 33.0.1 on an Apple Silicon Mac (M6, macOS 27.3): the plugin loads, a Playlister source is created, and OBS quits
with 0 memory leaks. The items below are still to be run one by one.

Setup: a Mac with macOS 13 or later and OBS 33. Note whether it is Apple Silicon or Intel (ideally run M.1 to M.4 on
both). Download the `.pkg` and the `.tar.xz` from the PR's macOS CI artifact or a release. A folder of two or three
short videos of different lengths. OBS logs are in `~/Library/Application Support/obs-studio/logs/`. The heading
names the version the Mac build came in; the items run on the current build (1.9.0 now).

| # | Check | Expected | Result |
|---|-------|----------|--------|
| M.1 | Double-click the `.pkg` | macOS refuses it as from an unidentified developer; Control-click > Open (or System Settings > Privacy & Security > Open Anyway) lets it install; `~/Library/Application Support/obs-studio/plugins/obs-playlister.plugin` exists (R-MAC-1) | Pending |
| M.2 | Start OBS | the log has `[obs-playlister] plugin loaded`; Tools > Plugin Manager lists Playlister (record whether it is flagged Legacy); no "damaged" or "cannot be opened" dialog for the plugin. If OBS refuses to load it, run `xattr -dr com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/obs-playlister.plugin` and record that it was needed | Pending |
| M.3 | Remove the plugin, unpack the `.tar.xz` and move `obs-playlister.plugin` into the plugins folder by hand; start OBS | loads as in M.2 | Pending |
| M.4 | Add a Playlister with the video folder (in your home folder, not Desktop or Documents) as a row; Play, Next, Previous, hotkeys; hardware decoding on and off | the folder's videos play in order; the row's status line reads "1: folder - N files"; both decoding settings play | Pending |
| M.5 | Copy a large video into the folder with Finder while the source plays | it joins once the copy has finished (the log says the probe cannot tell, so it waits for the size and time to settle); the playing video is not restarted (R-MAC-3) | Pending |
| M.6 | In Finder, rename a video in the folder; delete another (move to Trash); in Terminal rename the playing video twice within half a second (`mv a.mp4 b.mp4; mv b.mp4 c.mp4`) | the renamed one keeps its place; the deleted one leaves; the video renamed twice keeps playing (R-DIR-8, R-MAC-2) | Pending |
| M.7 | Rename a video changing only its case (`clip.mp4` to `Clip.mp4`) while it plays | it keeps playing and keeps its place (R-MAC-4) | Pending |
| M.8 | A file named `.hidden.mp4`, a file hidden with `chflags hidden name.mp4`, and a hidden folder with subfolders on | all three are left out (R-MAC-2) | Pending |
| M.9 | A folder row with subfolders on: make a new subfolder with a video in it (made elsewhere and moved in); then rename the subfolder | the video joins within about 3 s; after the rename it is still listed (R-MAC-2) | Pending |
| M.10 | Move the watched folder to the Trash, then put it back | the row keeps its list; its status gives the reason and "using the list read at <time>"; it recovers within the check interval | Pending |
| M.11 | A folder row on Desktop or in Documents, the first time | macOS asks whether OBS may access the folder. Answer Don't Allow: the row says access denied and the log line names System Settings > Privacy & Security; allow it there, restart OBS: the folder plays (R-MAC-5) | Pending |
| M.12 | A folder on an SMB share mounted in Finder (`/Volumes/<share>`), with files added from another computer | the log line of the mode change says it is a network volume; new files show up within the check interval; copying a large file onto the share from another computer: it joins only once the copy has finished | Pending |
| M.13 | While a folder row on the SMB share plays, disconnect the share (pull the network or stop the server), then close the source or quit OBS | OBS does not crash; if a call hangs, the log says "still waiting for the worker to finish a call" after 5 s and OBS goes on once macOS gives up on the share (R-MAC-3, residual risk below) | Pending |
| M.14 | An iCloud Drive folder with a file set to "Remove Download" (cloud only) | the file is listed but not opened or downloaded by Playlister; it plays only when OBS opens it (R-DIR-5, R-MAC-2) | Pending |
| M.15 | A local .m3u with relative names and a `file:///` line; an http(s) .m3u on a real server; a direct video URL; an HLS stream | the entries resolve next to the list; the list loads over HTTPS; the URL and the stream play | Pending |
| M.16 | Properties and the Browse dialog; OBS in German and Japanese (as T.1, T.2) | the dialogs look and work as on Windows; the version line reads "Playlister <version>"; the text is translated and fits | Pending |
| M.17 | Run the `.pkg` once more and read the installer itself: the name in its title, and the last page after it has installed. Then set the Mac's language to German or Japanese (System Settings > General > Language & Region) and run it again | The installer is titled "Playlister" and the version (1.9.0 now), not "obs-playlister". The last page reads "Playlister is installed" and three steps in place of macOS's standard success text: if OBS is open, quit it and open it again; in Sources, press + and choose Playlister; press + next to Playlist and choose your files or a folder (it plays when its scene is in Program). In German or Japanese the page is in that language, and its words for Sources, Playlist and Program are the ones OBS and Playlister show in that language (1.5.0) | Pending |

## Help button (1.7.0)

Properties end with a Help button that opens Playlister's page of Fadester Help in OBS's language in one click (no
"Open this link?" question), and a warning row under it that appears only when no browser opened. `ctest` covers the
address for every language (`test-help`), the opener's child on macOS and Linux (a later failure is reported, every
child is reaped, an opener still running at unload is not OBS's child), and the rows on a headless libobs with a
stand-in opener (`test-help-button`, Linux under Xvfb in CI): no test opens a browser or draws the window. These
items do, on Windows, macOS and Linux. To make the opener fail on macOS or Linux, start OBS from a terminal with a
stand-in opener first on its PATH: `mkdir -p /tmp/pl-fake && printf '#!/bin/sh\nsleep 1\nexit 3\n' >
/tmp/pl-fake/xdg-open` (macOS: `/tmp/pl-fake/open`), `chmod +x` it, then `PATH=/tmp/pl-fake:$PATH obs` (macOS:
`PATH=/tmp/pl-fake:$PATH /Applications/OBS.app/Contents/MacOS/OBS`). Quit that OBS before the other items.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| H.1 | Open Properties of any Playlister; scroll to the bottom; hover over Help | the version line "Playlister 1.9.0", then a Help button, last; nothing under it; the tooltip reads "Open Fadester Help about Playlister in your web browser" | Pending |
| H.2 | Press Help, with OBS in English, then with OBS in German (as T.1) | the default browser opens Playlister's page of Fadester Help at once, without a question: `.../help/en/playlister.html`, then `.../help/de/playlister.html`; the log has `[obs-playlister] Help: opening <that address>`; nothing appears under the button | Pending |
| H.3 | macOS and Linux: OBS started with the stand-in opener (above); press Help and wait | after about a second the window is drawn again with a warning row under Help: "No web browser opened. The help is at <address>"; the log has `Help: no web browser opened; the help is at <address>`. Close Properties and open them again: the row is still there for 10 seconds after the failure, then gone. Windows: only on a machine with no browser for https (Settings > Apps > Default apps); the row appears at once | Pending |
| H.4 | With the warning row of H.3 shown, right-click the address in it and choose Copy Link Location; paste it into a text editor | exactly the address of H.2, with nothing around it (the menu is Qt's and may be in English) | Pending |
| H.5 | OBS in Japanese and in Italian; open Properties; repeat H.3 in one of them | the button reads "ヘルプ" and "Aiuto", as OBS's own Help menu in that language; the warning row is in that language and still ends with the address as a link | Pending |
| H.6 | macOS and Linux: press Help three times, then (Linux) `ps -o pid,stat,cmd --ppid $(pidof obs)` or (macOS) `ps -axo ppid,pid,stat,command \| awk -v p=$(pgrep -x OBS) '$1==p'` a few seconds later; quit OBS with the browser still open | no process is listed in state `Z` (a zombie), and no `sh`, `open` or `xdg-open` stays listed as OBS's child; the browser stays open after OBS quits; the log's last lines report no memory leaks | Pending |

## Fourth pass (after 1.7.0)

REQUIREMENTS R-UP-86 onward. Every item needs a live OBS and none has been run by hand.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| F.1 | Two scenes, both with the same Playlister (add it to the second with Add > Add Existing), a clip with sound playing. In the Audio Mixer mute the Playlister. Set the scene transition to Fade, 3000 ms, and switch between the two scenes; watch the mixer's output meters and a recording made meanwhile | Silence during the fade, as before and after it. Unmuted, with the source on track 1 only (Advanced Audio Properties): the recording has its sound on track 1 and none on track 2, also during the fade | Pending |
| F.2 | A Playlister in Program playing a clip with sound. Pause it (source toolbar under the preview). In Properties change **Speed** to 150, then untick **Use hardware decoding when available**. Press Play. Then Stop, change Speed back to 100, and press Play | While paused nothing starts and the toolbar still shows Play; Play starts the clip from its beginning at the new speed. While stopped nothing starts; Play starts the clip. While a clip plays, a Speed change still starts it again at once | Pending |
| F.2b | A Playlister with one web address (a video or a radio stream) and **Loop playlist** off, in Program. Press Stop in the source toolbar under the preview, and wait 20 seconds. Press Play, pause it, set **When not in Program** to "Keep playing", switch to another scene and back, and press Play | After Stop it stays silent. Paused, it stays silent, also after coming back. Play starts it each time | Pending |
| F.3 | Two clips, **Loop playlist** off, **When not in Program** on "Stop; play the next item when it returns". Let both play to the end, switch to another scene and back. Then, while clip 2 plays, switch to another scene and back. Then the same while clip 1 plays | After the end: clip 1 plays on return. Left during clip 2: clip 1 plays on return. Left during clip 1: clip 2 plays on return. Nothing is heard while the source is away | Pending |
| F.4 | A folder row with three files, then a file row. Play the file row (**Play item**, **Play now**), then press Previous three times | The folder's last file, its second, its first | Pending |
| F.5 | A file row on a mapped network drive whose disk has gone to sleep (a NAS), started with **Play item**, **Play now** | It plays once the disk is up, within 15 s; Status does not say "took too long to start" | Pending |
| F.6 | An HDR video (HDR10 or HLG) in a Playlister and in a Media Source, side by side, both scaled down in the scene. First on an SDR canvas, then with **Settings**, **Advanced**, **Color Space** on Rec. 2100 (PQ) and **Color Format** on P010 | Both look the same, on either canvas. A cut from the HDR item to an SDR one shows no flash | Pending |
| F.7 | A list with Loop on and two file rows on a network share. Take the share away (switch the NAS off or pull its cable) until Status says that both took too long to start or could not be played, then bring it back and wait 5 minutes without touching OBS | The list plays again by itself | Pending |
| F.8 | A video, an mp3 and a second video in one list, with a colour source under the Playlister. Press Next through all three | The first picture goes as the mp3 starts; the second video comes in normally. Between two videos there is still no gap | Pending |
| F.9 | A folder row on this computer with three pictures, one of them broken (a text file renamed to `.jpg`), and **Loop playlist** on. Let it run for 6 minutes | The broken picture is skipped once, after 5 s, with the log line `[obs-playlister] skipped, as it did not start playing within its startup window:` and its path; it is not tried again, and that line does not come back. The other two keep taking turns | Pending |

## Playlist dock (1.9.0)

The Playlister panel in OBS's Docks menu (REQUIREMENTS section 11d). `ctest` draws the panel off screen
(`test-dock-view`) and checks the model it shows (`test-dock-model`); the runtime harness checks the two procs. No
test opens the panel in a live OBS: these items do, on Windows, macOS and Linux.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| D.1 | Start OBS with this build; open the **Docks** menu | an entry **Playlister**; clicking it shows a floating panel with a purple frame and a gold title | Pending |
| D.2 | With no Playlister in the scene collection, open the panel | "Add a Playlister under Sources first."; add one: the picker shows it within a second | Pending |
| D.3 | Add two Playlisters, choose the second in the picker; close and start OBS again | the panel shows the second again; switch to another scene collection and back: each keeps its own choice | Pending |
| D.4 | Dock the panel into OBS's window, then make it float again; restart OBS | it stays where it was put, docked or floating | Pending |
| D.5 | Play a list; watch the panel | state, time, gold bar, Now playing and Next match OBS's own media controls and Properties | Pending |
| D.6 | Press each pill: Previous, Play/Pause, Next, Restart, Stop | each does what OBS's own media controls do (Play/Pause also pauses a clip that is still opening), and the panel follows within half a second | Pending |
| D.7 | Press Loop and Shuffle in the panel; open Properties | the checkboxes there changed the same way; with Shuffle on, Next in the panel says what Properties' Next says | Pending |
| D.8 | Press Properties, then Help | Properties of the chosen source opens; Help opens Playlister's help page in OBS's language | Pending |
| D.9 | Set OBS to Turkish, then German, then Japanese; open the panel | Turkish keeps its normal case; German is in capitals; no button text is cut in either | Pending |
| D.10 | A list of a folder with 20 files; double-click the 5th | it plays; the purple bar moves to it; a single click alone plays nothing | Pending |
| D.11 | Type part of a name in the find box; turn Follow off and scroll away; turn it on | the list narrows; turning Follow on brings the playing line back into view at once | Pending |
| D.12 | Make one file fail (rename it while it is listed) and add a new file to a folder with Freeze the list during playback on | the failed line is red; Apply changes appears; pressing it adds the file and says so | Pending |
| D.13 | A folder of 20000 files | the panel opens it in under 2 seconds and OBS's video does not stutter when an item changes | Pending |
| D.14 | Copy a large video into a listed folder and, while it is still being copied (its line is dim, "waiting"), double-click its line | it does not play; the panel says "That item cannot be played right now." for 10 seconds; once the copy ends, a double-click plays it | Pending |

## Update check (unreleased)

`ctest` checks the version compare, the reply, the file, the check against a stand-in fetcher and the panel's line off
screen; no test asks GitHub. These items do, on Windows, macOS and Linux.

| # | Check | Expected | Result |
|---|-------|----------|--------|
| U.1 | A profile without `plugin_config/obs-playlister/update-check.json`; start OBS with this build | the log has `[obs-playlister] update check: asking GitHub for the newest version`, then `update check: the newest version is` and a version; the file exists with `enabled`, `last_check` and `latest_seen` | Pending |
| U.2 | Restart OBS within a day | no `update check: asking` line | Pending |
| U.3 | With OBS closed and `last_check` less than a day old, set `latest_seen` to `99.0.0` in the file; start OBS; open a Playlister's Properties and the panel | "Playlister 99.0.0 is out. Download" just above the version line, and under the panel's buttons; **Download** in each opens `https://github.com/jbrick2070/obs-playlister/releases/latest` | Pending |
| U.4 | Uncheck **Tools → Playlister: check for updates once a day** | the panel's line goes within a second; Properties opened again has none; after a restart there is no `update check: asking` line and the file says `"enabled": false` | Pending |
| U.5 | No network, `enabled` set to true and `last_check` set to 0 | one `update check: no answer; trying again in an hour` line, nothing on screen, OBS starts as usual, and the file's `last_check` is 82800 s (23 hours) before the time of the line | Pending |
| U.6 | With `enabled` true and `last_check` set to 0, quit OBS right after its window appears, with the check asking | OBS closes without a delay; the log has no crash and "Number of memory leaks: 0" | Pending |
| U.7 | OBS in German, then Japanese | the Tools item and the line are translated; in a narrow docked panel the line wraps and nothing is cut | Pending |

## Known residual risks

- Startup is judged by media time or audio only (R-BEH-5, step 6 spike). A live stream that delivers video but whose
  media time stays 0 and that has no audio would be skipped after its 15 s window; not observed, as no such stream
  was at hand.
- The plugin DLL and installer are unsigned (R-PLAT-10, D-10).
- Upstream defects R-UP-60 to R-UP-67, R-UP-69 to R-UP-72 and R-UP-76 to R-UP-78 were present in 0.2.0; 0.3.0
  fixes them (Phase 2 steps 1 to 6).
- The version was bumped to 0.3.0 (operator decision, 2026-10-25) before the manual checks above were run: Phase 1 items 1.2 to
  1.20 and the installer part of 1.21, and Phase 2 items 2.1, 2.12, 2.13, 2.15 to 2.18 and 2.20 to 2.22. Until they
  are, what only they cover is unverified, among it: Windows security and the Plugin Manager entry, the Properties
  dialog as drawn, hotkeys, hardware decoding, a real OBS restart, a render held open across one, removable
  drives, another machine's share and its stalls, OneDrive cloud-only files, still-to-video transitions, OBS started
  during a large copy, the installer, and the operator's OTR scene without the Directory Sorter script.
- The version was bumped to 0.4.0 (operator decision, 2026-10-28) after the Phase 3a acceptance script passed, with
  Phase 3a items 3.8, 3.16, 3.17 and 3.9's public feed not yet run. Until they are, live HLS and radio streams, real
  feeds, HTTPS and certificate errors, and the Browse dialog's Playlists group are unverified in OBS.
- The version was bumped to 0.5.0 (operator decision, 2026-11-01) after the Linux runtime harness passed in OBS 32.2
  on Ubuntu 24.04, with the Linux manual items L.1 to L.11 and all earlier manual items still pending.
- The version was set to 1.5.0 (owner's decision, 2026-11-20: every product of the Fadester suite moves to 1.5 at
  once, for one round of hand tests on Windows and Mac) before those hand tests were run: the Second pass items S.1
  to S.20, the Third pass items P.1 to P.11, the macOS items M.1 to M.17 and all earlier manual items are still
  pending. Until they are run, what only they cover is unverified, among it: the new Properties window as drawn, the
  new and changed texts in thirteen languages, an address with a user name and password against a real server, and
  the Mac installer's title and last page.
- The version was set to 1.5.1 (2026-11-27, the fixes from the full review of that day) with the same hand tests
  still pending. The Windows-only automated tests ran on Windows for it ("Windows-only tests" above); playing a file
  from a `\\?\` path in OBS and anything else in a live OBS are still to be tested by hand.
- The version was set to 1.7.0 (every product of the Fadester suite moves to 1.7.0 at once; 1.6.0 was never published) with the
  same hand tests still pending; Playlister itself changed in its Arch package file and gained the Help button since
  1.5.1. The Help items H.1 to H.6 have not been run in OBS.
- The version was set to 1.8.0 (2026-12-17, in step with Midi Fadester 1.8.0) for the fixes of the Fourth pass, with
  the same hand tests still pending: F.1 to F.9 have not been run in OBS.
- Linux (R-LNX-7): a worker stuck in a call on a hung network share cannot be interrupted, so closing a source then
  waits for it; the plugin logs that it is waiting after 5 s.
- macOS (R-MAC-3): as on Linux, a worker stuck in a call on an unreachable network volume cannot be interrupted, so
  closing a source then waits until macOS gives up on the volume; the plugin logs that it is waiting after 5 s.
- macOS (R-MAC-3): there is no way to ask whether another program has a file open for writing, so a file still being
  written is held back by the stability rule (size and time unchanged across two samples 2 s apart) and by a shared
  lock that a writer holding an exclusive lock refuses; a writer that pauses for more than 2 s mid-copy could let a
  partial file in.
- macOS: built and `ctest`-tested in CI, and given a first check in OBS 33.0.1 on an Apple Silicon Mac (2026-11-16,
  an earlier CI build (0.5.1): loads, a source is created, 0 memory leaks on quit); the `.pkg` and plugin are unsigned and
  not notarized, and the manual items M.1 to M.17 above have not been run one by one.
- Linux: the runtime harness passed in OBS 32.2 on Ubuntu 24.04 (software rendering, 2026-11-01); the manual items L.1 to L.11
  above (dialogs, real desktops, network shares, Arch) have not run.
- The Playlist panel uses OBS's own Qt; an OBS built on another major version of Qt needs a new Playlister build. On
  Linux it ran only in CI, with the OBS the Ubuntu harness installs.
- The panel copies the whole list under the source's lock when the list changes; for lists of tens of thousands of
  items that copy is not measured (D.13).
- Update check: a stop during a name lookup waits for the system's resolver where libcurl is older than 7.87 (macOS 13;
  R-LNX-11), so OBS's exit can wait longer than 1 s then. No test has asked the real GitHub (U.1 to U.7 are pending).
