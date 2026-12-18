I checked the staged diff against Sprint 5 step 1, and I'm now writing up the result.

I found no real faults.

- **`buildspec.json`:** `version` is now `1.9.0`.
- **`CHANGELOG.md`:** `## [Unreleased]` is now `## [1.9.0] - 2026-12-18`, and today is 2026-12-18. The first paragraph matches the card's sentence exactly. The `[1.9.0]` compare link is added above the `[1.8.0]` link. The `## [1.8.0]` heading and the older sections are untouched.
- **`TESTING.md`:**
  - Both "(1.8.0 now)" lines (lines 209 and 450) and the "(1.9.0 now)" in M.17 are updated.
  - The "Playlister 1.8.0" version lines in L.11, S.1 and H.1 now read 1.9.0.
  - The "After publishing a release" line now reads 1.9.0 for both the `pkgver` and the tag.
  - The "Playlist dock (1.9.0)" section that the CHANGELOG sentence points to exists at line 510.
- **History lines:** the 1.8.0 test-run row (line 30) and the 1.8.0 version-bump note (line 563) are correctly left alone.
- **Other 1.8.0 mentions:** the only ones left in tracked files outside `dock-kit` are in `packaging/arch/PKGBUILD` (lines 7 and 17). The card puts those in step 6, after the tag exists, so they should stay. `release/RelWithDebInfo/.../manifest.json` also says 1.8.0, but it isn't tracked, so it's build output.
- **`dock-kit/RUN-LOG.md`:** this adds the Sprint 4 entry only. Step 1 doesn't ask for it, but it's harmless and its text is consistent.

VERDICT: PASS — no faults found.
