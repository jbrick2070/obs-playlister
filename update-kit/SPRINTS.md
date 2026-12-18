# Playlister: the once-a-day update check and release 1.10.0 (Sprints 1 to 6)

The plan, the rules and the cards for Playlister's update check (kit: update-kit/DESIGN.md) and its release as
1.10.0. Sprints 1 to 5 in three rounds on the branch `feat/update-check`; Sprint 6 in a short run of its own after
the tag, on `packaging/arch-1.10.0`. The section names below still say "Sprints 1 to 4" (the start prompt finds
them by those names); they cover Sprints 5 and 6 too.

Where the code or the repo differs from the design or the brief, the cards follow the code. Each difference, and
what was written instead:
- **CI does not run on a plain branch push.** `.github/workflows/push.yaml` runs only on `main`, `release/**` and
  tags, and `.github/workflows/check-format.yaml` (clang-format, gersemi) only on `main` and pull requests
  (`.github/workflows/pr-pull.yaml`). A push of `feat/update-check` runs nothing. So the one pull request is opened
  as a **draft at the first push** (after Round 1), and marked ready after Round 3. The local check in the rules
  runs the formatters itself.
- **Locale keys come with the UI, in Sprint 3,** not in Sprint 4: `check-locale-keys` fails as soon as `src/` uses a
  key that `en-US.ini` lacks, and `check-locale-files` fails as soon as one of the 13 files lacks it.
- **No `Update.CheckDaily` key.** Playlister's only switch is the Tools-menu item, which has its own key
  `Update.ToolsCheckDaily` (agy review point 4). A key no code uses would be removed again (R-I18N-6). One key the
  design does not name is added: `Update.NoBrowser`, the panel's notice when no browser opens for **Download**.
- **README has no "sends nothing" or "needs no internet" line.** The design's privacy sentence goes into a new short
  README section, "Update check".
- **CHANGELOG has no Unreleased section.** Sprint 4 adds `## [Unreleased]` at the top; Sprint 5 renames it to
  `## [1.10.0]` and puts a new empty `## [Unreleased]` above it.
- **The version lives in one file.** `buildspec.json` `version` feeds CMake (`cmake/common/bootstrap.cmake`:
  `PLUGIN_VERSION`, and it configures again when the file changes), and from there `src/plugin-support.c.in`, the
  manifest, the Windows installer and the macOS package; README names no version (`<version>` in file names); the
  harness and `check-manifest` compare against the built value, not a written one. Only `buildspec.json`,
  `CHANGELOG.md` and the version lines of `TESTING.md` change in Sprint 5; `packaging/arch/PKGBUILD` in Sprint 6.
- **DESIGN.md's "Not in these sprints: version raises and releases" does not hold here.** Sprint 5 raises the
  version to 1.10.0 and Sprint 6 moves the Arch file; Claude tags and publishes between them.
- **The 1.9.0 release shape** (dock-kit/RUN-LOG.md "The release (Sprint 5)" and dock-kit/FINISHED.md on `main`):
  one version commit, then after the merge a tag on `main`, a draft release that CI fills with 8 files, notes with
  their SHA-256 values, publish, then a separate Arch pull request. Here agy does the version commit and the notes
  draft (Sprint 5) and the Arch pull request (Sprint 6); Claude does the merge, the tag, the checksums and the
  publish, on the owner's go. The Suite Setup pins are not part of these sprints.
- **The checks run on libobs's task queue** (libobs util/task.h, design "Threads and shutdown"), so the Fable QA fixes
  about the parked worker are moot: the idle-wait hook is now `os_task_queue_wait`, the save retried after
  `CancelSynchronousIo` is gone (the queue joins with `pthread_join`; the switch is saved on the UI thread at the
  click), and the 256 KB stack question is gone (default stack). The depth-32 JSON guard stays.
- **"Joined within 1 s" holds on Windows and with libcurl 7.87 or later.** With an older libcurl (macOS 13) a stop
  during a name lookup waits for the system's resolver (R-LNX-11). Sprint 4 records it as a residual risk.
- **"Turning it off hides the line at once" holds for the panel only.** The panel re-reads every 250 ms. A
  Properties window that is already open keeps the line until OBS builds it again (closing and opening it, or any
  change that refreshes it): the cards add no signal to rebuild it (Sprint 3, R-BEH-1).
- **The runtime harness starts a real OBS.** Once Sprint 2 lands, OBS's finished-loading event would make it ask
  GitHub. Sprint 2 makes both harness scripts write a switched-off `update-check.json` first, so no test talks to the
  internet.

### Update check plan, Sprints 1 to 4 (agreed 2026-12-18)

**What the owner wants**
- Playlister checks for a newer version by itself, once a day, on by default, with a switch that turns it off.
- The switch: a checkable item in OBS's **Tools** menu, "Playlister: check for updates once a day". Its state is kept in
  `update-check.json` in OBS's plugin settings folder (`enabled`, `last_check`, `latest_seen`).
- When a newer version is known and the switch is on: one quiet line, "Playlister 1.11.0 is out. Download" (for example), in the
  source's Properties just above the version line, and in the Playlist panel under its footer. **Download** always
  opens `https://github.com/jbrick2070/obs-playlister/releases/latest`, never an address from the reply.
- Nothing on screen in every other case. A failure writes one English log line.
- Release 1.10.0 in the same run: Sprint 5 raises the version on the branch and drafts the release notes; Claude
  merges, tags `1.10.0`, adds the checksums and publishes on the owner's go; Sprint 6 then moves the Arch file to
  1.10.0. The owner signs nothing for Playlister: CI builds the Mac package on the Mac mini runner, unsigned and not
  notarized, as it did for 1.9.0. The owner hand-tests (TESTING.md "Update check (1.10.0)").
- Midi Fadester copies `src/core/version.c`, `src/obs/update-check.c`, `src/obs/updater.c` and their tests with its
  own prefix. The `pl_` code they use: `pl_fetch_options`, `pl_fetch_default_options`, `pl_fetch_open`,
  `pl_fetch_get_info`, `pl_fetch_read`, `pl_fetch_close` (`src/providers/fetch.h`); `pl_stop_create`, `pl_stop_set`, `pl_stop_is_set`,
  `pl_stop_destroy`, `pl_utc_now_ms` (`src/providers/os.h`); `pl_text`, `pl_text_cat` (`src/core/text.h`, Sprint 3
  only). Besides those: libobs (`obs_data_*`, `os_mkdirs`, `dstr`, `os_task_queue_*`) and `obs_log`. Every
  Playlister-only value is in one block at the top of `src/obs/update-check.h`.

**Nobody has built this.** The cards come from reading the code at commit `471cf6f` (main, Playlister 1.9.0).
Nothing in them has been compiled or run. You write the code and the tests. If a step does not fit the code, the
card's "Done when" decides.

**Who does what**
- agy (Gemini 4 Neon, in Antigravity) leads: writes the code and the tests from the cards, runs the checks, and
  commits, one card per commit, on the branch `feat/update-check`, cut from `main`. It pushes that branch after each
  round that passed its reviews and its checks, opens the one pull request to `main` (as a draft at the first push),
  and never merges. Nobody else commits or pushes.
- Claude Sonnet 5.5 reviews the staged diff before every commit, read-only (REQUIREMENTS R-STD-9). The command is in
  the rules, "Review".
- Claude (Opus) merges the pull request once it is green, and after that tags `1.10.0` on `main`, checks the draft
  release's 8 files, adds their SHA-256 to the notes Sprint 5 drafted, and publishes on the owner's go. It also
  merges Sprint 6's pull request. Not agy: agy never merges, tags or publishes.
