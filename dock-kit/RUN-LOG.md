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
