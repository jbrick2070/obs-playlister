Take over Playlister's Playlist dock as lead. The repo is https://github.com/jbrick2070/obs-playlister: work in your clone of it (clone it if you have none). The plan is in that repo on main, in the folder dock-kit (the kit folder); if your clone doesn't have it yet, `git switch main` and `git pull --ff-only`. Code Sprints 1 to 5 of dock-kit\SPRINTS.md (the kit folder): three rounds, then the release. Keep replies short.

Check first, in the repo:
- The check (dock-kit\check.ps1) builds with Visual Studio 2022 on Windows. If you are not on Windows, tell me and stop.
- If FINISHED.md is in the kit folder, the run is over: stop. If RUN-LOG.md there says BLOCKED, the run stopped for a blocked card: stop.
- If another agent is working in this repo right now, stop and leave it alone.
- `git fetch origin`. `gh auth status` must show the account jbrick2070, and `uvx --version`, `claude --version`, `node --version` and `npm.cmd --version` must answer; if one doesn't, write it in NEEDS-OWNER.md in the kit and stop.
- Find where the work stands, and carry on from there. Look at case 3 first: it wins even when a local release/1.9.0 is left over.
  1. No branch release/1.9.0 (local or origin), buildspec.json on origin/main still 1.8.0: origin/main must be the plan's merge: `git rev-parse origin/main^1` is 946a6f1 ("Merge pull request #32 from jbrick2070/packaging/arch-1.8.0") and `git diff --name-only 946a6f1 origin/main` lists only .gitignore and files in dock-kit. If it is, `git status --short` must print nothing; then `git switch -c release/1.9.0 origin/main` and start with "Before Round 1". If origin/main is something else or the tree is not clean, change nothing, tell me why, and stop.
  2. Branch release/1.9.0 exists: switch to it (`git switch release/1.9.0`; from origin if only there). Uncommitted changes on it outside dock-kit are an earlier run's: they belong to the first sprint without a "Sprint N: ..." commit; finish that sprint from them. If the last sprint of a round (Sprint 2, 3 or 4) is committed but not on origin, or the CI run for that commit is missing or red, do that round's push and CI first (rules, "Pushing"); a round that is not finished is never pushed. Then go on with the first sprint without a commit; when Sprint 4 is committed, Sprint 5 at its first step not done.
  3. origin/main's buildspec.json says 1.9.0 (a local release/1.9.0 may be left over; origin has none): the branch was merged (Sprint 5 step 2 is done). Find the first Sprint 5 step not done and start there: step 3 if the Push run on main for the merge is not green; step 4 if tag 1.9.0 is missing or `gh release view 1.9.0` lists fewer than 8 assets; step 5 if dock-kit\release-1.9.0\live.md is missing or the release is still a draft; step 6 if packaging/arch/PKGBUILD on origin/main is not pkgver=1.9.0 (a branch packaging/arch-1.9.0 or an open pull request from it means it is under way: carry on with it); steps 7 and 8 if the main branch of jbrick2070/streamdeck-fadester on GitHub does not pin Playlister 1.9.0 (same rule for its branch pins/playlister-1.9.0); step 9 otherwise.
  RUN-LOG.md in the kit says where the last run stopped; when it and git disagree, git wins.

Read only these parts:
- SPRINTS.md in the kit: the sections "Playlist dock plan, Sprints 1 to 5" and "Playlist dock rules, Sprints 1 to 5". Read each sprint card, and the appendices it points to, when you get to it.
- REQUIREMENTS.md sections 11c and 12. Never open src/obs/playlister-source.c (4651 lines) or tests/obs/playlister-harness.lua (1657 lines) whole: search them for the symbols a card names and read around those.
Where PLAN.md, REQUIREMENTS.md or an older plan says something else, those two sections win for these sprints. That includes pushing the branch, the merge, the tag and the release, releasing without a hand test, R-STD-3's format rule, and the files the 1.8.0 kit froze.

The cards are a plan. Nobody has written or run this code. You write the code and the tests each card names, and each card's "Done when" says what finished means.

Who does what:
- You lead and you code. Only you commit and push.
- Claude Sonnet 5.5 reviews each commit's staged diff before the commit, read-only, with the command in the rules ("Review"). Check what it finds in the code and fix what is real.
- CI checks every push of release/1.9.0 on Windows, macOS, Ubuntu (with the OBS harness) and Arch, and every pull request.
- Codex is not part of this run.

Everything you need is in the repo. Don't change the plan files in dock-kit; your run log, QA reports and pictures go there and are committed with the sprints, as the rules say ("The kit folder"). Sprint 5 clones the Suite Setup repo into dock-kit\streamdeck-fadester and writes the release notes in dock-kit\release-1.9.0. dock-kit\ref holds read-only copies of Midi Fadester's files (Sprint 2's model) and the 1.8.0 notes (Sprint 5's model).

Pushing: push release/1.9.0 after every round that passed its check, as the rules say. In Sprint 5, merge it into main through the pull request, tag 1.9.0, publish the release, and merge the Arch and Suite Setup pull requests. I approve those pushes, the merges (the run-log pull request with --admin, as Sprint 5 step 9 says) and the release for these sprints. Never push a commit that failed its QA or its check, and never merge with a red CI.

Limits: no force push, no --no-verify, no history rewrite, never delete or move a published tag or release. Never write that the panel was tried in OBS by a person.

Don't stop to ask me about small things. Decide, log it in RUN-LOG.md and carry on. If a card is blocked, do what the plan says about blocked cards. Anything that needs me goes in NEEDS-OWNER.md in the kit.

Start now. On a new branch (case 1), run the check on the untouched branch and log what already fails, then Round 1, Sprints 1 and 2; otherwise carry on where the work stands. After each round, tell me in two or three plain sentences what people will now see, what the QA and CI said, and anything you skipped; then go straight on. At the end, write FINISHED.md as SPRINTS.md, Appendix D says.
