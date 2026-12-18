I found no faults in the staged pins, URLs or docs, and 5 test files (96 tests) pass.

**Pins and URLs**
- Windows: `installer/components.json` pins Playlister 1.9.0, file `obs-playlister-1.9.0-windows-x64-Installer.exe`, SHA-256 `c67ad845…d84b`. The URL is `…/releases/download/1.9.0/<file>` and `appId` is unchanged.
- Mac: `installer/macos/components.json` pins 1.9.0, file `obs-playlister-1.9.0-macos-universal.pkg`, SHA-256 `b9c2ffb5…8162`. `identifier` and `innerPackage` are unchanged.
- I checked both hashes against the published release with `gh release view 1.9.0`. They are the same as the pins. The release is not a draft (published 2026-12-18T17:27Z), and its URLs and file names match the pinned ones.
- Only the `version`, `file`, `url` and `sha256` fields moved. The staged diff has 4 files and no whitespace errors.

**Docs**
- `CHANGELOG.md`: the new entry sits under Unreleased and gives the right publish date. Dropping "Playlister and the Suite Setup" from the Companion 1.8.4 sentence is correct, because the Suite Setup now differs from 1.8.4. The edit does not alter any release section, so the guard that reads the changelog is unaffected.
- `installer/README.md`: the `update-pins` example now uses `--playlister 1.9.0`. The "Pins wait for publication" text now says v1.8.4's setup carries Playlister 1.8.0 and the next release carries 1.9.0. Both statements are true.
- `PUBLISHING.md`: no change needed. Step 8 already says the Mac pins are set by hand, and that sentence came from `51b3727f`. It names no Playlister version that would go stale.

**What reads the pins**
- `check-release-pins.mjs v1.8.4` is ok (midi 1.8.0, playlister 1.9.0). `release-component-versions.mjs` is ok.
- These test files pass: `help-home`, `suite-setup-pages`, `companion-suite-link`, `companion-one-name` and `release-component-versions`.
- The build scripts read the pins by key, so none of them has a hard-coded Playlister version.
- I did not run the PowerShell "build accepts the pinned inputs" test, which downloads files. The hashes already match the release.

I left two things alone because they predate this step and are not in the diff. `docs/MAC-HANDOFF.md:15` still names Playlister 1.7.0, which was already stale after the 1.8.0 pin. The `Setup.swift` test values are made-up data.

VERDICT: PASS. No real faults found, so the staged diff is OK to commit.