- Claude Fable QAs these cards before the run; the owner hand-tests after the release.
- CI checks the pull request on Windows, macOS (the owner's Mac mini, a self-hosted runner), Ubuntu 24.04 with the OBS
  runtime harness, and Arch Linux, and runs the format checks. agy's PC builds and tests the Windows build only; the
  libcurl code (`src/providers/fetch-curl.c`) is compiled and tested only by CI.

**Rounds.** In this order.
- Round 1: Sprints 1 and 2. Nothing on screen yet. Playlister asks GitHub once a day for its newest version and keeps
  the answer; the log says so.
- Round 2: Sprints 3 and 4. The Tools-menu switch, the line in Properties and in the panel in 13 languages; the
  requirements, README, TESTING.md and CHANGELOG.md say what it does.
- Round 3: Sprint 5. Version 1.10.0 and the release-notes draft; the pull request leaves draft when this round is
  green. Then agy stops; Claude merges, tags and publishes.
- Sprint 6, a run of its own after the tag ("The Sprint 6 run" below): the Arch file on 1.10.0, in its own pull
  request.

**Every run starts here.** The start prompt has already done one of three things: if `origin/main` already says
1.10.0 it switched nothing (the Sprint 6 run, step 0); else if `feat/update-check` existed (locally or on origin) it
switched to it; otherwise it switched to `main` and ran `git pull --ff-only`. Whenever a run switches branches and
`git status --porcelain` prints only ` M update-kit/RUN-LOG.md` (uncommitted RUNNING or WAITING lines), it runs
`git restore update-kit/RUN-LOG.md` first: those lines are notes, and git refuses a switch that would overwrite them.
0. `git fetch origin`. When `git show origin/main:buildspec.json` has `"version": "1.10.0"`, Sprints 1 to 5 are
   merged: never do "Before Round 1" or "Resuming"; do "The Sprint 6 run" below, and nothing else.
1. `git branch --show-current` prints `main`: do "Before Round 1". It prints `feat/update-check`: do "Resuming".
2. The RUNNING line: right after you are on `feat/update-check` (after step 1 of "Before Round 1", or at once when
   resuming), append `RUNNING <UTC time, yyyy-MM-ddTHH:mmZ>` as a new last line of update-kit/RUN-LOG.md
   (`(Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mmZ')`). Never write it while on `main`. Write it again,
   as a new line with the new time, at the start of every card and of every round-end step. It needs no commit of its
   own: it rides with the next commit.

**Resuming** (the branch exists)
1. You are on `feat/update-check` (the start prompt switched to it); `git fetch origin`; append the RUNNING line.
   If update-kit/RUN-LOG.md has a line starting `BLOCKED`, stop: tell the owner what it says and retry nothing.
   If `git log --oneline origin/main..HEAD` prints nothing and RUN-LOG.md has no line starting `Baseline:`, "Before
   Round 1" did not finish: do it from its step 2, then Round 1.
2. A dirty tree (`git status --porcelain` prints anything besides update-kit/RUN-LOG.md): if every changed file is one
   that the next card (step 3) names in its steps or "New:" line, or a file under update-kit/, carry on with that card
   from its card check (rules, "Testing" 1). Otherwise stash nothing, change nothing, write the list of files in
   update-kit/NEEDS-OWNER.md, and stop.
3. What is done: `git log --oneline origin/main..HEAD` lists the `Sprint N:` commits made so far; update-kit/RUN-LOG.md
   has a line starting `Round N:` for each round whose round-end steps were done; `git ls-remote --heads origin
   feat/update-check` shows whether the branch was pushed, and `gh pr list --repo jbrick2070/obs-playlister --head
   feat/update-check --state all` whether the pull request exists.
4. The first thing missing decides, in this order: a card of the round not committed (do it); the round's last card
   committed but no `Round N:` line (do the round-end steps, "One round" steps 3 to 7); `Round N:` written but
   `git rev-parse HEAD` differs from `git rev-parse origin/feat/update-check` or no pull request (do "Pushing" from step
   1); pushed but the checks not yet green (do "Pushing" from step 4); Round 1 green and Sprint 3 not committed (read
   the harness job's log first, "One round" step 6, then start Round 2); Round 2 green and Sprint 5 not committed (start Round 3); Round 3 green and the
   pull request still a draft (do "Pushing" 7); Round 3 green and the pull request ready but not merged (nothing is
   left for you: tell the owner it waits for Claude's merge, and stop). The pull request merged (`gh pr view feat/update-check --repo
   jbrick2070/obs-playlister --json state` says MERGED): Sprints 1 to 5 are done; do "The Sprint 6 run".
5. Log in RUN-LOG.md what you found and where you carry on.

**Before Round 1** (the branch does not exist yet)
1. `git switch -c feat/update-check` (from the `main` the start prompt pulled).
2. `.gitignore` on `main` has the line `!/update-kit` (the kit's pull request added it, R-STD-8):
   `Select-String -Path .gitignore -Pattern '^!/update-kit$'` prints it, and `git check-ignore -v update-kit/SPRINTS.md`
   prints nothing. If not, stop and write that in update-kit/NEEDS-OWNER.md.
3. Run the round check (rules, "Testing" 2) once on the untouched branch, and note what already fails. Those
   failures are not yours to chase. (On the untouched branch `$cf` and `$gf` are empty, so the
   formatter lines skip.)
4. CI checks every changed file whole, so check the existing files the cards change before you change them:
   `uvx --quiet --from clang-format==17.0.3 clang-format --dry-run -Werror src/providers/fetch.h src/providers/fetch-winhttp.c src/providers/fetch-curl.c src/plugin-main.c src/obs/playlister-source.c src/ui/playlist-dock-view.hpp src/ui/playlist-dock-view.cpp src/ui/playlist-dock.cpp tests/test-fetch.c tests/test-dock-view.cpp`
   and `uvx --quiet --from gersemi==0.21.0 gersemi --check CMakeLists.txt tests/CMakeLists.txt tests/check-help-row.cmake`.
   Note each file that already fails. When a card changes such a file, format the whole file with `-i` in that
   card's commit and say so in its commit message.
5. Write both notes in update-kit/RUN-LOG.md in one line starting `Baseline:` (or `Baseline: all pass`). That line
   marks "Before Round 1" as finished.

**One round, step by step**
1. Log the commit you start from (`git rev-parse HEAD`) in RUN-LOG.md.
2. Do the cards in order. For each card: do its steps, with the tests that must fail first run red at the point
   rules "Building" 8 names; stage everything (`git add -A`); run the card check (rules,
   "Testing" 1); have the staged diff reviewed (rules, "Review"); fix what is real; stage again (`git add -A`); run
   the card check again; commit. One commit per card.
3. After the round's last card, run the round check (rules, "Testing" 2).
4. Write the round's entry in update-kit/RUN-LOG.md, starting with a line `Round N: <UTC time>`: what changed, what
   the reviews found, what you did differently from a card and why.
5. `git add update-kit`; `git diff --cached --name-only` must list only files under update-kit/; commit
   `Round N: log`. This commit is the one exception to "a review before every commit": it holds only the run's own
   files, no code (rules, "Building" 1).
6. Push and watch CI (rules, "Pushing"). Fix a red CI in new commits, each with its own review. Round 1: in the log
   of CI's "Runtime harness in OBS on Ubuntu" job (rules, "Pushing" 5 says how to read it), the harness passes and
   no line contains `update check: asking`; if one does, that is a red run.
7. Tell the owner in two or three plain sentences what people will now see, what the reviews and CI said, and what
   you skipped. When Round 1's checks are green, go straight on to Round 2; when Round 2's are, to Round 3.

**If a step doesn't fit the code,** the card's "Done when" still decides. Reach it the smallest way and log what you
did differently.

**If a card is blocked,** do its "If something doesn't fit" version. That counts as finished. If that fails too, undo it.
A card that was never committed: `git restore --staged --worktree -- <the existing files it changed>`, then for the
new files its "New:" line lists, `git rm -f --ignore-unmatch -- <those files>` (staged ones) and `Remove-Item` on any
that are left. `git status --porcelain` must then list only paths under update-kit/; if not, write the list in
update-kit/NEEDS-OWNER.md and stop. A card that was committed: `git revert --no-edit <its commit>` (no review: it
only takes the card back). Then add a line starting `BLOCKED` with the card and the reason to update-kit/RUN-LOG.md
(no commit for it; "Resuming" reads it from the tree) and stop the run: every card needs the one before it
(Sprint 2 needs 1, Sprint 3 needs 2, Sprint 4 needs 3). If a round still fails its review or its check, push nothing.

**What nobody has tested yet.** The check against the real GitHub (only stand-in fetchers and a server on 127.0.0.1
answer in the tests), the Tools-menu item, the Properties line and the panel line in a real OBS on Windows, macOS and
Linux, the link opening a browser, the stop at OBS's exit with a slow network, and libcurl older than 7.87. Never
write in a log, a card, the docs, the changelog or a commit that it was tried in OBS or on a computer by a person.

**The Sprint 6 run** (a separate run, after Claude has tagged and published 1.10.0). It does not use
`feat/update-check` and has no RUNNING lines.
1. `git fetch origin --tags`. Then, before any switch: when `git status --porcelain` prints only
   ` M update-kit/RUN-LOG.md` (uncommitted RUNNING lines of Round 3, or a `WAITING` line of an earlier try), run
   `git restore update-kit/RUN-LOG.md`; when it prints anything else, write the list in update-kit/NEEDS-OWNER.md and
   stop. Then `git switch main`; `git pull --ff-only`.
2. `git ls-remote --tags origin refs/tags/1.10.0` prints nothing: append `WAITING <UTC time> tag 1.10.0 is not on
   origin` to update-kit/RUN-LOG.md (not committed), tell the owner in one sentence, and stop.
3. `packaging/arch/PKGBUILD` on `main` already says `pkgver=1.10.0`: Sprint 6 is done; stop and say so. `gh pr list
   --repo jbrick2070/obs-playlister --head packaging/arch-1.10.0 --state open` lists one: `git switch packaging/arch-1.10.0`, then carry on
   from Sprint 6 step 7 (its checks). `git ls-remote --heads origin packaging/arch-1.10.0` prints a line but there is no pull request,
   or only a local `packaging/arch-1.10.0` with the commit `Update Arch PKGBUILD to 1.10.0` exists
   (`git log --oneline -1 packaging/arch-1.10.0`): `git switch packaging/arch-1.10.0` and carry on from Sprint 6
   step 6. A local branch without that commit: `git switch packaging/arch-1.10.0` and carry on from Sprint 6 step 2.
4. Else do Sprint 6 from step 1. Its review and commit follow the rules below. Its check is narrower than the card
   check (Sprint 6 says which lines), since no code changes and CI builds the branch; it has no round check, and its
   pull request is not a draft.

### Update check rules, Sprints 1 to 4

**The kit** is update-kit/ in the repo, on `main` since its pull request. update-kit/SPRINTS.md and
update-kit/DESIGN.md are the plan: don't change them. Your run files go there: update-kit/RUN-LOG.md,
update-kit/reviews/sprint-N.md, update-kit/NEEDS-OWNER.md, update-kit/screens/dock-update.png. They ride along with
the next commit (`git add -A` takes them): a card's review file with that card, the `RUNNING` lines with whatever
comes next, and the round's entry with its `Round N: log` commit. Every text file is UTF-8 without a BOM:
in Windows PowerShell 5.1 use `[IO.File]::WriteAllText` / `[IO.File]::AppendAllText` with
`(New-Object Text.UTF8Encoding $false)`, never `Out-File` or `Set-Content -Encoding utf8`. These calls resolve a
relative path against the process folder, not the PowerShell location, so give the full path, for example
`[IO.File]::AppendAllText((Join-Path (Get-Location) 'update-kit\RUN-LOG.md'), "<the line>`n", (New-Object Text.UTF8Encoding $false))`.

Where DESIGN.md and the list of differences at the top of this file disagree, the list wins.

The repo's rule files are `PLAN.md` and `REQUIREMENTS.md` (it has no AGENTS.md). For these sprints, the owner has
agreed that the plan above and these rules win over `PLAN.md`, `REQUIREMENTS.md` and the dock kit (dock-kit/) on
these points only:
- **Branch:** the work goes on `feat/update-check` and reaches `main` through one pull request that Claude merges,
  not by commits to `main`.
- **R-ID-4** ("No cloud services") gets one exception, the update check; Sprint 4 writes it into the row.
- **R-BEH-1** ("no silent fallbacks"): a failed update check shows nothing on screen and writes one log line, by
  design; it is a background check nobody started by hand. Sprint 4 adds that sentence to the row.
- **R-REM-5:** the update check uses the fetch code with its own options, not the list provider's: no redirect
  followed (`max_redirects` = 0), 15 s overall and for receiving, 10 s to connect, an `Accept` header, no cookies, a
  256 KiB body. The list provider's options stay as R-REM-5 says. Sprint 4 adds that sentence to the row.
- **PLAN.md's "gersemi: Do not install":** `uvx --from gersemi==0.21.0` (and `uvx --from clang-format==17.0.3`)
  runs the tool in a throwaway environment without installing it, so the card check uses it.
- **Pushing:** agy pushes `feat/update-check` after each round that passed its reviews and checks, opens one draft
  pull request to `main` at the first push, and marks it ready after Round 3. In the Sprint 6 run it pushes
  `packaging/arch-1.10.0` and opens one pull request (not a draft) for it. It never merges, never pushes `main`,
  never force-pushes, never tags, never releases: Claude does those.
- **Version:** `buildspec.json` changes in Sprint 5 only, to 1.10.0; `packaging/arch/PKGBUILD` in Sprint 6 only.
- **Formatting:** R-STD-3's "CI's format check is authoritative" does not apply between pushes: the card check runs
  the formatters on every card.
- **The documents** (`REQUIREMENTS.md`, `README.md`, `TESTING.md`, `CHANGELOG.md`) change in Sprint 4, in the
  owner's sprint order, and in Sprint 5 only where the version is named (`CHANGELOG.md` and `TESTING.md`). Sprints 1
  to 3 and 6 leave them alone.

Everything about safety, saved settings, licences, git history and the R-STD rules still applies in full. R-STD-9
(review before each commit) and R-STD-4 (one push attempt; if it fails, write the PowerShell block for the owner in
update-kit/NEEDS-OWNER.md and stop) apply as written. PLAN.md's before-commit checks (no BOM, no zero-byte file, the
banned word absent) are part of the card check. No `--no-verify`, no history rewrite, no version raise
but Sprint 5's (1.10.0), no tag, no release, no store listings.

**Building**
1. One commit per card, message `Sprint N: <card title>` (Sprint 5: `Sprint 5: Version 1.10.0`; Sprint 6, as for
   1.9.0: `Update Arch PKGBUILD to 1.10.0`) with a second paragraph
   `QA: Claude Sonnet 5.5 reviewed the staged diff (R-STD-9): <what it found, what you fixed>.` Besides those, a round
   has one `Round N: log` commit (only update-kit/ files, no review: "One round" step 5) and the fix commits after a
   red CI (`Sprint N fix: <what>`, each reviewed like a card). The `git revert` of a blocked card ("If a card is
   blocked") has no review either.
2. Files that are CRLF in git stay CRLF: `src/obs/playlister-source.c`, `src/obs/playlister-source.h`,
   `src/playlist.h`, `src/shuffler.c`, `src/shuffler.h`, `data/locale/en-US.ini`, `PLUGIN-TEMPLATE.md`,
   `cmake/windows/resources/installer-Windows.iss.in`. Every new file and every other changed file is LF in git.
   `git ls-files --eol | Select-String 'i/crlf'` lists exactly these 8.
3. Every new C or C++ file starts with the GPL header of `src/core/url.c` (the lines "obs-playlister", "Copyright
   (C) 2026 Jeffrey A. Brick" and the GPL-2.0-or-later text). A new CMake script starts with the 3-line header of
   `tests/check-help-row.cmake` (what it checks, the copyright line, `SPDX-License-Identifier: GPL-2.0-or-later`).
4. Every text a user sees goes through `pl_text("Key", "English")` with both as plain literals, so
   `check-locale-keys` sees it. Log lines stay English and go through `obs_log`.
5. Never change: saved source settings, the source id, the procs, signals and obs-websocket requests, the list
   provider's fetch options, `buildspec.json` (except Sprint 5), `packaging/arch/PKGBUILD` (except Sprint 6), the CI
   workflows. If a card seems to need one, the card is blocked.
6. Headers used from C++ (`src/obs/update-check.h`, `src/obs/updater.h`, `src/core/version.h`) carry
   `extern "C"` guards, as `src/obs/help-open.h` does.
7. Log levels: `obs_log(LOG_INFO, ...)` for `update check: asking GitHub for the newest version`,
   `update check: the newest version is <x.y.z>` and `update check: opening <address>`; `LOG_WARNING` for every other
   `update check:` line (no answer, failed, no usable version, could not write, could not start, could not queue, no
   web browser opened).
8. Tests that must fail first. Write each one as soon as the steps it needs just to compile are done, run it and see
   it fail, log the failing line, then do the remaining steps. If it passes already, log that and keep it.
   - Sprint 1: do step 1 (the two new fields), then steps 15 and 16 (the routes, `body_with`,
     `test_accept_and_cookies` and `test_redirect_refused`); build and run `test-fetch` and log what fails (expected:
     the cookie case on Windows, and the redirect case where the backend follows the redirect or refuses the option);
     then steps 2 to 14, 17 and 18.
   - Sprint 2: do steps 1 to 11 and 13, then step 15 (`check-update-wiring` and its registration); build and run
     `ctest -R check-update-wiring`: red, with its message about `pl_updater_close();` in `obs_module_free_locale`;
     then steps 12, 14, 16, 17 and 18.
   - A bug a review finds: its test first, red, then the fix ("Testing" 4).

**Testing** (PowerShell, in the repo folder)
1. Card check, after each card and again after a review fix:
   - `cmake --build --preset windows-x64 --config RelWithDebInfo --parallel`
   - `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --no-tests=error -j 8`
   - `$cf = @(git diff --name-only --diff-filter=ACM origin/main -- '*.c' '*.h' '*.cpp' '*.hpp') + @(git diff --cached --name-only --diff-filter=ACM -- '*.c' '*.h' '*.cpp' '*.hpp') | Sort-Object -Unique`
   - `$gf = @(git diff --name-only --diff-filter=ACM origin/main -- '*.cmake' '*CMakeLists.txt') + @(git diff --cached --name-only --diff-filter=ACM -- '*.cmake' '*CMakeLists.txt') | Sort-Object -Unique`
   - `if ($cf) { uvx --quiet --from clang-format==17.0.3 clang-format --dry-run -Werror $cf }`
   - `if ($gf) { uvx --quiet --from gersemi==0.21.0 gersemi --check $gf }` (an empty list skips the formatter: without
     files clang-format would wait for input)
   - Fix formatting with the same commands, `-i` in place of `--dry-run -Werror` and `--check`.
   - This is CI's set: `.github/actions/run-clang-format` and `.github/actions/run-gersemi` pass these globs to
     `.github/actions/check-changes`, which takes every file the pull request adds or changes against `origin/main`,
     anywhere in the repo, `tests/` included, and checks each whole file. The harness scripts
     (`tests/obs/run-harness.sh`, `tests/obs/run-harness.ps1`) are in neither set.
   - PLAN.md's before-commit checks, on the staged files; each prints nothing:
     `git diff --cached --name-only --diff-filter=AM | Where-Object { Test-Path $_ } | ForEach-Object { $b = [IO.File]::ReadAllBytes((Resolve-Path $_).Path); if ($b.Length -eq 0 -or ($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)) { "BAD: $_" } }`
     and, for the placeholder word R-STD-2 bans (the command spells it in two halves so that this file does not
     contain it; no `-w`, so names that contain it are caught too): `git grep -n -i ('dum' + 'my')`. A hit in
     a file under update-kit/reviews/ (the reviewer quoted it): replace the word there with "placeholder" and log it.
     Any other hit: rename it.
   The card's own tests are named in its "Run" line; the full ctest must pass too.
2. Round check, after a round's last card: `cmake --preset windows-x64`, then
   `cmake --build --preset windows-x64 --config RelWithDebInfo --parallel --clean-first`, then the ctest, the two
   formatter lines of the card check (they already cover every file changed against `origin/main`), the CRLF count
   (Building 2), the banned-word line of the card check, and this byte check, which must print nothing:
   `git diff --name-only --diff-filter=AM origin/main | Where-Object { Test-Path $_ } | ForEach-Object { $b = [IO.File]::ReadAllBytes((Resolve-Path $_).Path); if ($b.Length -eq 0 -or ($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)) { "BAD: $_" } }`
3. A test that fails may be run again alone, at most twice, with nothing else running:
   `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure --rerun-failed`. `test-fetch` gives a localhost
   connection 5 s and can fail on a busy PC; it counts only when `src/providers` or `tests/test-fetch.c` changed in
   the round. Any other test that fails again is real: fix it. Log every rerun by name.
4. For a bug a review finds, write the test first and see it fail, then fix it.
5. The runtime harness (`tests/obs/run-harness.sh`) runs only in CI ("Runtime harness in OBS on Ubuntu"). Read its
   `[obs-playlister]` lines in that job's log after each push ("Pushing" 5).
6. The UI test writes its pictures when `PL_DOCK_SCREENSHOTS` names a folder; ctest runs it from the build folder,
   so the path must be absolute. In Round 2, before ctest:
   `$screens = Join-Path (Get-Location) 'update-kit\screens'; New-Item -ItemType Directory -Force $screens | Out-Null; $env:PL_DOCK_SCREENSHOTS = $screens`
   (as `dock-kit/check.ps1` does). Before `git add -A`, delete every picture in that folder except `dock-update.png`:
   only that one is committed. Log one line about it.

**Review** (R-STD-9, each card, before its commit). Stage everything with `git add -A`, then, with `$n` the sprint
number (a fix after CI: `"$n-fix-1"` and so on) and `$ids` the requirement IDs the card claims (Sprint 1:
`R-REM-5, R-ID-4, R-TST-1, R-STD-7`; Sprint 2: `R-ID-4, R-BEH-1, R-LNX-11, R-STD-7`; Sprint 3: `R-ID-4, R-LIST-6,
R-UX-24, R-DOCK-4, R-DOCK-6, R-I18N-2, R-I18N-3, R-I18N-4`; Sprint 4: `R-ID-4, R-REM-5, R-BEH-1, R-LIST-6, R-DOCK-4`;
Sprint 5: `R-CI-1, R-PLAT-9, R-STD-7`; Sprint 6: `R-LNX-9`).
The prompt is R-STD-9's: the diff against REQUIREMENTS.md and PLAN.md, the IDs, the R-STD rules, and no conclusions
of yours. The diff leaves out update-kit/ (your log and earlier reviews are conclusions); the reviewer reads only
the card, the list of differences and DESIGN.md there.

```powershell
$n = 1; $ids = "R-REM-5, R-ID-4, R-TST-1, R-STD-7"; [Console]::OutputEncoding = [Text.Encoding]::UTF8
New-Item -ItemType Directory -Force update-kit\reviews | Out-Null
$prompt = "Review the staged diff of this repo, read only: run git diff --cached -- . "":(exclude)update-kit"". Check it against REQUIREMENTS.md and PLAN.md, and against the card Sprint $n in update-kit/SPRINTS.md, the list of differences at the top of that file and update-kit/DESIGN.md, which win where they differ (the list wins over DESIGN.md); read no other file under update-kit/, except for Sprint 5 update-kit/release-1.10.0/notes.md, which you check against the card. Look for correctness, requirement coverage, threading and ownership mistakes, and the R-STD rules. The step claims: $ids. Report real bugs, with file, line and how each one fails. No style points. End with a line that starts with VERDICT."
$ok = $false
foreach ($try in 1, 2) {
  $out = $prompt | claude -p --model claude-sonnet-5-5 --permission-mode plan --allowedTools "Bash(git diff:*),Bash(git show:*),Bash(git log:*),Read,Grep,Glob"
  $last = @($out) | Where-Object { "$_".Trim() } | Select-Object -Last 1
  if ($LASTEXITCODE -eq 0 -and $last -match '^\s*\**VERDICT') { $ok = $true; break }
}
[IO.File]::WriteAllText((Join-Path (Resolve-Path update-kit\reviews).Path "sprint-$n.md"), (($out -join "`n") + "`n"), (New-Object Text.UTF8Encoding $false))
$ok
```

`$ok` must print `True`. If it prints `False` (the command failed twice, or its answer did not end with a VERDICT
line), commit nothing: write what happened in update-kit/NEEDS-OWNER.md and stop. It takes up to 15 minutes. Check
each finding in the code. Fix the real ones (with a test where one can show it), stage again (`git add -A`), run the
card check again, and log what you left and why. The review file is staged with the card.

**Pushing** (after a round passed its check)
1. Round 1: `git push -u origin feat/update-check`; Rounds 2 and 3: `git push origin feat/update-check`. One attempt
   (R-STD-4).
2. After every push (R-STD-5): `git fetch origin`; `git rev-parse HEAD` must equal
   `git rev-parse origin/feat/update-check`; and the byte check of "Testing" 2 (no 0-byte file, no BOM, over every
   file changed against `origin/main`) prints nothing. If either fails, write it in update-kit/NEEDS-OWNER.md and stop.
3. Round 1 only: `gh pr create --repo jbrick2070/obs-playlister --draft --base main --head feat/update-check --title "Playlister: check for updates once a day" --body "Sprints 1 to 5 of update-kit/SPRINTS.md: the update check and version 1.10.0. Nobody has tried this in OBS yet."`
4. Watch the checks, at most 45 minutes (`--watch` alone never returns while the Mac mini runner is off):
   ```powershell
   $j = Start-Job { gh pr checks feat/update-check --repo jbrick2070/obs-playlister --watch; "EXIT $LASTEXITCODE" }
   if (-not (Wait-Job $j -Timeout 2700)) { Stop-Job $j; Remove-Job $j -Force; "TIMEOUT" } else { Receive-Job $j; Remove-Job $j }
   ```
   `TIMEOUT`: write in update-kit/NEEDS-OWNER.md which checks were still queued or running
   (`gh pr checks feat/update-check --repo jbrick2070/obs-playlister`), and stop. `EXIT 0`: green. Any other `EXIT`:
   red ("Pushing" 6). Right after a push or `gh pr create` it can end at once with "no checks reported"; then wait
   30 s and run the block again, up to three times, before you treat it as a stop. CI took about 5 minutes on
   2026-12-18 (the dock kit's runs).
5. The harness job's log, green or red (the "Pull Request" workflow's run for this commit):
   `$run = gh run list --repo jbrick2070/obs-playlister --workflow "Pull Request" --commit (git rev-parse HEAD) --limit 1 --json databaseId --jq '.[0].databaseId'`
   `$job = (gh run view $run --repo jbrick2070/obs-playlister --json jobs --jq '.jobs[] | [.databaseId, .name] | @tsv' | Select-String 'Runtime harness' | Select-Object -First 1).Line.Split("`t")[0]`
   `gh run view $run --repo jbrick2070/obs-playlister --log --job $job | Select-String 'obs-playlister\]'`
   Log what the `update check` lines say (Round 1: there must be none that says `asking`). (These three lines were
   tried read-only on 2026-12-18 against a finished "Pull Request" run in Windows PowerShell 5.1: they print the
   harness's `[obs-playlister]` lines.)
6. Red: `gh run view <run id> --repo jbrick2070/obs-playlister --log-failed`, fix, review, check, push again. After the
   third red run of the same round, stop and write what fails in update-kit/NEEDS-OWNER.md.
7. Round 3, when green: `gh pr edit feat/update-check --repo jbrick2070/obs-playlister --title "Playlister 1.10.0: check for updates once a day"`,
   then `gh pr ready feat/update-check --repo jbrick2070/obs-playlister`. Then stop: Claude merges, tags and
   publishes.

**Never skip:** the review before each commit, the card check before each commit, the round check before each push,
a green CI run before the next round and before marking the pull request ready. The only commits without a review
are `Round N: log` (only update-kit/ files) and the `git revert` of a blocked card.

### Cards

#### Sprint 1: Fetch options, version compare, GitHub's reply and update-check.json

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `471cf6f`.
Expect to adjust them.

**What people will see:** nothing yet. The fetch code can send an `Accept` header, refuse cookies and refuse every
redirect (`max_redirects` = 0), and the pure
parts of the check (compare versions, read GitHub's reply, keep `update-check.json`) exist with their tests.

**Needs first:** nothing.

**Read first**
- `src/providers/fetch.h` `pl_fetch_options`: the options both backends read; `pl_fetch_default_options` zeroes them.
- `src/providers/fetch-winhttp.c` `start`, `exchange`, `to_wide`: the request handle is opened in `start`;
  `exchange` may run twice (the 401 resend), so a header must go on the handle, not into `WinHttpSendRequest`.
- `src/providers/fetch-winhttp.c` the redirect options in `start` (`WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS`,
  `WINHTTP_OPTION_REDIRECT_POLICY`), `failure`, and the 3xx check after `exchange` in `start` (a 3xx with a Location
  once `redirects >= max_redirects` is `PL_FETCH_TOO_MANY_REDIRECTS`).
- `src/providers/fetch-curl.c` `struct pl_fetch` (its `header_*` flags), `on_header` (the status line resets the
  flags; the Location branch), `pl_fetch_open` (`CURLOPT_FOLLOWLOCATION`, `CURLOPT_MAXREDIRS`), `failure`,
  `take_headers` (`info.redirects` from `CURLINFO_REDIRECT_COUNT`), `pl_fetch_close`.
- `tests/test-fetch.c` `serve` (the `/auth` route echoes a header), `body_of`, `options_for_test`, `main`.
- `src/providers/provider-list.c` `fetch_options`: the list provider's options, which stay as they are.
- `tests/CMakeLists.txt` `obs_playlister_add_test` and the `test-text` line; `CMakeLists.txt` `target_sources`.
- `src/core/text.h`: the header style (`extern "C"` guards, comments above each function).

**Know this first**
- libcurl keeps the pointer to a `CURLOPT_HTTPHEADER` list, not a copy: the list must live in `struct pl_fetch`
  until after `curl_easy_cleanup`. A custom `Accept:` replaces libcurl's own `Accept: */*`.
- libcurl keeps and sends no cookie unless `CURLOPT_COOKIEFILE` or `CURLOPT_COOKIEJAR` is set, and the code sets
  neither: `no_cookies` needs no libcurl call. WinHTTP handles cookies by itself unless `WINHTTP_DISABLE_COOKIES`.
- `obs_data_create_from_json` (OBS 33.0.0, libobs/obs-data.c) returns NULL on bad JSON and logs an error itself;
  nothing in that file needs `obs_startup`, so the tests run it headless. A JSON array as the root gives an empty
  object (no `tag_name`).
- `src/obs/update-check.c` never calls `obs_log` or `obs_module_*`: `test-update-check` (and from Sprint 3
  `test-dock-view`) link it without `plugin-support`.
- What `max_redirects` = 0 does today. libcurl: `CURLOPT_FOLLOWLOCATION` 1 with `CURLOPT_MAXREDIRS` 0 refuses any
  redirect with `CURLE_TOO_MANY_REDIRECTS`, which `failure` maps to `PL_FETCH_TOO_MANY_REDIRECTS`, and `pl_fetch_open`
  calls `take_headers` after it, so `info.status` is the 3xx. That holds while libcurl skips the body of a response
  it means to follow (it does; its http.c says "Ignoring the response-body"). If a 3xx body ever reached `on_body`
  in `BODY_PAUSE`, `run` would stop at the pause with the transfer not done, and `pl_fetch_open` would answer
  `PL_FETCH_HTTP_STATUS`. Step 6 closes that path in `pl_fetch_open` itself, and the new test sends its 301 with a
  body. A 3xx from https to http is caught earlier by `on_header` (`redirect_refused`): `PL_FETCH_NETWORK_ERROR` with
  failure `PL_FETCH_FAILURE_REDIRECT_REFUSED`, and `take_headers` still records the 3xx. That stays: either way the
  redirect is refused and a status is there. WinHTTP: what
  `WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS` = 0 does is not settled here (it may be refused or taken as the
  default), so the code does not rely on it: with 0 it sets `WINHTTP_OPTION_REDIRECT_POLICY_NEVER` instead (step 6),
  WinHTTP hands back the 3xx itself, and the existing 3xx check in `start` (0 redirects `>=` 0, a Location) gives
  `PL_FETCH_TOO_MANY_REDIRECTS` with `info.status` the 3xx. The status matters: Sprint 2 retries in an hour only
  when there is no status at all, so a refused redirect keeps the full day.
- Portability: Midi Fadester copies `src/core/version.c`, `src/obs/update-check.c`, `src/obs/updater.c` and their
  tests with its own prefix. `version.c` uses only the C library. `update-check.c` uses libobs (`obs_data_*`,
  `os_mkdirs`, `dstr`) and, from Sprint 3, `pl_text` and `pl_text_cat` of `src/core/text.h`. Every Playlister-only
  value is in the one block of `src/obs/update-check.h` (step 8).
- R-TST-1 keeps `src/core` to libobs's util layer: the version compare goes in `src/core/version.c`; the parts that
  use `obs_data` go in `src/obs/update-check.c`.

**Steps**
1. `src/providers/fetch.h` `struct pl_fetch_options`: after `max_redirects` add `const char *accept;` (comment: "the
   Accept header's value; NULL: the backend's default") and `bool no_cookies;` (comment: "true: no cookie is kept or
   sent"). In the comment block at the top of the file, after the "Certificates are checked, always." line, add a
   bullet: "With accept set, the request has an Accept header with that value. With no_cookies, no cookie is kept or
   sent: WinHTTP's cookie handling is turned off (WINHTTP_DISABLE_COOKIES); libcurl keeps none unless asked, and it
   is not asked."
2. `src/providers/fetch-winhttp.c` `start`: right after the `WinHttpOpenRequest` block (the request is open and
   tracked), if `options->no_cookies`: `DWORD feature = WINHTTP_DISABLE_COOKIES;` and
   `WinHttpSetOption(fetch->request, WINHTTP_OPTION_DISABLE_FEATURE, &feature, sizeof(feature))`; on false
   `result = failure(fetch, GetLastError(), false); goto done;`.
3. `src/providers/fetch-winhttp.c` `start`, next: if `options->accept`, build the text `"Accept: "` + value in a
   `dstr`, convert it with `to_wide`, call `WinHttpAddRequestHeaders(fetch->request, header, (DWORD)-1L,
   WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE)`, free both; on false the same failure and `goto done`.
4. `src/providers/fetch-curl.c` `struct pl_fetch`: add `struct curl_slist *headers; /* the Accept header; freed after
   the easy handle */`. In `pl_fetch_open`, right after the `CURLOPT_USERAGENT` line: if `options->accept`, build
   `"Accept: "` + value in a `dstr`, `fetch->headers = curl_slist_append(NULL, text.array)`, `dstr_free`, and if the
   list is not NULL `curl_easy_setopt(easy, CURLOPT_HTTPHEADER, fetch->headers)`. Add the comment "no_cookies: libcurl
   keeps and sends no cookie unless CURLOPT_COOKIEFILE or CURLOPT_COOKIEJAR is set, and neither is".
5. `src/providers/fetch-curl.c` `pl_fetch_close`: after `curl_easy_cleanup(fetch->easy)` (and its `if`), add
   `curl_slist_free_all(fetch->headers);` (it takes NULL).
6. `src/providers/fetch-winhttp.c` `start`, the redirect options: set `WINHTTP_OPTION_MAX_HTTP_AUTOMATIC_REDIRECTS`
   only when `fetch->max_redirects` > 0, and set `redirect_policy` to `WINHTTP_OPTION_REDIRECT_POLICY_NEVER` when it is
   0 (else `WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP`, as now). Add the comment "0: no redirect is
   followed; WinHTTP hands back the 3xx, and the check after exchange makes it PL_FETCH_TOO_MANY_REDIRECTS". In
   `src/providers/fetch.h`, the `max_redirects` comment becomes "5; 0: every redirect is refused
   (PL_FETCH_TOO_MANY_REDIRECTS, with the 3xx as the status; on libcurl one from https to http is
   PL_FETCH_NETWORK_ERROR with PL_FETCH_FAILURE_REDIRECT_REFUSED, as for any https-to-http redirect)". In
   `src/providers/fetch-curl.c`, the same condition as WinHTTP's 3xx check in `start` (3xx, `redirects >=
   max_redirects`, a non-empty Location): add `uint32_t max_redirects;` and `bool header_location_value; /* the last
   response's Location had a value */` to `struct pl_fetch`; `pl_fetch_open` sets `fetch->max_redirects =
   options->max_redirects`; `on_header` resets `header_location_value` with the other `header_*` flags at a status
   line and, in its Location branch, sets it when a character other than space, tab, CR or LF follows the skipped
   blanks. In `pl_fetch_open`, in the check after `take_headers(fetch)` (status outside 200 to 299): when the status
   is 300 to 399, `fetch->info.redirects >= fetch->max_redirects` and `fetch->header_location_value`, answer
   `PL_FETCH_TOO_MANY_REDIRECTS` instead of `PL_FETCH_HTTP_STATUS`, with the comment "a redirect that ended the
   transfer at the limit, as WinHTTP's 3xx check in start". Below the limit (a 3xx libcurl does not follow, such as a
   304) nothing changes.
7. New `src/core/version.h` and `src/core/version.c` (pure C, `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`):
   - `#define PL_VERSION_TEXT_SIZE 18` ("65535.65535.65535" and its NUL).
   - `bool pl_version_parse(const char *text, uint32_t parts[3])`: true only for exactly three parts joined by ".",
     optionally after one lower-case "v", each part 1 to 5 ASCII digits, no leading zero unless the part is "0",
     each at most 65535, nothing before or after (no spaces, no suffix). NULL or "" is false. `parts` is written only
     on true.
   - `void pl_version_format(const uint32_t parts[3], char *out, size_t size)`: "x.y.z" with `snprintf`.
   - `bool pl_version_is_newer(const char *candidate, const char *own)`: true when both parse and candidate is
     strictly greater, part by part from the first.
8. New `src/obs/update-check.h` (with `extern "C"` guards; includes `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`,
   `"core/version.h"`) with these defines and declarations, each with a one-line comment:
   - `PL_UPDATE_API_URL` = `"https://api.github.com/repos/jbrick2070/obs-playlister/releases/latest"`
   - `PL_UPDATE_PAGE_URL` = `"https://github.com/jbrick2070/obs-playlister/releases/latest"`
   - `PL_UPDATE_ACCEPT` = `"application/vnd.github+json"`
   - `PL_UPDATE_AGENT_NAME` = `"obs-playlister"` (the User-Agent is this, "/" and the version) and
     `PL_UPDATE_PRODUCT` = `"Playlister"` (the name in the line, Sprint 3). With the two URLs these are the only
     Playlister-only values of `src/core/version.c`, `src/obs/update-check.c` and `src/obs/updater.c`: keep them
     together at the top of the header under the comment "Playlister's own values; a copy for another plugin changes
     only these".
   - `PL_UPDATE_STORE_FILE` = `"update-check.json"`
   - `PL_UPDATE_DAY_S` = `86400`; `PL_UPDATE_RETRY_S` = `3600` (a check that got no HTTP status at all asks again
     after this, design "When it asks"); `PL_UPDATE_MAX_REPLY` = `(256 * 1024)`
   - `PL_UPDATE_MAX_DEPTH` = `32` (starting value: GitHub's release reply nests about 4 deep; the parser recurses
     per level; the check runs on libobs's task queue thread with the default stack (Sprint 2), and the guard stays so
     that no reply can exhaust it)
   - `struct pl_update_store { bool enabled; int64_t last_check; char latest_seen[PL_VERSION_TEXT_SIZE]; };`
     (`last_check`: Unix seconds, UTC, 0 for never; `latest_seen`: "x.y.z" or "")
   - `void pl_update_store_load(const char *path, struct pl_update_store *store);`
   - `bool pl_update_store_save(const char *path, const struct pl_update_store *store);`
   - `bool pl_update_due(const struct pl_update_store *store, int64_t now_s);`
   - `bool pl_update_parse_reply(const char *body, size_t size, char *version, size_t version_size);`
9. New `src/obs/update-check.c` `pl_update_store_load`: a NULL `store` does nothing; a NULL or empty `path` gives
   `{true, 0, ""}` without reading. Else `obs_data_create_from_json_file_safe(path, "bak")`; with NULL
   (no file, or a file that is not JSON) the store is `{true, 0, ""}`. Otherwise
   `obs_data_set_default_bool(data, "enabled", true)`, then `enabled` = `obs_data_get_bool(data, "enabled")`,
   `last_check` = `obs_data_get_int(data, "last_check")` (a negative value, which only a hand edit can make, is
   taken as 0, so `pl_update_due` never subtracts from a huge negative), `latest_seen` = `obs_data_get_string(data, "latest_seen")`
   normalised through `pl_version_parse` and `pl_version_format`, or "" when it does not parse; release the data.
10. `pl_update_store_save`: false, with nothing written, when `store` is NULL or `path` is NULL or empty. Copy `path`
   and cut it at its last "/" or "\\"; when something is left, `os_mkdirs` it (OBS does not create the plugin's
   settings folder); its result is not checked: when the folder could not be made, the save below fails and returns
   false. Write the three keys into a new `obs_data_t`
   (`obs_data_set_bool`, `obs_data_set_int`, `obs_data_set_string`), then
   `obs_data_save_json_safe(data, path, "tmp", "bak")`; return its result.
11. `pl_update_due`: `now_s < store->last_check || now_s - store->last_check >= PL_UPDATE_DAY_S`. It does not look at
    `enabled`; the worker does.
12. `pl_update_parse_reply`: false, with nothing written to `version`, when `version` is NULL or `version_size` is
    below `PL_VERSION_TEXT_SIZE`. False when `body` is NULL, `size` is 0 or over `PL_UPDATE_MAX_REPLY`, the first `size`
    bytes hold a NUL (`memchr`), or a new static `nesting_too_deep(body, size)` is true: one pass that counts `[`
    and `{` up and `]` and `}` down, and returns true (refuse) as soon as the count goes over `PL_UPDATE_MAX_DEPTH`,
    or when a `]` or `}` comes at count 0 (a malformed reply). It skips strings with two flags: `in_string` turns on
    at a `"` outside a string; inside one, `escaped` set means this byte is taken as it is and `escaped` is
    cleared; else a backslash sets `escaped` and a `"` turns `in_string` off. So `"\\"` (an escaped backslash)
    ends the string. Only then parse, from a copy that ends in a NUL
    whoever made the body (`char *text = bstrdup_n(body, size)`, freed on every path): false when
    `obs_data_create_from_json(text)` is NULL. Read `obs_data_get_string(data, "tag_name")`; when it parses with
    `pl_version_parse`, write it with `pl_version_format` into `version` and return true; else false. Release the
    data on every path. It reads nothing else from the reply.
13. `CMakeLists.txt` `target_sources`: add `src/core/version.h` and `src/core/version.c` after `src/core/url.c`, and
    `src/obs/update-check.h` and `src/obs/update-check.c` after `src/obs/help-button.c`.
14. `tests/CMakeLists.txt`: after the `test-text` line add the comment "# The update check's pure parts: versions,
    GitHub's reply, update-check.json and the 24 h rule (R-ID-4)" and
    `obs_playlister_add_test(test-version test-version.c "${_core}/version.c")` and
    `obs_playlister_add_test(test-update-check test-update-check.c "${CMAKE_SOURCE_DIR}/src/obs/update-check.c" "${_core}/version.c" "${_core}/text.c")`
    (`text.c` is used from Sprint 3 on; linking it now keeps that card from touching this line).
15. `tests/test-fetch.c` `serve`: five routes before the final `else`: `/accept` answers 200 with the value of the
    request's `Accept:` header as its body, or `none` (find `"\r\nAccept: "`, read up to `\r` as the `/auth` route
    does); `/cookie-set` answers `302 Found` with `Set-Cookie: pl=1; Path=/` and `Location: /cookie-echo`;
    `/cookie-echo` answers 200 with the value of the request's `Cookie:` header, or `none`; `/moved` answers
    `HTTP/1.1 301 Moved Permanently` with `Location: /moved-to`, `Content-Type: application/json` and the body
    `{"message":"Moved Permanently"}` (as GitHub's 301 does); `/moved-to` answers 200 `ok` and adds one to a new
    `static volatile long moved_to_requests` (`os_atomic_inc_long`). Each with `Content-Length` and
    `Connection: close`, as the other routes.
16. `tests/test-fetch.c`: a helper `body_with(const char *path, const struct pl_fetch_options *options, enum
    pl_fetch_result *result)` that takes a path (`"/accept"`), makes the address with `url(path)`, and is otherwise
    `body_of` with the caller's options instead of the defaults, and `test_accept_and_cookies` (Tests to
    write); call it in `main` after `test_final_url_credentials()`. Also
    `test_redirect_refused` (Tests to write), called in `main` right after `test_redirects()`.
17. Write `tests/test-version.c` and `tests/test-update-check.c` (Tests to write). Their `main` calls
    `pl_test_no_crash_dialogs()` first and checks `bnum_allocs()` is back where it started at the end, as
    `tests/test-fetch.c` does.
18. Run clang-format 17.0.3 and gersemi 0.21.0 (rules, "Testing" 1) on the changed files.

**New:** `src/core/version.h`, `src/core/version.c`, `src/obs/update-check.h`, `src/obs/update-check.c`, `tests/test-version.c`, `tests/test-update-check.c`, `update-check.json` with its keys enabled, `last_check` and `latest_seen`, `PL_VERSION_TEXT_SIZE`, `pl_version_parse`, `pl_version_format`, `pl_version_is_newer`, `PL_UPDATE_API_URL`, `PL_UPDATE_PAGE_URL`, `PL_UPDATE_ACCEPT`, `PL_UPDATE_STORE_FILE`, `PL_UPDATE_DAY_S`, `PL_UPDATE_MAX_REPLY`, `PL_UPDATE_MAX_DEPTH`, `nesting_too_deep`, `pl_update_store`, `pl_update_store_load`, `pl_update_store_save`, `pl_update_due`, `pl_update_parse_reply`, `no_cookies`, `body_with`, `test_accept_and_cookies`, `test_redirect_refused`, `/moved`, `/moved-to`, `moved_to_requests`, `header_location_value`, the max_redirects field of the libcurl `struct pl_fetch`, `PL_UPDATE_AGENT_NAME`, `PL_UPDATE_PRODUCT`, `PL_UPDATE_RETRY_S`, `/cookie-set`, `/cookie-echo`, `/accept`, `test-version`, `test-update-check`.

**Keep as is**
- `pl_fetch_default_options` in both backends: the two new fields start NULL and false (its `memset`), so the list
  provider's requests do not change; `tests/test-provider-list.c` `stub_open` asserts its options and must pass
  unchanged.
- Every existing case of `tests/test-fetch.c`: none changes.
- The https-to-http redirect refusal, the 5 redirects, certificate checks and `CURLOPT_QUICK_EXIT`: the update check
  relies on them as they are.

**Tests to write**
- `tests/test-version.c`: `pl_version_parse` gives {1,9,0} for "1.9.0" and for "v1.9.0", {0,0,0} for "0.0.0",
  {65535,65535,65535} for "65535.65535.65535"; it refuses "1.9", "1.9.0.1", "1.9.0-rc1", "v", "", NULL, "01.2.3",
  "1.02.3", "65536.0.0", " 1.9.0", "1.9.0 ", "V1.9.0", "1..0", "-1.0.0", "1.9.0\n". `pl_version_format` of {1,10,0} is
  "1.10.0". `pl_version_is_newer`: ("1.10.0","1.9.0") true; ("1.9.0","1.9.0") false; ("v1.9.0","1.9.0") false;
  ("2.0.0","1.99.99") true; ("1.9.0","1.10.0") false; ("1.9","1.0.0") false; ("1.10.0","bad") false.
- `tests/test-update-check.c`, reply: `{"tag_name":"1.10.0","name":"x"}` gives true and "1.10.0"; `{"tag_name":"v2.0.0"}`
  gives "2.0.0"; false for `{"tag_name":"1.10.0-rc1"}`, `{"tag_name":"1.10"}`, `{"tag_name":5}`, `{}`, `[]`, `{`, an
  empty body, and a valid reply whose `size` argument is `PL_UPDATE_MAX_REPLY + 1`. Depth: `{"tag_name":"1.10.0","a":`
  + 31 `[` + 31 `]` + `}` (32 deep) gives true; with 32 of each (33 deep) false; 2000 `[` alone false, with no
  crash; `{"tag_name":"1.10.0","s":"[[[[…"}` with 100 `[` inside the string gives true; a body with a NUL byte
  before its end (`size` counts past it) false; `]{"tag_name":"1.10.0"}` false (a `]` at depth 0); and, for the
  escape flag, `{"s":"\\","a":` + 32 `[` + 32 `]` + `,"tag_name":"1.10.0"}` (the reply text has two backslashes there,
  four in the C literal: the string holds one backslash; 33 deep) false, while the same with 31 of each (32 deep) gives true.
- `tests/test-update-check.c`, store, in a new folder under the temp directory named for the run (as
  `tests/test-provider-list.c` `make_folder` makes one), with the file one folder further down that does not exist
  yet: load of a missing file gives {true, 0, ""}; save of {false, 1800000000, "1.10.0"} returns true and creates the
  folder; load gives it back; a file written by the test (`pl_test_fopen`) with `{"enabled": false}` loads as
  {false, 0, ""}; one with `{"latest_seen": "1.10"}` as {true, 0, ""}; one with `not json` as {true, 0, ""}; one with `{"last_check": -9223372036854775807}` loads `last_check` 0, and
  `pl_update_due` of it is true. Save with a NULL store, a NULL path or "" returns false and creates nothing; load
  with a NULL path or "" gives {true, 0, ""}. Remove
  the files and folders at the end (`os_unlink`, `os_rmdir`), including `update-check.json.bak` and
  `update-check.json.tmp`, which `obs_data_save_json_safe` may leave beside the file.
- `tests/test-update-check.c`, due, with now = 1800000000: last 0 true; now - 3600 false; now - 86399 false;
  now - 86400 true; now + 10 (clock set back) true.
- `tests/test-fetch.c` `test_accept_and_cookies`: with `accept` = `"application/vnd.github+json"` the body of
  `/accept` is exactly that text; with `no_cookies` true the body of `/cookie-set` (after its redirect) is `none`. On
  Windows the cookie case should fail before step 2; if it already passes there, log that WinHTTP did not carry the
  cookie on 127.0.0.1, and keep the case: it pins the rule on both backends.
- `tests/test-fetch.c` `test_redirect_refused`, on both backends, with the routes `/moved` and `/moved-to` of step
  15. With `options_for_test` and `max_redirects` = 0: `/moved` gives `PL_FETCH_TOO_MANY_REDIRECTS`, `info->status`
  301, `info->redirects` 0, and `moved_to_requests` is still 0 after the fetch is closed; `/ok` with the same
  options gives `PL_FETCH_OK`. Written and run before step 6 (rules, "Building" 8): on Windows it fails if WinHTTP
  follows the redirect or refuses the option.
- Run: `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure -R "test-version|test-update-check|test-fetch|test-provider-list"`, then the full card check.

**Done when**
- The card check passes: the build, the full ctest with `test-version`, `test-update-check` and the new
  `test-fetch` case, and both formatters.
- `git grep -n "options->accept\|options->no_cookies\|no_cookies" src/providers/provider-list.c` prints nothing
  (the list provider sets neither).

**If something doesn't fit:** if `WinHttpAddRequestHeaders` on the open request does not reach the server, pass the
header as the second and third arguments of `WinHttpSendRequest` in `exchange` (a wide string kept in `struct
pl_fetch`), so the 401 resend carries it too. If the cookie case cannot be staged on 127.0.0.1 on one backend, keep
the option and the `/accept` case, and log why.

#### Sprint 2: The update check on libobs's task queue, started and stopped with OBS

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `471cf6f`.
Expect to adjust them.

**What people will see:** nothing on screen yet. When OBS has finished loading, Playlister asks GitHub for its newest
version if the last question is a day old, and keeps the answer. The OBS log says so in one line. A check that got
no answer at all (no network yet) is tried again at the first moment an hour or more later. OBS's exit stops it.

**Needs first:** Sprint 1.

**Read first**
- OBS 33.0.0 util/task.h and util/task.c (in the OBS sources the build fetches, `.deps`): `os_task_queue_create`,
  `os_task_queue_queue_task`, `os_task_queue_wait`, `os_task_queue_destroy`. One thread per queue, default stack;
  tasks run one after another; `os_task_queue_destroy` queues a stop behind the tasks already queued, then
  `pthread_join`s; `os_task_queue_wait` blocks, with no timeout, until every task queued before it has run. libobs
  itself uses one (`obs->destruction_task_thread`). It needs no `obs_startup`.
- `src/providers/os.h` `pl_stop_create`, `pl_stop_set`, `pl_stop_is_set`, `pl_stop_destroy`, `pl_utc_now_ms`.
- `src/providers/provider-kinds.h` `pl_list_fetch_api` and `src/providers/provider-list.c` `platform_api`,
  `pl_list_provider_use_fetch_api`: the stand-in fetcher seam this card copies under its own name.
- `tests/test-provider-list.c` `stub_open`, `stub_read`, `stub_close`, `stub_api`: a stand-in fetcher, with a
  hanging route that ends on the stop.
- `src/providers/fetch.h` `pl_fetch_info` (`status` is 0 when no response came).
- `src/plugin-main.c` `obs_module_load`, `obs_module_free_locale`, `obs_module_unload`.
- `src/ui/playlist-dock.cpp` `on_frontend_event`, `teardown`: a frontend callback that removes itself at
  `OBS_FRONTEND_EVENT_EXIT`.
- `tests/obs/run-harness.sh` (the configuration section) and `tests/obs/run-harness.ps1` (`$userIni`,
  `$userIniBackup`, and the `finally` block that restores it).
- `tests/check-help-row.cmake`: how a CMake script pins wiring in the source.

**Know this first**
- OBS calls `obs_module_free_locale` before `obs_module_unload`, and sends `OBS_FRONTEND_EVENT_EXIT` before both. The
  check never looks up a text, so the order is safe, but it is stopped at the first of the three anyway (design).
- `obs_module_config_path(PL_UPDATE_STORE_FILE)` gives `<OBS config>/plugin_config/obs-playlister/update-check.json`
  (OBS 33.0.0 `obs_module_get_config_path`, and its frontend/OBSApp.cpp names obs-studio/plugin_config). OBS does
  not create the folder; `pl_update_store_save` does (Sprint 1).
- No timer of any kind: a check is one task, queued by a moment. Nothing waits for the next day; the next moment
  asks `pl_update_due`.
- Two locks: the state lock guards the in-memory state and is never held during a fetch, a file write or a call
  into the queue that waits; the save lock is held around each whole save (snapshot, then write), so two saves never
  interleave and the last one written is the newest state.
- `src/obs/updater.c` stays free of Playlister-only code, so Midi Fadester can copy it with its own prefix: it uses
  `src/obs/update-check.h` (Sprint 1), the fetch functions of `src/providers/fetch.h`, `pl_stop_create`,
  `pl_stop_set`, `pl_stop_is_set`, `pl_stop_destroy` and `pl_utc_now_ms` of `src/providers/os.h`, `obs_log` (`plugin-support.h`, from the
  OBS plugin template) and libobs. Its stand-in table is its own `struct pl_update_fetch_api`, not
  `pl_list_fetch_api` (`src/providers/provider-kinds.h` is Playlister's).
- The CI harness (`run-harness.sh`) starts a real OBS with its configuration under `XDG_CONFIG_HOME`; without a
  switched-off file it would ask GitHub at every CI run.

**Steps**
1. New `src/obs/updater.h` (`extern "C"` guards; includes `<stdbool.h>`, `<stddef.h>`, `<stdint.h>`,
   `"providers/fetch.h"`), each declaration with a one-line comment:
   - `struct pl_update_fetch_api { open; get_info; read; close; };` with the same four member types as
     `pl_list_fetch_api` in `src/providers/provider-kinds.h`.
   - `bool pl_updater_open(const char *store_path, const char *own_version);` reads the store, keeps both strings,
     creates the stop; no thread yet. False, with `update check: could not start` in the log and nothing kept, when
     `store_path` is NULL or empty, when `own_version` is NULL, empty, `PL_VERSION_TEXT_SIZE` bytes or longer, or
     does not parse with `pl_version_parse`, or when the stop cannot be made. Calling it while open does nothing and
     returns true.
   - `bool pl_updater_is_open(void);`
   - `void pl_updater_moment(void);` a moment that may start a check (OBS finished loading; from Sprint 3 also
     Properties built and the panel shown). Any thread; it never waits for a check.
   - `bool pl_updater_enabled(void);` and `void pl_updater_set_enabled(bool on);` (the second saves the file on the
     calling thread, the UI thread at the click).
   - `bool pl_updater_newer(char *version, size_t size);` true, with "x.y.z" in `version`, when open, on, and
     `latest_seen` is newer than the own version (`pl_version_is_newer`). A NULL `version` or a `size` below
     `PL_VERSION_TEXT_SIZE`: false, nothing written. Any other false sets `version[0]` to NUL.
   - `void pl_updater_close(void);` stops the check that runs, destroys the queue (which joins), frees; any number of
     times.
   - Under `#ifdef PL_UPDATER_TEST_HOOKS`: `void pl_updater_use_fetch_api(const struct pl_update_fetch_api *api);`
     (NULL: the platform's), `void pl_updater_set_clock_for_test(int64_t (*clock)(void));` (NULL:
     `pl_utc_now_ms() / 1000`), and `void pl_updater_wait_for_test(void);` (`os_task_queue_wait` on the queue when
     there is one, outside the state lock; it returns at once when there is none). The fetch table and the clock set
     through these hooks stay set across `pl_updater_close` and `pl_updater_open`; only a call with NULL resets them.
2. New `src/obs/updater.c`: one static state under a `pthread_mutex_t state_lock` (`PTHREAD_MUTEX_INITIALIZER`), and
   a second `pthread_mutex_t save_lock`: `bool open`; `struct pl_update_store store`; `char *path`;
   `char own[PL_VERSION_TEXT_SIZE]`; `char agent[64]` (`PL_UPDATE_AGENT_NAME "/" own`); `bool checking`;
   `os_task_queue_t *queue` (NULL until the first check is due); `struct pl_stop *stop`; the fetch table (default
   `{pl_fetch_open, pl_fetch_get_info, pl_fetch_read, pl_fetch_close}`) and the clock. The fetch table and the clock
   are not part of what `pl_updater_close` clears (step 9).
3. `save_store()`, a static helper: lock `save_lock`; under `state_lock` copy `store` and `path`; unlock
   `state_lock`; `pl_update_store_save(path_copy, &copy)`; a false result logs
   `update check: could not write <path>`; unlock `save_lock`. Every save goes through it. A failed save is not
   retried: the next save writes the whole state again.
4. `pl_updater_open`: when open, return true. Check the arguments first (step 1): a bad one logs
   `update check: could not start` and returns false. Then `pl_update_store_load` on the calling thread (the UI thread
   at load), copy the strings, `pl_stop_create()`; when that is NULL free the copies, log
   `update check: could not start` and return false. Set `open` last.
5. `pl_updater_moment`: under `state_lock`, when `open`, `store.enabled`, not `checking` and
   `pl_update_due(&store, clock())`: when `queue` is NULL, `queue = os_task_queue_create()`; when it is still NULL
   log `update check: could not start its thread` and return. Then keep the old `store.last_check`, set
   `checking`, set `store.last_check` to the clock, and call `os_task_queue_queue_task(queue, check_task, NULL)`.
   When that returns false, put the old `last_check` back, clear `checking`, and log
   `update check: could not queue the check`. Nothing else; it never waits.
6. `check_task(void *unused)` (one check, on the queue's thread): first, when the stop is set
   (`pl_stop_is_set`, the updater is closing), return at once: no save, no log, no open (no test can hold a task in the queue before it starts; the review checks this; close clears `checking` and
   the rest). Else `save_store()`, so `last_check` is on disk
   before the request; log `update check: asking GitHub for the newest version`. Options:
   `pl_fetch_default_options`, then `user_agent` = `agent`, `stop` = the stop, `deadline_ms` = 15000, `connect_ms` =
   10000, `receive_ms` = 15000, `max_redirects` = 0, `accept` = `PL_UPDATE_ACCEPT`, `no_cookies` = true. Open
   `PL_UPDATE_API_URL` through the fetch table; keep `status` = `get_info(fetch)->status`; on OK read with limit
   `PL_UPDATE_MAX_REPLY`, prefix false; close it on every path and free the body.
7. The answer, under `state_lock` unless it is a log line:
   - `PL_FETCH_CANCELLED` (the stop at exit, before or after a status came) logs nothing, whatever the status. Its
     `last_check` follows the two rules below like any other result.
   - `status` 0 (no HTTP status at all: name lookup, connect, TLS, timeout, or the stop at exit): set
     `store.last_check` to the check's start `- PL_UPDATE_DAY_S + PL_UPDATE_RETRY_S`, so the next moment an hour or
     more later asks again. Log `update check: no answer; trying again in an hour` (not for
     `PL_FETCH_CANCELLED`).
   - Any other result than OK with a status (3xx refused, 403, 429, 5xx, a failed read; not `PL_FETCH_CANCELLED`):
     log
     `update check: failed (result %d, HTTP status %u)` with `(int)result` (the number of `enum pl_fetch_result`)
     and `(unsigned)status`. `last_check` keeps the full day.
   - A body `pl_update_parse_reply` refuses: log `update check: the reply had no usable version`.
   - Else log `update check: the newest version is <x.y.z>`, and only when `store.enabled` and the stop is not set,
     copy it to `store.latest_seen`.
   Then clear `checking` and call `save_store()`. Nothing is shown anywhere.
8. `pl_updater_set_enabled`: under `state_lock`, when `open` and the value changes, set it; then `save_store()` on
   the calling thread. A check that runs goes on; its answer is not kept when the switch is off (step 7).
   `pl_updater_enabled` returns `open && store.enabled`.
9. `pl_updater_close`: under `state_lock`, when `open`: set it false and take `queue` (set it NULL); unlock. Then
   `pl_stop_set(stop)` and `os_task_queue_destroy(queue)` (NULL is fine): a running check ends on the stop, saves,
   and the queue's thread is joined. Then `pl_stop_destroy(stop)`, free `path`, and clear the store, `own`, `agent`
   and `checking`. It leaves the fetch table and the clock as they are (test hooks, step 1). A second call finds
   `open` false and does nothing.
10. `src/plugin-main.c`: include `<obs-frontend-api.h>`, `"obs/updater.h"` and `"obs/update-check.h"`. Add
    `static bool g_updater_callback;` and `static void updater_event(enum obs_frontend_event event, void *unused)`:
    `OBS_FRONTEND_EVENT_FINISHED_LOADING` calls `pl_updater_moment();`; `OBS_FRONTEND_EVENT_EXIT` calls
    `pl_updater_close();`, then `obs_frontend_remove_event_callback(updater_event, NULL);` and clears the flag.
11. `src/plugin-main.c` `obs_module_load`, after `pl_dock_load();`: `char *store = obs_module_config_path(PL_UPDATE_STORE_FILE);`,
    `if (store) pl_updater_open(store, PLUGIN_VERSION);`, `bfree(store);`, then
    `obs_frontend_add_event_callback(updater_event, NULL);` and set the flag.
12. `src/plugin-main.c` `obs_module_free_locale`: `pl_updater_close();` as its first line. `obs_module_unload`: after
    `pl_dock_unload();`, remove the callback when the flag is set (clear it), then `pl_updater_close();`.
13. `CMakeLists.txt` `target_sources`: `src/obs/updater.h` and `src/obs/updater.c` after `src/obs/update-check.c`.
14. `tests/CMakeLists.txt`, after the first `foreach` below the `test-fetch` block (the one that links
    `plugin-support` to `test-fetch`): the comment "# The update check against a stand-in fetcher on libobs's task
    queue: on, off, the 24 h rule, the hour after no answer, the answer kept, a stop within 1 s (R-ID-4). No request
    leaves the test." and a `test-updater` from `test-updater.c`, `"${CMAKE_SOURCE_DIR}/src/obs/updater.c"`,
    `"${CMAKE_SOURCE_DIR}/src/obs/update-check.c"`, `${_core}/version.c`, `${_core}/text.c`, `${_core}/url.c`, plus on Windows `${_providers}/fetch-winhttp.c` and
    `${_providers}/os-win.c`, elsewhere `${_providers}/fetch-curl.c` and `${_providers}/os-posix.c`;
    `target_compile_definitions(test-updater PRIVATE PL_UPDATER_TEST_HOOKS)`; link `plugin-support`, and `winhttp`
    on Windows or `CURL::libcurl Threads::Threads` elsewhere.
15. New `tests/check-update-wiring.cmake` (run with `-DSOURCE_DIR`), each failure a `FATAL_ERROR` that names what is
    missing: `src/plugin-main.c` has `OBS_FRONTEND_EVENT_FINISHED_LOADING`, `pl_updater_moment();`,
    `OBS_FRONTEND_EVENT_EXIT` and `obs_module_config_path(PL_UPDATE_STORE_FILE)`; in the body of
    `obs_module_free_locale`, `pl_updater_close();` comes before `pl_text_set_lookup(NULL);`; the body of
    `obs_module_unload` has `pl_updater_close();`. `src/obs/updater.c` has `os_task_queue_create(` and
    `os_task_queue_destroy(`, and none of `pl_text(`, `obs_module_text(`, `os_sleep`, `Sleep(`, `pl_thread_start(`,
    `provider-kinds.h`. Read the files with CR removed, as `tests/check-help-row.cmake` does. Register it after
    `check-help-row` as `add_test(NAME check-update-wiring COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-update-wiring.cmake")`.
16. `tests/obs/run-harness.sh`, after the `mkdir -p "${config}/basic/scenes" ...` line: the comment "# the update check
    stays off: no test asks GitHub" and `mkdir -p "${config}/plugin_config/obs-playlister"` and
    `printf '{"enabled": false}\n' > "${config}/plugin_config/obs-playlister/update-check.json"`.
17. `tests/obs/run-harness.ps1`: beside `$userIni`, `$updateFile = Join-Path $ObsRoot
    'config\obs-studio\plugin_config\obs-playlister\update-check.json'` and `$updateBackup = "$updateFile.harness-backup"`,
    with the same "a backup from an earlier run exists" throw. In the `try` after the user.ini block: if the file
    exists copy it to the backup, else set `$updateCreated = $true` and create its folder; then write
    `{"enabled": false}` with `[IO.File]::WriteAllText(..., (New-Object Text.UTF8Encoding $false))`. In `finally`,
    after the user.ini restore: restore and remove the backup when it exists, else delete the file when
    `$updateCreated`, each in its own `try` with a `warning:` line, as the user.ini restore does.
18. Run the formatters on the changed files.

**New:** `src/obs/updater.h`, `src/obs/updater.c`, `tests/test-updater.c`, `tests/check-update-wiring.cmake`, `pl_update_fetch_api`, `pl_updater_open`, `pl_updater_is_open`, `pl_updater_moment`, `pl_updater_enabled`, `pl_updater_set_enabled`, `pl_updater_newer`, `pl_updater_close`, `pl_updater_use_fetch_api`, `pl_updater_set_clock_for_test`, `pl_updater_wait_for_test`, `PL_UPDATER_TEST_HOOKS`, `state_lock`, `save_lock`, `save_store`, `check_task`, `updater_event`, `g_updater_callback`, `wait_entered`, `test-updater`, `check-update-wiring`, `$updateFile`, `$updateBackup`, `$updateCreated`.

**Keep as is**
- The dock's own frontend callback (`on_frontend_event` in `src/ui/playlist-dock.cpp`): the updater has its own and
  does not need the dock (agy review point 5).
- `obs_module_free_locale` and `obs_module_unload` keep `pl_provider_reaper_shutdown`, `pl_text_set_lookup(NULL)`
  and `pl_help_open_shutdown` in their places (`check-help-row` reads the latter).
- `pl_thread_start` and the 256 KB worker stack of the providers (R-THR-2): the update check does not use them.
- `run-harness.ps1`'s other backups and restores, and the `--disable-updater` argument (that is OBS's own updater).

**Tests to write**
- `tests/test-updater.c`, with a stand-in `struct pl_update_fetch_api` like `tests/test-provider-list.c` `stub_api`
  (its own `struct pl_fetch`, a counter of opens, the last options and URL seen, a reply body, a result and a status
  it can set and that `get_info` reports, an "entered" flag, and a "hang" mode that waits
  `pl_wait(options->stop, NULL, 30000)` and returns `PL_FETCH_CANCELLED` with status 0), a clock the test sets, and
  the store file in a temp folder named for the run. Own version "1.9.0". The test sets the stand-in table and its
  clock once, before the first open, and never resets them. After each `pl_updater_moment`,
  `pl_updater_wait_for_test()` runs before the test looks. It shows, in this order:
  1. Off: a store file with `{"enabled": false}`; open; moment: 0 opens; `pl_updater_newer` false; close.
  2. Fresh: delete the file; clock T = 1800000000; open; `pl_updater_enabled` true; reply `{"tag_name":"1.10.0"}`;
     moment: 1 open, to `PL_UPDATE_API_URL`, with `user_agent` "obs-playlister/1.9.0", `accept` `PL_UPDATE_ACCEPT`,
     `no_cookies` true, `deadline_ms` 15000, `connect_ms` 10000, `receive_ms` 15000, `max_redirects` 0 and a `stop`;
     `pl_updater_newer` true with "1.10.0".
  3. Clock + 3600: moment: still 1 open. Clock + 86400 from the first: 2 opens. Clock set back below the last check:
     3 opens.
  4. Each of these leaves `latest_seen` at "1.10.0", `pl_updater_newer` true, and the next moment (clock + 86400
     each time) adds exactly one open: result `PL_FETCH_HTTP_STATUS` with status 403; status 429;
     `PL_FETCH_TOO_MANY_REDIRECTS` with status 301; a read that returns `PL_FETCH_TOO_LARGE` with status 200; body
     `{`; body `{"tag_name":"1.10"}`.
  5. No answer, retry in an hour: clock + 86400 = S, result `PL_FETCH_NETWORK_ERROR` with status 0, moment: one open
     more, and `pl_update_store_load` of the file gives `last_check` = S - 86400 + 3600. Clock S + 3599: moment adds
     no open. Clock S + 3600: one open more (answer 403 now). Clock S + 3600 + 3600: no open (an HTTP status kept
     the day).
  6. Same and older: clock + 86400 before each, reply "1.9.0", then "v1.8.5": `pl_updater_newer` false after each.
  7. Restart: reply "1.10.0", clock + 86400, moment: one open more; close; `pl_update_store_load` of the file shows
     `last_check` equal to the clock and `latest_seen` "1.10.0". Open again with the clock 60 s later:
     `pl_updater_newer` true at once, and a moment leaves the stand-in's open counter where it was (the reopened
     updater still uses the stand-in).
  8. Switch: `pl_updater_set_enabled(false)`: `pl_updater_newer` false at once, and `pl_update_store_load` of the
     file at once (no wait) has `enabled` false: the click saved it. A moment a day later adds no open. Close; open;
     `pl_updater_enabled` false; `pl_updater_set_enabled(true)`: `pl_updater_newer` true again; clock + 86400,
     moment: the counter goes up by exactly one.
  9. Deep JSON: body of 2000 `[` characters, clock + 86400, moment: no crash, `pl_updater_newer` unchanged, one open
     more (`pl_update_parse_reply` refuses it before parsing, Sprint 1).
  10. Stop: "hang" mode, clock + 86400 = H, moment; `wait_entered()`, a helper in the test, polls the "entered" flag
      every 10 ms (`os_sleep_ms(10)`) for up to 5000 ms (a starting value: the task starts at once; if it ever times
      out on a busy PC, raise it to 15000 and log it) and must be true. `pl_updater_close` returns in under 1000 ms
      (`os_gettime_ns`); the stand-in saw its stop; the file's `last_check` is H - 86400 + 3600 (a stop has no
      status).
  11. After that close: a moment adds no open; `pl_updater_newer` false; a second `pl_updater_close` does nothing.
  12. Lazy queue: delete the file; open with the switch off (`{"enabled": false}` written first); moments; close:
      0 opens, and `pl_updater_wait_for_test()` returned at once each time (no queue was made).
  13. Bad arguments, while closed: `pl_updater_open` with a NULL path, with "", with a NULL own version, with "",
      with "1.9" and with a 20-character version each returns false, and `pl_updater_is_open` stays false.
      `pl_updater_newer(NULL, 32)` is false; with a 4-byte buffer holding "abc" it is false and the buffer still
      holds "abc".
  14. `bnum_allocs()` is back where it started; the temp files and folders are removed, `update-check.json.bak`
      and `update-check.json.tmp` included.
- `tests/check-update-wiring.cmake` (registered as `check-update-wiring`): must pass on the new code. Before step 12
  it must fail with its message about `pl_updater_close();` in `obs_module_free_locale`.
- Run: `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure -R "test-updater|check-update-wiring|check-help-row|test-update-check"`, then the full card check.

**Done when**
- The card check passes, with `test-updater` and `check-update-wiring` in it.
- `git grep -n "QTimer\|os_sleep\|Sleep(\|pl_thread_start\|provider-kinds" src/obs/updater.c` prints nothing.

**If something doesn't fit:** if `os_task_queue_wait` cannot be used from the test (for example it hangs because a
task never ends), give the test its own "done" counter that `check_task` bumps under `PL_UPDATER_TEST_HOOKS` and poll
it like `wait_entered`, and log it. If `os_task_queue_*` cannot be linked on one platform, keep the same design with
one `pl_thread_start` thread per check (started by the moment, joined by the next moment and by close), log it as a
difference from the design, drop `pl_thread_start(` from the "Done when" grep and from `check-update-wiring`, and
keep every test. If the Windows harness change does not fit `run-harness.ps1`,
change only `run-harness.sh` (the CI one) and write in update-kit/RUN-LOG.md that the Windows harness asks GitHub
once per run.

