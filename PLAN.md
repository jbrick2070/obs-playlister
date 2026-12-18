# obs-playlister -- Plan

Status: 2026-11-01. Approved by the operator on 2026-10-24 (decisions: REQUIREMENTS section 14).
Phase 1 (0.2.0), Phase 2 (0.3.0; 0.3.1 renames the plugin Playlister), Phase 3a (0.4.0) and the Linux port (0.5.0, with the 0.4.1 size fix) are implemented; the manual checks of all of them (TESTING.md) are pending, apart from the Phase 3a items the acceptance script runs; Phases 3b, 3c and 4 are not started.
Update 2026-11-16: 0.5.1 shipped on 2026-11-15 (CHANGELOG.md): eleven translations, no black frames between clips, clearer Properties labels and help text, and shuffle, playlist-reload, hotkey and log-privacy fixes. The manual checks above are still pending; Phases 3b, 3c and 4 are still not started.
Update 2026-11-20 (version 1.5.0: the Fadester suite moved to 1.5 that day, every product at once, for one round of hand tests on Windows and Mac; not published): the code review of that day is worked off in two passes, and the review of the Properties window with it: the window in the order people need it with the rest behind Show advanced options, Now playing and Next (also for controllers, as the obs-websocket vendor `obs-playlister`), clearer status lines, one Order list, and Italian as the thirteenth language. What was built is in REQUIREMENTS section 11c and CHANGELOG.md; the hand tests are TESTING.md, "Second pass". None of it has run inside OBS yet.
Update 2026-12-18 (1.9.0): the Playlist dock, REQUIREMENTS section 11d; the work is in Sprints 1 to 5 of the dock plan; none of it has run in a live OBS yet.
Revision: four-round panel review folded in (kibitz-runs/2026-10-24-obs-playlister-plan/).
Companion to REQUIREMENTS.md; requirement IDs (R-...) and decisions (D-...)
refer to that file. "src N" means src/media-playlist-source.c line N at f8d90bd.

---

## 1. Toolchain findings on this machine (checked 2026-10-24)

| Component | Found | Needed | Action |
|-----------|-------|--------|--------|
| Visual Studio | Build Tools 2022, 17.14.37502 (no IDE), `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`. Components: VC.Tools.x86.x64, MSVC 14.44.35207 (`cl.exe` 14.44.35228), Windows11SDK.26100, VC.CMake.Project | A VS 2022 or newer C/C++ toolchain | None. The `Visual Studio 17 2022` generator works with Build Tools. OBS 33 itself is built with VS 2026 (release notes); see risk R1. |
| Windows SDK | 10.0.26100.0 only | OBS 33 CMake requires >= 10.0.20348; OBS 33 CI uses 26100 | Change `CMakePresets.json` from `x64,version=10.0.22621` to `x64,version=10.0.26100.0`; 22621 is not installed, so the current preset cannot configure. |
| CMake | 4.4.0, `C:\Program Files\CMake\bin` | 3.28..3.30 per `cmake_minimum_required` | None. |
| Ninja | not on PATH | not needed (VS generator) | None. |
| git | 2.56.0.windows.3; user Jeffrey A. Brick; `core.autocrlf=true` | any | None. Working tree is CRLF, index is LF (87 of 90 files show CRLF locally; that is autocrlf, not the repo). |
| gh | 2.89.0, logged in as `jbrick2070` (keyring, https) | authenticated | None. |
| OBS Studio | 32.2.2 installed at `C:\Program Files\obs-studio` (binary dated 2026-09-05). OBS 33.0.0 released 2026-10-23. | 33.x | D-1: upgrade before the Phase 1 smoke test. The build does not need OBS installed; the Legacy-flag check does. |
| Existing plugins | ProgramData (legacy `bin\64bit` layout): `media-playlist-source` 0.1.3, `StreamDeckPlugin`, `win-spout`. Program Files legacy dir: 33 DLLs (advanced-scene-switcher and others; these stop loading in OBS 34). | -- | Leave alone (R-PLAT-8). Good live examples of what "Legacy" looks like in the Plugin Manager. |
| PowerShell 7 (`pwsh`) | not installed | only `.github/scripts/*.ps1` need it, and they also refuse to run outside CI | None for local builds; we call `cmake` directly. |
| Inno Setup 6 (`iscc`) | not installed | `.exe` installer | D-2. `winget install JRSoftware.InnoSetup` if wanted. |
| clang-format | not on PATH | CI format check pins exactly 17.0.3 (`build-aux/.run-format.zsh` 36-54 rejects older and newer, brew `clang-format@17`) | Install exactly 17.0.3 if a Windows build of it can be had (`winget install LLVM.LLVM --version 17.0.3`); a current LLVM formats differently and turns CI red. If not, CI's format check is authoritative (R-STD-3). |
| gersemi | not installed (Python tool) | CI CMake format check | Do not install; keep CMake edits gersemi-clean by hand (2-space indent, 120 cols). |
| Python | 3.10 on PATH | not used by the plugin or its build | Nothing. Used only by the kibitz review tooling, outside the plugin. |
| Network | GitHub API reachable | dependency downloads at first configure | None. |
| Windows security | Defender real-time on; Controlled Folder Access off; Smart App Control off; user-mode WDAC off; no ASR rules visible without admin; unsigned `media-playlist-source.dll` loads in OBS today; no Defender/Code Integrity block events for OBS in 30 days; deny-write probe on an OTR mp4 OK | an unsigned plugin DLL must load; the plugin must read the OTR folder | None now (R-PLAT-10). Re-checked in the Phase 1 smoke test. |

## 2. OBS 33 facts that drive the build (verified against sources)

