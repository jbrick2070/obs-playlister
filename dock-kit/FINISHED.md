# Playlist dock: finished (2026-12-18)

Playlister 1.9.0 with the Playlist panel is published. Nobody has tried the panel in OBS by hand yet.

| Sprint | Result | Commit | QA |
|---|---|---|---|
| 1. The panel and its picker | done | `ed45412` | `reviews/qa-sprint-1.md` |
| 2. Now, next and the transport | done | `74782f5` | `reviews/qa-sprint-2.md` |
| 3. The console look | done, then one fix (pill text cut on Linux) | `e76867f`, `f40f296` | `reviews/qa-sprint-3.md`, `reviews/qa-sprint-3-fix-1.md` |
| 4. The list, and playing an item | done | `aacdce7` | `reviews/qa-sprint-4.md`: held Enter and a stale list fixed |
| 5. The release | done | `ed4cb83` (version), `0a4dfa6` (review fixes) | `reviews/qa-sprint-5-version.md`, `reviews/qa-1.9.0-fable.md`, `reviews/qa-sprint-4-fix-1.md` to `-3.md`, `reviews/qa-sprint-5-arch.md`, `reviews/qa-sprint-5-suite.md` |

CI: Round 2 https://github.com/jbrick2070/obs-playlister/actions/runs/50337083583, Round 3
https://github.com/jbrick2070/obs-playlister/actions/runs/50338333955, the fixes
https://github.com/jbrick2070/obs-playlister/actions/runs/50345591341, the tag
https://github.com/jbrick2070/obs-playlister/actions/runs/50348554273. The harness in OBS on Ubuntu: 154 passed, 0 failed,
no memory leaks, every round.

Links:
- Release: https://github.com/jbrick2070/obs-playlister/releases/tag/1.9.0
- Pull requests: https://github.com/jbrick2070/obs-playlister/pull/34 (the panel), https://github.com/jbrick2070/obs-playlister/pull/35 (Arch)
- Suite Setup: https://github.com/jbrick2070/streamdeck-fadester/pull/111 (pins), https://github.com/jbrick2070/streamdeck-fadester/pull/112 and
  https://github.com/jbrick2070/streamdeck-fadester/releases/tag/v1.8.5 (Suite 1.8.5 with Playlister 1.9.0, Mac dmg signed and notarized),
  https://github.com/jbrick2070/streamdeck-fadester/pull/113 (help sentence and the 1.8.5 pin)

Pictures worth a look (made by the tests, not by a person in OBS): `screens/dock-now.png`, `screens/dock-list.png`,
`screens/dock-now-de.png`, `screens/dock-sources.png`, `screens/dock-empty.png`.

Needs the owner:
- The hand tests in TESTING.md "Playlist dock (1.9.0)", in OBS on Windows and on the Mac.
- The Elgato listing: no change needed for Playlister; Fadester for OBS 1.8.5 waits until Elgato reopens submissions.
- The Companion 1.8.4 Mac App Store package built earlier waits for its Transporter upload.