#### Sprint 3: The Tools-menu switch and the line in Properties and the panel

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `471cf6f`.
Expect to adjust them.

**What people will see:** OBS's **Tools** menu has a checked item "Playlister: check for updates once a day". When a
newer version is known, a source's Properties shows "Playlister 1.11.0 is out. Download" (for example) just above the version
line, and the Playlist panel shows the same line under its Properties and Help buttons. **Download** opens the
release page. Unchecking the item hides both lines (the panel's within a quarter second; Properties the next time it
is built). All of it in 13 languages.

**Needs first:** Sprint 2.

**Read first**
- `src/obs/playlister-source.c` `mps_properties` (its end: the hotkeys line, the version line built from
  `T_PLUGIN_VERSION`, then `pl_help_button_add`) and the `S_PLUGIN_VERSION` define. This file is CRLF.
- `src/obs/help-button.c` `no_browser_text`, `cat_escaped`: how an info text carries a link (OBS shows it in a
  QLabel that opens links).
- `tests/check-help-row.cmake`: it finds `S_PLUGIN_VERSION, version.array` in `mps_properties` and allows no property
  after the Help rows.
- `src/ui/playlist-dock-view.hpp` and `src/ui/playlist-dock-view.cpp` `PlaylistDockView` (constructor: `notice_`, the `footer` row, the `body`
  layout), `showNotice`, `pills`.
