# Run log: Playlist dock, Sprints 1 to 5

One entry per round, and one for the check on the untouched branch. Newest last. Not the changelog: users read that.

For each round: the commits (`git log --oneline <base>..HEAD`), what each QA found and what you fixed or left (and
why), the check's result, the CI run link and its result per system, the harness lines for the new checks, one line
per picture in `screens\`, and anything you did differently from a card.

## Before Round 1

Branch `release/1.9.0` cut from origin/main `ab3db09` (first parent `946a6f1`), case 1 of the start prompt.

The check on the untouched branch: configure, the build (no compiler warnings), ctest (52 of 52 passed, no dock tests
yet) and the install passed. Its format step failed only on Sprint 1's new files, which I had started writing while it
ran (it scans untracked files); nothing of the untouched tree fails.

## Round 1: Sprints 1 and 2

Base `ab3db09`. Commits (`git log --oneline ab3db09..HEAD`):
- `ed45412` Sprint 1: The source tells the dock what it has
- `74782f5` Sprint 2: A Playlister panel in OBS's Docks menu

QA (`reviews/qa-sprint-1.md`, `qa-sprint-2.md`): Sprint 1 had one real fault, a 122-column comment in
`dock-model.c` (clang-format's ReflowComments is off, so the format step missed it); I rewrapped it and ran the check
again. Sprint 2: no faults.

The check: Sprint 1 passed (53 tests), passed again after the QA fix; Sprint 2 passed first time (55 tests, with
test-dock-model and test-dock-view). Sprint 2's check is the round's check.

CI: https://github.com/jbrick2070/obs-playlister/actions/runs/50332052709 at `74782f5`, green: Windows success,
macOS success, Ubuntu 24.04 success, Runtime harness in OBS on Ubuntu success, Arch Linux success.

Harness (Ubuntu job), the new checks, all PASS; summary `154 passed, 0 failed`; `Number of memory leaks: 0`:
- play_item with an item that is not there answers stale and plays nothing
- play_item with a folder row's own identity answers stale and plays nothing
- apply_waiting reports the one waiting change (1)
- apply_waiting reports none when nothing waits (0)
- play_item plays an item by its identity (true false)
- the item play_item named plays (step "play item by identity")

Pictures:
- `screens/dock-sources.png`: the frame, the gold title in the top bar ("WEITER CLIPS") and the picker.
- `screens/dock-empty.png`: the frame and "Add a Playlister under Sources first."

Found later, in Sprint 3: the panel's style sheet was never applied in Sprint 2. In the view's constructor
`setStyleSheet(styleSheet())` called `QWidget::styleSheet()` (empty), not the file's helper of the same name, so the
picker and the later pills drew in the system style; Sprint 2's pictures show that native picker. Sprint 3 renames the
helper `panelStyleSheet()`.

## Round 2 (Sprint 3), as it went

Differences from the card, logged as they happened (the round's full entry follows after its CI):
- Pill texts that did not fit, per the card's "If something doesn't fit": the fit test measured Russian
  "ПРЕДЫДУЩИЙ" at 71 px in a 64 px pill on Windows, so the Previous pill reads its own `Dock.Previous` (Russian
  "Назад"; `PlaylistPrev` stays its tooltip).
- CI run 50334647964 was red on Ubuntu and Arch: Spanish "REPRODUCIR" needed 79 px in a 69 px pill. Linux has no
  Bahnschrift and falls back to DejaVu, about a fifth wider. Rather than trim one language per CI run, each pill now
  shrinks its font, from 9 pt down to 6.5 pt at most, until its text fits (`DockPill`), and the fit test lists every
  cut text in every language before it fails. Measured locally with DejaVu Sans Bold from WSL Ubuntu (a test-only
  swap, not committed), Italian and Russian Previous and Next still did not fit: the Next pill reads its own
  `Dock.Next` (Italian "Avanti", Russian "Далее"; `PlaylistNext` stays its tooltip) and Italian `Dock.Previous` is
  "Indietro".
- The UI test runs on Fusion, as OBS 33 does (`OBSProxyStyle("Fusion")`).

## Round 2: Sprint 3

Base `74782f5`. Commits (`git log --oneline 74782f5..f40f296`):
- `e76867f` Sprint 3: What plays, what comes next, and the buttons
- `f40f296` Sprint 3: fix pill texts cut on Linux fonts

QA (`reviews/qa-sprint-3.md`, `qa-sprint-3-fix-1.md`): Sprint 3 found three points. Fixed: the no-browser notice
could hold the panel wider than 320 px (a long address in a word-wrapped label); it now has an ignored width and the
fit test shows it. Kept: `Dock.Previous`, the card's own fallback (measured, see above). The pictures are logged here.
The fix's QA found no code fault; its one note, logging the new texts, is done above.

The check: Sprint 3 failed first on clang-format only (build and 55 tests passed), then passed; after the QA fix it
passed again. The fix commit's check passed (55 tests) and is the round's check.

CI:
- https://github.com/jbrick2070/obs-playlister/actions/runs/50334647964 at `e76867f`: red. Ubuntu 24.04 and Arch
  Linux failed test-dock-view (Spanish "REPRODUCIR" needs 79 px, the pill has 69); Windows, macOS and the Runtime
  harness succeeded.
- https://github.com/jbrick2070/obs-playlister/actions/runs/50337083583 at `f40f296`, green: Windows success, macOS
  success, Ubuntu 24.04 success, Runtime harness in OBS on Ubuntu success, Arch Linux success.

Harness (Ubuntu job): no new checks this round; summary `154 passed, 0 failed`; `Number of memory leaks: 0`.

Pictures:
- `screens/dock-now.png`: state pill PLAYING, time 1:23 / 4:56, the gold bar, Now playing and Next, gold PAUSE and
  LOOP, purple transport pills, PROPERTIES and HELP in lilac, the status line.
- `screens/dock-now-de.png`: the same in German, in capitals; no pill text cut.
- `screens/dock-sources.png` and `dock-empty.png` are drawn again, now with the panel's style sheet.

## Round 3: Sprint 4

Base `f40f296`. Commits (`git log --oneline f40f296..aacdce7`):
- `aacdce7` Sprint 4: The list, and playing an item from it

QA (`reviews/qa-sprint-4.md`): no blocking fault; two minor ones, both fixed before the commit: a held Enter repeated
and restarted the item many times a second (auto-repeated presses now play nothing; tested), and a newly chosen source
showed the old source's list until the next tick (the panel is cleared at the choice).

The check: the first run failed in test-dock-view only: the picture's selected line had scrolled the list (the test
selected the last line). The test now selects the top line; the check then passed (55 tests), and passed again after
the QA fixes. That is the round's check. Sprint 4 was written while Round 2's CI ran and set aside as a patch while
Round 2's fix went in, then applied on top of it (the locale keys added again, two both-added hunks kept both).
Measured with DejaVu Sans Bold too (a test-only swap): every pill and the panel fit in all 13 languages.

CI: https://github.com/jbrick2070/obs-playlister/actions/runs/50338333955 at `aacdce7`, green: Windows success, macOS
success, Ubuntu 24.04 success, Runtime harness in OBS on Ubuntu success, Arch Linux success.

Harness (Ubuntu job): no new checks this round; summary `154 passed, 0 failed`; `Number of memory leaks: 0`.

`setLines` with 100000 lines: 33 to 35 ms in the local check (the starting value is under 1 s); CI shows test output
only on a failure, so it has no time of its own here.

Pictures:
- `screens/dock-list.png`: the list under the find box and Follow: 2-1 on the purple bar (playing), 2-2 red with
  "failed", 2-3 dim with "waiting" and the gold mark at its left (next), the address row without user name or query.

## Before the release: review fixes

After the version commit (`ed4cb83`, its check passed, CI green), the owner asked for a review first, then a full
QA by Claude Fable 5.2 of the whole branch (bugs, slop, optimizations): `reviews/qa-1.9.0-fable.md`. Its verdict: no
fault that must stop the merge. One commit fixes, with the review's three notes and Sonnet's QA of them
(`reviews/qa-sprint-4-fix-1.md`):
- Bugs: the panel's minimum size now follows its body (the frame takes the layout request); a saved choice that names
  no Playlister is not taken; a Loop or Shuffle press stays shown for 1 s, until the source has carried it out; a
  double-click that plays nothing says why (two new keys, all 13 languages; TESTING D.14); a pill's focus border is
  counted in the room for its text.
- Docs: README names the find box, Follow, the marks and Apply changes; TESTING D.11 and D.12 say what the panel does;
  "After publishing 1.9.0" names the Arch file's new depends. German and Russian "Idle" now say "Inaktiv" and
  "Не активен".
- Speed: the failure marks are found by a binary search when the list is read under the lock (was every mark for
  every line); style sheets, Now, Next and the Play/Pause text are set again only when they change; the list's font,
  metrics and words are made once; the find text once per line.
- Tests: the list read again keeps the selected line.

Sonnet's QA of all of it (`reviews/qa-sprint-4-fix-2.md`) found one fault, which the new choose() guard brought:
a source that is no Playlister was never released (one reference leaked). Fixed: the reference is released on every
path; QA again in `reviews/qa-sprint-4-fix-3.md`.

Not done (logged, not needed for the release): one helper shared by `pl_dock_read_now` and `read_now_next`, and by
`apply_waiting_proc` and the Properties button; the CMake options that must be on; `DockPill *` member types;
unused model roles; `pl_dock_line_find` used only by its test; harness steps for `media_next` after `play_item` and
for the proc alone releasing held changes; literal strings in `test_lines`; bumping the revision on `mps_update` only
when the rows changed.

## The release (Sprint 5)

- Pull request: https://github.com/jbrick2070/obs-playlister/pull/34, merged as `6620446` (`--merge`, all checks green);
  main's run https://github.com/jbrick2070/obs-playlister/actions/runs/50347599111 green.
- Tag `1.9.0` on `6620446`; its run https://github.com/jbrick2070/obs-playlister/actions/runs/50348554273 green on
  every job (Windows, macOS, Ubuntu, the harness, Arch) and made the draft with its 8 files.
- Release: https://github.com/jbrick2070/obs-playlister/releases/tag/1.9.0, published and Latest, notes in
  `release-1.9.0/live.md` with the SHA-256 of each of the 8 files (downloaded from the release, not from the build).
- Arch: https://github.com/jbrick2070/obs-playlister/pull/35 (pkgver 1.9.0, the tag archive's SHA-256 checked twice,
  `qt6-base` in depends, `ttf-dejavu` in checkdepends for the panel test); Sonnet's QA `reviews/qa-sprint-5-arch.md`;
  8 checks green; merged as `471cf6f`, main green (https://github.com/jbrick2070/obs-playlister/actions/runs/50350959369).
- Suite Setup pins: https://github.com/jbrick2070/streamdeck-fadester/pull/111 (Windows by `update-pins.mjs`, Mac by
  hand from the published pkg: same inner package and identifier, checked with `pkgutil --expand` on the Mac mini);
  Sonnet's QA `reviews/qa-sprint-5-suite.md`; merged after one Mac job was re-run (cancelled at its 15-minute limit, no
  test failed).
- The owner then asked for the newest builds everywhere, so Suite Setup was released too:
  https://github.com/jbrick2070/streamdeck-fadester/pull/112 (Fadester for OBS and Suite Setup 1.8.5, Companion 1.8.4;
  Sonnet's QA `reviews/qa-suite-1.8.5.md`), tag `v1.8.5`, both workflows green, the Mac dmg signed and notarized on the
  Mac mini (the owner started the script in Terminal), uploaded over the unsigned one, and the release published:
  https://github.com/jbrick2070/streamdeck-fadester/releases/tag/v1.8.5.
- Changed from card step 8: the help sentence about the panel was not in the pins pull request. A change under
  `docs/help-src/` makes a suite tag raise the Companion, which was then in Store review at 1.8.4, so the sentence
  waited until after `v1.8.5`: https://github.com/jbrick2070/streamdeck-fadester/pull/113, with the Fadester for OBS
  1.8.5 pin (QA `reviews/qa-suite-pin-sd-1.8.5.md`, `reviews/qa-suite-help-panel.md`). The next suite release raises
  the Companion.
- Not done by me: the hand tests in TESTING.md "Playlist dock (1.9.0)"; nobody has tried the panel in OBS.