1. Plugin loading was overhauled in 33.0 (PR obsproject/obs-studio#13594). New Windows layout, from `frontend/plugin-manager/PluginModuleLoader_Windows.cpp` at tag 33.0.0:
   - System: `C:\ProgramData\obs-studio\plugins\<Plugin>\<Plugin>.dll`, data `...\<Plugin>\data`
   - User: `%OBS_PLUGINS_PATH%\<Plugin>\<Plugin>.dll`, data `...\<Plugin>\data` (env var only; there is no `%APPDATA%` plugin folder)
   - Portable: `<OBS root>\plugins\<Plugin>\<Plugin>.dll`, data `...\<Plugin>\data`
   - Legacy (still loaded, flagged Legacy): `...\plugins\<Plugin>\bin\64bit\<Plugin>.dll`; `C:\Program Files\obs-studio\obs-plugins\64bit\<Plugin>.dll` (removed in 34.0)
   - OBS tries the new locations first and skips a module it already loaded if it meets it again in a legacy location.
2. Plugin Manager metadata: libobs reads `<data>/manifest.json` if present (`obs_module_load_metadata`, libobs/obs-module.c 101-140). The Plugin Manager shows a version only from it; the display name comes from it, else from the exported `obs_module_name()`. `obs-module.h` 192-195 already declares `obs_module_name` and `obs_module_description` with `MODULE_EXPORT`, so defining them in `plugin-main.c` exports them.
3. Toolchain: OBS 33 CI uses `Visual Studio 18 2026` and SDK 10.0.26100.0 (`CMakePresets.json` at 33.0.0). Its CMake only hard-fails for SDK < 10.0.20348. C17/C++17. So VS 2022 + SDK 26100 should compile libobs 33; it is untested by upstream (risk R1).
4. Dependency manifest moved. obs-studio 33 has no root `buildspec.json`; versions live in `CMakePresets.json` under `vendor."obsproject.com/obs-studio".dependencies`:
   - prebuilt obs-deps `2026-10-23`, windows-x64 SHA-256 `7508972a867a0ef68c26cd8bdba61fd999edd0a92fa9eb9585774de9bf51bfbe`
   - qt6 `2026-10-23`, windows-x64 SHA-256 `78cd7a138464bb6edcdd3b85fcd63a5a7c69e369629963f3bc395bab74fb3f47`, debugSymbols windows-x64 `5c97809dcb663a51e5b5f47983359d03a213a8c711c4b158a1b62429b8dff6be`
   - The plugin template's own `buildspec.json` flow is unchanged (it downloads these itself), so we only update our values. The obs-studio 33.0.0 source zip hash is computed in Phase 1 step 4.
5. Configure options renamed: OBS 33 uses `ENABLE_FRONTEND` and `ENABLE_SCRIPTING` (root `CMakeLists.txt` 18-19, both default ON). The template passes `-DENABLE_UI:BOOL=OFF` and the misspelled `-DCMAKE_ENABLE_SCRIPTING=OFF` (`cmake/common/buildspec_common.cmake` 58, 70), so both are ignored and the full frontend would configure. The same lines build their arguments wrongly: two `-D` options in one string become one argument (the scripting flag ends up inside `CMAKE_SYSTEM_VERSION`), `-A` and its value are one argument, and `CMAKE_PREFIX_PATH` is wrapped in literal single quotes (R-UP-56). `obs-frontend-api` is still defined with the frontend off (`frontend/CMakeLists.txt` 3-7), so the template's build target keeps working.
6. The plugin template upstream (obsproject/obs-plugintemplate master, last commit 2025-12-09) is still on OBS 31.1.1, SDK 22621 and the `bin\64bit` install layout. There is nothing to cherry-pick for the 33 layout; we change `cmake/windows/helpers.cmake` and the packaging scripts ourselves. The template's `defaults.cmake` (commit 013ffca) sets the install prefix to `$ENV{ALLUSERSPROFILE}/obs-studio/plugins`; this repo's copy still uses `$ENV{APPDATA}` (R-UP-52) and is changed in Phase 1 step 4.
7. `ffmpeg_source` settings keys this plugin writes (`local_file`, `input`, `is_local_file`, `hw_decode`, `close_when_inactive`, `restart_on_activate`, `speed_percent`, `log_changes`) all still exist in `plugins/obs-ffmpeg/obs-ffmpeg-source.c` at 33.0.0. `clear_on_media_end` defaults to true (line 121). `media_stopped` still emits ENDED when the state was not STOPPED (lines 274-286), so the upstream `user_stopped` workaround (R-UP-41) stays through Phase 1 and is replaced by the player's end attribution in Phase 2 step 1.4. No failure signal exists; `media_started` fires before any decode, and nothing fires when the open fails (318-333, R-UP-69).
8. Release notes list a breaking change to `gs_image_file`; this plugin does not use it. The deprecated `monitoring_type` and hidden-source APIs are not used either.

## 3. Target architecture

Two layers, split so Phase 4 (VJ modes) touches only the second:

- Source-input layer: one provider per container row (R-LIST-1, R-THR-2). File rows are built synchronously and have no provider. Providers produce immutable snapshots of plain entries. All parsing and decision logic is OBS-free.
- Playback layer: the OBS source. Owns the child `ffmpeg_source` (only through `player.c` and its thread), the shuffler, loop, visibility and restart behavior, still-image hold, failure tracking, transport, hotkeys, properties.

### 3.1 Files

```
src/
  plugin-main.c                  module entry; exports obs_module_name/description (Phase 1)
  plugin-support.c.in / .h       template logging (unchanged)
  media-playlist-source.c / .h   Phase 1: identity changes only, no move (moved to obs/ in Phase 2 step 1.5)
  shuffler.c / .h                shuffle order unchanged throughout. Phase 1: crash fixes (R-UP-68,
                                 R-UP-73, R-UP-74, R-UP-75) and test-harness fixes (R-TST-4).
                                 Phase 2 step 4: find_media_index matches by row id, item key and
                                 occurrence
  playlist.h                     upstream entry struct; Phase 2 adds an owned pl_entry
Phase 2 adds:
  obs/
    playlister-source.c / .h     media-playlist-source.c moved; properties, settings, migration,
                                 transport, hotkeys, proc handler, snapshot apply, row status text
    player.c / .h                the player thread: the only code that touches the child source;
                                 command FIFO, load handoff, end attribution, startup window,
                                 still hold, failure tracking; the Phase 4 boundary
  core/                          libobs util only (bmem, dstr, darray, platform); no sources, graphics
                                 or module APIs; errors returned, never logged; headless tests
    entry.h / entry-list.c       struct pl_entry and lists
    sort.c, filter.c, modes.c    R-DIR-5/6/7/10
    keys.c                       R-KEY-1 occurrence numbering (folding happens in the Win32 provider)
    merge.c                      successor after delete, eviction, rename aliases (R-DIR-8)
    folder-state.c               write-complete gate (R-DIR-4) and watch modes (R-DIR-3);
                                 stat, probe, clock and events injected
    url.c, natural.c             URL resolution and percent decoding; natural compare
    command-queue.c              player FIFO: ordering, wake, shutdown (section 3.3), trace-tested
  providers/
    provider.h                   section 3.2
    provider-folder-win.c        ReadDirectoryChangesW worker (Win32)
Phase 3 adds:
  providers/fetch.h, fetch-winhttp.c   async WinHTTP (R-REM-5); a local-file backend for tests
                                       and for local playlist files
  providers/provider-list.c            one provider for local playlist files and every http(s)
                                       row: classification (R-LIST-1), refresh timer, last-good
                                       retention, dispatch to the parsers below
  core/parse-m3u.c, parse-pls.c, parse-feed.c, parse-http-index.c, date.c, xml-reader.h
  third_party/yxml/ + third_party/.clang-format (DisableFormat: true) (pending D-4)
tests/
  CMakeLists.txt, test-shuffler.c (Phase 1), test-<module>.c per core module, fixtures/,
  check-locale-keys.cmake (Phase 2),
  manual/serve-fixtures.ps1 (PowerShell HttpListener for TESTING.md; not run by ctest)
```

### 3.2 Provider interface (core/entry.h, providers/provider.h)

```c
enum pl_entry_kind { PL_ENTRY_MEDIA, PL_ENTRY_STILL, PL_ENTRY_STREAM };
enum pl_status_level { PL_STATUS_OK, PL_STATUS_WARNING, PL_STATUS_ERROR };

struct pl_entry {
	char *location;          /* UTF-8 absolute path or URL */
	char *title;             /* may be NULL */
	char *key;               /* R-KEY-1 base identity, never suffixed */
	uint32_t occurrence;     /* 1, 2, ... among identical keys, in source order */
	uint32_t source_ordinal; /* position as the container gave it; tie-breaker */
	char *previous_key;      /* set when renamed since the last publication (R-DIR-8) */
	enum pl_entry_kind kind;
	bool has_date;
	int64_t date_unix_ms;
	uint64_t size;           /* 0 when unknown */
};

struct pl_snapshot {
	uint64_t instance_id;      /* provider instance; registered by the source before create */
	uint64_t generation;       /* orders snapshots within one instance only */
	uint64_t content_revision; /* bumps only when entries changed; resets the full pass (R-BEH-5) */
	struct pl_entry *entries;  /* every filtered entry, sorted: membership (R-DIR-8) */
	size_t count;
	size_t *visible;           /* indexes into entries after the mode (newest only/N) */
	size_t visible_count;
	bool initial_scan_complete;
	char **pending_keys;       /* keys still in the write-complete gate (R-DIR-4, R-KEY-2) */
	size_t pending_count;
	enum pl_status_level level;
	char *status_message;      /* NULL when OK */
	int64_t last_ok_unix_ms;   /* 0 = never */
	bool stale;                /* last good list kept after a failure (R-BEH-3) */
};
void pl_snapshot_free(struct pl_snapshot *snapshot);

struct pl_container_options {
	bool include_subfolders;
	const char *extension_filter; /* R-DIR-5 format */
	enum pl_sort_key sort_key;    /* LIST, NAME, DATE */
	bool sort_descending;
	enum pl_mode mode;            /* FULL, NEWEST_ONLY, NEWEST_N */
	uint32_t newest_count;
	bool folder_check_enabled;    /* R-DIR-3, default true */
	uint32_t folder_check_interval_s; /* R-DIR-3, default 10 */
	uint32_t remote_refresh_s;    /* constant 300 until the Phase 3a setting exists */
	bool lock_list_at_start;      /* R-DIR-11 */
};

/* Called on the worker thread. Takes ownership of snapshot. Must not be called after
 * pl_provider_destroy returns. Must not create or destroy providers. */
typedef void (*pl_publish_fn)(void *owner, struct pl_snapshot *snapshot);

struct pl_provider;
/* Copies location, row_uuid, options and the filter string before returning. The caller has
 * already registered instance_id as the row's expected instance (R-THR-2). */
struct pl_provider *pl_provider_create(enum pl_row_kind kind, const char *location, const char *row_uuid,
				       uint64_t instance_id, const struct pl_container_options *options,
				       pl_publish_fn publish, void *owner);
void pl_provider_refresh_now(struct pl_provider *provider);
/* Filter, sort, direction, mode, N, folder check interval, refresh interval and lock-list-at-start:
 * applied to the running provider (view options re-applied to the cached raw list and republished;
 * intervals re-armed); no rescan, no re-fetch, the admitted-file cache is kept. */
void pl_provider_set_options(struct pl_provider *provider, const struct pl_container_options *options);
/* R-DIR-11: playback was triggered, or "Apply waiting changes now" was pressed; apply the kept
 * snapshot through the normal publish path. */
void pl_provider_release_held(struct pl_provider *provider);
/* Idempotent: signal, cancel blocking work, join, free unconsumed snapshots. */
void pl_provider_destroy(struct pl_provider *provider);
```

Only a change of a row's location or of "include subfolders" re-creates a provider. Replacement protocol (R-THR-3), only in `update` and `destroy`: under the list lock retire the old instance ids, detach the providers and register the replacement ids; release the lock; destroy and join the old providers; create the replacements. A location change also clears the row's entries and makes it awaiting (R-THR-4). `media_file_data` (playlist.h) gains an owned `struct pl_entry *entry` (bmem, released by `free_files` through `pl_entry_free`); item key, occurrence, kind, title, size and date are read from it, never duplicated; the upstream bmem fields stay as they are, and rows without an entry (upstream code paths, the shuffler tests) fall back to `filename`.

### 3.3 Threading and lifecycle (R-THR-1..5)

- List mutex: guards entries, current-item pointers and the shuffler everywhere, including `get_properties` and `save`. Never held while calling into libobs in a way that can call back (child updates, parent signals, `obs_source_save`) or while joining a thread.
- Player thread: one per source, created in `create`, the only code that changes the child. Producers (update, hotkeys, Properties buttons, `select_index`, `video_tick`, `publish`) append owned commands (`LOAD`, `PLAY_PAUSE`, `STOP`, `RESTART`, `CLEAR`, `SET_CHILD_SETTINGS`, each with copied strings) to the FIFO under the list lock and set the thread's wake event. The thread pops and executes until the FIFO is empty, then waits. Nothing is dropped by age. Shutdown: a `QUIT` command, then join. Ordering, wake and shutdown logic is `core/command-queue.c`, trace-tested (load then pause, load then settings change, quit while busy).
- Load handoff (on the player thread): blank the child's video (exact call settled by the Phase 2 step 6 spike), clear the audio queues and the event atomics, set the new load epoch and "auto-advance eligible", set "loading", write the full child settings kept in the player (`hw_decode`, `close_when_inactive`, `restart_on_activate`, `speed_percent`, `clear_on_media_end`) with the path, call `obs_source_update`, clear "loading"; if the path is the one already loaded, also `obs_source_media_restart` (upstream `should_restart`, src 218-243). End events raised while "loading" is set are discarded (they belong to the old media). Every executed index change sets the save-dirty flag. As built in step 1.2: libobs defers `obs_source_update` on a video source to that source's next tick (graphics thread) and then raises its `update` signal, so every child update waits for that signal (2 s cap, logged); a load is an unload (empty path, ends ignored until applied, since destroying media still opening reports ENDED) followed by the load, which also makes a same-path load restart the child without `obs_source_media_restart`.
- Our own stops: `STOP`, `CLEAR` and the hide-stop of a visibility behavior clear "auto-advance eligible" and any pending end before touching the child; `CLEAR` stops the child, never the parent (R-UP-72); `RESTART` is a new load (new epoch, new window). This replaces upstream's sticky `user_stopped` (R-UP-41, R-BEH-6).
- Frame hold (R-BEH-8, added 2026-11-08): a `LOAD` that replaces the item on screen carries `hold_frame`, decided under the list lock. Before its unload the player raises a capture request and waits at most 100 ms (never during shutdown) for `video_render`, which draws the child into a `gs_texrender` on the graphics thread and draws that texture instead of the child until a newer load has applied and the child has a picture again, or 1 s has passed, or a stop, clear or blank lets it go. The child keeps its last frame at its end (`clear_on_media_end` off for every load), so an end that nothing follows is cleared by a `BLANK` command; `STOP` waits for the child's `media_stopped` signal and then clears the picture, and `CLEAR` unloads and stops the same way, where the child's own stop would not. The texture lives only while a hold lasts and the source is shown. Decision logic and the color-space draw choice are `core/frame-hold.c`, unit-tested; the pixels are checked by a 60 fps recording.
- Child signal handlers (`media_started`, `media_ended`, the audio capture callback) take no lock and only write atomics: started-epoch, ended-epoch (unless "loading"), audio-seen-epoch.
- `video_tick` keeps its upstream audio work (fixed per R-UP-60) and, in this order each tick: (1) startup evidence for the current load (media time > 0, non-zero child size, audio-seen-epoch = current epoch) and the startup window, which advances only while playing and active, or Always play without close-when-inactive (R-BEH-5); (2) the still hold (R-DIR-9); (3) a pending end on an eligible load: decide the next entry under the list lock (bounded loop skipping empty and awaiting rows, R-KEY-2) and enqueue `LOAD`; (4) if "Lock list at start" is on and a playback trigger was recorded since the last tick (set by play, restart and activate; R-DIR-11), call `pl_provider_release_held` on each container row's provider (outside the list lock); the "Apply waiting changes now" button calls it directly; (5) the throttled save: if the save-dirty flag is set and a second has passed, `obs_source_save` with no plugin lock held. Parent signals (`obs_source_media_ended`) are emitted the same way, and `enum_active_sources` takes no lock.
- Snapshot apply runs inside `publish` on the provider's worker, under the list lock, in this order: (1) reject the snapshot unless its instance id is the row's registered one; (2) build the row's new `folder_items` from the snapshot's visible entries (owned `pl_entry` copies plus the upstream bmem fields) and its membership key set from all entries; (3) move the old `folder_items` into a local and install the new ones, `is_folder` set on every container row so `build_shuffled_files` flattens it; (4) `set_parents`; (5) for every entry with `previous_key`, re-key the matching old item in the local, and update the current-item and resume keys (renames held under R-DIR-11 are composed); (6) `shuffler_update_files(&files)`, which flattens the new items while matching against shuffler pointers that still point into the old items in the local (called on every list change, shuffle on or off, R-THR-4); (7) re-point `current_media` and `actual_media` into the new items, or, when the current item was evicted, to the source's owned playing copy (R-DIR-8); (8) free the local old items; (9) settle an awaiting row (R-KEY-2) and enqueue a `LOAD` if it auto-starts; release the lock; set save-dirty. With "Lock list at start" on, the provider keeps its newest snapshot instead of publishing, and publishes it when `pl_provider_release_held` is called.
- Provider stop is idempotent: set the stop event; the worker (sole owner of its directory and WinHTTP handles) wakes from `WaitForMultipleObjects`, `CancelIoEx`, `GetOverlappedResult(..., TRUE)`, closes the handle; async WinHTTP handles are closed by the worker and it waits for `HANDLE_CLOSING`; `CancelSynchronousIo` on the worker thread interrupts a scan or probe stuck on a stalled share; join; free. `destroy`, in order: destroy every provider; `QUIT` and join the player thread; disconnect the child's `media_started`/`media_ended` handlers and remove its audio capture callback (R-UP-70); release the child; free state.
- Paths are UTF-8 internally, canonicalized with `GetFullPathNameW` and given `\\?\` or `\\?\UNC\` only at Win32 calls (R-THR-5).

Status: each snapshot carries its row status; `playlister-source.c` builds the status block (the info text `row_status`, R-LIST-5, never stored) whenever Properties is built (opened, or rebuilt by Refresh) and after Play Selected, and logs every change (R-BEH-2). The player keeps its own failed-entry status (R-BEH-5).

### 3.4 Settings keys

| Key | Type | Default | Range | Since |
|-----|------|---------|-------|-------|
| `playlist` | array of {`value` string, `uuid` string} | empty | -- | upstream |
| `loop` | bool | true | -- | upstream |
| `shuffle` | bool | false | -- | upstream |
| `visibility_behavior` | int | 0 (stop/restart) | 0-3 | upstream |
| `restart_behavior` | int | 0 (current file) | 0-1 | upstream |
| `hw_decode` | bool | true (upstream: no default, so false) | -- | upstream; default on from Phase 1 (D-11) |
| `close_when_inactive` | bool | false | -- | upstream |
| `speed_percent` | int | 100 | 1-200 | upstream |
| `current_media_index` | int | 0 | -- | upstream (fallback only from Phase 2) |
| `current_folder_item_filename` | string | "" | -- | upstream; read by the 0 -> 1 migration, then no longer written |
| `current_file_name` | string (info text) | " " | -- | upstream |
| `select_file` | string | "0" (none) | `<row_uuid>:<occurrence>:<item_key>` from Phase 2 | upstream; default added (R-UP-65) |
| `schema_version` | int | 0 (registered as 0 so absence means 0) | 0-1 | Phase 2; set to 1 by the migration (R-LIST-4) |
| `current_row_uuid` | string | "" | -- | Phase 2 |
| `current_item_key` | string | "" | -- | Phase 2 |
| `current_item_occurrence` | int | 1 | >= 1 | Phase 2 |
| `row_kinds` | object: row uuid -> {"kind": "folder", "path": string} | {} | -- | Phase 2 (R-LIST-1); playlist and URL kinds are not saved, as the text alone decides them (Phase 3a step 4) |
| `row_status` | info text only, never stored (the status block is its long description, R-LIST-5) | -- | -- | Phase 2 |
| `include_subfolders` | bool | false | -- | Phase 2 |
| `extension_filter` | string | `mp4 m4v mov mkv webm avi flv ts mpg mxf gif mp3 m4a mka aac ogg opus wav flac jpg jpeg png webp bmp` | R-DIR-5 format; text field | Phase 2 |
| `sort_key` | int | 2 (date; Directory Sorter parity, R-DIR-12) | 0 list, 1 name, 2 date | Phase 2 |
| `sort_descending` | bool | false | -- | Phase 2 |
| `container_mode` | int | 0 (full) | 0 full, 1 newest only, 2 newest N | Phase 2 |
| `newest_count` | int | 5 | 1-1000 | Phase 2 |
| `still_duration_s` | int | 10 | 1-3600 | Phase 2 |
| `folder_check_enabled` | bool | true | -- | Phase 2 (R-DIR-3; Directory Sorter "Check Interval") |
| `folder_check_interval_s` | int | 10 | 2-3600 | Phase 2 (R-DIR-3) |
| `lock_list_at_start` | bool | false | -- | Phase 2 (R-DIR-11, D-9) |
| `remote_refresh_s` | int | 300 | 30-86400 | Phase 3a (Phase 2 uses the constant) |
| `last_width`, `last_height` | int, written by `save` only, never shown | 0 (no size yet) | 0-16384 | 0.4.1 (R-BEH-7) |

## 4. Phases

### Phase 0 -- this plan
Done when the operator approves REQUIREMENTS.md and PLAN.md and answers the decisions Phase 1 needs (D-1, D-2, D-3, D-5, D-6, D-8). D-7 and D-9 are needed before Phase 2, D-4 before Phase 3b.

### Phase 1 -- clean fork (identity, OBS 33, new layout)

Goal: obs-playlister builds against OBS 33.0.0, installs in the new layout, loads in OBS 33 without a Legacy flag, and everything in REQUIREMENTS section 3 still works. Version becomes 0.2.0. No file moves. No behavior changes beyond identity, metadata, layout, four shuffler crash fixes (R-UP-68, R-UP-73, R-UP-74, R-UP-75; R-UP-75 was found by the post-code QA) and hardware decoding on by default (D-11).

1. Repo hygiene first (R-STD-8). `.gitignore`: add `!REQUIREMENTS.md`, `!PLAN.md`, `!TESTING.md`, `!/tests`. (`!/third_party` comes with Phase 3b.)
2. Identity (R-ID-3, D-3). `buildspec.json`: `name` obs-playlister, `displayName` OBS Playlister, `version` 0.2.0 (read by the manifest and the load log line), `author`/`email`/`website` (D-3), new `uuids.windowsApp` GUID (new installer AppId). macOS `bundleId` left as is (bootstrap reads it; non-goal). `src/media-playlist-source.h:158`: source id `obs_playlister_source`. `src/media-playlist-source.c`: hotkey names `OBSPlaylister.*` (777-790) and the display-name locale key `OBSPlaylister` (449). `data/locale/en-US.ini`: rename that key, keep the rest. Settings keys are unchanged (per-source, no collision). `mps_defaults` registers `hw_decode` = true (D-11).
3. Module metadata (R-PLAT-9). `plugin-main.c`: define `obs_module_name()` ("OBS Playlister") and `obs_module_description()`. `cmake/common/bootstrap.cmake`: also parse `displayName` into `PLUGIN_DISPLAY_NAME` (bootstrap runs before `project()` and before the target exists, CMakeLists.txt 3-14, so it only parses). New `cmake/common/manifest.json.in`: static fields (`description`, `long_description`, `urls`, `has_banner: false`, `has_icon: false`, `os_arch`) in the template, `@PLUGIN_DISPLAY_NAME@`, `@CMAKE_PROJECT_NAME@`, `@PLUGIN_VERSION@` substituted. `set_target_properties_plugin` in `cmake/windows/helpers.cmake` (next to the `resource.rc.in` configure, lines 70-71) does `configure_file(... manifest.json @ONLY)` into the binary dir and registers it with the existing `target_add_resource()` (helpers.cmake 107-121), which installs it to `<name>/data/` and copies it to the rundir.
4. Build system for OBS 33 (R-PLAT-2/5/6/7, R-UP-56).
   - `buildspec.json` dependencies: obs-studio `33.0.0`, prebuilt and qt6 `2026-10-23` with the hashes in section 2.4; macOS hash entries removed together with the macOS CI job (D-5). Source-zip hash: `Invoke-WebRequest https://github.com/obsproject/obs-studio/archive/refs/tags/33.0.0.zip -OutFile <scratch>\33.0.0.zip`, `Get-FileHash -Algorithm SHA256`, repeat once and require the same hash, then delete the file.
   - `CMakePresets.json`: `"architecture": "x64,version=10.0.26100.0"`; generator stays `Visual Studio 17 2022`.
   - `cmake/common/buildspec_common.cmake`: build the nested configure arguments as CMake lists, one element per argument: `-A` and `${arch},version=...` as two elements; `-DCMAKE_SYSTEM_VERSION=...`, `-DENABLE_PLUGINS:BOOL=OFF`, `-DENABLE_FRONTEND:BOOL=OFF` and `-DENABLE_SCRIPTING:BOOL=OFF` as separate elements (replacing the ignored `ENABLE_UI` and the misspelled, swallowed `CMAKE_ENABLE_SCRIPTING`); `-DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}` without the literal quotes, passed as one quoted CMake argument so its `;` survive.
   - `cmake/windows/helpers.cmake`: RUNTIME and LIBRARY destinations become `"${target}"` (dll and pdb next to `data/`). Rundir: dll and pdb to `rundir/<config>/${target}/`; both `target_install_resources` (lines 96-99) and `target_add_resource` (lines 115-116) copy to `rundir/<config>/${target}/data/` (today both land one level too high). No install or copy destination uses `bin/64bit`.
   - `cmake/windows/defaults.cmake` (this repo's still says `$ENV{APPDATA}`): default install prefix `$ENV{ALLUSERSPROFILE}/obs-studio/plugins`, as in template commit 013ffca, so an elevated `cmake --install` lands in the OBS 33 location; staging always passes `--prefix`.
   - `.github/scripts/Package-Windows.ps1`: delete `release-portable/<config>`, old `release-portable/<name>-*-windows-*.zip` files and the Inno `Package` staging dir before staging; create `release-portable/<config>/plugins/`; portable zip is `plugins/obs-playlister/{obs-playlister.dll, data/...}` (R-PLAT-5); drop the `obs-plugins/` and `data/obs-plugins/` copy.
   - `.github/scripts/Build-Windows.ps1`: delete `release/<config>` before `cmake --install` so no file from an older layout (or the upstream plugin name) is packaged; after the build, `Invoke-External ctest --test-dir build_x64 -C <config> --output-on-failure --no-tests=error` (R-TST-2).
   - `.github/workflows/build-project.yaml`: the "Upload Exe Artifacts" step runs only when `package` is true (no `.exe` is built otherwise).
   - `.github/workflows/build-project.yaml` and `push.yaml` (D-5): disable macOS and Ubuntu jobs and remove the `macos-universal`, `ubuntu-24.04-x86_64` and `sources` rows (the source tarball came from the Ubuntu job) and the `*.pkg`, `*.deb`, `*.ddeb`, `*.tar.xz` globs from the release job; Windows runner `windows-2022`, as in the template (the first push showed that the `windows-2025` label now runs the `windows-2025-vs2026` image, which has no VS 2022).
   - `PLUGIN-TEMPLATE.md`: record the deliberate divergences (install layout, manifest, OBS 33 configure flags and argument lists, default install prefix) so a future template sync does not revert them.
5. Test scaffold (R-TST-2/4, D-8). Root `CMakeLists.txt`: `option(OBS_PLAYLISTER_BUILD_TESTS ... ON)`, `enable_testing()`, `add_subdirectory(tests)`. `tests/test-shuffler.c`:
   ```c
   #undef NDEBUG
   #define TEST_SHUFFLER
   #include "shuffler.c"
   #include <stdlib.h>
   #include <windows.h>
   /* + the R-UP-73 and R-UP-75 regression tests, which reach shuffler internals through this include */
   int main(void)
   {
   	_set_error_mode(_OUT_TO_STDERR);
   	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
   	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
   	return test_shuffler();
   }
   ```
   `tests/CMakeLists.txt`: the target links only `OBS::libobs` and has `src/` on its include path; it is registered with `add_test()`, and `set_tests_properties(test-shuffler PROPERTIES ENVIRONMENT_MODIFICATION ...)` prepends to `PATH` the directory of `OBS::libobs`'s imported location and the `bin` folder of every `CMAKE_PREFIX_PATH` entry that contains `share/obs-deps/VERSION`, computed at configure time. Nothing is copied and nothing comes from an installed OBS. shuffler.c edits in this step, all in R-TST-4's list and nothing else: the R-UP-68 guards on both operands (308 and 314), the R-UP-73 loop and saturating decrement, the R-UP-74 return, the R-UP-75 history bookkeeping in `shuffler_select_index` (175 and 181), `ArrayDeepCopy` (duplicate `id`, re-point each folder item's `parent_id`), the NULL check in `media_equal`, and the corrected expectation in `test_has_prev_next_empty`. A deliberately failing assert is tried once locally to prove the test can fail. If any test still fails after these, stop and decide with the operator whether it is a harness fault or a shuffler defect.
6. Copyright and docs (R-LIC-1/2). Add `Copyright (C) 2026 Jeffrey A. Brick` under Ian Rodriguez's line in every header touched; first header line becomes `obs-playlister (based on Media Playlist Source)`. `cmake/windows/resources/resource.rc.in:22`: `"(C) 2023 Ian Rodriguez, (C) ${CURRENT_YEAR} ${PLUGIN_AUTHOR}"`. LICENSE unchanged. README rewritten: what it is, attribution, the independent-reimplementation note (R-LIC-3), install layout, build steps, the unsigned-DLL note (R-PLAT-10), and the corrected `select_index` behavior (R-UP-5).
7. Build locally. First configure downloads obs-deps, Qt6 and the OBS 33 source into `.deps/` and builds libobs Debug and Release (expect 10-20 minutes once). Warnings are errors by default (R-UP-51):
   ```
   cmake --preset windows-x64
   cmake --build --preset windows-x64 --config RelWithDebInfo
   ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --no-tests=error
   Remove-Item -Recurse -Force release/RelWithDebInfo -ErrorAction SilentlyContinue
   cmake --install build_x64 --config RelWithDebInfo --prefix release/RelWithDebInfo
   ```
8. Install and verify in OBS 33 (after D-1): copy `release/RelWithDebInfo/obs-playlister` to `C:\ProgramData\obs-studio\plugins\` (elevated). Expect `[obs-playlister] plugin loaded successfully (version 0.2.0)` in the log; Plugin Manager shows "OBS Playlister 0.2.0" without a Legacy chip, while Media Playlist Source still shows one. Then the packaging paths: extract both zips and inspect their trees, run the Inno installer (D-2), and load the portable zip in a portable OBS.
9. `TESTING.md` v1: the Phase 1 smoke checklist with expected log lines (R-TST-6): load, no Legacy flag, version shown, Windows security (R-PLAT-10: `Get-AuthenticodeSignature` reports NotSigned as expected, the load line is present, Windows Security protection history and the Code Integrity log show no entry for `obs64.exe` or `obs-playlister.dll`), Properties labels show text not keys ("Loop Playlist", not `LoopPlaylist`), add 2 files, play, next/prev, loop, shuffle, the shuffle-and-loop crash paths (R-UP-73, R-UP-75), speed, each visibility behavior, restart behavior, hotkeys, missing-file dialog, OBS restart resumes the same item, `select_index` with an out-of-range index does nothing.
10. Post-code QA by a Claude Sonnet 5.5 agent on the Phase 1 diff (R-STD-9); fix confirmed findings and re-run `ctest`.
11. Commit (message cites R-IDs and the QA outcome), one push (R-STD-4), post-push check (R-STD-5).

Acceptance: build warning-free with warnings as errors; `ctest` passes (test-shuffler: 16 upstream tests plus the R-UP-73 and R-UP-75 regression tests and a randomized invariant test, each proven able to fail); every TESTING.md Phase 1 item passes on OBS 33.0.0; `C:\ProgramData\obs-studio\plugins\obs-playlister\` contains exactly `obs-playlister.dll`, `obs-playlister.pdb`, `data\manifest.json`, `data\locale\en-US.ini`; both zips and the installer produce that same tree; both plugins coexist; CI on the push is green for format and Windows.

Risks:
- R1: libobs 33 does not build with MSVC 14.44 (VS 2022). Mitigation: it is C17/C++17 and OBS 32 built with VS 2022; if it fails, temporarily remove `OUTPUT_QUIET` from the nested build in `buildspec_common.cmake` to see the errors, then stop and raise installing VS 2026 Build Tools (R-PLAT-6). Taking that path adds a `windows-x64-vs2026` configure preset with generator `Visual Studio 18 2026` and points the build preset at it; no silent workaround.
- R2: obs-studio 33's own dependency bootstrap may still try to download into its tree. Mitigation: we pin the identical obs-deps release and pass a clean `CMAKE_PREFIX_PATH`, so `_check_deps_version` finds a match; a second download costs time, not correctness.
- R3: GitHub source-archive hash drift. Mitigation: hash is computed from the file we actually fetch, twice; if a later configure fails the hash check, re-verify rather than loosen it.
- R4: the test's PATH does not cover a libobs runtime dependency. Mitigation: `dumpbin /dependents` on `obs.dll` names them (section 8); add the missing `.deps` folder to the same PATH list; still no copying and no change to the shuffler.

### Phase 2 -- one list, folders, still images, failure handling

Order matters: each step is releasable on its own.

1. Upstream defects and lock discipline, as five commits in this order, none changing features:
   1. Header split, a pure move: the `obs_source_info` definition (media-playlist-source.h 157-189), the static filter strings (86-89) and the static prototypes (91-155) go into the .c file; the header keeps the struct and enums. Check: it compiles and the load line appears.
   2. `player.c`: the player thread, command FIFO, load handoff, end attribution, same-path restart and "auto-advance eligible" (section 3.3, R-BEH-6). Every child call is routed through it, which takes `obs_source_update` and `obs_source_media_*` out from under the list lock; `obs_source_save` moves to the save-dirty path (R-UP-62). The child's handlers become lock-free. Check: full TESTING.md Phase 1. As built, this step also took R-UP-41 (`user_stopped` removed), R-UP-61 (empty folder rows skipped in a bounded loop), R-UP-63 (automatic advance ends the list exactly when next cannot move: folder items left, a later playable row, loop or the shuffler count), R-UP-64 (an empty folder row is never selected), R-UP-70 (destroy order) and R-UP-72 (CLEAR stops the child, parent signals outside the lock, enum without the lock), because the new threading depends on them or the QA found them in code this step changed; and the transport producers (play/pause, restart, stop) push under the list lock. Which end may advance is `core/load-tracker.c` (trace-tested): every load, stop or clear takes a request number in queue order; only the newest request's load is eligible, and a superseded load is skipped before it touches the child; a hide withdraws in the deactivate callback, because the stop it queues runs as a media action one tick later (OBS 33 queues `obs_source_media_*` too). Checked with `ctest` and the runtime harness (`tests/obs/`) in OBS 33.0.0.
   3. Only then add the lock to `get_properties`, `save` and the other unlocked readers (R-UP-44, R-THR-1). Check: `ctest` plus play, next, previous and Properties. As built: `update` builds the new list (folder listings included) before taking the lock, then swaps it in, moves the current-item pointers, updates the shuffler (on every list change, shuffle on or off, R-THR-4) and writes the current file name in one locked section, and frees the old list after unlock. The current row is matched against the built list (R-UP-77). An update that leaves the current folder row empty moves on under the same lock, or clears the child when nothing follows; for that, `play_media_at_index` no longer tests the stale `actual_media` (R-UP-33). Both mutexes are initialised before any callback that takes them is registered. The runtime harness gained Properties (the Select File list, Refresh Filename, Play Selected File) and save, which now take the lock, and a second source whose current row is an empty folder, which also covers shuffle around a list edit, a row with an empty path and an edit of the playing row.
   4. The remaining defects: R-UP-57 (dead locale macros, together with the locale-key test), R-UP-60 (audio), R-UP-65 to R-UP-67, R-UP-71 (the `media_next` signal Play Selected raises with nothing selected), R-UP-76 (shuffle `next` after a list edit), R-UP-78 (the state reported after a clear) and the R-UP-74 regression test. As built: the audio drain is `core/audio-queue.c` with a ctest; the locale-key ctest and its negative case run in CTest; `test-shuffler-release` builds the shuffler with `NDEBUG` for R-UP-74; Play Selected raises `media_next` only after it played something, with the calldata libobs gives its own media signals; the runtime harness checks Play Selected with nothing chosen, the Select File list with an empty folder, and the state after a clear. R-UP-67 has a manual TESTING.md item. Each gets its regression item. Check: full TESTING.md Phase 1.
   5. Move the file to `src/obs/playlister-source.c` and `src/obs/player.c`; CMakeLists `target_sources` and includes in the same commit. Check: it compiles and the load line appears. As built: `git mv` of both files and their headers; `src` became a private include directory of the plugin target, so every include keeps its path; the only code change is the source's own include line.
2. (Folded into step 1; the step numbers below are kept because other text cites them.)
3. Core modules with tests: `entry-list`, `natural`, `sort` (list order, natural name, date; R-DIR-10 ordering; `source_ordinal` ties), `filter` (R-DIR-5 format, whole extensions, always-skip list), `modes`, `keys`, `merge` (successor after delete, eviction vs deletion through membership, rename aliases including A -> B -> C composition), `folder-state` (write-complete: both admission paths, growing file, stable file, locked-but-stable file, vanished file, permanently locked file, batched samples, deadline queue; watch modes: notify, overflow, rescan-only, missing, recovery), `command-queue` (ordering, wake, quit while busy). As built, in three commits: (1) `entry`, `natural`, `filter`, `sort` (with a stable index merge sort the other modules share), `modes` and `keys`, each with its ctest; (2) `merge`; (3) `folder-state` (the write-complete gate and the watch-mode machine, driven by the provider with a monotonic and a wall clock). The modules are compiled into the plugin from the start, with its warnings as errors, though nothing calls them until step 4.
4. Keys, settings and the shuffler match. `media_file_data` gains the owned `pl_entry`. `find_media_index` (shuffler.c 296-316) and `find_folder_item_index` (src 320-332) compare parent row id, item key and occurrence when both items have an entry, else `filename` (so the upstream shuffler tests stay valid). Every list change calls `shuffler_update_files` (R-THR-4). The Select File dropdown stores identities (R-UP-20). Settings gain the Phase 2 keys in section 3.4 and the idempotent 0 -> 1 migration (R-LIST-4); resume uses `current_row_uuid`, `current_item_key` and `current_item_occurrence` with the awaiting rules (R-KEY-2); `row_kinds` is written when a folder is first detected; classification follows R-LIST-1 (playlist detection waits for Phase 3a). As built, in two commits: (1) items carry their entry and are found by key and occurrence (folder lookups, the shuffler, the source's current item), the Phase 2 settings and their defaults, the 0 -> 1 migration, resume and save by row uuid, key and occurrence; (2) Select File identities (`pl_selection_*` in `core/keys.c`; looked up and played under one hold of the list lock; a stale choice is reported, not played) and row kinds (`core/row-kind.c`: the URL rule and rules (1), (3) and (5); `row_kinds` rebuilt on every update and seeded by the migration); a row with a saved folder kind leaves the missing-files dialog (R-UP-34).
5. `provider-folder-win.c`: worker that alone opens and closes its directory handle (`FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE`, `FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED`), overlapped `ReadDirectoryChangesW` (FILE_NAME, DIR_NAME, LAST_WRITE, SIZE; subtree per option) into a 64 KB DWORD-aligned buffer (the network limit), waits on {overlapped event, stop event, next candidate deadline}, 500 ms debounce, paired rename events, initial-scan probe of every file and an admitted-tuple cache that follows paired renames without a new wait (`previous_key`), Win32 paths canonicalized with `GetFullPathNameW` before the `\\?\` prefix (R-THR-5), the row root opened even when it is a reparse point and reparse points below it skipped (R-DIR-1), cloud placeholders skipped unopened (R-DIR-5), write-complete deadline queue with batched samples, `pending_keys` and `initial_scan_complete` in each snapshot, re-open of the handle on recovery, scans with `FindFirstFileExW(FindExInfoBasic, FIND_FIRST_EX_LARGE_FETCH)` so size and date come without opening files, key folding in UTF-16, watch-mode transitions and their log lines (R-DIR-3), the kept snapshot for "Lock list at start" (R-DIR-11), stop per section 3.3. UNC rows are classified here, never on the UI thread (R-LIST-1). To settle in this step: a file rewritten in place after admission (a render saved again under the same name) goes back through the gate (`core/folder-state.c` un-admits a changed tuple), but its entry keeps its key and place in the snapshot while the new version is pending, so the playing item and the shuffler history are not disturbed; the item is not loaded while it is pending, and that rule gets an R-DIR-4 note and a harness check. As built, in parts: (1) the provider interface (`providers/provider.h`, `provider.c`) and the folder worker (`provider-folder-win.c`) with a headless ctest on real temporary folders (`test-provider-folder`: listing and filters, a new file through the gate, a rename keeping its identity, a deletion, an in-place rewrite keeping its version, view and filter changes, lock list at start, subfolders with a hidden folder and a junction loop, a missing folder going and coming back); the gate keeps each file's last admitted version (`core/folder-state.c`), which settles the membership half of the in-place rewrite item. (2) The source integration: a registry of row providers kept across updates (R-THR-3), the snapshot apply on the worker under the list lock (renames, items, shuffler, the playing item by key; a removed playing item moves on, R-DIR-8), awaiting rows and the resume target with its 30 s wait (R-KEY-2), the lock-list triggers (R-DIR-11), and `update` no longer lists folders. (3) The in-place rewrite's other half (an item whose key is pending is not loaded: navigation, Play Selected and resume pass over or wait for it), UNC rows as folders without a disk question (R-LIST-1 rule 4, `pl_path_is_unc`) and their missing-files exclusion (R-UP-34). The owned playing copy for eviction came in step 6, part 3.
6. Player features (`player.c`): first a spike that settles how to blank the child's video so its size reads 0 after a still, recorded in TESTING.md; then the startup window and progress-based success (R-BEH-5, fixes R-UP-69) with the active-only rule, audio evidence through the capture callback's epoch atomic, failure marks keyed by entry, size and date (file rows stat'ed at load), the full-pass breaker reset by `content_revision`; the still hold with the source's own state, duration and time, no seeking inside a still (R-DIR-9); the owned playing-entry copy and eviction (R-DIR-8). The real OBS 33 behavior for a missing file, a corrupt mp4, a corrupt jpg and a dead URL (which signals fire, in what order, and whether `media_started` is raised inside `obs_source_update`) is recorded in TESTING.md here. As built, in parts: (1) the spike (`tests/obs/spike-child-signals.lua`, findings in TESTING.md: the size is no evidence, so startup is judged by media time or audio and needs no blanking call), the startup window (`core/startup.c`), failure marks and the stop when nothing may play (R-BEH-5); (2) the still hold (R-DIR-9): `clear_on_media_end` written on every load, the hold started by the still's startup success, run by the source's own state, and reported as the source's state, duration and time; (3) the owned playing copy and eviction (R-DIR-8): an evicted playing item plays to its end from the copy, then its row goes on with its first visible item.
7. Properties: the shared "Folder and feed options" group (R-LIST-3, D-7) with the extension filter as a text field, the still duration in seconds, "Check folder every N seconds" (checkbox on, 10 s; R-DIR-3) "Lock list at start" with its tooltip and the "Apply waiting changes now" button (R-DIR-11, D-9); the status block (`row_status`, R-LIST-5) with the pending texts ("scanning", "waiting for N files to finish writing"); Refresh re-renders status (R-BEH-2). Every new label and message gets its en-US.ini key in the same commit, enforced by the locale-key ctest. The playlist Browse dialog gains a still-image filter group (R-UP-10); missing-files reporting skips folder and UNC rows (R-UP-34). As built, in parts: (1) the shared options group with the Apply button, N shown only in the newest N mode, the interval and the button enabled only while their options are on, and the still-image Browse group (missing-files reporting already skipped folder and UNC rows, steps 4 and 5); (2) the status block: the long description of the info text `row_status`, built with Properties and after Play Selected (no setting, so Cancel never asks to save it), a line per row from its last snapshot (kept with the row, with the locked list's change count now in each snapshot) and its failure marks, the all-failed and stale-choice lines, the worst level as the info type, and every change of a folder row's line logged.
8. TESTING.md Phase 2:
   - OTR folder `C:\Users\jeffr\Documents\ComfyUI\output\otr\obs\` (173 mp4, 100-300 MB) in full, newest-only and newest-5 modes, with the initial scan finishing in seconds.
   - Directory Sorter parity (R-DIR-12): with default options the play order matches what the script produced (date modified, ascending), a new render appears within about 3 s, the 10 s folder check runs (log shows the rescans at debug level) and still finds a file when notifications are off (a share in `rescan-only`); with "Lock list at start" on, a new render waits ("1 change waiting") until the next Play/Restart/show or the "Apply waiting changes now" button, and no Stop is ever needed.
   - Write-complete: a slow copy of a 300 MB file does not play until done; a file held open for write does not join; OBS started while a 300 MB copy into the folder is in progress starts playing the admitted files within about 3 s and adds the copy when it finishes; one permanently write-locked file does not block the others or resume.
   - Changes while playing: delete the playing file; rename the playing file; case-only rename; rename A -> B -> C with shuffle on and "Lock list at start" on, then "Apply waiting changes now"; newest-only receiving a newer file while the old one plays; change a shared option mid-play (playback keeps its place, and a sort or mode change causes no rescan).
   - Watching: overflow by dropping 2,000 small files at once; a UNC path via a local share; delete the watched folder and restore it; unplug a removable drive; OBS restart while the watched folder is missing, then restore it (the row recovers as a folder); a row root that is a junction; a stalled share during a scan, then remove the source (teardown must not wait for a network timeout; if a stall cannot be staged here, record it as a residual risk).
   - Startup and resume: OBS restart resumes inside a watched folder; a brand-new source whose only row is a folder starts by itself once the scan lands.
   - Transport: load then immediate pause from a hotkey (both happen); Stop never advances; a one-item list loops by restarting the same file; Play Selected on the current item restarts it; Play Selected with "No File Selected" does nothing.
   - Failures and stills: a missing file and a corrupt mp4 in the list (each skipped within its startup window); a list where every entry is corrupt (auto-advance stops with an error); stills with the 10 s hold, a corrupt jpg, image-to-video transitions (no lingering frame); a corrupt file loaded right after a still is skipped; a hidden or paused source never times out an item; close-when-inactive with Always play does not time out while hidden.
   - File access (R-PLAT-10, R-DIR-5): a test folder with a deny-read ACL shows "access denied" with the Win32 code; a OneDrive folder with cloud-only files shows the placeholder warning and starts no download; a fresh 300 MB render is admitted once Defender's real-time scan releases it.
   - Upstream regressions: next onto an empty folder row, a single folder row with loop off plays every file, Play Selected with nothing chosen, `select_index` into an empty folder row, shuffle over mixed file and folder rows, audio present from the first second.
   - The recommended producer contract (temp name then rename).
   As built, in parts: (1) `tests/obs/phase2-acceptance.lua`, run by `run-harness.ps1 -Otr <render folder>` on hard links to every render (the renders themselves are never touched), automates the render-folder modes and order, a new render, the producer contract, write-complete (a slow copy, a file held open), a case-only rename, A -> B -> C with shuffle and the lock, deleting the playing file, a sort change mid-play, a burst of 2,000 files, a folder moved away and back, a folder the user may no longer read, and a UNC path (this machine's admin share). It found the share reporting an overflow as `ERROR_MORE_DATA` (fixed, R-DIR-3, with a ctest case; a run of overflows now falls back to rescan-only) and rule (5) taking a folder the user may not read for a file (fixed: it asks for the attributes, R-LIST-1). The items that need the operator at the PC are TESTING.md 2.12 on. (2) Two of those automated as well: a first listing while a render is still being copied (2.14, the plugin's side of OBS starting during a copy) and no startup judging while a source is hidden, with Close file when inactive too (2.19); writing the paused case found Play then Pause at once from stopped losing the pause (fixed, R-UP-79, with a harness check).

Acceptance: `ctest` covers every Phase 2 core module, the locale keys and the shuffler; all TESTING.md Phase 1 and 2 items pass; the Python script is no longer needed for the OTR scene. (0.3.0 was bumped before the manual items ran, by the operator's decision; see section 7.)

### Phase 3 -- remote sources, in three increments

3a. Playlists and URL rows. Classification gains playlist files and http(s) URLs (R-LIST-1); the Browse dialog gains a playlist-file group; the refresh-interval setting and property appear (section 3.4). `target_link_libraries(... PRIVATE winhttp)` in the commit that adds `fetch-winhttp.c`. `fetch.h` is two-phase: headers (status, normalized content type, content length, final URL) first, then cancel, bounded prefix, or full body. `fetch-winhttp.c`: async WinHTTP GET, callback flags ALL_COMPLETIONS, REDIRECT and HANDLES; 10 s resolve/connect/send and 30 s receive timeouts and a 60 s overall deadline; max 5 redirects; final URL from `WINHTTP_OPTION_URL`; 16 MB cap for list bodies only, counted after `WINHTTP_OPTION_DECOMPRESSION`; truncation judged from the request error and from `Content-Length` only without `Content-Encoding`; `User-Agent: obs-playlister/<version>`; the worker alone closes its handles and waits for `HANDLE_CLOSING`; one result code per fetch (R-REM-5). `provider-list.c`: classification steps (3) and (4) (reading at most 64 KB to sniff; a direct-media result closes the request without reading the body and is not a size error), one fetch in flight, coalesced refreshes, last-good retention and the stale flag, interval changes applied in place (R-REM-4). Rows that resolve to one direct entry or one HLS stream skip filter, sort, mode and refresh. `parse-m3u.c` (BOM, CRLF, `#EXTINF`, Windows-path vs RFC 3986 resolution, comments, HLS detection -> single stream entry) and `parse-pls.c`, with fixtures including malformed inputs. Tests use a fetch stub; `tests/manual/serve-fixtures.ps1` serves fixtures, redirects, a hang, an oversized body and gzip for TESTING.md.
   Steps (approved by the operator on 2026-10-27). Each step is releasable on its own, ends with the full `ctest`, the Sonnet QA (R-STD-9), one commit and one push (R-STD-4/5); nothing a user sees changes until step 4.
   1. Pure parsing, no behavior change: `core/url.c` (scheme test, path extension with query and fragment removed, RFC 3986 reference resolution against a base URL, percent decoding for display names, Windows-path resolution for a local playlist's relative entries) and `core/parse-m3u.c`, `core/parse-pls.c` producing `pl_entry` lists (`#EXTINF` titles, BOM, LF and CRLF, comments and blank lines, HLS tags -> one `PL_ENTRY_STREAM`, PLS `FileN`/`TitleN` with gaps and out-of-order numbers, keys and occurrences per R-KEY-1). `tests/fixtures/playlists/` with good and malformed inputs (no `#EXTM3U` header, a truncated line, a NUL byte, a 2 MB line, Latin-1 bytes, an entry that is itself a playlist per D-12 c). ctests `test-url`, `test-parse-m3u`, `test-parse-pls`. As built: as above, plus `core/list-parse.c` for what the two parsers share (decoding, the line reader, reference resolution, keys and occurrences); `.m3u8` entries are kept as stream entries (D-12 as built). Tests `test-url` (including the RFC 3986 section 5.4 examples), `test-parse-m3u` and `test-parse-pls` with seven fixtures; the 2 MB line, NUL, UTF-16 and Windows-1252 cases are built in the tests rather than stored. Step 3 must let stream entries past the extension filter.
   2. Fetching: `providers/fetch.h` (two-phase: headers, then cancel, bounded prefix or full body) and `providers/fetch-winhttp.c` exactly as R-REM-5, plus `target_link_libraries(... PRIVATE winhttp)` in this commit. `test-fetch` runs an in-process Winsock loopback server on 127.0.0.1 (no PowerShell, no admin, no network) for: 200 with and without Content-Length, a redirect chain and a sixth redirect, 404 and 429, gzip through `WINHTTP_OPTION_DECOMPRESSION` at and over the cap, a body cut short, the 60 s deadline (the deadline is a parameter, so the test uses 2 s), and destroy while the server hangs in each of connect, headers and body (returns at once; a counter proves no callback after destroy). `tests/manual/serve-fixtures.ps1` for the TESTING.md items the loopback cannot stage (HTTPS, a name that does not resolve, real remote servers). As built: as above, except that the plan's "local-file backend" is not a fetch backend: step 3 reads a local playlist file itself and takes the fetch functions through a table it can stub. `test-fetch` (about 8 s) covers 200 with and without a length, a body of NUL-led bytes, 5 redirects and a sixth, 404, 429 and 503, gzip at and over a decompressed cap smaller than the compressed body is long, a short body, prefix reads, the deadline, the stop event during headers and during the body, closing a 50 MB media response right after its headers, a bad URL and a refused port, and no WinHTTP callback after `pl_fetch_close` (V21 in part; HTTPS and name resolution are manual, `tests/manual/serve-fixtures.ps1`).
   3. `providers/provider-list.c` with a fetch stub: one provider for a local playlist file (re-read per D-12 b) and every http(s) row; classification steps (3) and (4); one fetch in flight and coalesced refreshes; last good list kept with `stale` and the row error (R-REM-4, R-BEH-3); the interval applied in place; filter, sort and mode through the folder code (R-REM-7) except for a row that resolves to one direct entry or one HLS stream; status messages for every fetch result. ctest `test-provider-list` drives it through the stub and a fake clock. As built: the folder provider's publishing (display sort, mode, the lock and its held changes, publish only what changed) moved unchanged into `providers/publication.c`, which both providers call, so lists publish exactly as folders do (R-REM-7); `provider.c` starts the folder or the list provider by row kind (`PL_ROW_PLAYLIST`, `PL_ROW_REMOTE` added to `core/row-kind.h`, not yet returned by classification); `pl_container_options` gained `remote_refresh_s` (0 reads as 300 until step 4 sets it). Decisions made here: a remote row whose first response is media is played directly and never fetched again (Refresh does nothing), an HLS row only on Refresh, both from the row's own URL rather than the final one; a sniffed list whose body filled the 64 KB sniff is fetched once more in full; a list URL that later answers with `text/html` is an error that keeps the last good list, not a list of links; feeds and web pages are row errors until Phase 3b and 3c; a local playlist read again only when its size or time changed. `test-provider-list` (about 23 s): local M3U and PLS files edited, deleted and restored; a local HLS file edited into a list; a file caught empty while saved (kept for one read); the D-12 a filter; local keys folded; the R-DIR-10 notes; a remote list against its final URL; 429 keeping the last good list; the interval changed in place; one fetch in flight with ten requests coalesced into one more; the lock, and the lock after a list that was down at start (the first good list is shown, not held); a list address that turns into media (an error, never read); classification by media, PLS and HLS types, by sniffing, and as feed, web page, unknown type and unresolved name; destroy during a hanging fetch. The runtime harness could not be run for this step: on 2026-10-27 the portable OBS played nothing (media time stuck at 40 ms in every check) on the pushed step 2 build as well, so the machine, not the change, is the cause; run it again at the PC.
   4. Source integration: `row-kind.c` gains `PL_ROW_PLAYLIST` (rule 2 and URL rule 2) and `PL_ROW_REMOTE` (an http(s) URL that rules 1 and 2 leave undecided); `row_kinds` saves "playlist" and "url"; the registry creates list providers like folder ones; entries carrying a URL load with `is_local_file` false and the long startup window (R-BEH-5); the Browse dialog's playlist-file group (R-UP-10); `remote_refresh_s` in the options group (section 3.4); the status block lines; every new label in en-US.ini (locale-key ctest). The runtime harness gains a local M3U, a local PLS and a direct URL row served by a loopback listener inside the harness runner. As built: classification as above (`core/row-kind.c`, with `test-row-kind` cases for every URL and playlist rule); a row's kind is kept with it and with its provider registration, so a row whose kind changes gets a new provider, and include-subfolders re-creates folder providers only; playlist and remote rows are container rows like folders (their items come from their provider), so playback, navigation, resume, Select File and the status block treat them as folders do; the status line names them "playlist" and "web address"; Select File shows an entry's own title after its location; `remote_refresh_s` (30-86400 s, default 300) sits under the folder check in the options group; the Browse dialog has a Playlists group; the folder check and lock tooltips mention playlists. Not done as planned: `row_kinds` still saves only folder kinds, because playlist and URL rows are classified from the text alone (no disk or network question), so a saved kind would add nothing; the runtime harness checks for playlist rows wait for step 5, as the portable OBS here played nothing on 2026-10-27 and 28 (media time stuck at 40 ms on every build).
   5. TESTING.md Phase 3a (the 3a items of the list below), an acceptance script like `phase2-acceptance.lua` for the parts that can run unattended, and the version bump to 0.4.0. As built (2026-10-28): the TESTING.md Phase 3a section (3.1-3.17) is written, every item pending; the acceptance script and the bump to 0.4.0 wait for the operator, as nothing of Phase 3a has run inside OBS yet (the portable OBS here played nothing on 2026-10-27 and 28).
      Part 2 plan (proposed 2026-10-28, waiting for the operator): `tests/obs/phase3a-acceptance.lua`, run as `run-harness.ps1 -Script phase3a-acceptance.lua -TimeoutSeconds 900` (about 8 min), covering every TESTING.md 3a item that needs no internet, no certificate and no eyes. The stuck playback of 2026-10-27/28 was Studio Mode left on in the shared portable OBS (9a0a1e8), so the harness and the Phase 2 acceptance pass again (117 and 38).
      - Servers. The runner copies `tests/fixtures/playlists` into a temporary server root (never the repo's copy) and adds generated lists that name the three harness files: `local.m3u` with relative names and one `#EXTINF` title, `order.pls` with File2 before File1, and `vlc-local.m3u` with `file:///` lines. It starts `serve-fixtures.ps1` twice, as two child PowerShell processes with `-File` (no `-ExecutionPolicy` change): a list server and a media server, on free ports. The script answers one request at a time, so a media stream or `/hang` on one server cannot block the other. The runner passes their addresses and the root to the script, then stops both servers and removes the root in its `finally`.
      - `serve-fixtures.ps1` gains `-Root` (serve from that folder; the default stays `tests/fixtures/playlists`) and `-Log <file>`, one line per request: time, path, User-Agent, and bytes sent before the client closed. It also gains three routes:
        - `/media/<n>`: harness file n, streamed with `video/mp4` from a URL without an extension.
        - `/served.m3u`: names `/media/1..3` on the media server.
        - `/feed`: a two-item RSS document served as `application/rss+xml`.
        Manual use is unchanged.
      - Checks (TESTING.md numbers):
        - 3.1: a local `.m3u` lists 3 files in list order and plays them; Select File shows the title; date sort says "no dates; list order".
        - 3.2: a line added to the `.m3u` while it plays joins within the folder check, and the playing item's media time keeps rising (no restart).
        - 3.3: the file is deleted, the row keeps its list and shows "playlist file not found", and it recovers when the file is restored.
        - 3.4: the `.pls` lists entries in File order, and the `file:///` list plays the same files.
        - 3.5: the fixture `vlc.m3u` from the server lists 1 file and "2 lines could not be used".
        - 3.6: `/extensionless-m3u` and `/extensionless-pls` are "web address" rows, read as M3U and PLS.
        - 3.7: `/media/2` plays. The media server's log shows exactly one request from `obs-playlister`, cut off after less than 1 MB, then the child's own requests.
        - 3.9 (local stand-in): `/feed` says feeds come in a later version.
        - 3.10: `http://127.0.0.1:1/` "could not be reached"; `http://playlister-acceptance.invalid/` "server name could not be found"; `/status/429` shows HTTP 429; `/html` shows "a web page". A 429 after a good fetch keeps the last list (the runner switches a served list to 429 through a marker file the server reads).
        - 3.11: `/gzip-at-cap` loads; `/gzip-over-cap` shows "over 16 MB".
        - 3.12: `/redirect/5` loads and `/redirect/6` shows "too many redirects".
        - 3.14: "Check web lists every" is set to 30 s on `/served.m3u`. The script edits the file in the server root, and the change shows within 35 s; the interval change does not restart playback.
        - 3.15: with Lock list at start on a playlist row, an edit shows "1 change waiting" until Apply waiting changes now.
        - 3.13: run last. `/hang` shows "timed out" after 55-70 s. A second `/hang` source is removed after 5 s; the removal call returns within 1 s, and the next graphics tick comes within 1 s.
        - The memory-leak count must be 0, as in the other scripts.
      - Left manual, and TESTING.md says why:
        - 3.8: needs a live HLS and a radio stream on the internet.
        - 3.9's real podcast feed.
        - 3.16: needs a real HTTPS server and a bad certificate.
        - 3.17: the Browse dialog needs eyes.
        These are 4 of the 17 items.
      - Done when: three runs in a row pass, plus two mutation checks:
        - Classification sends media URLs to the list fetch: 3.7 fails.
        - The last good list is dropped on an error: 3.10's 429 check fails.
        Then Sonnet QA, one commit, one push, the TESTING.md results table, and the 3a items marked passed. The 0.4.0 bump stays the operator's call.
      As built (2026-10-28, approved by the operator): as planned, with these differences:
      - `/media/<n>` sends its body in the background and answers byte ranges, so the player can make a second connection while the first is open.
      - The feed is a `.rss` file in the root, served by `/fixtures/`, and the 429 comes from a `<name>.status` file read by a new `/switchable/<name>` route.
      - 3.13 expects about 30 s, not 60: a server that takes the request and never answers meets the 30 s receive timeout first. TESTING.md was wrong.
      - The served list is `/switchable/served.m3u`; no `/served.m3u` or `/feed` route was built.
      - The server logs every request when it starts, and a media body again when it ends with the bytes read for it, so 3.7 does not depend on when the player closes a connection.
      - The runner fails the run unless OBS reports 0 memory leaks.
      - Result: 40 passed, three runs in a row; each mutation check fails its item (3 and 4 checks).
      Version 0.4.0 (operator decision, 2026-10-28): bumped after the acceptance script passed (0baf504), with TESTING.md 3.8, 3.16, 3.17 and 3.9's public feed still manual and pending.
3b. Feeds. `core/date.c` (RFC 822/2822 with named zones and numeric offsets, ISO 8601, invalid -> dateless), `core/xml-reader.h` over the D-4 parser in `third_party/` (+ `third_party/.clang-format` with `DisableFormat: true`, + `.gitignore` allowlist, R-STD-8), `parse-feed.c` (RSS 2.0 + Atom, enclosures, guid/id keys with occurrences, the R-REM-2 filter rule, mixed dated and dateless items) dispatched from `provider-list.c`.
3c. HTTP index. `parse-http-index.c` (href HTML-entity decoding, percent-decoded display names) with fixtures for Apache, nginx autoindex, IIS and Python `http.server`; dateless (R-DIR-10); dispatched from `provider-list.c`.
TESTING.md Phase 3: a local M3U, an M3U served by `serve-fixtures.ps1`, an extensionless M3U and PLS URL identified by Content-Type, a direct MP4 URL (must play without being downloaded first), a live stream URL, an HLS URL, a public podcast RSS, an nginx-style index, an unreachable URL, a hostname that does not resolve, a 429 response (last-good kept, error shown), a URL that returns HTML that is not an index, a gzip response at and over the size cap, a redirect chain, the 60 s overall deadline, removing the source while a fetch hangs in each of resolve, headers and body (must return at once, and no callback afterwards).

Acceptance per increment: its parsers and helpers are covered by `ctest`; its TESTING.md items pass; no new DLLs ship.

### 0.4.1 -- a source keeps its size while it is not playing (R-UP-81, R-BEH-7)

Found 2026-10-28: a second Playlister added in a scene that is not live (another scene, the Studio Mode preview) is a tiny box at the top left until it plays, and Play Next does not wake it. Approved by the operator on 2026-10-28 ("do all the fixes without me"); the version bump stays the operator's call. Each step ends with the full `ctest`, the Sonnet QA (R-STD-9), one commit and one push (R-STD-4/5).

1. Find why Play Next did nothing. In the spike, `obs_source_media_next` on a source in a scene that was not live left it at state none; the operator saw Next wake one. Log the player's load requests and `video_tick` for that source, and read whether OBS ticks a source that is not shown. Record the answer in R-UP-81. No code change; if Next is a separate defect, it gets its own R-UP number and a plan line here before it is touched. As built: not a separate defect. The source loads the next file, but OBS's media source starts a file only once its source is live (`restart_on_activate`, set by upstream and needed by the visibility behaviors), so nothing decodes and there is no size; R-UP-81 records it, and R-BEH-7 covers what the operator saw.
2. The size rule, as a pure function: `core/source-size.c` (`pl_source_size(child_w, child_h, last_w, last_h, canvas_w, canvas_h, has_rows)`), ctest `test-source-size`: a playing child wins; 0x0 child with a kept size gives the kept size; never played with rows gives the canvas; no rows gives 0x0; a child of one dimension 0 counts as no size; a later item of another size replaces the kept one.
3. Source integration: two atomics in the source for the kept size, set from `get_width`/`get_height` whenever the child has a size (no list lock, R-UP-72); `get_width`/`get_height` call the rule; `has_rows` read through an atomic count kept by `update`; `save` writes `last_width`/`last_height` (inside the R-UP-80 guard, so an early save does not write 0 over a saved size) and `create` reads them. The settings table gains the two keys. Nothing changes for a source that plays. As built: the kept size is one atomic holding width << 16 | height, so a reader never sees half of one size and half of another, and the rule takes `struct pl_size` arguments; a saved size outside 1..16384 is ignored; `save` writes the keys only for a size the child has had, after the R-UP-80 early return. A list emptied after the source played keeps reporting the kept size, and a folder row that is still empty counts as a row (the canvas size), both as R-BEH-7 orders.
4. Tests in OBS: `tests/obs/playlister-harness.lua` gains checks, taken from the spike:
   - a source made in a scene that is not live reports the canvas size;
   - a source that played, then is hidden (Stop/restart), keeps the size it had;
   - a source made from settings holding `last_width`/`last_height`, in a scene that is not live, reports that size;
   - an empty source reports 0x0.
   Mutation check: with the rule bypassed (child size only), the first three fail. TESTING.md gains item 3.18 (manual): in Studio Mode, add a second Playlister to the preview scene; its box is the video's size (or the canvas size before it ever played) and can be moved and resized; after a transition it plays in that box. As built: as planned, plus a stopped still (smaller than the canvas, so its kept size cannot be the canvas fallback) and save (the size written is the one the source reports). 123 checks pass; the mutation fails 5 (the hidden source, the stopped still, save, the canvas and the saved size). The spike was never committed.
5. Version 0.4.1, README status line, TESTING harness row, tag and draft release, each on the operator's word as for 0.4.0.

Not in this fix: drawing a frame in a scene that is not live. That would start a decoder for every source outside the live scene; if wanted later, it is a setting of its own with its own plan.

### Linux port, 0.5.0 (approved 2026-10-31; REQUIREMENTS section 2a, D-13)

Why: Arch and other Linux users ask for a playlist source they can build (upstream issue 28), and a plugin that runs where Media Playlist Source runs is easier to offer upstream (the operator wants to offer the work upstream once it is done). Windows-only code today: `providers/provider-folder-win.c` (1161 lines), `providers/fetch-winhttp.c` (489), `providers/fold-key-win.c` (59), the Win32 threads and events in `providers/provider-list.c`, `_strnicmp` in `core/row-kind.c`, and `windows.h` in the tests (crash-dialog setup; `test-fetch`, `test-provider-folder` and `test-provider-list` use Win32 for real). `core/`, `obs/`, `provider.c` and `publication.c` are already portable.

Order (operator decision 2026-10-31, after step 1): step 5 (build and CI, with the POSIX halves of step 1) runs right after step 2, so steps 3 and 4 are compiled and tested on Linux as they are written; until step 3 lands, a folder row on Linux is a row error ("folders are not supported on Linux yet") and a web row likewise until step 4. Order of work: 1, 2, 5, 3, 4, 6, 7.

Each step ends with the full `ctest` on Windows (and on Linux in CI once step 5 is in), the Sonnet QA (R-STD-9), one commit and one push (R-STD-4/5). Steps 1 and 2 change no behavior; after each, the Windows runtime harness (123) and both acceptance scripts (38, 41) must pass unchanged, as they are the proof of that.

1. Groundwork, no behavior change. `_strnicmp` becomes libobs `astrcmpi_n`. The tests' crash-dialog setup moves into one `tests/test-common.h`, Windows-only inside. `fold-key-win.h` becomes `providers/fold-key.h` with `fold-key-win.c` and `fold-key-linux.c` (R-LNX-5). `providers/worker.h`: a thread with the 256 KB stack, a stop signal, a wake signal and a timed wait for both, as `worker-win.c` (today's `CreateThread` and events) and `worker-posix.c` (libobs pthread and `os_event_t`, R-LNX-7); `provider-list.c` uses it and loses `windows.h`, and the fetch stop signal becomes that layer's handle instead of a Win32 `HANDLE`. Local playlist reads in `provider-list.c` go through a `read_file` in the same small OS layer (Win32 `CreateFileW` today). As built: the OS layer is one header, `providers/os.h` (stop and wake signals, `pl_wait`, a worker thread with the 256 KB stack whose join cancels a stuck call every 100 ms on Windows, the wall clock, an error-code formatter, and reading one small file), with `providers/os-win.c` holding the Win32 calls `provider-list.c` made before; the fetch stop is a `struct pl_stop *`, and the WinHTTP codes behind a network error are sorted into `enum pl_fetch_failure` by the backend, so the list provider names no WinHTTP code and every row message is unchanged; `PL_ACCESS_DENIED_TEXT` keeps the R-PLAT-10 wording on Windows. Every `_strnicmp` in `core/` and `provider-list.c` is libobs `astrcmpi_n` (ASCII, as before). The POSIX halves (`os-posix.c`, `fold-key-linux.c`) are written with the first Linux build (step 5), as nothing here can compile them; the folder provider keeps its own Win32 threads until step 2. Proven unchanged on Windows: ctest 25, harness 123, Phase 2 acceptance 38, Phase 3a acceptance 41.
2. Split the folder provider, no behavior change. `providers/provider-folder.c` keeps everything that is not an OS call: the worker loop, feeding the watch machine and the gate, rename pairing and carrying, collecting entries, status and publication (about two thirds of today's file). `providers/folder-os.h` is what it asks the OS for: open the root, list it (files with relative path, size, write time, hidden/skip/cloud flags, plus skipped links and denied subfolders), sample one file, probe one file, arm the watch, wait for watch events or stop or a deadline (changes, paired renames, overflow, lost, access denied), cancel and close. `providers/folder-os-win.c` is today's Win32 code moved behind it. `test-provider-folder` keeps running against the real Win32 layer and gains nothing yet. As built: as planned. The listing reports each file that is not hidden to a sink (relative path, name, size, write time, cloud flag) and each skipped subfolder; the provider applies the always-skip list, the filter and the ordinals as before. The watch reports one of: changes (paired renames given to a callback, with '/' between folders), overflow, cancelled by someone else, lost, or access denied with the folder still there (the handle is then closed, as before). `renamed_from` lives in `folder-os-win.c`; `pl_folder_is_directory` moved there too. `pl_utc_now_ms` now uses `GetSystemTimePreciseAsFileTime`, which the folder provider used, for both providers. Proven unchanged on Windows by the same runs as step 1.
3. `providers/folder-os-linux.c` (R-LNX-3, R-LNX-4): listing, inotify watches added and removed as subfolders come and go (subfolders on), the eventfd stop, read-lease probe with its fallback, `statfs` check for network file systems, `st_mtim` times. `test-provider-folder` gets a POSIX build of its file helpers (create, append while open for write, rename, delete, chmod 000 for access denied) and runs the same cases on Linux, plus: a lease-less file admitted on stability alone; inotify overflow forced with a small `max_queued_events` is not possible without root, so overflow is driven through the OS layer's test hook instead. As built: the listing, probe and watch are in `folder-os-linux.c` as R-LNX-3 and R-LNX-4 say. The lease asks for SIGURG instead of the default SIGIO, which would end OBS if a writer opened the file while the lease is held (found by the Sonnet QA). A folder created, moved or removed below the root makes the next arm watch the tree again; a folder already watched under another path (a bind mount) is not entered again. `test-provider-folder` now builds on both platforms through per-platform helpers (hidden means a dot name on Linux, a symbolic link stands in for the junction, expected keys are folded per platform with `K()`); the admin-share case stays Windows-only. No overflow test hook was added: the overflow path is shared code already covered on Windows, and Linux only maps `IN_Q_OVERFLOW` to it.
4. `providers/fetch-curl.c` (R-LNX-6) behind the existing `fetch.h`. `test-fetch`'s loopback server gets a POSIX socket build (the server is test code; a few lines of `#ifdef` in the test only) and runs the same cases; the Windows-only facts in it (WinHTTP removing `Content-Length` after decompression) become per-platform expectations where libcurl differs. HTTPS and name resolution stay manual, as on Windows. As built: `providers/fetch-curl.c` drives one easy handle through a multi handle on the worker; `curl_multi_poll` also waits on the stop descriptor. The headers phase ends at the final response's headers (tracked in the header callback) or at the first body bytes (the transfer is paused); reading resumes it, and the cap or prefix may already be reached as the held bytes are handed over. A decompressed body reports no length and no encoding, as WinHTTP does; a URL without a scheme is refused, as WinHTTP refuses it; a proxy's CONNECT answer is not taken for the response. `test-fetch` (its loopback server now on POSIX sockets and libobs threads) and `test-provider-list` build on both platforms; the ftp case checks the sorted failure instead of a WinHTTP code. Found here and added as R-LNX-10 (approved by the operator on 2026-10-31): local playlists on Linux follow POSIX path rules, picked by the list's own path. `fetch-none.c` is gone.
5. Build and CI (R-LNX-9). `CMakeLists.txt` picks `*-win.c` or `*-linux.c` and links `winhttp` or `CURL::libcurl`; the tests' PATH setup is Windows-only, Linux finds libobs through its rpath. `build-project.yaml`: the Ubuntu job re-enabled with `ctest`; a new `archlinux` container job (`pacman -S --needed base-devel cmake ninja obs-studio curl`, configure against the system libobs, build, `ctest`). `push.yaml`: release rows for `ubuntu-24.04-x86_64` (`.deb`, `.ddeb`) and `sources` (`.tar.xz`). clang-format and gersemi as always. As built (run before steps 3 and 4, see Order): `providers/os-posix.c` (eventfd signals that a wait can poll with other descriptors, worker threads with the 256 KB stack whose join logs once after 5 s, R-LNX-7) and `fold-key-linux.c`; until steps 3 and 4, `folder-os-linux.c` cannot open a folder (its log line says folders are not supported on Linux yet; `pl_folder_is_directory` is real) and `fetch-none.c` fails every fetch as a network error. `playlister-source.c` uses `localtime_r` off Windows. The four tests that drive Win32 directly (`test-fold-key`, `test-provider-folder`, `test-provider-list`, `test-fetch`) stay Windows-only until steps 3 and 4 port them. The tests' PATH setup also runs on Linux, where it only prepends the system libobs folder and is harmless. The Ubuntu job runs `ctest` on `build_x86_64`; the Arch job builds in an `archlinux` container with warnings as errors. The `push.yaml` release rows wait for step 7, as a Linux package without folders or web rows is not worth releasing.
6. Runtime tests on Linux. `tests/obs/run-harness.sh`: the bash twin of `run-harness.ps1` (fresh OBS config dir per run, plugin copied into it, Studio Mode forced off, `xvfb-run` when there is no display), driving the same Lua scripts; checks that only mean something on Windows (UNC rows, cloud placeholders, paths over 260 characters) are skipped by platform with a log line, not deleted. Tried in CI first (V25); if OBS will not render under Xvfb there, the harness runs on the D-13 d test machine. As built (2026-11-01): `tests/obs/run-harness.sh` gives OBS a configuration of its own under `XDG_CONFIG_HOME`, makes three videos with ffmpeg, starts Xvfb when there is no display and stops OBS with SIGINT; the Lua script folds its expected keys per platform (`K()`). It passed 124 of 124 in OBS 32.2.0 on Ubuntu 24.04 (a RunPod CPU pod, Mesa software OpenGL), 0 memory leaks. The CI job `ubuntu-obs-harness` runs it on every push; it passed there on its first run (41258893885, V25), so it now fails the run on a failure. The Phase 2 and Phase 3a acceptance scripts stay Windows-only (their runners use PowerShell servers, icacls and the OTR renders).
7. Docs and release. README: Linux install (the release checklist: bump the version in `buildspec.json`, tag without a "v", publish, then set `sha256sums` in `packaging/arch/PKGBUILD` to the tag tarball's checksum) (Ubuntu `.deb`; Arch build steps; `packaging/arch/PKGBUILD` that builds from the release tarball), what differs on Linux (no cloud placeholders, case-sensitive names, the network-folder note). TESTING.md: a Linux section (L.1 onward) for the manual items: Properties and Browse dialogs, a folder on ext4 and on a CIFS mount, a file copied in while playing, hardware decoding on/off, an HTTPS playlist. Version bump, tag and release on the operator's word.

Not in this port: macOS (the split in steps 1-2 makes it a later addition of `*-mac.c` files); the operator wants it after this port and the speed and control updates (2026-10-31), Flatpak, publishing to the AUR, ARM Linux. Update 2026-11-16: the macOS port came as REQUIREMENTS section 2b (`folder-os-mac.c`, `fold-key-mac.c`, `os-posix.c` shared with Linux, the macOS CI job with `ctest` and the `macos-universal` release row).

Size: about as large as Phase 3a. Steps 1 and 2 are the risky ones for Windows users, which is why they come first, change nothing a user can see, and are proven by the existing harness.

### Translations, 0.5.1 (approved 2026-11-01; REQUIREMENTS section 11a, D-14)

Why: the widest language coverage for the UI (operator, 2026-11-01). Eleven languages: Simplified Chinese, Spanish,
Brazilian Portuguese, Russian, Japanese, German, French, Korean, Traditional Chinese, Turkish and Dutch (Dutch added by
the operator on 2026-11-01, before the demo reel v2). Each step ends with the
full `ctest` on Windows (and Linux in CI), the runtime harness, the Sonnet QA (R-STD-9; started as soon as the step's
code is written), one commit and one push.

1. The text hook (R-I18N-1, R-I18N-2). `core/text.h` and `core/text.c`: `pl_text(key, english)` returns the text the
   plugin set for the key or else the English given; `pl_text_set_lookup(fn)` is called once by `plugin-main.c` with a
   function around `obs_module_text`, and never by the tests; `pl_text_fill(text, args, count)` replaces `%1`..`%9`
   with the values given and leaves a placeholder without a value empty. Every user-visible message in `providers/`
   (`provider-list.c`, `provider-folder.c`, `folder-os-linux.c`'s network-folder note, `PL_ACCESS_DENIED_TEXT`, the
   cloud-only count) and the three English strings left in `playlister-source.c` ("Play Selected File", the Current
   File help, the speed warning's key) go through it, with keys in `en-US.ini`. The English text does not change, so
   the harness and the acceptance scripts pass unchanged. `check-locale-keys.cmake` also finds `pl_text("Key", ...)`.
   ctest `test-text`: lookup and fallback, placeholders (missing, repeated, out of order, `%10` not taken for `%1`). As built: `pl_text` treats a key OBS gives back unchanged (`obs_module_text` returns the key itself when the locale lacks it) as missing; 36 keys added to `en-US.ini` (121 in all); the access-denied texts keep one key per platform wording (R-PLAT-10, R-LNX-4) through macros in `os.h`, which the key scan cannot see and which are in `en-US.ini` by hand; `%10` reads as `%1` followed by "0". The harness (124) and the Phase 3a acceptance (41) pass unchanged, so every English message is as before.
2. The translation check (R-I18N-4): `tests/check-locale-files.cmake`, run with `cmake -P`: every `*.ini` beside
   `en-US.ini` has exactly its keys, the same placeholders per key, valid UTF-8 without BOM; a negative case proves it
   fails on a missing key and on a lost placeholder. As built: OBS's own parsing rules (`#` comments, `key = "text"`, `\"` inside the text); a repeated key, a quote that is not escaped and a file not named like `de-DE.ini` also fail; exact UTF-8 ranges (no overlong forms, surrogates or code points past U+10FFFF); `REQUIRED_LOCALES` names the files that must exist (set in step 3). A clean fixture with awkward characters must pass, and eight negative cases must each be caught; the file with a BOM and an invalid byte is written at test time, so none is stored (R-STD-1).
3. The ten files (R-I18N-3). Claude drafts each from `en-US.ini`, keeping "Playlister", OBS's own terms as OBS's
   translations use them (Properties, Studio Mode, Media Source), and placeholders. Gemini (agy, Gemini 4 Argon High,
   read-only) then reviews each draft against the English and lists errors and awkward wording; Claude takes what holds
   and records what it did not take. No AI labels in the files or README (owner, 2026-11-30);
   README says how to report a problem.
   As built: strings whose English matches OBS's own en-US text word for word start from OBS's official translations
   (22 to 25 per file); Claude drafted the rest; Gemini's review gave 152 corrections across the ten files and all were
   taken, including some to OBS's own strings, so where they differ Gemini's wording wins. A Sonnet 5.5 review then
   fixed four small slips (two copied from OBS's files). Each file has a one-line header; README has a Languages
   section. Dutch (`nl-NL`), the eleventh, added the same way on 2026-11-01 (operator, before the demo reel v2): 22
   strings start from OBS's Dutch (its "Netwerk Caching" written as one word, a stray space dropped); loanwords Dutch
   VJs use (playlist, download) kept; Gemini's review gave six points, five taken, and the OneDrive label follows
   Microsoft's Dutch Windows wording ("Altijd op dit apparaat houden") instead of Gemini's.
4. Checks and release: in OBS, set the language to German and to Japanese (Settings > General > Language, restart) and
   read Properties and the status block (TESTING.md item, and a harness check that the version line is translated when
   a locale other than English is loaded, if the harness can set OBS's language); README; version 0.5.1 on the
   operator's word.
   As built: `tests/obs/locale-check.lua` and a `-Language` option in `run-harness.ps1` (sets user.ini [General]
   Language for one run and restores it; the script reads its expected texts from the language file, as Lua's getenv on
   Windows garbles non-ASCII). It checks the Play Selected File label, the row kind and the provider's not-found message
   in the status block, and the version line. German and Japanese pass in OBS 33.0.0 (TESTING.md T.1, T.2); the English
   harness still passes 124 of 124. Version 0.5.1 waits for the operator's word.

Not in this step: translating log lines, the installer's own pages, or README.

### Ease of use, 0.5.1 (2026-11-10 review; REQUIREMENTS section 11b)

Why: an ease-of-use review on 2026-11-10 found that a new user meets a silent, empty window, that Status and Current
File look current when they are not, and that some labels use "N" as a placeholder or name things that do not exist.
Text and small code only: no default, behavior or order of controls changes. One step; it ends with the full `ctest`.
The runtime harness is not run in this step, as it installs into the operator's running OBS; its expected texts are
updated, and CI's Linux harness runs them on the next push.

1. REQUIREMENTS section 11b (R-UX-1 to R-UX-9) and this section, before the code.
2. `en-US.ini`: new keys `Description`, `RestartBehavior.Tooltip`, `RefreshHint`, `HotkeysHint`,
   `RowStatus.EmptyList`, `RowStatus.FailedNoStart`, `RowStatus.FailedTimeout`; new wording for `SelectFileStale`,
   `CurrentFileName.Help`, `RefreshFilename`, `SpeedWarning`, `RowStatus.AllFailed`, the three `RestartBehavior`
   texts, `FolderOptions`, `ContainerMode.NewestN`, `NewestCount`, `FolderCheckEnabled`, `FolderCheckInterval`,
   `RemoteRefresh`, `LockListAtStart`, `LockListAtStart.Tooltip`, `ApplyWaitingChanges.Tooltip`; `RowStatus.Failed`
   removed (no use left). Settings keys do not change, so saved sources and scene collections are unaffected.
3. `playlister-source.c`: the empty-list line in `build_status_block` (R-UX-1); a failure mark keeps whether the entry
   ended or ran out of time (`struct failure_mark` in `playlister-source.h`; `skip_failed_load` already knows), and
   `row_status` shows it (R-UX-4); the Refresh hint under the Refresh button and the hotkeys line above the version
   line (info texts with names of their own, as OBS refuses a second property named ""); the restart tooltip.
   `plugin-main.c`: `obs_module_description` from the locale (R-UX-9); `manifest.json.in` the same English.
4. The eleven translations: every new or changed key, in each file's own form of address and punctuation; a second
   look by agy (Gemini 4 Argon, read-only), its corrections taken where they hold.
   As built: agy's first pass answered OK for all eleven files; a stricter second pass, which had to quote what it
   read, gave 24 corrections in ten languages (none in German). 20 were taken as given and 4 adjusted: Korean
   HotkeysHint without a doubled particle, Turkish CurrentFile keeping "yeniden" (again), and both Chinese
   LockListAtStart labels saying "defer applying changes" (暂缓应用更改, 暫緩套用變更) rather than agy's "defer changes".
   One change of Claude's own: pt-BR CurrentFileName.Help says "sendo reproduzido" instead of "tocando". ja-JP,
   ko-KR, zh-CN and zh-TW keep their RemoteRefresh text, which already says "time between web list checks".
5. `tests/obs/playlister-harness.lua`: the expected stale-choice, failed-row and all-failed texts. Both failing rows
   there end at once (a missing file and a file that is no media), so they read "it did not start".
6. README (Quick start first; Status lines, Options, Hotkeys; the live-change sentence corrected), `CHANGELOG.md` with
   the README's version history and an Unreleased section (allowlisted in `.gitignore`), TESTING.md items U.1-U.4.
7. `ctest`, clang-format 17.0.3 on the changed C files, `git diff --check`, line endings kept per file. The Sonnet QA
   (R-STD-9) runs before the commit.

Left for the operator (the review's proposals; each moves controls, removes one, or changes behavior):
- Put Playlist and Status first in Properties, above Loop Playlist, and the playback options last (review item 1).
- Put Current File and Refresh directly under Status (item 2).
- Put Speed and hardware decoding next to each other, with the warning line above them (item 3).
- Name each row in its status line ("3: intro.mp4 - could not be played", "1: Clips (folder) - 12 files"), add a first
  line "Playing: %1", "Paused: %1" or "Stopped", and then drop Current File (item 5). This changes the R-LIST-5 line
  format that the OBS test scripts check word for word, and it only simplifies the window once Current File goes.
- Whether hotkeys should also work while the source is hidden under "Always play even when not visible" (item 7,
  R-UP-42).
- Move Still image duration out of the folder group, next to Speed, as it also times stills in plain file rows
  (item 8).
- Not taken as findings by the review, noted for later: Play Selected File does nothing and says nothing with No File
  Selected, an empty folder row or a file still being written; five unused upstream strings in the locale files
  (`NetworkCaching`, `AudioTrack`, `SubtitleEnabled`, `SubtitleTrack`, `VoskFilter`); "Select File", "Current File"
  and "Play Selected File" say "File" although an item can be a web address.

### Phase 4 -- VJ modes (boundary only)

Nothing is built. The only commitment is R-VJ-2: everything that touches the child source lives in `player.c` and its thread (Phase 2 steps 1.2 and 6), and providers never know how entries are shown.

## 5. Test strategy summary (R-TST)

- Unit (CTest, headless, libobs util only): every `core/` module, with fixtures as files under `tests/fixtures/`, including malformed inputs for each parser. Async behavior is tested through its pure parts: merge, keys, folder state machines and the command queue with injected events and clocks; fetch is a stub.
- Locale keys: `tests/check-locale-keys.cmake` via `cmake -P`, with a negative case.
- Shuffler: `test-shuffler` wraps `shuffler.c` and links libobs like every other test (D-8); it is shown to fail on a deliberately broken assert once.
- Integration (manual, TESTING.md): anything that needs libobs, the child source, real file system events or a network. Each item names its expected log line (R-TST-6).
- Run after every code change: `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --no-tests=error`. CI runs the same on Windows.

## 6. Repo hygiene per change (R-STD)

- After coding, before commit: `ctest` green, then post-code QA by a Claude Sonnet 5.5 agent (R-STD-9) on the step's diff with the R-IDs it claims; confirmed findings fixed, `ctest` re-run, QA outcome noted in the commit message.
- Before commit: no BOM, no zero-byte file, banned word absent, clang-format 17.0.3 applied if installed, new top-level paths allowlisted in `.gitignore`.
- Push: exactly one `git push origin main`. On failure, hand over:
  ```
  cd "C:\Users\jeffr\Documents\obs-playlister"
  git status
  git push origin main
  ```
- After push: `git rev-parse HEAD` equals `git rev-parse origin/main`; BOM and zero-byte scans clean.

## 7. Order of work

Phase 1 is one commit series on `main` (called `master` until 2026-11-11; personal fork, no PR flow). Phases 2 and 3 each start with a REQUIREMENTS.md check (R-STD-6) and end with a version bump (0.3.0 after Phase 2; 0.4.0 after 3a; 0.5.0 after the Linux port (D-13); 0.6.0, 0.7.0 after 3b, 3c). Nothing in Phase 2 starts until the Phase 1 acceptance list is green on OBS 33.0.0. (Waived by the operator on 2026-10-24: Phase 2 started with only TESTING.md 1.1 and the packaging checks done; the remaining Phase 1 items run on Phase 2 builds.) (Operator decision on 2026-10-25: the plugin is called "Playlister" from 0.3.1, as the OBS Project's branding policy does not allow "OBS" in any plugin's name; identifiers stay, D-3.) (Operator decision on 2026-10-25: 0.3.0 was bumped with the Phase 2 manual checks and the remaining Phase 1 items still to run; TESTING.md marks them pending.) (Operator decision on 2026-10-28: 0.4.0 was bumped after the Phase 3a acceptance script passed, with the manual Phase 3a items 3.8, 3.16, 3.17 and a public feed for 3.9 still to run, and the Phase 1 and 2 manual items still pending.) (Operator decision on 2026-11-01: 0.5.0 was bumped after the Linux runtime harness passed in OBS on Ubuntu, with the Linux manual items and all earlier manual items still pending; it includes the 0.4.1 size fix, which was never released on its own.) Decisions are needed at the first phase that depends on them (REQUIREMENTS section 14).

## 8. Verify-at-build checklist

Each item names the phase, the check, and the expected result. Anything that cannot be staged on this machine is recorded in TESTING.md as a residual risk, not marked verified.

| # | Phase | Check | Expected |
|---|-------|-------|----------|
| V1 | 1 | libobs 33 and `obs-frontend-api` build with MSVC 14.44 + SDK 26100 (R1) | `.deps` holds `obs.dll` and `lib/cmake/libobs/`; otherwise stop at decision R1 |
| V2 | 1 | `.deps/obs-studio-33.0.0/build_x64/CMakeCache.txt` after the first configure | `ENABLE_PLUGINS:BOOL=OFF`, `ENABLE_FRONTEND:BOOL=OFF`, `ENABLE_SCRIPTING:BOOL=OFF`, `CMAKE_PREFIX_PATH` without quote characters, `CMAKE_SYSTEM_VERSION` without a `-D` inside |
| V3 | 1 | SHA-256 of `33.0.0.zip` from two downloads | identical; pinned in buildspec.json |
| V4 | 1 | `dumpbin /dependents` on `.deps/.../obs.dll`; run `ctest` from a shell with a minimal PATH | every dependency is in the test's PATH list; `test-shuffler` passes without an installed OBS on PATH |
| V5 | 1 | one temporary failing assert in `test-shuffler` | ctest reports Failed, non-zero exit, no dialog |
| V6 | 1 | `dumpbin /exports obs-playlister.dll` | `obs_module_name`, `obs_module_description` listed |
| V7 | 1 | Plugin Manager in OBS 33.0.0 | "OBS Playlister 0.2.0" (from 0.3.1 "Playlister"), no Legacy chip; Media Playlist Source shows one. Record which manifest fields are shown and the accepted `os_arch` value; if no version appears, check where OBS looked for `manifest.json` before changing anything else |
| V8 | 1 | Properties labels | text from en-US.ini, never raw keys |
| V9 | 1 | packaging paths | both zips extract to the R-PLAT-2/5 trees; the Inno installer installs the same tree; the portable zip loads in a portable OBS |
| V10 | 1 | R-PLAT-10 | NotSigned reported; load line present; no protection-history or Code Integrity entries |
| V11 | 1 | CI on the first push | `windows-2022` builds with VS 2022 and SDK 26100 (or a decision is raised; the first push failed on `windows-2025`, now a VS 2026 image, and in gersemi 0.21 on its warning about `.gersemirc` and on reformatting the `target_sources` block, whose `# cmake-format` fence gersemi 0.21 ignores); ctest step passes with `--no-tests=error`; Upload Exe gated on `package`; release graph has no macOS/Ubuntu rows |
| V12 | 1 | clang-format 17.0.3 availability on Windows | installed and used; otherwise a red format job is fixed by one formatting-only commit (R-STD-3) |
| V13 | 1 | shuffle order across two OBS restarts (R-UP-12) | recorded; if identical every start, raise seeding as a decision rather than change it silently |
| V14 | 2 | how to blank the child before a load (step 6 spike) | after the blank, the child's width reads 0 within one tick, so a previous still's size cannot count as success |
| V15 | 2 | OBS 33 failure signatures for a missing file, a corrupt mp4, a corrupt jpg, a dead URL | which of `media_started`/`media_ended` fire, in what order, and whether `media_started` is raised inside `obs_source_update`; the attribution rule (R-BEH-5) is checked against the recording |
| V16 | 2 | LOAD latency on the player thread and frame pacing (each child update now waits for the child's deferred update, normally one frame; a 2 s timeout is logged) | a local OTR mp4 loads without dropped frames in the Stats window; the graphics thread never waits on a load |
| V17 | 2 | signal disconnect and audio-callback removal at destroy | no callback runs after `destroy` returns (stress: remove the source during playback 50 times) |
| V18 | 2 | `CancelSynchronousIo` against a stalled SMB scan or probe | teardown returns without waiting for a network timeout, or the case is recorded as a residual risk |
| V19 | 2 | `ReadDirectoryChangesW` on a UNC share with the 64 KB buffer | notifications arrive, or the folder reports `rescan-only` with its log line |
| V20 | 2 | a folder item path longer than 260 characters | the child plays it, or the limit is documented in README and TESTING.md |
| V21 | 3a | WinHTTP async cancel and close | no callback after provider destroy; HANDLE_CLOSING always seen; the 60 s deadline and the decompressed size cap both enforced (`serve-fixtures.ps1`) |
| V22 | Linux | OBS 33 plugin locations on Linux (`frontend/plugin-manager/` at tag 33.0.0) | the per-user and system folders the Plugin Manager loads without a Legacy flag; R-LNX-8 and the `.deb` layout follow what it says |
| V23 | Linux | Arch's `obs-studio` package ships libobs's CMake config (`pacman -Ql obs-studio`) and its version | `lib/cmake/libobs/` present at 33.x; otherwise the Arch job builds libobs from the buildspec source as the Ubuntu job does |
| V24 | Linux | read lease on ext4 and btrfs: a file open for write elsewhere, a closed file, a file owned by another user | `EAGAIN`, success, `EACCES`; any other result changes R-LNX-4 before step 3 is committed |
| V25 | Linux | OBS 33 under `xvfb-run` on a GitHub runner (Mesa llvmpipe) plays a harness mp4 | media time advances; otherwise the harness runs on the D-13 d machine |
| V26 | Linux | inotify on a CIFS mount when another machine adds a file | no event (expected); the folder is in `rescan-only` and the file shows up within the check interval |
| V27 | after 0.5.0 | a 60 fps recording of a shown Playlister source stepping through local mp4 clips by Next and by automatic advance (R-BEH-8) | no black frame at any cut; Stop, Clear, a hide-stop and the end of the list still go black at once; a missing file after a playing one shows the held frame for at most 1 s |