- `src/ui/playlist-dock.cpp` `PlaylistDockController` `onShown`, `tick`, `openHelp`, `dock_help_waited`;
  `pl_dock_load`.
- `tests/test-dock-view.cpp` `testFit`, `fillNow`, `showNarrow`, `saveShot`, `main`.
- `src/core/text.h` `pl_text`, `pl_text_cat`; `data/locale/en-US.ini` (its last line, `Dock.ItemGone`).
- `tests/CMakeLists.txt` the `test-dock-view` `add_executable` block.

**Know this first**
- `obs_frontend_add_tools_menu_qaction` (OBS 33.0.0, frontend/OBSStudioAPI.cpp) adds a `QAction` to the Tools menu,
  owned by that menu, and returns it as `void *`; it returns NULL when OBS has no frontend.
- OBS's info label reads its text as rich text when it starts with a tag or holds one before the first line break,
  so the line's sentence is escaped and its link is an `<a href>`, as the HelpNoBrowser row does it.
- `check-locale-keys` and `check-locale-files` run in ctest: the four new keys must be in all 13 files in this commit,
  with the same placeholders. `en-US.ini` is CRLF in git; the other 12 are LF.
- `mps_properties` is also called without a source (defaults) and by obs-websocket on its own thread:
  `pl_updater_moment` and `pl_updater_newer` are safe from any thread (Sprint 2).
