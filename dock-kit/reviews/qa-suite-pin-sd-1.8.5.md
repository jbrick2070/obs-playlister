The pin itself is correct. I found one stale line in the README.

**Checks that passed**
- `installer/components.json`: `fadesterForObs` is now version 1.8.5, with a v1.8.5 URL and SHA-256 `d71b1550…aa84b`. That hash matches the `digest` GitHub reports for the release asset `io.github.jbrick2070.fadester-for-obs.streamDeckPlugin`, and the SHA-256 listed in the release notes. The `file` name is unchanged and matches the asset.
- The release is published (`isDraft` false, `isPrerelease` false), so the pinned URL should resolve.
- The JSON parses, and `git diff --cached --check` reports no whitespace problems.
- The remaining `1.8.4` in `components.json:31` is the Companion's version, and the release asset is `FadesterCompanion_1.8.4.0_x64.msix`, so it is correct.
- `README.md` line 162 now names `--sd 1.8.5`, which matches the pin.

**Fault**
- `installer/README.md:254` (the "Pins wait for publication" bullet) now says the pin is 1.8.5, but its history sentence still ends "and again with v1.5.1, v1.5.2, v1.7.0, v1.8.0, v1.8.1, v1.8.3 and v1.8.4". It never mentions v1.8.5, so the README says the pin is at 1.8.5 while its list of pin moves stops at v1.8.4. For comparison, the 1.8.4 pin commit (`39cb514`) added "v1.8.4" to that list. This is a documentation fault only, with no effect on the build or the checksum test.
- The same line also says Playlister 1.9.0's pin is carried by "the next release's setup". Commit `3021e52` already shipped that in 1.8.5, so the line is now out of date. The `39cb514` pin commit left the same kind of phrase untouched, so I'm flagging it as a minor leftover rather than a new fault.

VERDICT: pin and hash are correct, with one documentation fault (`installer/README.md:254` omits v1.8.5 from the pin-move history), so the staged change needs that one-line fix before it is committed.
