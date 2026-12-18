Playlister 1.9.0 adds the Playlist panel: **Docks → Playlister** in OBS.

- A picker chooses which Playlister of the scene collection it shows; the choice is kept with the scene collection.
- It shows the state, the time with a gold progress bar, Now playing and Next, and the status lines.
- Pill buttons: Previous, Play/Pause, Next, Restart, Stop, Loop, Shuffle, Properties and Help.
- The whole list, as Properties' Play item list has it: the playing item in purple, the next one marked gold, failed ones red, waiting ones dim; a find box, Follow, double-click or Enter to play, and Apply waiting changes.

Built in three rounds on `release/1.9.0` (plan: `dock-kit/SPRINTS.md`):
- Round 1: Sprint 1 (the source's feed: `play_item`, `apply_waiting`, the list revision) and Sprint 2 (the panel, Qt 6 and the frontend API on every system).
- Round 2: Sprint 3 (what plays, what comes next, the buttons), with one fix after CI: pills shrink their font where Linux's fallback font is wider.
- Round 3: Sprint 4 (the list).
- Before the release: a code review and a full QA by Claude Fable 5.2 (`dock-kit/reviews/qa-1.9.0-fable.md`); the real findings are fixed in one commit.

Each commit's staged diff was reviewed by Claude Sonnet 5.5: `dock-kit/reviews/qa-sprint-*.md`. The run log is `dock-kit/RUN-LOG.md`; pictures drawn off screen by the UI test are in `dock-kit/screens/`.

Not tried by hand in OBS yet: CI builds it on Windows, macOS, Ubuntu and Arch, runs the tests and the OBS harness on Ubuntu, and draws the panel off screen. The hand checks are TESTING.md "Playlist dock (1.9.0)", D.1 to D.13.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