- The panel's controller reads only while the panel is shown (`tick` every 250 ms); `pl_updater_newer` takes one
  mutex and does no disk call, so it may run on every tick.

**Steps**
1. `src/obs/update-check.h` and `src/obs/update-check.c`: add
   `void pl_update_line_html(struct dstr *out, const char *version, const char *link_colour);` (include
   `<util/dstr.h>`). It appends the escaped text of `pl_text("Update.Available", "%1 %2 is out.")` with %1 =
   `PL_UPDATE_PRODUCT` and %2 = `version` (`pl_text_cat` into a scratch `dstr`, then escape `&`, `<`, `>` and `"` as
   `&amp;` `&lt;` `&gt;` `&quot;`), then `" <a href=\"" PL_UPDATE_PAGE_URL "\""`, then, when `link_colour` is
   not NULL, ` style="color: <link_colour>;"`, then `>`, the escaped `pl_text("Update.Download", "Download")`, and
   `"</a>"`. Properties passes NULL (OBS colours its links); the panel passes its gold. An inline style on the anchor
   is the one way: the panel has a style sheet (`panelStyleSheet`), and a palette set on a widget under a style
   sheet is not reliably used for rich-text links. Include `"core/text.h"`.
2. `data/locale/*.ini`, all 13 files: append these four lines after `Dock.ItemGone`, keeping each file's line ends:
   | File | `Update.ToolsCheckDaily` | `Update.Available` | `Update.Download` | `Update.NoBrowser` |
   |---|---|---|---|---|
   | en-US | Playlister: check for updates once a day | %1 %2 is out. | Download | No web browser opened. The download page is at %1 |
   | de-DE | Playlister: einmal täglich nach Updates suchen | %1 %2 ist erschienen. | Herunterladen | Es wurde kein Webbrowser geöffnet. Die Download-Seite finden Sie unter %1 |
   | es-ES | Playlister: buscar actualizaciones una vez al día | Ya está disponible %1 %2. | Descargar | No se abrió ningún navegador web. La página de descarga está en %1 |
   | fr-FR | Playlister : rechercher des mises à jour une fois par jour | %1 %2 est disponible. | Télécharger | Aucun navigateur web ne s’est ouvert. La page de téléchargement se trouve à l’adresse %1 |
   | it-IT | Playlister: cerca aggiornamenti una volta al giorno | È uscito %1 %2. | Scarica | Non si è aperto nessun browser web. La pagina di download è su %1 |
   | ja-JP | Playlister: 1 日 1 回アップデートを確認 | %1 %2 が公開されました。 | ダウンロード | Web ブラウザーが開きませんでした。ダウンロードページはこちらにあります: %1 |
   | ko-KR | Playlister: 하루에 한 번 업데이트 확인 | %1 %2 버전이 나왔습니다. | 다운로드 | 웹 브라우저가 열리지 않았습니다. 다운로드 페이지 주소: %1 |
   | nl-NL | Playlister: één keer per dag op updates controleren | %1 %2 is uit. | Downloaden | Er is geen webbrowser geopend. De downloadpagina staat op %1 |
   | pt-BR | Playlister: procurar atualizações uma vez por dia | %1 %2 já está disponível. | Baixar | Nenhum navegador foi aberto. A página de download está em %1 |
   | ru-RU | Playlister: проверять обновления раз в день | Вышла версия %1 %2. | Скачать | Браузер не открылся. Страница загрузки находится здесь: %1 |
   | tr-TR | Playlister: güncellemeleri günde bir kez denetle | %1 %2 çıktı. | İndir | Web tarayıcısı açılmadı. İndirme sayfası şu adreste: %1 |
   | zh-CN | Playlister：每天检查一次更新 | %1 %2 已发布。 | 下载 | 未能打开网页浏览器。下载页面位于 %1 |
   | zh-TW | Playlister：每天檢查一次更新 | %1 %2 已發布。 | 下載 | 無法開啟網頁瀏覽器。下載頁面位於 %1 |
   Each line is `Key="Value"`, as the files write them.
3. New `src/ui/update-menu.h` (`extern "C"` guards) with `void pl_update_menu_load(void);` and new
   `src/ui/update-menu.cpp`: return when `!QApplication::instance()` or `!pl_updater_is_open()`; take
   `obs_frontend_add_tools_menu_qaction(pl_text("Update.ToolsCheckDaily", "Playlister: check for updates once a day"))`
   as a `QAction *`; return on NULL; `setCheckable(true)`, `setChecked(pl_updater_enabled())`, and connect
   `QAction::toggled` to a lambda that captures nothing and calls `pl_updater_set_enabled(on)`.
4. `src/plugin-main.c` `obs_module_load`: include `"ui/update-menu.h"`; call `pl_update_menu_load();` right after
   the `pl_updater_open` call of Sprint 2.
5. `src/obs/playlister-source.c`: include `"update-check.h"` and `"updater.h"`; add the define
   `S_UPDATE_LINE "update_line"` beside `S_PLUGIN_VERSION`, with the comment "the newer-version line (R-ID-4), an info
   text; no setting". In `mps_properties`, just before the "R-LIST-6: which version is running" comment: call
   `pl_updater_moment();`, then when `pl_updater_newer(newer, sizeof(newer))` (a `char newer[PL_VERSION_TEXT_SIZE]`)
   build `struct dstr line` with `pl_update_line_html(&line, newer, NULL)`,
   `obs_properties_add_text(props, S_UPDATE_LINE, line.array, OBS_TEXT_INFO);` and `dstr_free(&line);`. Write the
   call on one line exactly as `obs_properties_add_text(props, S_UPDATE_LINE, line.array, OBS_TEXT_INFO);`. Add "a
   newer version when one is out" before "the version" in the comment above `mps_properties`. Keep CRLF.
6. `tests/check-help-row.cmake`: after finding `_version`, find `S_UPDATE_LINE, line.array` as `_update`; fail with
   "help row: the update line must come before the version line" when it is missing or not before `_version`.
   Update the final status message to "update line, version, Help, HelpNoBrowser, last; ...".
7. `src/ui/playlist-dock-view.hpp`: a member `QLabel *update_;`, a getter `QLabel *updateLabel() const`, a method
   `void setUpdateLine(const QString &version);` (comment: "the newer-version line under the footer; an empty version
   hides it; the same version again changes nothing"), a member `QString updateVersion_;`, and the signal
   `void updatePressed();` in `Q_SIGNALS` (comment: "the line's Download link; it carries no address").
8. `src/ui/playlist-dock-view.cpp` constructor: make `update_` with object name `plDockUpdate`, `dockFont(8, false)`,
   word wrap, `Qt::RichText`, `setOpenExternalLinks(false)`, text interaction
   `Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard`, size policy `QSizePolicy::Ignored,
   QSizePolicy::Preferred` (as `notice_`), the colour `lilac` by style sheet, hidden. Keep
   `gold.name()` in a new member `QString linkColour_` for step 9. Add it with `body->addWidget(update_);` between `body->addLayout(footer);` and
   `body->addWidget(notice_);`. Connect `QLabel::linkActivated` to a lambda that emits `updatePressed()` and ignores
   the address.
9. `PlaylistDockView::setUpdateLine`: return when `version == updateVersion_`; keep it; empty: clear and hide;
   else build the text with `pl_update_line_html(&line, version.toUtf8().constData(),
   linkColour_.toUtf8().constData())`, set it, show. Include
   `"obs/update-check.h"`.
10. `src/ui/playlist-dock.cpp`: include `"obs/updater.h"` and `"obs/update-check.h"`. `onShown(true)` calls
    `pl_updater_moment();` before its `tick();`. `tick()` first calls a new private `refreshUpdateLine()`:
    `char version[PL_VERSION_TEXT_SIZE]` and `view_->setUpdateLine(pl_updater_newer(version, sizeof(version)) ?
    QString::fromUtf8(version) : QString());`. In the constructor connect `PlaylistDockView::updatePressed` to a new
    private `openUpdatePage()`.
11. `openUpdatePage`: log `update check: opening <PL_UPDATE_PAGE_URL>`; `pl_help_open(PL_UPDATE_PAGE_URL,
    dock_update_waited, nullptr)`; on `PL_HELP_OPEN_FAILED` log a warning and `showNotice` the text of
    `pl_text("Update.NoBrowser", "No web browser opened. The download page is at %1")` with %1 = the address
    (`pl_text_cat`), as `openHelp` does. New `dock_update_waited(void *ctx, bool ok)` beside `dock_help_waited` logs
    `update check: no web browser opened` when not ok.
12. `CMakeLists.txt` `target_sources`: `src/ui/update-menu.h` and `src/ui/update-menu.cpp` after
    `src/ui/playlist-dock.cpp`. `tests/CMakeLists.txt` `test-dock-view`: add `"${CMAKE_SOURCE_DIR}/src/obs/update-check.c"`
    and `"${_core}/version.c"` to its sources.
13. `tests/check-update-wiring.cmake`: also require `obs_frontend_add_tools_menu_qaction(` and `setCheckable(true)` in
    `src/ui/update-menu.cpp`, `pl_update_menu_load();` after `pl_updater_open(` in `src/plugin-main.c`, and
    `pl_updater_moment();` and `pl_help_open(PL_UPDATE_PAGE_URL` in `src/ui/playlist-dock.cpp`.
14. Run the formatters on the changed files.

**New:** `src/ui/update-menu.h`, `src/ui/update-menu.cpp`, `pl_update_menu_load`, `pl_update_line_html`, `S_UPDATE_LINE`, `update_line`, `Update.ToolsCheckDaily`, the keys Update.Available and Update.Download, `Update.NoBrowser`, `update_`, `updateLabel`, `setUpdateLine`, `updateVersion_`, `linkColour_`, `link_colour`, `updatePressed`, `plDockUpdate`, `refreshUpdateLine`, `openUpdatePage`, `dock_update_waited`, `testUpdateLine`, `test_line_html`, `dock-update.png`.

**Keep as is**
- The version line and the Help rows stay the last rows of Properties, in that order (R-LIST-6, R-UX-24,
  `check-help-row`); the update line is added only when a newer version is known, so Properties is unchanged
  otherwise.
- `pills()` keeps its 11 pills: the line is a label, not a pill. `notice_` stays the last widget and keeps its 10 s.
- The view reads no OBS or updater state itself: `setUpdateLine` gets the version from the controller, which polls
  on the UI thread as R-DOCK-6 says. (`pl_update_line_html` uses only `dstr` and `pl_text`; `test-dock-view`
  already links `OBS::libobs`, so linking `src/obs/update-check.c` there needs nothing more.)
- No `OBS_BUTTON_URL` anywhere (`check-help-row` forbids it).

**Tests to write**
- `tests/test-update-check.c` `test_line_html`: with no lookup set, `pl_update_line_html(&out, "1.10.0", NULL)` gives
  exactly `Playlister 1.10.0 is out. <a href="https://github.com/jbrick2070/obs-playlister/releases/latest">Download</a>`.
  With a lookup (`pl_text_set_lookup`) that returns `<b>%2</b> & %1` for `Update.Available` and `"Get"` for
  `Update.Download`, it gives `&lt;b&gt;1.10.0&lt;/b&gt; &amp; Playlister <a href="...">&quot;Get&quot;</a>`; set the
  lookup back to NULL. With `"#e9a84a"` as the colour, the anchor is
  `<a href="https://github.com/jbrick2070/obs-playlister/releases/latest" style="color: #e9a84a;">Download</a>`.
- `tests/test-dock-view.cpp` `testUpdateLine`: a new view (`en-US`, no lookup): `updateLabel()->isHidden()`;
  `setUpdateLine("1.10.0")`: not hidden, `textFormat()` is `Qt::RichText`, `openExternalLinks()` false, the text holds
  "Playlister 1.10.0 is out.", `href="https://github.com/jbrick2070/obs-playlister/releases/latest"` and
  `style="color: #` (the gold); emitting the
  label's `linkActivated` with `https://example.invalid/` gives exactly one `updatePressed`; `setUpdateLine(QString())`
  hides it; `pills().size()` is 11. Then `fillNow`, `setUpdateLine("1.10.0")`, `showNarrow`, `saveShot(&view,
  "dock-update.png")`. Call it in `main` after `testTransport()`.
- Change `tests/test-dock-view.cpp` `testFit`: after `fillNow(view, 1)` add `view.setUpdateLine(QStringLiteral("10.100.1000"));`,
  and after `showNarrow` require the label is not hidden. The existing 320 px checks then cover the line in all 13
  languages.
- Change `tests/check-help-row.cmake` (step 6): it now also fails when the update line is missing from
  `mps_properties` or comes after the version line.
- Run: `ctest --test-dir build_x64 -C RelWithDebInfo --output-on-failure -R "test-dock-view|test-update-check|check-help-row|check-update-wiring|check-locale"`, then the full card check.

**Done when**
- The card check passes, `check-locale-keys` and `check-locale-files` included.
- `test-dock-view` prints the 13 "measured" lines with the update line shown, and no FAIL.
- update-kit/screens/dock-update.png shows the line under the Properties and Help pills, wrapped, nothing cut, the
  link in gold.

**If something doesn't fit:** if `dock-update.png` shows the link in another colour than gold, put the style on a
`<span>` inside the anchor instead (`<a href="..."><span style="color: ...;">Download</span></a>`), change the
`test_line_html` expectation to match, and log it. If the rich-text label cannot pass `testFit` at 320 px, show the sentence and the
link on two lines (the link alone on the second) and log it. If the Tools item cannot be made checkable, ship the
Properties and panel lines and log the menu as BLOCKED; the switch is then the `enabled` key in `update-check.json`
only, and Sprint 4 says so.

#### Sprint 4: Requirements, README, TESTING and CHANGELOG

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has written or run this code. The steps come from reading the code at commit `471cf6f`.
Expect to adjust them.

**What people will see:** README says what the check sends and where to turn it off; the requirements carry the
one exception to "no cloud services"; TESTING.md has the hand checks; the changelog has the line.

**Needs first:** Sprint 3.

**Read first**
- `REQUIREMENTS.md` rows R-ID-4, R-REM-5, R-BEH-1, R-LIST-6, R-DOCK-4 (each one long line in a table).
- `README.md` sections "Playlist panel" and "Languages".
- `TESTING.md` sections "Playlist dock (1.9.0)" and "Known residual risks".
- `CHANGELOG.md` its top, down to `## [1.9.0] - 2026-12-18`.
- `src/obs/updater.c` the log lines Sprint 2 wrote (the TESTING rows name them).

**Know this first**
- These four files are LF in git (CRLF only in the working tree). Each table row stays one line.
- Never write that any of it was tried in OBS or on a computer by a person. The changelog says that nobody has.
- `pr-pull.yaml` ignores changes to .md files only when nothing else changed; the pull request has code, so CI runs.

**Steps**
1. `REQUIREMENTS.md` R-ID-4: at the end of its text, before ` |`, add: "One exception (2026-12-18): once a day, while
   **Tools → Playlister: check for updates once a day** is on (the default), Playlister asks GitHub
   (`https://api.github.com/repos/jbrick2070/obs-playlister/releases/latest`, HTTPS, no cookies,
   `User-Agent: obs-playlister/<version>`) for the number of its newest version and sends nothing else; GitHub sees
   the IP address, as with any web page. `update-check.json` in OBS's plugin settings folder keeps `enabled`,
   `last_check` and `latest_seen`. A newer version shows one line above the version line in Properties (R-LIST-6)
   and under the panel's footer (R-DOCK-4); its link opens the fixed release page. Each check is one task on libobs's task queue
   (`src/obs/updater.c`; the queue is made when the first check is due), queued when OBS has finished loading, when
   Properties is built and when the panel is shown, never by a timer. At OBS's exit the check's stop is set and the
   queue is destroyed, which joins it, before the texts are freed. No redirect is followed. A check that gets no HTTP
   status at all asks again at the first moment an hour later; any status keeps the full day. A failure writes one
   log line and shows nothing. The switch is saved when it is clicked."
2. R-REM-5: at the end, add: "The update check (R-ID-4) uses the same fetch code with two options the list provider
   never sets: `accept` (an `Accept` header, there `application/vnd.github+json`) and `no_cookies`
   (`WINHTTP_DISABLE_COOKIES`; libcurl keeps no cookie unless asked), and its own limits: 10 s to connect, 15 s
   overall, a 256 KiB body, and `max_redirects` = 0: every redirect is refused (WinHTTP:
   `WINHTTP_OPTION_REDIRECT_POLICY_NEVER`; libcurl: `CURLOPT_MAXREDIRS` 0)."
3. R-BEH-1: at the end, add: "The update check (R-ID-4) is on by default and shows its switch, checked, in OBS's
   Tools menu; turned off, it sends nothing. A failed check shows nothing on screen and writes one line to the OBS
   log, by design: it is a background check that nobody started by hand."
4. R-LIST-6: at the end, add: "While a newer version is known, a line saying so, with a Download link, comes just
   above the version line (R-ID-4)."
5. R-DOCK-4: at the end, add: "Under the footer, a line says when a newer version is out, with a Download link
   (R-ID-4); it is hidden otherwise."
6. `README.md`: a new section after "Playlist panel", before "Languages":
   "## Update check" and the paragraph "Once a day Playlister asks GitHub for the number of its newest version.
   Nothing else is sent; GitHub sees your IP address, as with any web page. When a newer version is out, a line near
   the end of the source's Properties and under the buttons of the Playlist panel says so; **Download** opens the
   release page. Turn it off with **Tools → Playlister: check for updates once a day**."
7. `TESTING.md`: a new section after "Playlist dock (1.9.0)", before "Known residual risks": "## Update check
   (unreleased)", one sentence ("`ctest` checks the version compare, the reply, the file, the check against a
   stand-in fetcher and the panel's line off screen; no test asks GitHub. These items do, on Windows, macOS and
   Linux."), and a table `| # | Check | Expected | Result |` with rows U.1 to U.7, each Result "Pending":
   - U.1: a profile without `plugin_config/obs-playlister/update-check.json`; start OBS with this build → the log has
     `[obs-playlister] update check: asking GitHub for the newest version`, then `update check: the newest version is`
     and a version; the file exists with `enabled`, `last_check` and `latest_seen`.
   - U.2: restart OBS within a day → no `update check: asking` line.
   - U.3: with OBS closed, set `latest_seen` to `99.0.0` in the file; start OBS; open a Playlister's Properties and
     the panel → "Playlister 99.0.0 is out. Download" just above the version line, and under the panel's buttons;
     **Download** in each opens `https://github.com/jbrick2070/obs-playlister/releases/latest`.
   - U.4: uncheck **Tools → Playlister: check for updates once a day** → the panel's line goes within a second;
     Properties opened again has none; after a restart there is no `update check: asking` line and the file says
     `"enabled": false`.
   - U.5: no network, `last_check` set to 0 → one `update check: no answer; trying again in an hour` line, nothing
     on screen, OBS starts as usual, and the file's `last_check` is 82800 s (23 hours) before the time of the line.
   - U.6: quit OBS right after its window appears, with the check asking → OBS closes without a delay; the log has
     no crash and "Number of memory leaks: 0".
   - U.7: OBS in German, then Japanese → the Tools item and the line are translated; in a narrow docked panel the
     line wraps and nothing is cut.
8. `TESTING.md` "Known residual risks": add "- Update check: a stop during a name lookup waits for the system's
   resolver where libcurl is older than 7.87 (macOS 13; R-LNX-11), so OBS's exit can wait longer than 1 s then. No
   test has asked the real GitHub (U.1 to U.7 are pending)."
9. `CHANGELOG.md`: before `## [1.9.0] - 2026-12-18`, add `## [Unreleased]`, a blank line, the sentence "None of it
   has been tried by hand in OBS yet (TESTING.md, \"Update check (unreleased)\")." (with plain quotes, no
   backslashes), a blank line, `### Added`, a blank line, and "- Playlister checks once a day whether a newer version
   is out and says so in a quiet line in Properties and in the Playlist panel, with a Download link to the release
   page. It asks GitHub for the newest version's number and sends nothing else. On by default; turn it off with
   **Tools → Playlister: check for updates once a day**."

**New:** `## [Unreleased]`, `## Update check`, `## Update check (unreleased)`, U.1 to U.7.

**Keep as is**
- Every other requirement row, every released CHANGELOG section, every existing TESTING row and result.
- `buildspec.json` and the version: no raise here (Sprint 5 does it).
- README's Quick start and Install sections.

**Tests to write**
- None: documents only. The card check still runs (nothing in ctest reads these files), and the review reads the
  sentences against Sprints 1 to 3 as built.
- Run: the card check.

**Done when**
- `git show --stat <the card's commit>` (the commit `Sprint 4: Requirements, README, TESTING and CHANGELOG`, found with
  `git log --oneline -1 --grep "Sprint 4:"`) lists only `REQUIREMENTS.md`, `README.md`, `TESTING.md`, `CHANGELOG.md`
  and update-kit files.
- `git grep -n "Update check" README.md TESTING.md CHANGELOG.md` shows the new section, the new section and the new
  sentence; `git grep -n "R-ID-4" REQUIREMENTS.md` shows the row with "One exception (2026-12-18)".
- The card check passes. (The round check and the green CI come after this card, in the round steps; the pull
  request is marked ready after Round 3, "Pushing" 7.)

**If something doesn't fit:** if a row's text no longer matches (another change landed first), add the sentence at
the end of the row as it is now, and log it. If the Tools item was BLOCKED in Sprint 3, write "Turn it off by setting
`enabled` to false in `update-check.json`" in README, R-ID-4 and R-BEH-1 instead of the menu path.

#### Sprint 5: Version 1.10.0 and the release-notes draft

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections. They set the rounds, the testing, the limits and the push for this card.

**Not built yet.** Nobody has run these steps for this release. They follow how 1.9.0 was prepared on 2026-12-18
(commit `ed4cb83`, "Version 1.9.0"), read on `main` at `7a27c16`.

**What people will see:** a build of this branch says "Playlister 1.10.0" in Properties and in the Plugin Manager; the
changelog has its 1.10.0 section; the release notes wait in update-kit/release-1.10.0/notes.md. No tag and no
release yet: after the merge, Claude tags 1.10.0 and publishes on the owner's go.

**Needs first:** Sprints 1 to 4 committed (full or smaller version) and Round 2's CI green.

**Read first**
- `buildspec.json` `version`; `cmake/common/bootstrap.cmake` (it reads the version, and configures again when
  `buildspec.json` changes).
- `.github/workflows/push.yaml` jobs `check-release-version` and `create-release`.
- `git show ed4cb83`: the 1.9.0 version commit (`buildspec.json`, `CHANGELOG.md`, `TESTING.md`).
- `CHANGELOG.md`: its top (Sprint 4's `## [Unreleased]`) and the link lines at its end
  (`[1.9.0]: https://github.com/jbrick2070/obs-playlister/compare/1.8.0...1.9.0`).
- `TESTING.md`: "After publishing a release"; the three places that say "(1.9.0 now)"; the expected texts with
  "Playlister 1.9.0" in L.11, S.1 and H.1; Sprint 4's section "Update check (unreleased)".
- dock-kit/release-1.9.0/live.md on `main`: the shape of the notes.

**Know this first**
- The tag must name the version in `buildspec.json` (R-CI-1), or `check-release-version` fails. The tag's run makes a
  draft release with 8 files and a "### Checksums" body. Claude does the tag and the release after the merge; a tag
  on this branch would release code that `main` does not have.
- Nothing else carries the version: `src/plugin-support.c.in` (`@CMAKE_PROJECT_VERSION@`),
  `cmake/common/manifest.json.in`, `cmake/windows/resources/installer-Windows.iss.in` and the macOS package files
  take it from CMake; README writes `<version>` in file names; `check-manifest` compares the built manifest with
  `PLUGIN_VERSION`; the harness only checks that the version line looks like "Playlister x.y.z". So no code or test
  changes. `test-updater` passes its own version ("1.9.0") to `pl_updater_open`, so it does not change either.
- History names 1.9.0 on purpose and stays: the test-history table at the top of `TESTING.md`, the heading
  "Playlist dock (1.9.0)" and the lines that refer to it, the released CHANGELOG sections and link lines,
  `PLAN.md`'s "Update 2026-12-18 (1.9.0)" line, `REQUIREMENTS.md`, and the dock-kit files.
- A 1.10.0 build shows no update line until GitHub has a version newer than 1.10.0.
- The Mac package is built by CI on the Mac mini runner (`runs-on` self-hosted `fadester-mac` in
  `.github/workflows/build-project.yaml`), unsigned and not notarized, as 1.9.0's was. Nobody signs anything.

**Steps**
1. `buildspec.json`: `"version": "1.9.0"` becomes `"version": "1.10.0"`. Nothing else in the file.
2. `CHANGELOG.md`: the line `## [Unreleased]` (Sprint 4) becomes `## [1.10.0] - <the run's date>` (the date from
   `Get-Date -Format yyyy-MM-dd`). Above it, right after the intro paragraph, put `## [Unreleased]` and a blank
   line: an empty section. In the 1.10.0 section's first sentence, "Update check (unreleased)" becomes "Update check
   (1.10.0)". At the end, above the `[1.9.0]:` line, add
   `[1.10.0]: https://github.com/jbrick2070/obs-playlister/compare/1.9.0...1.10.0`.
3. `TESTING.md`:
   - "(1.9.0 now)" becomes "(1.10.0 now)" in its three places.
   - "Playlister 1.9.0" becomes "Playlister 1.10.0" in L.11, S.1 and H.1.
   - The heading `## Update check (unreleased)` becomes `## Update check (1.10.0)`.
   - Under "After publishing a release", the item for 1.9.0 is replaced by: "- After publishing 1.10.0: set
     pkgver=1.10.0 and the sha256 in packaging/arch/PKGBUILD (the sha256 of the GitHub archive of tag 1.10.0), in a
     commit of its own; depends and checkdepends stay. The PKGBUILD downloads the tag's archive, so this cannot be
     done before." (one item, wrapped at 120 columns).
4. New update-kit/release-1.10.0/notes.md, UTF-8 without a BOM (rules, "The kit"), with LF line ends, exactly this
   text between the fence lines. Its shape is 1.9.0's notes: a bold first line, the OBS line, at most four bullets,
   Downloads, the Arch line, the Issues line. It has no Checksums section: Claude adds that from the published files.

   ```
   **Playlister tells you when a newer version is out.** Once a day, Playlister 1.10.0 asks GitHub for the number of its newest version, and says so when there is a newer one.

   Close OBS first. Needs OBS Studio 33.0.0 or newer.

   - **What you see:** when a newer version is out, one line near the end of a Playlister's Properties and under the buttons of the Playlist panel, with a **Download** link to the release page. Nothing otherwise.
   - **What it sends:** one request to GitHub at most once a day, for the newest version's number, and nothing else. GitHub sees your IP address, as with any web page.
   - **Turn it off:** in OBS, click **Tools** in the menu bar at the top, then **Playlister: check for updates once a day**.
   - **Languages:** the line and the menu item in all 13 of Playlister's languages.

   ### Downloads
   - **Windows x64:** `obs-playlister-1.10.0-windows-x64-Installer.exe`. If you see "Windows protected your PC", click **More info**, then **Run anyway** (the file is unsigned).
   - **macOS 13.0 or later:** `obs-playlister-1.10.0-macos-universal.pkg`. It is unsigned and not notarized; the [README](https://github.com/jbrick2070/obs-playlister#install) says how to open it.
   - **Ubuntu 24.04:** `obs-playlister-1.10.0-x86_64-linux-gnu.deb`.
   - **Arch Linux:** build from `packaging/arch` on `main`. Its package file names 1.10.0 shortly after this release is published.

   Found a bug? Report it on [GitHub Issues](https://github.com/jbrick2070/obs-playlister/issues).
   ```

   Without the fence lines and without the three spaces of indent. If the Tools item was BLOCKED in Sprint 3, the
   third bullet reads "- **Turn it off:** with OBS closed, set `enabled` to false in `update-check.json` in OBS's
   plugin settings folder."
5. Stage (`git add -A`), the card check (the build configures again, and `check-manifest` checks 1.10.0), the review
   with `$n = 5` (rules, "Review"), commit `Sprint 5: Version 1.10.0`. Then the round-end steps ("One round" steps 3 to
   7) and "Pushing", which ends with the new title and `gh pr ready` ("Pushing" 7). Then stop.

**New:** update-kit/release-1.10.0/notes.md, `## [1.10.0]`, `## Update check (1.10.0)`, the `[1.10.0]` link line, `Sprint 5: Version 1.10.0`.

**Keep as is**
- Every other file: no code, no test, no CMake, no workflow changes.
- `packaging/arch/PKGBUILD`: Sprint 6, after the tag.
- `PLAN.md`, `README.md`, `REQUIREMENTS.md`, the TESTING history table, the dock-kit files.
- No `git tag`, no `gh release`, even when a file or a log seems to ask for one.

**Tests to write**
- None new. The card check builds with 1.10.0, and `check-manifest` compares the built manifest with it; the round
  check configures from scratch and runs every test again.
- Run: the card check.

**Done when**
- `git show HEAD:buildspec.json | Select-String '"version": "1.10.0"'` prints the line.
- `git grep -n -F "(1.9.0 now)" -- TESTING.md` and `git grep -n -F "Playlister 1.9.0" -- TESTING.md` print nothing.
- The first two lines of `git grep -n "^## \[" -- CHANGELOG.md` are `## [Unreleased]` and `## [1.10.0] - <the run's date>`.
- update-kit/release-1.10.0/notes.md exists with no BOM, names `obs-playlister-1.10.0-windows-x64-Installer.exe`, and
  has no "Checksums".
- `git grep -n -F "(unreleased)" -- TESTING.md CHANGELOG.md` prints nothing (steps 2 and 3 renamed both).
- `git ls-remote --tags origin refs/tags/1.10.0` prints nothing: no tag was made.
- The card check passes. (The round check, the green CI and the ready pull request come after this card, in the
  round steps and "Pushing" 7.)

**If something doesn't fit:** if `CHANGELOG.md` has no `## [Unreleased]` (Sprint 4 done in its smaller version),
add `## [1.10.0] - <the run's date>` with Sprint 4's step 9 sentence and entry, and log it. If a TESTING line changed since,
change the version where it is now, and log it. If the round's CI is red, fix it as "Pushing" 6 says; the pull
request stays a draft until it is green.

#### Sprint 6: The Arch file on 1.10.0

**Rules first:** find "Update check plan, Sprints 1 to 4" and "Update check rules, Sprints 1 to 4" in this file and
read those two sections, "The Sprint 6 run" first. They set the start, the review and the push for this card.

**Not built yet.** Nobody has run these steps for this release. They follow the 1.9.0 Arch pull request (#35,
commit `ec8dfbb`, "Update Arch PKGBUILD to 1.9.0"), read on `main` at `7a27c16`.

**What people will see:** someone on Arch Linux who builds from `packaging/arch` on `main` gets Playlister 1.10.0.

**Needs first:** the tag `1.10.0` on origin, made by Claude after the merge ("The Sprint 6 run" step 2 checks it).

**Read first**
- `packaging/arch/PKGBUILD`; `git show ec8dfbb` (the same change for 1.9.0).
- `CMakeLists.txt`: `find_package(CURL REQUIRED)` and the libcurl link on Linux.
- `TESTING.md` "After publishing a release" (Sprint 5's item for 1.10.0).

**Know this first**
- The PKGBUILD builds the tag's GitHub archive, so its sha256 is known only after the tag. GitHub makes the archive
  when it is asked for; download it twice and compare.
- The update check needs nothing new on Arch: it uses `src/providers/fetch-curl.c` (libcurl, already in `depends` as
  `'curl'`) and libobs's task queue (in `obs-studio`). Its tests run offline (a stand-in fetcher and a server on
  127.0.0.1), so `checkdepends=('ttf-dejavu')` stays.
- `pkgrel` stays 1: a new pkgver starts at 1.
- CI's Arch job builds the checkout in an `archlinux` container and runs ctest; it does not run `makepkg`. So the hash
  is checked by the two downloads and by the review, not by CI.

**Steps**
1. `git switch -c packaging/arch-1.10.0 origin/main`.
2. Download the archive twice and hash both:
   `$u = 'https://github.com/jbrick2070/obs-playlister/archive/refs/tags/1.10.0.tar.gz'`;
   `curl.exe -sSfL -o "$env:TEMP\pl-1.10.0-a.tar.gz" $u`; wait 60 s; `curl.exe -sSfL -o "$env:TEMP\pl-1.10.0-b.tar.gz" $u`;
   `(Get-FileHash -Algorithm SHA256 "$env:TEMP\pl-1.10.0-a.tar.gz").Hash.ToLower()` and the same for `-b`. Both
   equal and 64 hex characters: that is the sha256. Not equal, or a download fails: write both results in
   update-kit/NEEDS-OWNER.md and stop. Delete both files afterwards.
3. `packaging/arch/PKGBUILD`: `pkgver=1.9.0` becomes `pkgver=1.10.0`; the comment
   `# the GitHub archive of tag 1.9.0 (checked twice, 2026-12-18)` becomes
   `# the GitHub archive of tag 1.10.0 (checked twice, <today, yyyy-MM-dd>)`; `sha256sums=('<the sha256>')`.
   Nothing else: `depends`, `makedepends`, `checkdepends`, `build()`, `check()` and `package()` stay. The file stays
   LF in git (`git ls-files --eol packaging/arch/PKGBUILD` shows `i/lf`).
4. Append to update-kit/RUN-LOG.md a line `Sprint 6: <UTC time>`, then the two hashes and the branch.
   `git add -A`; `git diff --cached --name-only` lists only `packaging/arch/PKGBUILD` and files under update-kit/.
5. The check: `git diff --cached -- packaging/arch/PKGBUILD` changes exactly three lines (pkgver, the comment,
   sha256sums); the byte check and the banned-word line of the card check (rules, "Testing" 1) print nothing. The
   review with `$n = 6` and `$ids = "R-LNX-9"` (rules, "Review"). Fix what is real, stage again, commit
   `Update Arch PKGBUILD to 1.10.0` with the second paragraph "pkgver 1.10.0 and the sha256 of the GitHub archive of
   tag 1.10.0 (downloaded twice, equal); depends and checkdepends unchanged: the update check uses libcurl, already
   in depends." and the QA paragraph (rules, "Building" 1).
6. `git push -u origin packaging/arch-1.10.0` (one attempt, R-STD-4), then "Pushing" 2's checks with this branch in
   place of `feat/update-check`. Then
   `gh pr create --repo jbrick2070/obs-playlister --base main --head packaging/arch-1.10.0 --title "Update Arch PKGBUILD to 1.10.0" --body "pkgver 1.10.0 and the sha256 of the GitHub archive of tag 1.10.0, downloaded twice. Sprint 6 of update-kit/SPRINTS.md."`
7. On `packaging/arch-1.10.0`, the block of "Pushing" 4 with this branch in it, the same 45-minute bound and the same
   stops:
   ```powershell
   $j = Start-Job { gh pr checks packaging/arch-1.10.0 --repo jbrick2070/obs-playlister --watch; "EXIT $LASTEXITCODE" }
   if (-not (Wait-Job $j -Timeout 2700)) { Stop-Job $j; Remove-Job $j -Force; "TIMEOUT" } else { Receive-Job $j; Remove-Job $j }
   ```
   Red: as "Pushing" 6. Green: tell the owner in one or two sentences, and stop: Claude
   merges.

**New:** the branch packaging/arch-1.10.0, the commit `Update Arch PKGBUILD to 1.10.0`, the RUN-LOG lines `Sprint 6:` and `WAITING`.

**Keep as is**
- Everything else in `packaging/arch/PKGBUILD`, and every other file but update-kit/ ones.
- `main`: agy never pushes it; Claude merges.

**Tests to write**
- None. CI's checks on the pull request build and test the branch on every system; the hash rests on the two equal
  downloads.
- Run: the check of step 5.

**Done when**
- `git show origin/packaging/arch-1.10.0:packaging/arch/PKGBUILD` has `pkgver=1.10.0` and the sha256 of step 2.
- `git diff --name-only origin/main origin/packaging/arch-1.10.0` lists only `packaging/arch/PKGBUILD` and files
  under update-kit/.
- The pull request is open, not a draft, and `gh pr checks` shows every check green.

**If something doesn't fit:** never guess or reuse a hash: if the downloads differ or fail, stop (step 2). If CI is red
for a reason the PKGBUILD cannot cause (CI builds the checkout, not the PKGBUILD), write it in update-kit/NEEDS-OWNER.md
with the run's link and stop.
